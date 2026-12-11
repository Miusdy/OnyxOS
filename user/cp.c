// cp: copy one regular file to a name that does not exist yet.
//
// The destination is created with O_CREATE | O_EXCL, so a name that is
// already taken -- by a file, a directory, a device or a hard link,
// including an alias produced by the 14-byte name truncation -- is refused
// without being opened, truncated or appended to.  There is no overwrite,
// no recursion, no directory-target guessing and no mode or timestamp
// preservation.
//
// The copy is not atomic.  When a read or a write fails, the destination
// may hold partial content; it is left in place and the failure is
// reported, because unlinking a name in a shared directory can remove a
// file another process created since.  A file larger than one log
// transaction is not guaranteed to survive a crash in the middle.
//
// Like true, false and pwd, this program links only the syscall stubs, so
// it keeps its data on the stack.

#include "kernel/types.h"
#include "kernel/stat.h"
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

static int
put(int fd, const char *buf, int n)
{
  int r;

  while (n > 0) {
    r = write(fd, buf, n);
    if (r <= 0)
      return -1;
    buf += r;
    n -= r;
  }
  return 0;
}

static void
fail(const char *what, const char *detail)
{
  put(2, "cp: ", 4);
  put(2, what, slen(what));
  if (detail) {
    put(2, " ", 1);
    put(2, detail, slen(detail));
  }
  put(2, "\n", 1);
  exit(1);
}

int
main(int argc, char *argv[])
{
  struct stat st;
  char buf[512];
  int in, out, n;

  // Exit status contract (batch 21): 0 success, 1 failure, 2 usage.
  if (argc != 3) {
    put(2, "Usage: cp SOURCE DEST\n", 22);
    exit(2);
  }

  if ((in = open(argv[1], O_RDONLY)) < 0)
    fail("cannot open", argv[1]);
  if (fstat(in, &st) < 0)
    fail("cannot stat", argv[1]);
  if (st.type != T_FILE)
    fail("not a regular file:", argv[1]);

  // O_EXCL is what keeps an existing destination untouched: this fails
  // before the file is opened for writing, so its content survives.
  if ((out = open(argv[2], O_WRONLY | O_CREATE | O_EXCL)) < 0)
    fail("cannot create", argv[2]);

  while ((n = read(in, buf, sizeof(buf))) > 0) {
    if (writeall(out, buf, n) < 0) {
      close(in);
      close(out);
      fail("write error on", argv[2]);
    }
  }
  if (n < 0) {
    close(in);
    close(out);
    fail("read error on", argv[1]);
  }

  close(in);
  if (close(out) < 0)
    fail("write error on", argv[2]);
  exit(0);
}
