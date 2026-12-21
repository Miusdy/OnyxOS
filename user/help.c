// help: list the commands available in this OnyxOS image.
//
// xv6's shell has no built-in commands -- every command is a separate
// program sitting in the root directory -- so making them discoverable
// means adding one more program.  `ls' already lists the names, but says
// nothing about what they do or which ones this project added.
//
// Layout deliberately avoids printf width specifiers (xv6's printf does
// not implement them), so nothing here depends on column alignment.

#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

struct entry {
  char *group; // printed once, when it changes
  char *name;
  char *args; // "" if it takes none
  char *desc;
  char *extra; // optional detail shown by `help <name>'
  int minios;  // 1 = added by this project, 0 = stock xv6
};

static struct entry cmds[] = {
  // clang-format off
  {"system", "agent", "",
   "DevLink guest agent; started by init, not meant to be run by hand",
   "Serves tools/onyxctl.py over /dev/agent when the kernel has the "
   "virtio-serial port from `make dev'.", 1},
  {"system", "init", "",
   "first user process; started by the kernel, then runs login",
   "Not meant to be run by hand.", 0},
  {"system", "sh", "",
   "the shell itself; supports ; | & && || < > >> ( )",
   "Background: `cmd &'.  Redirect: `cmd > f', `cmd >> f', `cmd < f'.  Status: `$?' is the last exit status; `a && b' runs b only when a succeeded.",
   0},
  {"system", "sleep", "seconds",
   "pause for a whole number of seconds",
   "Accepts 0 to 86400 whole seconds (10 ticks per second).  Zero returns "
   "immediately.  Time spent stopped counts toward the wait.  Ctrl-C ends "
   "a foreground sleep.",
   1},
  {"fun", "toy", "fortune|postcard|maze|aquarium|life|selftest",
   "ASCII toy box: five small games and a logic self-check",
   "Only installed in the optional entertainment image (make qemu-toys, "
   "fs-toys.img); the default image does not contain toy.",
   1},

  {"accounts", "login", "",
   "authenticate before starting a shell", "Started by init; root only.", 1},
  {"accounts", "passwd", "name",
   "change a provisioned account password", "Root only; asks twice without echo.", 1},
  {"accounts", "whoami", "",
   "print the fixed account name or numeric uid", 0, 1},

  {"files & text", "cat", "[file ...]",
   "concatenate files and print; reads stdin if none", 0, 0},
  {"files & text", "ls", "[-l] [path ...]",
   "list directory contents",
   "-l adds the mode, the link count and the owner of each entry.", 1},
  {"files & text", "chmod", "mode file ...",
   "change permission bits; mode is octal",
   "Only the owner or uid 0 may.  The file type is not part of mode.", 1},
  {"files & text", "cp", "source dest",
   "copy a regular file to a name that does not exist yet",
   "The destination is created with O_EXCL, so an existing name is "
   "refused untouched.  No overwrite, recursion, directory targets, "
   "mode or timestamp preservation; a failed copy may leave partial "
   "content.", 1},
  {"files & text", "pwd", "",
   "print the absolute path of the working directory",
   "Rebuilt from directory identities; there is no getcwd().  Fails when "
   "the working directory was removed, a parent cannot be opened or read, "
   "or the path does not fit in MAXPATH.", 1},
  {"files & text", "mkdir", "dir ...",
   "create directories", 0, 0},
  {"files & text", "rm", "path ...",
   "remove files and directories", 0, 0},
  {"files & text", "ln", "target linkname",
   "create a hard link", 0, 0},
  {"files & text", "mv", "source dest",
   "rename a file or a directory",
   "Only within this file system.  A directory may change parent, but not "
   "into itself, and it may not take a name that already exists.", 1},
  {"files & text", "echo", "[text ...]",
   "print its arguments to stdout", 0, 0},
  {"files & text", "grep", "pattern [file ...]",
   "print matching lines; supports ^ . * $ only",
   "Reads stdin when no file is given.", 0},
  {"files & text", "wc", "[file]",
   "count lines, words and bytes; reads stdin if none", 0, 0},

