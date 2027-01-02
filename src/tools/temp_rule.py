"""Temporary folders hold disposable output only. This is the one place that decides what may go there.

Two looks, both by hooks of the sessions (.claude/settings.json):
  temp_rule.py before   reads a command before it runs and refuses it when it plainly writes work to a temporary folder: redirections, copies, files
                        handed to tee or -o, the same inside sh -c and here-documents, and Python that is given in the command itself
  temp_rule.py after    looks into the temporary folders after each command, so that what a script or its subprocess wrote is found as well: work older
                        than a minute is copied to private-reference/rescued/ and the session is told
src/tools/checkpoint.py does the second look every 30 minutes too. Compilers, tests and the system go on using temporary folders: what ends in one of
DISPOSABLE, what a compiler writes, and whatever is gone within a minute is nobody's concern.
Test: tests/tools/checkpoint_test.py; self-test: python3 -I src/tools/temp_rule.py
"""
from __future__ import annotations

import json, os, pathlib, re, shlex, shutil, subprocess, sys, time

# An ending says what a file is for: one of these, and it may vanish.
DISPOSABLE = ('.log', '.out', '.tmp', '.err', '.pid', '.lock', '.fifo', '.sock', '.o', '.a', '.d', '.s', '.i', '.ii', '.dylib', '.so', '.obj', '.pch', '.pyc')
WORK = ('.py', '.sh', '.zsh', '.ps1', '.cmd', '.bat', '.cdb', '.js', '.cpp', '.cc', '.c', '.h', '.hpp', '.cmake', '.sql', '.md', '.idc', '.patch', '.diff')
EVIDENCE = ('.tsv', '.csv', '.txt', '.json', '.jsonl', '.gz', '.bin', '.dmp', '.img', '.pkl', '.npz', '.npy', '.sqlite', '.i64', '.rec')
ROOTS = ('/tmp', '/private/tmp', '/var/folders', '/private/var/folders', '/var/tmp', '/private/var/tmp')
COMPILERS = ('clang', 'clang++', 'cc', 'c++', 'gcc', 'g++', 'ld', 'ar', 'swiftc', 'glslc', 'glslangValidator', 'spirv-cross')
SHELLS, PYTHONS = ('sh', 'bash', 'zsh'), ('python', 'python3', 'python3.12', '$P', '$PYTHON')
BIG, AGE = 10 * 1024 * 1024, 60
HELP = ('temporary folders are emptied at every restart. Keep it in your area of private-reference/ (me/work, gfx-scope, ui*/) or in the worktree; '
        'if it may vanish at any time, give it a name ending in .tmp, .out or .log.')


def in_temp(path: str, here: str = '/') -> bool:
    """A link that leads to a lasting place counts as that place."""
    path = os.path.expandvars(os.path.expanduser(path.replace('${', '$').replace('}', '') if path.startswith('${TMPDIR') else path))
    real = os.path.realpath(os.path.join(here, path))
    return any(real == r or real.startswith(r + '/') for r in ROOTS)


def is_work(path: str) -> bool:
    return path.lower().endswith(WORK)


def may_vanish(path: str) -> bool:
    return path.lower().endswith(DISPOSABLE)


def split_heredocs(command: str) -> tuple[str, list[tuple[str, str]]]:
    """The command without its here-documents, and each of those with the line that reads it."""
    out, docs, lines, k = [], [], command.split('\n'), 0
    while k < len(lines):
        line = lines[k]; out.append(line)
        for _, mark in re.findall(r"<<-?\s*(['\"]?)([A-Za-z_]\w*)\1", line):
            k += 1; body = []
            while k < len(lines) and lines[k].strip() != mark: body.append(lines[k]); k += 1
            docs.append((line, '\n'.join(body)))
        k += 1
    return '\n'.join(out), docs


WRITES = re.compile(r"""open\(\s*[rbf]*(['"])(?P<a>[^'"]+)\1\s*,\s*(?:mode=)?['"][wax+b]*[wax][wax+b]*['"]|Path\(\s*(['"])(?P<b>[^'"]+)\3\)\.(?:write_text|write_bytes|touch)"""
                    r"""|(?:copy2?|copyfile|move|rename|replace)\([^()]*,\s*(['"])(?P<c>[^'"]+)\5\s*\)""")


def python_writes(text: str) -> list[tuple[str, str]]:
    return [(m['a'] or m['b'] or m['c'], '/') for m in WRITES.finditer(text)]


