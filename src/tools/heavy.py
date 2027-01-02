#!/usr/bin/env python3
"""The one gate for heavy work of all Claude sessions of this project (docs/heavy-jobs.md).

  heavy run --name TEXT [--kind KIND] [--mem GB] [--wait SECONDS] [--hours N] [--priority] -- command ...
  heavy status | heavy log [lines] | heavy install

The guard (started by launchd, always running) is the only one that decides: it grants the slots, watches every process below
the sessions, warns, ends something only when the Mac itself runs short, and frees a slot when nothing of its job is left. `run` only asks, waits and passes the
command on. A job is known by process id and start time, so a crash or a reboot leaves nothing that has to be cleaned by hand.
"""
import argparse, collections, ctypes, fcntl, json, os, re, shutil, signal, struct, subprocess, sys, time

PROJECT = '/Users/Adam/Documents/pes2021'
STATE = os.path.expanduser('~/Library/Application Support/pes2021-heavy')
LABEL = 'com.pes2021.heavy-guard'
GB = 1 << 30
BUSY, ENDED = 75, 137

Limits = collections.namedtuple('Limits', 'slots second_free tight_free hard_free together heavy swap_hold swap_tight swap_window horizon grace kill_after tick')
LIMITS = Limits(slots=2, second_free=40, tight_free=25, hard_free=12,    # per cent of the memory, as memory_pressure tells it
                together=10 * GB,                                        # all processes of the project, with compressed and swapped memory
                heavy=2 * GB,                                            # from here a command without a slot counts as a heavy job; no limit
                swap_hold=GB // 2, swap_tight=2 * GB, swap_window=30.0,  # growth of the swap file within so many seconds
                horizon=6.0,                                             # seconds ahead that growth is thought on
                grace=3.0, kill_after=10.0, tick=0.5)                    # seconds
# What a job of each kind is expected to use, from the peaks in the log; --mem says otherwise.
BUDGETS = {'build': 1.5, 'tests': 2.5, 'game': 5.0, 'decompiler': 1.5, 'capture': 3.5, 'analysis': 3.0, 'pass': 3.0}

# ---- what the system tells

_proc = ctypes.CDLL('/usr/lib/libproc.dylib')
_c = ctypes.CDLL(None)
Proc = collections.namedtuple('Proc', 'pid start ppid pgid')


def proc(pid):
    b = ctypes.create_string_buffer(136)
    if _proc.proc_pidinfo(pid, 3, ctypes.c_uint64(0), b, 136) < 136:
        return None
    status, = struct.unpack_from('<I', b.raw, 4)
    ppid, uid = struct.unpack_from('<II', b.raw, 16)
    if uid != os.getuid() or status == 5:   # another user's, or dead and not yet collected
        return None
    pgid, = struct.unpack_from('<I', b.raw, 100)
    s, u = struct.unpack_from('<QQ', b.raw, 120)
    return Proc(pid, s * 1000000 + u, ppid, pgid)


def processes():
    buf = (ctypes.c_int * 16384)()
    n = _proc.proc_listallpids(buf, ctypes.sizeof(buf))
    return {p.pid: p for p in map(proc, buf[:n]) if p}


def footprint(pid):   # with compressed and swapped memory, unlike the resident size
    b = ctypes.create_string_buffer(512)
    return struct.unpack_from('<Q', b.raw, 72)[0] if _proc.proc_pid_rusage(pid, 0, b) == 0 else 0


def path(pid):
    b = ctypes.create_string_buffer(4096)
    _proc.proc_pidpath(pid, b, 4096)
    return b.value.decode(errors='replace')


def directory(pid):
    b = ctypes.create_string_buffer(2352)
    return b.raw[152:1176].split(b'\0')[0].decode(errors='replace') if _proc.proc_pidinfo(pid, 9, ctypes.c_uint64(0), b, 2352) == 2352 else ''


