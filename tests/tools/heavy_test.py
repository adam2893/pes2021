#!/usr/bin/env python3
"""Tests src/tools/heavy.py with a guard of its own, a state folder of its own and limits of a few hundred MB: heavy_test.py
This program stands for the Claude session; the guard of the Mac is not touched."""
import json, os, shutil, signal, subprocess, sys, tempfile, time
TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'tools')
sys.path.insert(0, TOOLS)
import heavy

MB = 1 << 20
LIMITS = heavy.LIMITS._replace(together=900 * MB, heavy=250 * MB, swap_hold=100 * MB, swap_tight=300 * MB, swap_window=3.0, grace=0.6, kill_after=1.0, tick=0.1)
PY = [sys.executable, '-I', '-c']
state = tempfile.mkdtemp(prefix='heavy-test-')
level = os.path.join(state, 'level')
SETUP = f'import json, sys; sys.path.insert(0, {TOOLS!r}); import heavy; L = heavy.Limits(*{tuple(LIMITS)!r}); S = {state!r}; '
env = {k: v for k, v in os.environ.items() if k != 'HEAVY_JOB'}
fails = 0


def check(what, ok):
    global fails
    fails += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


def until(condition, seconds=8):
    end = time.time() + seconds
    while time.time() < end:
        if condition():
            return True
        time.sleep(0.05)
    return False


def start(words, **more):
    return subprocess.Popen(words, env=dict(env, **more.pop('env', {})), stderr=subprocess.PIPE, stdout=subprocess.PIPE, text=True, **more)


def guard():
    g = start(PY + [SETUP + f'heavy.Guard(S, L, lambda p: {{{os.getpid()}}}, lambda: heavy.Memory(*json.load(open({level!r}))), lambda: open({level!r} + ".saved", "a").write("x")).loop()'])
    until(lambda: heavy.guard_lives(state))
    return g


def job(name, command, mem=100, *options):
    return start(PY + [SETUP + 'sys.exit(heavy.run(sys.argv[1:], S, L))', '--name', name, '--mem', str(mem * MB / heavy.GB), *options, '--', *command])


def take(mb, seconds=30, steps=1):
    return PY + [f'import time\na = []\nfor i in range({steps}): a.append(b"x" * ({mb} * {MB} // {steps})); time.sleep(0.15)\ntime.sleep({seconds})']


def free(n, pressure=1, swap=0):
    with open(level + '.new', 'w') as f:
        json.dump([n, pressure, swap * MB], f)
    os.replace(level + '.new', level)


def jobs():
    return sorted(j['name'] for j in heavy.read_all(os.path.join(state, 'jobs')).values())


def log():
    with open(os.path.join(state, 'log.txt')) as f:
        return f.read()


def gone(pid):
    return heavy.proc(pid) is None


def stop(*all_of_them):
    for p in all_of_them:
        p.terminate()
        p.wait(8)


free(80)
heavy.folders(state)
r = job('no guard', ['/usr/bin/true'])
check('without a guard no job starts', r.wait(5) == heavy.BUSY and 'guard does not run' in r.stderr.read())
g = guard()

r = job('simple', ['/bin/sh', '-c', 'exit 7'])
check('the exit code of the command comes back', r.wait(8) == 7 and until(lambda: jobs() == []))

a, b = job('a', ['/bin/sleep', '60']), job('b', ['/bin/sleep', '60'])
check('two jobs run', until(lambda: jobs() == ['a', 'b']))
c = job('c', ['/bin/sleep', '60'], 100, '--wait', '0.5')
check('a third is refused and told why', c.wait(8) == heavy.BUSY and 'runs   a' in c.stderr.read())
late = job('late', ['/bin/sleep', '60'], 100, '--wait', '20')
until(lambda: len(os.listdir(os.path.join(state, 'requests'))) == 1)
first = job('first', ['/bin/sleep', '60'], 100, '--wait', '20', '--priority')
until(lambda: len(os.listdir(os.path.join(state, 'requests'))) == 2)
stop(a)
check('the one with priority takes the free slot', until(lambda: jobs() == ['b', 'first']))
late.kill(), late.wait()
check('a request of a killed runner is dropped', until(lambda: os.listdir(os.path.join(state, 'requests')) == []))
stop(b, first)
check('stopped jobs free their slots', until(lambda: jobs() == []))

