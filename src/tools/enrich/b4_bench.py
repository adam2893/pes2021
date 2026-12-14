"""Benchmark B4: frozen Windows<->PS4 function truth from virtual-slot correspondence of RTTI-identified classes.

usage: python3 -I src/tools/enrich/b4_bench.py build <bench/rtti_v1> <ps4_ref.sqlite> <ps4_work.sqlite> \
           <win_ref.sqlite> <PES2021.exe> <rtti_vtables.tsv> <out_dir>
       python3 -I src/tools/enrich/b4_bench.py selftest

Truth source (independent of the function matcher): classes of benchmark BR v1 (class identity from constructor or
name-getter strings, stratum `win-string` = corroborated on both platforms, `ps4-only`). For a class with
ps4_slots == win_slots + 1, the destructor position d is taken from structure only: the unique PS4 slot k whose
successor slot k+1 calls it (Itanium deleting destructor D0 calls D1). Then Windows slot i pairs with PS4 slot i for
i < d and with PS4 slot i+1 for i > d (relation `exact-slot`). Excluded and counted: destructor slots, classes without
a unique d, and functions that occur in more than one vtable on either side (shared bases, pure-virtual stubs,
identical-code folding: many-to-many, not scored).
Strata per pair: class stratum, `win-relocated` when the Windows function is at or above 0x143D14000 (relocated or
protected region; the matcher sees only its inventory row, if any), size band of the PS4 function.
Split: by class, sha1(class) even = `tune`, odd = `heldout`; fixed here and never changed.
Negatives: slot functions of BR v1 negative classes (Windows-only) not shared with any other vtable. Kind `strict`
(Steam, Win32 messaging, XInput, ...): no PS4 counterpart, any match is a false positive. Kind `analogue` (Dx11 /
D3D / DXGI render backend): the PS4 GNM backend has role analogues; a match is reported as `analogue`, separately.
Output: b4_pairs.tsv, b4_neg.tsv, b4.sha256 (freeze record), b4_summary.txt.
"""
import collections, hashlib, json, os, re, sqlite3, sys, zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rtti_bench import WinImage  # noqa: E402

PROTECTED = 0x143D14000
# Windows render-backend classes (Dx11 / D3D / DXGI) have PS4 backend analogues (GNM) that share pass names: a match
# to one is scored as `analogue`, not as exact and not as a false positive. Other negatives are `strict`.
ANALOGUE = ("Dx11", "DX11", "D3D", "Direct3D", "Dxgi", "DXGI")
THUNK = re.compile(r"return sub_([0-9A-F]+)\(")


def dtor_index(slots, calls, thunk=None):
    """Unique k with slots[k+1] calling slots[k] or the target of slots[k] when that is a thunk (D1 often is a
    one-jump thunk to the real destructor body, which D0 calls before freeing); None when absent or ambiguous."""
    thunk = thunk or {}
    ks = [k for k in range(len(slots) - 1) if slots[k] != slots[k + 1]
          and ((slots[k + 1], slots[k]) in calls or (slots[k + 1], thunk.get(slots[k])) in calls)]
    return ks[0] if len(ks) == 1 else None


def align(win, ps4, d):
    """[(win_fn, ps4_fn, win_slot)] for non-destructor slots, given PS4 destructor pair at d, d+1."""
    out = []
    for i, wf in enumerate(win):
        if i == d:
            continue
        j = i if i < d else i + 1
        out.append((wf, ps4[j], i))
    return out


