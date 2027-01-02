"""Saves unfinished work of every worktree, whether its session thinks of it or not.

  checkpoint.py save [<worktree>]   one checkpoint of one worktree (default: this one)
  checkpoint.py all [<worktree>]    what the timer runs: a checkpoint of every worktree, work in temporary folders, tools to the backup server
  checkpoint.py temp                keeps work that lies in temporary folders; prints what it found
  checkpoint.py clean <commit>      fails when a checkpoint is part of that commit's history
  checkpoint.py status              when each worktree was last saved; fails when the timer is off, out of date, late or failed last time
  checkpoint.py install             the timer (every 30 minutes, again after a restart) and the pre-push hook; run it again after a change of this file

The timer runs copies in ~/Library/Application Support/pes2021-checkpoint, so that no change of branch takes it away. Two runs never overlap. Each run
writes its result there (state.json) and to logs/checkpoint.log; the first failure after a success shows a notification.

A checkpoint is a commit under refs/checkpoints/<worktree>. That is no branch: it is not merged, not built, not shown among the
branches, and its message says that nothing in it has been verified. It holds tracked and untracked files as they are at that
moment and touches neither the index nor the files nor the branch. The pre-push hook refuses a branch that contains one.
Get work back: git log refs/checkpoints/<worktree>; git checkout <checkpoint> -- <path>.
Test: tests/tools/checkpoint_test.py
"""
from __future__ import annotations

import fcntl, json, os, pathlib, plistlib, re, shutil, subprocess, sys, tempfile, time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import temp_rule

MARK = 'Checkpoint: not verified'
REFS = 'refs/checkpoints/'
BIG = 10 * 1024 * 1024
# A checkpoint leaves this Mac, so an untracked file is taken only where our own work lies and only as text of our own kinds; the game's files,
# mods and what comes from them never go to this repository (CLAUDE.md "Private backup"). Everything else is named as left out.
PLACES = ('src/', 'tests/', 'docs/', 'cmake/', 'db/seeds/')
KINDS = ('.cpp', '.h', '.hpp', '.c', '.py', '.sh', '.ps1', '.cmd', '.bat', '.cdb', '.cmake', '.md', '.tsv', '.txt', '.json', '.js', '.css', '.html', '.frag', '.vert', '.glsl', '.comp', '.swift')
LABEL, EVERY = 'com.pes2021.checkpoint', 1800
HOME = pathlib.Path.home() / 'Library/Application Support/pes2021-checkpoint'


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
    HOME.mkdir(parents=True, exist_ok=True)
    for f in PARTS: shutil.copy2(tool.parent / f, HOME / f)
    agent = pathlib.Path.home() / f'Library/LaunchAgents/{LABEL}.plist'; log = str(main / 'logs/checkpoint.log')
    # through /bin/sh, as the nightly backup: macOS lets that one into Documents, a Python started by launchd not (approved by the user 2027-01-02)
    agent.write_bytes(plistlib.dumps({'Label': LABEL, 'ProgramArguments': ['/bin/sh', '-c', 'python3 -I "$1" all "$2"; exit $?', 'checkpoint', str(HOME / 'checkpoint.py'), str(main)], 'StartInterval': EVERY,
                                      'RunAtLoad': True, 'Nice': 10, 'LowPriorityIO': True, 'ProcessType': 'Background', 'StandardOutPath': log, 'StandardErrorPath': log,
                                      'EnvironmentVariables': {'PATH': '/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin'}}))
    at = f'gui/{os.getuid()}'; subprocess.run(['launchctl', 'bootout', f'{at}/{LABEL}'], capture_output=True)
    for _ in range(20):  # the old one may need a moment to go
        if subprocess.run(['launchctl', 'bootstrap', at, str(agent)], capture_output=True).returncode == 0: break
        time.sleep(0.5)
    else: raise SystemExit('launchd did not take the timer')
    print('timer and hook in place')


PARTS = ('checkpoint.py', 'temp_rule.py')


def last_run() -> dict:
    try: return json.loads((HOME / 'state.json').read_text())
    except (OSError, ValueError): return {}


