"""Temporary folders hold disposable output only. This is the one place that decides what may go there.

refusal(tool, tool_input) answers a tool call of a session: None, or why it is refused and what to do instead. The command
hook ("temp_rule.py hook", PreToolUse) asks it before a command runs; src/tools/checkpoint.py uses is_work() to find and keep what got there all the same.
Self-test: python3 -I src/tools/temp_rule.py
"""
from __future__ import annotations

import os, re, shlex, sys

DISPOSABLE = ('.log', '.out', '.tmp', '.o', '.d', '.pid', '.lock')
WORK = ('.py', '.sh', '.zsh', '.ps1', '.cmd', '.bat', '.cdb', '.js', '.cpp', '.cc', '.c', '.h', '.hpp', '.cmake', '.sql', '.md', '.tsv', '.csv', '.patch', '.diff', '.idc')
ROOTS = ('/tmp', '/private/tmp', '/var/folders', '/private/var/folders', '/var/tmp', '/private/var/tmp')
HELP = ('temporary folders are emptied at every restart, so only disposable output may go there (%s). Write to your area in private-reference/ '
        '(me/work, gfx-scope, ui*/) or to the worktree.' % ' '.join(DISPOSABLE))


def in_temp(path: str, here: str = '/') -> bool:
    """A link that leads to a lasting place counts as that place."""
    path = os.path.expandvars(os.path.expanduser(path.replace('${', '$').replace('}', '') if path.startswith('${TMPDIR') else path))
    real = os.path.realpath(os.path.join(here, path))
    return any(real == r or real.startswith(r + '/') for r in ROOTS)


def is_work(path: str) -> bool:
    return path.lower().endswith(WORK)


def without_heredocs(command: str) -> str:
    out, lines, k = [], command.split('\n'), 0
    while k < len(lines):
        out.append(lines[k])
        for quote, mark in re.findall(r"<<-?\s*(['\"]?)([A-Za-z_]\w*)\1", lines[k]):
            k += 1
            while k < len(lines) and lines[k].strip() != mark: k += 1
        k += 1
    return '\n'.join(out)


def words(command: str) -> list[str]:
    lex = shlex.shlex(command.replace('\n', ' ; '), posix=True, punctuation_chars='();<>|&')
    lex.whitespace_split = True; lex.commenters = ''
    try: return list(lex)
    except ValueError: return command.split()  # an open quote: better a rough look than none


def destinations(command: str) -> list[tuple[str, str]]:
    """Where a command writes: (path, folder it is taken from). Only what stands in the command itself is seen."""
    found, here, part = [], '/', []

    def finish():
        nonlocal here
        # variables set in front of a command, and wrappers, are not the command
        while part and (re.match(r'\w+=', part[0]) or part[0] in ('nice', 'sudo', 'command', 'time', 'then', 'do', 'else', '{')): part.pop(0)
        if not part: return
        name, rest = os.path.basename(part[0]), [w for w in part[1:] if not w.startswith('-')]
        if name == 'cd' and rest: here = os.path.join(here, os.path.expandvars(os.path.expanduser(rest[0])))
        elif name in ('cp', 'mv', 'rsync', 'install', 'ln') and len(rest) > 1: found.append((rest[-1], here))
        elif name in ('tee', 'mkdir', 'touch'): found.extend((w, here) for w in rest)
        for flag, value in zip(part, part[1:]):
            if flag in ('-o', '--output'): found.append((value, here))
        part.clear()

    items = words(command); k = 0
    while k < len(items):
        w = items[k]
        if w in ('>', '>>', '>|', '&>', '&>>', '>&') and k + 1 < len(items):
            if not items[k + 1].isdigit(): found.append((items[k + 1], here))
            k += 1
        elif w and set(w) <= set('();|&'): finish()
        else: part.append(w)
        k += 1
    finish()
    return found


def refusal(tool: str, tool_input: dict) -> str | None:
    if tool in ('Write', 'Edit', 'NotebookEdit'):
        path = tool_input.get('file_path') or tool_input.get('notebook_path') or ''
        return f'{path}: {HELP}' if in_temp(path) and not path.endswith(DISPOSABLE) else None
    if tool != 'Bash': return None
    for path, here in destinations(without_heredocs(tool_input.get('command') or '')):
        if path.startswith('/dev/') or not in_temp(path, here): continue
        if not path.endswith(DISPOSABLE): return f'{path}: {HELP}'
    return None


def self_test() -> None:
    import tempfile
    ran = lambda c: refusal('Bash', {'command': c})
    for bad in ("cat > /tmp/a.py <<'E'\nx\nE", 'mkdir -p /tmp/work', 'cp a.py /tmp/', 'clang++ x.cpp -o /tmp/x', 'cd /tmp/q; cat > w.py', 'echo a | tee /private/tmp/notes.txt',
                'python3 x.py > /tmp/result.txt 2>&1', 'A=1 mkdir $TMPDIR/keep', 'true && mv notes.md /var/tmp/notes.md'):
        os.environ.setdefault('TMPDIR', '/var/folders/x/T/'); assert ran(bad), bad
    for good in ('make > /tmp/build.log 2>&1', 'ls /tmp', 'cat /tmp/a.py', "cat > src/a.py <<'E'\nopen('/tmp/x.py') > /tmp/y.py\nE", 'echo "cp a /tmp/b"', 'ls 2>/dev/null', 'ls >/dev/null 2>&1',
                 'grep "make > /tmp/x" a.md', 'rm /tmp/a.py', 'cp /tmp/a.py src/'):
        assert ran(good) is None, good
    assert refusal('Write', {'file_path': '/tmp/n.md'}) and refusal('Write', {'file_path': '/Users/x/n.md'}) is None
    with tempfile.TemporaryDirectory() as d:  # a link that leads out of the temporary folder
        os.symlink('/Users', d + '/away'); assert ran(f'cp a.py {d}/b.py') and ran(f'cp a.py {d}/away/b.py') is None
    print('temp_rule: ok')


def hook() -> int:
    import json
    call = json.load(sys.stdin); why = refusal(call.get('tool_name', ''), call.get('tool_input') or {})
    if why: print(why, file=sys.stderr)
    return 2 if why else 0  # 2: the call is refused and the session reads the reason


if __name__ == '__main__': sys.exit(hook() if sys.argv[1:] == ['hook'] else self_test())
