#!/usr/bin/env python3
"""Every system call must be registered in all three places.

kernel/syscall.h defines the number, kernel/syscall.c dispatches it and
user/usys.pl generates the stub.  A name missing from one of them either
never reaches the kernel or reaches an unknown number, and neither shows
up until the program runs -- so the three lists are compared here.

Uses only the standard library.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def numbers():
    text = (ROOT / "kernel" / "syscall.h").read_text()
    return {m.group(1): int(m.group(2))
            for m in re.finditer(r"^#define\s+SYS_(\w+)\s+(\d+)\s*$", text, re.M)}


def handlers():
    text = (ROOT / "kernel" / "syscall.c").read_text()
    return {m.group(1): m.group(2)
            for m in re.finditer(r"\[SYS_(\w+)\]\s*=\s*(\w+)\s*,", text)}


def stubs():
    text = (ROOT / "user" / "usys.pl").read_text()
    return {m.group(1) for m in re.finditer(r'entry\("(\w+)"\)', text)}


class SyscallRegistration(unittest.TestCase):
    def test_every_number_has_a_handler(self):
        defined = numbers()
        self.assertTrue(defined)
        missing = sorted(set(defined) - set(handlers()))
        self.assertEqual(missing, [], f"no handler in kernel/syscall.c: {missing}")

    def test_every_handler_is_named_after_its_call(self):
        for name, handler in handlers().items():
            self.assertEqual(handler, "sys_" + name)

    def test_every_number_has_a_user_stub(self):
        missing = sorted(set(numbers()) - stubs())
        self.assertEqual(missing, [], f"no entry() in user/usys.pl: {missing}")

    def test_no_stub_without_a_number(self):
        extra = sorted(stubs() - set(numbers()))
        self.assertEqual(extra, [], f"stub without a SYS_ define: {extra}")

    def test_numbers_are_dense_and_unique(self):
        values = sorted(numbers().values())
        self.assertEqual(values, list(range(1, len(values) + 1)))


if __name__ == "__main__":
    unittest.main()
