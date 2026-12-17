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
  struct stat st, st2, before_root, after_root, before_new, after_new;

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

  // A directory renames like a file when it keeps its parent.
  if (mkdir("/rt-e") < 0)
    fail("mkdir dir case");
  mkfile("/rt-e/inner", "inner-data");
  if (rename("/rt-e", "/rt-f") < 0)
    fail("directory rename");
  if (exists("/rt-e"))
    fail("directory old name survived");
  expect("/rt-f/inner", "inner-data", "content after directory rename");

  // Moving it to another parent rewrites its ".." and moves the link
  // the old parent held for it.
  if (mkdir("/rt-g") < 0)
    fail("mkdir second parent");
  mkfile("/rt-g/sibling", "sibling-data");
  if (stat("/", &before_root) < 0 || stat("/rt-g", &before_new) < 0)
    fail("stat parents");
  if (rename("/rt-f", "/rt-g/f") < 0)
    fail("directory cross-dir rename");
  if (stat("/", &after_root) < 0 || stat("/rt-g", &after_new) < 0)
    fail("stat parents after move");
  if (after_root.nlink != before_root.nlink - 1)
    fail("old parent link count");
  if (after_new.nlink != before_new.nlink + 1)
    fail("new parent link count");
  if (exists("/rt-f"))
    fail("directory old name survived cross-dir");
  expect("/rt-g/f/inner", "inner-data", "content after cross-dir move");

  // ".." must now lead to the new parent.
  if (chdir("/rt-g/f") < 0)
    fail("chdir moved directory");
  if (stat("..", &st) < 0 || stat("/rt-g", &st2) < 0)
    fail("stat dotdot");
  if (st.ino != st2.ino)
    fail("dotdot not updated");
  expect("../sibling", "sibling-data", "relative path through dotdot");
  if (chdir("/") < 0)
    fail("chdir back");

  // A directory may not be moved inside itself, and it may not take a
  // name that is already taken.
  if (rename("/rt-g", "/rt-g/f/loop") == 0)
    fail("directory moved into itself");
  if (!exists("/rt-g/f/inner"))
    fail("tree changed by refused cycle");
  mkfile("/rt-h", "occupied");
  if (rename("/rt-g", "/rt-h") == 0)
    fail("directory replaced a file");
  if (mkdir("/rt-i") < 0)
    fail("mkdir occupied dir");
  if (rename("/rt-g", "/rt-i") == 0)
    fail("directory replaced a directory");
  if (!exists("/rt-g"))
    fail("directory lost after refused replace");

  // A file still may not replace a directory.
  if (rename("/rt-d/b", "/rt-d") == 0)
    fail("file replaced a directory");
  if (rename("/rt-d", "/rt-d/x") == 0)
    fail("directory moved into itself (second case)");

  if (rename("/rt-none", "/rt-x") == 0)
    fail("missing source accepted");

  if (link("/rt-d/b", "/rt-j") < 0)
    fail("link");
  if (rename("/rt-j", "/rt-d/b") < 0)
    fail("rename onto other link");
  if (!exists("/rt-j") || !exists("/rt-d/b"))
    fail("same-inode rename removed a name");

  if (chdir("/rt-i") < 0 || unlink("/rt-i") < 0)
    fail("prepare removed working directory");
  if (rename("/rt-j", "lost") == 0 || !exists("/rt-j") || exists("lost"))
    fail("moved into removed directory");
  if (chdir("/") < 0)
    fail("chdir back");

  if (unlink("/rt-d/b") < 0 || unlink("/rt-d") < 0 ||
      unlink("/rt-g/f/inner") < 0 || unlink("/rt-g/f") < 0 ||
      unlink("/rt-g/sibling") < 0 || unlink("/rt-g") < 0 ||
      unlink("/rt-h") < 0 || unlink("/rt-j") < 0)
    fail("cleanup");
  printf("renametest: OK\n");
  exit(0);
}
