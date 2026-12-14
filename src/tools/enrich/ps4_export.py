#!/usr/bin/env python3
"""Bulk, resumable export of the PS4 EBOOT IDA database into the enrichment reference sqlite (Stages A and B).

usage (run through run_export.sh, which sets the environment and restarts after a crash or hang):
  IDADIR=... IDAUSR=<isolated> <ida-mcp venv python> ps4_export.py inventory <work.i64> <ref.sqlite>
  IDADIR=... IDAUSR=<isolated> <ida-mcp venv python> ps4_export.py decompile <work.i64> <ref.sqlite> [--max-seconds N]
      [--max-funcs N] [--min-ea 0x..] [--retry-failed MAX_ATTEMPTS]

inventory  one row per IDA function: boundaries, chunks, flags, name kind, type, basic blocks and edges, direct calls
           (with call sites), indirect calls, data references (with the rodata value when the target is read-only),
           string references, non-trivial immediates and non-stack displacement offsets. Rebuilt in one pass.
decompile  Hex-Rays pseudocode per function, zlib-compressed, with warnings, error and timing. Resumable: functions
           already in `dec` are skipped. The address being decompiled is written to <ref>.inflight first; when the
           process dies or hangs (the wrapper kills it), the next run records that address as status 'crash' and
           moves on, so one bad function never stops the export.

Opens a WORK COPY without re-analysis and never saves it (refuses a path under ps4/ida-native/). Refuses a database
whose input is not the PS4 ELF (sha256 d71d00c1...). Output is decompiler material derived from the eboot: write it
under private-reference/ only. PS4 addresses are RVAs at image base 0 (FINDINGS 'PS4 eboot identity').
"""
import json
import os
import re
import sqlite3
import sys
import threading
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from ida_query import PLATFORMS, PROTECTED, allowed, eligible_bodies  # noqa: E402  same identities and fail-closed rule
SCHEMA = """
create table if not exists meta(k text primary key, v text);
create table if not exists func(ea integer primary key, end_ea integer, size integer, name text, name_kind text,
  flags integer, nchunks integer, nbb integer, nedges integer, ninsn integer, ncall integer, nicall integer,
  mnem_hash text, tinfo text, seg text);
create table if not exists chunk(func integer, start integer, end_ea integer);
create table if not exists call(src integer, dst integer, site integer);
create table if not exists icall(func integer, site integer, kind text, disp integer, target integer);
create table if not exists dref(func integer, target integer, kind text, value integer, tname text);
create table if not exists sref(func integer, target integer, text text);
create table if not exists imm(func integer, value integer);
create table if not exists disp(func integer, base text, value integer, width integer);
create table if not exists dec(ea integer primary key, status text, err text, warnings text, sig text, lines integer,
  ms integer, code blob, attempts integer, ts text);
"""
INDEXES = """
create index if not exists call_dst on call(dst); create index if not exists call_src on call(src);
create index if not exists dref_t on dref(target); create index if not exists dref_f on dref(func);
create index if not exists sref_f on sref(func); create index if not exists imm_v on imm(value);
create index if not exists imm_f on imm(func); create index if not exists disp_v on disp(value);
create index if not exists disp_f on disp(func); create index if not exists icall_f on icall(func);
create index if not exists func_name on func(name);
"""
FUNC_TIMEOUT = int(os.environ.get("ENRICH_FUNC_TIMEOUT", "90"))  # seconds per function (retry passes use more)
STACK_REGS = {"rsp", "rbp", "esp", "ebp"}


def s64(v):
    """sqlite integers are signed 64-bit: store addresses and values in two's complement."""
    if v is None:
        return None
    v &= 0xFFFFFFFFFFFFFFFF
    return v - (1 << 64) if v >= 1 << 63 else v


