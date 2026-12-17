#!/usr/bin/env python3
"""Interactive shell regressions; uses a fresh, disposable fs.img per case.

Run serially with other QEMU tests in this checkout. Both CPU configurations
are covered in CI. Every assertion examines output after its own command.
"""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import re
import time

spec = importlib.util.spec_from_file_location("harness", Path(__file__).with_name("test-xv6.py"))
h = importlib.util.module_from_spec(spec)
spec.loader.exec_module(h)


def expect(q, start, pattern, timeout=15):
    deadline = time.monotonic() + timeout
    while True:
        q.read()
        output = q.output[start:]
        if re.search(r"panic:|init: starting login|login: ", output):
            raise RuntimeError(f"shell/session failed: {output[-1500:]!r}")
        if re.search(pattern, output, re.M):
            return output
        if q.proc.poll() is not None or time.monotonic() >= deadline:
            raise RuntimeError(f"expected {pattern!r}: {output[-1500:]!r}")
        time.sleep(0.005)


def command(q, text):
    q.read()
    start = len(q.output)
    q.cmd(text + "\n")
    return expect(q, start, r"\$ \Z")


def command_async(q, text, timeout=15):
    """Like command(), for use while another process group writes to the
    console: the writer may print after the prompt, so do not require the
    prompt to be the last output."""
    q.read()
    start = len(q.output)
    q.cmd(text + "\n")
    return expect(q, start, r"\$ ", timeout=timeout)


def joblist(q, timeout=15):
    """The shell's job table; a background writer may interleave it."""
    return command_async(q, "jobs", timeout=timeout)


def stopped(q, pg, timeout=5):
    """Wait for the shell to report job pg as stopped.

    Group signals are delivered per member, not atomically.
    """
    deadline = time.monotonic() + timeout
    output = joblist(q, timeout=timeout)
    while f"[{pg}] stopped" not in output:
        assert time.monotonic() < deadline, f"[{pg}] did not stop"
        time.sleep(0.02)
        output = joblist(q, timeout=timeout)
    return output


def gone(q, pg, timeout=5):
    """Wait for job pg to leave the shell's job table.

    waitpg() reports a group's first zombie, so members of an interrupted
    group may still be exiting when the prompt returns. The deadline is
    what separates "the interrupt reached the job" from "it did not".
    """
    deadline = time.monotonic() + timeout
    while True:
        output = joblist(q, timeout=timeout)
        if f"[{pg}]" not in output:
            return output
        assert time.monotonic() < deadline, output
        time.sleep(0.02)


def shell_info(q):
    output = command(q, "/ps")
    rows = [line.split() for line in output.splitlines()
            if line.endswith("  sh") and line.split()[1] == "1"]
    assert len(rows) == 1, output
    row = rows[0]
    return int(row[0]), int(row[5]), int(row[6])  # pid, VSZ KiB, RSS KiB


def syntax(q):
    pid = shell_info(q)[0]
    command(q, "cd /home/alice")
    for text in ("echo >", "(echo x", "echo 1 2 3 4 5 6 7 8 9", "echo x )",
                 "echo x | >", "(echo x >)"):
        output = command(q, text)
        assert "sh: " in output, output
        assert shell_info(q)[0] == pid, "syntax error replaced shell"
        assert "\nrecovered\n" in command(q, "/echo recovered")
    command(q, "/echo cwd-preserved > marker")
    assert "\ncwd-preserved\n" in command(q, "/cat /home/alice/marker")


def lookup(q):
    command(q, "cd /home/alice")
    assert "\nfallback\n" in command(q, "echo fallback")
    assert "\nexec ./echo failed\n" in command(q, "./echo wrong-directory")
    command(q, "/ln /echo cat")
    assert "\nlocal\n" in command(q, "cat local")
    command(q, "echo absolute > marker")
    assert "\nabsolute\n" in command(q, "/cat marker")


