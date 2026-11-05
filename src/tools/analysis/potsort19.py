# usage: potsort19.py <run19.log> <rank19.bin> -> check: DrawPots unsorted input sorted by club rank == concatenated pot inputs
import re, struct, sys
L = open(sys.argv[1]).read().splitlines(); b = open(sys.argv[2], 'rb').read()
nclub = struct.unpack_from('<I', b, 0x2ee0)[0]
rank = {struct.unpack_from('<I', b, i*16)[0]: struct.unpack_from('<I', b, i*16+4)[0] for i in range(nclub)}
D = re.compile(r'^[0-9a-f]{8}`[0-9a-f]{8}  ')
def dump(j):
    while j < len(L) and not D.match(L[j]) and not L[j].startswith(('DP ', 'SH', 'FILL')): j += 1
    out = []
    while j < len(L) and D.match(L[j]): out += [int(w, 16) for w in L[j].split()[1:]]; j += 1
    return out
dps = [(int(re.search(r'reg=(\d+)', s)[1]), dump(i+1)) for i, s in enumerate(L) if s.startswith('DP ')]
pots = [dump(i+1) for i, s in enumerate(L) if s.startswith('SH ') and 'ret=000000014155deea' in s]
k = ok = 0
for reg, lst in dps:
    m = (len(lst) + 3) // 4; s = [t for p in pots[k:k+m] for t in p]; k += m
    a = list(lst); R = lambda t: rank.get(t, 0xffffffff)
    for x in range(len(a)):
        for y in range(x+1, len(a)):
            if R(a[y]) < R(a[x]): a[x], a[y] = a[y], a[x]
    ok += a == s
    print(reg, len(lst), 'ok' if a == s else 'MISMATCH', 'unranked', sum(t not in rank for t in lst))
print(ok, 'of', len(dps), 'pots used', k, 'of', len(pots))
reg, lst = dps[5]; m = (len(lst)+3)//4; k0 = sum((len(l)+3)//4 for _, l in dps[:5]); s = [t for p in pots[k0:k0+m] for t in p]
print('reg', reg)
print('entry ', [hex(t) for t in lst]); print('entry ranks', [rank.get(t) for t in lst])
print('potsIN', [hex(t) for t in s]); print('potsIN ranks', [rank.get(t) for t in s])
print('strength of potsIN', [struct.unpack_from('<H', b, next(i for i in range(nclub) if struct.unpack_from('<I', b, i*16)[0]==t)*16+8)[0] for t in s])
