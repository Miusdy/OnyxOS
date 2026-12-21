// prof: drive the kernel sampler and print the hot addresses.
//
//   prof start              turn sampling on (root only)
//   prof stop               turn it off
//   prof clear              drop the table
//   prof rate US            set the sampling interval in microseconds
//                           (0 restores the default 100 ms tick)
//   prof dump [-n N]        print up to N addresses (default 25)
//   prof run [-i US] CMD .. sample one command and print only its samples
//
// Addresses are raw.  Symbolize them against the right ELF:
//   python3 tools/symbolize.py --user fslimit 0x1a2
//   python3 tools/symbolize.py 0x80001234
//
// Sampling is approximate (one sample per interval, default 100 ms) and the
// table merges hash collisions, so this reports approximate shares, not
// exact call counts.  The report always gives the sample count and says so
// when there are too few samples to judge.

#include "kernel/types.h"
#include "kernel/prof.h"
#include "user/user.h"

#define MAXREC PROF_SLOTS
#define TOPN   25

static struct prof_rec recs[MAXREC];

static int
usage(void)
{
  fprintf(2, "usage: prof start|stop|clear|rate US|dump [-n N]|"
             "run [-i US] command [args]\n");
  return 2;
}

// Basename, for the symbolization hint.
static char *
base(char *p)
{
  char *s = p;
  char *q;

  for (q = p; *q; q++)
    if (*q == '/')
      s = q + 1;
  return s;
}

static int
load(void)
{
  int n = profdump(recs, MAXREC);

  if (n < 0) {
    fprintf(2, "prof: cannot read the table (root only)\n");
    return -1;
  }
  return n;
}

// Print the top `top` entries, optionally restricted to one pid.
static int
report(int pid, char *name, int top)
{
  int i, n, j, best, shown = 0;
  int usr = 0, ker = 0, total = 0;

  if ((n = load()) < 0)
    return 1;

  for (i = 0; i < n; i++) {
    if (pid > 0 && recs[i].pid != pid)
      continue;
    total += recs[i].count;
    if (recs[i].mode == PROF_USER)
      usr += recs[i].count;
    else
      ker += recs[i].count;
  }

  printf("prof: %d samples (approximate), user %d, kernel %d\n", total, usr,
         ker);
  if (total < 10)
    printf("prof: too few samples to judge\n");
  printf("count pid mode address\n");
  for (j = 0; j < top; j++) {
    best = -1;
    for (i = 0; i < n; i++) {
      if (recs[i].count == 0 || (pid > 0 && recs[i].pid != pid))
        continue;
      if (best < 0 || recs[i].count > recs[best].count)
        best = i;
    }
    if (best < 0)
      break;
    printf("%d %d %s 0x%lx\n", (int)recs[best].count, (int)recs[best].pid,
           recs[best].mode == PROF_USER ? "user" : "kernel", recs[best].pc);
    recs[best].count = 0;
    shown++;
  }
  if (shown == 0)
    printf("(no samples: was profiling on?)\n");
  else if (name != 0)
    printf("hint: python3 tools/symbolize.py --user %s <address>\n",
           base(name));
  return 0;
}

static int
run(int argc, char **argv, int rate)
{
  int pid, status;

  if (argc < 1)
    return usage();
  if (rate >= 0 && profctl(PROF_RATE, rate) < 0) {
    fprintf(2, "prof: invalid sampling interval %d us\n", rate);
    return 1;
  }
  if (profctl(PROF_CLEAR, 0) < 0 || profctl(PROF_START, 0) < 0) {
    fprintf(2, "prof: cannot start sampling (root only)\n");
    if (rate > 0)
      profctl(PROF_RATE, 0);
    return 1;
  }
  if ((pid = fork()) < 0) {
    fprintf(2, "prof: fork failed\n");
    profctl(PROF_STOP, 0);
    if (rate > 0)
      profctl(PROF_RATE, 0);
    return 1;
  }
  if (pid == 0) {
    exec(argv[0], argv);
    fprintf(2, "prof: exec %s failed\n", argv[0]);
    exit(127);
  }
  status = -1;
  if (wait(&status) != pid)
    status = -1;
  profctl(PROF_STOP, 0);
  if (rate > 0)
    profctl(PROF_RATE, 0); // restore the default after one run
  report(pid, argv[0], TOPN);
  return status == 0 ? 0 : 1;
}

int
main(int argc, char *argv[])
{
  int top = TOPN;

  if (argc < 2)
    return usage();

  if (strcmp(argv[1], "start") == 0) {
    if (profctl(PROF_START, 0) < 0) {
      fprintf(2, "prof: start failed (root only)\n");
      return 1;
    }
    printf("prof: sampling on\n");
    return 0;
  }
  if (strcmp(argv[1], "stop") == 0) {
    if (profctl(PROF_STOP, 0) < 0) {
      fprintf(2, "prof: stop failed (root only)\n");
      return 1;
    }
    printf("prof: sampling off\n");
    return 0;
  }
  if (strcmp(argv[1], "clear") == 0) {
    if (profctl(PROF_CLEAR, 0) < 0) {
      fprintf(2, "prof: clear failed (root only)\n");
      return 1;
    }
    printf("prof: table cleared\n");
    return 0;
  }
  if (strcmp(argv[1], "dump") == 0) {
    if (argc == 4 && strcmp(argv[2], "-n") == 0) {
      top = atoi(argv[3]);
      if (top <= 0 || top > MAXREC)
        return usage();
    } else if (argc != 2) {
      return usage();
    }
    return report(0, 0, top);
  }
  if (strcmp(argv[1], "rate") == 0) {
    int us;
    if (argc != 3)
      return usage();
    us = atoi(argv[2]);
    if (profctl(PROF_RATE, us) < 0) {
      fprintf(2, "prof: invalid interval %s (100..100000 us, 0 = default)\n",
              argv[2]);
      return 2;
    }
    if (us == 0)
      printf("prof: sampling interval 100000 us (default)\n");
    else
      printf("prof: sampling interval %d us\n", us);
    return 0;
  }
  if (strcmp(argv[1], "run") == 0) {
    int rate = -1;
    int first = 2;
    if (argc >= 5 && strcmp(argv[2], "-i") == 0) {
      rate = atoi(argv[3]);
      if (rate <= 0) {
        fprintf(2, "prof: invalid interval %s\n", argv[3]);
        return 2;
      }
      first = 4;
    }
    if (argc <= first)
      return usage();
    return run(argc - first, argv + first, rate);
  }
  return usage();
}
