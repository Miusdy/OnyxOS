// toy fortune: one short OS-themed saying, reproducible with --seed N.

#include "kernel/types.h"
#include "user/user.h"
#include "toy_util.h"

static const char *sayings[] = {
  "A sleeping process is also making progress: in its dreams.",
  "No panic today. A perfectly good adventure.",
  "Every page fault is just the kernel knocking politely.",
  "The scheduler loves you equally, which is to say briefly.",
  "A clean log is a happy log. Commit early, commit often.",
  "Your process is running. That is already impressive.",
  "There is no place like 0x0000000000000000.",
  "A pipe with no reader is just a very short story.",
  "Deadlock is just friendship taken too literally.",
  "One does not simply free a page twice.",
  "The shell waits for no prompt, except when it does.",
  "Buffers overflow; backups do not. Keep a spare image.",
  "A cow page is calm until someone writes to it.",
  "Root can read everything except your excuses.",
  "Small stack, big dreams, one guard page.",
  "The idle loop is the hardest working part of the system.",
  "Every tick is a tiny round of applause for the CPU.",
  "Permission denied is not a rejection, it is a boundary.",
  "A file without a name is an orphan with good stories.",
  "Reboot clears the mind, and also the /tmp directory.",
  "Two hard things in systems: naming and unlinking.",
  "A race condition is only a bug when you are watching.",
  "Check your invariants; they check you back.",
  "The best kernel panic is the one that never happened.",
};

#define NSAYINGS ((int)(sizeof(sayings) / sizeof(sayings[0])))

static uint32
fortune_index(uint32 seed)
{
  struct toy_rng rng;

  toy_rng_seed(&rng, seed);
  return toy_rng_next(&rng) % (uint32)NSAYINGS;
}

static void
fortune_render(struct toy_obuf *o, uint32 seed, uint32 idx)
{
  toy_ob_puts(o, "+-- OnyxOS / seed ");
  toy_ob_putu(o, seed);
  toy_ob_puts(o, " --+\n");
  toy_ob_puts(o, sayings[idx]);
  toy_ob_putc(o, '\n');
}

static int
fortune_usage(void)
{
  fprintf(2, "usage: toy fortune [--seed N]\n");
  return 2;
}

int
toy_fortune(int argc, char **argv)
{
  uint32 seed;
  struct toy_obuf *o = toy_out();

  if (argc == 0) {
    // Only a changing seed, not a claim of randomness: uptime, pid and uid.
    seed = (uint32)uptime() * 2654435761u ^ (uint32)getpid() * 40503u ^
           (uint32)getuid();
  } else if (argc == 2 && strcmp(argv[0], "--seed") == 0) {
    if (toy_parse_u32(argv[1], &seed) < 0) {
      fprintf(2, "toy fortune: invalid seed '%s'\n", argv[1]);
      return 2;
    }
  } else {
    return fortune_usage();
  }

  toy_ob_init(o);
  fortune_render(o, seed, fortune_index(seed));
  if (toy_ob_write(o, 1) < 0) {
    fprintf(2, "toy fortune: write failed\n");
    return 1;
  }
  return 0;
}

int
toy_fortune_selftest(void)
{
  struct toy_obuf *o = toy_out();
  int seen[NSAYINGS];

  if (NSAYINGS < 24)
    goto bad;
  for (int i = 0; i < NSAYINGS; i++) {
    int n = strlen(sayings[i]);

    if (n < 1 || n > 72)
      goto bad;
    for (int j = 0; j < n; j++) {
      uchar c = (uchar)sayings[i][j];

      if (c < 0x20 || c > 0x7e)
        goto bad;
    }
    seen[i] = 0;
    toy_ob_init(o);
    fortune_render(o, 42, (uint32)i);
    if (o->bad || o->len < 20 || o->len > TOY_OUT_MAX)
      goto bad;
    // Header, saying and newline must match the table entry.
    {
      int start = 0;

      while (start < o->len && o->buf[start] != '\n')
        start++;
      start++;
      if (start + n + 1 > o->len ||
          memcmp(o->buf + start, sayings[i], n) != 0 ||
          o->buf[start + n] != '\n')
        goto bad;
    }
  }
  // Every saying is reachable from some seed in a small deterministic range.
  for (uint32 s = 0; s < 1000; s++)
    seen[fortune_index(s)]++;
  for (int i = 0; i < NSAYINGS; i++)
    if (seen[i] == 0)
      goto bad;
  // Seed 0 and the maximum seed are accepted; same seed gives same index.
  if (fortune_index(0) != fortune_index(0) ||
      fortune_index(4294967295u) != fortune_index(4294967295u))
    goto bad;
  return 0;

bad:
  fprintf(2, "toy selftest: fortune failed\n");
  return -1;
}
