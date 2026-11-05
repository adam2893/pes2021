# usage: contdraw24.py <capture.txt> <drawprobe.log> <rank.bin> <edit.bin>
# Offline model of the ML continental drawers reached from Competition_Season_DrawByRegulation
# 0x14155A600 for regs 8, 9 and 15. Replays each KOIN list from the xorshift state S0 the probe
# logged at entry (DR <n> reg=<r>) and compares KOOUT and the state S1 at return.
#   reg 8:  FUN_14158e610 (shuffle, bucket by association, deal round robin), groups = +0x307 & 0x3f
#   reg 15: FUN_14155c250 splits the list in halves and runs FUN_14158e610 on each,
#           groups = (+0x307 >> 1) & 0x1f
#   reg 9:  FUN_14155cf60 -> FUN_141596ff0 (pots, association-constrained placement, group shuffle)
import re, struct, sys

INVALID = 0xFFFFFFFF  # shortcut: Team_InvalidHandle compared by value, real compare is id+index fields
# FUN_1414cdbe0: league key (reg +0x30C >> 7 & 0x3F) -> country code, 0xFFFF when absent
LEAGUE_COUNTRY = {2: 0xCC, 4: 0xEC, 5: 0xD7, 6: 0xE4, 3: 0xD0, 7: 0xE0, 8: 0xC5, 9: 0xE6, 10: 0xEE,
                  0x1B: 0xBE, 0xF: 0xE8, 0xE: 0xE2, 0xC: 0xCB, 0xB: 0xE3, 0xD: 0xED, 0x10: 0x92,
                  0x11: 0x90, 0x12: 0x93, 0x14: 0x7C, 0x13: 0x94, 0x15: 7, 0x1C: 0x24, 0x16: 0xFFFE,
                  0x17: 0xFFFD, 0x18: 0xFFFC}