def open_ida(i64, platform):
    if any(c in str(Path(i64).resolve()) for c in ("ps4/ida-native", "pc/ida/", "pc/ida-gemini")):
        raise SystemExit("refusing the canonical database; pass the work copy")
    if not os.environ.get("IDAUSR"):
        raise SystemExit("set IDAUSR to the isolated enrichment directory")
    import idapro
    if idapro.open_database(str(i64), False) != 0:
        raise SystemExit("open_database failed")
    import ida_nalt
    sha = ida_nalt.retrieve_input_file_sha256()
    if not sha or sha.hex() != PLATFORMS[platform]["sha256"]:
        idapro.close_database(False)
        raise SystemExit("refusing: database input is not the %s binary" % platform)
    return idapro


def connect(path):
    con = sqlite3.connect(path)
    con.execute("pragma journal_mode=wal")
    con.execute("pragma synchronous=normal")
    con.executescript(SCHEMA)
    return con


def inventory(con, platform):
    import ida_bytes, ida_funcs, ida_gdl, ida_idp, ida_kernwin, ida_name, ida_segment, ida_typeinf, ida_ua, ida_xref
    import ida_nalt, idautils, idc, hashlib
    ro = set()
    for s in idautils.Segments():
        seg = ida_segment.getseg(s)
        if not (seg.perm & ida_segment.SEGPERM_WRITE):
            ro.add((seg.start_ea, seg.end_ea))

    def readonly(ea):
        return any(a <= ea < b for a, b in ro)

    keep = lambda ea: True  # noqa: E731
    if PLATFORMS[platform]["protected"]:  # Windows: fail closed on protected space (CLAUDE.md), as ida_query does
        seg = ida_segment.get_segm_by_name(".impdata")
        impdata = (seg.start_ea, seg.end_ea) if seg else None
        bodies = eligible_bodies()
        keep = lambda ea: allowed(ea, bodies, impdata)  # noqa: E731
    skipped = 0
    for t in ("func", "chunk", "call", "icall", "dref", "sref", "imm", "disp"):
        con.execute("delete from %s" % t)
    t0, n = time.time(), 0
    insn = ida_ua.insn_t()
    for fea in idautils.Functions():
        if not keep(fea):
            skipped += 1
            continue
        f = ida_funcs.get_func(fea)
        fl = ida_bytes.get_flags(fea)
        name = ida_name.get_name(fea) or ""
        if f.flags & ida_funcs.FUNC_LIB:
            kind = "lib"
        elif ida_bytes.has_user_name(fl):
            kind = "user"
        else:
            kind = "auto"
        chunks = list(idautils.Chunks(fea))
        try:
            fc = ida_gdl.FlowChart(f, flags=ida_gdl.FC_NOEXT)
            nbb = fc.size
            nedges = sum(sum(1 for _ in b.succs()) for b in fc)
        except Exception:
            nbb = nedges = -1
        mn, calls, icalls, drefs, srefs, imms, disps = [], [], [], set(), {}, set(), set()
        for ea in idautils.FuncItems(fea):
            if ida_ua.decode_insn(insn, ea) <= 0:
                continue
            mn.append(insn.get_canon_mnem())
            is_call = ida_idp.is_call_insn(insn)
            for op in insn.ops:
                if op.type == ida_ua.o_void:
                    break
                if op.type == ida_ua.o_imm:
                    v = op.value & 0xFFFFFFFFFFFFFFFF
                    if 0x100 <= v < 0xFFFFFFFFFFFF0000:
                        imms.add(v)
                elif op.type == ida_ua.o_displ:
                    base = ida_idp.get_reg_name(op.reg, 8) or str(op.reg)
                    d = op.addr & 0xFFFFFFFFFFFFFFFF
                    if d >= 1 << 63:
                        d -= 1 << 64
                    if base not in STACK_REGS and -0x100000 < d < 0x100000:
                        disps.add((base if not is_call else "call:" + base, d, ida_ua.get_dtype_size(op.dtype)))
            if is_call:
                tgt = None
                for x in idautils.CodeRefsFrom(ea, 0):
                    if ida_funcs.get_func(x) is None or ida_funcs.get_func(x).start_ea != fea:
                        tgt = x
                op0 = insn.ops[0]
                if op0.type == ida_ua.o_near and tgt is not None:
                    calls.append((tgt, ea))
                else:
                    kind_ = {ida_ua.o_reg: "reg", ida_ua.o_displ: "displ", ida_ua.o_phrase: "phrase",
                             ida_ua.o_mem: "mem"}.get(op0.type, str(op0.type))
                    d = op0.addr if op0.type in (ida_ua.o_displ, ida_ua.o_mem) else None
                    if d is not None and d >= 1 << 63:
                        d -= 1 << 64
                    icalls.append((ea, kind_, d, tgt))
            for x in idautils.DataRefsFrom(ea):
                drefs.add(x)
        # strings and values for data references
        drows = []
        for x in drefs:
            xf = ida_bytes.get_flags(x)
            if ida_bytes.is_strlit(xf):
                st = ida_nalt.get_str_type(x)
                s = ida_bytes.get_strlit_contents(x, -1, st)
                if s is not None:
                    srefs[x] = s.decode("utf-8", "replace")[:400]
                    continue
            val = None
            if readonly(x) and ida_bytes.is_loaded(x):
                sz = ida_bytes.get_item_size(x) if ida_bytes.is_data(xf) else 8
                sz = sz if sz in (1, 2, 4, 8) else 8
                val = {1: ida_bytes.get_byte, 2: ida_bytes.get_word, 4: ida_bytes.get_dword,
                       8: ida_bytes.get_qword}[sz](x)
            k = "ro" if readonly(x) else "rw"
            if ida_funcs.get_func(x) is not None and ida_funcs.get_func(x).start_ea == x:
                k = "func"
            drows.append((fea, s64(x), k, s64(val), ida_name.get_name(x) or None))
        tif = idc.get_type(fea)
        con.execute("insert into func values(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                    (fea, f.end_ea, f.size(), name, kind, f.flags, len(chunks), nbb, nedges, len(mn), len(calls),
                     len(icalls), hashlib.sha1(" ".join(mn).encode()).hexdigest()[:16], tif,
                     ida_segment.get_segm_name(ida_segment.getseg(fea))))
        con.executemany("insert into chunk values(?,?,?)", [(fea, a, b) for a, b in chunks])
        con.executemany("insert into call values(?,?,?)", [(fea, s64(t), s) for t, s in calls])
        con.executemany("insert into icall values(?,?,?,?,?)", [(fea, e, k_, d, s64(t)) for e, k_, d, t in icalls])
        con.executemany("insert into dref values(?,?,?,?,?)", drows)
        con.executemany("insert into sref values(?,?,?)", [(fea, s64(a), s) for a, s in srefs.items()])
        con.executemany("insert into imm values(?,?)", [(fea, s64(v)) for v in imms])
        con.executemany("insert into disp values(?,?,?,?)", [(fea,) + d for d in disps])
        n += 1
        if n % 5000 == 0:
            con.commit()
            print("inventory %d functions %.0fs" % (n, time.time() - t0), flush=True)
    con.executescript(INDEXES)
    con.execute("insert or replace into meta values('inventory', ?)",
                (json.dumps({"platform": platform, "functions": n, "skipped_protected": skipped, "seconds": round(time.time() - t0), "ida": ida_kernwin.get_kernel_version(),
                             "ts": time.strftime("%Y-%m-%dT%H:%M:%S")}),))
    con.commit()
    print("inventory done: %d functions in %.0fs" % (n, time.time() - t0), flush=True)