def wait_for_sleep(q, pid):
    deadline = time.monotonic() + 5
    while True:
        output = command(q, "/ps")
        if re.search(rf"^{pid} +\d+ +\d+ +\d+ sleep .*  sleep$", output, re.M):
            return
        assert time.monotonic() < deadline, output


def sleep_command(q):
    assert "\nTEST RESULT /sleep 0\n" in command(q, "testrun /sleep 0")
    for args in ("", " 0 0", " -1", " 1.5", " 1x", " 86401", " 4294967296"):
        output = command(q, "testrun /sleep" + args)
        assert "\nTEST RESULT /sleep 2\n" in output, output

    output = command(q, "sleep 86400 &")
    pid = int(re.search(r"^\[(\d+)\] \1$", output, re.M)[1])
    wait_for_sleep(q, pid)
    command(q, f"bg {pid}")  # Deliver SIGCONT to an already sleeping job.
    # Check the actual guest ticks and allow the background job to handle SIGCONT.
    output = command(q, "testrun /trace -e pause /sleep 01")
    assert re.search(r" pause\(0x[Aa],[^)]*\) = 0$", output, re.M), output
    assert "\nTEST RESULT /trace 0\n" in output, output
    wait_for_sleep(q, pid)
    command(q, f"kill {pid}")
    gone(q, pid)


def memory(q):
    command(q, "echo warm | cat > shwarm")
    before = shell_info(q)
    for _ in range(1200):
        command(q, "echo x")
    after = shell_info(q)
    print(f"shell memory: {before} -> {after}", flush=True)
    assert after[0] == before[0], "shell restarted"
    assert after[1] == before[1] and after[2] <= before[2] + 4, (before, after)
    for _ in range(100):
        command(q, "echo x | >")  # reclaim incomplete trees too
    after_errors = shell_info(q)
    assert after_errors[0:2] == before[0:2] and after_errors[2] <= before[2] + 4, (before, after_errors)


def append(q):
    command(q, "echo abcdef > afile")
    command(q, "echo xy >> afile")
    assert "\nabcdef\nxy\n" in command(q, "cat afile")
    command(q, "echo first >> newfile")
    command(q, "echo second >> newfile")
    assert "\nfirst\nsecond\n" in command(q, "cat newfile")
    command(q, "echo reset > afile")
    assert "\nreset\n$ " in command(q, "cat afile")
    command(q, "cat <afile >copy")
    assert "\nreset\n" in command(q, "cat copy")


def jobs(q):
    pid = shell_info(q)[0]
    output = command(q, "top > bgout &")
    bg = int(re.search(r"^\[(\d+)\] \d+$", output, re.M)[1])
    for program in ("top", "top | cat"):
        for _ in range(3):
            # Interrupt a foreground job. The job is stopped before fg, and
            # because the console stream is the only clock this test has,
            # nothing else may write to it: fg installs the job as the
            # terminal's foreground group before resuming it, so a refresh
            # seen after fg proves a ^C sent now reaches the job.
            command(q, "/echo prior-success")
            start = len(q.output)
            q.cmd(program + "\n")
            expect(q, start, r"timer ticks, 1 tick = 100 ms\)\n")
            start = len(q.output)
            q.cmd(b"\x1a")
            output = expect(q, start, r"\$ \Z")
            pg = int(re.search(r"\[(\d+)\] stopped$", output, re.M)[1])
            stopped(q, pg)
            output = command(q, "/echo $?")
            assert "\n0\n" in output, output
            start = len(q.output)
            q.cmd(f"fg {pg}\n")
            expect(q, start, r"timer ticks, 1 tick = 100 ms\)\n")
            start = len(q.output)
            q.cmd(b"\x03")
            expect(q, start, r"\$ \Z")
            if program == "top":
                output = command(q, "/echo $?")
                assert "\n130\n" in output, output
            output = gone(q, pg)
            assert f"[{bg}] running" in output, output
            assert shell_info(q)[0] == pid
    # bg resumes a stopped job without handing over the terminal, so the
    # job keeps writing to the console; assert only on the job table.
    start = len(q.output)
    q.cmd("top\n")
    expect(q, start, r"timer ticks, 1 tick = 100 ms\)\n")
    start = len(q.output)
    q.cmd(b"\x1a")
    output = expect(q, start, r"\$ \Z")
    pg = int(re.search(r"\[(\d+)\] stopped$", output, re.M)[1])
    stopped(q, pg)
    start = len(q.output)
    q.cmd(f"bg {pg}\n")
    deadline = time.monotonic() + 5
    while f"[{pg}] running" not in joblist(q):
        assert time.monotonic() < deadline, "group did not resume"
        time.sleep(0.02)
    command_async(q, f"kill {pg}")
    command_async(q, f"kill {bg}")


