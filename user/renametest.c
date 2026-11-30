// renametest: self-check for rename().
//
// rename() moves regular files inside this file system.  These cases cover
// the paths that are easy to get wrong: two parent directories (lock order),
// replacing an existing target (nlink accounting), and the no-op case where
// both names already refer to the same inode.

#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "kernel/stat.h"
#include "user/user.h"

static void
fail(char *what)
{
  printf("renametest: FAIL %s\n", what);
  exit(1);
}

static int
exists(char *path)
{
  struct stat st;

  return stat(path, &st) == 0;
}

static void
mkfile(char *path, char *data)
{
  int fd, n = (int)strlen(data);

  if ((fd = open(path, O_CREATE | O_WRONLY | O_TRUNC)) < 0)
    fail("create");
  if (write(fd, data, n) != n)
    fail("write");
  close(fd);
}

static void
expect(char *path, char *data, char *what)
{
  char buf[64];
  int fd, n = (int)strlen(data);

  if ((fd = open(path, 0)) < 0)
    fail(what);
  memset(buf, 0, sizeof(buf));
  if (read(fd, buf, sizeof(buf)) != n || memcmp(buf, data, n) != 0)
    fail(what);
  close(fd);
}

int
main(void)
{
  mkfile("/rt-a", "hello");

  if (rename("/rt-a", "/rt-b") < 0)
    fail("same-dir rename");
  if (exists("/rt-a"))
    fail("old name survived");
  expect("/rt-b", "hello", "content after same-dir rename");

  if (mkdir("/rt-d") < 0)
    fail("mkdir");
  if (rename("/rt-b", "/rt-d/b") < 0)
    fail("cross-dir rename");
  if (exists("/rt-b"))
    fail("old name survived cross-dir");
  expect("/rt-d/b", "hello", "content after cross-dir rename");

  mkfile("/rt-c", "world");
  if (rename("/rt-c", "/rt-d/b") < 0)
    fail("replace target");
  if (exists("/rt-c"))
    fail("source survived replace");
  expect("/rt-d/b", "world", "target replaced");

  if (rename("/rt-d/b", "/rt-d/b") < 0)
    fail("rename onto itself");

  if (mkdir("/rt-e") < 0)
    fail("mkdir dir case");
  if (rename("/rt-e", "/rt-f") == 0)
    fail("directory renamed");
  if (!exists("/rt-e"))
    fail("directory lost");

  if (rename("/rt-none", "/rt-x") == 0)
    fail("missing source accepted");

  if (link("/rt-d/b", "/rt-g") < 0)
    fail("link");
  if (rename("/rt-g", "/rt-d/b") < 0)
    fail("rename onto other link");
  if (!exists("/rt-g") || !exists("/rt-d/b"))
    fail("same-inode rename removed a name");

  if (rename("/rt-d", "/rt-d/x") == 0 || rename("/rt-d/b", "/rt-d") == 0)
    fail("accepted directory alias");
  if (chdir("/rt-e") < 0 || unlink("/rt-e") < 0)
    fail("prepare removed working directory");
  if (rename("/rt-g", "lost") == 0 || !exists("/rt-g") || exists("lost"))
    fail("moved into removed directory");
  if (chdir("/") < 0 || unlink("/rt-g") < 0 || unlink("/rt-d/b") < 0 ||
      unlink("/rt-d") < 0)
    fail("cleanup");
  printf("renametest: OK\n");
  exit(0);
}
