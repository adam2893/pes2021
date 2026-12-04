#!/usr/bin/env python3
"""Optional second-opinion decompile with Kuna (evaluation 2026-12-04, private-reference/kuna-eval/notes.md).

usage: python3 -I src/tools/kuna_dec.py [--out DIR] [--json] <va> [<va> ...]
       python3 -I src/tools/kuna_dec.py --self-check

Ghidra stays the primary decompiler and analysis database. Use this only when Kuna gives a concrete advantage for the
function in hand (RTTI class names, goto-heavy control flow, an independent reading).

Fixed rules (hard rules, CLAUDE.md):
- every run passes `--deobfuscate off`: Kuna's default runs `devirtualize` on any flow into .impdata. No Kuna flag is
  passed through, so nothing can turn it back on.
- addresses: inside the code section .trace, or the entry of a relocated body that db/relocated_ordinary.tsv approves
  (decompiled only within its classifier bounds). Everything else is refused (fail closed).
- the exe's sha256 must equal the one the classifier ran on.
- output goes under private-reference/ only; an output whose ranges leave the allowed bounds, or that carries a
  devirtualize warning, is renamed *.rejected and the run fails.
- names come from db/functions.sqlite (rebuild_names.sh), passed as `--assert function 0xVA=Name`; Kuna writes nothing back.

Env: KUNA (binary; default ~/kuna-eval/rel/kuna-v1.1014-macos-arm64/kuna), PES_EXE (default: the main tree's exe).
"""
import hashlib, json, os, re, sqlite3, struct, subprocess, sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PRIV = (REPO / "private-reference").resolve()
EXE = Path(os.environ.get("PES_EXE", REPO / "eFootball-PES-2021/eFootball PES 2021/PES2021.exe"))
KUNA = Path(os.environ.get("KUNA", Path.home() / "kuna-eval/rel/kuna-v1.1014-macos-arm64/kuna"))
RELOC = REPO / "db/relocated_ordinary.tsv"
DB = REPO / "db/functions.sqlite"


def sections(exe):
    with open(exe, "rb") as f:
        d = f.read(4096)
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    n, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    base = struct.unpack_from("<Q", d, pe + 48)[0]
    out = {}
    for i in range(n):
        name, vs, va = struct.unpack_from("<8sII", d, pe + 24 + opt + 40 * i)
        out[name.rstrip(b"\0").decode(errors="replace")] = (base + va, base + va + vs)
    return out


def relocated(path=RELOC):
    """{body: (lo, end_exclusive)} and the exe sha256 the classifier ran on."""
    sha, bodies = None, {}
    for line in open(path, encoding="utf8"):
        if line.startswith("#"):
            m = re.search(r"exe sha256 ([0-9a-f]{64})", line)
            sha = sha or (m and m.group(1))
            continue
        c = line.split()
        if len(c) < 7:
            continue
        lo, hi = int(c[2], 16), int(c[3], 16)
        bodies[int(c[0], 16)] = (lo, hi + int(c[6][-1], 16))        # hi = last instruction start; + its length
    return bodies, sha


def bounds_for(va, code, bodies):
    """(lo, end) the output must stay in, or None when the address is refused."""
    if code[0] <= va < code[1]:
        return code
    return bodies.get(va)


def output_ok(f, allowed):
    """One decompile-all record is kept only if it is for a requested address, has no error, every range stays in that
    address's bounds and no devirtualize warning appears."""
    va = int(f["address"])
    lo, end = allowed.get(va, (0, 0))
    return (va in allowed and not f.get("error")
            and all(lo <= r["start"] and r["end"] < end for r in f.get("ranges") or [])
            and not any(w.get("kind") == "devirtualize" for w in f.get("warnings") or []))


def names_file(out):
    p = out / "names.assert"
    rows = sqlite3.connect(DB).execute("select pc_addr, name from functions where name is not null").fetchall()
    with open(p, "w", encoding="utf8") as f:
        for va, name in sorted(rows):
            if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
                f.write("function 0x%x=%s\n" % (va, name))
    return p


