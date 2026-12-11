#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int i;

  for (i = 1; i < argc; i++) {
    if (writeall(1, argv[i], strlen(argv[i])) < 0 ||
        writeall(1, i + 1 < argc ? " " : "\n", 1) < 0) {
      fprintf(2, "echo: write error\n");
      exit(1);
    }
  }
  exit(0);
}
