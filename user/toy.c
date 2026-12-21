// toy: the OnyxOS ASCII toy box (batch 27).
//
// One binary for all five small games; `toy' with no arguments prints the
// index, each subcommand runs on its own, and `toy selftest' calls the same
// pure logic functions the games use.

#include "kernel/types.h"
#include "user/user.h"
#include "toy_util.h"

static int
toy_index(void)
{
  struct toy_obuf *o = toy_out();

  toy_ob_init(o);
  toy_ob_puts(o, "OnyxOS toy box (ASCII, no kernel changes)\n");
  toy_ob_puts(o, "  toy fortune [--seed N]\n");
  toy_ob_puts(o, "  toy postcard                 (reads stdin)\n");
  toy_ob_puts(o, "  toy maze [--seed N] [--ansi]\n");
  toy_ob_puts(o, "  toy aquarium [--ansi] [--frames N]\n");
  toy_ob_puts(o, "  toy life [--pattern glider|blinker|block] [--steps N] "
                 "[--ansi]\n");
  toy_ob_puts(o, "  toy selftest\n");
  if (toy_ob_write(o, 1) < 0) {
    fprintf(2, "toy: write failed\n");
    return 1;
  }
  return 0;
}

int
toy_selftest(int argc, char **argv)
{
  struct toy_obuf *o = toy_out();

  (void)argv;
  if (argc != 0) {
    fprintf(2, "usage: toy selftest\n");
    return 2;
  }
  if (toy_util_selftest() < 0 || toy_fortune_selftest() < 0 ||
      toy_postcard_selftest() < 0 || toy_maze_selftest() < 0 ||
      toy_aquarium_selftest() < 0 || toy_life_selftest() < 0) {
    fprintf(2, "toy selftest: FAIL\n");
    return 1;
  }
  toy_ob_init(o);
  toy_ob_puts(o, "toy selftest: OK (6 suites)\n");
  if (toy_ob_write(o, 1) < 0) {
    fprintf(2, "toy selftest: write failed\n");
    return 1;
  }
  return 0;
}

int
main(int argc, char **argv)
{
  if (argc < 2)
    return toy_index();
  if (strcmp(argv[1], "fortune") == 0)
    return toy_fortune(argc - 2, argv + 2);
  if (strcmp(argv[1], "postcard") == 0)
    return toy_postcard(argc - 2, argv + 2);
  if (strcmp(argv[1], "maze") == 0)
    return toy_maze(argc - 2, argv + 2);
  if (strcmp(argv[1], "aquarium") == 0)
    return toy_aquarium(argc - 2, argv + 2);
  if (strcmp(argv[1], "life") == 0)
    return toy_life(argc - 2, argv + 2);
  if (strcmp(argv[1], "selftest") == 0)
    return toy_selftest(argc - 2, argv + 2);
  fprintf(2, "toy: unknown command '%s'\n", argv[1]);
  fprintf(2, "usage: toy fortune|postcard|maze|aquarium|life|selftest\n");
  return 2;
}
