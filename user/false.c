// false: do nothing and exit with status 1.
//
// The counterpart of true: `false && echo bad' must not run the right
// side, and `false || echo ok' must.

#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  exit(1);
}
