# usage: groupdraw27.py <capture.txt> <rank.bin> <edit.bin> [reg=holder,champ,champ,...]
# Offline model of the ML continental group draw FUN_14155cd30 (setup FUN_14159b460, draw
# FUN_14159af70, writer FUN_14159ccd0). Replays every DRAW in the capture from the xorshift state at
# its first Random_Percent99 draw and compares OUT and the per-draw generator states.
# Reg 3 pot 1 = reg 7 holder then league champions (setup reads live standings we do not have), so
# they are passed as "3=<holder>,<champion>,..." handles in hex; champions are re-ordered by the
# fixed country list of FUN_1414cebc0.
import struct, sys

INVALID = 0xFFFFFFFF  # shortcut: Team_InvalidHandle compared by value, real compare is id+index fields
COUNTRY_ORDER = [0xEC, 0xCC, 0xD2, 0xD7, 0xE4, 0xD0, 0xE6, 0xEF, 0xE0, 0xC5, 0xEE, 0xBE, 0xD3, 0xCA]  # FUN_1414cebc0


class Rng:  # Random_Xorshift128_Below 0x1415872f0 via Random_Percent99 0x141545630
    def __init__(self, s):
        self.s, self.log = list(s), []

    def pct(self):
        self.log.append(tuple(self.s))
        s0, s1, s2, s3 = self.s
        t = (s0 ^ (s0 << 11)) & 0xFFFFFFFF
        n = (s3 ^ (s3 >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF
        self.s = [s1, s2, s3, n]
        return n % 99


class Data:
    def __init__(self, rank_path, edit_path):
        rb, self.ed = open(rank_path, 'rb').read(), open(edit_path, 'rb').read()
        n = struct.unpack_from('<I', rb, 0x2EE0)[0]
        self.rank = {struct.unpack_from('<I', rb, i * 16)[0]: struct.unpack_from('<I', rb, i * 16 + 4)[0] for i in range(n)}
        self.leagues = []  # FUN_1414ccd10: league-type regs in table order -> (key, team handles)
        for i in range(300):  # shortcut: edit dump ends before the reg count at +0xD0BCF4; stop at id 0
            o = 0xC12E9C + i * 0x314
            rid = struct.unpack_from('<h', self.ed, o)[0]
            if rid in (0, -1):
                break
            typ = struct.unpack_from('<I', self.ed, o + 0x308)[0] >> 23 & 0x3F
            if typ < 16 and (0xF9C2 >> (typ & 0x1F)) & 1:
                cnt = struct.unpack_from('<H', self.ed, o + 0x30A)[0] & 0x7F
                k7c = struct.unpack_from('<h', self.ed, o + 0x7C)[0]
                hs = set(struct.unpack_from('<%dI' % cnt, self.ed, o + 0x170))
                self.leagues.append((k7c if k7c != -1 else rid, hs))

    def country(self, h):  # team record +0x418 via FUN_1414bb580
        return struct.unpack_from('<H', self.ed, 0xADF4BC + (h & 0x3FFF) * 0x690 + 0x418)[0]

    def key(self, h):  # (country +0xc, league +0xe) of the 16-byte draw entry, setup 0x14159c5e0..c76e
        for lk, hs in self.leagues:
            if h in hs:
                return (-1, lk)
        return (self.country(h), -1)


def same_assoc(a, b):  # compare used by setup grouping and FUN_141599ac0
    if a == (-1, -1) or b == (-1, -1):
        return False
    return a[0] == b[0] if a[1] == -1 else a[1] == b[1]


class Drawer:
    def __init__(self, d, reg, teams, ngroups, rng, priority=()):
        self.d, self.rng = d, rng
        r = lambda h: d.rank.get(h, 0xFFFFFFFF)
        lst = list(teams)  # Competition_TeamList_SortByClubRank: exchange sort, strict <
        for i in range(len(lst)):
            for j in range(i + 1, len(lst)):
                if r(lst[j]) < r(lst[i]):
                    lst[i], lst[j] = lst[j], lst[i]
        if reg == 3:  # priority teams (reg 7 holder, champions) first, rest keep rank order
            pri = [h for h in priority if h in lst]
            lst = pri + [h for h in lst if h not in pri]
        self.assoc = []  # drawer+0x48: [key, [entries]] ; entry = [handle, pot, half, key]
        for i, h in enumerate(lst):
            e = [h, i // ngroups, 2, d.key(h)]
            for a in self.assoc:
                if same_assoc(a[0], e[3]):
                    a[1].append(e)
                    break
            else:
                self.assoc.append([e[3], [e]])
        A = self.assoc  # exchange sort by size desc, ties swap when Percent99 % 3 == 0
        for i in range(len(A)):
            for j in range(i + 1, len(A)):
                if len(A[i][1]) < len(A[j][1]) or (len(A[i][1]) == len(A[j][1]) and rng.pct() % 3 == 0):
                    A[i], A[j] = A[j], A[i]
        empty = lambda: [[INVALID, 4, 2, (-1, -1)] for _ in range(4)]
        self.half = [[empty() for _ in range(ngroups // 2)] for _ in range(2)]

    def conflict(self, e, h, g):  # FUN_141599ac0
        grp = self.half[h]
        if g >= len(grp):
            return False
        return any(s != e[1] and same_assoc(grp[g][s][3], e[3]) for s in range(4))

    def free_at(self, h, pot):
        return sum(1 for g in self.half[h] if g[pot][0] == INVALID)

    def c10(self, pot):  # FUN_141599c10
        c = [sum((pot != 4 and g[pot][0] == INVALID) + sum(s[0] == INVALID for s in g) for g in self.half[h]) for h in (0, 1)]
        return (2 - (c[0] < c[1])) if c[0] <= c[1] else 0

    def split(self, ents):  # FUN_14159a0d0: order members, assign halves
        tr = [[e, self.free_at(0, e[1]), self.free_at(1, e[1])] for e in ents]
        for i in range(len(tr)):
            mi = min(tr[i][1], tr[i][2])  # stale min of slot i, as in the binary
            for j in range(i + 1, len(tr)):
                mj = min(tr[j][1], tr[j][2])
                if mj < mi or (mj == mi and self.rng.pct() % 3 == 0):
                    tr[i], tr[j] = tr[j], tr[i]
        n = len(ents)
        q0 = q1 = n // 2
        if n & 1:
            if self.c10(ents[0][1] if n == 1 else 4) == 1:
                q1 += 1
            else:
                q0 += 1
        c0 = c1 = 0
        for e, a, b in tr:
            if c0 < q0:
                side = (1 if a <= b else 0) if c1 < q1 else 0
            else:
                if c1 >= q1:
                    raise RuntimeError('split quota')
                side = 1
            e[2] = side
            c0 += side == 0
            c1 += side == 1
        return [t[0] for t in tr]

    def put(self, e, h, g):
        self.half[h][g][e[1]] = list(e)

    def swap_half(self, e):  # FUN_141598980: take the half of the first unplaced teammate in the other half
        placed = {s[0] for hh in self.half for g in hh for s in g}
        ents = next(a[1] for a in self.assoc if same_assoc(a[0], e[3]))  # FUN_141599e70
        for u in ents:
            if u[0] in placed or u[2] == e[2]:
                continue
            e[2] = u[2]  # only a copy of the teammate gets e's old half; the real teammate keeps its half
            for g in self.half[e[2]]:
                if g[e[1]][0] == INVALID:  # first free slot at this pot, no association check
                    g[e[1]] = list(e)
                    return True
            e[2] = 1 - e[2]
            return False
        return False

    def can_move(self, x):  # FUN_1415988b0: x's half holds at least as many of its association as the other
        if x[0] == INVALID:
            return True
        ents = next(a[1] for a in self.assoc if same_assoc(a[0], x[3]))
        n = [sum(u[2] == h for u in ents) for h in (0, 1)]
        return (x[2] == 0 and n[1] <= n[0]) or (x[2] == 1 and n[0] <= n[1])

    def bump(self, e):  # FUN_141599430: free a non-conflicting own-half group by moving its occupant
        h, o, pot = e[2], 1 - e[2], e[1]
        own, oth = self.half[h], self.half[o]
        for gi in range(len(own)):
            if self.conflict(e, h, gi):
                continue
            x = own[gi][pot]
            done = x[0] == INVALID
            if not done:
                for k in range(len(own)):
                    if own[k][pot][0] == INVALID and not self.conflict(x, h, k):
                        own[k][pot] = list(x)
                        done = True
                        break
            if not done and (x[0] == INVALID or self.can_move(x)):
                for k in range(len(oth)):
                    if oth[k][pot][0] == INVALID and not self.conflict(x, o, k):
                        x[2] = o  # only the slot copy changes half
                        oth[k][pot] = list(x)
                        done = True
                        break
            if done:
                own[gi][pot] = list(e)
                return True
        return False

    def place(self, e):  # FUN_14159af70 inner body
        h, o, pot = e[2], 1 - e[2], e[1]
        for g in range(len(self.half[h])):
            if self.half[h][g][pot][0] == INVALID and not self.conflict(e, h, g):
                return self.put(e, h, g)
        for g in range(len(self.half[o])):
            if self.half[o][g][pot][0] == INVALID and not self.conflict(e, o, g) and self.swap_half(e):
                return
        if self.bump(e):
            return
        raise NotImplementedError('fallback FUN_141598fc0/599f10 reached for %08x' % e[0])

    def run(self):
        for a in self.assoc:
            a[1] = self.split(a[1])
            for e in a[1]:
                self.place(e)
        out = []  # FUN_14159ccd0: each half's groups in random order, half 0 first
        for h in (0, 1):
            idx = list(range(len(self.half[h])))
            while idx:
                k = self.rng.pct() % 100 % len(idx)
                g = idx[k]
                idx[k] = idx[-1]
                idx.pop()
                out += [s[0] for s in self.half[h][g]]
        return out


def parse(path):
    draws, d = [], None
    for l in open(path):
        t = l.split()
        if not t or t[0].startswith('#'):
            continue
        if t[0] == 'DRAW':
            d = {'reg': int(t[1]), 'X': []}
            draws.append(d)
        elif t[0] == 'IN':
            d['IN'] = [int(x, 16) for x in t[1:]]
        elif t[0] == 'OUT':
            d['OUT'] = [int(x, 16) for x in t[2:]]
        elif t[0] == 'X':
            d['X'].append((t[2], tuple(int(x, 16) for x in t[3:7])))
    return draws


def ngroups_of(d, reg):
    for i in range(300):
        o = 0xC12E9C + i * 0x314
        if struct.unpack_from('<h', d.ed, o)[0] == reg:
            return d.ed[o + 0x307] & 0x3F
    raise KeyError(reg)


def main():
    cap, data = parse(sys.argv[1]), Data(sys.argv[2], sys.argv[3])
    pri = {}
    for a in sys.argv[4:]:
        reg, hs = a.split('=')
        hs = [int(x, 16) for x in hs.split(',')]
        champs = sorted(hs[1:], key=lambda h: COUNTRY_ORDER.index(data.country(h)))
        pri[int(reg)] = [hs[0]] + champs
    ok_all = True
    for dr in cap:
        px = [s for c, s in dr['X'] if c.endswith('41545682')]
        rng = Rng(px[0])
        dw = Drawer(data, dr['reg'], dr['IN'], ngroups_of(data, dr['reg']), rng, pri.get(dr['reg'], ()))
        try:
            out = dw.run()
        except Exception as ex:
            out = None
            print('reg', dr['reg'], 'model stopped:', ex)
        st = [i for i, (a, b) in enumerate(zip(rng.log, px)) if a != b]
        ok = out == dr['OUT'] and len(rng.log) == len(px) and not st
        ok_all &= ok
        print('reg %d: draws model %d capture %d, first state mismatch %s, OUT %s' % (
            dr['reg'], len(rng.log), len(px), st[0] if st else None, 'match' if out == dr['OUT'] else 'MISMATCH'))
        if out and out != dr['OUT']:
            for g in range(0, len(out), 4):
                print('  %s model %s  capture %s' % (chr(65 + g // 4), ' '.join('%08x' % h for h in out[g:g + 4]),
                                                     ' '.join('%08x' % h for h in dr['OUT'][g:g + 4])))
    print('ALL MATCH' if ok_all else 'NOT MATCHED')
    return 0 if ok_all else 1


if __name__ == '__main__':
    sys.exit(main())
