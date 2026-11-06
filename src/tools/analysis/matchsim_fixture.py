# usage: matchsim_fixture.py <run32.log> <out.txt>
# Writes the CPU-match outcome/score fixture: per simulated match the xorshift state at MatchSim_DrawOutcome entry,
# home and away handles (match record +0x14, +0x18), the two logged ratings, k (or - for draws) and the goals.
import re, sys
ev, cur, rows = [], None, []
lines = open(sys.argv[1], errors='replace').read().splitlines()
for i, line in enumerate(lines):
    if line.startswith('OUT '):
        cur = {'m': line.split('m=')[1].strip(), 'r': [], 'rec': b''}
        ev.append(cur)
        for j in range(i + 2, i + 6):
            w = lines[j].split('  ')
            cur['rec'] += bytes.fromhex(w[1].replace('-', ' ').replace(' ', ''))
    elif line.startswith('S ') and cur is not None and 's' not in cur:
        cur['s'] = line.split()[1:5]
    elif line.startswith('RATING') and cur is not None:
        cur['r'].append(int(line.split('v=')[1]))
    elif line.startswith('K ') and cur is not None:
        cur['k'] = int(line.split()[1])
    elif line.startswith('PREV '):
        ptr, g = line.split()[1], line.split('g=')[1].split()
        for e in reversed(ev):
            if e['m'] == ptr and 'g' not in e:
                e['g'] = g
                break
with open(sys.argv[2], 'w') as f:
    f.write('# CPU match outcome and score (probe 32, 2026-11-06): MATCH state(4) home away rating_home rating_away k goals_home goals_away.\n'
            '# k is - when the game drew (MatchSim_DrawScore returns before the formation bonus). Built by matchsim_fixture.py.\n')
    n = 0
    for e in ev:
        if 's' not in e or len(e['r']) != 2 or 'g' not in e:
            continue
        home = int.from_bytes(e['rec'][0x14:0x18], 'little')
        away = int.from_bytes(e['rec'][0x18:0x1C], 'little')
        f.write('MATCH %s %08x %08x %d %d %s %s %s\n' % (' '.join(e['s']), home, away, e['r'][0], e['r'][1],
                                                      e.get('k', '-'), e['g'][0], e['g'][1]))
        n += 1
print(n, 'matches')
