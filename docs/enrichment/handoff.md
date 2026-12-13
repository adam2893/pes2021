# Enrichment handoff (live; update at every stage boundary)

Workstream doc: `docs/enrichment/README.md` (brief, rules, acceptance criteria, tool decisions; measured results in
sections 10-12). Branch `worktree-eboot-enrichment`, worktree `.claude/worktrees/eboot-enrichment`; not merged.
Query tool for everyone: `ps4ref-query` (a5a5bc9 on origin/master 589a1f0) approved by the user; the primary session
merges it after its rebuild_names, before the C27f post-merge gates (it owns the master checkout).
Data: `private-reference/enrichment/`. Writers use `ps4_work.sqlite`; readers `ps4_ref.sqlite` (atomic snapshots by
`publish.py`). Unraid / VM unavailable for about a week (user, 2026-12-13): do not try them.

## State (2026-12-13, third round)

| Area | State |
|---|---|
| Decompile | settled two-pass text in the reference (pass 1 in `dec_pass1`): ok 168,982, partial 615, fail 11, timeout 1 |
| Convergence | repro vs settled 88/100 small, 30/100 large; third pass 86/100 small, 49/100 large: no full third pass (README 12, 1b) |
| Matching | project-pair 44, reviewed-anchor 15, string-anchor 4,775, auto-strong 1,656, candidate 3,490; signals: graph, strings, indirect strings, rodata, immediates, tables, callee names, mapped globals |
| Benchmarks | B1 (53 project pairs) graph-driven; B3 (60 reviewed pairs, biased) feature-driven; reviews: auto-strong 37/3/0, anchors 12/4/5 |
| ME catalogue | `me_area` + `me/me_catalogue.md`: evidence seeds (step table, gravity, pitch constants, pad imports, referee strings/neighbours, camera/replay) |
| Structures | `sfamily` 4,127 / `sfield` 48,363 / `sptr` 1,490; type bench mixed on casts, raw offsets always removed |
| Notes pairs | conflicts were scanner artefacts; 5 unregistered pairs handed to the primary session (`mapscan/review_2026-12-13.md`) |

## Next actions

1. Anchor discovery round 2: three of the four unsure sibling-table pairs were resolved by unique byte-identical
   tables (now 15 reviewed anchors); pair 11 (246 vs 244 entries) stays unsure. Referee needs call-graph anchors
   (its Windows callers/callees: find PS4 twins among match-event dispatchers); OwnerObjective / PlayerSearch / Team
   need any distinctive anchor.
2. ME catalogue: tighten expansion (cap reached in five areas): weight by indirect edges and shared state, report a
   core per area.
3. Structures: type pointer fields from `sptr` (nested structs), then measure on pseudocode and on one naming bench.
4. Naming stays paused; next batches only for families next to project pairs / reviewed anchors.

## Lessons (new this round)

- The main checkout's master is the primary session's: prepare an integration branch with plumbing
  (`GIT_INDEX_FILE=... git read-tree/update-index/write-tree`, `commit-tree`) and ask it to merge.
- Discovery candidates need the review gate (5 of 21 wrong).
- Signal value differs by region (B1 vs B3); evaluate on both before changing defaults.
- Hex-Rays writes nested offsets with suffixes (`16LL`): regexes must allow them.
- Publishing: snapshot + rollback-journal mode + rename; never replace a WAL database file in place.