def status(q):
    # && and || short-circuit on the left side's exit status.
    output = command(q, "/echo left && /echo right")
    assert "\nleft\n" in output and "\nright\n" in output, output

    output = command(q, "/nope && /echo skipped")
    assert "exec /nope failed" in output, output
    assert "\nskipped\n" not in output, output

    output = command(q, "/nope || /echo recovered")
    assert "\nrecovered\n" in output, output

    output = command(q, "/echo done || /echo skipped")
    assert "\nskipped\n" not in output, output

    # $? is the status of the command just finished on the same line; exec
    # failure must be 127, not 0.
    assert "\n127\n" in command(q, "/nope; /echo $?"), "exec failure not 127"
    assert "\n0\n" in command(q, "/echo hi; /echo $?"), "success not 0"

    # A failed builtin sets $? for the next line.
    command(q, "cd /no-such-dir")
    assert "\n1\n" in command(q, "/echo $?"), "cd failure not 1"

    # A completed foreground command can return -1. Seed the shell
    # with a success so retaining the prior status cannot pass.
    command(q, "/echo prior-success")
    command(q, "/sigtest --exit-minus-one")
    output = command(q, "/echo $?")
    assert "\n-1\n" in output, output

    # The rightmost command decides a pipeline's status.
    assert "\n0\n" in command(q, "/nope | /wc; /echo $?"), "pipe status"

    # | binds tighter than &&: the pipeline runs, then the test decides.
    output = command(q, "/ls / | /grep sh && /echo hit")
    assert "\nhit\n" in output, output

    # true and false (batch 21) give the conditionals a stable input.
    output = command(q, "false && /echo bad")
    assert "\nbad\n" not in output, output
    assert "\nok\n" in command(q, "false || /echo ok")
    assert "\n1\n" in command(q, "false; /echo $?"), "false is not 1"
    assert "\n0\n" in command(q, "true; /echo $?"), "true is not 0"


