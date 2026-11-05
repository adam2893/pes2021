# usage: keysort20.py <run20.log> -> per SortByValueDesc call: replay the exchange sort from the logged keys, compare with SVRET
import re, sys
L = open(sys.argv[1]).read().splitlines()
D = re.compile(r'^[0-9a-f]{8}`[0-9a-f]{8}  ')
def dump(j):
    while j < len(L) and not D.match(L[j]) and not re.match(r'^(DP|SV|SVRET|K) ', L[j]): j += 1
    out = []
    while j < len(L) and D.match(L[j]): out += [int(w, 16) for w in L[j].split()[1:]]; j += 1
    return out
calls, cur, last_dp = [], None, None
for i, s in enumerate(L):
    if s.startswith('DP '): last_dp = (s, dump(i+1))
    elif s.startswith('SV '): cur = {'keys': [], 'dp': last_dp}; calls.append(cur); last_dp = None
    elif s.startswith('K ') and cur is not None: cur['keys'].append(int(s.split()[1]))
    elif s.startswith('SVRET'): cur['out'] = dump(i+1)
ok = 0
for c in calls:
    lst = c['dp'][1] if c['dp'] else None
    if lst is None: print('no DP (other caller), n', len(c['out'])); continue
    a, k = list(lst), list(c['keys'])
    assert len(k) == len(a), (len(k), len(a))
    for x in range(len(a)):
        for y in range(x+1, len(a)):
            if k[x] < k[y]: a[x], a[y] = a[y], a[x]; k[x], k[y] = k[y], k[x]
    good = a == c['out']; ok += good
    print(c['dp'][0], 'ok' if good else 'MISMATCH', 'keys', min(c['keys']), max(c['keys']))
print(ok, 'of', sum(1 for c in calls if c['dp']))
# cross-check: run-20 key per team applied to run-19 DrawPots inputs (argv[2]) must give run-19 pot inputs
if len(sys.argv) > 2:
    key = {}
    for c in calls:
        if c['dp']:
            for t, v in zip(c['dp'][1], c['keys']):
                assert key.get(t, v) == v, hex(t); key[t] = v
    L = open(sys.argv[2]).read().splitlines()
    dps = [dump(i+1) for i, s in enumerate(L) if s.startswith('DP ')]
    def dump2(j):
        while not D.match(L[j]): j += 1
        out = []
        while D.match(L[j]): out += [int(w, 16) for w in L[j].split()[1:]]; j += 1
        return out
    pots = [dump2(i+1) for i, s in enumerate(L) if s.startswith('SH ') and 'ret=000000014155deea' in s]
    k0 = ok = miss = 0
    for lst in dps:
        m = (len(lst)+3)//4; s = [t for p in pots[k0:k0+m] for t in p]; k0 += m
        miss += sum(t not in key for t in lst)
        a, k = list(lst), [key.get(t, -1) for t in lst]
        for x in range(len(a)):
            for y in range(x+1, len(a)):
                if k[x] < k[y]: a[x], a[y] = a[y], a[x]; k[x], k[y] = k[y], k[x]
        ok += a == s
    print('run-19 with run-20 keys:', ok, 'of', len(dps), 'teams without a key', miss)
