"""Frozen ground truth for the Windows-RTTI -> PS4 vtable mapping (benchmark BR), built before the mapper.

usage: python3 -I src/tools/enrich/rtti_bench.py build <ps4_ref.sqlite> <ps4_work.sqlite> <rtti_vtables.tsv> <out_dir>
       python3 -I src/tools/enrich/rtti_bench.py verify <out_dir> <win_ref.sqlite> <PES2021.exe> <rtti_vtables.tsv>
       python3 -I src/tools/enrich/rtti_bench.py selftest

Positives (class `ctor-string`): a PS4 vtable V whose constructor text stores V at `*a1` and then passes a string
literal that equals, character for character, one RTTI class name form: the short name (`ExecListener`), the
qualified name (`match::ExecListener`) or the joined name (`MatchExecListener`: last namespace capitalised + short).
A string is attributed to the most recent vtable store before it in the same constructor (inlined base
constructors name the base, then the derived class). Kept only when the name form is unique among RTTI classes,
the string names one PS4 vtable, and that vtable gets one class. The mapper must not use string features when it
is scored on these rows (the truth is string-derived).
Negatives (class `win-only`): RTTI classes whose qualified name carries a Windows-platform marker (list WIN_ONLY);
no PS4 counterpart is expected, so abstention is the correct answer.
Output: bench_rtti_pos.tsv, bench_rtti_neg.tsv, bench_rtti.sha256 (the freeze record). Rows are never edited after
freezing; a rebuild that changes them is a new benchmark version.
"""
import collections, hashlib, json, os, re, sqlite3, sys, zlib

WIN_ONLY = ("D3D", "Dx11", "DX11", "Direct3D", "Steam", "Win32", "Windows", "XInput", "DInput", "DirectInput",
            "Xaudio", "XAudio", "Wasapi", "WASAPI", "Dxgi", "DXGI", "Gdi", "Wmi")

STORE = re.compile(r"\*\(_QWORD \*\)a1 = &?off_([0-9A-F]+);")
STRLIT = re.compile(r'"((?:[^"\\]|\\.){3,120})"')
GETTER = re.compile(r'^\s*return "([A-Za-z_][A-Za-z0-9_:]{5,120})";$', re.M)


