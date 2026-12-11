#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int i;

  // Exit status contract (batch 21): 0 success, 1 operation failed,
  // 2 usage error.  A failure stops at the first bad path; names already
  // removed are not restored.
  if (argc < 2) {
    fprintf(2, "Usage: rm files...\n");
    exit(2);
  }

  for (i = 1; i < argc; i++) {
    if (unlink(argv[i]) < 0) {
      fprintf(2, "rm: %s failed to delete\n", argv[i]);
      exit(1);
    }
  }

  exit(0);
}
