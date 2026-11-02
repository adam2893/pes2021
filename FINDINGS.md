# FINDINGS

Running notebook. Newest entry at the bottom. Corrections and retractions stay in place, marked, with the reason.

## 2026-11-02: setup and inventory

Track: B (setup, milestone 1).

### Pinned exe

- `eFootball-PES-2021/eFootball PES 2021/PES2021.exe`, 458,739,200 bytes, SHA-256 `58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9`. **confirmed** (guide section 5).
- pesrecomp's `config/versions/cpy-1.07.json` and `out/ghidra/import_report.json` record the same SHA-256. Its static artifacts (catalogue, Ghidra project, feature files) were built from this exe. **confirmed** (hash string match in both files).

### Open: version label conflict

- Guide section 5 calls this exe v1.01, unpatched (matches all 42 "old" bytes of Sider's `pes2021.1.01.00.cmp`).
- pesrecomp labels the same hash "CPY release, 1.07.0x".
- The hash is the same, so every address is unaffected. Only the label differs. Unresolved. Next check: read the PE version resource of the exe.

### Not available

- FL_2026.exe and PES2020.exe are not on this machine and cannot be obtained for now. Milestone 3 (FootballLife address carry-over through `tools/version_join.py`) and the PES 2020 constants cross-check are blocked. Neither blocks section 12, the referee pilot, or Track C.
- PS4 eboot already exists at pesrecomp `data/ps4/eboot.bin` (79.2 MB). Its patch version is not yet checked.

### pesrecomp reuse (guide section 13)

pesrecomp lives at `/Users/Adam/Documents/deepseek-harness/default-workspace/pesrecomp`. Its `.venv` works (capstone 5.0.7, unicorn). Tools to reuse: `verify_strings.py`, `verify_impdata_addr.py`, `verify_aoba.py`, `verify_census.py`, `aoba_xref.py`, `aoba_symbols.py`, `extra_funcs.py`, `close_catalog.py`, `call_gap.py`, `version_join.py`, `engine_match.py`, `ghidra_query.py`, `hw_*.py`, `recon_ab.py`, `recon_golden.py`.

Caveats:

- `analysis/catalog_cpy-1.07.json` claims 233,322 functions. **probable** (README claim, not re-measured here).
- The Ghidra import ran with ASCII Strings, Decompiler Switch Analysis and Function ID missing (transaction errors in `import_report.json`). String xrefs and jump tables from Ghidra are incomplete.
- `build/`, `out/` and `local/` (about 137 GB) are frozen. Do not extend.
