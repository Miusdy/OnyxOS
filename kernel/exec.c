#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
// For the ACC_* permission bits: exec asks whether the file may be
// executed (see the check in kexec()).
#include "fs.h"
// For struct inode: a script is recognised by reading its first bytes
// from the inode directly, before any program is loaded.
#include "sleeplock.h"
#include "file.h"
#include "stat.h"
#include "elf.h"

// A file whose first two bytes are "#!" is a script: exec runs the
// interpreter named on that first line instead, with the script path as
// the first argument and the caller's remaining arguments after it.  Only
// one level is resolved; an interpreter that is itself a script is not an
// ELF file, so kexec_elf() rejects it.
#define SHEBANG_LINE 128 // bytes of the first line that are examined
#define SHEBANG_ARG  64  // bytes available for the optional argument

static int kexec_elf(char *path, char **argv);
static int loadseg(pde_t *, uint64, struct inode *, uint, uint);

// map ELF permissions to PTE permission bits.
int
flags2perm(int flags)
{
  int perm = 0;
  if (flags & 0x1)
    perm = PTE_X;
  if (flags & 0x2)
    perm |= PTE_W;
  return perm;
}

// Read the first line of path.  Returns 1 when the file is a script,
// filling interp with the interpreter path and arg with the optional
// single argument (empty when the line has none); 0 when the file is not
// a script, in which case kexec_elf() decides what happens to it; and -1
// when it is a script that may not be run.
static int
shebang(char *path, char *line, char *interp, char *arg)
{
  struct inode *ip;
  char *s, *e;
  int n, i, newline = 0;

  begin_op();
  if ((ip = namei(path, mycred())) == 0) {
    end_op();
    return 0; // kexec_elf() reports the missing file
  }
  ilock(ip);
  // Only a regular file can be a script, and it has to be executable in
  // its own right before a single byte of it is read.
  if (ip->type != T_FILE || ip->size < 2 || !perm_ok(ip, mycred(), ACC_X)) {
    iunlockput(ip);
    end_op();
    return 0;
  }
  n = ip->size < SHEBANG_LINE ? ip->size : SHEBANG_LINE;
  if (readi(ip, 0, (uint64)line, 0, n) != n) {
    iunlockput(ip);
    end_op();
    return 0;
  }
  iunlockput(ip);
  end_op();
  line[n] = 0;

  if (line[0] != '#' || line[1] != '!')
    return 0;

  for (i = 0; i < n; i++)
    if (line[i] == '\n') {
      newline = 1;
      break;
    }
  // A first line that does not end inside the examined window cannot be
  // told apart from a truncated one, so it is refused rather than cut.
  if (!newline && n == SHEBANG_LINE)
    return -1;

  s = line + 2;
  while (*s == ' ' || *s == '\t')
    s++;
  e = s;
  while (*e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\r')
    e++;
  // The interpreter has to be an absolute path: a relative one would be
  // resolved against a directory this call does not control.
  if (e == s || *s != '/' || e - s >= MAXPATH)
    return -1;
  memmove(interp, s, e - s);
  interp[e - s] = 0;

  // Everything left on the line, trimmed, is one optional argument.
  s = e;
  while (*s == ' ' || *s == '\t')
    s++;
  e = s;
  while (*e && *e != '\n' && *e != '\r')
    e++;
  while (e > s && (e[-1] == ' ' || e[-1] == '\t'))
    e--;
  if (e - s >= SHEBANG_ARG)
    return -1;
  memmove(arg, s, e - s);
  arg[e - s] = 0;
  return 1;
}

//
// the implementation of the exec() system call
//
int
kexec(char *path, char **argv)
{
  char *page, *interp, *arg, *line, **nargv;
  int n, i, j, ret;

  // One page holds everything a script needs: the interpreter path, the
  // optional argument, the argv built for the interpreter and the bytes
  // of the first line.
  if ((page = kalloc()) == 0)
    return -1;
  interp = page;
  arg = page + MAXPATH;
  nargv = (char **)(page + MAXPATH + SHEBANG_ARG);
  line = page + MAXPATH + SHEBANG_ARG + MAXARG * sizeof(char *);

  n = shebang(path, line, interp, arg);
  if (n <= 0) {
    ret = n < 0 ? -1 : kexec_elf(path, argv);
    kfree(page);
    return ret;
  }

  // The interpreter gets its own path, the optional argument, the script
  // path, and then the caller's arguments without argv[0].
  j = 0;
  nargv[j++] = interp;
  if (arg[0])
    nargv[j++] = arg;
  nargv[j++] = path;
  for (i = 1; argv && argv[i]; i++) {
    if (j >= MAXARG - 1) {
      kfree(page);
      return -1;
    }
    nargv[j++] = argv[i];
  }
  nargv[j] = 0;

  // An interpreter that is itself a script is not an ELF file, so this
  // fails there: only one level of "#!" is resolved.
  ret = kexec_elf(interp, nargv);
  kfree(page);
  return ret;
}

//
// load path as an ELF program; this is kexec() once a script has been
// resolved to its interpreter
//
static int
kexec_elf(char *path, char **argv)
{
  char *s, *last;
  int i, off;
  uint64 argc, sz = 0, sp, ustack[MAXARG], stackbase;
  struct elfhdr elf;
  struct inode *ip;
  struct proghdr ph;
  pagetable_t pagetable = 0, oldpagetable;
  struct proc *p = myproc();

  begin_op();

  // Open the executable file.
  // kexec() acts for the process that called exec(), so the
  // identity to look the path up with is its own.
  if ((ip = namei(path, mycred())) == 0) {
    end_op();
    return -1;
  }
  ilock(ip);

  // Execute permission, before a single byte of the file is read.
  // kexec() runs on behalf of the process that called exec(), which
  // is the only actor there is, so the identity is its own.  This is
  // also the one place uid 0 is not exempt: a file with no x bit in
  // any class is not a program, and running one has to fail.
  if (!perm_ok(ip, mycred(), ACC_X))
    goto bad;

  // Read the ELF header.
  if (readi(ip, 0, (uint64)&elf, 0, sizeof(elf)) != sizeof(elf))
    goto bad;

  // Is this really an ELF file?
  if (elf.magic != ELF_MAGIC)
    goto bad;

  if ((pagetable = proc_pagetable(p)) == 0)
    goto bad;

  // Load program into memory.
  for (i = 0, off = elf.phoff; i < elf.phnum; i++, off += sizeof(ph)) {
    if (readi(ip, 0, (uint64)&ph, off, sizeof(ph)) != sizeof(ph))
      goto bad;
    if (ph.type != ELF_PROG_LOAD)
      continue;
    if (ph.memsz < ph.filesz)
      goto bad;
    if (ph.vaddr + ph.memsz < ph.vaddr ||
        ph.vaddr + ph.memsz > TRAPFRAME - (USERSTACK + 1) * PGSIZE)
      goto bad;
    if (ph.vaddr % PGSIZE != 0)
      goto bad;
    uint64 sz1;
    if ((sz1 = uvmalloc(pagetable, sz, ph.vaddr + ph.memsz,
                        flags2perm(ph.flags))) == 0)
      goto bad;
    sz = sz1;
    if (loadseg(pagetable, ph.vaddr, ip, ph.off, ph.filesz) < 0)
      goto bad;
  }
  iunlockput(ip);
  end_op();
  ip = 0;

  p = myproc();
  uint64 oldsz = p->sz;

  // Allocate some pages at the next page boundary.
  // Make the first inaccessible as a stack guard.
  // Use the rest as the user stack.
  sz = PGROUNDUP(sz);
  uint64 sz1;
  if ((sz1 = uvmalloc(pagetable, sz, sz + (USERSTACK + 1) * PGSIZE, PTE_W)) ==
      0)
    goto bad;
  sz = sz1;
  uvmclear(pagetable, sz - (USERSTACK + 1) * PGSIZE);
  sp = sz;
  stackbase = sp - USERSTACK * PGSIZE;

  // Copy argument strings into new stack, remember their
  // addresses in ustack[].
  for (argc = 0; argv[argc]; argc++) {
    sp -= strlen(argv[argc]) + 1;
    sp -= sp % 16; // riscv sp must be 16-byte aligned
    if (sp < stackbase)
      goto bad;
    if (copyout(pagetable, sz, sp, argv[argc], strlen(argv[argc]) + 1) < 0)
      goto bad;
    ustack[argc] = sp;
  }
  ustack[argc] = 0;

  // push a copy of ustack[], the array of argv[] pointers.
  sp -= (argc + 1) * sizeof(uint64);
  sp -= sp % 16;
  if (sp < stackbase)
    goto bad;
  if (copyout(pagetable, sz, sp, (char *)ustack, (argc + 1) * sizeof(uint64)) <
      0)
    goto bad;

  // a0 and a1 contain arguments to user main(argc, argv)
  // argc is returned via the system call return
  // value, which goes in a0.
  p->trapframe->a1 = sp;

  // Save program name for debugging.
  for (last = s = path; *s; s++)
    if (*s == '/')
      last = s + 1;
  safestrcpy(p->name, last, sizeof(p->name));

  // Commit to the user image.
  vmaclear(p);
  acquire(&p->lock);
  oldpagetable = p->pagetable;
  p->pagetable = pagetable;
  p->sz = sz;
  p->trapframe->epc = elf.entry; // initial program counter = ulib.c:start()
  p->trapframe->sp = sp;         // initial stack pointer
  for (i = 1; i <= NSIG; i++)
    if (p->sighandlers[i] != (uint64)-1)
      p->sighandlers[i] = 0;
  p->sigframe_active = 0;
  release(&p->lock);
  proc_freepagetable(oldpagetable, oldsz);

  return argc; // this ends up in a0, the first argument to main(argc, argv)

bad:
  if (pagetable)
    proc_freepagetable(pagetable, sz);
  if (ip) {
    iunlockput(ip);
    end_op();
  }
  return -1;
}

// Load an ELF program segment into pagetable at virtual address va.
// va must be page-aligned
// and the pages from va to va+sz must already be mapped.
// Returns 0 on success, -1 on failure.
static int
loadseg(pagetable_t pagetable, uint64 va, struct inode *ip, uint offset,
        uint sz)
{
  uint i, n;
  uint64 pa;

  for (i = 0; i < sz; i += PGSIZE) {
    pa = walkaddr(pagetable, va + i);
    if (pa == 0)
      panic("loadseg: address should exist");
    if (sz - i < PGSIZE)
      n = sz - i;
    else
      n = PGSIZE;
    if (readi(ip, 0, (uint64)pa, offset + i, n) != n)
      return -1;
  }

  return 0;
}