a = job('big', ['/bin/sleep', '60'], 800)
until(lambda: jobs() == ['big'])
c = job('sum', ['/usr/bin/true'], 200, '--wait', '0.5')
check('a job for which the budgets leave no room is refused', c.wait(8) == heavy.BUSY and 'more than' in c.stderr.read())
free(39)
c = job('tight', ['/usr/bin/true'], 50, '--wait', '0.5')
check('a second job needs 40 % free', c.wait(8) == heavy.BUSY and '39 %' in c.stderr.read())
free(80, 2)
c = job('pressed', ['/usr/bin/true'], 50, '--wait', '0.5')
check('no second job while the system reports pressure', c.wait(8) == heavy.BUSY and 'pressure' in c.stderr.read())
free(80, 1, 150)
c = job('swapping', ['/usr/bin/true'], 50, '--wait', '0.5')
check('no second job while the swap file grows', c.wait(8) == heavy.BUSY and 'swap file grows' in c.stderr.read())
c = job('after it', ['/usr/bin/true'], 50, '--wait', '8')
check('it gets its slot when the swap file has settled', c.wait(12) == 0)
free(80)
stop(a)
until(lambda: jobs() == [])
c = start(PY + [SETUP + 'sys.exit(heavy.run(sys.argv[1:], S, L))', '--name', 'kind', '--kind', 'game', '--', '/usr/bin/true'])
check('a kind stands for a budget', c.wait(8) == 2 and 'at most' in c.stderr.read())   # 4 GB are more than this test has

a = job('over', take(220, 3), 100)
check('over its budget with room: it is warned and goes on', a.wait(12) == 0 and 'over its budget' in a.stderr.read() and 'ENDED' not in log() and until(lambda: jobs() == []))

a, b = job('culprit', take(220), 100), job('honest', take(200), 300)
until(lambda: 'warning' in log() and len(jobs()) == 2)
until(lambda: jobs() == ['culprit', 'honest'], 2), time.sleep(1)
free(24)
check('short of memory: the one over its budget is ended although it is the older', a.wait(8) == heavy.ENDED and b.poll() is None)
free(80)
check('work is saved first', os.path.exists(level + '.saved'))
stop(b)
until(lambda: jobs() == [])

a = job('gentle', PY + [f'import signal, sys, time\ndef done(*_): open({level!r} + ".gentle", "w"); sys.exit(0)\nsignal.signal(signal.SIGTERM, done)\na = b"x" * {220 * MB}\ntime.sleep(30)'], 100)
until(lambda: 'gentle: over' in log())
free(24)
check('a job has time to put its things in order', a.wait(8) == heavy.ENDED and os.path.exists(level + '.gentle'))
free(80)
until(lambda: jobs() == [])

a = job('helpers', ['/bin/sh', '-c', ' '.join(f"{sys.executable} -I -c 'import time; a = b\"x\" * {60 * MB}; time.sleep(4)' &" for _ in range(3)) + ' wait'], 130)
check('the memory of all its processes counts together', a.wait(12) == 0 and 'over its budget' in a.stderr.read() and until(lambda: jobs() == []))

a, b = job('first 500', take(480), 500), job('grows', take(600, steps=10), 300)
check('all together over the limit of the project: the one over its budget is ended', b.wait(12) == heavy.ENDED and 'together' in b.stderr.read() and a.poll() is None)
stop(a)
until(lambda: jobs() == [])
free(26)
t = start(PY + [f'import time\na = []\nfor i in range(45): a.append(b"x" * {16 * MB}); time.sleep(0.03)\ntime.sleep(20)'])
check('what grows so fast that nothing would be left in a few seconds is ended while there is room', t.wait(8) != 0 and 'it grows by' in log())
free(80)
a = job('swaps', take(150), 100)
until(lambda: 'swaps: over' in log())
free(80, 1, 400)
check('a swap file that grows fast ends the one over its budget', a.wait(8) == heavy.ENDED and 'swap file' in a.stderr.read())
free(80)
until(lambda: jobs() == [])

file = os.path.join(state, 'pid')
a = job('leaves one', ['/bin/sh', '-c', f'/bin/sleep 60 & echo $! > {file}; exit 0'])
a.wait(8)
left = int(open(file).read())
check('what a finished job leaves running is ended before the slot is free', until(lambda: jobs() == []) and gone(left))

os.remove(file)
a = job('killed', ['/bin/sh', '-c', f'echo $$ > {file}; trap "" TERM; while :; do /bin/sleep 1; done'])
until(lambda: os.path.exists(file) and open(file).read().strip())
left = int(open(file).read())
a.kill(), a.wait()
check('a killed runner: the rest is ended even if it ignores TERM, the slot is free', until(lambda: jobs() == []) and gone(left))

a = job('outer', PY + [SETUP + 'sys.exit(heavy.run(sys.argv[1:], S, L))', '--name', 'inner', '--mem', '0.05', '--', '/bin/sh', '-c', 'exit 5'])
check('a job inside a job uses the same slot', a.wait(8) == 5 and until(lambda: jobs() == []) and 'inner' not in log())

t = start(take(320))
check('heavy by its memory without a slot: it is noted and goes on', until(lambda: 'GB without a slot; it counts' in log()) and not time.sleep(1) and t.poll() is None)
a = job('beside it', ['/bin/sleep', '60'])
until(lambda: jobs() == ['beside it'])
c = job('third', ['/usr/bin/true'], 100, '--wait', '0.5')
check('it takes one of the two places', until(lambda: jobs() == ['beside it']) and c.wait(8) == heavy.BUSY and 'both slots' in c.stderr.read())
free(24)
check('short of memory it is ended before the job that keeps to its budget', t.wait(8) != 0 and a.poll() is None)
free(80)
stop(a)
until(lambda: jobs() == [])