def arguments(pid):   # (arguments, environment); the system hides the environment of its own programs
    size = ctypes.c_size_t(1 << 20)
    b = ctypes.create_string_buffer(size.value)
    if _c.sysctl((ctypes.c_int * 3)(1, 49, pid), 3, b, ctypes.byref(size), None, 0) != 0 or size.value < 4:
        return [], []
    n, = struct.unpack_from('<i', b.raw)
    rest = b.raw[4:size.value].split(b'\0', 1)[-1].lstrip(b'\0').split(b'\0')
    text = [x.decode(errors='replace') for x in rest]
    return text[:n], text[n:]


Memory = collections.namedtuple('Memory', 'free pressure swap')   # per cent; 1 normal, 2 warning, 4 critical; bytes of swap in use


def memory():
    def ask(name, size):
        b, n = ctypes.create_string_buffer(size), ctypes.c_size_t(size)
        if _c.sysctlbyname(name, b, ctypes.byref(n), None, 0) != 0:
            raise OSError(name)
        return b.raw
    return Memory(struct.unpack('<i', ask(b'kern.memorystatus_level', 4))[0], struct.unpack('<i', ask(b'kern.memorystatus_vm_pressure_level', 4))[0],
                  struct.unpack_from('<Q', ask(b'vm.swapusage', 32), 16)[0])


