//
// File-system system calls.
// Mostly argument checking, since we don't trust
// user code, and calls into file.c and fs.c.
//

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "stat.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"
#include "fsstat.h"
#include "sleeplock.h"
#include "file.h"
#include "fcntl.h"

// Permission bits for an inode create() makes.  A file created by
// open(..., O_CREATE) is data, so it does not get the execute bits --
// chmod() is the only way to add them, which keeps "this runs" an
// explicit decision rather than a side effect of creation.  A directory
// gets the usual mode, so that it can be entered and listed.
#define MODE_FILE 0644
#define MODE_DIR  0755

// Serialize operations that lock multiple existing inodes. Unlink takes the
// parent before its child, which need not follow inode-number order.
static struct sleeplock rename_unlink_lock;

void
sysfileinit(void)
{
  initsleeplock(&rename_unlink_lock, "rename/unlink");
}

// Fetch the nth word-sized system call argument as a file descriptor
// and return both the descriptor and the corresponding struct file.
static int
argfd(int n, int *pfd, struct file **pf)
{
  int fd;
  struct file *f;

  argint(n, &fd);
  if (fd < 0 || fd >= NOFILE || (f = myproc()->ofile[fd]) == 0)
    return -1;
  if (pfd)
    *pfd = fd;
  if (pf)
    *pf = f;
  return 0;
}

// Allocate a file descriptor for the given file.
// Takes over file reference from caller on success.
static int
fdalloc(struct file *f)
{
  int fd;
  struct proc *p = myproc();

  for (fd = 0; fd < NOFILE; fd++) {
    if (p->ofile[fd] == 0) {
      p->ofile[fd] = f;
      return fd;
    }
  }
  return -1;
}

uint64
sys_dup(void)
{
  struct file *f;
  int fd;

  if (argfd(0, 0, &f) < 0)
    return -1;
  if ((fd = fdalloc(f)) < 0)
    return -1;
  filedup(f);
  return fd;
}

uint64
sys_read(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if (argfd(0, 0, &f) < 0)
    return -1;
  return fileread(f, p, n);
}

uint64
sys_write(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if (argfd(0, 0, &f) < 0)
    return -1;

  return filewrite(f, p, n);
}

uint64
sys_close(void)
{
  int fd;
  struct file *f;

  if (argfd(0, &fd, &f) < 0)
    return -1;
  myproc()->ofile[fd] = 0;
  fileclose(f);
  return 0;
}

uint64
sys_fstat(void)
{
  struct file *f;
  uint64 st; // user pointer to struct stat

  argaddr(1, &st);
  if (argfd(0, 0, &f) < 0)
    return -1;
  return filestat(f, st);
}

// Create the path new as a link to the same inode as old.
uint64
sys_link(void)
{
  char name[DIRSIZ], new[MAXPATH], old[MAXPATH];
  struct inode *dp, *ip;
  struct cred cred = mycred();

  if (argstr(0, old, MAXPATH) < 0 || argstr(1, new, MAXPATH) < 0)
    return -1;

  begin_op();
  if ((ip = namei(old, cred)) == 0) {
    end_op();
    return -1;
  }

  ilock(ip);
  if (ip->type == T_DIR || (cred.uid != 0 && cred.uid != ip->uid &&
                            !perm_ok(ip, cred, ACC_R | ACC_W))) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  if (ip->nlink >= NLINK_MAX) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  ip->nlink++;
  iupdate(ip);
  iunlock(ip);

  if ((dp = nameiparent(new, name, cred)) == 0)
    goto bad;
  ilock(dp);

  // A new link is a new entry in that directory, so it needs write
  // permission there.  The file being linked to is not consulted:
  // its mode says nothing about who may add another name for it.
  if (!perm_ok(dp, cred, ACC_W)) {
    iunlockput(dp);
    goto bad;
  }

  // dp may have been unlinked while we resolved it; linking into an
  // orphaned directory leaks ip (itrunc discards the record without
  // dropping ip->nlink).  create() has the same guard.
  if (dp->nlink == 0) {
    iunlockput(dp);
    goto bad;
  }
  if (dp->dev != ip->dev || dirlink(dp, name, ip->inum) < 0) {
    iunlockput(dp);
    goto bad;
  }
  iunlockput(dp);
  iput(ip);

  end_op();

  return 0;

bad:
  ilock(ip);
  ip->nlink--;
  iupdate(ip);
  iunlockput(ip);
  end_op();
  return -1;
}

