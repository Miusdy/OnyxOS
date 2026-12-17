// Shell.

#include "kernel/types.h"
#include "user/user.h"
#include "kernel/fcntl.h"
#include "kernel/param.h"
// For struct dirent and DIRSIZ: globbing reads directories directly.
#include "kernel/fs.h"

// Parsed command representation
#define EXEC  1
#define REDIR 2
#define PIPE  3
#define LIST  4
#define BACK  5
#define AND   6
#define OR    7

#define MAXARGS 10
#define MAXJOBS 16

struct job {
  int pgid;
  int active;
  int stopped;
};
static struct job jobs[MAXJOBS];

// Exit status of the last command, visible as $?.
static int laststatus;

// The file creation mask of this shell (batch 24).  Nothing outside this
// process can change it, so a local copy is always accurate.
static int shellmask;

// Shell variables (batch 25).  exec() has no environment block, so a
// variable only lives in this shell: a child process never sees it.
#define MAXVARS 16
#define VARNAME 32
#define VARVAL  96

static struct {
  char name[VARNAME];
  char value[VARVAL];
} vars[MAXVARS];
static int nvars;

static int
isnamestart(int c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int
isnamechar(int c)
{
  return isnamestart(c) || (c >= '0' && c <= '9');
}

static char *
lookupvar(char *name, int len)
{
  int i;

  for (i = 0; i < nvars; i++)
    if (strlen(vars[i].name) == len && memcmp(vars[i].name, name, len) == 0)
      return vars[i].value;
  return 0;
}

// Set a variable, replacing an existing one.  -1 when the name or the
// value does not fit, or the table is full.
static int
setvar(char *name, int len, char *value)
{
  int i;

  if (len <= 0 || len >= VARNAME || strlen(value) >= VARVAL)
    return -1;
  for (i = 0; i < nvars; i++)
    if (strlen(vars[i].name) == len && memcmp(vars[i].name, name, len) == 0) {
      strcpy(vars[i].value, value);
      return 0;
    }
  if (nvars == MAXVARS)
    return -1;
  memmove(vars[nvars].name, name, len);
  vars[nvars].name[len] = 0;
  strcpy(vars[nvars].value, value);
  nvars++;
  return 0;
}

// Print a mask as four octal digits, the way umask(1) does.
static void
printmask(int mask)
{
  char out[5];

  out[0] = '0' + ((mask >> 9) & 7);
  out[1] = '0' + ((mask >> 6) & 7);
  out[2] = '0' + ((mask >> 3) & 7);
  out[3] = '0' + (mask & 7);
  out[4] = '\n';
  writeall(1, out, 5);
}

static int
hasprefix(char *text, char *prefix)
{
  while (*prefix)
    if (*text++ != *prefix++)
      return 0;
  return 1;
}

static void
job_add(int pgid, int stopped)
{
  int i;
  for (i = 0; i < MAXJOBS; i++) {
    if (!jobs[i].active) {
      jobs[i].pgid = pgid;
      jobs[i].stopped = stopped;
      jobs[i].active = 1;
      return;
    }
  }
  fprintf(2, "sh: job table full\n");
}

static int
job_find(int pgid)
{
  int i;
  for (i = 0; i < MAXJOBS; i++)
    if (jobs[i].active && jobs[i].pgid == pgid)
      return i;
  return -1;
}

static void
job_refresh(void)
{
  int i;
  for (i = 0; i < MAXJOBS; i++) {
    if (jobs[i].active && jobstate(jobs[i].pgid) == 0) {
      waitpg(jobs[i].pgid, 0);
      jobs[i].active = 0;
    }
  }
}

static void
job_wait(int pgid)
{
  int status, pid = waitpg(pgid, &status);
  tcsetpgrp(getpgid());
  if (pid < 0)
    return;
  if (status == -2) {
    int slot = job_find(pgid);
    if (slot < 0)
      job_add(pgid, 1);
    else
      jobs[slot].stopped = 1;
    fprintf(2, "[%d] stopped\n", pgid);
    return;
  }
  int slot = job_find(pgid);
  if (slot >= 0)
    jobs[slot].active = 0;
  // waitpg succeeded; a negative status such as -1 is still an exit.
  laststatus = status;
}

struct cmd {
  int type;
};

struct execcmd {
  int type;
  char *argv[MAXARGS];
  char *eargv[MAXARGS];
};

struct redircmd {
  int type;
  struct cmd *cmd;
  char *file;
  char *efile;
  int mode;
  int fd;
};

struct pipecmd {
  int type;
  struct cmd *left;
  struct cmd *right;
};

struct listcmd {
  int type;
  struct cmd *left;
  struct cmd *right;
};

struct backcmd {
  int type;
  struct cmd *cmd;
};

// A && B or A || B: run the right side only when the left side's exit
// status says so.
struct logiccmd {
  int type;
  struct cmd *left;
  struct cmd *right;
};

int fork1(void); // Fork but panics on failure.
void panic(char *);
void freeparse(void);
static int expand(char *, char *, int, int *);
static int globarg(char *, char **, int);
struct cmd *parsecmd(char *);
void runcmd(struct cmd *) __attribute__((noreturn));

// Execute cmd.  Never returns.
void
runcmd(struct cmd *cmd)
{
  int p[2], st, i;
  struct backcmd *bcmd;
  struct execcmd *ecmd;
  struct listcmd *lcmd;
  struct logiccmd *acmd;
  struct pipecmd *pcmd;
  struct redircmd *rcmd;

  if (cmd == 0)
    exit(1);

  switch (cmd->type) {
  default:
    panic("runcmd");

  case EXEC: {
    char *args[MAXARG];
    int nargs = 0;

    ecmd = (struct execcmd *)cmd;
    if (ecmd->argv[0] == 0)
      exit(1);
    // Arguments are expanded now, not when the line was parsed: in
    // "a; echo $?" the right side must see what a just exited with.
    for (i = 0; ecmd->argv[i]; i++) {
      char *buf = malloc(MAXPATH);
      int globbed = 0, n;

      if (buf == 0) {
        fprintf(2, "sh: out of memory\n");
        exit(1);
      }
      if (expand(ecmd->argv[i], buf, MAXPATH, &globbed) < 0) {
        fprintf(2, "sh: argument too long\n");
        exit(1);
      }
      if (!globbed) {
        if (nargs >= MAXARG - 1) {
          fprintf(2, "sh: too many arguments\n");
          exit(1);
        }
        args[nargs++] = buf;
        continue;
      }
      n = globarg(buf, args + nargs, MAXARG - 1 - nargs);
      if (n < 0) {
        fprintf(2, "sh: too many arguments\n");
        exit(1);
      }
      if (n == 0) { // nothing matched: the pattern stays as it is
        args[nargs++] = buf;
        continue;
      }
      nargs += n;
    }
    args[nargs] = 0;

    exec(args[0], args);
    // A bare name is first tried as given, relative to the working
    // directory, and then as a program in the root directory.  Names that
    // contain '/' are explicit and are not retried, so `./ls' and `/ls'
    // keep their usual meaning.
    if (strchr(args[0], '/') == 0) {
      // Keep the path buffer off the stack used by recursive runcmd calls.
      static char path[MAXPATH];

      if (strlen(args[0]) + 1 < MAXPATH) {
        path[0] = '/';
        strcpy(path + 1, args[0]);
        exec(path, args);
      }
    }
    fprintf(2, "exec %s failed\n", args[0]);
    exit(127);
  }

  case REDIR:
    rcmd = (struct redircmd *)cmd;
    close(rcmd->fd);
    if (open(rcmd->file, rcmd->mode) < 0) {
      fprintf(2, "open %s failed\n", rcmd->file);
      exit(1);
    }
    runcmd(rcmd->cmd);
    break;

  case LIST:
    lcmd = (struct listcmd *)cmd;
    if (fork1() == 0)
      runcmd(lcmd->left);
    // A caught/ignored signal (including SIGCONT) may interrupt wait.
    // This child is known to exist, so keep waiting until it is reaped.
    st = 0;
    while (wait(&st) < 0)
      ;
    laststatus = st;
    runcmd(lcmd->right);
    break;

  case PIPE: {
    int right, pid, s;

    pcmd = (struct pipecmd *)cmd;
    if (pipe(p) < 0)
      panic("pipe");
    if (fork1() == 0) {
      close(1);
      dup(p[1]);
      close(p[0]);
      close(p[1]);
      runcmd(pcmd->left);
    }
    right = fork1();
    if (right == 0) {
      close(0);
      dup(p[0]);
      close(p[0]);
      close(p[1]);
      runcmd(pcmd->right);
    }
    close(p[0]);
    close(p[1]);
    // Reap both; as in any shell, the rightmost command decides the
    // pipeline's status.
    st = 0;
    for (int k = 0; k < 2; k++) {
      s = 0;
      do
        pid = wait(&s);
      while (pid < 0);
      if (pid == right)
        st = s;
    }
    exit(st);
  }

  case AND:
  case OR:
    acmd = (struct logiccmd *)cmd;
    if (fork1() == 0)
      runcmd(acmd->left);
    st = 0;
    while (wait(&st) < 0)
      ;
    laststatus = st;
    if ((cmd->type == AND && st == 0) || (cmd->type == OR && st != 0))
      runcmd(acmd->right);
    exit(st);

  case BACK:
    bcmd = (struct backcmd *)cmd;
    if (fork1() == 0)
      runcmd(bcmd->cmd);
    break;
  }
  exit(0);
}

// Read one line from in, which is the console unless the shell was
// started with a script file.  Only the console gets a prompt: a script
// must not print one between its commands.
int
getcmd(char *buf, int nbuf, int in)
{
  int i = 0, n;
  char c;
  if (in == 0)
    write(2, "$ ", 2);
  while (i + 1 < nbuf) {
    n = read(in, &c, 1);
    if (n < 0) {
      if (in == 0)
        write(2, "$ ", 2);
      continue;
    }
    if (n == 0)
      return -1;
    buf[i++] = c;
    if (c == '\n')
      break;
  }
  buf[i] = 0;
  return 0;
}

static int
appendstatus(char *out, int *i, int max)
{
  char num[12];
  int n = 0;
  uint v = (uint)laststatus;

  if (laststatus < 0) {
    if (*i + 1 >= max)
      return -1;
    out[(*i)++] = '-';
    v = 0U - v;
  }
  do {
    num[n++] = '0' + v % 10;
    v /= 10;
  } while (v > 0 && n < (int)sizeof(num));
  while (n > 0) {
    if (*i + 1 >= max)
      return -1;
    out[(*i)++] = num[--n];
  }
  return 0;
}

// Expand one raw argument: quotes are removed, "$?" and "$NAME" are
// substituted, and *glob is set when an unquoted '*' or '?' is left.
// Nothing is substituted inside single quotes; inside double quotes
// substitution happens but the result is not globbed.  Returns -1 when
// the result does not fit in max bytes.
static int
expand(char *in, char *out, int max, int *glob)
{
  int i = 0;
  char quote = 0, c;

  *glob = 0;
  while ((c = *in) != 0) {
    if (quote && c == quote) { // closing quote
      quote = 0;
      in++;
      continue;
    }
    if (!quote && (c == '"' || c == '\'')) { // opening quote
      quote = c;
      in++;
      continue;
    }
    if (c == '$' && quote != '\'') {
      if (in[1] == '?') {
        if (appendstatus(out, &i, max) < 0)
          return -1;
        in += 2;
        continue;
      }
      if (isnamestart(in[1])) {
        int n = 2;
        char *v;

        while (isnamechar(in[n]))
          n++;
        if ((v = lookupvar(in + 1, n - 1)) != 0) {
          while (*v) {
            if (i + 1 >= max)
              return -1;
            out[i++] = *v++;
          }
        }
        in += n;
        continue;
      }
      // A '$' that starts nothing is an ordinary character.
    }
    if (!quote && (c == '*' || c == '?'))
      *glob = 1;
    if (i + 1 >= max)
      return -1;
    out[i++] = c;
    in++;
  }
  out[i] = 0;
  return 0;
}

// Does name match the pattern?  '*' stands for any run of characters and
// '?' for exactly one; there are no character classes and no escapes.
static int
matchpattern(char *pat, char *name)
{
  if (*pat == 0)
    return *name == 0;
  if (*pat == '*') {
    int i;

    for (i = 0;; i++) {
      if (matchpattern(pat + 1, name + i))
        return 1;
      if (name[i] == 0)
        return 0;
    }
  }
  if (*name == 0)
    return 0;
  if (*pat == '?' || *pat == *name)
    return matchpattern(pat + 1, name + 1);
  return 0;
}

// Expand a pattern against the directory it names.  Writes up to max
// malloc'ed paths into out, sorted by name, and returns how many there
// are: 0 when nothing matched, -1 when there is no room for them.
static int
globarg(char *arg, char **out, int max)
{
  char dir[MAXPATH], name[DIRSIZ + 1], path[MAXPATH];
  char *pat, *slash = 0;
  struct dirent de;
  int fd, n = 0, i, j, plen;

  if (max <= 0)
    return -1;
  for (i = 0; arg[i]; i++)
    if (arg[i] == '/')
      slash = &arg[i];
  if (slash) {
    plen = slash - arg + 1; // the prefix, including the slash
    pat = slash + 1;
    if (plen == 1) {
      strcpy(dir, "/");
    } else {
      if (plen >= (int)sizeof(dir))
        return 0;
      memmove(dir, arg, plen - 1);
      dir[plen - 1] = 0;
    }
  } else {
    plen = 0;
    pat = arg;
    strcpy(dir, ".");
  }

  if ((fd = open(dir, O_RDONLY)) < 0)
    return 0;
  while (read(fd, &de, sizeof(de)) == sizeof(de)) {
    if (de.inum == 0)
      continue;
    memmove(name, de.name, DIRSIZ);
    name[DIRSIZ] = 0;
    if (name[0] == '.' && (name[1] == 0 || (name[1] == '.' && name[2] == 0)))
      continue;
    if (!matchpattern(pat, name))
      continue;
    if (n == max) {
      close(fd);
      return -1;
    }
    if (plen + strlen(name) + 1 > (int)sizeof(path))
      continue;
    memmove(path, arg, plen);
    strcpy(path + plen, name);
    if ((out[n] = malloc(strlen(path) + 1)) == 0) {
      close(fd);
      return -1;
    }
    strcpy(out[n], path);
    n++;
  }
  close(fd);

  for (i = 1; i < n; i++) {
    char *tmp = out[i];

    for (j = i; j > 0 && strcmp(out[j - 1], tmp) > 0; j--)
      out[j] = out[j - 1];
    out[j] = tmp;
  }
  return n;
}

int
main(int argc, char *argv[])
{
  static char buf[100];
  int fd, in = 0;

  setpgid(0, getpid());
  tcsetpgrp(getpgid());
  sigaction(SIGINT, SIG_IGN);
  sigaction(SIGTSTP, SIG_IGN);

  // Ensure that three file descriptors are open.
  while ((fd = open("console", O_RDWR)) >= 0) {
    if (fd >= 3) {
      close(fd);
      break;
    }
  }

  // umask() sets the mask as it returns the old one, so reading it means
  // setting it to 0 and putting it back.  The shell has no children yet,
  // so nothing can create a file in between.
  shellmask = umask(0);
  umask(shellmask);

  // "sh file" reads its commands from a file, which is also how the
  // kernel runs a "#!" script: the interpreter gets the script path as
  // its first argument.
  if (argc > 1) {
    if ((in = open(argv[1], O_RDONLY)) < 0) {
      fprintf(2, "sh: cannot open %s\n", argv[1]);
      exit(1);
    }
  }

  // Read and run input commands.
  while (getcmd(buf, sizeof(buf), in) >= 0) {
    if (strcmp(buf, "exit\n") == 0)
      exit(0);
    job_refresh();
    char *cmd = buf;
    while (*cmd == ' ' || *cmd == '\t')
      cmd++;
    if (*cmd == '\n') // is a blank command
      continue;
    // A script carries its "#!" line and comments; running one through
    // the shell must not turn those into commands.  At the console "#"
    // stays an ordinary character, as documented.
    if (in && *cmd == '#')
      continue;
    if (cmd[0] == 'c' && cmd[1] == 'd' && cmd[2] == ' ') {
      // Chdir must be called by the parent, not the child.
      cmd[strlen(cmd) - 1] = 0; // chop \n
      if (chdir(cmd + 3) < 0) {
        fprintf(2, "cannot cd %s\n", cmd + 3);
        laststatus = 1;
      } else {
        laststatus = 0;
      }
    } else if (hasprefix(cmd, "jobs") &&
               (cmd[4] == '\n' || cmd[4] == 0 || cmd[4] == ' ')) {
      for (int i = 0; i < MAXJOBS; i++)
        if (jobs[i].active)
          printf("[%d] %s\n", jobs[i].pgid,
                 jobstate(jobs[i].pgid) == 2 ? "stopped" : "running");
    } else if (hasprefix(cmd, "fg ") || hasprefix(cmd, "bg ")) {
      int foreground = cmd[0] == 'f';
      int pgid = atoi(cmd + 3), slot = job_find(pgid);
      if (slot < 0) {
        fprintf(2, "sh: no such job %d\n", pgid);
      } else {
        // Make the job the terminal's foreground group before resuming it.
        // Resuming first lets the job write to the console while the shell
        // is still the foreground group, so terminal interrupts and stops
        // would be delivered to the shell instead of to the job.
        if (foreground)
          tcsetpgrp(pgid);
        killpg(pgid, SIGCONT);
        jobs[slot].stopped = 0;
        if (foreground)
          job_wait(pgid);
      }
    } else if (hasprefix(cmd, "umask") &&
               (cmd[5] == '\n' || cmd[5] == 0 || cmd[5] == ' ')) {
      // Builtin: show or set the file creation mask.  It has to run in
      // this shell, because an external program cannot change its
      // parent's mask.
      char *arg = cmd + 5;
      int value = 0, digits = 0, bad = 0;

      while (*arg == ' ' || *arg == '\t')
        arg++;
      if (*arg == '\n' || *arg == 0) {
        printmask(shellmask);
        laststatus = 0;
      } else {
        for (; *arg && *arg != '\n' && *arg != ' ' && *arg != '\t'; arg++) {
          if (*arg < '0' || *arg > '7' || digits == 4) {
            bad = 1;
            break;
          }
          value = value * 8 + (*arg - '0');
          digits++;
        }
        while (*arg == ' ' || *arg == '\t')
          arg++;
        if (bad || digits == 0 || (*arg != '\n' && *arg != 0) || value > 0777) {
          fprintf(2, "sh: umask: invalid mode\n");
          laststatus = 2;
        } else if (umask(value) < 0) {
          fprintf(2, "sh: umask failed\n");
          laststatus = 1;
        } else {
          shellmask = value;
          laststatus = 0;
        }
      }
    } else if (hasprefix(cmd, "export") &&
               (cmd[6] == '\n' || cmd[6] == 0 || cmd[6] == ' ')) {
      // Builtin: list or set shell variables.  It has to run in this
      // shell, and exec() has no environment block, so a variable is
      // never visible to a child process.
      char *arg = cmd + 6, *end, *eq, *buf;
      int globbed = 0, ok = 1;

      while (*arg == ' ' || *arg == '\t')
        arg++;
      end = arg + strlen(arg);
      while (end > arg &&
             (end[-1] == '\n' || end[-1] == ' ' || end[-1] == '\t'))
        end--;
      *end = 0;

      if (*arg == 0) {
        for (int i = 0; i < nvars; i++)
          printf("%s=%s\n", vars[i].name, vars[i].value);
        laststatus = 0;
      } else {
        eq = strchr(arg, '=');
        if (eq != 0 && eq != arg && isnamestart(arg[0])) {
          for (char *p = arg; p < eq; p++)
            if (!isnamechar(*p))
              ok = 0;
        } else {
          ok = 0;
        }
        if (!ok) {
          fprintf(2, "sh: export: invalid assignment\n");
          laststatus = 2;
        } else if ((buf = malloc(MAXPATH)) == 0) {
          fprintf(2, "sh: out of memory\n");
          laststatus = 1;
        } else if (expand(eq + 1, buf, MAXPATH, &globbed) < 0) {
          fprintf(2, "sh: export: value too long\n");
          laststatus = 1;
        } else if (setvar(arg, eq - arg, buf) < 0) {
          fprintf(2, "sh: export: too many variables or value too long\n");
          laststatus = 1;
        } else {
          laststatus = 0;
        }
      }
    } else {
      struct cmd *parsed = parsecmd(cmd);
      if (parsed == 0)
        continue;
      int background = parsed->type == BACK;
      struct cmd *run = background ? ((struct backcmd *)parsed)->cmd : parsed;
      int pid = fork();
      if (pid < 0) {
        freeparse();
        fprintf(2, "sh: fork failed\n");
        continue;
      }
      if (pid == 0) {
        setpgid(0, getpid());
        sigaction(SIGINT, SIG_DFL);
        sigaction(SIGTSTP, SIG_DFL);
        runcmd(run);
      }
      // The child owns its fork copy; the parent no longer needs the tree.
      freeparse();
      setpgid(pid, pid);
      if (background) {
        job_add(pid, 0);
        printf("[%d] %d\n", pid, pid);
      } else {
        tcsetpgrp(pid);
        job_wait(pid);
      }
    }
  }
  // A script reports the status of its last command; an interactive
  // shell that reaches end of input keeps exiting successfully.
  exit(in ? laststatus : 0);
}

void
panic(char *s)
{
  fprintf(2, "%s\n", s);
  exit(1);
}

int
fork1(void)
{
  int pid;

  pid = fork();
  if (pid == -1)
    panic("fork");
  return pid;
}

//PAGEBREAK!
// Constructors

// Bound per-line allocations; the input buffer is 100 bytes.
// Track allocations independently of tree links to also reclaim incomplete
// trees after a syntax error or allocation failure.
static void *parseallocs[100];
static int nparseallocs;
static int parsefailed;
// Set when gettoken() met a quote that is never closed.
static int quoteerror;

void
freeparse(void)
{
  while (nparseallocs)
    free(parseallocs[--nparseallocs]);
}

static struct cmd *
parseerror(char *message)
{
  if (!parsefailed)
    fprintf(2, "sh: %s\n", message);
  parsefailed = 1;
  return 0;
}

static void *
alloccmd(uint size)
{
  void *node;
  if (parsefailed)
    return 0;
  if (nparseallocs == sizeof(parseallocs) / sizeof(parseallocs[0]))
    return parseerror("command too complex");
  if ((node = malloc(size)) == 0)
    return parseerror("out of memory");
  parseallocs[nparseallocs++] = node;
  memset(node, 0, size);
  return node;
}

struct cmd *
execcmd(void)
{
  struct execcmd *cmd;

  cmd = alloccmd(sizeof(*cmd));
  if (cmd == 0)
    return 0;
  cmd->type = EXEC;
  return (struct cmd *)cmd;
}

struct cmd *
redircmd(struct cmd *subcmd, char *file, char *efile, int mode, int fd)
{
  struct redircmd *cmd;

  cmd = alloccmd(sizeof(*cmd));
  if (cmd == 0)
    return 0;
  cmd->type = REDIR;
  cmd->cmd = subcmd;
  cmd->file = file;
  cmd->efile = efile;
  cmd->mode = mode;
  cmd->fd = fd;
  return (struct cmd *)cmd;
}

struct cmd *
pipecmd(struct cmd *left, struct cmd *right)
{
  struct pipecmd *cmd;

  cmd = alloccmd(sizeof(*cmd));
  if (cmd == 0)
    return 0;
  cmd->type = PIPE;
  cmd->left = left;
  cmd->right = right;
  return (struct cmd *)cmd;
}

struct cmd *
listcmd(struct cmd *left, struct cmd *right)
{
  struct listcmd *cmd;

  cmd = alloccmd(sizeof(*cmd));
  if (cmd == 0)
    return 0;
  cmd->type = LIST;
  cmd->left = left;
  cmd->right = right;
  return (struct cmd *)cmd;
}

struct cmd *
backcmd(struct cmd *subcmd)
{
  struct backcmd *cmd;

  cmd = alloccmd(sizeof(*cmd));
  if (cmd == 0)
    return 0;
  cmd->type = BACK;
  cmd->cmd = subcmd;
  return (struct cmd *)cmd;
}

struct cmd *
logiccmd(int type, struct cmd *left, struct cmd *right)
{
  struct logiccmd *cmd;

  cmd = alloccmd(sizeof(*cmd));
  if (cmd == 0)
    return 0;
  cmd->type = type;
  cmd->left = left;
  cmd->right = right;
  return (struct cmd *)cmd;
}
//PAGEBREAK!
// Parsing

char whitespace[] = " \t\r\n\v";
char symbols[] = "<|>&;()";

int
gettoken(char **ps, char *es, char **q, char **eq)
{
  char *s;
  int ret;

  s = *ps;
  while (s < es && strchr(whitespace, *s))
    s++;
  if (q)
    *q = s;
  ret = *s;
  switch (*s) {
  case 0:
    break;
  case '|':
  case '(':
  case ')':
  case ';':
  case '&':
  case '<':
    s++;
    break;
  case '>':
    s++;
    if (*s == '>') {
      ret = '+';
      s++;
    }
    break;
  default:
    ret = 'a';
    while (s < es && !strchr(whitespace, *s) && !strchr(symbols, *s)) {
      if (*s == '"' || *s == '\'') {
        // A quoted run keeps its spaces and symbols; the quotes themselves
        // stay in the token and are removed when the argument is expanded.
        char quote = *s++;

        while (s < es && *s != quote)
          s++;
        if (s >= es) {
          quoteerror = 1;
          break;
        }
        s++; // the closing quote
      } else {
        s++;
      }
    }
    break;
  }
  if (eq)
    *eq = s;

  while (s < es && strchr(whitespace, *s))
    s++;
  *ps = s;
  return ret;
}

int
peek(char **ps, char *es, char *toks)
{
  char *s;

  s = *ps;
  while (s < es && strchr(whitespace, *s))
    s++;
  *ps = s;
  return *s && strchr(toks, *s);
}

struct cmd *parseline(char **, char *);
struct cmd *parseandor(char **, char *);
struct cmd *parsepipe(char **, char *);
struct cmd *parseexec(char **, char *);
struct cmd *nulterminate(struct cmd *);

struct cmd *
parsecmd(char *s)
{
  char *es;
  struct cmd *cmd;

  parsefailed = 0;
  quoteerror = 0;
  es = s + strlen(s);
  cmd = parseline(&s, es);
  peek(&s, es, "");
  if (quoteerror)
    parseerror("unterminated quote");
  else if (s != es)
    parseerror("syntax");
  if (parsefailed) {
    freeparse();
    return 0;
  }
  nulterminate(cmd);
  return cmd;
}

struct cmd *
parseline(char **ps, char *es)
{
  struct cmd *cmd;

  cmd = parseandor(ps, es);
  while (!parsefailed && peek(ps, es, "&")) {
    gettoken(ps, es, 0, 0);
    cmd = backcmd(cmd);
  }
  if (!parsefailed && peek(ps, es, ";")) {
    gettoken(ps, es, 0, 0);
    cmd = listcmd(cmd, parseline(ps, es));
  }
  return cmd;
}

// && and || bind tighter than ; and & and looser than |; left-associative.
struct cmd *
parseandor(char **ps, char *es)
{
  struct cmd *cmd;
  char *s;
  int op;

  cmd = parsepipe(ps, es);
  while (!parsefailed) {
    s = *ps;
    while (s < es && strchr(whitespace, *s))
      s++;
    if (s + 1 >= es)
      break;
    if (s[0] == '&' && s[1] == '&')
      op = AND;
    else if (s[0] == '|' && s[1] == '|')
      op = OR;
    else
      break;
    *ps = s + 2;
    cmd = logiccmd(op, cmd, parsepipe(ps, es));
  }
  return cmd;
}

struct cmd *
parsepipe(char **ps, char *es)
{
  struct cmd *cmd;

  cmd = parseexec(ps, es);
  if (!parsefailed && peek(ps, es, "|")) {
    // "||" belongs to parseandor: do not eat its first bar as a pipe.
    if ((*ps)[1] == '|')
      return cmd;
    gettoken(ps, es, 0, 0);
    cmd = pipecmd(cmd, parsepipe(ps, es));
  }
  return cmd;
}

struct cmd *
parseredirs(struct cmd *cmd, char **ps, char *es)
{
  int tok;
  char *q, *eq;

  while (!parsefailed && peek(ps, es, "<>")) {
    tok = gettoken(ps, es, 0, 0);
    if (gettoken(ps, es, &q, &eq) != 'a')
      return parseerror("missing file for redirection");
    switch (tok) {
    case '<':
      cmd = redircmd(cmd, q, eq, O_RDONLY, 0);
      break;
    case '>':
      cmd = redircmd(cmd, q, eq, O_WRONLY | O_CREATE | O_TRUNC, 1);
      break;
    case '+': // >>
      cmd = redircmd(cmd, q, eq, O_WRONLY | O_CREATE | O_APPEND, 1);
      break;
    }
  }
  return cmd;
}

struct cmd *
parseblock(char **ps, char *es)
{
  struct cmd *cmd;

  if (!peek(ps, es, "("))
    return parseerror("expected (");
  gettoken(ps, es, 0, 0);
  cmd = parseline(ps, es);
  if (parsefailed)
    return 0;
  if (!peek(ps, es, ")"))
    return parseerror("syntax - missing )");
  gettoken(ps, es, 0, 0);
  cmd = parseredirs(cmd, ps, es);
  return cmd;
}

struct cmd *
parseexec(char **ps, char *es)
{
  char *q, *eq;
  int tok, argc;
  struct execcmd *cmd;
  struct cmd *ret;

  if (peek(ps, es, "("))
    return parseblock(ps, es);

  ret = execcmd();
  if (ret == 0)
    return 0;
  cmd = (struct execcmd *)ret;

  argc = 0;
  ret = parseredirs(ret, ps, es);
  while (!parsefailed && !peek(ps, es, "|)&;")) {
    if ((tok = gettoken(ps, es, &q, &eq)) == 0)
      break;
    if (tok != 'a')
      return parseerror("syntax");
    cmd->argv[argc] = q;
    cmd->eargv[argc] = eq;
    argc++;
    if (argc >= MAXARGS)
      return parseerror("too many args");
    ret = parseredirs(ret, ps, es);
  }
  cmd->argv[argc] = 0;
  cmd->eargv[argc] = 0;
  return ret;
}

// NUL-terminate all the counted strings.
struct cmd *
nulterminate(struct cmd *cmd)
{
  int i;
  struct backcmd *bcmd;
  struct execcmd *ecmd;
  struct listcmd *lcmd;
  struct logiccmd *acmd;
  struct pipecmd *pcmd;
  struct redircmd *rcmd;

  if (cmd == 0)
    return 0;

  switch (cmd->type) {
  case EXEC:
    ecmd = (struct execcmd *)cmd;
    for (i = 0; ecmd->argv[i]; i++)
      *ecmd->eargv[i] = 0;
    break;

  case REDIR:
    rcmd = (struct redircmd *)cmd;
    nulterminate(rcmd->cmd);
    *rcmd->efile = 0;
    break;

  case PIPE:
    pcmd = (struct pipecmd *)cmd;
    nulterminate(pcmd->left);
    nulterminate(pcmd->right);
    break;

  case LIST:
    lcmd = (struct listcmd *)cmd;
    nulterminate(lcmd->left);
    nulterminate(lcmd->right);
    break;

  case AND:
  case OR:
    acmd = (struct logiccmd *)cmd;
    nulterminate(acmd->left);
    nulterminate(acmd->right);
    break;

  case BACK:
    bcmd = (struct backcmd *)cmd;
    nulterminate(bcmd->cmd);
    break;
  }
  return cmd;
}
