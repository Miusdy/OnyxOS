// Shared helpers for `toy' (batch 27): bounded output buffer, strict
// unsigned parsing, xorshift32 PRNG and a buffered line reader.
//
// Everything here is plain user-space code: no new syscalls, no files, no
// terminal state.  The PRNG is for entertainment only, never cryptographic.

#ifndef XV6_TOY_UTIL_H
#define XV6_TOY_UTIL_H

#include "kernel/types.h"

// One frame or one command's output.  The design budget is 2 KiB per frame;
// overflow is an explicit error, never a truncated write.
#define TOY_OUT_MAX  2048
#define TOY_LINE_MAX 64

struct toy_obuf {
  char buf[TOY_OUT_MAX];
  int len;
  int bad;
};

// One shared output buffer: only one command renders at a time, and a single
// 2 KiB buffer keeps the toy binary's static footprint inside the budget.
struct toy_obuf *toy_out(void);
void toy_ob_init(struct toy_obuf *o);
void toy_ob_putc(struct toy_obuf *o, char c);
void toy_ob_puts(struct toy_obuf *o, const char *s);
void toy_ob_putu(struct toy_obuf *o, uint32 v);
void toy_ob_spaces(struct toy_obuf *o, int n);
int toy_ob_write(struct toy_obuf *o, int fd); // 0 ok, -1 overflow/write error

int toy_parse_u32(const char *s, uint32 *out); // 0 ok, -1 invalid/overflow

struct toy_rng {
  uint32 s;
};

void toy_rng_seed(struct toy_rng *r,
                  uint32 seed); // seed 0 maps to a fixed value
uint32 toy_rng_next(struct toy_rng *r);

// Buffered line reader.  Reads from one fd in chunks, so a single read()
// need not be a complete line; an overlong line is discarded through its
// newline/EOF and reported once via *truncated.
struct toy_lines {
  int fd;
  char buf[64];
  int pos;
  int len;
  int eof;
  int err;
};

void toy_lines_init(struct toy_lines *lr, int fd);
// Returns 1 for a line, 0 on EOF with no bytes, -1 on read error.
int toy_lines_read(struct toy_lines *lr, char *out, int cap, int *truncated);

// Read up to cap bytes from fd.  *over is set when the cap was reached (the
// reader stops there instead of waiting for more input).  Returns bytes read
// or -1 on read error.
int toy_read_fd(int fd, char *buf, int cap, int *over);
int toy_read_stdin(char *buf, int cap, int *over);

// Subcommands (each returns the process exit status: 0, 1 or 2).
int toy_fortune(int argc, char **argv);
int toy_postcard(int argc, char **argv);
int toy_maze(int argc, char **argv);
int toy_aquarium(int argc, char **argv);
int toy_life(int argc, char **argv);
int toy_selftest(int argc, char **argv);

// Self-check suites; 0 = OK, -1 = failure (detail already printed to stderr).
int toy_util_selftest(void);
int toy_fortune_selftest(void);
int toy_postcard_selftest(void);
int toy_maze_selftest(void);
int toy_aquarium_selftest(void);
int toy_life_selftest(void);

#endif