def save_work():   # the checkpoint of all worktrees, which launchd otherwise starts every half hour
    subprocess.Popen(['launchctl', 'kickstart', f'gui/{os.getuid()}/com.pes2021.checkpoint'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def all_memory():
    return os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES')


def session_processes(procs):   # Claude Code, started in this project
    return {p for p in procs if '/claude/versions/' in path(p) and (directory(p) + '/').startswith(PROJECT + '/')}


# ---- what counts as heavy by its kind, however little memory it takes

BUILDS = {'make', 'gnumake', 'ninja', 'ctest', 'xcodebuild'}
DECOMPILER = re.compile(r'(^|/)(ida_query\.py|idat6?4?|ida64|analyzeHeadless|ghidra_batch\.py|rebuild_names\.sh|dec\.sh|names\.sh)$')
SHELLS = {'sh', 'bash', 'zsh', 'dash'}


def is_decompiler(words):
    return any(DECOMPILER.search(w) for w in words) or any('ghidra' in w.lower() and w.endswith('.jar') for w in words)


def heavy_kind(pid):
    name = os.path.basename(path(pid))
    if name in BUILDS:
        return name
    if name.lower().startswith(('python', 'java', 'idat')) and is_decompiler([name] + arguments(pid)[0][1:4]):
        return 'a decompiler'
    return None


# ---- the files both sides use: requests and groups (written by run), jobs, ends and warnings (written by the guard alone)

FOLDERS = ('requests', 'groups', 'jobs', 'ends', 'warnings')


def put(file, value):
    tmp = f'{file}.{os.getpid()}'
    with open(tmp, 'w') as f:
        json.dump(value, f)
    os.replace(tmp, file)


def read_all(folder):
    out = {}
    for name in sorted(os.listdir(folder)):
        if name.endswith('.json'):
            try:
                with open(os.path.join(folder, name)) as f:
                    out[name[:-5]] = json.load(f)
            except (ValueError, OSError):   # removed in between
                pass
    return out


def folders(state):
    for d in FOLDERS:
        os.makedirs(os.path.join(state, d), exist_ok=True)


def lock_guard(state):   # the guard holds this lock while it lives; the system frees it when it dies
    f = open(os.path.join(state, 'guard.lock'), 'a+')
    try:
        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        return f
    except BlockingIOError:
        f.close()
        return None


def guard_lives(state):
    f = lock_guard(state)
    if f:
        f.close()
    return f is None


class Guard:
    def __init__(self, state=STATE, limits=LIMITS, sessions=session_processes, system=memory, save=save_work):
        self.state, self.l, self.sessions, self.system, self.save = state, limits, sessions, system, save
        folders(state)
        self.lock = lock_guard(state)
        if not self.lock:
            raise SystemExit('a guard runs already')
        self.owner = {}       # (pid, start) -> 'job:<id>' or 'tree:<pid of the command below the session>'
        self.groups = {}      # process group -> owner, for a child whose parent ended before it was seen
        self.seen_heavy = {}  # (pid, start) -> when it was first seen as make, ctest, a decompiler ...
        self.ending = {}      # owner -> when its rest is killed
        self.peak = collections.Counter()
        self.history = collections.defaultdict(lambda: collections.deque(maxlen=5))   # owner -> its last sizes
        self.swaps = collections.deque()   # (when, bytes)
        self.loose = {}       # owner without a slot that counts as heavy -> since when
        self.warned = set()
        self.short = 0        # ticks in a row with too little memory
        self.saved = 0
        self.settled = 0
        self.known = set()
        try:                  # a new guard goes on where the last one stopped
            with open(self.file('owners.json')) as f:
                self.owner = {tuple(k): v for k, v in json.load(f)}
        except (OSError, ValueError):
            pass
        self.log('guard started')

    def file(self, *parts):
        return os.path.join(self.state, *parts)

    def log(self, text):
        file = self.file('log.txt')
        if os.path.exists(file) and os.path.getsize(file) > 1 << 20:
            os.replace(file, file + '.old')
        with open(file, 'a') as f:
            f.write(time.strftime('%Y-%m-%d %H:%M:%S ') + text + '\n')

    # Who each process belongs to. It stays so when its parent ends.
    def assign(self, procs, jobs):
        alive = {(p.pid, p.start) for p in procs.values()}
        runner = {(j['pid'], j['start']): 'job:' + i for i, j in jobs.items()}
        owner = {k: v for k, v in self.owner.items() if k in alive}
        owner.update({k: v for k, v in runner.items() if k in alive})
        sessions = self.sessions([p.pid for p in procs.values() if (p.pid, p.start) not in owner])
        live = set(owner.values())
        self.groups = {g: o for g, o in self.groups.items() if o in live}
        self.groups.update({g: 'job:' + i for i, g in read_all(self.file('groups')).items() if i in jobs})
        for p in sorted(procs.values(), key=lambda p: p.start):
            key = (p.pid, p.start)
            parent = procs.get(p.ppid)
            if key in owner or p.pid in sessions or p.pid == os.getpid():
                continue
            if p.ppid in sessions:
                owner[key] = f'tree:{p.pid}'
            elif parent and (parent.pid, parent.start) in owner:
                owner[key] = owner[(parent.pid, parent.start)]
            elif p.ppid == 1 and p.pgid in self.groups:   # lost its parent before it was seen: its group tells, or its environment
                owner[key] = self.groups[p.pgid]
            elif p.ppid == 1 and key not in self.known:
                env = arguments(p.pid)[1]
                job = next((e[10:] for e in env if e.startswith('HEAVY_JOB=')), None)
                if job in jobs:
                    owner[key] = 'job:' + job
                elif 'CLAUDECODE=1' in env and (directory(p.pid) + '/').startswith(PROJECT + '/'):
                    owner[key] = f'tree:{p.pid}'
            if key in owner and p.pid == p.pgid:   # only a group it made itself: others may share one with strangers
                self.groups[p.pgid] = owner[key]
        self.known = alive
        if owner != self.owner:
            put(self.file('owners.json'), [[list(k), v] for k, v in owner.items()])
        self.owner = owner

    def end(self, owner, reason, now, at_once=False):
        if owner in self.ending:
            if at_once:
                self.ending[owner] = now
            return
        self.ending[owner] = now if at_once else now + self.l.kill_after
        self.log(f'ENDED {owner} {self.title(owner)}: {reason}')
        if owner.startswith('job:'):
            put(self.file('ends', owner[4:] + '.json'), {'reason': reason})
        if not at_once:
            self.signal(owner, signal.SIGTERM)

    def warn(self, owner, text):   # once
        if (owner, text[:12]) in self.warned:
            return
        self.warned.add((owner, text[:12]))
        self.log(f'warning {owner} {self.title(owner)}: {text}')
        if owner.startswith('job:'):
            put(self.file('warnings', owner[4:] + '.json'), text)

    def title(self, owner):
        if owner.startswith('job:'):
            return self.jobs.get(owner[4:], {}).get('name', '')
        root = int(owner[5:])
        text = ' '.join(arguments(root)[0])   # a session wraps its commands: ... eval '<command>' < /dev/null && ...
        return text.split("eval '", 1)[-1].split("' < /dev/null", 1)[0][:160].replace('\n', ' ')

    def signal(self, owner, number):
        runners = {(j['pid'], j['start']) for j in self.jobs.values()}
        for key, o in self.owner.items():
            p = proc(key[0]) if o == owner and key not in runners else None   # the runner stays: it tells the session why
            if p and p.start == key[1]:
                try:
                    os.kill(p.pid, number)
                except ProcessLookupError:
                    pass

    def tick(self):
        now = time.time()
        procs = processes()
        mem = self.system()
        self.jobs = jobs = read_all(self.file('jobs'))
        self.assign(procs, jobs)
        size = collections.Counter()
        for key, o in self.owner.items():
            size[o] += footprint(key[0])
        here = collections.Counter(self.owner.values())
        running = []
        for i, j in jobs.items():
            o = 'job:' + i
            self.peak[o] = max(self.peak[o], size[o])
            lives = (j['pid'], j['start']) in self.owner
            if not here[o]:   # nothing is left: the slot is free
                self.log(f'free {o} {j["name"]}: {now - j["granted"]:.0f} s, peak {self.peak.pop(o) / GB:.2f} of {j["mem"] / GB:.2f} GB')
                os.remove(self.file('jobs', i + '.json'))
                for left in (self.file(d, i + '.json') for d in ('ends', 'groups', 'warnings')):
                    if os.path.exists(left):
                        os.remove(left)
                self.ending.pop(o, None)
                continue
            running.append((i, j))
            if not lives:
                self.end(o, 'its runner is gone; the rest of the job is ended', now)
            elif size[o] > j['mem']:
                self.warn(o, f'over its budget of {j["mem"] / GB:.2f} GB; it goes on while the Mac has room')
            if lives and now > j['granted'] + j['hours'] * 3600:
                self.end(o, f'longer than {j["hours"]} hours', now)
        trees = {o: n for o, n in size.items() if o.startswith('tree:')}
        self.classify(running, trees, now)
        self.protect(running, trees, size, mem, now)
        for o, when in list(self.ending.items()):
            if not here[o]:
                self.ending.pop(o)
            elif now >= when:
                self.signal(o, signal.SIGKILL)
        self.grant(running, size, procs, mem)

    # What runs without a slot and is heavy, by its kind or by its memory, counts as a job. It goes on if it could have had a slot.
    def classify(self, running, trees, now):
        kinds = {}
        for key, o in self.owner.items():
            if o in trees and o not in self.ending:
                kind = heavy_kind(key[0])
                if kind:
                    kinds[o] = kind
                    self.seen_heavy.setdefault(o, now)
        self.seen_heavy = {o: t for o, t in self.seen_heavy.items() if o in kinds}
        for o, t in sorted(self.seen_heavy.items(), key=lambda x: x[1]):
            if o in self.loose or now - t < self.l.grace:
                continue
            others = [j['decompiler'] for _, j in running] + [kinds.get(x) == 'a decompiler' for x in self.loose if x in trees]
            if len(others) >= self.l.slots or (kinds[o] == 'a decompiler' and any(others)):
                self.end(o, f'{kinds[o]} without a slot while ' + ('another decompiler runs' if len(others) < self.l.slots else 'both slots are taken') + '; heavy run waits for one', now)
            else:
                self.loose[o] = now
                self.warn(o, f'{kinds[o]} without a slot; it counts as a heavy job')
        for o, n in trees.items():
            if n > self.l.heavy and o not in self.loose:
                self.loose[o] = now
                self.warn(o, f'{n / GB:.2f} GB without a slot; it counts as a heavy job')
        self.loose = {o: t for o, t in self.loose.items() if o in trees and (o in kinds or trees[o] > self.l.heavy)}
        self.decompiling = any(kinds.get(o) == 'a decompiler' for o in self.loose)
        self.warned = {w for w in self.warned if w[0] in trees or w[0][4:] in self.jobs}

    def swap_growth(self, mem, now):
        self.swaps.append((now, mem.swap))
        while self.swaps[0][0] < now - self.l.swap_window:
            self.swaps.popleft()
        return mem.swap - min(n for _, n in self.swaps)

    # Ends something only when the Mac runs short, one at a time: first what is furthest over its budget, then the newest. A game that somebody plays comes last.
    def protect(self, running, trees, size, mem, now):
        growth, used = self.swap_growth(mem, now), sum(size.values())
        self.growth, self.used = growth, used
        for o, n in size.items():
            self.history[o].append((now, n))
        self.history = collections.defaultdict(self.history.default_factory, {o: h for o, h in self.history.items() if o in size})
        budget = {'job:' + i: j['mem'] for i, j in running} | {o: self.l.heavy for o in trees}
        games = {'job:' + i for i, j in running if j.get('kind') == 'game'}
        since = {'job:' + i: j['granted'] for i, j in running} | self.loose
        free = [o for o in budget if o not in self.ending]
        over = [o for o in free if size[o] > budget[o]]
        critical = mem.free < self.l.hard_free or mem.pressure >= 4
        why = None
        if critical:
            why = f'only {mem.free} % of the memory free, pressure {mem.pressure}'
        elif mem.free < self.l.tight_free:
            why = f'{mem.free} % of the memory free'
        elif used > self.l.together:
            why = f'the project uses {used / GB:.1f} GB together'
        elif growth > self.l.swap_tight:
            why = f'the swap file grew by {growth / GB:.1f} GB within {self.l.swap_window:.0f} s'
        else:   # something grows so fast that there would be nothing left in a few seconds
            room = (mem.free - self.l.hard_free) * all_memory() / 100
            for o in over:
                past = list(self.history[o])
                (t0, n0), (t1, n1) = past[0], past[-1]
                still = len(past) == 5 and all(a[1] < b[1] for a, b in zip(past, past[1:]))
                if still and (n1 - n0) / (t1 - t0) * self.l.horizon > room:
                    why, over = f'it grows by {(n1 - n0) / (t1 - t0) / GB:.1f} GB a second', [o]
        self.short = self.short + 1 if why else 0
        if not why:
            return
        if self.short == 1:
            self.log(f'short of memory: {why}; {used / GB:.1f} GB used by the project')
            if now > self.saved + 600:
                self.saved = now
                self.save()
        for i, _ in running:
            self.warn('job:' + i, 'the Mac is short of memory (' + why + ')')
        if critical:
            self.ending = {o: now for o in self.ending}
        if self.ending and not critical or now < self.settled or not critical and self.short < 3:
            return   # what was just ended has to give its memory back before another one is
        victim = max(over, key=lambda o: (o not in games, size[o] - budget[o]), default=None)
        if not victim:   # all keep to their budgets
            heavy = [o for o in since if o not in self.ending and (size[o] > self.l.heavy / 8 or not critical)]
            if critical or len(heavy) > 1:
                victim = max(heavy, key=lambda o: (o not in games, since[o]), default=None)
        if not victim and critical:
            victim = max((o for o in free if size[o] > self.l.heavy / 8), key=lambda o: size[o], default=None)
        if victim:
            self.end(victim, f'{why}; it used {size[victim] / GB:.2f} GB', now, at_once=critical)
            self.settled = now + min(3.0, self.l.kill_after)

    def grant(self, running, size, procs, mem):
        waiting = []
        for i, r in read_all(self.file('requests')).items():
            p = procs.get(r['pid'])
            if p and p.start == r['start']:
                waiting.append((not r['priority'], r['asked'], i, r))
            else:
                os.remove(self.file('requests', i + '.json'))
        if not waiting:
            return
        _, _, i, r = min(waiting)
        one, busy = all_memory() / 100, len(running) + len(self.loose)
        unused = sum(max(0, j['mem'] - size['job:' + k]) for k, j in running)
        why = None
        if busy >= self.l.slots:
            why = 'both slots are taken'
        elif r['decompiler'] and (self.decompiling or any(j['decompiler'] for _, j in running)):
            why = 'another decompiler runs'
        elif mem.free < (self.l.second_free if busy else self.l.tight_free):
            why = f'{mem.free} % of the memory free'
        elif mem.pressure > (1 if busy else 2):
            why = f'the system reports memory pressure {mem.pressure}'
        elif busy and self.growth > self.l.swap_hold:
            why = f'the swap file grows, {self.growth / GB:.1f} GB within {self.l.swap_window:.0f} s'
        elif self.used + unused + r['mem'] > self.l.together:
            why = f'with it the project would use more than {self.l.together / GB:.0f} GB'
        elif mem.free - (unused + r['mem']) / one < self.l.hard_free:
            why = f'{mem.free} % of the memory free, too little for its budget'
        put(self.file('waiting.json'), {'id': i, 'why': why})
        if why:
            return
        try:
            os.remove(self.file('requests', i + '.json'))   # whoever removes it first decides: the runner gives up with it
        except FileNotFoundError:
            return
        put(self.file('jobs', i + '.json'), dict(r, granted=time.time()))
        self.log(f'start job:{i} {r["name"]}, {r["mem"] / GB:.2f} GB, {mem.free} % free')

    def loop(self):
        while True:
            began = time.time()
            self.tick()
            time.sleep(max(0.05, self.l.tick - (time.time() - began)))


def run(words, state=STATE, limits=LIMITS):
    a = argparse.ArgumentParser(prog='heavy run')
    a.add_argument('--name', required=True)
    a.add_argument('--kind', choices=BUDGETS, help='what it is; gives the budget: ' + ', '.join(f'{k} {v} GB' for k, v in BUDGETS.items()))
    a.add_argument('--mem', type=float, help='GB the whole job is expected to use, its budget. Above it it is warned, and is the first to be ended when the Mac runs short')
    a.add_argument('--wait', type=float, default=30, help='seconds to wait for a slot')
    a.add_argument('--hours', type=float, default=2, help='it is ended after this time')
    a.add_argument('--priority', action='store_true', help='goes before the others that wait (match engine session)')
    a.add_argument('command', nargs=argparse.REMAINDER)
    o = a.parse_args(words)
    command = o.command[1:] if o.command[:1] == ['--'] else o.command
    if not command:
        a.error('no command')
    if not (o.kind or o.mem):
        a.error('--kind or --mem is needed')
    o.mem = o.mem or BUDGETS[o.kind]
    folders(state)
    inside = os.environ.get('HEAVY_JOB')
    if inside and os.path.exists(os.path.join(state, 'jobs', inside + '.json')):   # a part of a job uses the job's slot
        os.execvp(command[0], command)
    if not 0 < o.mem * GB <= limits.together:
        a.error(f'--mem must be above 0 and at most {limits.together / GB:.1f}')
    me = proc(os.getpid())
    name = f'{me.pid}-{me.start}'
    request, job, end, warning = (os.path.join(state, d, name + '.json') for d in ('requests', 'jobs', 'ends', 'warnings'))
    put(request, dict(pid=me.pid, start=me.start, name=o.name, kind=o.kind, mem=int(o.mem * GB), hours=o.hours, priority=o.priority, asked=time.time(),
                      decompiler=o.kind == 'decompiler' or is_decompiler(command) or is_decompiler(' '.join(command).split()), directory=os.getcwd()))
    until = time.time() + o.wait
    child = None

    def pass_on(number, _):
        if child:
            child.send_signal(number)
        else:
            if os.path.exists(request):
                os.remove(request)
            raise SystemExit(128 + number)
    for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        signal.signal(number, pass_on)
    while not os.path.exists(job):
        dead = not guard_lives(state)
        if dead or time.time() > until:
            now = status(state)
            try:
                os.remove(request)
            except FileNotFoundError:   # granted in this moment
                if not dead:
                    time.sleep(0.05)
                    continue
                if os.path.exists(job):
                    break
            print('heavy: not started, ' + ('the guard does not run (heavy install)' if dead else 'no slot is free:\n' + now), file=sys.stderr)
            return BUSY
        time.sleep(0.1)
    try:
        # In a process group of its own: what it leaves running can be told from it even when nobody saw it start.
        child = subprocess.Popen(command, env=dict(os.environ, HEAVY_JOB=name), preexec_fn=os.setpgrp)
        put(os.path.join(state, 'groups', name + '.json'), child.pid)
    except OSError as e:
        print(f'heavy: {e}', file=sys.stderr)
        return 127
    without = 0
    while True:
        try:
            code = child.wait(1)
            break
        except subprocess.TimeoutExpired:
            try:
                with open(warning) as f:
                    print(f'heavy: warning for "{o.name}": {json.load(f)}', file=sys.stderr, flush=True)
                os.remove(warning)
            except (OSError, ValueError):
                pass
            without = 0 if guard_lives(state) else without + 1
            if without == 30:   # launchd starts a new one within seconds; nothing heavy runs unwatched
                print('heavy: the guard has gone, the job is ended', file=sys.stderr)
                child.terminate()
    if os.path.exists(end):
        with open(end) as f:
            print(f'heavy: the guard ended "{o.name}": {json.load(f)["reason"]}. Files it was writing may be damaged.', file=sys.stderr)
        os.remove(end)
        return ENDED
    return code if code >= 0 else 128 - code


def status(state=STATE):
    now, mem = time.time(), memory()
    out = [f'guard {"runs" if guard_lives(state) else "DOES NOT RUN"}, {mem.free} % of the memory free, pressure {({1: "normal", 2: "warning", 4: "critical"}).get(mem.pressure, mem.pressure)}, {mem.swap / GB:.1f} GB in swap']
    for i, j in read_all(os.path.join(state, 'jobs')).items():
        out.append(f'  runs   {j["name"]}: {j["mem"] / GB:.1f} GB budget, {now - j["granted"]:.0f} s, process {j["pid"]}, {j["directory"]}')
    for i, r in sorted(read_all(os.path.join(state, 'requests')).items(), key=lambda x: (not x[1]['priority'], x[1]['asked'])):
        why = ''
        try:
            with open(os.path.join(state, 'waiting.json')) as f:
                w = json.load(f)
                why = f' ({w["why"]})' if w['id'] == i else ''
        except (OSError, ValueError):
            pass
        out.append(f'  waits  {r["name"]}: {r["mem"] / GB:.1f} GB, {now - r["asked"]:.0f} s{why}')
    return '\n'.join(out)


def install():
    """Puts this version in the one place all sessions use and starts the guard from there."""
    folders(STATE)
    here = os.path.join(STATE, 'heavy.py')
    if os.path.realpath(__file__) != os.path.realpath(here):
        shutil.copyfile(__file__, here + '.new')
        os.replace(here + '.new', here)
    command = os.path.expanduser('~/.local/bin/heavy')
    with open(command + '.new', 'w') as f:
        f.write(f'#!/bin/sh\nexec /usr/bin/python3 -I "{here}" "$@"\n')
    os.chmod(command + '.new', 0o755)
    os.replace(command + '.new', command)
    plist = os.path.expanduser(f'~/Library/LaunchAgents/{LABEL}.plist')
    import plistlib
    with open(plist, 'wb') as f:
        plistlib.dump({'Label': LABEL, 'ProgramArguments': ['/usr/bin/python3', '-I', here, 'guard'], 'RunAtLoad': True, 'KeepAlive': True,
                       'ThrottleInterval': 2, 'ProcessType': 'Interactive', 'StandardErrorPath': os.path.join(STATE, 'guard.err')}, f)
    domain = f'gui/{os.getuid()}'
    subprocess.run(['launchctl', 'bootout', f'{domain}/{LABEL}'], stderr=subprocess.DEVNULL)
    time.sleep(1)
    subprocess.run(['launchctl', 'bootstrap', domain, plist], check=True)
    time.sleep(2)
    print(status())


def main(words):
    if words[:1] == ['run']:
        return run(words[1:])
    if words == ['guard']:
        return Guard().loop()
    if words == ['install']:
        return install()
    if words[:1] == ['log']:
        with open(os.path.join(STATE, 'log.txt')) as f:
            print(''.join(f.readlines()[-int(words[1] if len(words) > 1 else 20):]), end='')
        return 0
    if words == ['status']:
        print(status())
        return 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
