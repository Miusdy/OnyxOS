// toy aquarium: turn process and system counters into a small ASCII tank.
//
// A frame is one psinfo() plus one sysinfo() snapshot (not atomic).  Fish
// are the current uid's processes (at most 8, sorted by pid); their state
// picks the sprite, the free-memory ratio fills the water gauge and the
// disk counter delta makes at most three bubbles.  --ansi clears the screen
// before each frame; the default mode prints numbered text snapshots.

#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"
#include "toy_util.h"

#define AQ_W              60
#define AQ_H              18
#define AQ_MAXFISH        8
#define AQ_FRAMES_DEFAULT 10
#define AQ_FRAMES_MAX     120
#define AQ_NAME           8

static struct psinfo aq_ps[NPROC];

struct aq_fish {
  int pid;
  int state;
  char name[AQ_NAME + 1];
};

static void
aq_name_copy(char *dst, const char *src)
{
  int i;

  for (i = 0; i < AQ_NAME && src[i]; i++) {
    uchar c = (uchar)src[i];

    dst[i] = (c >= 0x20 && c <= 0x7e) ? (char)c : '?';
  }
  dst[i] = 0;
}

static void
aq_put_row(struct toy_obuf *o, const char *row)
{
  for (int i = 0; i < AQ_W; i++)
    toy_ob_putc(o, row[i] ? row[i] : ' ');
  toy_ob_putc(o, '\n');
}

static void
aq_place(char *row, int col, const char *s)
{
  for (int i = 0; s[i]; i++)
    if (col + i >= 0 && col + i < AQ_W)
      row[col + i] = s[i];
}

// Render one frame.  Returns -1 on a bad snapshot or frame-buffer overflow.
static int
aq_render(struct toy_obuf *o, struct psinfo *ps, int nps, struct sysinfo *si,
          int uid, int frame, int frames, int ansi, uint64 *last_disk)
{
  static struct aq_fish fish[AQ_MAXFISH];
  char row[AQ_W], names[AQ_W];
  int nfilt = 0, nfish, more, delta = 0, level, bub;
  uint64 total;

  if (ps == 0 || si == 0 || nps < 0)
    return -1;
  toy_ob_init(o);
  // Keep the smallest eight pids in sorted order while scanning, counting
  // every eligible process so "+N more" stays exact.  This avoids a second
  // NPROC-sized psinfo copy in static memory.
  nfish = 0;
  nfilt = 0;
  for (int i = 0; i < nps && i < NPROC; i++) {
    struct aq_fish cand;
    int j, limit;

    if (ps[i].uid != uid || ps[i].state == PSTATE_UNUSED)
      continue;
    nfilt++;
    cand.pid = ps[i].pid;
    cand.state = ps[i].state;
    aq_name_copy(cand.name, ps[i].name);
    if (nfish == AQ_MAXFISH && cand.pid >= fish[AQ_MAXFISH - 1].pid)
      continue;
    limit = nfish < AQ_MAXFISH ? nfish : AQ_MAXFISH - 1;
    j = limit;
    while (j > 0 && fish[j - 1].pid > cand.pid) {
      fish[j] = fish[j - 1];
      j--;
    }
    fish[j] = cand;
    if (nfish < AQ_MAXFISH)
      nfish++;
  }
  more = nfilt - nfish;

  // Disk I/O delta; a rollback resets the baseline instead of underflowing.
  total = si->disk_reads + si->disk_writes;
  if (last_disk != 0) {
    if (*last_disk != 0 && total < *last_disk)
      delta = 0;
    else if (*last_disk != 0)
      delta = (int)(total - *last_disk);
    *last_disk = total;
  }

  if (ansi)
    toy_ob_puts(o, "\x1b[2J\x1b[H");
  else {
    toy_ob_puts(o, "--- frame ");
    toy_ob_putu(o, (uint32)(frame + 1));
    toy_ob_puts(o, "/");
    toy_ob_putu(o, (uint32)frames);
    toy_ob_puts(o, " ---\n");
  }

  // Rows 0..14: fish.
  for (int y = 0; y < 15; y++) {
    memset(row, ' ', AQ_W);
    for (int i = 0; i < nfish; i++) {
      struct aq_fish f = fish[i];
      int r = 1 + (f.pid * 3 + i * 5) % 13;
      int col;
      const char *sprite;

      if (r != y)
        continue;
      switch (f.state) {
      case PSTATE_RUNNING:
      case PSTATE_RUNNABLE:
        sprite = ((f.pid + frame) & 1) ? "><>" : "<><";
        col = (f.pid * 7 + frame * 3 + i * 11) % (AQ_W - 3);
        break;
      case PSTATE_SLEEPING:
        sprite = "><> o";
        col = (f.pid * 13 + i * 7) % (AQ_W - 5);
        break;
      case PSTATE_STOPPED:
        sprite = "><> [z]";
        col = (f.pid * 13 + i * 7) % (AQ_W - 7);
        break;
      case PSTATE_ZOMBIE:
        sprite = "x_x";
        col = (f.pid * 11 + i * 3) % (AQ_W - 3);
        break;
      default:
        sprite = "?";
        col = (f.pid * 11 + i * 3) % AQ_W;
        break;
      }
      aq_place(row, col, sprite);
    }
    aq_put_row(o, row);
  }

  // Row 15: water level from free memory (system-wide).
  memset(row, ' ', AQ_W);
  level =
    si->mem_total > 0 ? (int)(si->mem_free * (AQ_W - 2) / si->mem_total) : 0;
  if (level < 0)
    level = 0;
  if (level > AQ_W - 2)
    level = AQ_W - 2;
  row[0] = '[';
  for (int i = 0; i < level; i++)
    row[1 + i] = '~';
  row[AQ_W - 1] = ']';
  aq_put_row(o, row);

  // Row 16: bounded bubbles from disk I/O delta.
  memset(row, ' ', AQ_W);
  bub = delta > 3 ? 3 : delta;
  for (int k = 0; k < bub; k++)
    row[(frame * 11 + k * 17) % AQ_W] = 'o';
  aq_put_row(o, row);

  // Row 17: the quiet obsidian block.
  memset(row, ' ', AQ_W);
  aq_place(row, 0, "### obsidian ### idle is fine");
  aq_put_row(o, row);

  toy_ob_puts(o, "frame ");
  toy_ob_putu(o, (uint32)(frame + 1));
  toy_ob_puts(o, "/");
  toy_ob_putu(o, (uint32)frames);
  toy_ob_puts(o, "  fish ");
  toy_ob_putu(o, (uint32)nfish);
  if (more > 0) {
    toy_ob_puts(o, " (+");
    toy_ob_putu(o, (uint32)more);
    toy_ob_puts(o, " more)");
  }
  toy_ob_puts(o, "  disk +");
  toy_ob_putu(o, (uint32)delta);
  toy_ob_puts(o, "  free ");
  toy_ob_putu(
    o, si->mem_total > 0 ? (uint32)(si->mem_free * 100 / si->mem_total) : 0);
  toy_ob_puts(o, "%\n");

  // Sanitized, truncated fish names on one bounded footer line.
  names[0] = 0;
  {
    int pos = 0;

    for (int i = 0; i < nfish && pos < AQ_W - 2; i++) {
      int n = strlen(fish[i].name);

      if (i > 0 && pos < AQ_W - 2)
        names[pos++] = ' ';
      for (int k = 0; k < n && pos < AQ_W - 2; k++)
        names[pos++] = fish[i].name[k];
    }
    names[pos] = 0;
  }
  toy_ob_puts(o, "names:");
  if (names[0]) {
    toy_ob_putc(o, ' ');
    toy_ob_puts(o, names);
  }
  toy_ob_putc(o, '\n');
  return o->bad ? -1 : 0;
}

