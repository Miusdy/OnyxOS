// failtest: exercise the error paths that failctl can force.
//
// Each case arms one point, drives a path that must go through it, then checks
// that the injection expired by itself and that nothing leaked.

#include "kernel/types.h"
#include "kernel/sysinfo.h"
#include "user/user.h"

static struct sysinfo si;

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

  if (memfree() < base)
    fail("memory leaked after the injected failures");

  printf("failtest: OK (5 cases)\n");
  exit(0);
}
