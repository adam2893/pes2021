# Behaviour probes (guide 9.4)

`probes.tsv` lists the runtime checks queued for the Windows VM. Each `hook` is a function name. The hook DLL resolves it through its signature in `db/sigs.tsv`. Per guide 9.2 rule 2, a signature that does not match exactly once means the DLL stops loudly.

Rules:
- Hooks are trampolines at function entry, with an optional exit capture (guide 9.2 rule 4). None of these probes patch inside a function. P1 reads the output word at exit instead of hit-counting the two write sites.
- Every log line carries the exe SHA-256, the date, the probe id, the command and the filter (guide 9.4).
- Capture each case at least twice before using it.
- A probe result can promote a name or value to `confirmed` only through the main session's `FINDINGS.md` entry.
- Recorded inputs and outputs become replay cases under `tests/behaviour/<subsystem>/`. These are replayed against `src/game/` on the Mac.

Not built yet: the hook DLL and the Sider Lua module that loads it (guide 9.1). `check_names.py` checks that every hook in `probes.tsv` has a unique signature.
