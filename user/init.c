// init: The initial user-level program

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/spinlock.h"
#include "kernel/sleeplock.h"
#include "kernel/fs.h"
#include "kernel/file.h"
#include "user/user.h"
#include "kernel/fcntl.h"

char *argv[] = {"login", 0};
char *agentargv[] = {"agent", 0};
char *rcargv[] = {"sh", "/etc/rc", 0};

// /etc/rc (batch 20.3) runs once, before the first login.  The script is
// run by the shell rather than executed directly, so it works whether or
// not it carries a "#!" line.  A missing script, a failing command or a
// shell that cannot be started only prints a line: boot never waits on it.
static void
run_rc(void)
{
  int pid, wpid, fd, status = 0;

  if ((fd = open("/etc/rc", O_RDONLY)) < 0)
    return; // no startup script
  close(fd);

  pid = fork();
  if (pid < 0) {
    printf("init: fork for /etc/rc failed\n");
    return;
  }
  if (pid == 0) {
    exec("/sh", rcargv);
    printf("init: exec /etc/rc failed\n");
    exit(1);
  }

  // Reap anything else that exits meanwhile; only the script decides
  // when boot continues.
  while ((wpid = wait(&status)) >= 0 && wpid != pid)
    ;
  if (wpid < 0)
    printf("init: wait for /etc/rc failed\n");
}

// DevLink (batch 17): /dev/agent is backed by the virtio-serial port that
// only `make dev' creates.  The node is made on every boot, but if the
// device is absent the agent's first read fails and it exits, so the
// normal boot path is unchanged.
static void
start_agent(void)
{
  int pid;

  mkdir("/dev");                 // fails harmlessly when it exists
  mknod("/dev/agent", AGENT, 0); // same
  chmod("/dev/agent", 0600);     // every boot: the device is root-only

  pid = fork();
  if (pid == 0) {
    exec("/agent", agentargv);
    exit(1);
  }
}

int
main(void)
{
  int pid, wpid;

  if (open("console", O_RDWR) < 0) {
    mknod("console", CONSOLE, 0);
    open("console", O_RDWR);
  }
  dup(0); // stdout
  dup(0); // stderr

  run_rc();
  start_agent();

  for (;;) {
    printf("init: starting login\n");
    pid = fork();
    if (pid < 0) {
      printf("init: fork failed\n");
      exit(1);
    }
    if (pid == 0) {
      exec("/login", argv);
      printf("init: exec login failed\n");
      exit(1);
    }

    for (;;) {
      // this call to wait() returns if the shell exits,
      // or if a parentless process exits.
      wpid = wait((int *)0);
      if (wpid == pid) {
        // the shell exited; restart it.
        break;
      } else if (wpid < 0) {
        printf("init: wait returned an error\n");
        exit(1);
      } else {
        // it was a parentless process; do nothing.
      }
    }
  }
}