def words(command: str) -> list[str]:
    lex = shlex.shlex(command.replace('\n', ' ; '), posix=True, punctuation_chars='();<>|&')
    lex.whitespace_split = True; lex.commenters = ''
    try: return list(lex)
    except ValueError: return command.split()  # an open quote: better a rough look than none


def destinations(command: str) -> list[tuple[str, str]]:
    """Where a command writes: (path, folder it is taken from). Only what stands in the command itself is seen; the look afterwards finds the rest."""
    command, docs = split_heredocs(command); found, here, part = [], '/', []
    for line, body in docs:
        reader = re.split(r'[;&|]', line.split('<<')[0])[-1].split(); names = [os.path.basename(w) for w in reader]
        if any(n in PYTHONS or n.startswith('python') for n in names): found += python_writes(body)
        elif any(n in SHELLS for n in names): found += destinations(body)

    def finish():
        nonlocal here
        # variables set in front of a command, and wrappers, are not the command
        while part and (re.match(r'\w+=', part[0]) or part[0] in ('nice', 'sudo', 'command', 'time', 'env', 'nohup', 'caffeinate', 'exec', 'then', 'do', 'else', '{', '!')): part.pop(0)
        if not part: return
        if part[0] in ('timeout', 'gtimeout') and len(part) > 2: del part[:2]; return finish()
        name, rest = os.path.basename(part[0]), [w for w in part[1:] if not w.startswith('-')]
        if name == 'cd' and rest: here = os.path.join(here, os.path.expandvars(os.path.expanduser(rest[0])))
        elif name in ('cp', 'mv', 'rsync', 'install', 'ln') and len(rest) > 1: found.append((rest[-1], here))
        elif name in ('tee', 'touch'): found.extend((w, here) for w in rest)
        elif name in SHELLS + ('eval',) or name in PYTHONS or name.startswith('python'):
            for flag, value in zip(part, part[1:]):
                if flag in ('-c', '-lc', 'eval'): found.extend(destinations(value) if name in SHELLS + ('eval',) else python_writes(value))
        elif name == 'heavy.py' and '--' in part: del part[:part.index('--') + 1]; return finish()
        if name in PYTHONS and len(part) > 1 and any(w.endswith('heavy.py') for w in part[:3]) and '--' in part: del part[:part.index('--') + 1]; return finish()
        for flag, value in zip(part, part[1:]):
            if flag in ('-o', '--output') and name not in COMPILERS: found.append((value, here))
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
    """Why a tool call is refused, or None."""
    if tool in ('Write', 'Edit', 'NotebookEdit'): paths = [(tool_input.get('file_path') or tool_input.get('notebook_path') or '', '/')]
    elif tool == 'Bash': paths = destinations(tool_input.get('command') or '')
    else: return None
    for path, here in paths:
        if path and not path.startswith('/dev/') and not may_vanish(path) and in_temp(path, here) and not os.path.isdir(os.path.join(here, path)) | path.endswith('/') : return f'{path}: {HELP}'
        # a copy into a folder keeps its name
        if path and in_temp(path, here) and (path.endswith('/') or os.path.isdir(os.path.join(here, path))) and is_copy_of_work(tool_input.get('command') or ''): return f'{path}: {HELP}'
    return None


def is_copy_of_work(command: str) -> bool:
    return any(os.path.basename(p[0]) in ('cp', 'mv', 'rsync', 'install') and any(w.lower().endswith(WORK + EVIDENCE) for w in p[1:]) for p in (c.split() for c in re.split(r'[;&|\n]+', split_heredocs(command)[0])) if p)


def temp_roots() -> list[str]:
    own = os.environ.get('TMPDIR') or subprocess.run(['getconf', 'DARWIN_USER_TEMP_DIR'], capture_output=True, text=True).stdout.strip()
    return ['/private/tmp', *([os.path.realpath(own)] if own else [])]


# folders of the system, of other programs and of the session program itself
OTHERS = ('com.apple', 'com.paragon', 'net.', 'node-compile-cache', 'node_modules', 'bash-edit-diff', '__pycache__', '.git', 'CMakeFiles', 'TemporaryItems', 'opencv', 'powerlog', 'cc-socks', 'claude-host', 'SpeechModelCache')