def script(q):
    # /etc/rc runs before the first login.  In a freshly built image it is
    # the only thing that creates /tmp: the DevLink agent exits at its
    # first read when make qemu has no virtio-serial device, before its own
    # mkdir.
    output = command(q, "/ls /")
    assert re.search(r"^tmp +\d+ +\d+ +\d+$", output, re.M), output
    output = command(q, "/ls -l /etc/rc")
    assert re.search(r"^-rwxr-xr-x 1 0 0 \d+ rc *$", output, re.M), output

    command(q, "cd /")
    # Without "#!" the shell still runs a file given as its argument.
    command(q, "echo echo plain-ok > plain.sh")
    assert "\nplain-ok\n" in command(q, "/sh plain.sh")

    # A script run through the shell skips its "#!" line and comments
    # instead of trying to execute them.
    command(q, "echo #!/sh > note.sh")
    command(q, "echo # a comment >> note.sh")
    command(q, "echo echo note-ok >> note.sh")
    output = command(q, "/sh note.sh")
    assert "\nnote-ok\n" in output, output
    assert "failed" not in output, output

    # With "#!" the kernel runs the interpreter and passes the script path
    # plus the caller's arguments.
    command(q, "echo #!/sh > s.sh")
    command(q, "echo echo shebang-ok >> s.sh")
    command(q, "/chmod 755 s.sh")
    assert "\nshebang-ok\n" in command(q, "./s.sh")

    # The single argument on the "#!" line comes first, then the script
    # path, then the caller's arguments.
    command(q, "echo #!/echo hi > arg.sh")
    command(q, "/chmod 755 arg.sh")
    output = command(q, "./arg.sh tail")
    assert "\nhi ./arg.sh tail\n" in output, output

    # A script reports the status of its last command.
    command(q, "echo /nope > fail.sh")
    assert "\n127\n" in command(q, "/sh fail.sh; /echo $?")

    # A file the caller may not execute is not run at all.
    command(q, "echo #!/sh > noexec.sh")
    output = command(q, "./noexec.sh")
    assert "exec ./noexec.sh failed" in output, output

    # A relative interpreter is refused: it would be resolved against a
    # directory exec does not control.
    command(q, "echo #!sh > rel.sh")
    command(q, "/chmod 755 rel.sh")
    assert "exec ./rel.sh failed" in command(q, "./rel.sh")

    # So is an empty one.
    command(q, "echo #! > empty.sh")
    command(q, "/chmod 755 empty.sh")
    assert "exec ./empty.sh failed" in command(q, "./empty.sh")

    # Only one level is resolved: an interpreter that is itself a script
    # is not an ELF program.
    command(q, "echo #!/sh > inner.sh")
    command(q, "/chmod 755 inner.sh")
    command(q, "echo #!/inner.sh > outer.sh")
    command(q, "/chmod 755 outer.sh")
    assert "exec ./outer.sh failed" in command(q, "./outer.sh")

    # An ELF program is unaffected.
    assert "\nstill-elf\n" in command(q, "/echo still-elf")


def codes(q):
    # Exit status contract (batch 21): 0 success, 1 operation or I/O
    # failure, 2 usage error.  testrun reports the child's real status.
    command(q, "cd /")
    assert "\nTEST RESULT /true 0\n" in command(q, "testrun /true")
    assert "\nTEST RESULT /false 1\n" in command(q, "testrun /false")
    assert "\nTEST RESULT /mkdir 2\n" in command(q, "testrun /mkdir")
    assert "\nTEST RESULT /rm 2\n" in command(q, "testrun /rm")

    # A missing path is an operation failure, not a success.
    assert "\nTEST RESULT /mkdir 1\n" in command(q, "testrun /mkdir /no/such/dir")
    assert "\nTEST RESULT /rm 1\n" in command(q, "testrun /rm /no/such/file")
    assert "\nTEST RESULT /ls 1\n" in command(q, "testrun /ls /no/such/path")
    assert "\nTEST RESULT /cat 1\n" in command(q, "testrun /cat /no/such/file")

    # ls still lists every path it can before reporting the failure.
    output = command(q, "testrun /ls / /no/such/path")
    assert re.search(r"^etc +\d+ +\d+ +\d+$", output, re.M), output
    assert "\nTEST RESULT /ls 1\n" in output, output

    # The success paths keep returning 0.
    assert "\nTEST RESULT /mkdir 0\n" in command(q, "testrun /mkdir /codes-dir")
    assert "\nTEST RESULT /ls 0\n" in command(q, "testrun /ls /codes-dir")
    assert "\nTEST RESULT /rm 0\n" in command(q, "testrun /rm /codes-dir")
    assert "\nTEST RESULT /cat 0\n" in command(q, "testrun /cat /etc/rc")

    # Running out of inodes or blocks is an operation failure too, not a
    # silent success.  Fill the image until a create fails, then check.
    n = 0
    while n < 500:
        output = command(q, f"echo x > /fill{n}")
        if f"open /fill{n} failed" in output:
            break
        n += 1
    else:
        raise AssertionError("the image never filled up")
    output = command(q, "testrun /mkdir /full")
    assert "\nTEST RESULT /mkdir 1\n" in output, output