def decompile(con, ref, max_seconds, max_funcs, min_ea, retry_failed):
    import ida_hexrays, ida_kernwin, ida_lines, idautils
    if not ida_hexrays.init_hexrays_plugin():
        raise SystemExit("Hex-Rays not available")
    con.execute("insert or replace into meta values('decompiler', ?)",
                (json.dumps({"ida": ida_kernwin.get_kernel_version(), "hexrays": ida_hexrays.get_hexrays_version()}),))
    inflight = Path(str(ref) + ".inflight")
    if inflight.exists():
        parts = inflight.read_text().split()
        ea, why = int(parts[0], 16), (parts[1] if len(parts) > 1 else "crash")
        row = con.execute("select attempts from dec where ea=?", (ea,)).fetchone()
        err = ("Hex-Rays exceeded %d s; process restarted" % FUNC_TIMEOUT if why == "timeout"
               else "process died or was killed while decompiling")
        con.execute("insert or replace into dec(ea,status,err,attempts,ts) values(?,?,?,?,?)",
                    (ea, why, err, (row[0] if row else 0) + 1, time.strftime("%Y-%m-%dT%H:%M:%S")))
        con.commit()
        inflight.unlink()
        print("recorded %s at 0x%x" % (why, ea), flush=True)
    current = {"ea": None, "t": 0.0}

    def watchdog():  # Hex-Rays has no per-call timeout: leave a marker and exit; the next run records it
        while True:
            time.sleep(5)
            if current["ea"] is not None and time.time() - current["t"] > FUNC_TIMEOUT:
                inflight.write_text("%s timeout" % hex(current["ea"]))
                os._exit(4)  # rows since the last commit (< 200) are redone by the next run
    threading.Thread(target=watchdog, daemon=True).start()
    done = {r[0] for r in con.execute("select ea from dec" + (" where status in ('ok','partial') or attempts >= %d" % retry_failed if retry_failed else ""))}
    t0, n, ok = time.time(), 0, 0
    for fea in idautils.Functions(min_ea):
        if fea in done:
            continue
        if time.time() - t0 > max_seconds or n >= max_funcs:
            break
        inflight.write_text(hex(fea))
        t1 = time.time()
        current.update(ea=fea, t=t1)
        status, err, warns, code, sig = "fail", None, [], None, None
        try:
            fail = ida_hexrays.hexrays_failure_t()
            cf = ida_hexrays.decompile(fea, fail, ida_hexrays.DECOMP_NO_WAIT | ida_hexrays.DECOMP_NO_CACHE)
            if cf is None:
                err = "%s at 0x%x" % (fail.desc(), fail.errea)
            else:
                code = str(cf)
                sig = ida_lines.tag_remove(cf.print_dcl())
                warns = [w.text for w in cf.get_warnings()]
                status = "partial" if ("JUMPOUT" in code or "__asm" in code or "__halt" in code) else "ok"
                cf = None
        except Exception as e:  # DecompilationFailure and anything unexpected: record, never stop
            err = "%s: %s" % (type(e).__name__, e)
        current["ea"] = None
        ms = int((time.time() - t1) * 1000)
        prev = con.execute("select attempts from dec where ea=?", (fea,)).fetchone()
        con.execute("insert or replace into dec values(?,?,?,?,?,?,?,?,?,?)",
                    (fea, status, err, json.dumps(warns) if warns else None, sig,
                     code.count("\n") + 1 if code else None, ms,
                     zlib.compress(code.encode(), 6) if code else None, (prev[0] if prev else 0) + 1,
                     time.strftime("%Y-%m-%dT%H:%M:%S")))
        n += 1
        ok += status != "fail"
        con.commit()  # per function: a long decompile must not hold the write lock against readers/importers
        if n % 200 == 0:
            ida_hexrays.clear_cached_cfuncs()
        if n % 2000 == 0:
            print("decompile +%d (%d usable) %.0fs last 0x%x" % (n, ok, time.time() - t0, fea), flush=True)
    con.commit()
    if inflight.exists():
        inflight.unlink()
    finished = {r[0] for r in con.execute("select ea from dec" + (" where status in ('ok','partial') or attempts >= %d" % retry_failed if retry_failed else ""))}
    left = sum(1 for f in idautils.Functions() if f not in finished)  # functions still to do (orphan rows ignored)
    print("decompile run: %d done (%d usable) in %.0fs; remaining %d" % (n, ok, time.time() - t0, left), flush=True)
    return left