def self_check():
    code = (0x140001000, 0x14252E800)
    bodies = {0x144AE00F0: (0x144AE00F0, 0x144AE025E)}
    assert bounds_for(0x1415358D0, code, bodies) == code
    assert bounds_for(0x144AE00F0, code, bodies) == bodies[0x144AE00F0]
    assert bounds_for(0x144AE14D0, code, bodies) is None             # .impdata, not approved
    assert bounds_for(0x14252F000, code, bodies) is None             # .rdata
    # rejected-output path on synthetic records (no Kuna run, no protected code read)
    allowed = {0x1415358D0: code, 0x144AE00F0: bodies[0x144AE00F0]}
    rec = lambda va, ranges, **kw: dict(address=va, ranges=[dict(start=s, end=e) for s, e in ranges], **kw)
    assert output_ok(rec(0x1415358D0, [(0x1415358D0, 0x141535AD3)]), allowed)
    assert output_ok(rec(0x144AE00F0, [(0x144AE00F0, 0x144AE025D)]), allowed)
    assert not output_ok(rec(0x144AE00F0, [(0x144AE00F0, 0x144AE025E)]), allowed)   # one byte past the classifier end
    assert not output_ok(rec(0x1415358D0, [(0x1415358D0, 0x141535AD3), (0x144AE14D0, 0x144AE1500)]), allowed)  # flow left .trace
    assert not output_ok(rec(0x1415358D0, [], warnings=[dict(kind="devirtualize")]), allowed)
    assert not output_ok(rec(0x1415358D0, [], error="timeout"), allowed)
    assert not output_ok(rec(0x140FB1C20, []), allowed)                              # not requested
    b, sha = relocated()
    assert sha and len(b) > 0 and all(lo < end for lo, end in b.values())
    print("self-check ok")


def main(argv):
    if argv == ["--self-check"]:
        return self_check()
    out, as_json, vas = PRIV / "kuna", False, []
    it = iter(argv)
    for a in it:
        if a == "--out":
            out = Path(next(it)).resolve()
        elif a == "--json":
            as_json = True
        elif re.fullmatch(r"(0x)?[0-9a-fA-F]+", a):
            vas.append(int(a, 16))
        else:
            sys.exit("unknown argument %r (no Kuna flags are passed through)" % a)
    if not vas:
        sys.exit(__doc__)
    if out != PRIV and PRIV not in out.parents:
        sys.exit("refused: output must be under %s" % PRIV)
    if not KUNA.exists():
        sys.exit("Kuna binary not found: set KUNA")
    bodies, sha = relocated()
    h = hashlib.sha256()
    with open(EXE, "rb") as f:
        for blk in iter(lambda: f.read(1 << 24), b""):
            h.update(blk)
    if h.hexdigest() != sha:
        sys.exit("refused: exe sha256 differs from the classifier's (%s)" % sha)
    code = sections(EXE)[".trace"]
    allowed = {}
    for va in vas:
        b = bounds_for(va, code, bodies)
        if b is None:
            sys.exit("refused: 0x%x is neither in .trace nor an approved relocated body" % va)
        allowed[va] = b
    out.mkdir(parents=True, exist_ok=True)
    cmd = [str(KUNA), "decompile-all", str(EXE), "--deobfuscate", "off", "--json", "--omit", "line_mappings,aliases",
           "--max-fn-seconds", "120", "--max-fn-memory", "6000", "--assert", "@%s" % names_file(out)]
    for va, (lo, end) in allowed.items():
        cmd += ["--addr", "0x%x" % va]
        if va in bodies:
            cmd += ["--define-function", "0x%x-0x%x" % (lo, end)]
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=900)
    if res.returncode != 0:
        sys.exit("kuna failed (%d): %s" % (res.returncode, res.stderr.strip()[-400:]))
    bad = 0
    for f in json.loads(res.stdout)["functions"]:
        va = int(f["address"])
        ok = output_ok(f, allowed)
        stem = out / ("0x%x" % va)
        body = json.dumps(f, indent=1) if as_json else (f.get("code") or "")
        path = stem.with_suffix((".json" if as_json else ".c") + ("" if ok else ".rejected"))
        path.write_text(body + "\n", encoding="utf8")
        print("0x%x %s %s" % (va, "ok" if ok else "REJECTED", path.relative_to(REPO)))
        bad += not ok
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