def stat_value(text, key):
    match = re.search(rf"\b{key}=(\d+)", text)
    assert match, text
    return int(match.group(1))


def pwd(q):
    # The root and a home directory.
    command(q, "cd /")
    assert "\n/\n" in command(q, "/pwd")
    command(q, "cd /home/alice")
    assert "\n/home/alice\n" in command(q, "/pwd")

    # Nested directories and ..
    command(q, "/mkdir n1")
    command(q, "cd n1")
    command(q, "/mkdir n2")
    command(q, "cd n2")
    assert "\n/home/alice/n1/n2\n" in command(q, "/pwd")
    command(q, "cd ..")
    assert "\n/home/alice/n1\n" in command(q, "/pwd")

    # pwd must not change the working directory: a relative path still
    # resolves after it ran.
    command(q, "/echo marker > m.txt")
    command(q, "/pwd")
    assert "\nmarker\n" in command(q, "/cat m.txt")

    # A name that exactly fills DIRSIZ is not truncated.
    command(q, "cd /home/alice")
    command(q, "/mkdir 12345678901234")
    command(q, "cd 12345678901234")
    assert "\n/home/alice/12345678901234\n" in command(q, "/pwd")

    # An unlinked working directory fails instead of printing a guess.
    command(q, "cd /home/alice")
    command(q, "/mkdir gone")
    command(q, "cd gone")
    command(q, "/rm /home/alice/gone")
    output = command(q, "testrun /pwd")
    assert "\nTEST RESULT /pwd 1\n" in output, output
    # A diagnostic, not a path: nothing may look like an answer.
    assert "pwd: " in output, output
    assert not re.search(r"^/\S*$", output, re.M), output
    command(q, "cd /home/alice")
    assert "\n/home/alice\n" in command(q, "/pwd")

    # A usage error is 2, as for every command of batch 21.
    assert "\nTEST RESULT /pwd 2\n" in command(q, "testrun /pwd extra")

    # Repeating the walk leaks neither file descriptors nor memory.
    before = command(q, "testrun /check --stats")
    for _ in range(50):
        command(q, "/pwd")
    after = command(q, "testrun /check --stats")
    assert stat_value(after, "fd") == stat_value(before, "fd"), (before, after)
    assert stat_value(after, "vma") == stat_value(before, "vma"), (before, after)
    assert stat_value(after, "violations") == 0, after

    # Deep enough to exceed what the walk can express: it must fail with
    # a diagnostic, never print a truncated path.
    depth = 0
    while depth < 80:
        output = command(q, "testrun /pwd")
        if "path too long" in output:
            assert "\nTEST RESULT /pwd 1\n" in output, output
            break
        depth += 1
        mkdir = command(q, "/mkdir d")
        assert "failed" not in mkdir, mkdir
        command(q, "cd d")
    else:
        raise AssertionError("pwd never reported a path that is too long")
    assert depth > 20, depth


def cat_text(q, path):
    # The first line of the output is the echoed command itself.
    return "\n".join(command(q, f"/cat {path}").splitlines()[1:])


