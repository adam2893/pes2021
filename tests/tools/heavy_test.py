#!/usr/bin/env python3
"""Tests src/tools/heavy.py with a guard of its own, a state folder of its own and limits of a few hundred MB: heavy_test.py
This program stands for the Claude session; the guard of the Mac is not touched."""
import json, os, shutil, signal, subprocess, sys, tempfile, time
TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'tools')
sys.path.insert(0, TOOLS)
import heavy

MB = 1 << 20
LIMITS = heavy.LIMITS._replace(total=500 * MB, one_tree=250 * MB, all_trees=400 * MB, grace=0.6, kill_after=1.0, tick=0.1)
PY = [sys.executable, '-I', '-c']
state = tempfile.mkdtemp(prefix='heavy-test-')
level = os.path.join(state, 'level')
SETUP = f'import sys; sys.path.insert(0, {TOOLS!r}); import heavy; L = heavy.Limits(*{tuple(LIMITS)!r}); S = {state!r}; '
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
    g = start(PY + [SETUP + f'heavy.Guard(S, L, lambda p: {{{os.getpid()}}}, lambda: int(open({level!r}).read())).loop()'])
    until(lambda: heavy.guard_lives(state))
    return g


def job(name, command, mem=100, *options):
    return start(PY + [SETUP + 'sys.exit(heavy.run(sys.argv[1:], S, L))', '--name', name, '--mem', str(mem * MB / heavy.GB), *options, '--', *command])


def take(mb, seconds=30, steps=1):
    return PY + [f'import time\na = []\nfor i in range({steps}): a.append(b"x" * ({mb} * {MB} // {steps})); time.sleep(0.15)\ntime.sleep({seconds})']


def free(n):
    with open(level + '.new', 'w') as f:
        f.write(str(n))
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

a = job('big', ['/bin/sleep', '60'], 400)
until(lambda: jobs() == ['big'])
c = job('sum', ['/usr/bin/true'], 200, '--wait', '0.5')
check('more than the sum allowed is refused', c.wait(8) == heavy.BUSY)
free(39)
c = job('tight', ['/usr/bin/true'], 50, '--wait', '0.5')
check('a second job needs 40 % free', c.wait(8) == heavy.BUSY and '39 %' in c.stderr.read())
free(80)
stop(a)
until(lambda: jobs() == [])

for name, steps in (('slow', 12), ('fast', 1)):
    a = job(name, take(220, steps=steps), 100)
    check(f'{name}: over its declared memory it is ended, and told so', a.wait(12) == heavy.ENDED and 'declared' in a.stderr.read() and until(lambda: jobs() == []))

a = job('helpers', ['/bin/sh', '-c', ' '.join(f"{sys.executable} -I -c 'import time; a = b\"x\" * {60 * MB}; time.sleep(30)' &" for _ in range(3)) + ' wait'], 130)
check('the memory of all its processes counts together', a.wait(12) == heavy.ENDED and until(lambda: jobs() == []))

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
check('over the limit without a slot: ended', t.wait(12) != 0 and 'without a slot' in log())
def stubborn(mb, more=0):   # does not listen to TERM, and grows after a while
    return PY + [f'import signal, time; signal.signal(signal.SIGTERM, signal.SIG_IGN); a = b"x" * ({mb} * {MB}); time.sleep(0.4); b = b"x" * ({more} * {MB}); time.sleep(30)']


t, u = start(stubborn(150)), start(stubborn(150))
time.sleep(1)
check('small ones without a slot are left alone', t.poll() is None and u.poll() is None)
v = start(stubborn(110, 70))   # too much together; while one is slow to end this one becomes the largest
left = lambda: [x.poll() is None for x in (t, u, v)]
check('small ones over the limit together: one is ended, and only one', until(lambda: left().count(True) == 2) and not time.sleep(2) and left() in ([True, False, True], [False, True, True]))
for p in (t, u, v):
    p.kill(), p.wait()

os.remove(file)
t = start(['/bin/sh', '-c', f"{sys.executable} -I -c 'import os, time; os.setsid(); open(\"{file}\", \"w\").write(str(os.getpid())); time.sleep(1.5); a = b\"x\" * {320 * MB}; time.sleep(30)' & exit 0"])
t.wait(8)
until(lambda: os.path.exists(file) and open(file).read().strip())
left = int(open(file).read())
check('an orphan in a session of its own is still watched', until(lambda: gone(left), 12))

stranger = subprocess.Popen(['/bin/sh', '-c', f"/bin/sleep 20 & echo $! > {file}.2"], preexec_fn=lambda: os.setpgid(0, os.getpgrp()), env={})
stranger.wait(8)
t = start(['/bin/sh', '-c', '/bin/sleep 20 & ' + ' '.join(take(1)[:3]) + f" 'a = b\"x\" * {320 * MB}; import time; time.sleep(9)'"])
t.wait(12)
left = int(open(file + '.2').read())
check('a process of the same group that belongs to nobody here is left alone', not gone(left))
os.kill(left, signal.SIGKILL)

make = os.path.join(state, 'Makefile')
with open(make, 'w') as f:
    f.write('all:\n\t/bin/sleep 20\n')
t = start(['make', '-f', make])
check('make without a slot is ended', t.wait(8) != 0 and 'make without a slot' in log())
t = start(['/bin/sh', '-c', 'echo make ctest ida_query.py; /bin/sleep 2; exit 3'])
check('a command that only names them is left alone', t.wait(8) == 3)
fake = os.path.join(state, 'ida_query.py')
with open(fake, 'w') as f:
    f.write('import time; time.sleep(20)')
t = start([sys.executable, '-I', fake])
check('IDA inside python without a slot is ended', t.wait(8) != 0 and 'a decompiler without a slot' in log())
a = job('ida 1', [sys.executable, '-I', fake])
until(lambda: jobs() == ['ida 1'])
c = job('ida 2', [sys.executable, '-I', fake], 100, '--wait', '0.5')
check('two decompilers never run together', c.wait(8) == heavy.BUSY and 'another decompiler' in c.stderr.read())
stop(a)
until(lambda: jobs() == [])

a = job('older', ['/bin/sleep', '60'])
until(lambda: jobs() == ['older'])
b = job('newer', ['/bin/sleep', '60'])
until(lambda: len(jobs()) == 2)
free(24)
check('below 25 % the newer job is ended, the older goes on', b.wait(8) == heavy.ENDED and until(lambda: jobs() == ['older']) and not time.sleep(1) and a.poll() is None)
free(11)
check('below the last limit the only job is ended too', a.wait(8) == heavy.ENDED and until(lambda: jobs() == []))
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
