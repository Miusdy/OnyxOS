// excltest: what an exclusive create leaves behind when the descriptor
// table is full.
//
// open(O_CREATE | O_EXCL) decides "may I have this name" under the parent
// directory lock, before any descriptor is allocated.  When the process has
// no free descriptor left the call still fails -- and the name it created
// stays behind as an empty file.  This self-check pins that behaviour down,
// so a later change that reserves the descriptor first cannot happen
// silently.
//
// It also checks the two rules around the flag: an existing name is refused
// without being touched, and O_EXCL without O_CREATE is refused outright.
//
// Like true, false, pwd and cp, this links only the syscall stubs.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "kernel/fcntl.h"
#include "user/user.h"

static int
slen(const char *s)
{
  int n = 0;

  while (s[n])
    n++;
  return n;
}

static void
put(int fd, const char *s)
{
  int n = slen(s), r;

  while (n > 0) {
    r = write(fd, s, n);
    if (r <= 0)
      return;
    s += r;
    n -= r;
  }
}

static void
die(const char *what)
{
  put(2, "excltest: ");
  put(2, what);
  put(2, "\n");
  exit(1);
}

int
main(void)
{
  struct stat st;
  int fd, i, filled = 0;

  // A name that does not exist yet can be created exclusively.
  fd = open("/excltest.a", O_WRONLY | O_CREATE | O_EXCL);
  if (fd < 0)
    die("exclusive create of a new name failed");

  // The same name again is refused.
  if (open("/excltest.a", O_WRONLY | O_CREATE | O_EXCL) >= 0)
    die("an existing name was created a second time");

  // O_EXCL without O_CREATE is refused rather than ignored.
  if (open("/excltest.a", O_RDONLY | O_EXCL) >= 0)
    die("O_EXCL without O_CREATE was accepted");

  // Fill the descriptor table.
  for (i = 0; i < NOFILE + 4; i++) {
    if (open("/README", O_RDONLY) < 0)
      break;
    filled++;
  }
  if (filled == NOFILE + 4)
    die("the descriptor table never filled");

  // With no descriptor left the exclusive create still fails ...
  if (open("/excltest.b", O_WRONLY | O_CREATE | O_EXCL) >= 0)
    die("a create succeeded without a free descriptor");

  // ... and the name it created is still there, empty.  Freeing one
  // descriptor is what makes it possible to look.
  close(fd);
  fd = open("/excltest.b", O_RDONLY);
  if (fd < 0)
    die("the failed create left no name behind");
  if (fstat(fd, &st) < 0 || st.size != 0)
    die("the leftover file is not empty");
  close(fd);

  if (unlink("/excltest.a") < 0 || unlink("/excltest.b") < 0)
    die("cleanup failed");

  put(1, "excltest: OK\n");
  exit(0);
}