def cp(q):
    # Usage errors are 2, as for every command of batch 21.
    assert "\nTEST RESULT /cp 2\n" in command(q, "testrun /cp")
    assert "\nTEST RESULT /cp 2\n" in command(q, "testrun /cp a b c")

    command(q, "cd /home/alice")

    # An empty file copies to an empty file.
    command(q, "/echo > empty.txt")
    assert "\nTEST RESULT /cp 0\n" in command(q, "testrun /cp empty.txt empty.cpy")
    output = command(q, "/ls -l empty.cpy")
    assert re.search(r"^-rw-r--r-- 1 \d+ \d+ 0 empty\.cpy", output, re.M), output

    # A file that spans several blocks copies byte for byte.
    assert "\nTEST RESULT /cp 0\n" in command(q, "testrun /cp /README readme.cpy")
    assert cat_text(q, "readme.cpy") == cat_text(q, "/README")

    # An existing destination is refused and left exactly as it was.
    before = cat_text(q, "readme.cpy")
    assert "\nTEST RESULT /cp 1\n" in command(q, "testrun /cp /README readme.cpy")
    assert cat_text(q, "readme.cpy") == before

    # So is a directory or a missing path as the source.
    assert "\nTEST RESULT /cp 1\n" in command(q, "testrun /cp /home/alice dir.cpy")
    assert "\nTEST RESULT /cp 1\n" in command(q, "testrun /cp /no/such/file out.cpy")
    assert "ls: cannot open dir.cpy" in command(q, "/ls dir.cpy")

    # A destination that is a hard link to the source is refused too, and
    # neither name changes.
    command(q, "/ln /README alias.txt")
    before_alias = cat_text(q, "alias.txt")
    assert "\nTEST RESULT /cp 1\n" in command(q, "testrun /cp /README alias.txt")
    assert cat_text(q, "alias.txt") == before_alias

    # Concurrent creates of one name: exactly one wins.  The shell parses
    # one command per line, so the three attempts are three background
    # lines; each writes its result to its own file, because concurrent
    # console writes interleave and would corrupt the counting.  Each line
    # waits for its job number before the next is typed: three long lines
    # sent at once overflow the console input buffer.
    for i in range(3):
        start = len(q.output)
        q.cmd(f"testrun /cp /README race.dst > /r{i}.log &\n")
        expect(q, start, r"\[\d+\] \d+", timeout=10)
    statuses = []
    deadline = time.monotonic() + 25
    while len(statuses) < 3 and time.monotonic() < deadline:
        statuses = []
        for i in range(3):
            # The losers write their diagnostic to the console after the
            # prompt, so this must not require the prompt to come last.
            output = command_async(q, f"/cat /r{i}.log")
            match = re.search(r"TEST RESULT /cp (-?\d+)", output)
            if match:
                statuses.append(int(match.group(1)))
        if len(statuses) < 3:
            time.sleep(0.2)
    assert sorted(statuses) == [0, 1, 1], statuses
    command(q, "/echo sync")
    assert cat_text(q, "race.dst") == cat_text(q, "/README")

    # Running out of inodes or blocks is a failure, and it leaves no name
    # behind when the create itself was refused.
    n = 0
    while n < 500:
        output = command(q, f"echo x > /fillcp{n}")
        if f"open /fillcp{n} failed" in output:
            break
        n += 1
    else:
        raise AssertionError("the image never filled up")
    assert "\nTEST RESULT /cp 1\n" in command(q, "testrun /cp /README full.cpy")
    assert "ls: cannot open /full.cpy" in command(q, "/ls /full.cpy")


