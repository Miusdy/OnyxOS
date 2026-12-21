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
// log_commit is deliberately not a point: commit() has no failure return,
// callers and sync() treat it as infallible, and skipping or half-writing a
// commit leaves pinned log blocks and an uncommitted header.  There is no
// clean failure semantic to inject without a rollback design.

#ifndef XV6_FAIL_H
#define XV6_FAIL_H

#define FAILNAME 16
#define NFAIL    4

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