def align_classes(r, wr, ps4_slots, win_slots, name, classes):
    """Destructor position for each (ps4_vtable, win_vtable, label) with ps4 slots == win slots + 1.
    Rule 1: PS4 slot k+1 calls slot k or its thunk target. Windows deallocators are learned from the rule-1 classes
    of this call (callees of the Windows slot at d in >= 10 % of them, minimum 5). Rule 2 (trivial destructor): PS4
    slot k is a nullsub, k+1 a thunk, and the Windows slot k calls a learned deallocator. Every alignment must pass
    the Windows check (slot d calls a deallocator). Returns ({(pv, wv): (d, ps4 slots, win slots)}, deallocators,
    skip counts). r / wr: PS4 / Windows reference connections."""
    win_calls = collections.defaultdict(set)
    info, skip = [], collections.Counter()
    for pv, wv, _ in classes:
        ps, ws = ps4_slots.get(pv, []), win_slots.get(wv, [])
        if not ps or len(ps) != len(ws) + 1:
            skip["slot-count"] += 1
            continue
        cand = set(ps)
        thunk = {}
        for f in cand:
            row = r.execute("select code from dec where ea=?", (f,)).fetchone()
            t = row and row[0] and zlib.decompress(row[0]).decode()
            m = t and "attributes: thunk" in t and THUNK.search(t)
            if m:
                thunk[f] = int(m.group(1), 16)
        tgt = cand | set(thunk.values())
        calls = {(s, d) for s, d in r.execute(
            f"select src, dst from call where src in ({','.join(map(str, cand))})") if d in tgt}
        for wf in ws:
            if wf and wf not in win_calls:
                win_calls[wf] = {d for (d,) in wr.execute("select dst from call where src=?", (wf,))}
        info.append((pv, wv, ps, ws, thunk, dtor_index(ps, calls, thunk)))
    learn = collections.Counter(x for _, _, _, ws, _, d in info if d is not None for x in win_calls[ws[d]])
    n1 = sum(1 for *_, d in info if d is not None)
    win_dealloc = {x for x, k in learn.items() if k >= max(5, n1 // 10)}
    out = {}
    for pv, wv, ps, ws, thunk, d in info:
        if d is None:
            ks = [k for k in range(len(ws)) if (name.get(ps[k]) or "").startswith("nullsub")
                  and ps[k + 1] in thunk and win_calls[ws[k]] & win_dealloc]
            d = ks[0] if len(ks) == 1 else None
        if d is None:
            skip["no-unique-dtor"] += 1
            continue
        if not win_calls[ws[d]] & win_dealloc:
            skip["win-dtor-check"] += 1
            continue
        out[(pv, wv)] = (d, ps, ws)
    return out, win_dealloc, skip


def band(size):
    return "small" if size < 64 else "medium" if size < 512 else "large"


def build(rtti_dir, ref, work, win_ref, exe, tsv, out):
    r = sqlite3.connect(f"file:{ref}?mode=ro", uri=True)
    w = sqlite3.connect(f"file:{work}?mode=ro", uri=True)
    wr = sqlite3.connect(f"file:{win_ref}?mode=ro", uri=True)
    img = WinImage(exe)
    nv = {}
    for line in open(tsv):
        if line[0] != "#":
            c = line.split("\t")
            nv[int(c[0], 16)] = int(c[3])
    ps4_slots = {a: [int(x, 16) for x in json.loads(s)] for a, s in w.execute("select addr, slots from vtable")}
    ps4_use = collections.Counter(f for s in ps4_slots.values() for f in set(s))
    win_slots = {va: [img.q(va + 8 * i) for i in range(n)] for va, n in nv.items()}
    win_use = collections.Counter(f for s in win_slots.values() for f in set(s) if f)
    size = dict(r.execute("select ea, size from func"))
    stratum = {}
    for line in open(os.path.join(rtti_dir, "bench_rtti_pos_verified.tsv")):
        if line[0] != "#":
            c = line.rstrip("\n").split("\t")
            stratum[int(c[0], 16)] = c[3]
    name = dict(r.execute("select ea, name from func"))
    classes = []
    for line in open(os.path.join(rtti_dir, "bench_rtti_pos.tsv")):
        if line[0] == "#":
            continue
        c = line.rstrip("\n").split("\t")
        classes.append((int(c[0], 16), int(c[2], 16), c[3]))
    result, win_dealloc, skip = align_classes(r, wr, ps4_slots, win_slots, name, classes)
    pairs = []
    for pv, wv, cls in classes:
        if (pv, wv) not in result:
            continue
        d, ps, ws = result[(pv, wv)]
        split = "tune" if int(hashlib.sha1(cls.encode()).hexdigest(), 16) % 2 == 0 else "heldout"
        for wf, pf, i in align(ws, ps, d):
            if not wf or win_use[wf] > 1 or ps4_use[pf] > 1:
                skip["shared-fn"] += 1
                continue
            reloc = "win-relocated" if wf >= PROTECTED else "win-plain"
            pairs.append((wf, pf, i, cls, stratum[pv], reloc, band(size.get(pf, 0)), split))
    skip["win-dealloc-set"] = len(win_dealloc)
    neg = []
    for line in open(os.path.join(rtti_dir, "bench_rtti_neg.tsv")):
        if line[0] == "#":
            continue
        c = line.rstrip("\n").split("\t")
        for i, wf in enumerate(win_slots.get(int(c[0], 16), [])):
            if wf and win_use[wf] == 1:
                kind = "analogue" if any(k in c[1] for k in ANALOGUE) else "strict"
                neg.append((wf, i, c[1], kind))
    os.makedirs(out, exist_ok=True)
    files = {"b4_pairs.tsv": ("# win_fn\tps4_fn\twin_slot\tclass\tclass_stratum\twin_region\tps4_band\tsplit",
                              [f"{a:#x}\t{b:#x}\t{i}\t{cl}\t{s}\t{rg}\t{bd}\t{sp}"
                               for a, b, i, cl, s, rg, bd, sp in pairs]),
             "b4_neg.tsv": ("# win_fn\twin_slot\tclass\tkind",
                            [f"{a:#x}\t{i}\t{cl}\t{k}" for a, i, cl, k in neg])}
    for name, (head, rows) in files.items():
        with open(os.path.join(out, name), "w") as f:
            f.write(head + "\n" + "".join(x + "\n" for x in rows))
    summ = collections.Counter((p[4], p[5], p[7]) for p in pairs)
    with open(os.path.join(out, "b4_summary.txt"), "w") as f:
        f.write(f"pairs {len(pairs)} negatives {len(neg)} skipped {dict(skip)}\n")
        for k, v in sorted(summ.items()):
            f.write(f"{k}\t{v}\n")
    with open(os.path.join(out, "b4.sha256"), "w") as f:
        for name in files:
            f.write(f"{hashlib.sha256(open(os.path.join(out, name), 'rb').read()).hexdigest()}  {name}\n")
    print(open(os.path.join(out, "b4_summary.txt")).read())


def selftest():
    ps4 = [10, 11, 12, 13, 14]           # dtors at 1,2 (12 calls 11)
    win = [20, 21, 22, 23]               # deleting dtor at 1
    assert dtor_index(ps4, {(12, 11)}) == 1
    assert dtor_index(ps4, {(12, 11), (14, 13)}) is None
    assert dtor_index(ps4, {(12, 99)}, {11: 99}) == 1
    assert align(win, ps4, 1) == [(20, 10, 0), (22, 13, 2), (23, 14, 3)]
    print("ok")


if __name__ == "__main__":
    if sys.argv[1:2] == ["selftest"]:
        selftest()
    elif sys.argv[1:2] == ["build"] and len(sys.argv) == 9:
        build(*sys.argv[2:])
    else:
        raise SystemExit(__doc__)