  {"processes", "ps", "",
   "snapshot the process table",
   "Columns: pid ppid uid gid state vsz rss usr sys prio name; vsz/rss in KB.", 1},
  {"processes", "top", "[refreshes]",
   "refresh the process table until interrupted",
   // Adjacent string literals concatenate, so this is still one
   // field even though it is written on two lines.
   "Also shows dcpu/busy% since the last refresh.  Runs continuously "
   "without arguments; top n exits after n refreshes.", 1},
  {"processes", "id", "",
   "print the current user and group id",
   "Confirms that fork and exec keep the identity; uid 0 is the privileged one.",
   1},
  {"processes", "kill", "pid",
   "ask a process to exit",
   "Only sets a flag that the target checks at its next syscall.", 0},

  {"system info", "free", "",
   "physical memory: total, used and free",
   "Printed in bytes, KB and pages.", 1},
  {"system info", "df", "",
   "file system block and inode usage",
   "Prints a whole-image and a data-block view; both share one free count.",
   1},
  {"system info", "neofetch", "",
   "one-shot system overview",
   "Reports the online hart count, disk I/O and buffer-cache hits.", 1},
  {"system info", "dmesg", "",
   "replay the kernel log ring buffer",
   "Root only. Only what printk() emitted; user output is not captured.", 1},
  {"system info", "trace", "[-f] [-o file] [-e call,...] [command ...]",
   "print the syscalls one program makes",
   "trace -p PID attaches to a running process.  -e filters which calls "
   "are shown, -o writes to a file, and children inherit tracing.", 1},
  {"system info", "check", "[--stats]",
   "check the kernel's own invariants",
   "Root only.  Reports violations in the process table, VMAs, open files, "
   "inodes, bitmap, log and page allocator; --stats prints only counts.", 1},
  {"system info", "prof", "start|stop|clear|dump|run cmd",
   "sampling profiler: count interrupted PCs, symbolize them on the host",
   "Root only.  One sample per 100 ms tick; hash collisions are merged.  "
   "Use tools/symbolize.py on the addresses.", 1},

  {"self-checks", "cputest", "[ticks]",
   "cross-check CPU accounting against uptime()",
   "Defaults to 20 ticks per phase; a shorter window is raised to 10.", 1},
  {"self-checks", "waitxtest", "[ticks]",
   "cross-check waitx() against the child's own psinfo()",
   "Defaults to 5 ticks.  The parent may see more, never less.", 1},
  {"self-checks", "priotest", "[ticks]",
   "check that the scheduler honours priorities",
   "Defaults to 60 ticks.  Also checks that aging prevents starvation.", 1},
  {"self-checks", "cowtest", "",
   "check that fork shares pages until one side writes",
   "Measures what a fork costs in memory, then checks the two sides diverge.",
   1},
  {"self-checks", "kmemtest", "",
   "check allocator accounting and look for page leaks",
   "Cross-checks the free-page and live-page counters; defaults to 3 rounds.",
   1},
  {"self-checks", "idtest", "",
   "check the identity rules for fork, exec, setuid and setgid",
   "Run as root; the child demotes itself and probes the rules.", 1},

  {"self-checks", "permtest", "",
   "check that the permission model refuses what it should",
   "Run as root.  Makes fixtures in /permtest-dir, then probes them from "
   "a child that has dropped to uid 1001.", 1},

  {"self-checks", "proftest", "",
   "sampling profiler self-check",
   "Verifies the user/kernel split, stop semantics and clearing.", 1},
  {"self-checks", "failtest", "",
   "fault injection self-check",
   "Injects kalloc and copyout failures and checks recovery.", 1},

  {"self-checks", "fslimit", "[n]",
   "check the directory and capacity limits, and that they fail cleanly",
   "Grows a directory past its direct blocks, fills the disk, and checks "
   "that nothing leaks.  n (>= 645) is the directory size; default 650.", 1},

  {"self-checks", "privtest", "",
   "check cross-user controls, privileged operations and snapshots",
   "Run as root; verifies UID 1001 versus UID 1002 and copyout cleanup.", 1},
  {"self-checks", "mixstress", "",
   "exercise concurrent fork, COW, pipes and files", 0, 1},
  {"scripting", "true", "",
   "do nothing and exit successfully",
   "A stable left side for `a && b' and `a || b'.", 1},
  {"scripting", "false", "",
   "do nothing and exit with status 1",
   "The counterpart of true: `false && b' skips b, `false || b' runs it.", 1},

