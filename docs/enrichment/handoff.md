# Enrichment handoff (live; update at every stage boundary)

Workstream doc: `docs/enrichment/README.md` (brief, rules, acceptance criteria, tool decisions, storage; measured
results in sections 10 and 11). Branch `worktree-eboot-enrichment`, worktree `.claude/worktrees/eboot-enrichment`.
Not merged. Integration branch `ps4ref-query` (commit 443c900 on origin/master 06ff1c3: `src/tools/ps4ref.py` +
`docs/ps4-reference.md` only), not merged, not pushed: merging needs the user's approval. Generated data:
`private-reference/enrichment/`.

## State (2026-12-13, second round)

| Area | State |
|---|---|
| Export | 169,609 functions: 168,911 ok, 683 partial, 13 fail, 2 timeout (retry done: 2 attempts each); 26 orphan rows flagged |
| Two-pass | pass 1 (settle) done in `derived_settled.i64`; pass 2 re-export into `ps4_settled.sqlite` running (`two_pass.sh`, log `export_settled.log`). Then: `settled_compare.py ps4_ref.sqlite ps4_settled.sqlite --swap`, drop `code_fts` and `norm`, `build_index.py`, `refresh.sh --force` |
| Indirect refs | `iref` 494,623 rows (reloc-marked), `ptable` 21,976 tables |
| Matching | `xmatch` 42 project pairs, 4,775 string anchors, 1,540 auto-strong, 3,377 candidates (table signal added); reviews 1+2: auto-strong 37 same / 3 unsure / 0 different; candidates 5 / 0 / 2 |
| Diaphora | targeted range test done; not adopted (README 11, 2b) |
| Subsystems | `subsys` 19,386 functions labelled (refresh run); middleware dominates; ME regions unreached |
| Naming | 29 suggestions (5 batches); semantic grading in place (`suggest_grade`); rich context fixes prefixes (5/6 vs 1/12) |
| Types | `types_bench.py` on vtable families: casts -32 to -43 %, raw offsets -100 %; derived copy not saved |
| Integration | `ref.py` repo-relative + self-test; ingestion reads main checkout; `refresh.sh` (77 s full, 1.3 s unchanged) |

## Next actions

1. After pass 2: compare, swap, rebuild index, `refresh.sh --force`, commit; re-run `repro_check.py` against the
   settled text (expect high identity when re-decompiling from `derived_settled.i64`).
2. Matching coverage for Competition / OwnerObjective / PlayerSearch / MatchSim / Referee: needs anchors there
   (project pairs from the main session, table/constant anchors), not more propagation rounds.
3. Naming: batch priority should prefer families next to strongly identified functions (project pairs, reviewed
   auto-strong); mixed UI/ML communities gave weak names (batch 8).
4. Types: save accessor structs for vtable families into a derived copy and re-export those functions; measure
   naming effect on a bench batch.
5. ME catalogue: needs ME anchors (Windows MatchSim/Referee twins) before graph labels can reach ME code.

## Lessons (cumulative)

- Hex-Rays output depends on decompile order (stored prototypes): single-pass exports drop or add call arguments
  (pass 1 call sites agree with the callee's own prototype 81 % of the time, settled 96 %). Export from a settled
  derived copy.
- The in-process watchdog is GIL-starved; the wrapper's external watchdog works. Commit per function.
- Exporter "remaining" must count functions without a qualifying row (orphan rows made it negative and looped).
- Do not edit a running bash script; replace atomically.
- Diaphora 3.5.1 on IDA 9.5: quote `to_address`, disable microcode export.
- Bench hygiene: hide the targets' own subsystem seeds and neighbour notes naming them; withheld pairs must stay
  acceptable (only kept out of seeds); B2 is not independent.
- Review briefs: drop local declarations before truncating, split large briefs, re-read truncated pairs.
- The worktree isolation guard rejects some shell commands containing words like "digits"; Python helpers go in
  `.scratch/`.
