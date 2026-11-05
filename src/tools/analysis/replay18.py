# usage: replay18.py <run18.log> -> replay every Random_ShuffleTeams call from its S0 with the ported algorithm, compare list and S1
import re, sys
L = open(sys.argv[1]).read().splitlines()
M = 0xffffffff
def below(s, n):
    t = (s[0] ^ (s[0] << 11)) & M; s[0], s[1], s[2] = s[1], s[2], s[3]
    s[3] = (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & M; return s[3] % n
def shuffle(p, s):
    p, out = list(p), []
    while p:
        k = below(s, len(p)); out.append(p[k]); p[k] = p[-1]; p.pop()
    return out
def dump(j):
    out = []
    while j < len(L) and re.match(r'^[0-9a-f]{8}`[0-9a-f]{8}  ', L[j]):
        out += [int(w, 16) for w in L[j].split()[1:]]; j += 1
    return out
calls, cur = [], None
for i, s in enumerate(L):
    if s.startswith('SH '): cur = {'h': s}; calls.append(cur); state = 'in'
    elif s.startswith('SHRET'): state = 'out'
    elif s.startswith('S0 ') and cur: cur['s0'] = [int(w, 16) for w in s.split()[1:]]
    elif s.startswith('S1 ') and cur: cur['s1'] = [int(w, 16) for w in s.split()[1:]]
    if cur and re.match(r'^[0-9a-f]{8}`', s) and not re.match(r'^[0-9a-f]{8}`', L[i-1]): cur[state] = dump(i)
ok = bad = 0; gaps = []
for k, c in enumerate(calls):
    s = list(c['s0']); got = shuffle(c['in'], s)
    good = got == c['out'] and s == c['s1']
    ok += good; bad += not good
    if not good: print('MISMATCH', c['h'])
    if k + 1 < len(calls):  # draws between this return and the next entry
        t, n = list(c['s1']), 0
        while t != calls[k+1]['s0'] and n < 10000: below(t, 1); n += 1
        gaps.append(n if n < 10000 else -1)
print('replayed', ok, 'of', ok + bad); print('draws between calls:', gaps)
