// toy postcard: frame stdin as a small postcard with an OnyxOS stamp.
//
// Input contract: at most 4096 bytes, 8 lines, 38 columns per line; long
// lines wrap, extra lines or input beyond the read cap show
// `... truncated ...`.  Tabs become spaces and ESC/control/non-ASCII bytes
// become '?', so input can never inject terminal control sequences.

#include "kernel/types.h"
#include "user/user.h"
#include "toy_util.h"

#define PC_W     38
#define PC_LINES 8
#define PC_IN    4096

struct pc_card {
  char lines[PC_LINES][PC_W];
  int len[PC_LINES];
  int n;
  int truncated;
};

static int
pc_sanitize(int c)
{
  if (c == '\t')
    return ' ';
  if (c < 0x20 || c >= 0x7f)
    return '?';
  return c;
}

static void
pc_build(struct pc_card *card, const char *in, int len, int over)
{
  int cur = -1;

  card->n = 0;
  card->truncated = over ? 1 : 0;
  for (int i = 0; i < len && !card->truncated; i++) {
    int c = (uchar)in[i];

    if (c == '\n') {
      if (cur < 0 || i + 1 < len) {
        if (card->n >= PC_LINES) {
          card->truncated = 1;
          break;
        }
        cur = card->n++;
        card->len[cur] = 0;
      }
      continue;
    }
    c = pc_sanitize(c);
    if (cur < 0) {
      if (card->n >= PC_LINES) {
        card->truncated = 1;
        break;
      }
      cur = card->n++;
      card->len[cur] = 0;
    }
    if (card->len[cur] == PC_W) {
      if (card->n >= PC_LINES) {
        card->truncated = 1;
        break;
      }
      cur = card->n++;
      card->len[cur] = 0;
    }
    card->lines[cur][card->len[cur]++] = (char)c;
  }
}

static void
pc_border(struct toy_obuf *o)
{
  toy_ob_putc(o, '+');
  for (int i = 0; i < PC_W; i++)
    toy_ob_putc(o, '-');
  toy_ob_puts(o, "+\n");
}

static void
pc_row(struct toy_obuf *o, const char *s, int len)
{
  toy_ob_putc(o, '|');
  for (int i = 0; i < len; i++)
    toy_ob_putc(o, s[i]);
  toy_ob_spaces(o, PC_W - len);
  toy_ob_puts(o, "|\n");
}

static void
pc_row_right(struct toy_obuf *o, const char *s, int len)
{
  toy_ob_putc(o, '|');
  toy_ob_spaces(o, PC_W - len);
  for (int i = 0; i < len; i++)
    toy_ob_putc(o, s[i]);
  toy_ob_puts(o, "|\n");
}

static void
pc_render(struct toy_obuf *o, struct pc_card *card)
{
  static const char *stamp1 = "[ONYX / RV64]";
  static const char *stamp2 = ".:+*#*+:.";

  pc_border(o);
  for (int i = 0; i < card->n; i++)
    pc_row(o, card->lines[i], card->len[i]);
  if (card->truncated)
    pc_row(o, "... truncated ...", 17);
  // One blank separator, then the obsidian postmark right-aligned.
  pc_row(o, "", 0);
  pc_row_right(o, stamp1, strlen(stamp1));
  pc_row_right(o, stamp2, strlen(stamp2));
  pc_border(o);
}

int
toy_postcard(int argc, char **argv)
{
  static char in[PC_IN];
  static struct pc_card card;
  struct toy_obuf *o = toy_out();
  int n, over;

  (void)argv;
  if (argc != 0) {
    fprintf(2, "usage: toy postcard  (reads stdin)\n");
    return 2;
  }
  n = toy_read_stdin(in, sizeof(in), &over);
  if (n < 0) {
    fprintf(2, "toy postcard: read failed\n");
    return 1;
  }
  pc_build(&card, in, n, over);
  toy_ob_init(o);
  pc_render(o, &card);
  if (toy_ob_write(o, 1) < 0) {
    fprintf(2, "toy postcard: write failed\n");
    return 1;
  }
  return 0;
}

