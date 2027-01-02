"""Saves unfinished work of every worktree, whether its session thinks of it or not.

  checkpoint.py save [<worktree>]   one checkpoint of one worktree (default: this one)
  checkpoint.py all                 what launchd runs: a checkpoint of every worktree, work in temporary folders, tools to the backup server
  checkpoint.py temp                keeps work that lies in temporary folders; prints what it found
  checkpoint.py clean <commit>      fails when a checkpoint is part of that commit's history
  checkpoint.py status              when each worktree was last saved, and whether the timer runs
  checkpoint.py install             the timer (every 30 minutes) and the pre-push hook

A checkpoint is a commit under refs/checkpoints/<worktree>. That is no branch: it is not merged, not built, not shown among the
branches, and its message says that nothing in it has been verified. It holds tracked and untracked files as they are at that
moment and touches neither the index nor the files nor the branch. The pre-push hook refuses a branch that contains one.
Get work back: git log refs/checkpoints/<worktree>; git checkout <checkpoint> -- <path>.
Test: tests/tools/checkpoint_test.py
"""
from __future__ import annotations

import os, pathlib, plistlib, re, shutil, subprocess, sys, tempfile, time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import temp_rule

MARK = 'Checkpoint: not verified'
REFS = 'refs/checkpoints/'
BIG = 10 * 1024 * 1024
# A checkpoint leaves this Mac, so an untracked file is taken only where our own work lies and only as text of our own kinds; the game's files,
# mods and what comes from them never go to this repository (CLAUDE.md "Private backup"). Everything else is named as left out.
PLACES = ('src/', 'tests/', 'docs/', 'cmake/', 'db/seeds/')
KINDS = ('.cpp', '.h', '.hpp', '.c', '.py', '.sh', '.ps1', '.cmd', '.bat', '.cdb', '.cmake', '.md', '.tsv', '.txt', '.json', '.js', '.css', '.html', '.frag', '.vert', '.glsl', '.comp', '.swift')
LABEL = 'com.pes2021.checkpoint'


def git(tree, *args, env=None, text=None, check=True) -> str:
    r = subprocess.run(['git', '-C', str(tree), *args], capture_output=True, text=True, input=text, env={**os.environ, **(env or {})})
    if check and r.returncode: raise RuntimeError(f'git {" ".join(args[:3])}: {r.stderr.strip()[-300:]}')
    return r.stdout.strip()


def worktrees(tree) -> list[pathlib.Path]:
    return [pathlib.Path(l[9:]) for l in git(tree, 'worktree', 'list', '--porcelain').split('\n') if l.startswith('worktree ') and os.path.isdir(l[9:])]


def name_of(tree: pathlib.Path) -> str:
    return re.sub(r'[^\w.-]', '-', tree.name)


def save(tree: pathlib.Path, push=True) -> str:
    tree = pathlib.Path(git(tree, 'rev-parse', '--show-toplevel')); ref = REFS + name_of(tree)
    if tree == main_checkout(tree): raise RuntimeError('the main checkout holds mods and tools of others; only worktrees are saved')
    changed = git(tree, 'diff', '--name-only', '--diff-filter=ACMRT', '-z', 'HEAD').split('\0')
    fresh = git(tree, 'ls-files', '-o', '--exclude-standard', '-z').split('\0')
    gone = [p for p in git(tree, 'diff', '--name-only', '--diff-filter=D', '-z', 'HEAD').split('\0') if p]
    take, left = [], []
    for p in filter(None, [*changed, *fresh]):
        f = tree / p
        foreign = p.startswith('private-reference') or p in fresh and not (p.startswith(PLACES) and p.lower().endswith(KINDS))
        if foreign or not f.is_symlink() and (not f.is_file() or f.stat().st_size > BIG): left.append(p)
        else: take.append(p)
    last, head = git(tree, 'rev-parse', '-q', '--verify', ref, check=False), git(tree, 'rev-parse', 'HEAD')
    state = head
    if take or gone:
        with tempfile.TemporaryDirectory() as d:  # an index of its own: the session's index stays as it is
            env = {'GIT_INDEX_FILE': d + '/index'}
            git(tree, 'read-tree', 'HEAD', env=env)
            if gone: git(tree, 'update-index', '-z', '--force-remove', '--stdin', env=env, text='\0'.join(gone) + '\0')
            if take: git(tree, 'update-index', '-z', '--add', '--stdin', env=env, text='\0'.join(take) + '\0')
            files = git(tree, 'write-tree', env=env)
        if last and [files, head] == git(tree, 'rev-parse', last + '^{tree}', last + '^1').split('\n'): state = last
        else:
            note = f'Checkpoint of {name_of(tree)}, {time.strftime("%Y-%m-%d %H:%M")}\n\nUnfinished work, saved by a timer. Nothing here has been built, tested or reviewed.\n'
            note += f'On {git(tree, "symbolic-ref", "-q", "--short", "HEAD", check=False) or "no branch"}, {head[:12]}.\n' + ''.join(f'Left out: {p}\n' for p in left[:40]) + f'\n{MARK}\n'
            parents = ['-p', head, *(['-p', last] if last else [])]  # what it stands on, then the checkpoint before
            state = git(tree, 'commit-tree', files, *parents, text=note); git(tree, 'update-ref', ref, state, last or '0' * 40)
    word = 'nothing unsaved' if state == head else 'as saved before' if state == last else f'{len(take)} files, {len(gone)} removed'
    if state != head and push:
        if git(tree, 'ls-remote', 'origin', ref, check=False).split('\t')[0] != state:
            git(tree, 'push', '-q', '--no-verify', 'origin', f'{ref}:{ref}')  # the hook guards branches; this is none
            if git(tree, 'ls-remote', 'origin', ref).split('\t')[0] != state: raise RuntimeError('the server has another checkpoint')
        word += ', on the server'
    return f'{name_of(tree)}: {word}' + (f', left out: {" ".join(left[:5])}' if left else '')


