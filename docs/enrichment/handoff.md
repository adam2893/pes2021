# Enrichment handoff (live; update at every stage boundary)

Workstream doc: `docs/enrichment/README.md` (brief, rules, acceptance criteria, tool decisions, storage).
Branch `worktree-eboot-enrichment`, worktree `.claude/worktrees/eboot-enrichment`. Not merged; merging needs approval.

## State (2026-12-13)

| Stage | State |
|---|---|
| setup | work copies (APFS clones, hashes = canonical): `private-reference/enrichment/db/eboot_work.i64` (`9b1082d3...`), `win_work.i64` (`881ad672...`); isolated IDAUSR `private-reference/enrichment/idausr`; venv `~/Applications/enrich-venv`; backup exclusions added to `private-reference/.gitignore` |
| B | bulk decompile running (`run_export.sh decompile`, then `inventory`); log `private-reference/enrichment/export.log` |
| A | inventory pass queued after B (first attempt hit a 64-bit overflow, fixed); then `fde_check.py` |
| C/D | `build_index.py` written, runs after B |
| E/F | `match.py` written; needs `win_ref.sqlite` (Windows inventory, `ps4_export.py inventory --platform win`, fail-closed on protected space) |
| I | `ref.py` written |
| ME | `clusters.py` written |

## Resume

1. `pgrep -fl run_export` - if nothing runs and `sqlite3 ps4_ref.sqlite "select count(*) from dec"` < function count,
   restart `src/tools/enrich/run_export.sh decompile` (resumes; a function that killed the process is recorded
   as `crash`/`timeout` through `<ref>.inflight`).
2. Then `run_export.sh inventory`, `fde_check.py`, `build_index.py`.
3. Windows inventory: same exporter with `--platform win` on `win_work.i64` into `private-reference/enrichment/win_ref.sqlite`.
4. `match.py --bench`, then `match.py --write`; `clusters.py`.

## Lessons so far

- Hex-Rays can spend minutes on one function (0x4b2790): the exporter's watchdog thread may be starved by the
  GIL, so `run_export.sh` also kills a run whose `.inflight` file is older than 150 s and marks it `timeout`.
- Do not edit `run_export.sh` while it runs (bash reads scripts incrementally): stop it, edit, restart.
- The worktree needs `db/functions.sqlite` for the pre-commit name check: `cp -c` the main checkout's copy and
  `touch` it.
- Source paths in the eboot: `Game\Match\Main\Match.cpp` (MatchRetryWork steps), OpenSSL 1.1.0i, Enlighten 3.09,
  Online/Flow/GameMode files. Few game files: the ME catalogue cannot rely on paths.