static int
aq_usage(void)
{
  fprintf(2, "usage: toy aquarium [--ansi] [--frames N]\n");
  return 2;
}

int
toy_aquarium(int argc, char **argv)
{
  struct sysinfo si;
  struct toy_obuf *o = toy_out();
  uint32 frames = AQ_FRAMES_DEFAULT;
  int ansi = 0, uid = getuid(), nps;
  uint64 last_disk = 0;

  for (int i = 0; i < argc; i++) {
    if (strcmp(argv[i], "--ansi") == 0) {
      ansi = 1;
    } else if (strcmp(argv[i], "--frames") == 0) {
      if (++i >= argc || toy_parse_u32(argv[i], &frames) < 0 || frames < 1 ||
          frames > AQ_FRAMES_MAX) {
        fprintf(2, "toy aquarium: frames must be 1..%d\n", AQ_FRAMES_MAX);
        return 2;
      }
    } else {
      return aq_usage();
    }
  }

  for (uint32 f = 0; f < frames; f++) {
    nps = psinfo(aq_ps, NPROC);
    if (nps < 0 || sysinfo(&si) < 0) {
      fprintf(2, "toy aquarium: sampling failed\n");
      return 1;
    }
    if (aq_render(o, aq_ps, nps, &si, uid, (int)f, (int)frames, ansi,
                  &last_disk) < 0) {
      fprintf(2, "toy aquarium: frame failed\n");
      return 1;
    }
    if (toy_ob_write(o, 1) < 0) {
      fprintf(2, "toy aquarium: write failed\n");
      return 1;
    }
    if (f + 1 < frames)
      pause(10); // 1 Hz; a stop/continue makes pause return -1 and we resample
  }
  return 0;
}

