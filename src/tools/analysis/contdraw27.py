# usage: contdraw27.py <probe log> <out capture>: continental draw capture (DR input, generator draws, GRP/KO output).
import re, sys
lines = open(sys.argv[1], errors='replace').read().splitlines()
out, cur, i = [], None, 0
def dump(i):
    v = []
    while i < len(lines) and re.match(r'^[0-9a-f]{8}`[0-9a-f]{8}  ', lines[i]):
        v += lines[i].split()[1:]; i += 1
    return v, i
while i < len(lines):
    l = lines[i]
    m = re.match(r'^DR \d+ reg=(\d+) n=(\d+)', l)
    if m and 3 <= int(m.group(1)) <= 16 and cur is None:
        cur = int(m.group(1)); out.append(f'DRAW {cur}')
        i += 1
        if lines[i].startswith('S0'): out.append('STATE ' + lines[i][3:]); i += 1
        v, i = dump(i); out.append('IN ' + ' '.join(v)); continue
    m = re.match(r'^X \d+ reg=\d+ b=(\d+) s=(\S+) (\S+) (\S+) (\S+) ret=(\S+)', l)
    if m and cur is not None:
        out.append(f'X {m.group(1)} {m.group(6)[-9:]} {m.group(2)} {m.group(3)} {m.group(4)} {m.group(5)}')
    m = re.match(r'^(GRP|KO) reg=(\d+) n=(\d+)', l)
    if m:
        i += 1
        if lines[i].startswith('S1'): out.append('STATE_AFTER ' + lines[i][3:]); i += 1
        v, i = dump(i); out.append(f'OUT {m.group(2)} ' + ' '.join(v)); cur = None; continue
    i += 1
open(sys.argv[2], 'w').write('# Continental draw capture: DRAW reg, STATE (xorshift before), IN list, X bound caller state-before-draw, STATE_AFTER, OUT reg list.\n' + '\n'.join(out) + '\n')
print(sum(1 for o in out if o.startswith('DRAW')), 'draws,', sum(1 for o in out if o.startswith('X ')), 'generator draws')
