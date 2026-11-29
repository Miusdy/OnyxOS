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

static struct prof_rec table[PROF_SLOTS];
static uchar used[PROF_SLOTS];
static struct spinlock lock;
static int on;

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

// Enable, disable or clear the table.  Root only: sampling every process
// would make one user's activity visible to another.
//
// The pid argument belongs to the documented protocol but is ignored:
// filtering happens in user space.  Starting the sampler "for this child"
// would race with the child already running, and the trace facility already
// solves the same problem the same way.
int
profctl(int op, int pid)
{
  struct proc *p = myproc();

  (void)pid;
  if (p == 0 || p->uid != 0)
    return -1;

  acquire(&lock);
  switch (op) {
  case PROF_START:
    __atomic_store_n(&on, 1, __ATOMIC_RELAXED);
    break;
  case PROF_STOP:
    __atomic_store_n(&on, 0, __ATOMIC_RELAXED);
    break;
  case PROF_CLEAR:
    memset(table, 0, sizeof(table));
    memset(used, 0, sizeof(used));
    break;
  default:
    release(&lock);
    return -1;
  }
  release(&lock);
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
