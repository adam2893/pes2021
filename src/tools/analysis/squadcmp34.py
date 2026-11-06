# usage: squadcmp34.py <run34.log> <run33.log> <edit33.bin>
# Compares the squad lists the game passes to MatchSim_SideEventsA (probe 34) with the model XI (events33.squad)
# on probe 34's own state chain; rosters and formations from edit33.bin (same save, same day).
import re, struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from day33 import parse
argv = sys.argv
sys.argv = ['x', argv[2], argv[3]]
src = open(__file__.rsplit('/', 1)[0] + '/events33.py').read().split('\nms = parse')[0]
exec(src)


def lists34(path):
    out, cur, lines = [], None, open(path, errors='replace').read().splitlines()
    i = 0
    while i < len(lines):
        l = lines[i]
        if l.startswith('M '):
            cur = {'sq': [], 'ev': []}
            out.append(cur)
        elif l.startswith('S ') and cur is not None and 's' not in cur:
            cur['s'] = [int(x, 16) for x in l.split()[1:5]]
        elif (l.startswith('SQ ') or l.startswith('EV ')) and cur is not None:
            n = int(re.search(r'n=(\d+)', l).group(1))
            words = []
            j = i + 1
            while len(words) < 3 * n and j < len(lines) and '`' in lines[j].split(' ')[0]:
                words += [int(x, 16) for x in lines[j].split()[1:]]
                j += 1
            ents = [((words[3 * k + 1] << 32) | (words[3 * k] & 0xFFFF), words[3 * k + 2] & 0xFF) for k in range(n)]
            if l.startswith('SQ '):
                cur['sq'].append((int(re.search(r'side=(\d+)', l).group(1)), ents))
            else:
                cur['ev'].append((int(re.search(r'flag=(\d+)', l).group(1)), ents))
            i = j - 1
        i += 1
    return out


L34 = lists34(argv[1])
ms = parse(argv[1])  # probe 34's own draw log (B lines); rosters from the probe 33 dump of the same save and day
by_state = {tuple(m['s']): m for m in ms if 's' in m}
same = diff = 0
shown = 0
for x in L34:
    m = by_state.get(tuple(x.get('s', [])))
    if not m or len(x['sq']) != 2:
        continue
    s, vals = m['s'], []
    for b, r in m['draws']:
        s = step(s)
        vals.append((b, r, s[3] % b if b else s[3]))
    home, away = struct.unpack_from('<II', m['rec'], 0x14)
    sq = [(b, r, v) for b, r, v in vals if r in (0x141332397, 0x1413324DA, 0x141332503, 0x141332527, 0x14133254C)]
    k5 = [i for i, (b, r, v) in enumerate(sq) if r == 0x1413324DA]
    parts = [(home, sq[:k5[0]], sq[k5[0]:k5[0] + 4]), (away, sq[k5[0] + 4:k5[1]], sq[k5[1]:k5[1] + 4])]
    for side, ents in x['sq']:
        h, b0, sb = parts[side]
        model = squad(h, [v for b, r, v in b0], [v for b, r, v in sb])
        game = [r for r, _ in ents]
        if sorted(model) == sorted(game):
            same += 1
        else:
            diff += 1
            if shown < 4:
                shown += 1
                st = xi(h)
                print('side', side, 'team %08x' % h, 'game-only', [hex(r & 0xFFFF) for r in game if r not in model],
                      'model-only', [hex(r & 0xFFFF) for r in model if r not in game],
                      'starters missing from game', [hex(r & 0xFFFF) for r in st if r not in game],
                      'game n', len(game), 'subs', [v for b, r, v in sb])
print('squad lists equal (as sets): %d, different: %d' % (same, diff))
