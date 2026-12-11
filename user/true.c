// true: do nothing and exit successfully.
//
// A stable input for conditional commands: `true && echo ok' and
// `true || echo skipped' need a program whose status is known.

#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  exit(0);
}