def rescue(keep: pathlib.Path, roots=None) -> list[str]:
    """Copies work and evidence out of the temporary folders. It stays there too: a program may still use it. Reports each file once."""
    found, shared = [], not roots
    for root in roots or temp_roots():
        for at, folders, files in os.walk(root):
            folders[:] = [f for f in folders if not f.startswith(OTHERS) and not os.path.islink(os.path.join(at, f))]
            for f in files:
                p = pathlib.Path(at, f); result = f.endswith('.output') and p.parent.name == 'tasks'  # what a background job printed
                # other programs leave texts and archives in the user's own temporary folder; in /tmp nearly everything is from a session
                if not (is_work(f) or result or f.lower().endswith(EVIDENCE) and not (shared and root.startswith('/private/var'))): continue
                try:
                    s = p.lstat()
                    if p.is_symlink() or not p.is_file() or s.st_uid != os.getuid() or not 0 < s.st_size <= BIG or time.time() - s.st_mtime < AGE: continue
                    to = keep / str(p).lstrip('/')
                    if to.exists() and to.stat().st_mtime >= s.st_mtime: continue
                    to.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(p, to)
                    if not result: found.append(str(p))
                except OSError: continue  # it went while we looked
    return found


def kept_in() -> pathlib.Path:
    common = subprocess.run(['git', '-C', str(pathlib.Path(__file__).resolve().parent), 'rev-parse', '--path-format=absolute', '--git-common-dir'], capture_output=True, text=True).stdout.strip()
    return pathlib.Path(common).parent / 'private-reference/rescued'


def hook(when: str) -> int:
    """Exit code 2: the session reads the reason; before a command it also means that the command does not run."""
    if when == 'after':
        found = rescue(kept_in())
        why = f'work lies in a temporary folder: {", ".join(found[:6])}{" and more" if len(found) > 6 else ""}. A copy is in private-reference/rescued/ now. Move it to its place and change what wrote it: {HELP}' if found else None
    else:
        call = json.load(sys.stdin); why = refusal(call.get('tool_name', ''), call.get('tool_input') or {})
    if why: print(why, file=sys.stderr)
    return 2 if why else 0


def self_test() -> None:
    import tempfile
    ran = lambda c: refusal('Bash', {'command': c})
    os.environ.setdefault('TMPDIR', '/var/folders/x/T/')
    for bad in ("cat > /tmp/a.py <<'E'\nx\nE", 'cp a.py /tmp/', 'cp a.py /tmp', 'cd /tmp/q; cat > w.py', 'echo a | tee /private/tmp/notes.txt', 'python3 x.py > /tmp/result.txt 2>&1', 'A=1 mv notes.md $TMPDIR/n.md',
                'true && mv notes.md /var/tmp/notes.md', "sh -c 'cat > /tmp/a.sh'", "nice timeout 5 bash -c 'true; cp x.cpp /tmp/y.cpp'", """python3 -c "open('/tmp/a.py','w').write('x')" """,
                "python3 -I - <<'E'\nimport pathlib\npathlib.Path('/tmp/a.md').write_text('x')\nE", "sh <<'E'\ncat > /tmp/a.py\nE", "$P - <<'E'\nopen('/tmp/r.json', 'w')\nE", 'echo x > /tmp/noending',
                'python3 src/tools/heavy.py run --name a --mem 1 -- sh -c "cat > /tmp/b.py"', 'eval "cat > /tmp/b.py"', 'curl -o /tmp/a.zip x'):
        assert ran(bad), bad
    for good in ('make > /tmp/build.log 2>&1', 'ls /tmp', '/bin/cat /tmp/a.py', "cat > src/a.py <<'E'\nopen('/tmp/x.py', 'w') > /tmp/y.py\nE", 'echo "cp a /tmp/b"', 'ls 2>/dev/null', 'ls >/dev/null 2>&1',
                 'grep "make > /tmp/x" a.md', 'rm /tmp/a.py', 'cp /tmp/a.py src/', 'clang++ x.cpp -o /tmp/x', 'mkdir -p /tmp/build', 'sort a > /tmp/a.tmp && mv /tmp/a.tmp a', 'cc -c a.c -o /tmp/a.o',
                 "python3 - <<'E'\nprint(open('/tmp/x.py').read())\nE", 'x=$(mktemp); ls > $x', 'echo a >&2'):
        assert ran(good) is None, (good, ran(good))
    assert refusal('Write', {'file_path': '/tmp/n.md'}) and refusal('Write', {'file_path': '/Users/x/n.md'}) is None
    with tempfile.TemporaryDirectory() as d:  # a link that leads out of the temporary folder
        os.symlink('/Users', d + '/away'); assert ran(f'cp a.py {d}/b.py') and ran(f'cp a.py {d}/away/b.py') is None
    print('temp_rule: ok')


if __name__ == '__main__': sys.exit(hook(sys.argv[1]) if sys.argv[1:] in (['before'], ['after']) else self_test())
