// mv: rename a file or a directory.
//
// Only within this file system.  A directory may change parent, in which
// case its ".." follows; it may not be moved inside itself and it may not
// take a name that already exists.  A regular file may replace an existing
// regular file.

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
