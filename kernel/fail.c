// Fault injection: make a named kernel path fail on purpose.
//
// The hot path is the `fail_active' test at the top of fail_hit(), which is one
// relaxed load and a branch when nothing is armed.  Configuration is protected
// by a spinlock; fail_hit() takes the same lock only when something is armed.

#include "types.h"
#include "param.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "fail.h"

static struct failpoint points[NFAIL] = {
  {"kalloc", 0, 0, 0, 0},  {"copyout", 0, 0, 0, 0},    {"writei", 0, 0, 0, 0},
  {"dirlink", 0, 0, 0, 0}, {"log_commit", 0, 0, 0, 0},
};
static struct spinlock fail_lock;
static volatile int fail_active;

void
fail_init(void)
{
  initlock(&fail_lock, "fail");
}

// Called at an injection point: 1 means this call must fail.
int
fail_hit(char *name)
{
  int i, any = 0, hit = 0;
  struct proc *p;

  if (__atomic_load_n(&fail_active, __ATOMIC_RELAXED) == 0)
    return 0;

  p = myproc();
  acquire(&fail_lock);
  for (i = 0; i < NFAIL; i++) {
    if (!points[i].on || strncmp(points[i].name, name, FAILNAME) != 0)
      continue;
    if (points[i].pid != 0 && (p == 0 || p->pid != points[i].pid))
      break; // not the target process: let this call through
    if (points[i].skip > 0) {
      points[i].skip--;
      break;
    }
    points[i].times--;
    hit = 1;
    if (points[i].times <= 0)
      points[i].on = 0; // used up: switch off automatically
    break;
  }
  for (i = 0; i < NFAIL; i++)
    any |= points[i].on;
  __atomic_store_n(&fail_active, any, __ATOMIC_RELAXED);
  release(&fail_lock);
  return hit;
}

// Arm, re-arm or disarm one point.  flags is the target pid, or 0 for every
// process; times <= 0 disables it.
int
failctl(char *name, int skip, int times, int flags)
{
  struct proc *p = myproc();
  int i, any = 0;

  if (p == 0 || p->uid != 0)
    return -1;
  if (skip < 0)
    skip = 0;

  acquire(&fail_lock);
  for (i = 0; i < NFAIL; i++)
    if (strncmp(points[i].name, name, FAILNAME) == 0)
      break;
  if (i == NFAIL) {
    release(&fail_lock);
    return -1;
  }
  points[i].skip = skip;
  points[i].times = times;
  points[i].pid = flags;
  points[i].on = times > 0;
  for (i = 0; i < NFAIL; i++)
    any |= points[i].on;
  __atomic_store_n(&fail_active, any, __ATOMIC_RELAXED);
  release(&fail_lock);
  return 0;
}
