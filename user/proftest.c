// proftest: self-check for the sampling profiler.
//
// Four claims can be checked from user space:
//   1. samples are attributed to the running process and split by mode -- a
//      user-mode loop yields user samples, a getpid() loop yields kernel
//      samples;
//   2. after `stop' the table stops changing;
//   3. clearing empties the table and an unknown operation is rejected;
//   4. a finer sampling interval (PROF_RATE) yields many more samples in a
//      short run without inflating u_ticks/k_ticks, and invalid intervals
//      are rejected.

#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/prof.h"
#include "user/user.h"

#define MAXREC 256

static struct prof_rec recs[MAXREC];
static struct psinfo ps[NPROC];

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

// Spin in user mode until the 100 ms tick counter advances by `n' ticks.
static void
spin_ticks(int n)
{
  int t0 = uptime();
  volatile uint64 acc = 0;
  int i;

  while (uptime() - t0 < n)
    for (i = 0; i < 20000; i++)
      acc += i;
  (void)acc;
}

// Read this process's u_ticks + k_ticks from psinfo.
static uint64
myticks(void)
{
  int n = psinfo(ps, NPROC), i, pid = getpid();

  if (n < 0)
    fail("psinfo failed");
  for (i = 0; i < n; i++)
    if (ps[i].pid == pid)
      return ps[i].u_ticks + ps[i].k_ticks;
  fail("own process missing from psinfo");
  return 0;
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
  int fine = 0, elapsed;
  uint64 t0, t1;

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

  // Invalid sampling intervals are refused and leave the rate alone.
  if (profctl(PROF_RATE, PROF_MIN_US - 1) != -1)
    fail("interval below minimum accepted");
  if (profctl(PROF_RATE, PROF_MAX_US + 1) != -1)
    fail("interval above maximum accepted");

  // A 1 ms interval over about two ticks must produce far more samples
  // than the two default ticks would, while u_ticks/k_ticks still advance
  // at the 100 ms tick rate.
  if (profctl(PROF_CLEAR, 0) < 0 || profctl(PROF_RATE, 1000) < 0)
    fail("arm fine rate");
  t0 = myticks();
  elapsed = uptime();
  if (profctl(PROF_START, 0) < 0)
    fail("start fine");
  spin_ticks(2);
  if (profctl(PROF_STOP, 0) < 0)
    fail("stop fine");
  elapsed = uptime() - elapsed;
  t1 = myticks();
  if (t1 - t0 > (uint64)elapsed + 2)
    fail("fine sampling inflated CPU ticks");
  n = profdump(recs, MAXREC);
  if (n < 0)
    fail("dump fine");
  for (i = 0; i < n; i++)
    if (recs[i].pid == pid)
      fine += recs[i].count;
  printf("proftest: fine 1ms interval gave %d samples over %d ticks "
         "(ticks charged %lu)\n",
         fine, elapsed, (uint64)(t1 - t0));
  if (fine < 30)
    fail("fine interval produced too few samples");
  if (profctl(PROF_RATE, 0) < 0)
    fail("reset rate");

  printf("proftest: OK (%d samples, fine %d, table frozen after stop)\n", s1,
         fine);
  exit(0);
}