os.remove(file)
t = start(['/bin/sh', '-c', f"{sys.executable} -I -c 'import os, time; os.setsid(); open(\"{file}\", \"w\").write(str(os.getpid())); time.sleep(1.5); a = b\"x\" * {320 * MB}; time.sleep(30)' & exit 0"])
t.wait(8)
until(lambda: os.path.exists(file) and open(file).read().strip())
left = int(open(file).read())
until(lambda: f'tree' in log().splitlines()[-1] and 'counts' in log().splitlines()[-1])
free(24)
check('an orphan in a session of its own is still watched', until(lambda: gone(left), 12))
free(80)

stranger = subprocess.Popen(['/bin/sh', '-c', f"/bin/sleep 20 & echo $! > {file}.2"], preexec_fn=lambda: os.setpgid(0, os.getpgrp()), env={})
stranger.wait(8)
t = start(['/bin/sh', '-c', '/bin/sleep 20 & ' + ' '.join(take(1)[:3]) + f" 'a = b\"x\" * {320 * MB}; import time; time.sleep(9)'"])
time.sleep(1.5)
free(11)
check('with almost nothing free what is heavy is ended at once', t.wait(4) != 0)
free(80)
left = int(open(file + '.2').read())
check('a process of the same group that belongs to nobody here is left alone', not gone(left))
os.kill(left, signal.SIGKILL)

make = os.path.join(state, 'Makefile')
with open(make, 'w') as f:
    f.write('all:\n\t/bin/sleep 20\n')
t = start(['make', '-f', make])
check('make without a slot goes on while there is a place for it', until(lambda: 'make without a slot; it counts' in log()) and t.poll() is None)
a = job('beside make', ['/bin/sleep', '60'])
until(lambda: jobs() == ['beside make'])
u = start(['make', '-f', make])
check('a third heavy one without a slot is ended', u.wait(8) != 0 and t.poll() is None and a.poll() is None)
stop(t, a)
until(lambda: jobs() == [])
t = start(['/bin/sh', '-c', 'echo make ctest ida_query.py; /bin/sleep 2; exit 3'])
check('a command that only names them is left alone', t.wait(8) == 3)
fake = os.path.join(state, 'ida_query.py')
with open(fake, 'w') as f:
    f.write('import time; time.sleep(20)')
a = job('ida 1', [sys.executable, '-I', fake])
until(lambda: jobs() == ['ida 1'])
t = start([sys.executable, '-I', fake])
check('a second decompiler without a slot is ended', t.wait(8) != 0 and 'another decompiler runs' in log() and a.poll() is None)
c = job('ida 2', [sys.executable, '-I', fake], 100, '--wait', '0.5')
check('two decompilers never run together', c.wait(8) == heavy.BUSY and 'another decompiler' in c.stderr.read())
stop(a)
until(lambda: jobs() == [])

a = job('older', take(80), 100)
until(lambda: jobs() == ['older'])
b = job('newer', take(80), 100)
until(lambda: len(jobs()) == 2), time.sleep(0.5)
free(24)
check('below 25 % the newer job is ended, the older goes on', b.wait(8) == heavy.ENDED and until(lambda: jobs() == ['older']) and not time.sleep(1) and a.poll() is None)
check('alone and within its budget it goes on, however short the memory is', not time.sleep(1.5) and a.poll() is None)
free(80, 4)
check('at critical pressure the only job is ended too', a.wait(8) == heavy.ENDED and until(lambda: jobs() == []))
free(80)

os.remove(file)
a = job('goes on', ['/bin/sh', '-c', f'echo $$ > {file}; exec /bin/sleep 60'])
until(lambda: os.path.exists(file) and open(file).read().strip())
g.kill(), g.wait()
c = job('no guard', ['/usr/bin/true'])
check('the guard killed: nothing new starts', c.wait(8) == heavy.BUSY)
g = guard()
time.sleep(0.5)
check('a new guard takes the running job over', jobs() == ['goes on'] and a.poll() is None)
left = int(open(file).read())
g.kill(), g.wait(), a.kill(), a.wait()
g = guard()
check('guard and runner killed: the next guard ends the rest and frees the slot', until(lambda: jobs() == []) and gone(left))
g.kill(), g.wait()
heavy.put(os.path.join(state, 'jobs', 'old.json'), dict(pid=os.getpid(), start=1, name='before the restart', mem=MB, hours=2, priority=False, asked=1, granted=1, decompiler=False, directory='/'))
g = guard()
check('a job from before a restart of the Mac does not hold a slot', until(lambda: jobs() == []))
check('the guard itself is alive', g.poll() is None)
g.kill(), g.wait()
if fails:
    print(log()[-3000:])
shutil.rmtree(state)
print(f'{fails} failed' if fails else 'heavy ok')
sys.exit(fails != 0)
