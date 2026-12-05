// Fault injection points, for testing error paths.
//
// This is a development aid, not a product feature: off by default, root only,
// and limited to points whose callers can already report failure.  Points whose
// callers cannot (bread, bwrite) are deliberately absent.

#ifndef XV6_FAIL_H
#define XV6_FAIL_H

#define FAILNAME 16
#define NFAIL    2

struct failpoint {
  char name[FAILNAME];
  int skip;  // calls still to let through
  int times; // injections still to do
  int pid;   // 0 = every process
  int on;
};

void fail_init(void);
int fail_hit(char *name);
int failctl(char *name, int skip, int times, int flags);

#endif