// Check that every rendered line is exactly 40 visible columns (border or
// padded row) and contains no control bytes.
static int
pc_check_card(struct toy_obuf *o)
{
  int start = 0;

  if (o->bad)
    return -1;
  for (int i = 0; i < o->len; i++) {
    uchar c = (uchar)o->buf[i];

    if (c == '\n') {
      if (i - start != 40)
        return -1;
      start = i + 1;
    } else if (c < 0x20 || c > 0x7e) {
      return -1;
    }
  }
  return start == o->len ? 0 : -1;
}

int
toy_postcard_selftest(void)
{
  static struct pc_card card;
  struct toy_obuf *o = toy_out();
  char in[128];
  int n;

  // Empty input: blank card with border and stamp, no truncation.
  toy_ob_init(o);
  pc_build(&card, "", 0, 0);
  pc_render(o, &card);
  if (pc_check_card(o) < 0 || card.n != 0 || card.truncated)
    goto bad;

  // Control bytes and non-ASCII are neutralised, tabs become spaces.
  memmove(in,
          "a\tb\x1b"
          "c\x80\x01",
          7);
  toy_ob_init(o);
  pc_build(&card, in, 7, 0);
  pc_render(o, &card);
  if (pc_check_card(o) < 0 || card.n != 1 || card.len[0] != 7)
    goto bad;
  for (int i = 0; i < o->len; i++) {
    if (o->buf[i] == 0x1b)
      goto bad;
  }
  if (card.lines[0][1] != ' ' || card.lines[0][3] != '?' ||
      card.lines[0][4] != 'c' || card.lines[0][5] != '?' ||
      card.lines[0][6] != '?')
    goto bad;
  // The stamp lines are right-aligned inside the 38-column body.
  {
    int line = 0, start = 0;
    static const char *want1 = "|                         [ONYX / RV64]|";
    static const char *want2 = "|                             .:+*#*+:.|";

    for (int i = 0; i <= o->len; i++) {
      if (i == o->len || o->buf[i] == '\n') {
        if (line == 3 && i - start != 40)
          goto bad;
        if (line == 3 && memcmp(o->buf + start, want1, 40) != 0)
          goto bad;
        if (line == 4 && memcmp(o->buf + start, want2, 40) != 0)
          goto bad;
        line++;
        start = i + 1;
      }
    }
  }

  // Long line wraps at 38 columns.
  for (int i = 0; i < 80; i++)
    in[i] = 'a';
  toy_ob_init(o);
  pc_build(&card, in, 80, 0);
  pc_render(o, &card);
  if (pc_check_card(o) < 0 || card.n != 3 || card.len[0] != 38 ||
      card.len[1] != 38 || card.len[2] != 4)
    goto bad;

  // Trailing newline does not add an extra blank line; blank lines inside
  // the input are kept.
  n = 0;
  memmove(in + n, "a\n\nb\n", 5);
  n = 5;
  toy_ob_init(o);
  pc_build(&card, in, n, 0);
  pc_render(o, &card);
  if (pc_check_card(o) < 0 || card.n != 3 || card.len[0] != 1 ||
      card.len[1] != 0 || card.len[2] != 1)
    goto bad;

  // Nine lines truncate after eight and show the marker.
  n = 0;
  for (int i = 0; i < 9; i++) {
    in[n++] = 'a' + i;
    in[n++] = '\n';
  }
  toy_ob_init(o);
  pc_build(&card, in, n, 0);
  pc_render(o, &card);
  if (pc_check_card(o) < 0 || card.n != PC_LINES || !card.truncated)
    goto bad;
  {
    int found = 0;

    for (int i = 0; i + 17 <= o->len; i++)
      if (memcmp(o->buf + i, "... truncated ...", 17) == 0)
        found = 1;
    if (!found)
      goto bad;
  }

  // The read cap sets the marker too.
  toy_ob_init(o);
  pc_build(&card, "x", 1, 1);
  pc_render(o, &card);
  if (pc_check_card(o) < 0 || !card.truncated)
    goto bad;
  return 0;

bad:
  fprintf(2, "toy selftest: postcard failed\n");
  return -1;
}
