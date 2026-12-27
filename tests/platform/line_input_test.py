"""Typed input in a real terminal: Tab, history and the arrow keys; and plain lines through a pipe, with editing off, and for scripts.

usage: line_input_test.py <line_input_echo>              the input alone
       line_input_test.py <pes_host> <data> <saves>      the career program (needs the installed game)
Exit 77: the build has no line editing, or the system has no pseudo-terminals.
"""
import os
import select
import subprocess
import sys
import time

try:
    import pty
except ImportError:
    sys.exit(77)

fails = 0


def check(what, ok, seen=""):
    global fails
    if not ok:
        fails += 1
        print(f"FAIL {what}: {seen[-600:]!r}")


class Terminal:
    def __init__(self, *command):
        self.master, slave = pty.openpty()
        self.p = subprocess.Popen(command, stdin=slave, stdout=slave, stderr=slave, close_fds=True, env={**os.environ, "TERM": "xterm", "LC_CTYPE": "en_US.UTF-8"})
        os.close(slave)

    def until(self, text, seconds=60):
        """What it wrote up to `text`."""
        seen, end = b"", time.time() + seconds
        while text.encode() not in seen and time.time() < end:
            if select.select([self.master], [], [], 0.2)[0]:
                try:
                    more = os.read(self.master, 65536)
                except OSError:
                    break
                if not more:
                    break
                seen += more
        return seen.decode(errors="replace")

    def ends(self, seconds):
        """Its exit code. Reads on meanwhile: on macOS a program cannot end while its terminal holds unread text."""
        self.until("\0", seconds)
        return self.p.wait(seconds)

    def type(self, keys, text, seconds=60):
        os.write(self.master, keys.encode())
        seen = self.until(text, seconds)
        check(f"{keys!r} gives {text!r}", text in seen, seen)
        return seen


UP, LEFT, TAB, END = "\x1b[A", "\x1b[D", "\t", "\x04"

if len(sys.argv) == 2:
    echo = sys.argv[1]
    piped = subprocess.run([echo], input="clu\tx\nsecond", capture_output=True, text=True).stdout
    check("a pipe gives plain lines", piped == "plain\n> got [clu\tx]\n> got [second]\n> end\n", piped)
    t = Terminal(echo, "off")
    check("editing off", "plain" in t.until("> "))
    t.p.kill()
    t = Terminal(echo)
    if "plain" in t.until("> "):
        t.p.kill()
        print("line input: plain lines ok; this build has no line editing")
        sys.exit(1 if fails else 77)
    t.type("clu" + TAB + "united\n", "got [clubs united]")
    t.type("counter b1 fe" + TAB + "5\n", "got [counter b1 fee=5]")  # no blank after "="
    t.type(UP + UP + "\n", "got [clubs united]")
    t.type("abd" + LEFT + "c\n", "got [abcd]")
    t.type("Gr\u00fc\u00dfe\n", "got [Gr\u00fc\u00dfe]")
    t.type("nothing" + TAB + "\n", "got [nothing]")
    t.type(END, "end")
    check("it ends", t.ends(10) == 0)
else:
    host, data, saves = sys.argv[1:4]
    t = Terminal(host, "--data", data, "--career", "--saves", saves)
    start = t.until("career> ", 120)
    if "Tab completes" not in start:
        t.p.kill()
        print("career terminal: this build has no line editing")
        sys.exit(1 if "career> " not in start else 77)
    t.type("new 101 budg" + TAB + "3 seed=5 seed2=6\n", "manager of", 120)
    t.type("stat" + TAB + "\n", "status")
    t.type("nex" + TAB + "\n", "next")
    t.type(END, "has changed since it was saved")  # leaving by accident keeps the career
    t.type("quit su" + TAB + "\n", "sure=yes")
    check("it ends", t.ends(30) == 0)
print("line input: " + (f"{fails} failures" if fails else "ok"))
sys.exit(1 if fails else 0)
