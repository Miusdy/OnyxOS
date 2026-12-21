// toy life: Conway's Game of Life on a fixed 40x12 grid.
//
// B3/S23, dead outside the grid (no wrap), double-buffered so a generation
// never sees its own updates.  Patterns are fixed (no random boards).

#include "kernel/types.h"
#include "user/user.h"
#include "toy_util.h"

#define LF_W        40
#define LF_H        12
#define LF_MAXSTEPS 100

struct life {
  uchar g[LF_H][LF_W];
};

static void
lf_clear(struct life *l)
{
  memset(l->g, 0, sizeof(l->g));
}

static void
lf_set(struct life *l, int y, int x)
{
  if (x >= 0 && x < LF_W && y >= 0 && y < LF_H)
    l->g[y][x] = 1;
}

static int
lf_load(struct life *l, const char *name)
{
  lf_clear(l);
  if (strcmp(name, "block") == 0) {
    lf_set(l, 5, 18);
    lf_set(l, 5, 19);
    lf_set(l, 6, 18);
    lf_set(l, 6, 19);
  } else if (strcmp(name, "blinker") == 0) {
    lf_set(l, 5, 18);
    lf_set(l, 5, 19);
    lf_set(l, 5, 20);
  } else if (strcmp(name, "glider") == 0) {
    lf_set(l, 1, 2);
    lf_set(l, 2, 3);
    lf_set(l, 3, 1);
    lf_set(l, 3, 2);
    lf_set(l, 3, 3);
  } else {
    return -1;
  }
  return 0;
}

static int
lf_alive(struct life *l)
{
  int n = 0;

  for (int y = 0; y < LF_H; y++)
    for (int x = 0; x < LF_W; x++)
      n += l->g[y][x] != 0;
  return n;
}

static void
lf_step(struct life *l)
{
  static uchar nxt[LF_H][LF_W];

  for (int y = 0; y < LF_H; y++)
    for (int x = 0; x < LF_W; x++) {
      int n = 0;

      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          int ny = y + dy, nx = x + dx;

          if ((dx == 0 && dy == 0) || nx < 0 || nx >= LF_W || ny < 0 ||
              ny >= LF_H)
            continue;
          n += l->g[ny][nx] != 0;
        }
      nxt[y][x] = l->g[y][x] ? (n == 2 || n == 3) : (n == 3);
    }
  memmove(l->g, nxt, sizeof(nxt));
}

static void
lf_render(struct toy_obuf *o, struct life *l, int gen, int ansi)
{
  if (ansi)
    toy_ob_puts(o, "\x1b[2J\x1b[H");
  for (int y = 0; y < LF_H; y++) {
    for (int x = 0; x < LF_W; x++)
      toy_ob_putc(o, l->g[y][x] ? '#' : '.');
    toy_ob_putc(o, '\n');
  }
  toy_ob_puts(o, "generation ");
  toy_ob_putu(o, (uint32)gen);
  toy_ob_puts(o, " / alive ");
  toy_ob_putu(o, (uint32)lf_alive(l));
  toy_ob_putc(o, '\n');
}

static int
lf_usage(void)
{
  fprintf(2, "usage: toy life [--pattern glider|blinker|block] [--steps N] "
             "[--ansi]\n");
  return 2;
}

int
toy_life(int argc, char **argv)
{
  static struct life l;
  struct toy_obuf *o = toy_out();
  const char *pattern = "glider";
  uint32 steps = 20;
  int ansi = 0;

  for (int i = 0; i < argc; i++) {
    if (strcmp(argv[i], "--pattern") == 0) {
      if (++i >= argc)
        return lf_usage();
      pattern = argv[i];
    } else if (strcmp(argv[i], "--steps") == 0) {
      if (++i >= argc || toy_parse_u32(argv[i], &steps) < 0 ||
          steps > LF_MAXSTEPS) {
        fprintf(2, "toy life: steps must be 0..%d\n", LF_MAXSTEPS);
        return 2;
      }
    } else if (strcmp(argv[i], "--ansi") == 0) {
      ansi = 1;
    } else {
      return lf_usage();
    }
  }
  if (lf_load(&l, pattern) < 0) {
    fprintf(2, "toy life: unknown pattern '%s'\n", pattern);
    return 2;
  }

  for (uint32 gen = 0; gen <= steps; gen++) {
    toy_ob_init(o);
    lf_render(o, &l, (int)gen, ansi);
    if (toy_ob_write(o, 1) < 0) {
      fprintf(2, "toy life: write failed\n");
      return 1;
    }
    if (gen < steps) {
      if (ansi)
        pause(5); // 2 Hz; a stop/continue just delays the next redraw
      lf_step(&l);
    }
  }
  return 0;
}