def umask_case(q):
    # The default mask is 0.
    assert "\n0000\n" in command(q, "umask")

    command(q, "cd /home/alice")
    # 022 leaves 0644 alone.
    command(q, "umask 022")
    assert "\n0022\n" in command(q, "umask")
    command(q, "/echo x > f022")
    output = command(q, "/ls -l f022")
    assert re.search(r"^-rw-r--r-- 1 \d+ \d+ \d+ f022", output, re.M), output

    # 077 makes new files 0600 and new directories 0700.
    command(q, "umask 077")
    assert "\n0077\n" in command(q, "umask")
    command(q, "/echo x > f077")
    command(q, "/mkdir d077")
    output = command(q, "/ls -l f077")
    assert re.search(r"^-rw------- 1 \d+ \d+ \d+ f077", output, re.M), output
    output = command(q, "/ls -l d077")
    # ls on a directory lists its contents, so the directory's own mode is
    # the "." entry.
    assert re.search(r"^drwx------ \d+ \d+ \d+ \d+ \.", output, re.M), output

    # A child inherits the mask: an external command is bound by it too.
    command(q, "/mkdir dchild")
    output = command(q, "/ls -l dchild")
    assert re.search(r"^drwx------ \d+ \d+ \d+ \d+ \.", output, re.M), output

    # A sibling is isolated: a script that sets its own mask does not
    # change this shell's.  The script copies a file so that the name is
    # created by the inner shell, not by the redirect that writes it.
    command(q, "echo umask 022 > mask.sh")
    command(q, "echo /cp /README inner.txt >> mask.sh")
    command(q, "/sh mask.sh")
    output = command(q, "/ls -l inner.txt")
    assert re.search(r"^-rw-r--r-- ", output, re.M), output
    assert "\n0077\n" in command(q, "umask")
    command(q, "/echo x > after.txt")
    output = command(q, "/ls -l after.txt")
    assert re.search(r"^-rw------- ", output, re.M), output

    # An invalid mode leaves the mask alone and reports a usage error.
    for bad in ("8", "-1", "7777", "abc", "0x1f", "022 022"):
        output = command(q, f"umask {bad}")
        assert "invalid mode" in output, output
        assert "\n0077\n" in command(q, "umask")
    command(q, "umask 8")
    assert "\n2\n" in command(q, "/echo $?"), "an invalid mode is not 2"

    # Existing files are untouched, and chmod still works.
    command(q, "/chmod 0666 f077")
    command(q, "umask 077")
    output = command(q, "/ls -l f077")
    assert re.search(r"^-rw-rw-rw- ", output, re.M), output


def mv(q):
    command(q, "cd /home/alice")

    # A regular file: rename, and a target that is already taken.
    command(q, "/echo hello > a.txt")
    assert "\nTEST RESULT /mv 0\n" in command(q, "testrun /mv a.txt b.txt")
    assert "\nhello\n" in command(q, "/cat b.txt")
    assert "ls: cannot open a.txt" in command(q, "/ls a.txt")
    command(q, "/echo other > c.txt")
    assert "\nTEST RESULT /mv 0\n" in command(q, "testrun /mv c.txt b.txt")
    assert "\nother\n" in command(q, "/cat b.txt")

    # Usage and missing source.
    assert "\nTEST RESULT /mv 2\n" in command(q, "testrun /mv")
    assert "\nTEST RESULT /mv 1\n" in command(q, "testrun /mv /no/such/file x")

    # A directory keeps its parent: only the name changes.
    command(q, "/mkdir d1")
    command(q, "/echo inner > d1/f")
    assert "\nTEST RESULT /mv 0\n" in command(q, "testrun /mv d1 d2")
    assert "\ninner\n" in command(q, "/cat d2/f")
    assert "ls: cannot open d1" in command(q, "/ls d1")

    # A directory may change parent; its ".." follows, which is what
    # pwd walks when it rebuilds the path.
    command(q, "/mkdir p")
    assert "\nTEST RESULT /mv 0\n" in command(q, "testrun /mv d2 p/d2")
    assert "\ninner\n" in command(q, "/cat p/d2/f")
    command(q, "cd p/d2")
    assert "/home/alice/p/d2" in command(q, "/pwd")
    command(q, "cd /home/alice")

    # It may not move inside itself, and it may not take a name that is
    # already taken -- by a file or by a directory.
    assert "\nTEST RESULT /mv 1\n" in command(q, "testrun /mv p p/d2/loop")
    assert "\ninner\n" in command(q, "/cat p/d2/f")
    command(q, "/echo taken > taken.txt")
    assert "\nTEST RESULT /mv 1\n" in command(q, "testrun /mv p taken.txt")
    assert "\ntaken\n" in command(q, "/cat taken.txt")
    command(q, "/mkdir occupied")
    assert "\nTEST RESULT /mv 1\n" in command(q, "testrun /mv p occupied")
    assert "ls: cannot open p" not in command(q, "/ls p")


