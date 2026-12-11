#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int i;

  // Exit status contract (batch 21): 0 success, 1 operation failed,
  // 2 usage error.  A failure stops at the first bad path; directories
  // already created are not rolled back.
  if (argc < 2) {
    fprintf(2, "Usage: mkdir files...\n");
    exit(2);
  }

  for (i = 1; i < argc; i++) {
    if (mkdir(argv[i]) < 0) {
      fprintf(2, "mkdir: %s failed to create\n", argv[i]);
      exit(1);
    }
  }

  exit(0);
}