class Rng:  # Random_Xorshift128_Discard 0x141587690 (returns the new state word in EAX)
    def __init__(self, s):
        self.s = list(s)

    def next(self):
        s0, s1, s2, s3 = self.s
        t = (s0 ^ (s0 << 11)) & 0xFFFFFFFF
        n = (s3 ^ (s3 >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF
        self.s = [s1, s2, s3, n]
        return n

    def shuffle(self, a):  # MSVC std::shuffle with _Rng_from_urng (32-bit draws, mask 0xFFFFFFFF)
        for k in range(1, len(a)):
            i = k + 1
            while True:
                r = self.next()
                if not (0xFFFFFFFF // i <= r // i and 0xFFFFFFFF % i != i - 1):
                    break
            j = r % i
            a[k], a[j] = a[j], a[k]
        return a


class Data:
    def __init__(self, rank_path, edit_path):
        rb, self.ed = open(rank_path, 'rb').read(), open(edit_path, 'rb').read()
        n = struct.unpack_from('<I', rb, 0x2EE0)[0]
        self.rank = {struct.unpack_from('<I', rb, i * 16)[0]: struct.unpack_from('<I', rb, i * 16 + 4)[0] for i in range(n)}
        self.regs, self.leagues = {}, []  # leagues: FUN_1414ccd10 order -> (league key, team handles)
        for i in range(300):  # shortcut: edit dump ends before the reg count at +0xD0BCF4; stop at id 0
            o = 0xC12E9C + i * 0x314
            rid = struct.unpack_from('<h', self.ed, o)[0]
            if rid in (0, -1):
                break
            self.regs[rid] = o
            typ = struct.unpack_from('<I', self.ed, o + 0x308)[0] >> 23 & 0x3F
            if typ < 16 and (0xF9C2 >> (typ & 0x1F)) & 1:
                cnt = struct.unpack_from('<H', self.ed, o + 0x30A)[0] & 0x7F
                key = struct.unpack_from('<I', self.ed, o + 0x30C)[0] >> 7 & 0x3F  # FUN_1415415f0
                self.leagues.append((key, set(struct.unpack_from('<%dI' % cnt, self.ed, o + 0x170))))

    def groups_byte(self, rid):
        return self.ed[self.regs[rid] + 0x307]

    def assoc(self, h):  # FUN_141558b00 in ML kinds 8..10: country of the first league holding h
        own = struct.unpack_from('<H', self.ed, 0xADF4BC + (h & 0x3FFF) * 0x690 + 0x418)[0]
        for key, hs in self.leagues:
            if h in hs:
                c = LEAGUE_COUNTRY.get(key, 0xFFFF)
                return own if c == 0xFFFF else c
        return own

    def club_sort(self, lst):  # Competition_TeamList_SortByClubRank: exchange sort, strict <
        r = lambda h: self.rank.get(h, 0xFFFFFFFF)
        lst = list(lst)
        for i in range(len(lst)):
            for j in range(i + 1, len(lst)):
                if r(lst[j]) < r(lst[i]):
                    lst[i], lst[j] = lst[j], lst[i]
        return lst


def buckets(items, key):  # first-appearance association buckets (FUN_14158e220 / 596ff0 loop)
    out = []
    for it in items:
        k = key(it)
        for b in out:
            if b[0] == k:
                b[1].append(it)
                break
        else:
            out.append((k, [it]))
    return [it for _, b in out for it in b]


def draw_simple(d, rng, teams, ngroups):  # FUN_14158e610
    flat = buckets(rng.shuffle(list(teams)), d.assoc)
    groups = [[] for _ in range(ngroups)]
    for i, h in enumerate(flat):
        groups[i % ngroups].append(h)
    return [h for g in groups for h in g]


def draw_reg15(d, rng, teams):  # FUN_14155c250
    n, g = len(teams), d.groups_byte(15) >> 1 & 0x1F
    return draw_simple(d, rng, teams[:n // 2], g) + draw_simple(d, rng, teams[n // 2:], g)


def draw_pots(d, rng, teams, ngroups, reg8_teams, levels=2):  # FUN_141596ff0, levels = drawer+8
    # vtable slot 0x10 FUN_1415969d0: teams not in reg 8 first, then reg 8 teams, each by club rank
    lst = d.club_sort([h for h in teams if h not in reg8_teams]) + d.club_sort([h for h in teams if h in reg8_teams])
    ents = [(h, d.assoc(h), i // ngroups) for i, h in enumerate(lst)]  # 12-byte entry: handle, assoc, pot
    npots = (len(lst) + ngroups - 1) // ngroups
    G = [[None] * npots for _ in range(ngroups)]  # None = Team_InvalidHandle slot

    def clash(g, pot, a):  # teams in group g, other pots, with association a
        return sum(1 for p, e in enumerate(G[g]) if p != pot and e is not None and d.assoc(e[0]) == a)

    for e in buckets(ents, lambda e: e[1]):
        h, a, pot = e
        placed = False
        for lv in range(1, levels + 1):
            for g in range(ngroups):  # pass A: free slot, fewer than lv same-association teams
                if G[g][pot] is None and clash(g, pot, a) < lv:
                    G[g][pot], placed = e, True
                    break
            if placed:
                break
            for g in range(ngroups):  # pass B: displace the pot occupant of g into a free group h
                if clash(g, pot, a) >= lv:
                    continue
                occ = G[g][pot]
                oa = occ[1] if occ else None
                for k in range(ngroups):
                    if G[k][pot] is None and clash(k, pot, oa) < lv:
                        G[k][pot], G[g][pot], placed = occ, e, True
                        break
                if placed:
                    break
            if placed:
                break
        if not placed:  # fallback: first free slot
            for g in range(ngroups):
                if G[g][pot] is None:
                    G[g][pot] = e
                    break
    order = rng.shuffle(list(range(ngroups)))
    return [G[g][p][0] if G[g][p] else INVALID for g in order for p in range(npots)]


def parse(cap, log):
    ko = {}
    for line in open(cap):
        f = line.split()
        if f and f[0] in ('KOIN', 'KOOUT'):
            ko[(f[0], int(f[1]))] = [int(x, 16) for x in f[2:]]
    states, cur = {}, None
    for line in open(log, errors='replace'):
        m = re.match(r'(DR|DRRET) \d+ reg=(\d+) ', line)
        if m:
            cur = (m.group(1), int(m.group(2)))
            continue
        m = re.match(r'S([01]) ((?:[0-9a-f]{8} ?){4})', line)
        if m and cur:
            states.setdefault(cur[1], {})[m.group(1)] = [int(x, 16) for x in m.group(2).split()]
            cur = None
    return ko, states


def main():
    cap, log, rank, edit = sys.argv[1:5]
    d = Data(rank, edit)
    ko, st = parse(cap, log)
    ok = True
    for reg in (8, 15, 9):
        if ('KOIN', reg) not in ko or reg not in st:
            print('reg %d: not captured' % reg)
            continue
        rng, kin = Rng(st[reg]['0']), ko[('KOIN', reg)]
        if reg == 8:
            out = draw_simple(d, rng, kin, d.groups_byte(8) & 0x3F)
        elif reg == 15:
            out = draw_reg15(d, rng, kin)
        else:
            out = draw_pots(d, rng, kin, d.groups_byte(9) & 0x3F, set(ko.get(('KOIN', 8), [])))
        good = out == ko[('KOOUT', reg)] and rng.s == st[reg]['1']
        ok &= good
        print('reg %d: %s (list %s, state %s)' % (reg, 'match' if good else 'MISMATCH',
              out == ko[('KOOUT', reg)], rng.s == st[reg]['1']))
        if not good:
            print('  model ', ' '.join('%08x' % h for h in out))
            print('  actual', ' '.join('%08x' % h for h in ko[('KOOUT', reg)]))
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
