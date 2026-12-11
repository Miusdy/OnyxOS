// pwd: print the absolute path of the working directory.
//
// There is no getcwd() system call and the shell keeps no path string, so
// the path is rebuilt from directory identities: stat "." for the current
// (dev, ino), stat ".." for its parent, then scan the parent for the entry
// whose inode is the current one.  Repeat upwards until a directory is its
// own parent, which is the root.
//
// Nothing here changes the working directory, and at most one directory fd
// is open at a time.  Every step is checked: an unlinked working
// directory, a parent that cannot be opened or read, an entry that cannot
// be found, a read error, a path that does not fit in MAXPATH, or a walk
// that stops making progress all fail with a diagnostic and exit status 1
// instead of printing a guess.
//
// This program links only the syscall stubs (see the Makefile): the image
// has little room, and it needs nothing from the library beyond
// open/read/close/fstat/write.  A program linked that way must keep its
// data on the stack: the kernel does not set gp for user processes, so
// gp-relative access to static data faults.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fs.h"
#include "kernel/param.h"
#include "kernel/fcntl.h"
#include "user/user.h"

static int
slen(const char *s)
{
  int n = 0;

  while (s[n])
    n++;
  return n;
}

static void
copy(char *dst, const char *src, int n)
{
  int i;

  for (i = 0; i < n; i++)
    dst[i] = src[i];
}

// Write the whole buffer, retrying short writes.
static int
put(int fd, const char *buf, int n)
{
  int r;

  while (n > 0) {
    r = write(fd, buf, n);
    if (r <= 0)
      return -1;
    buf += r;
    n -= r;
  }
  return 0;
}

static void
fail(const char *what, const char *detail)
{
  put(2, "pwd: ", 5);
  put(2, what, slen(what));
  if (detail) {
    put(2, " ", 1);
    put(2, detail, slen(detail));
  }
  put(2, "\n", 1);
  exit(1);
}

// stat() without the library: open, fstat, close.
static int
statpath(const char *p, struct stat *st)
{
  int fd = open(p, O_RDONLY), r;

  if (fd < 0)
    return -1;
  r = fstat(fd, st);
  close(fd);
  return r;
}

// out = a + b + c, or -1 when the result would not fit in MAXPATH.
static int
join3(char *out, const char *a, const char *b, const char *c)
{
  int la = slen(a), lb = slen(b), lc = slen(c);

  if (la + lb + lc + 1 > MAXPATH)
    return -1;
  copy(out, a, la);
  copy(out + la, b, lb);
  copy(out + la + lb, c, lc + 1);
  return 0;
}

// Put "/name" in front of the path collected so far.
static int
prepend(char *path, int *pathlen, const char *name, int len)
{
  int i;

  if (*pathlen + 1 + len + 1 > MAXPATH)
    return -1;
  // Shift what is already there right, NUL included, then write the new
  // part into the space that opened up.
  for (i = *pathlen; i >= 0; i--)
    path[i + 1 + len] = path[i];
  path[0] = '/';
  copy(path + 1, name, len);
  *pathlen += 1 + len;
  return 0;
}

int
main(int argc, char *argv[])
{
  struct stat start, cur, parent, st, again;
  struct dirent de;
  // Everything lives on the stack: see the note at the top about gp.
  char up[MAXPATH];   // "../" repeated: reaches the parent being scanned
  char path[MAXPATH]; // the answer, built from the inside out
  char parentpath[MAXPATH], cand[MAXPATH], next[MAXPATH], name[DIRSIZ + 1];
  int fd, n, len, found, pathlen = 0;

  // Exit status contract (batch 21): 0 success, 1 failure, 2 usage.
  if (argc > 1) {
    put(2, "Usage: pwd\n", 11);
    exit(2);
  }

  up[0] = 0;
  path[0] = 0;

  if (statpath(".", &start) < 0)
    fail("cannot stat .", 0);
  cur = start;

  for (;;) {
    if (join3(parentpath, up, "..", "") < 0)
      fail("path too long", 0);
    if (statpath(parentpath, &parent) < 0)
      fail("cannot stat", parentpath);
    // A directory that is its own parent is the root: nothing left to
    // name.  This is also what stops a walk that makes no progress.
    if (parent.dev == cur.dev && parent.ino == cur.ino)
      break;

    if ((fd = open(parentpath, O_RDONLY)) < 0)
      fail("cannot open", parentpath);

    found = 0;
    for (;;) {
      // Zero is a clean end of directory, a negative value is a read
      // error, and anything shorter than one entry is a truncated
      // directory.  Only the first is a normal end.
      n = read(fd, &de, sizeof(de));
      if (n == 0)
        break;
      if (n < 0 || n != sizeof(de)) {
        close(fd);
        fail("read error on", parentpath);
      }
      if (de.inum == 0)
        continue;
      // Names are not NUL-terminated when they fill DIRSIZ.
      copy(name, de.name, DIRSIZ);
      name[DIRSIZ] = 0;
      len = slen(name);
      // "." and ".." never name the directory being looked for.
      if (len == 0 ||
          (name[0] == '.' && (len == 1 || (len == 2 && name[1] == '.'))))
        continue;
      if (join3(cand, up, "../", name) < 0) {
        close(fd);
        fail("path too long", 0);
      }
      // An entry that cannot be stat'ed simply does not match; if the
      // real one is among them, the walk fails below instead of guessing.
      if (statpath(cand, &st) == 0 && st.dev == cur.dev && st.ino == cur.ino) {
        found = 1;
        break;
      }
    }
    close(fd);

    if (!found)
      fail("cannot find this directory in", parentpath);
    if (prepend(path, &pathlen, name, len) < 0)
      fail("path too long", 0);

    cur = parent;
    if (join3(next, up, "../", "") < 0)
      fail("path too long", 0);
    copy(up, next, slen(next) + 1);
  }

  // The walk never changes the working directory, so "." must still be
  // what it was; if the tree changed under it, the answer is not reliable.
  if (statpath(".", &again) < 0 || again.dev != start.dev ||
      again.ino != start.ino)
    fail("the working directory changed during the walk", 0);

  if (pathlen == 0) {
    if (put(1, "/\n", 2) < 0)
      fail("write error", 0);
  } else if (put(1, path, pathlen) < 0 || put(1, "\n", 1) < 0) {
    fail("write error", 0);
  }
  exit(0);
}