// Is the directory dp empty except for "." and ".." ?
static int
isdirempty(struct inode *dp)
{
  int off;
  struct dirent de;

  for (off = 2 * sizeof(de); off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("isdirempty: readi");
    if (de.inum != 0)
      return 0;
  }
  return 1;
}

uint64
sys_unlink(void)
{
  struct inode *ip, *dp;
  struct dirent de;
  char name[DIRSIZ], path[MAXPATH];
  uint off;
  struct cred cred = mycred();

  if (argstr(0, path, MAXPATH) < 0)
    return -1;

  begin_op();
  if ((dp = nameiparent(path, name, cred)) == 0) {
    end_op();
    return -1;
  }

  acquiresleep(&rename_unlink_lock);
  ilock(dp);

  // Removing a name modifies the directory, so it takes write
  // permission on the directory -- not on the file, whose own mode
  // says nothing about who may unlink it.  There is no sticky bit,
  // so this is the whole rule.
  if (!perm_ok(dp, cred, ACC_W))
    goto bad;

  // Cannot unlink "." or "..".
  if (namecmp(name, ".") == 0 || namecmp(name, "..") == 0)
    goto bad;

  if ((ip = dirlookup(dp, name, &off)) == 0)
    goto bad;
  ilock(ip);

  if (ip->nlink < 1)
    panic("unlink: nlink < 1");
  if (ip->type == T_DIR && !isdirempty(ip)) {
    iunlockput(ip);
    goto bad;
  }

  memset(&de, 0, sizeof(de));
  if (writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
    panic("unlink: writei");
  if (ip->type == T_DIR) {
    dp->nlink--;
    iupdate(dp);
  }
  iunlockput(dp);

  ip->nlink--;
  iupdate(ip);
  iunlockput(ip);

  releasesleep(&rename_unlink_lock);
  end_op();

  return 0;

bad:
  iunlockput(dp);
  releasesleep(&rename_unlink_lock);
  end_op();
  return -1;
}

// Read the ".." entry of a locked directory.
static int
readdotdot(struct inode *dp, uint *parent)
{
  struct dirent de;
  uint off;

  for (off = 0; off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      return -1;
    if (de.inum != 0 && namecmp(de.name, "..") == 0) {
      *parent = de.inum;
      return 0;
    }
  }
  return -1;
}

// Point the ".." entry of a locked directory at a new parent.
static int
writedotdot(struct inode *dp, uint parent)
{
  struct dirent de;
  uint off;

  for (off = 0; off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      return -1;
    if (de.inum != 0 && namecmp(de.name, "..") == 0) {
      de.inum = parent;
      if (writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
        return -1;
      return 0;
    }
  }
  return -1;
}

// Is dp2 the directory ip itself, or somewhere inside it?  Walks ".."
// from dp2 towards the root.  rename_unlink_lock is held, so no other
// process can change a ".." while this runs; dp1 and dp2 are already
// locked and are never locked again, which keeps the walk free of
// deadlock.  Returns 1 when dp2 is inside ip, 0 when it is not, and -1
// when the tree cannot be followed.
static int
inside(struct inode *dp1, struct inode *dp2, struct inode *ip)
{
  struct inode *cur = dp2, *next;
  uint parent;
  int owned = 0, r = 0, depth;

  for (depth = 0; depth < 64; depth++) {
    if (cur->inum == ip->inum) {
      r = 1;
      break;
    }
    if (readdotdot(cur, &parent) < 0) {
      r = -1;
      break;
    }
    if (parent == cur->inum) // the root's ".." points at itself
      break;
    // The parent of this level is the directory being moved: dp2 is inside
    // it.  Checked before anything is locked, because ip is already held.
    if (parent == ip->inum) {
      r = 1;
      break;
    }
    if (parent == 0 || parent >= sb.ninodes) {
      r = -1;
      break;
    }
    if (parent == dp1->inum)
      next = dp1;
    else if (parent == dp2->inum)
      next = dp2;
    else {
      if ((next = iget(cur->dev, parent)) == 0) {
        r = -1;
        break;
      }
      ilock(next);
    }
    if (owned)
      iunlockput(cur);
    cur = next;
    owned = (next != dp1 && next != dp2);
  }
  if (owned)
    iunlockput(cur);
  return r;
}

// Rename a file or a directory inside one file system.
static int
rename1(char *old, char *new, struct cred cred)
{
  struct inode *dp1, *dp2, *ip, *tgt;
  char n1[DIRSIZ], n2[DIRSIZ];
  struct dirent de;
  uint off1 = 0, off2 = 0;
  int r = -1;

  if ((dp1 = nameiparent(old, n1, cred)) == 0)
    return -1;
  if ((dp2 = nameiparent(new, n2, cred)) == 0) {
    iput(dp1);
    return -1;
  }

  ilock(dp1);
  if (dp2 != dp1)
    ilock(dp2);

  if (dp1->dev != dp2->dev || dp1->nlink == 0 || dp2->nlink == 0)
    goto out;
  if (namecmp(n1, ".") == 0 || namecmp(n1, "..") == 0 ||
      namecmp(n2, ".") == 0 || namecmp(n2, "..") == 0)
    goto out;
  if (!perm_ok(dp1, cred, ACC_W) || !perm_ok(dp2, cred, ACC_W))
    goto out;

  if ((ip = dirlookup(dp1, n1, &off1)) == 0)
    goto out;
  if (ip == dp1 || ip == dp2) {
    iput(ip);
    goto out;
  }
  ilock(ip);
  if ((ip->type != T_FILE && ip->type != T_DIR) || ip->nlink < 1) {
    iunlockput(ip);
    goto out;
  }

  if ((tgt = dirlookup(dp2, n2, &off2)) == ip) {
    // Both names already refer to this inode; there is nothing to change.
    iput(tgt);
    iunlockput(ip);
    r = 0;
    goto out;
  }
  if (tgt != 0) {
    if (tgt == dp1 || tgt == dp2) {
      iput(tgt);
      iunlockput(ip);
      goto out;
    }
    // Replacing an occupied name is only defined for regular files: a
    // directory target would have to be empty and lose its own "..", so a
    // directory move refuses a name that is already taken.
    if (ip->type == T_DIR) {
      iput(tgt);
      iunlockput(ip);
      goto out;
    }
    ilock(tgt);
    if (tgt->type != T_FILE) {
      iunlockput(tgt);
      iunlockput(ip);
      goto out;
    }
  }

  // A directory that changes parent must not land inside itself, and the
  // new parent has to be able to take one more ".." link.  Nothing has been
  // written yet, so refusing here leaves the tree exactly as it was.
  if (ip->type == T_DIR && dp1 != dp2) {
    if (dp2->nlink >= NLINK_MAX || inside(dp1, dp2, ip) != 0) {
      iunlockput(ip);
      goto out;
    }
  }

  // Both directory entries change in one log transaction.
  if (tgt != 0) {
    // Overwrite the existing entry in place; the name is already right.
    memset(&de, 0, sizeof(de));
    de.inum = ip->inum;
    strncpy(de.name, n2, DIRSIZ);
    if (writei(dp2, 0, (uint64)&de, off2, sizeof(de)) != sizeof(de))
      panic("rename: writei target");
  } else if (dirlink(dp2, n2, ip->inum) < 0) {
    iunlockput(ip);
    goto out;
  }

  // Moving one link preserves the source link count.
  memset(&de, 0, sizeof(de));
  if (writei(dp1, 0, (uint64)&de, off1, sizeof(de)) != sizeof(de))
    panic("rename: writei source");

  if (ip->type == T_DIR && dp1 != dp2) {
    // The directory now lives under dp2: its ".." follows, and the link the
    // old parent held for it moves to the new one.  All of it is inside the
    // same transaction as the two directory entries above.
    if (writedotdot(ip, dp2->inum) < 0)
      panic("rename: writei dotdot");
    dp1->nlink--;
    iupdate(dp1);
    dp2->nlink++;
    iupdate(dp2);
  }

  if (tgt != 0) {
    tgt->nlink--;
    iupdate(tgt);
    iunlockput(tgt); // last reference: itrunc runs inside this transaction
  }
  iunlockput(ip);
  r = 0;

out:
  if (dp1 == dp2) {
    iunlock(dp1);
    iput(dp1);
    iput(dp2);
  } else {
    iunlockput(dp1);
    iunlockput(dp2);
  }
  return r;
}

// Rename old to new.  Regular files only: renaming a directory would have to
// fix up ".." and refuse to create loops, which is a separate batch.
uint64
sys_rename(void)
{
  char old[MAXPATH], new[MAXPATH];
  struct cred cred = mycred();

  if (argstr(0, old, MAXPATH) < 0 || argstr(1, new, MAXPATH) < 0)
    return -1;

  begin_op();
  acquiresleep(&rename_unlink_lock);
  int result = rename1(old, new, cred);
  releasesleep(&rename_unlink_lock);
  end_op();
  return result;
}

// excl makes the lookup below final: a name that already exists is an
// error instead of the file to open, so the caller never sees, truncates
// or appends to something another process put there.  The decision is
// taken while the parent directory is locked, which is the same lock
// dirlink() needs, so two creates of one name cannot both succeed.
static struct inode *
create(char *path, short type, short major, short minor, struct cred cred,
       int excl)
{
  struct inode *ip, *dp;
  char name[DIRSIZ];

  if ((dp = nameiparent(path, name, cred)) == 0)
    return 0;

  ilock(dp);

  if (dp->nlink == 0) {
    iunlockput(dp);
    return 0;
  }

  // a new directory's ".." would push dp->nlink past its maximum
  if (type == T_DIR && dp->nlink >= NLINK_MAX) {
    iunlockput(dp);
    return 0;
  }

  if ((ip = dirlookup(dp, name, 0)) != 0) {
    iunlockput(dp);
    ilock(ip);
    // Whatever the existing entry is -- file, directory, device or a
    // hard link, including an alias created by the DIRSIZ truncation --
    // an exclusive create refuses it without touching it.
    if (!excl && type == T_FILE && (ip->type == T_FILE || ip->type == T_DEVICE))
      return ip;
    iunlockput(ip);
    return 0;
  }

  // Only a new entry needs write permission on the directory.
  // Opening a name that already exists is governed by the file's
  // own mode, which sys_open() checks -- so this test has to come
  // after the lookup above, not before it.
  if (!perm_ok(dp, cred, ACC_W)) {
    iunlockput(dp);
    return 0;
  }

  if ((ip = ialloc(dp->dev, type)) == 0) {
    iunlockput(dp);
    return 0;
  }

  ilock(ip);
  ip->major = major;
  ip->minor = minor;
  ip->nlink = 1;
  // The caller owns what it creates: identity is per-process, and a file
  // has to record whose it is even while everyone is still uid 0, because
  // the permission checks that read these fields come next.
  ip->uid = myproc()->uid;
  ip->gid = myproc()->gid;
  // The creation mask clears bits from the mode of new files and
  // directories, root included: the file is never created wide open and
  // tightened afterwards, so there is no window in which it is more
  // accessible than the caller asked for.  Device nodes keep the mode
  // they have always had.
  if (type == T_DEVICE)
    ip->mode = MODE_FILE;
  else
    ip->mode = ((type == T_DIR) ? MODE_DIR : MODE_FILE) & ~myproc()->umask;
  iupdate(ip);

  if (type == T_DIR) { // Create . and .. entries.
    // No ip->nlink++ for ".": avoid cyclic ref count.
    if (dirlink(ip, ".", ip->inum) < 0 || dirlink(ip, "..", dp->inum) < 0)
      goto fail;
  }

  if (dirlink(dp, name, ip->inum) < 0)
    goto fail;

  if (type == T_DIR) {
    // now that success is guaranteed:
    dp->nlink++; // for ".."
    iupdate(dp);
  }

  iunlockput(dp);

  return ip;

fail:
  // something went wrong. de-allocate ip.
  ip->nlink = 0;
  iupdate(ip);
  iunlockput(ip);
  iunlockput(dp);
  return 0;
}

uint64
sys_open(void)
{
  char path[MAXPATH];
  int fd, omode;
  struct file *f;
  struct inode *ip;
  struct cred cred = mycred();
  int n;

  argint(1, &omode);
  if ((n = argstr(0, path, MAXPATH)) < 0)
    return -1;

  // O_EXCL without O_CREATE has no meaning: it would turn every open of
  // an existing file into an error.  Refuse it rather than ignore it.
  if ((omode & O_EXCL) && !(omode & O_CREATE))
    return -1;

  begin_op();

  if (omode & O_CREATE) {
    ip = create(path, T_FILE, 0, 0, cred, (omode & O_EXCL) != 0);
    if (ip == 0) {
      end_op();
      return -1;
    }
  } else {
    if ((ip = namei(path, cred)) == 0) {
      end_op();
      return -1;
    }
    ilock(ip);
    if (ip->type == T_DIR && omode != O_RDONLY) {
      iunlockput(ip);
      end_op();
      return -1;
    }
  }

  // Permission is decided here and nowhere else.  An open descriptor
  // is not re-checked on read or write, so changing the mode of a file
  // after open() does not affect a descriptor that is already open.
  // That is POSIX behaviour, and the alternative -- checking at every
  // read and write -- would leave a window in which the permission
  // changes between the check and the use.
  //
  // Truncating is a write, so O_TRUNC asks for ACC_W even when the
  // caller said O_RDONLY.  A directory was forced to O_RDONLY above,
  // so the only bit it can reach here is ACC_R -- which is what
  // listing one requires.
  int need = 0;
  if (!(omode & O_WRONLY))
    need |= ACC_R;
  if (omode & (O_WRONLY | O_RDWR | O_TRUNC))
    need |= ACC_W;

  if (!perm_ok(ip, cred, need)) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  if (ip->type == T_DEVICE && (ip->major < 0 || ip->major >= NDEV)) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  if ((f = filealloc()) == 0 || (fd = fdalloc(f)) < 0) {
    if (f)
      fileclose(f);
    iunlockput(ip);
    end_op();
    return -1;
  }

  if (ip->type == T_DEVICE) {
    f->type = FD_DEVICE;
    f->major = ip->major;
  } else {
    f->type = FD_INODE;
    f->off = 0;
  }
  f->ip = ip;
  f->append = (omode & O_APPEND) != 0;
  f->readable = !(omode & O_WRONLY);
  f->writable = (omode & O_WRONLY) || (omode & O_RDWR);

  if ((omode & O_TRUNC) && ip->type == T_FILE) {
    itrunc(ip);
  }

  iunlock(ip);
  end_op();

  return fd;
}

uint64
sys_mkdir(void)
{
  char path[MAXPATH];
  struct inode *ip;

  begin_op();
  if (argstr(0, path, MAXPATH) < 0 ||
      (ip = create(path, T_DIR, 0, 0, mycred(), 0)) == 0) {
    end_op();
    return -1;
  }
  iunlockput(ip);
  end_op();
  return 0;
}

uint64
sys_mknod(void)
{
  struct inode *ip;
  char path[MAXPATH];
  int major, minor;

  if (myproc()->uid != 0)
    return -1;
  begin_op();
  argint(1, &major);
  argint(2, &minor);
  if ((argstr(0, path, MAXPATH)) < 0 ||
      (ip = create(path, T_DEVICE, major, minor, mycred(), 0)) == 0) {
    end_op();
    return -1;
  }
  iunlockput(ip);
  end_op();
  return 0;
}

uint64
sys_chdir(void)
{
  char path[MAXPATH];
  struct inode *ip;
  struct proc *p = myproc();
  struct cred cred = mycred();

  begin_op();
  if (argstr(0, path, MAXPATH) < 0 || (ip = namei(path, cred)) == 0) {
    end_op();
    return -1;
  }
  ilock(ip);
  if (ip->type != T_DIR) {
    iunlockput(ip);
    end_op();
    return -1;
  }
  // Entering a directory is search (x) on it.  namex() already
  // checked every directory walked through to get here; the last
  // component is never walked through, so its own check is this
  // one.
  if (!perm_ok(ip, cred, ACC_X)) {
    iunlockput(ip);
    end_op();
    return -1;
  }
  iunlock(ip);
  iput(p->cwd);
  end_op();
  p->cwd = ip;
  return 0;
}

uint64
sys_exec(void)
{
  char path[MAXPATH], *argv[MAXARG];
  int i;
  uint64 uargv, uarg;

  argaddr(1, &uargv);
  if (argstr(0, path, MAXPATH) < 0) {
    return -1;
  }
  memset(argv, 0, sizeof(argv));
  for (i = 0;; i++) {
    if (i >= NELEM(argv)) {
      goto bad;
    }
    if (fetchaddr(uargv + sizeof(uint64) * i, (uint64 *)&uarg) < 0) {
      goto bad;
    }
    if (uarg == 0) {
      argv[i] = 0;
      break;
    }
    argv[i] = kalloc();
    if (argv[i] == 0)
      goto bad;
    if (fetchstr(uarg, argv[i], PGSIZE) < 0)
      goto bad;
  }

  int ret = kexec(path, argv);

  for (i = 0; i < NELEM(argv) && argv[i] != 0; i++)
    kfree(argv[i]);

  return ret;

bad:
  for (i = 0; i < NELEM(argv) && argv[i] != 0; i++)
    kfree(argv[i]);
  return -1;
}

uint64
sys_pipe(void)
{
  uint64 fdarray; // user pointer to array of two integers
  struct file *rf, *wf;
  int fd0, fd1;
  struct proc *p = myproc();

  argaddr(0, &fdarray);
  if (pipealloc(&rf, &wf) < 0)
    return -1;
  fd0 = -1;
  if ((fd0 = fdalloc(rf)) < 0 || (fd1 = fdalloc(wf)) < 0) {
    if (fd0 >= 0)
      p->ofile[fd0] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
  if (copyout(p->pagetable, p->sz, fdarray, (char *)&fd0, sizeof(fd0)) < 0 ||
      copyout(p->pagetable, p->sz, fdarray + sizeof(fd0), (char *)&fd1,
              sizeof(fd1)) < 0) {
    p->ofile[fd0] = 0;
    p->ofile[fd1] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
  return 0;
}

uint64
sys_fsinfo(void)
{
  struct proc *p = myproc();
  uint64 addr;
  struct fsstat st;

  argaddr(0, &addr);

  // fsinfo() reads only the superblock and two counters, so no lock is
  // needed -- and none must be held across copyout, which can fault and
  // take kmem.lock.
  fsinfo(&st);
  if (copyout(p->pagetable, p->sz, addr, (char *)&st, sizeof(st)) < 0)
    return -1;
  return 0;
}

// Change the permission bits of a path.
//
// Only the owner, or uid 0, may -- which is why the check reads p->uid
// rather than consulting the file's own permission bits: "may I chmod
// this" is a question about identity, not about read/write/execute.
//
// Only the low nine bits are kept.  The file type lives in ip->type, not
// in mode, so there is nothing else in there to preserve; masking here
// means a caller cannot smuggle type bits in through the mode argument.
uint64
sys_chmod(void)
{
  char path[MAXPATH];
  int pmode;
  struct inode *ip;
  struct proc *p = myproc();

  if (argstr(0, path, MAXPATH) < 0)
    return -1;
  argint(1, &pmode);

  begin_op();
  if ((ip = namei(path, mycred())) == 0) {
    end_op();
    return -1;
  }
  ilock(ip);
  if (p->uid != 0 && p->uid != ip->uid) {
    iunlockput(ip);
    end_op();
    return -1;
  }
  ip->mode = pmode & 0777;
  iupdate(ip);
  iunlockput(ip);
  end_op();
  return 0;
}

// Hand a file to another identity.
//
// uid 0 only, in both directions: a process that could give a file away
// could shed the permissions it is held to, and one that could take a
// file could seize one it was never granted.  The bounds are checked
// before the privilege test so that an impossible uid is rejected for
// anyone, and so that nothing wider than 16 bits can be written into
// the field on disk.
uint64
sys_chown(void)
{
  char path[MAXPATH];
  int uid, gid;
  struct inode *ip;

  if (argstr(0, path, MAXPATH) < 0)
    return -1;
  argint(1, &uid);
  argint(2, &gid);
  if (uid < 0 || uid > 65535 || gid < 0 || gid > 65535)
    return -1;
  if (myproc()->uid != 0)
    return -1;

  begin_op();
  if ((ip = namei(path, mycred())) == 0) {
    end_op();
    return -1;
  }
  ilock(ip);
  ip->uid = uid;
  ip->gid = gid;
  iupdate(ip);
  iunlockput(ip);
  end_op();
  return 0;
}