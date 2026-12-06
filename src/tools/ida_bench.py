#!/usr/bin/env python3
"""Decompile a list of VAs with IDA Hex-Rays (idalib, headless) and write per-function output plus stats.

usage:
  IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" \
  ~/Applications/ida-mcp/venv/bin/python src/tools/ida_bench.py <i64_copy> <out_dir> [--simd N] <va> [<va> ...]

Research tool for docs/ida-ghidra-assessment.md. Opens the given database (pass a COPY: IDA unpacks
and may repack it) and never saves. Output is decompiler material derived from the exe: write it under
private-reference/ only. --simd N also picks the N functions outside .impdata and below 0x143D14000 with the most packed-SIMD
instructions (size <= 4 KB) and decompiles them too.
"""
import json
import re
import sys
import time
T_START = time.time()
from pathlib import Path

PACKED = re.compile(r"^(v?)(mul|add|sub|div|sqrt|rsqrt|rcp|min|max|shuf|unpck|movhl|movlh|dp|hadd|and|xor|cmp)(ps|pd)")


def stats(text: str) -> dict:
    return {
        "lines": text.count("\n") + 1,
        "goto": len(re.findall(r"\bgoto\b", text)),
        "casts": len(re.findall(r"\(\s*(unsigned\s+)?(__int\d+|_DWORD|_QWORD|_WORD|_BYTE|char|int|float|double)\s*\*?\s*\)", text)),
        "macro_parts": len(re.findall(r"\b(LOBYTE|HIBYTE|LOWORD|HIWORD|LODWORD|HIDWORD|BYTE\d|WORD\d|SBYTE\d|SHIDWORD|_mm_\w+)\b", text)),
        "jumpout": len(re.findall(r"JUMPOUT|__asm|__halt", text)),
        "switch": len(re.findall(r"\bswitch\b", text)),
        "case": len(re.findall(r"\bcase\b", text)),
    }


def main():
    i64, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    args = sys.argv[3:]
    simd_n = 0
    if args[:1] == ["--simd"]:
        simd_n, args = int(args[1]), args[2:]
    vas = [int(a, 16) for a in args]
    out.mkdir(parents=True, exist_ok=True)

    import idapro  # must precede the other ida modules
    t0 = time.time()
    if idapro.open_database(str(i64), False) != 0:  # no re-analysis: the database is already analysed
        raise SystemExit("open_database failed")
    t_open = time.time() - t0
    import ida_funcs, ida_hexrays, ida_name, idautils, idc, ida_ua

    if not ida_hexrays.init_hexrays_plugin():
        raise SystemExit("Hex-Rays not available")

    summary = {"cold_start_s": round(time.time() - T_START, 1), "open_s": round(t_open, 1), "functions": ida_funcs.get_func_qty(), "items": []}
    print(json.dumps({"open_s": summary["open_s"], "functions": summary["functions"]}), flush=True)

    def run(va):
        item = {"va": hex(va), "name": ida_name.get_name(va)}
        f = ida_funcs.get_func(va)
        if f is None:
            item["error"] = "no function"
        else:
            item.update(start=hex(f.start_ea), end=hex(f.end_ea), size=f.size(),
                        chunks=sum(1 for _ in idautils.Chunks(f.start_ea)),
                        insns=sum(1 for _ in idautils.FuncItems(f.start_ea)))
            t = time.time()
            try:
                cf = ida_hexrays.decompile(f.start_ea)
                text = str(cf) if cf else ""
                item["decompile_s"] = round(time.time() - t, 2)
                if not text:
                    item["error"] = "decompile returned nothing"
                else:
                    item["lvars"] = len(cf.lvars)
                    item.update(stats(text))
                    (out / f"{va:#x}.c").write_text(text + "\n", encoding="utf8")
            except Exception as e:  # one failure must not lose the batch
                item["error"] = repr(e)
        summary["items"].append(item)
        print(json.dumps(item), flush=True)

    for va in vas:
        run(va)

    if simd_n:  # after the listed VAs, capped at 600 s
        import ida_segment
        seg = ida_segment.get_segm_by_name(".impdata")  # fail closed: never pick protected-space code
        imp = (seg.start_ea, seg.end_ea) if seg else (0x143D14000, 0x143D14000)
        t, scored, seen = time.time(), [], 0
        for ea in idautils.Functions():
            if time.time() - t > 600:
                break
            seen += 1
            f = ida_funcs.get_func(ea)
            if ea >= 0x143D14000 or imp[0] <= ea < imp[1] or f.size() > 4096:
                continue
            n = sum(1 for h in idautils.FuncItems(ea) if PACKED.match(idc.print_insn_mnem(h) or ""))
            if n:
                scored.append((n, ea))
        scored.sort(reverse=True)
        summary["simd_scan"] = {"functions_seen": seen, "s": round(time.time() - t, 1)}
        summary["simd_picks"] = [(hex(ea), n) for n, ea in scored[:simd_n]]
        print(json.dumps(summary["simd_scan"]), flush=True)
        for _, ea in scored[:simd_n]:
            if ea not in vas:
                run(ea)

    (out / "summary.json").write_text(json.dumps(summary, indent=1) + "\n", encoding="utf8")
    idapro.close_database(False)


if __name__ == "__main__":
    main()
