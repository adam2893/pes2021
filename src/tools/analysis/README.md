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
