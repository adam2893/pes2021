#!/usr/bin/env python3
"""Write db/functions.sqlite names into an IDA Pro 9.x database (.i64).

Can be run either:
  1. Inside IDA Pro GUI: File -> Script file... -> src/tools/ida_apply_names.py
  2. Headless via idalib:
       IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" \
       /Users/Adam/Applications/ida-mcp/venv/bin/python src/tools/ida_apply_names.py [i64_path] [exe_path]

Defaults to private-reference/pc/ida/PES2021.i64 (created from
eFootball-PES-2021/eFootball PES 2021/PES2021.exe if it does not exist).
Reads db/functions.sqlite read-only; never modifies any Ghidra files.
"""
import json
import sqlite3
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
DEFAULT_DB = REPO / "db" / "functions.sqlite"
DEFAULT_I64 = REPO / "private-reference" / "pc" / "ida" / "PES2021.i64"
DEFAULT_EXE = REPO / "eFootball-PES-2021" / "eFootball PES 2021" / "PES2021.exe"


def format_note(conf, ev):
    try:
        ev = json.loads(ev).get("note") or ev
    except (TypeError, ValueError):
        pass
    return f"[{conf}] {ev or ''}".strip()


def apply_all(db_path: Path):
    import ida_bytes
    import ida_funcs
    import ida_name
    import ida_ua

    conn = sqlite3.connect(f"file:{db_path}?mode=ro", uri=True)
    try:
        funcs = conn.execute(
            "select pc_addr, impl_addr, name, confidence, evidence "
            "from functions where name is not null"
        ).fetchall()
        data = conn.execute(
            "select addr, kind, name, confidence, evidence from data"
        ).fetchall()
        bodies = conn.execute(
            "select body, lo, hi from relocated_body where eligible = 1 order by body"
        ).fetchall()
    finally:
        conn.close()

    counts = {
        "functions": 0,
        "bodies": 0,
        "labels": 0,
        "sites": 0,
        "renamed_dup": 0,
        "body_fn_created": 0,
        "body_fn_failed": 0,
    }

    def set_unique_name(va: int, name: str):
        flags = ida_name.SN_NOWARN | ida_name.SN_NOCHECK
        if ida_name.set_name(va, name, flags):
            return
        counts["renamed_dup"] += 1
        ida_name.set_name(va, f"{name}_{va:x}", flags)

    def name_at(va: int, name: str, comment: str):
        set_unique_name(va, name)
        fn = ida_funcs.get_func(va)
        if fn is not None and fn.start_ea == va:
            ida_funcs.set_func_cmt(fn, comment, True)
        else:
            ida_bytes.set_cmt(va, comment, True)

    for body, lo, hi in bodies:
        fn = ida_funcs.get_func(body)
        if fn is None or fn.start_ea != body:
            ida_ua.create_insn(body)
            if ida_funcs.add_func(body, hi) or ida_funcs.add_func(body):
                counts["body_fn_created"] += 1
            else:
                counts["body_fn_failed"] += 1

    for va, impl, name, conf, ev in funcs:
        comment = format_note(conf, ev)
        name_at(va, name, comment)
        counts["functions"] += 1
        if impl:
            name_at(impl, f"{name}_body", comment)
            counts["bodies"] += 1

    for va, kind, name, conf, ev in data:
        if kind == "site":
            ida_bytes.set_cmt(va, f"{name} [{conf}]", False)
            counts["sites"] += 1
        else:
            set_unique_name(va, name)
            ida_bytes.set_cmt(va, f"{kind} {format_note(conf, ev)}", True)
            counts["labels"] += 1

    return counts


def main():
    try:
        import ida_kernwin  # noqa: F401
        in_gui = True
    except ImportError:
        in_gui = False

    if in_gui:
        counts = apply_all(DEFAULT_DB)
        print(json.dumps(counts))
        return

    import idapro

    i64_path = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else DEFAULT_I64
    exe_path = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else DEFAULT_EXE
    i64_path.parent.mkdir(parents=True, exist_ok=True)

    if i64_path.exists():
        rc = idapro.open_database(str(i64_path), False)
    else:
        rc = idapro.open_database(str(exe_path), True, args=f"-o{i64_path}")
    if rc != 0:
        raise RuntimeError(f"open_database failed with code {rc}")

    try:
        counts = apply_all(DEFAULT_DB)
        print(json.dumps(counts))
    finally:
        idapro.close_database(True)


if __name__ == "__main__":
    main()
