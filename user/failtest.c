// failtest: exercise the error paths that failctl can force.
//
// Each case arms one point, drives a path that must go through it, then checks
// that the injection expired by itself and that nothing leaked.

#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "kernel/sysinfo.h"
#include "user/user.h"

static struct sysinfo si;
static char chk[4096];

static void
fail(char *what)
{
  printf("failtest: FAIL %s\n", what);
  exit(1);
}

static uint64
memfree(void)
{
  if (sysinfo(&si) < 0)
    fail("sysinfo");
  return si.mem_free;
}

static void
off(char *name)
{
  if (failctl(name, 0, 0, 0) < 0)
    fail("disarm");
}

// A failed operation must not leave a broken file system behind: run the
// kernel invariant checker (including the page-table audit) and demand a
// clean report.
static void
check_clean(char *what)
{
  int n = kcheck(chk, sizeof(chk) - 1);

  if (n != 0) {
    printf("failtest: check after %s:\n%s\n", what, chk);
    fail("kernel invariants broken after injected failure");
  }
}

static void
unlink_quiet(char *path)
{
  if (unlink(path) < 0)
    fail("cleanup unlink");
}

int
main(void)
{
  int fds[2], pid, st;
  uint64 base;

  base = memfree();

  // 1. kalloc: pipe() needs a page, so it must fail exactly once.
  if (failctl("kalloc", 0, 1, getpid()) < 0)
    fail("arm kalloc");
  if (pipe(fds) == 0)
    fail("pipe succeeded under kalloc injection");
  if (pipe(fds) < 0)
    fail("kalloc injection did not expire");
  close(fds[0]);
  close(fds[1]);

  // 2. copyout: sysinfo has to copy its struct out, so it returns -1.
  if (failctl("copyout", 0, 1, getpid()) < 0)
    fail("arm copyout");
  if (sysinfo(&si) == 0)
    fail("sysinfo succeeded under copyout injection");
  if (sysinfo(&si) < 0)
    fail("copyout injection did not expire");

  // 3. skip: the first call is let through, the second fails.
  if (failctl("copyout", 1, 1, getpid()) < 0)
    fail("arm skip");
  if (sysinfo(&si) < 0)
    fail("skip did not let the first call through");
  if (sysinfo(&si) == 0)
    fail("skip did not inject on the second call");
  if (sysinfo(&si) < 0)
    fail("skip injection did not expire");

  // 4. pid filter: armed for an unrelated pid, another process is unaffected.
  if (failctl("copyout", 0, 1, getpid() + 1000) < 0)
    fail("arm filter");
  pid = fork();
  if (pid == 0)
    exit(sysinfo(&si) < 0 ? 1 : 0);
  if (pid < 0)
    fail("fork");
  if (wait(&st) != pid || st != 0)
    fail("pid filter leaked into another process");
  if (failctl("copyout", 0, 1, getpid()) < 0)
    fail("arm disarm test");
  off("copyout");
  if (sysinfo(&si) < 0)
    fail("explicit disarm");

  // 5. unknown name.
  if (failctl("nope", 0, 1, 0) == 0)
    fail("unknown name accepted");

  // 6. writei on a regular write: the syscall fails once, changes nothing,
  // and the next write succeeds.
  {
    int f = open("/failtest-w", O_CREATE | O_RDWR);

    if (f < 0)
      fail("create failtest-w");
    if (write(f, "abc", 3) != 3)
      fail("baseline write");
    if (failctl("writei", 0, 1, getpid()) < 0)
      fail("arm writei");
    if (write(f, "xyz", 3) != -1)
      fail("write succeeded under writei injection");
    if (write(f, "ok", 2) != 2)
      fail("writei injection did not expire");
    close(f);
    unlink_quiet("/failtest-w");
    check_clean("writei on write");
  }

  // 7. writei during create: dirlink fails, create must free the new inode
  // and leave no name behind.
  if (failctl("writei", 0, 1, getpid()) < 0)
    fail("arm writei for create");
  if (open("/failtest-w2", O_CREATE | O_RDWR) >= 0)
    fail("create succeeded under writei injection");
  if (open("/failtest-w2", O_RDONLY) >= 0)
    fail("failed create left a name behind");
  {
    int f = open("/failtest-w2", O_CREATE | O_RDWR);
    if (f < 0)
      fail("writei injection did not expire for create");
    close(f);
  }
  unlink_quiet("/failtest-w2");
  check_clean("writei on create");

  // 8. dirlink on create: the lookup/allocate path runs, dirlink returns -1
  // before writing, and cleanup must leave neither name nor inode.
  if (failctl("dirlink", 0, 1, getpid()) < 0)
    fail("arm dirlink");
  if (open("/failtest-d", O_CREATE | O_RDWR) >= 0)
    fail("create succeeded under dirlink injection");
  if (open("/failtest-d", O_RDONLY) >= 0)
    fail("failed create left a name behind");
  {
    int f = open("/failtest-d", O_CREATE | O_RDWR);
    if (f < 0)
      fail("dirlink injection did not expire");
    close(f);
  }
  unlink_quiet("/failtest-d");
  check_clean("dirlink on create");

  // 9. dirlink on mkdir: the first dot entry fails, so the new directory
  // must be rolled back completely.
  if (failctl("dirlink", 0, 1, getpid()) < 0)
    fail("arm dirlink for mkdir");
  if (mkdir("/failtest-dir") == 0)
    fail("mkdir succeeded under dirlink injection");
  if (open("/failtest-dir", O_RDONLY) >= 0)
    fail("failed mkdir left a directory behind");
  if (mkdir("/failtest-dir") < 0)
    fail("dirlink injection did not expire for mkdir");
  unlink_quiet("/failtest-dir");
  check_clean("dirlink on mkdir");

  // 10. log_commit: the commit is deferred before any log write, the
  // transaction stays pending, and the next FS operation commits it.  A
  // read-only open has no logged blocks and must not consume the injection.
  {
    int f = open("/failtest-lc", O_CREATE | O_RDWR);
    char buf[16];
    int n;

    if (f < 0)
      fail("create failtest-lc");
    if (write(f, "base", 4) != 4)
      fail("baseline write failtest-lc");
    close(f);
    if (failctl("log_commit", 0, 1, getpid()) < 0)
      fail("arm log_commit");
    if ((f = open("/failtest-lc", O_RDONLY)) < 0)
      fail("read-only open under log_commit");
    close(f);
    if ((f = open("/failtest-lc", O_WRONLY | O_APPEND)) < 0)
      fail("open for write under log_commit");
    if (write(f, "more", 4) != 4)
      fail("write with deferred commit");
    check_clean("log_commit deferred");
    if (write(f, "tail", 4) != 4)
      fail("write after deferred commit");
    close(f);
    if ((f = open("/failtest-lc", O_RDONLY)) < 0)
      fail("reopen failtest-lc");
    n = read(f, buf, sizeof(buf) - 1);
    close(f);
    if (n != 12)
      fail("size after deferred commit");
    buf[n] = 0;
    if (strcmp(buf, "basemoretail") != 0)
      fail("content after deferred commit");
    unlink_quiet("/failtest-lc");
    check_clean("log_commit retried");
  }

  // 11. log_commit + sync: sync flushes the deferred transaction instead of
  // returning while it is still pending.
  {
    int f = open("/failtest-lc2", O_CREATE | O_RDWR);
    char buf[16];
    int n;

    if (f < 0)
      fail("create failtest-lc2");
    if (write(f, "one", 3) != 3)
      fail("baseline write failtest-lc2");
    close(f);
    if (failctl("log_commit", 0, 1, getpid()) < 0)
      fail("arm log_commit for sync");
    if ((f = open("/failtest-lc2", O_WRONLY | O_APPEND)) < 0)
      fail("open failtest-lc2 for write");
    if (write(f, "two", 3) != 3)
      fail("write with deferred commit before sync");
    check_clean("log_commit deferred before sync");
    if (sync() != 0)
      fail("sync failed");
    check_clean("log_commit flushed by sync");
    close(f);
    if ((f = open("/failtest-lc2", O_RDONLY)) < 0)
      fail("reopen failtest-lc2");
    n = read(f, buf, sizeof(buf) - 1);
    close(f);
    if (n != 6)
      fail("size after sync");
    buf[n] = 0;
    if (strcmp(buf, "onetwo") != 0)
      fail("content after sync");
    unlink_quiet("/failtest-lc2");
    check_clean("log_commit after sync cleanup");
  }

  if (memfree() < base)
    fail("memory leaked after the injected failures");

  printf("failtest: OK (11 cases)\n");
  exit(0);
}