int
toy_aquarium_selftest(void)
{
  struct sysinfo si;
  struct toy_obuf *o = toy_out();
  uint64 last = 0;
  int n = 0, uid = 1001;

  memset(aq_ps, 0, sizeof(aq_ps));
  // Other uid: must not appear.
  aq_ps[n].pid = 1;
  aq_ps[n].uid = 1002;
  aq_ps[n].state = PSTATE_RUNNING;
  strcpy(aq_ps[n].name, "other");
  n++;
  // Current uid, unsorted pids, all states and an unsafe long name.
  {
    static const struct {
      int pid;
      int state;
      const char *name;
    } rows[] = {
      {10, PSTATE_RUNNING, "run"},
      {5, PSTATE_RUNNABLE, "run2"},
      {7, PSTATE_SLEEPING, "nap"},
      {8, PSTATE_STOPPED, "stop"},
      {9, PSTATE_ZOMBIE, "zomb"},
      {4, PSTATE_SLEEPING,
       "ab\x1b"
       "cdlong"},
      {11, PSTATE_SLEEPING, "p11"},
      {12, PSTATE_SLEEPING, "p12"},
      {13, PSTATE_SLEEPING, "p13"},
      {14, PSTATE_SLEEPING, "p14"},
    };

    for (int i = 0; i < (int)(sizeof(rows) / sizeof(rows[0])); i++) {
      aq_ps[n].pid = rows[i].pid;
      aq_ps[n].uid = uid;
      aq_ps[n].state = rows[i].state;
      strcpy(aq_ps[n].name, rows[i].name);
      n++;
    }
  }
  memset(&si, 0, sizeof(si));
  si.mem_total = 100;
  si.mem_free = 62;
  si.disk_reads = 5;
  si.disk_writes = 5;

  if (aq_render(o, aq_ps, n, &si, uid, 0, 3, 0, &last) < 0)
    goto bad;
  // Check output content: all sprites, "+3 more", gauge, obsidian, names.
  {
    static const char *need[] = {"><>",      "><> o",     "><> [z]",
                                 "x_x",      "(+2 more)", "idle is fine",
                                 "free 62%", "ab?cdlon"};
    for (int k = 0; k < (int)(sizeof(need) / sizeof(need[0])); k++) {
      int found = 0, len = strlen(need[k]);

      for (int i = 0; i + len <= o->len; i++)
        if (memcmp(o->buf + i, need[k], len) == 0)
          found = 1;
      if (!found)
        goto bad;
    }
    // No ESC in the default mode and no other-uid name.
    for (int i = 0; i < o->len; i++)
      if (o->buf[i] == 0x1b)
        goto bad;
    for (int i = 0; i + 5 <= o->len; i++)
      if (memcmp(o->buf + i, "other", 5) == 0)
        goto bad;
  }
  // Bubble row (text mode: header + 16 rows, 0-based line 17) has 0 bubbles
  // on the first frame because there is no previous baseline.
  {
    int line = 0, start = 0, bubbles = 0;

    for (int i = 0; i <= o->len; i++) {
      if (i == o->len || o->buf[i] == '\n') {
        if (line == 17) {
          for (int j = start; j < i; j++)
            if (o->buf[j] == 'o')
              bubbles++;
        }
        line++;
        start = i + 1;
      }
    }
    if (bubbles != 0)
      goto bad;
  }
  // A large delta is capped at three bubbles; footer still shows the delta.
  si.disk_reads = 60;
  si.disk_writes = 0;
  if (aq_render(o, aq_ps, n, &si, uid, 1, 3, 0, &last) < 0)
    goto bad;
  {
    int line = 0, start = 0, bubbles = 0;

    for (int i = 0; i <= o->len; i++) {
      if (i == o->len || o->buf[i] == '\n') {
        if (line == 17) {
          for (int j = start; j < i; j++)
            if (o->buf[j] == 'o')
              bubbles++;
        }
        line++;
        start = i + 1;
      }
    }
    if (bubbles != 3)
      goto bad;
    {
      int found = 0;

      for (int i = 0; i + 8 <= o->len; i++)
        if (memcmp(o->buf + i, "disk +50", 8) == 0)
          found = 1;
      if (!found)
        goto bad;
    }
  }
  // Counter rollback resets the baseline and never underflows into bubbles.
  si.disk_reads = 10;
  if (aq_render(o, aq_ps, n, &si, uid, 2, 3, 0, &last) < 0)
    goto bad;
  {
    int found = 0;

    for (int i = 0; i + 7 <= o->len; i++)
      if (memcmp(o->buf + i, "disk +0", 7) == 0)
        found = 1;
    if (!found)
      goto bad;
  }
  // ANSI mode starts with the clear/home sequence; sampling errors fail.
  if (aq_render(o, aq_ps, n, &si, uid, 0, 1, 1, &last) < 0)
    goto bad;
  if (o->len < 7 || memcmp(o->buf, "\x1b[2J\x1b[H", 7) != 0)
    goto bad;
  if (aq_render(o, aq_ps, -1, &si, uid, 0, 1, 0, &last) == 0)
    goto bad;
  if (aq_render(o, 0, n, &si, uid, 0, 1, 0, &last) == 0)
    goto bad;
  if (aq_render(o, aq_ps, n, 0, uid, 0, 1, 0, &last) == 0)
    goto bad;
  return 0;

bad:
  fprintf(2, "toy selftest: aquarium failed\n");
  return -1;
}