def short_forms(cls):
    """Name forms of one RTTI class string from vtables.tsv; None for templates and unnamed scopes."""
    if cls.startswith("?$") or "?" in cls.split("@")[0]:
        return None
    if "::" in cls:
        parts = cls.split("::")
    elif "@" in cls:  # anonymous-namespace rows are kept mangled: Name@?A0x..@ns2@ns1
        bits = cls.split("@")
        parts = [b for b in reversed(bits[1:]) if b and not b.startswith("?")] + [bits[0]]
    else:
        parts = [cls]
    if not all(re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", p) for p in parts):
        return None
    short = parts[-1]
    forms = {short, "::".join(parts)}
    if len(parts) >= 2:
        ns = parts[-2]
        forms.add(ns[:1].upper() + ns[1:] + short)
    return forms


def attribute(code):
    """[(vtable, string)] in text order: each literal goes to the latest preceding vtable store."""
    out, cur = [], None
    for line in code.splitlines():
        m = STORE.search(line)
        if m:
            cur = int(m.group(1), 16)
        for s in STRLIT.findall(line):
            if cur is not None:
                out.append((cur, s))
    return out


def name_evidence(ref, work, tsv):
    """(rtti rows, [(ps4_vtable, ps4_slots, win_vtable, class, strings, evidence functions)]): PS4 vtables named by
    an exact, unique RTTI name form in their constructor or name getter. Shared by the benchmark and rtti_map."""
    r = sqlite3.connect(f"file:{ref}?mode=ro", uri=True)
    w = sqlite3.connect(f"file:{work}?mode=ro", uri=True)
    rtti = []
    for line in open(tsv):
        if line.startswith("#"):
            continue
        c = line.rstrip("\n").split("\t")
        rtti.append((int(c[0], 16), c[1], int(c[2]), int(c[3])))
    form_owner = collections.defaultdict(set)
    for va, cls, off, n in rtti:
        if off != 0:
            continue
        f = short_forms(cls)
        for x in f or ():
            if len(x) >= 6:
                form_owner[x].add((va, cls))
    ps4_vt = {a: n for a, n in w.execute("select addr, nslots from vtable")}
    ctors = set()
    for (cc,) in w.execute("select ctor_candidates from sfamily where ctor_candidates is not null"):
        ctors.update(int(x, 16) for x in json.loads(cc))
    ctors.update(f for (f, t) in r.execute("select func, target from dref") if t in ps4_vt)
    hits = collections.defaultdict(set)  # ps4 vtable -> {(win va, cls, string, evidence function)}
    by_string = collections.defaultdict(set)

    def code(ea):
        row = r.execute("select code from dec where ea=?", (ea,)).fetchone()
        return zlib.decompress(row[0]).decode() if row and row[0] else None

    def add(vt, s, ea):
        owners = form_owner.get(s)
        if vt in ps4_vt and owners and len(owners) == 1:
            (va, cls), = owners
            hits[vt].add((va, cls, s, ea))
            by_string[s].add(vt)

    for ea in sorted(ctors):
        c = code(ea)
        for vt, s in attribute(c) if c else ():
            add(vt, s, ea)
    # name getters: a slot function whose whole body returns one literal and that sits in exactly one vtable
    slot_owner = collections.defaultdict(set)
    for a, slots in w.execute("select addr, slots from vtable"):
        for s in json.loads(slots):
            slot_owner[int(s, 16)].add(a)
    for fn, owners in slot_owner.items():
        if len(owners) != 1:
            continue
        c = code(fn)
        m = c and GETTER.search(c)
        if m and c.count("\n") <= 5:
            add(next(iter(owners)), m.group(1), fn)
    pos = []
    for vt, hs in sorted(hits.items()):
        classes = {(va, cls) for va, cls, s, ea in hs}
        if len(classes) != 1:
            continue
        (va, cls), = classes
        strs = sorted({s for _, _, s, _ in hs})
        if any(len(by_string[s]) != 1 for s in strs):
            continue
        ctor_list = sorted({ea for *_, ea in hs})
        pos.append((vt, ps4_vt[vt], va, cls, "|".join(strs), ",".join(hex(e) for e in ctor_list)))
    return rtti, pos, len(ctors)


def build(ref, work, tsv, out):
    rtti, pos, nctors = name_evidence(ref, work, tsv)
    neg = [(va, cls, n) for va, cls, off, n in rtti if off == 0 and any(k in cls for k in WIN_ONLY)]
    os.makedirs(out, exist_ok=True)
    pp, nn = os.path.join(out, "bench_rtti_pos.tsv"), os.path.join(out, "bench_rtti_neg.tsv")
    with open(pp, "w") as f:
        f.write("# ps4_vtable\tps4_slots\twin_vtable\tclass\tstrings\tctors\n")
        for vt, n, va, cls, s, c in pos:
            f.write(f"{vt:#x}\t{n}\t{va:#x}\t{cls}\t{s}\t{c}\n")
    with open(nn, "w") as f:
        f.write("# win_vtable\tclass\twin_slots\n")
        for va, cls, n in neg:
            f.write(f"{va:#x}\t{cls}\t{n}\n")
    with open(os.path.join(out, "bench_rtti.sha256"), "w") as f:
        for p in (pp, nn):
            f.write(f"{hashlib.sha256(open(p, 'rb').read()).hexdigest()}  {os.path.basename(p)}\n")
    print(f"positives {len(pos)}  negatives {len(neg)}  ctor functions read {nctors}  -> {out}")


class WinImage:
    """Read qwords from the pinned Windows exe by VA (PE sections, file-backed bytes only)."""

    def __init__(self, path):
        import mmap, struct
        self.s = struct
        self.f = open(path, "rb")
        self.m = mmap.mmap(self.f.fileno(), 0, access=mmap.ACCESS_READ)
        pe = struct.unpack_from("<I", self.m, 0x3C)[0]
        nsec, opt = struct.unpack_from("<H", self.m, pe + 6)[0], struct.unpack_from("<H", self.m, pe + 20)[0]
        base = self.base = struct.unpack_from("<Q", self.m, pe + 48)[0]
        self.secs = []
        for i in range(nsec):
            vsz, va, rsz, raw = struct.unpack_from("<IIII", self.m, pe + 24 + opt + 40 * i + 8)
            self.secs.append((base + va, rsz, raw))

    def q(self, va):
        return self._get("<Q", va)

    def u32(self, va):
        return self._get("<I", va)

    def cstr(self, va, n=256):
        for s, rsz, raw in self.secs:
            if s <= va < s + rsz:
                b = self.m[raw + va - s: raw + va - s + n]
                return b.split(b"\0", 1)[0].decode("latin-1")
        return None

    def _get(self, fmt, va):
        for s, rsz, raw in self.secs:
            if s <= va < s + rsz:
                return self.s.unpack_from(fmt, self.m, raw + va - s)[0]
        return None


def verify(out, win_ref, exe, tsv):
    """Stratum per positive: `win-string` when a slot function of the Windows vtable references the same string,
    else `ps4-only` (truth rests on the PS4 string alone). Writes bench_rtti_pos_verified.tsv."""
    wr = sqlite3.connect(f"file:{win_ref}?mode=ro", uri=True)
    img = WinImage(exe)
    rows = [l.rstrip("\n").split("\t") for l in open(os.path.join(out, "bench_rtti_pos.tsv")) if l[0] != "#"]
    n_virt = {}
    for line in open(tsv):
        if line[0] != "#":
            c = line.split("\t")
            n_virt[int(c[0], 16)] = int(c[3])
    cnt = collections.Counter()
    with open(os.path.join(out, "bench_rtti_pos_verified.tsv"), "w") as f:
        f.write("# ps4_vtable\twin_vtable\tclass\tstratum\n")
        for r in rows:
            va = int(r[2], 16)
            fns = [img.q(va + 8 * i) for i in range(n_virt.get(va, 0))]
            fns += [fn for (fn,) in wr.execute("select func from dref where target=?", (va,))]  # constructors
            strs = set(r[4].split("|"))
            ok = any(t in strs for fn in fns if fn for (t,) in wr.execute("select text from sref where func=?", (fn,)))
            st = "win-string" if ok else "ps4-only"
            cnt[st] += 1
            f.write(f"{r[0]}\t{r[2]}\t{r[3]}\t{st}\n")
    print(dict(cnt))


def selftest():
    code = ('  sub_1(a1);\n  *(_QWORD *)a1 = off_4813C78;\n  v3 = "MatchObjectListener";\n'
            '  *(_QWORD *)a1 = &off_4813CB8;\n  v3 = "MatchExecListener";\n')
    assert attribute(code) == [(0x4813C78, "MatchObjectListener"), (0x4813CB8, "MatchExecListener")]
    assert short_forms("match::ExecListener") == {"ExecListener", "match::ExecListener", "MatchExecListener"}
    assert "JobExecListener" in short_forms("JobExecListener@?A0x00d47cf3@impl@game@cobra")
    assert short_forms("?$Copy@UOrderInfo@registry@match@@") is None
    assert GETTER.search('const char *sub_1()\n{\n  return "TaskOnlineRanking";\n}\n').group(1) == "TaskOnlineRanking"
    print("ok")


if __name__ == "__main__":
    if sys.argv[1:2] == ["selftest"]:
        selftest()
    elif sys.argv[1:2] == ["build"] and len(sys.argv) == 6:
        build(*sys.argv[2:])
    elif sys.argv[1:2] == ["verify"] and len(sys.argv) == 6:
        verify(*sys.argv[2:])
    else:
        raise SystemExit(__doc__)
