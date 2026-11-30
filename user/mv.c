// mv: rename a file.
//
// Only regular files, only within this file system: rename() rejects
// directories, so `mv dir1 dir2` fails with a message rather than walking
// into ".." bookkeeping and loops.

#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if (argc != 3) {
    fprintf(2, "usage: mv source dest\n");
    exit(2);
  }
  if (rename(argv[1], argv[2]) < 0) {
    fprintf(2, "mv: cannot rename %s to %s\n", argv[1], argv[2]);
    exit(1);
  }
  exit(0);
}
