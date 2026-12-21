// Sampling profiler: one PC per timer tick, merged into a fixed hash table.
//
// This is a diagnostic, not an audit.  Collisions are merged, the sampling
// period is one 100 ms tick, and no call stack is recorded: the output
// answers "which function is the time going to", not "who called it".

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "prof.h"

// The timer interrupt period is 1,000,000 time units (about 100 ms on
// QEMU virt's 10 MHz timebase); one microsecond is 10 units.  The interval
// is only a sampling period: ticks, u_ticks/k_ticks and yielding still
// happen on the 100 ms boundary.
#define TICK_TIME   1000000ULL
#define TIME_PER_US 10ULL

static struct prof_rec table[PROF_SLOTS];
static uchar used[PROF_SLOTS];
static struct spinlock lock;
static int on;
static uint64 interval = TICK_TIME;

void
prof_init(void)
{
  initlock(&lock, "prof");
}

// Called from clockintr() on every hart.  With profiling off this costs one
// load and one branch, which is what the default path is allowed to pay.
void
prof_sample(uint64 pc, int pid, int mode)
{
  uint64 h, i, n;

  if (!__atomic_load_n(&on, __ATOMIC_RELAXED) || pid <= 0)
    return;

  // Mix the low PC bits with the pid so that two processes running the same
  // function land in different slots.
  h = (pc >> 2) ^ ((uint64)pid * 2654435761u) ^ (uint64)mode;
  i = h & (PROF_SLOTS - 1);

  acquire(&lock);
  if (!__atomic_load_n(&on, __ATOMIC_RELAXED)) {
    release(&lock);
    return;
  }
  for (n = 0; n < PROF_SLOTS; n++) {
    uint64 k = (i + n) & (PROF_SLOTS - 1);

    if (!used[k]) {
      used[k] = 1;
      table[k].pc = pc;
      table[k].pid = pid;
      table[k].count = 1;
      table[k].mode = mode;
      break;
    }
    if (table[k].pc == pc && table[k].pid == pid && table[k].mode == mode) {
      table[k].count++;
      break;
    }
  }
  release(&lock);
}

// Sampling period in time units, or 0 while sampling is off.  Called from
// the timer interrupt; with profiling off this is one relaxed load and a
// branch, the same cost the default path paid before.
uint64
prof_period(void)
{
  if (!__atomic_load_n(&on, __ATOMIC_RELAXED))
    return 0;
  return __atomic_load_n(&interval, __ATOMIC_RELAXED);
}

// Enable, disable, clear or reconfigure the table.  Root only: sampling
// every process would make one user's activity visible to another.
//
// The second argument is the target pid for the documented protocol (the
// kernel ignores it for start/stop/clear; filtering happens in user space)
// and the interval in microseconds for PROF_RATE.  Starting the sampler
// "for this child" would race with the child already running, and the
// trace facility already solves the same problem the same way.
int
profctl(int op, int pid)
{
  struct proc *p = myproc();
  int rearm = 0;

  if (p == 0 || p->uid != 0)
    return -1;

  acquire(&lock);
  switch (op) {
  case PROF_START:
    __atomic_store_n(&on, 1, __ATOMIC_RELAXED);
    rearm = 1;
    break;
  case PROF_STOP:
    __atomic_store_n(&on, 0, __ATOMIC_RELAXED);
    rearm = 1;
    break;
  case PROF_CLEAR:
    memset(table, 0, sizeof(table));
    memset(used, 0, sizeof(used));
    break;
  case PROF_RATE:
    if (pid == 0)
      __atomic_store_n(&interval, TICK_TIME, __ATOMIC_RELAXED);
    else if (pid < PROF_MIN_US || pid > PROF_MAX_US) {
      release(&lock);
      return -1;
    } else
      __atomic_store_n(&interval, (uint64)pid * TIME_PER_US, __ATOMIC_RELAXED);
    rearm = 1;
    break;
  default:
    release(&lock);
    return -1;
  }
  release(&lock);
  if (rearm)
    timer_rearm();
  return 0;
}

// Copy up to max records to user space and return how many were written.
// The copy is done in batches so that no spinlock is held across copyout;
// the result is an approximate snapshot: a count may grow between batches.
int
profdump(uint64 ubuf, int max)
{
  struct prof_rec batch[16];
  struct proc *p = myproc();
  int done = 0, k = 0, n, i;

  if (p == 0 || p->uid != 0)
    return -1;
  if (max <= 0)
    return 0;
  if (max > PROF_SLOTS)
    max = PROF_SLOTS;

  while (k < PROF_SLOTS && done < max) {
    n = 0;
    acquire(&lock);
    while (k < PROF_SLOTS && n < 16) {
      if (used[k])
        batch[n++] = table[k];
      k++;
    }
    release(&lock);

    if (n == 0)
      break;
    if (n > max - done)
      n = max - done;
    for (i = 0; i < n; i++)
      if (copyout(p->pagetable, p->sz,
                  ubuf + (done + i) * sizeof(struct prof_rec),
                  (char *)&batch[i], sizeof(batch[i])) < 0)
        return -1;
    done += n;
  }
  return done;
}
