// proftest: self-check for the sampling profiler.
//
// Three claims can be checked from user space:
//   1. samples are attributed to the running process and split by mode -- a
//      user-mode loop yields user samples, a getpid() loop yields kernel
//      samples;
//   2. after `stop' the table stops changing;
//   3. clearing empties the table and an unknown operation is rejected.

#include "kernel/types.h"
#include "kernel/prof.h"
#include "user/user.h"

#define MAXREC 256

static struct prof_rec recs[MAXREC];

static void
fail(char *what)
{
  printf("proftest: FAIL %s\n", what);
  exit(1);
}

// Sum of every count in the table, across all processes.
static int
total(void)
{
  int n, i, sum = 0;

  n = profdump(recs, MAXREC);
  if (n < 0)
    fail("dump failed");
  for (i = 0; i < n; i++)
    sum += recs[i].count;
  return sum;
}

// Business in user mode: the inner loop never enters the kernel, so ticks
// that arrive here sample user PCs.
static void
spin(int secs)
{
  int t0 = uptime();
  volatile uint64 acc = 0;
  int i;

  while (uptime() - t0 < secs * 10)
    for (i = 0; i < 20000; i++)
      acc += i;
  (void)acc;
}

// Business in the kernel: every iteration enters and leaves a syscall, so
// ticks that arrive here sample kernel PCs.
static void
syscalls(int secs)
{
  int t0 = uptime();
  int i;

  while (uptime() - t0 < secs * 10)
    for (i = 0; i < 5000; i++)
      getpid();
}

int
main(void)
{
  int pid = getpid(), n, i, usr = 0, ker = 0, s1, s2;

  if (profctl(9, 0) != -1)
    fail("unknown op accepted");
  if (profctl(PROF_CLEAR, 0) < 0)
    fail("clear");
  if (profdump(recs, MAXREC) != 0)
    fail("clear left records");
  if (profctl(PROF_START, 0) < 0)
    fail("start");

  spin(2);
  syscalls(2);

  if (profctl(PROF_STOP, 0) < 0)
    fail("stop");

  n = profdump(recs, MAXREC);
  if (n <= 0)
    fail("no records after sampling");
  for (i = 0; i < n; i++) {
    if (recs[i].pid != pid)
      continue;
    if (recs[i].mode == PROF_USER)
      usr += recs[i].count;
    else
      ker += recs[i].count;
  }
  printf("proftest: own samples user %d kernel %d, %d records\n", usr, ker, n);
  if (usr == 0)
    fail("no user-mode samples");
  if (ker == 0)
    fail("no kernel-mode samples");

  s1 = total();
  spin(1);
  s2 = total();
  if (s1 != s2)
    fail("sampling continued after stop");

  printf("proftest: OK (%d samples, table frozen after stop)\n", s1);
  exit(0);
}
