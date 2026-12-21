// Fault injection points, for testing error paths.
//
// This is a development aid, not a product feature: off by default, root only,
// and limited to points whose callers can already report failure.  Points whose
// callers cannot (bread, bwrite) are deliberately absent.
//
// Second batch: writei and dirlink return -1 before modifying anything, so
// callers that check their result (filewrite, create, link, mkdir) fail
// cleanly.  Some callers treat a directory-entry write as infallible and
// panic when it fails -- sys_unlink (unlink: writei) and rename1 (rename:
// writei target/source/dotdot) -- so arming writei for a process that runs
// those paths panics the kernel; this is a known limitation, not hidden.
//
// log_commit defers the commit: commit() returns -1 before writing anything,
// so the transaction stays pending in log.lh with its buffers pinned and the
// disk keeps the old consistent state.  The next commit (another FS op, a
// begin_op that needs log space, or sync()) retries it; a crash before a
// retry loses the whole transaction atomically.  Callers of end_op cannot see
// the failure because end_op() returns void, which matches the fact that xv6
// only promises durability after sync().

#ifndef XV6_FAIL_H
#define XV6_FAIL_H

#define FAILNAME 16
#define NFAIL    5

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