def settle(i64, ref, max_seconds):
    """Pass 1 of the two-pass export: decompile every function in a DERIVED copy and save it, so each function's
    prototype is stored before pass 2 exports (a single pass drops call arguments depending on order: README 10).
    Progress = last finished address in <i64>.settle; the copy is saved at the end of every run, so a kill loses
    at most one run. Functions that timed out, failed or took > 60 s in the first export are skipped."""
    import ida_hexrays, idautils
    if "/enrichment/db/derived_" not in str(Path(i64).resolve()):
        raise SystemExit("settle saves the database: only a derived copy under enrichment/db/derived_* is allowed")
    ida_hexrays.init_hexrays_plugin()
    con = sqlite3.connect("file:%s?mode=ro" % ref, uri=True)
    skip = {e for (e,) in con.execute("select ea from dec where status not in ('ok','partial') or ms > 60000")}
    con.close()
    prog = Path(str(i64) + ".settle")
    start = int(prog.read_text(), 16) + 1 if prog.exists() else 0
    t0, n, last = time.time(), 0, None
    for fea in idautils.Functions(start):
        if time.time() - t0 > max_seconds:
            break
        last = fea
        if fea in skip:
            continue
        try:
            ida_hexrays.decompile(fea, None, ida_hexrays.DECOMP_NO_WAIT | ida_hexrays.DECOMP_NO_CACHE)
        except Exception:
            pass
        n += 1
        if n % 500 == 0:
            ida_hexrays.clear_cached_cfuncs()
    done = last is None or ida_funcs_next(last) is None
    if last is not None:
        prog.write_text(hex(last))
    print("settle run: %d decompiled, last %s, %.0fs, %s" % (n, hex(last) if last else None, time.time() - t0,
                                                         "complete" if done else "more"), flush=True)
    return 0 if done else 1


