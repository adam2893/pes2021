#!/usr/bin/env python3
"""Targeted Diaphora export of one address range from a DERIVED clone (requirement 2: does Diaphora add value for
unresolved families before any whole-program export?).

usage: IDADIR=... IDAUSR=<isolated, no plugins> <ida-mcp venv python> diaphora_range.py <derived_*.i64> <out.sqlite>
           <from_hex> <to_hex>

Runs ~/.idapro/plugins/diaphora/diaphora_ida.py (Diaphora 3.5.1, AGPL-3.0, local tool; not copied) in its
DIAPHORA_AUTO export mode, decompiler off, limited to [from, to). Diaphora ends with idaapi.qexit, which may save,
so only a clone under enrichment/db/derived_* is accepted. Windows ranges must lie below the protected boundary
(0x143D14000) so no protected byte is read.
"""
import os
import runpy
import sys
from pathlib import Path

DIAPHORA = Path.home() / ".idapro/plugins/diaphora"


def main():
    if len(sys.argv) < 5:
        raise SystemExit(__doc__)
    i64, out, lo, hi = sys.argv[1], sys.argv[2], int(sys.argv[3], 16), int(sys.argv[4], 16)
    if "/enrichment/db/derived_" not in str(Path(i64).resolve()):
        raise SystemExit("refusing: Diaphora may save; pass a derived clone")
    if lo >= 0x140000000 and hi > 0x143D14000:
        raise SystemExit("refusing: Windows range reaches protected space")
    os.environ.update({"DIAPHORA_AUTO": "1", "DIAPHORA_EXPORT_FILE": out, "DIAPHORA_FROM_ADDRESS": "%x" % lo,
                       "DIAPHORA_TO_ADDRESS": "\"%x\"" % hi})  # to_address goes through ast.literal_eval: quote it
    os.environ["DIAPHORA_EXPORT_MICROCODE"] = "False"  # 3.5.1 microcode parser breaks on IDA 9.5 comments
    os.environ.pop("DIAPHORA_USE_DECOMPILER", None)
    import idapro
    if idapro.open_database(i64, False) != 0:
        raise SystemExit("open failed")
    sys.path.insert(0, str(DIAPHORA))
    try:
        runpy.run_path(str(DIAPHORA / "diaphora_ida.py"), run_name="__main__")
    except SystemExit:
        pass
    idapro.close_database(False)


if __name__ == "__main__":
    main()
