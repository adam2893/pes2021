# usage: fielddiff.py <Player_GetField .json> <dumpA> <dumpB> [...]  -> per Player_GetField id, between consecutive dumps:
# players changed and the commonest deltas. Uses fieldmap.py's case parser.
import collections, re, struct, sys, json
sys.argv_saved = sys.argv
c = json.load(open(sys.argv[1]))['decompiled']['c']
src = open(__file__.replace('fielddiff.py', 'fieldmap.py')).read()
ns = {}; exec(src[src.index('cases = {}'):src.index('def get(')], {'re': re, 'c': c}, ns); cases = ns['cases']
D = [open(p, 'rb').read() for p in sys.argv[2:]]
def get(E, p, f):
    t, o, sh, mk = f
    v = struct.unpack_from('<I', E, p + o)[0] if t == 'd' else struct.unpack_from('<H', E, p + o)[0] if t == 'H' else E[p + o]
    return (v >> sh) & mk
NP = 30001
for a, b in zip(D, D[1:]):
    print('---')
    live = [i for i in range(NP) if a[i * 0x17C:i * 0x17C + 8] != b'\0' * 8]
    for k in sorted(cases):
        ch = collections.Counter()
        for i in live:
            va, vb = get(a, i * 0x17C, cases[k]), get(b, i * 0x17C, cases[k])
            if va != vb: ch[vb - va] += 1
        if ch: print('%#04x changed %6d  %s' % (k, sum(ch.values()), ch.most_common(6)))
