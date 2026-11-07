# usage: fieldmap.py <Player_GetField decompile .json> <Player.bin (WESYS)> <edit dump> [RE-INVENTORY.md]
# Players are paired through the team rosters. Parses every case of Player_GetField (0x1414C66C0) into (dword or byte, shift, mask), then matches each id against
# every Player.bin bit field in RE-INVENTORY 2.4 (value + add) over rostered players.
# Prints id, the extraction, and the best Player.bin field with its match rate.
import json, re, struct, sys, zlib
c = json.load(open(sys.argv[1]))['decompiled']['c']
P = zlib.decompress(open(sys.argv[2], 'rb').read()[16:]); E = open(sys.argv[3], 'rb').read()
inv = open(sys.argv[4] if len(sys.argv) > 4 else 'RE-INVENTORY.md').read()
recs = {}
for i in range(len(P) // 312):
    r = P[i * 312:(i + 1) * 312]; recs[struct.unpack_from('<I', r, 8)[0]] = int.from_bytes(r, 'little')
sec = inv[inv.index('### 2.4'):inv.index('### 2.5')]
fields = [(int(b), int(w), int(a or 0), n.strip()) for b, w, a, n in re.findall(r'(\d+) w(\d+)(?: \+(\d+))? ([A-Z][A-Za-z ]+?)(?=;|\.)', sec)]
m6 = re.search(r'six-bit \+40 abilities at (.*?);\s*287', sec, re.S).group(1)
fields += [(int(b), 6, 40, n.strip()) for b, n in re.findall(r'(\d+) ([A-Z][A-Za-z ]+?)(?=,|$)', m6)]
sk = sec[sec.index('1-bit skills'):]
fields += [(int(b), 1, 0, n.strip()) for b, n in re.findall(r'(\d+) ([A-Z][A-Za-z &()0-9,-]+?)(?=, \d|\.$|\.\n)', sk)]
cases = {}
for k, body in re.findall(r'case (0x[0-9a-f]+|\d+):\s*(.*?)return', c, re.S):
    k = int(k, 0); s = body.strip()
    m = re.search(r'param_1\[(\d+)\] >> (0x[0-9a-f]+|\d+)(?: & (0x[0-9a-f]+|\d+))?', s) or re.search(r'\*param_1 >> (0x[0-9a-f]+|\d+)()(?: & (0x[0-9a-f]+|\d+))?', s)
    if 'param_1[' in s or '*param_1 >>' in s:
        if m and m.re.pattern.startswith(r'param_1\['):
            w, sh, mk = int(m.group(1)), int(m.group(2), 0), m.group(3)
        elif m:
            w, sh, mk = 0, int(m.group(1), 0), m.group(3)
        else:
            m2 = re.search(r'param_1\[(\d+)\] & (0x[0-9a-f]+|\d+)', s)
            if not m2: continue
            w, sh, mk = int(m2.group(1)), 0, m2.group(2)
        mk = int(mk, 0) if mk else (0xFFFFFFFF >> sh)
        cases[k] = ('d', w * 4, sh, mk)
    else:
        m = re.search(r'\((?:longlong\))?param_1 \+ (0x[0-9a-f]+|\d+)\)(?: & (0x[0-9a-f]+|\d+))?', s)
        typ = 'H' if 'ushort' in s else 'B'
        if m: cases[k] = (typ, int(m.group(1), 0), 0, int(m.group(2), 0) if m.group(2) else (0xFFFF if typ == 'H' else 0xFF))
        elif '(byte)*param_1' in s: cases[k] = ('B', 0, 0, 0xFF)
def get(p, f):
    t, o, sh, mk = f
    v = struct.unpack_from('<I', E, p + o)[0] if t == 'd' else struct.unpack_from('<H', E, p + o)[0] if t == 'H' else E[p + o]
    return (v >> sh) & mk
# roster entries (team +0x14C, 8 bytes, count +0x426 & 0x7F): record index in the low 16 bits, player id in the high dword
pairs = {}
for t in range(750):
    o = 0xADF4BC + t * 0x690
    for j in range(E[o + 0x426] & 0x7F):
        lo, pid = struct.unpack_from('<II', E, o + 0x14C + 8 * j)
        if pid in recs: pairs[lo & 0xFFFF] = pid
ids = sorted(pairs)[:6000]; print('players matched by roster', len(ids))
for k in sorted(cases):
    vals = [get(i * 0x17C, cases[k]) for i in ids]
    best = (0, '')
    for b, w, a, n in fields:
        hit = sum(((recs[pairs[i]] >> b) & ((1 << w) - 1)) + a == v for i, v in zip(ids, vals))
        if hit > best[0]: best = (hit, '%s (bit %d w%d +%d)' % (n, b, w, a))
    print('%#04x %s %-34s %.3f' % (k, cases[k], best[1], best[0] / len(ids)), 'distinct', len(set(vals)))