  {"tests", "excltest", "",
   "check O_EXCL: refusal of an existing name, and what a failed create leaves behind",
   "Fills the descriptor table and confirms that a create which then fails "
   "still leaves an empty file with the requested name.", 1},
  {"tests", "testrun", "program [args...]",
   "run a test and print its exit status for the host harness", 0, 1},
  {"tests", "tracetest", "",
   "check the syscall flight recorder",
   "Run with 'testrun tracetest' for an exit status.", 1},
  {"tests", "mmaptest", "",
   "Private anonymous/file mappings, lazy faults, COW and cleanup.",
   "Run with `testrun mmaptest` for an exit status.", 1},
  {"tests", "sigtest", "",
   "check signal masking, handler return, process groups and stop/continue",
   "Run with `testrun sigtest` for an exit status.", 1},
  {"tests", "usertests", "[-q|-c|-C|testname]",
   "the full regression suite",
   "-q runs the quick set; a bare name runs just that test.", 0},
  {"tests", "forktest", "",
   "check that fork fails gracefully when the table is full", 0, 0},
  {"tests", "zombie", "",
   "create a zombie that must be reparented at exit", 0, 0},
  {"tests", "grind", "",
   "run random system calls in parallel, forever",
   "No arguments and no exit; kill it or reboot.", 0},
  {"tests", "stressfs", "",
   "hammer the log with concurrent writes to one directory", 0, 0},
  {"tests", "logstress", "file ...",
   "each of several processes writes its own file",
   "e.g. logstress f0 f1 f2 f3", 0},
  {"tests", "forphan", "",
   "create an orphaned file for test-xv6.py to recover", 0, 0},
  {"tests", "dorphan", "",
   "create an orphaned directory for test-xv6.py to recover", 0, 0},
  {"tests", "sync", "",
   "flush the log to disk", 0, 0},
  // clang-format on
};

// toy is only present in the optional fs-toys.img image.  Checking for the
// program keeps the default image's help listing honest without changing
// the default build.
static int
toy_present(void)
{
  int fd = open("/toy", O_RDONLY);

  if (fd < 0)
    return 0;
  close(fd);
  return 1;
}

int
main(int argc, char *argv[])
{
  int i, n = sizeof(cmds) / sizeof(cmds[0]);
  int nminios = 0, visible = 0, has_toy = toy_present();
  char *group = 0;

  for (i = 0; i < n; i++) {
    if (strcmp(cmds[i].name, "toy") == 0 && !has_toy)
      continue;
    visible++;
    if (cmds[i].minios)
      nminios++;
  }

  // help <command>: a single entry, with the detail lines.
  if (argc > 1) {
    for (i = 0; i < n; i++) {
      if (strcmp(cmds[i].name, "toy") == 0 && !has_toy)
        continue;
      if (strcmp(cmds[i].name, argv[1]) == 0) {
        printf("%s %s\n", cmds[i].name, cmds[i].args);
        printf("  %s\n", cmds[i].desc);
        printf("  %s\n", cmds[i].minios ? "added by OnyxOS" : "stock xv6");
        if (cmds[i].extra)
          printf("  %s\n", cmds[i].extra);
        exit(0);
      }
    }
    fprintf(2, "help: no such command: %s\n", argv[1]);
    exit(1);
  }

  printf("OnyxOS help: %d commands (%d stock xv6, %d added by OnyxOS)\n",
         visible, visible - nminios, nminios);
  printf("entries marked * are added by this project\n");
  printf("run 'help <command>' for a single entry\n\n");

  for (i = 0; i < n; i++) {
    if (strcmp(cmds[i].name, "toy") == 0 && !has_toy)
      continue;
    if (group == 0 || strcmp(group, cmds[i].group) != 0) {
      group = cmds[i].group;
      printf("%s\n", group);
    }
    printf("  %s%s%s%s - %s\n", cmds[i].minios ? "* " : "  ", cmds[i].name,
           cmds[i].args[0] ? " " : "", cmds[i].args, cmds[i].desc);
  }

  exit(0);
}
