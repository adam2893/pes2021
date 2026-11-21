# Analysis scripts (Track B scratch, backed up in git)

Ad-hoc scripts behind FINDINGS entries (probes 18 to 23, ratings, ML loans). They hold no game data, only code.
They read local-only files (`probes/`, `pesdb-bins-all/`, `pesdb-dump-dt80/`), so run them from `private-reference/`
after copying them there:

    mkdir -p private-reference/scratch && cp -R src/tools/analysis/. private-reference/scratch/
    awk -F'\t' '{print $1"\t"$9}' private-reference/pesdb-dump-dt80/Player.txt > private-reference/scratch/pnames.tsv
    cd private-reference && python3 -I scratch/loanload22.py

C++ helpers (`*.cpp`) build against the engine library, e.g.
`clang++ -std=c++20 -Isrc/engine x.cpp build/libpes_engine.a -lz -o private-reference/scratch/x`.

These were rebuilt on 2026-11-05 from session transcripts by `recover_scratch.py` after the originals were deleted
(FINDINGS 2026-11-05). Not recovered: the Ghidra JSON (regenerate with `src/tools/ghidra_batch.py`) and built binaries.
Keep new reusable scripts here, not only in private-reference/, so the git push backs them up.

## Executable-wide tools (2026-11-21)

Read-only scanners of the pinned exe, written for the K4 loader discovery and kept as general infrastructure. They need capstone (the
pesrecomp venv, `<pesrecomp>/.venv/bin/python`) except where noted, write nothing into the repo, and are light enough to run beside a
build (use `nice -n 19`). Output derived from the exe goes under `private-reference/`.

- `callgraph.py <exe> <out_dir>`: every .pdata function disassembled; direct call and tail-jump edges, indirect call sites, functions
  joined with the `db/seeds` names; fragments (chained unwind or nested ranges) marked. Limits are written to `summary.txt`.
  Current output: `private-reference/callgraph/`.
- `callgraph_query.py <graph_dir> <va|name> [--depth N] [--up|--down]`: callers and callees with seed names.
- `pesdb_loaders.py <exe>`: callers of `Pesdb_GetTableData` / `Pesdb_GetTableCount` with the table index resolved by a constant walk
  (mov, xor, lea, register copies, add/sub), named from the file name table `0x1434D66F0`.
- `direct_callers.py <exe> <va> ...` (no capstone): direct E8 callers and their .pdata function.
- `func_displacements.py <exe> <va> ...`: the large memory displacements (EditData field offsets) a function uses.
- `function_report.py <exe> <va>`: one report per function joining the graph, seeds (names, ports, struct fields matched by offset;
  an offset match is a candidate, any struct with that field offset is listed), RIP-relative data and strings, immediates, FINDINGS
  lines and saved decompiles. About 1 s per function.
- `reach.py <exe> <va>`: the functions reachable by direct calls (leaves without .pdata walked to their ret) with their globals, import
  calls and indirect calls; used to plan emulation runs.
- `strxref.py <exe> <text> ...` (no capstone): string addresses (ASCII and UTF-16) and the RIP-relative lea/mov that reference them.