def ida_funcs_next(ea):
    import ida_funcs
    f = ida_funcs.get_next_func(ea)
    return f.start_ea if f else None


def main():
    a = sys.argv[1:]
    if len(a) >= 3 and a[0] == "settle":
        if "/enrichment/db/derived_" not in str(Path(a[1]).resolve()):  # before opening: the run ends with a save
            raise SystemExit("settle saves the database: only a derived copy under enrichment/db/derived_* is allowed")
        idapro = open_ida(Path(a[1]), "ps4")
        ms = int(a[a.index("--max-seconds") + 1]) if "--max-seconds" in a else 3000
        try:
            left = settle(a[1], a[2], ms)
        finally:
            idapro.close_database(True)  # saves the derived copy (guarded in settle())
        sys.exit(0 if left == 0 else 3)
    if len(a) < 3 or a[0] not in ("inventory", "decompile"):
        raise SystemExit(__doc__)
    mode, i64, ref = a[0], Path(a[1]), Path(a[2])
    opt = {"--max-seconds": 3000, "--max-funcs": 10 ** 9, "--min-ea": 0}
    retry = int(a[a.index("--retry-failed") + 1]) if "--retry-failed" in a else 0  # value: max attempts per function
    for k in opt:
        if k in a:
            opt[k] = int(a[a.index(k) + 1], 0)
    platform = a[a.index("--platform") + 1] if "--platform" in a else "ps4"
    if platform not in PLATFORMS or (platform != "ps4" and mode != "inventory"):
        raise SystemExit("--platform win supports inventory only (Windows bulk decompilation is out of scope)")
    idapro = open_ida(i64, platform)
    con = connect(ref)
    try:
        if mode == "inventory":
            inventory(con, platform)
            left = 0
        else:
            left = decompile(con, ref, opt["--max-seconds"], opt["--max-funcs"], opt["--min-ea"], retry)
    finally:
        con.close()
        idapro.close_database(False)
    sys.exit(0 if left == 0 else 3)  # 3 = more to do (wrapper loops)


if __name__ == "__main__":
    main()