static int
lf_shifted(struct life *a, struct life *b, int dy, int dx)
{
  for (int y = 0; y < LF_H; y++)
    for (int x = 0; x < LF_W; x++) {
      int sy = y - dy, sx = x - dx;
      int want = (sy >= 0 && sy < LF_H && sx >= 0 && sx < LF_W)
                   ? (b->g[sy][sx] != 0)
                   : 0;

      if ((a->g[y][x] != 0) != want)
        return -1;
    }
  return 0;
}

int
toy_life_selftest(void)
{
  static struct life a, b;
  struct toy_obuf *o = toy_out();

  // Pattern loading and initial live counts.
  if (lf_load(&a, "block") < 0 || lf_alive(&a) != 4)
    goto bad;
  if (lf_load(&a, "blinker") < 0 || lf_alive(&a) != 3)
    goto bad;
  if (lf_load(&a, "glider") < 0 || lf_alive(&a) != 5)
    goto bad;
  if (lf_load(&a, "nope") == 0)
    goto bad;

  // Block is a still life.
  lf_load(&a, "block");
  b = a;
  for (int i = 0; i < 10; i++)
    lf_step(&a);
  if (memcmp(&a, &b, sizeof(a)) != 0 || lf_alive(&a) != 4)
    goto bad;

  // Blinker has period 2.
  lf_load(&a, "blinker");
  b = a;
  lf_step(&a);
  if (memcmp(&a, &b, sizeof(a)) == 0 || lf_alive(&a) != 3)
    goto bad;
  lf_step(&a);
  if (memcmp(&a, &b, sizeof(a)) != 0)
    goto bad;

  // Glider moves (+1,+1) every four generations; check 8 generations away
  // from the edges.
  lf_load(&a, "glider");
  b = a;
  for (int i = 0; i < 4; i++)
    lf_step(&a);
  if (lf_shifted(&a, &b, 1, 1) < 0 || lf_alive(&a) != 5)
    goto bad;
  for (int i = 0; i < 4; i++)
    lf_step(&a);
  if (lf_shifted(&a, &b, 2, 2) < 0 || lf_alive(&a) != 5)
    goto bad;

  // A lone cell at the edge dies (no wrap-around); an empty board stays
  // empty.
  lf_clear(&a);
  lf_set(&a, 0, 0);
  lf_step(&a);
  if (lf_alive(&a) != 0)
    goto bad;
  lf_step(&a);
  if (lf_alive(&a) != 0)
    goto bad;

  // Rendering fits the frame budget and carries the generation / alive
  // footer.
  lf_load(&a, "glider");
  toy_ob_init(o);
  lf_render(o, &a, 7, 0);
  if (o->bad || o->len > TOY_OUT_MAX || o->len < LF_H * (LF_W + 1))
    goto bad;
  {
    static const char *need = "generation 7 / alive 5\n";
    int found = 0, len = strlen(need);

    for (int i = 0; i + len <= o->len; i++)
      if (memcmp(o->buf + i, need, len) == 0)
        found = 1;
    if (!found)
      goto bad;
  }
  // ANSI mode starts with clear/home.
  toy_ob_init(o);
  lf_render(o, &a, 0, 1);
  if (o->len < 7 || memcmp(o->buf, "\x1b[2J\x1b[H", 7) != 0)
    goto bad;
  return 0;

bad:
  fprintf(2, "toy selftest: life failed\n");
  return -1;
}