def expand(q):
    command(q, "cd /home/alice")

    # Quotes are removed and keep spaces and shell symbols together.
    assert "\na b c\n" in command(q, '/echo "a b" c')
    assert "\nx  y\n" in command(q, "/echo 'x  y'")
    assert "\nabc\n" in command(q, '/echo a"b"c')
    assert "\na;b\n" in command(q, '/echo "a;b"')
    # Nothing is substituted inside single quotes.
    assert "\n$?\n" in command(q, "/echo '$?'")
    # A quote that is never closed is a syntax error.
    output = command(q, '/echo "unterminated')
    assert "sh: " in output, output

    # Variables live in this shell; exec() has no environment block.
    command(q, "export NAME=world")
    assert "\nhello world\n" in command(q, "/echo hello $NAME")
    assert "\nworld\n" in command(q, '/echo "$NAME"')
    assert "\n$NAME\n" in command(q, "/echo '$NAME'")
    assert "\n end\n" in command(q, "/echo $UNSET end")
    assert "\nNAME=world\n" in command(q, "export")
    # An invalid assignment is a usage error and leaves the table alone.
    command(q, "export 1x=2")
    assert "\n2\n" in command(q, "/echo $?"), "an invalid export is not 2"
    assert "\nNAME=world\n" in command(q, "export")
    # $? still expands inside double quotes.
    command(q, "/nope")
    assert "\n127\n" in command(q, '/echo "$?"')

    # Patterns expand against the directory, sorted by name.
    command(q, "/echo a1 > a1")
    command(q, "/echo a2 > a2")
    command(q, "/echo b1 > b1")
    output = command(q, "/echo a*")
    assert "\na1 a2\n" in output, output
    output = command(q, "/echo ?1")
    assert "\na1 b1\n" in output, output
    # A quoted pattern is literal, and so is one that matches nothing.
    assert "\n*\n" in command(q, '/echo "*"')
    assert "\nzz*\n" in command(q, "/echo zz*")
    # A directory prefix is kept.
    command(q, "/mkdir sub")
    command(q, "/echo x > sub/one.txt")
    command(q, "/echo x > sub/two.txt")
    output = command(q, "/echo sub/*.txt")
    assert "sub/one.txt sub/two.txt" in output, output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpus", type=int, choices=(1, 3), default=int(os.environ.get("CPUS", "3")))
    cases = {"syntax": syntax, "memory": memory, "append": append, "jobs": jobs,
             "lookup": lookup, "sleep": sleep_command, "status": status,
             "script": script, "codes": codes, "pwd": pwd, "cp": cp,
             "umask": umask_case, "mv": mv, "expand": expand}
    parser.add_argument("--case", choices=cases)
    args = parser.parse_args()
    h.config.cpus = args.cpus
    results = []
    try:
        for name, test in cases.items():
            if args.case and args.case != name:
                continue
            row = {"test": name, "status": "FAIL"}
            results.append(row)
            start = time.monotonic()
            try:
                with h.QEMU(True) as q:
                    q.wait_shell()
                    test(q)
                row["status"] = "PASS"
                print(f"PASS shell {name} CPU={args.cpus}", flush=True)
            except BaseException as exc:
                row["error"] = str(exc)
                raise
            finally:
                row["seconds"] = round(time.monotonic() - start, 3)
    finally:
        path = Path(h.config.artifacts) / f"{time.time_ns()}-shell-summary.json"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps({"cpus": args.cpus, "commit": h.git_metadata("rev-parse", "HEAD"),
                                    "dirty": h.git_metadata("status", "--short"),
                                    "results": results, "sessions": h.sessions}, indent=2))
        print(f"Summary: {path}", flush=True)
