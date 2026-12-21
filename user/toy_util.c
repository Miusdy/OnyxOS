#include "kernel/types.h"
#include "user/user.h"
#include "toy_util.h"

static struct toy_obuf toy_obuf_store;

struct toy_obuf *
toy_out(void)
{
  return &toy_obuf_store;
}

void
toy_ob_init(struct toy_obuf *o)
{
  o->len = 0;
  o->bad = 0;
}

void
toy_ob_putc(struct toy_obuf *o, char c)
{
  if (o->len >= TOY_OUT_MAX) {
    o->bad = 1;
    return;
  }
  o->buf[o->len++] = c;
}

void
toy_ob_puts(struct toy_obuf *o, const char *s)
{
  while (*s)
    toy_ob_putc(o, *s++);
}

void
toy_ob_putu(struct toy_obuf *o, uint32 v)
{
  char tmp[12];
  int i = 0;

  do {
    tmp[i++] = '0' + (char)(v % 10);
    v /= 10;
  } while (v != 0);
  while (i > 0)
    toy_ob_putc(o, tmp[--i]);
}

void
toy_ob_spaces(struct toy_obuf *o, int n)
{
  while (n-- > 0)
    toy_ob_putc(o, ' ');
}

int
toy_ob_write(struct toy_obuf *o, int fd)
{
  if (o->bad || o->len < 0 || o->len > TOY_OUT_MAX)
    return -1;
  if (o->len > 0 && writeall(fd, o->buf, o->len) < 0)
    return -1;
  return 0;
}

int
toy_parse_u32(const char *s, uint32 *out)
{
  uint64 v = 0;

  if (s == 0 || *s == 0)
    return -1;
  for (; *s; s++) {
    if (*s < '0' || *s > '9')
      return -1;
    v = v * 10 + (uint64)(*s - '0');
    if (v > 4294967295ULL)
      return -1;
  }
  *out = (uint32)v;
  return 0;
}

void
toy_rng_seed(struct toy_rng *r, uint32 seed)
{
  // xorshift32 has a fixed point at zero, so zero maps to a fixed nonzero
  // constant.  This is for reproducible games, not randomness for security.
  r->s = seed != 0 ? seed : 0x9e3779b9u;
}

uint32
toy_rng_next(struct toy_rng *r)
{
  uint32 x = r->s;

  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  r->s = x;
  return x;
}

void
toy_lines_init(struct toy_lines *lr, int fd)
{
  lr->fd = fd;
  lr->pos = 0;
  lr->len = 0;
  lr->eof = 0;
  lr->err = 0;
}

// Returns a byte, -1 at EOF, or -2 on a read error.
static int
lines_getc(struct toy_lines *lr)
{
  int n;

  if (lr->pos >= lr->len) {
    if (lr->eof)
      return -1;
    n = read(lr->fd, lr->buf, sizeof(lr->buf));
    if (n < 0) {
      lr->err = 1;
      return -2;
    }
    if (n == 0) {
      lr->eof = 1;
      return -1;
    }
    lr->pos = 0;
    lr->len = n;
  }
  return (uchar)lr->buf[lr->pos++];
}

int
toy_lines_read(struct toy_lines *lr, char *out, int cap, int *truncated)
{
  int c, n = 0, trunc = 0;

  if (truncated)
    *truncated = 0;
  if (cap <= 0)
    return -1;
  for (;;) {
    c = lines_getc(lr);
    if (c == -2)
      return -1;
    if (c == -1) {
      if (n == 0)
        return 0;
      break;
    }
    if (c == '\n')
      break;
    if (c == '\r')
      continue;
    if (n < cap - 1)
      out[n++] = (char)c;
    else
      trunc = 1;
  }
  out[n] = 0;
  if (truncated)
    *truncated = trunc;
  return 1;
}

int
toy_read_fd(int fd, char *buf, int cap, int *over)
{
  int total = 0;

  if (over)
    *over = 0;
  while (total < cap) {
    int n = read(fd, buf + total, cap - total);

    if (n < 0)
      return -1;
    if (n == 0)
      break;
    total += n;
  }
  // Reaching the cap stops here without waiting for one more byte, so a
  // reader that filled the buffer cannot prove there is no more input.
  if (total == cap && over)
    *over = 1;
  return total;
}

int
toy_read_stdin(char *buf, int cap, int *over)
{
  return toy_read_fd(0, buf, cap, over);
}

int
toy_util_selftest(void)
{
  uint32 v = 0;
  struct toy_rng r1, r2;
  struct toy_obuf *o = toy_out();
  struct toy_lines lr;
  int p[2], trunc;
  char line[16];
  static char data[] = "ok\nthis-line-is-far-too-long\nabc";

  // Strict unsigned parsing.
  if (toy_parse_u32("0", &v) != 0 || v != 0)
    goto bad;
  if (toy_parse_u32("4294967295", &v) != 0 || v != 4294967295u)
    goto bad;
  if (toy_parse_u32("4294967296", &v) == 0)
    goto bad;
  if (toy_parse_u32("-1", &v) == 0 || toy_parse_u32("", &v) == 0 ||
      toy_parse_u32("12x", &v) == 0 || toy_parse_u32("+1", &v) == 0)
    goto bad;

  // PRNG determinism and the zero seed mapping.
  toy_rng_seed(&r1, 42);
  toy_rng_seed(&r2, 42);
  for (int i = 0; i < 8; i++)
    if (toy_rng_next(&r1) != toy_rng_next(&r2))
      goto bad;
  toy_rng_seed(&r1, 0);
  if (r1.s == 0)
    goto bad;

  // Bounded output buffer: exact capacity is fine, one more is an error.
  toy_ob_init(o);
  for (int i = 0; i < TOY_OUT_MAX; i++)
    toy_ob_putc(o, 'a');
  if (o->bad)
    goto bad;
  toy_ob_putc(o, 'b');
  if (!o->bad || toy_ob_write(o, 1) == 0)
    goto bad;

  // A write to a pipe with no reader fails instead of spinning.
  if (pipe(p) < 0)
    goto bad;
  close(p[0]);
  toy_ob_init(o);
  toy_ob_puts(o, "x");
  if (toy_ob_write(o, p[1]) == 0)
    goto bad;
  close(p[1]);

  // Line reader: chunked input, overlong line discarded once, next line OK.
  if (pipe(p) < 0)
    goto bad;
  if (write(p[1], data, strlen(data)) != (int)strlen(data))
    goto bad;
  close(p[1]);
  toy_lines_init(&lr, p[0]);
  if (toy_lines_read(&lr, line, sizeof(line), &trunc) != 1 || trunc ||
      strcmp(line, "ok") != 0)
    goto bad;
  if (toy_lines_read(&lr, line, sizeof(line), &trunc) != 1 || !trunc)
    goto bad;
  if (toy_lines_read(&lr, line, sizeof(line), &trunc) != 1 || trunc ||
      strcmp(line, "abc") != 0)
    goto bad;
  if (toy_lines_read(&lr, line, sizeof(line), &trunc) != 0)
    goto bad;
  close(p[0]);

  // Read errors are reported, not turned into EOF: an invalid fd fails both
  // the line reader and the bounded reader.
  toy_lines_init(&lr, -1);
  if (toy_lines_read(&lr, line, sizeof(line), &trunc) != -1)
    goto bad;
  if (toy_read_fd(-1, line, sizeof(line), &trunc) != -1)
    goto bad;
  return 0;

bad:
  fprintf(2, "toy selftest: util failed\n");
  return -1;
}