def trouble(here: pathlib.Path) -> list[str]:
    """Why the timer cannot be relied on now."""
    found, run = [], last_run()
    if subprocess.run(['launchctl', 'print', f'gui/{os.getuid()}/{LABEL}'], capture_output=True).returncode: found.append('the timer does not run')
    if any(not (HOME / f).exists() or (HOME / f).read_bytes() != (here / 'src/tools' / f).read_bytes() for f in PARTS): found.append('the timer runs another version of this tool')
    if time.time() - run.get('good', 0) > 3 * EVERY: found.append('no complete run in the last 90 minutes')
    return found + [f'last run: {f}' for f in run.get('failed', [])]


def every(tree: pathlib.Path) -> int:
    """One run of the timer."""
    HOME.mkdir(parents=True, exist_ok=True)
    with open(HOME / 'lock', 'w') as lock:  # the system gives it back when the process ends, however it ends
        try: fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError: print(time.strftime('%Y-%m-%d %H:%M'), 'another run is at work'); return 0
        began, before, failed, main = time.time(), last_run(), [], main_checkout(tree)
        found = temp_rule.rescue(main / 'private-reference/rescued')
        print(time.strftime('%Y-%m-%d %H:%M'), f'{len(found)} files of work in temporary folders' + (', copied to private-reference/rescued: ' + ' '.join(found[:20]) if found else ''))
        for t in worktrees(tree)[1:]:
            try:
                said = save(t)
                if 'nothing unsaved' not in said or 'left out' in said: print(' ', said)
            except (RuntimeError, OSError) as e: failed.append(f'{name_of(t)}: {e}')
        backup = next((b for b in (main / 'src/tools/privref_backup.sh', tree / 'src/tools/privref_backup.sh', *(t / 'src/tools/privref_backup.sh' for t in worktrees(tree))) if b.exists() and '_tools ]' in b.read_text()), None)
        r = subprocess.run(['/bin/sh', str(backup), 'tools'], capture_output=True, text=True) if backup else None
        if not r or r.returncode: failed.append('tools to the backup server: ' + (r.stdout + r.stderr)[-200:].strip().replace('\n', ' ') if r else 'no backup script with "tools"')
        else: print('  tools on the backup server')
        for f in failed: print('  FAILED', f)
        print(f'  {time.time() - began:.0f} s', flush=True)
        (HOME / 'state.tmp').write_text(json.dumps({'run': time.time(), 'good': before.get('good', 0) if failed else time.time(), 'failed': failed, 'seconds': round(time.time() - began, 1)}))
        os.replace(HOME / 'state.tmp', HOME / 'state.json')
    if failed and not before.get('failed'):
        subprocess.run(['osascript', '-e', 'display notification "See logs/checkpoint.log" with title "PES 2021: a checkpoint failed"'], capture_output=True)
    return bool(failed)


def main(args: list[str]) -> int:
    what, here = args[0] if args else '', pathlib.Path(__file__).resolve().parents[2]
    if what == 'save': print(save(pathlib.Path(args[1]) if len(args) > 1 else here)); return 0
    if what == 'install': install(here); return 0
    if what == 'clean':
        bad = holds_checkpoint(here, args[1]); print('checkpoint in the history: ' + '; '.join(bad[:3]) if bad else 'no checkpoint in the history'); return bool(bad)
    if what == 'status':
        for t in worktrees(here)[1:]: print(name_of(t), git(t, 'log', '-1', '--format=%cd %h', '--date=format:%m-%d %H:%M', REFS + name_of(t), check=False) or 'nothing was unsaved', sep='\t')
        bad = trouble(here); print('timer:', '; '.join(bad) if bad else f'runs, last one took {last_run().get("seconds")} s'); return bool(bad)
    if what == 'all': return every(pathlib.Path(args[1]) if len(args) > 1 else here)
    if what == 'temp': print(*temp_rule.rescue(main_checkout(here) / 'private-reference/rescued'), sep='\n'); return 0
    print(__doc__); return 2


if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
