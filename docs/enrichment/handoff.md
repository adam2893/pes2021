# Enrichment handoff (live; update at every stage boundary)

Workstream doc: `docs/enrichment/README.md` (brief, rules, acceptance criteria, tool decisions, storage, measured
results in section 10). Branch `worktree-eboot-enrichment`, worktree `.claude/worktrees/eboot-enrichment`. Not
merged; merging needs approval. Generated data: `private-reference/enrichment/` (reference `ps4_ref.sqlite`,
Windows inventory `win_ref.sqlite`, logs, review and suggestion batches).

## State (2026-12-13, end of first session)

| Stage | State |
|---|---|
| A inventory | done: 169,609 PS4 functions; Windows 194,152 (fail-closed: 1,584 eligible `.impdata`, 0 ineligible); FDE audit done (`anomaly` table) |
| B decompile | done: 168,921 ok, 692 partial; retry pass (`run_export.sh retry`, 600 s watchdog, max 2 attempts) recovered 3 by the last check; deterministic failures stay in `retry_queue` |
| C index | done: FTS5 + normalised hashes/simhash; `ref.py` lookups 35-180 ms |
| D import | done: 53 seed rows (`known`), 31 notes pairs (`known_notes`, 5 unregistered + 3 differing), 56,392 historical string-matcher rows (`historical_match`) |
| E/F matching | done, first version: `xmatch` 42 project pairs, 4,775 string anchors, 1,020 auto-strong, 3,515 candidates; B1 CV 30 % accepted / 83 % top-5 / 0 wrong; blind review 22 same / 0 different / 2 unsure of 24 |
| G semantics | pipeline running: `suggest.py next/import/score`; bench batches 2-3 (12 names): 0 exact, 1 prefix, 8 share an action word; production batch 5 (cluster 13): 5 accepted, 1 unknown |
| H types | not started |
| I query | `ref.py` live; primary session informed (message 2026-12-13) |
| J refresh | `refresh.sh` written (re-index, mapscan, matcher/clusters on anchor change); not yet run |
| ME catalogue | `clusters.py` v2 (resolution 2.0, strict keywords, Windows-twin prefixes): 1,561 communities; keyword labels weak (16 ME-labelled); needs better ME signals |

## Next actions (in order)

1. When the retry finishes: `src/tools/enrich/refresh.sh` (first run builds the stamp), commit.
2. Continue `suggest.py` production batches, one Sonnet `pes-namer` at a time, prompt as for batch 5
   (README section 8 row 3). Stop a run after a few batches and spot-check accepted names against the code.
3. ME catalogue: label from constants (rodata floats), SIMD density and Windows-twin prefixes rather than strings;
   second-hop string references (strings reached through pointer tables, e.g. `Match.cpp|MatchRetryWork::*`).
4. Stage H on a second derived copy: structure recovery for the clusters with project relevance; measure.
5. Diaphora: run only if a gap shows where its heuristics should help (decision in README section 4).

## Lessons

- Hex-Rays can run for minutes on one function; the in-process watchdog thread is starved by the GIL, so the
  external watchdog in `run_export.sh` is what works. Commit per function so long calls never hold the write lock.
- Do not edit `run_export.sh` while it runs (bash reads scripts incrementally); replace atomically or restart.
- A killed IDA run leaves unpacked components; `run_export.sh` deletes them before each run.
- Benchmarks: withholding all project pairs at once (and barring them from acceptance) understated the matcher
  (0 % / 19 %); cross-validation is the realistic setting. B2 is not independent.
- Naming agents skim long briefs: 6 functions per batch, "read every line" in the prompt; bench mode hides only
  the targets' own identities. Proposed names give the area and role, rarely the project's exact name.
- Worktree pre-commit needs `db/functions.sqlite`: `cp -c` from the main checkout, then `touch`.
- Many shell commands get rewritten by the `rtk` hook and need resubmission; Python patch scripts go in `.scratch/`
  inside the worktree (the isolation guard blocks writes to the main checkout via Edit/Write).
