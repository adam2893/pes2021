"""checkpoint.py in a repository of its own: what a checkpoint holds, that it changes nothing, and that it cannot reach a branch unseen."""
import fcntl, os, pathlib, subprocess, sys, tempfile, time, types

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / 'src/tools'))
import checkpoint as c, temp_rule

temp_rule.self_test()
with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d).resolve(); main = d / 'main'; t = d / 'work'; server = d / 'server'
    subprocess.run(['git', 'init', '-q', '--bare', str(server)], check=True); subprocess.run(['git', 'init', '-q', '-b', 'master', str(main)], check=True)
    for k, v in (('user.name', 'test'), ('user.email', 'test@example.invalid')): c.git(main, 'config', k, v)
    c.git(main, 'remote', 'add', 'origin', str(server)); c.git(main, 'commit', '-qm', 'empty', '--allow-empty'); c.git(main, 'worktree', 'add', '-q', '-b', 'mine', str(t))
    (main / 'mod.py').write_text('x')
    try: c.save(main); raise SystemExit('the main checkout was saved')
    except RuntimeError as e: assert 'main checkout' in str(e)
    (t / 'a.cpp').write_text('one'); (t / 'old.cpp').write_text('old'); (t / '.gitignore').write_text('build/\n'); c.git(t, 'add', '-A'); c.git(t, 'commit', '-qm', 'start')
    assert 'nothing unsaved' in c.save(t)
    (t / 'a.cpp').write_text('two'); (t / 'old.cpp').unlink(); (t / 'src').mkdir(); (t / 'src/new file.cpp').write_text('new'); (t / 'mod').mkdir(); (t / 'mod/theirs.py').write_text('x'); (t / 'src/face.bin').write_text('x'); (t / 'build').mkdir(); (t / 'build/x').write_text('x')
    (t / 'game.cpk').write_text('game'); (t / 'private-reference').mkdir(); (t / 'private-reference/n.md').write_text('n'); (t / 'big.txt').write_bytes(b'0' * (c.BIG + 1))
    before = c.git(t, 'status', '--porcelain'), c.git(t, 'rev-parse', 'HEAD'), c.git(t, 'for-each-ref', 'refs/heads')
    print(c.save(t)); ref = c.REFS + 'work'
    assert c.git(t, 'ls-tree', '-r', '--name-only', ref).split('\n') == ['.gitignore', 'a.cpp', 'src/new file.cpp'], c.git(t, 'ls-tree', '-r', '--name-only', ref)
    assert c.git(t, 'show', ref + ':a.cpp') == 'two' and c.MARK in c.git(t, 'log', '-1', '--format=%B', ref)
    assert before == (c.git(t, 'status', '--porcelain'), c.git(t, 'rev-parse', 'HEAD'), c.git(t, 'for-each-ref', 'refs/heads')), 'the worktree, index and branches stay'
    first = c.git(t, 'rev-parse', ref); assert c.git(server, 'rev-parse', ref) == first and c.git(server, 'for-each-ref', 'refs/heads') == ''
    assert 'as saved before' in c.save(t) and c.git(t, 'rev-parse', ref) == first
    (t / 'a.cpp').write_text('three'); c.save(t); assert c.git(t, 'rev-parse', ref + '^2') == first, 'older checkpoints stay within reach'
    # finished work is committed on its own; the next checkpoint follows both
    c.git(t, 'add', 'a.cpp'); c.git(t, 'commit', '-qm', 'finished'); assert not c.holds_checkpoint(t, 'HEAD')
    (t / 'a.cpp').write_text('four'); c.save(t); assert c.git(t, 'rev-parse', ref + '^1') == c.git(t, 'rev-parse', 'HEAD')
    c.git(t, 'branch', 'wrong', ref); assert c.holds_checkpoint(t, 'wrong')
    # work in a temporary folder is kept, output is not, and it is taken once
    temp = d / 'temp'; temp.mkdir(); (temp / 'tool.py').write_text('x'); (temp / 'x.log').write_text('x')
    (temp / 'deep').mkdir(); (temp / 'deep/capture.gz').write_text('x'); (temp / 'x.o').write_text('x'); (temp / 'now.py').write_text('x')
    for f in (temp / 'tool.py', temp / 'x.log', temp / 'deep/capture.gz', temp / 'x.o'): os.utime(f, (time.time() - 600,) * 2)
    assert sorted(os.path.basename(p) for p in temp_rule.rescue(d / 'kept', [str(temp)])) == ['capture.gz', 'tool.py'] and not temp_rule.rescue(d / 'kept', [str(temp)])
    # two runs at once: the second leaves; a failure is written down and the next good run clears it
    c.HOME = d / 'state'; c.HOME.mkdir(); hold = open(c.HOME / 'lock', 'w'); fcntl.flock(hold, fcntl.LOCK_EX); assert c.every(t) == 0 and not c.last_run(); hold.close()
    tell, c.subprocess = c.subprocess, types.SimpleNamespace(run=lambda a, **k: subprocess.CompletedProcess(a, 0, '', '') if a[0] in ('osascript', 'launchctl') else subprocess.run(a, **k))
    temp_rule.temp_roots = lambda: [str(temp)]
    assert c.every(t) == 1 and 'backup' in c.last_run()['failed'][0] and c.last_run()['good'] == 0, c.last_run()
    (main / 'src/tools').mkdir(parents=True); (main / 'src/tools/privref_backup.sh').write_text('# _tools ]\nexit 0\n')
    assert c.every(t) == 0 and not c.last_run()['failed'] and c.last_run()['good'] > 0; c.subprocess = tell
# no tracked text sends a tool or its results to a temporary folder (two did before 2027-01-02)
root = pathlib.Path(__file__).resolve().parents[2]
named = subprocess.run(['git', '-C', str(root), 'grep', '-nE', r'(^|[^A-Za-z0-9])/tmp/|under /tmp', '--', 'src', 'cmake', 'tests', 'docs/formats', 'docs/build.md', '.claude', 'CLAUDE.md',
                        ':!src/tools/temp_rule.py', ':!src/tools/checkpoint.py', ':!tests/tools/checkpoint_test.py'], capture_output=True, text=True).stdout
assert not named, named
hook = lambda path: subprocess.run([sys.executable, '-I', str(root / 'src/tools/temp_rule.py'), 'before'], capture_output=True, text=True, input='{"tool_name": "Write", "tool_input": {"file_path": "%s"}}' % path)
assert hook('/tmp/a.py').returncode == 2 and 'private-reference' in hook('/tmp/a.py').stderr and hook('/Users/a.py').returncode == 0
print('checkpoint: ok')