def rescue(keep: pathlib.Path, roots=None) -> list[str]:
    """Copies work out of the temporary folders. It stays there too: a program may still use it."""
    found = []
    for root in roots or ('/private/tmp', os.environ.get('TMPDIR') or subprocess.run(['getconf', 'DARWIN_USER_TEMP_DIR'], capture_output=True, text=True).stdout.strip()):
        for at, folders, files in os.walk(root):
            folders[:] = [f for f in folders if not os.path.islink(os.path.join(at, f)) and f not in ('__pycache__', 'node_modules', 'bash-edit-diff', 'node-compile-cache', '.git', 'CMakeFiles') and not f.startswith('com.apple')]
            for f in files:
                p = pathlib.Path(at, f)
                try:
                    s = p.lstat()
                    if not temp_rule.is_work(f) or p.is_symlink() or s.st_uid != os.getuid() or s.st_size > BIG or time.time() - s.st_mtime < 60: continue
                    to = keep / str(p).lstrip('/')
                    if to.exists() and to.stat().st_mtime >= s.st_mtime: continue
                    to.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(p, to); found.append(str(p))
                except OSError: continue  # it went while we looked
    return found


def holds_checkpoint(tree, commit: str, without=()) -> list[str]:
    return [l for l in git(tree, 'log', '--format=%h %s', '--fixed-strings', '--grep', MARK, commit, *(['--not', *without] if without else [])).split('\n') if l.split(' ', 1)[-1].startswith('Checkpoint of ')]


def main_checkout(tree) -> pathlib.Path: return worktrees(tree)[0]


def install(here: pathlib.Path) -> None:
    main = main_checkout(here); tool = pathlib.Path(__file__).resolve()
    hook = main / '.git/hooks/pre-push'
    text = ('#!/bin/sh\n# Written by src/tools/checkpoint.py install. A branch may not contain a checkpoint of unfinished work.\n'
            'while read -r from commit to old; do\n  case "$to" in refs/heads/*) ;; *) continue ;; esac\n  case "$commit" in *[!0]*) ;; *) continue ;; esac\n'
            f'  [ -z "$(git log -1 --format=%h --fixed-strings --grep "{MARK}" --grep "Checkpoint of" --all-match "$commit")" ] ||\n'
            '    { echo "pre-push: $to contains an unverified checkpoint; commit the finished work on its own" >&2; exit 1; }\ndone\nexit 0\n')
    if hook.exists() and 'checkpoint.py install' not in hook.read_text(): raise SystemExit(f'{hook} exists and is not mine: {hook}')
    hook.write_text(text); hook.chmod(0o755)
    agent = pathlib.Path.home() / f'Library/LaunchAgents/{LABEL}.plist'; log = str(main / 'logs/checkpoint.log')
    agent.write_bytes(plistlib.dumps({'Label': LABEL, 'ProgramArguments': ['/usr/bin/python3', '-I', str(tool), 'all'], 'StartInterval': 1800, 'RunAtLoad': True, 'Nice': 10,
                                      'LowPriorityIO': True, 'StandardOutPath': log, 'StandardErrorPath': log,
                                      'EnvironmentVariables': {'PATH': '/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin'}}))
    at = f'gui/{os.getuid()}'; subprocess.run(['launchctl', 'bootout', f'{at}/{LABEL}'], capture_output=True)
    subprocess.run(['launchctl', 'bootstrap', at, str(agent)], check=True); print(f'timer and hook in place; the timer runs {tool}')


def main(args: list[str]) -> int:
    what, here = args[0] if args else '', pathlib.Path(__file__).resolve().parents[2]
    if what == 'save': print(save(pathlib.Path(args[1]) if len(args) > 1 else here)); return 0
    if what == 'install': install(here); return 0
    if what == 'clean':
        bad = holds_checkpoint(here, args[1]); print('checkpoint in the history: ' + '; '.join(bad[:3]) if bad else 'no checkpoint in the history'); return bool(bad)
    if what == 'status':
        for t in worktrees(here)[1:]: print(name_of(t), git(t, 'log', '-1', '--format=%cd %h', '--date=format:%m-%d %H:%M', REFS + name_of(t), check=False) or 'no checkpoint', sep='\t')
        on = subprocess.run(['launchctl', 'print', f'gui/{os.getuid()}/{LABEL}'], capture_output=True).returncode == 0
        print('timer', 'runs' if on else 'DOES NOT RUN: src/tools/checkpoint.py install'); return not on
    if what not in ('all', 'temp'): print(__doc__); return 2
    private = main_checkout(here) / 'private-reference'; found = rescue(private / 'rescued'); bad = 0
    print(time.strftime('%Y-%m-%d %H:%M'), f'{len(found)} files of work in temporary folders, now in private-reference/rescued:', *found[:20])
    if what == 'all':
        for t in worktrees(here)[1:]:
            try: print(' ', save(t))
            except (RuntimeError, OSError) as e: bad = 1; print(f'  {name_of(t)}: FAILED: {e}')
        sys.stdout.flush(); bad |= subprocess.run(['/bin/sh', str(here / 'src/tools/privref_backup.sh'), 'tools']).returncode != 0
    return bad


if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
