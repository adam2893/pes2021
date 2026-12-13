# Enrichment handoff (live; update at every stage boundary)

Workstream doc: `docs/enrichment/README.md` (brief, rules, acceptance criteria, tool decisions; measured results in
sections 10-12). Branch `worktree-eboot-enrichment`, worktree `.claude/worktrees/eboot-enrichment`; not merged.
Query tool for everyone: `ps4ref-query` (a5a5bc9 on origin/master 589a1f0) approved by the user; the primary session
merges it after its rebuild_names, before the C27f post-merge gates (it owns the master checkout).
Data: `private-reference/enrichment/`. Writers use `ps4_work.sqlite`; readers `ps4_ref.sqlite` (atomic snapshots by
`publish.py`). Unraid / VM unavailable for about a week (user, 2026-12-13): do not try them.

## State (2026-12-13, fourth round)

| Area | State |
|---|---|
| Decompile | settled two-pass text in the reference (pass 1 in `dec_pass1`): ok 168,982, partial 615, fail 11, timeout 1 |
| Convergence | repro vs settled 88/100 small, 30/100 large; third pass 86/100 small, 49/100 large: no full third pass (README 12, 1b) |
| Matching | project-pair 44, reviewed-anchor 15, string-anchor 4,775, auto-strong 1,656, candidate 3,490; signals: graph, strings, indirect strings, rodata, immediates, tables, callee names, mapped globals |
| Benchmarks | B1 (53 project pairs) graph-driven; B3 (60 reviewed pairs, biased) feature-driven; reviews: auto-strong 37/3/0, anchors 12/4/5 |
| ME catalogue | `me_area` + `me/me_catalogue.md`: evidence seeds (step table, gravity, pitch constants, pad imports, referee strings/neighbours, camera/replay) |
| Structures | `sfamily` 4,127 / `sfield` 48,363 / `sptr` 1,490; type bench mixed on casts, raw offsets always removed |
| ME architecture | `me/architecture_notes.md`: match class vtable 0x4811d60, setup 0x2d5660 -> 0x2d65b0, frame phases and listeners (`me_listener`, `me_callback`), referee at match+0xD0, ball at +0x7C0, entity family (`me_entity`, 14 vtables); `vtable` 13,115 / `vinherit` 12,795 from relocations |
| Notes pairs | conflicts were scanner artefacts; 5 unregistered pairs handed to the primary session (`mapscan/review_2026-12-13.md`) |

## Next actions

1. ME architecture: identify the ball's own class (0x48123e8 likely) and the player / referee classes among the 14
   entity vtables (constructors writing those vtables; which match fields they are stored in); find which slot the
   exec delegate calls on its target; trace call paths from the entity exec methods to the gravity readers
   (physics), to the scePad callers (input) and to the referee strings; record each link with its evidence in
   `me/architecture_notes.md`.
2. ME catalogue precision: rebuild areas from the architecture (entity methods, listener callbacks) instead of
   seed proximity; classify core / dependency / shared infrastructure / uncertain; report why five areas hit the cap
   (hubs below 60 callers and indirect edges both widen the frontier).
3. Anchors: Referee via Windows callers/callees (match-event dispatch), Team / PlayerSearch / OwnerObjective; review
   gate mandatory; pair 11 stays unsure.
4. Structures: attach the entity family and match object to `sfamily` (inheritance from `vinherit`), pointer-field
   types from `sptr`; expose `sfamily/sfield/vtable` through ref.py (`struct` command) and later ps4ref.py.
5. Benchmark B4: independently selected pairs outside Master League (e.g. project-named Windows functions with
   reviewed PS4 twins found by humans, or library functions with source-level identity such as zlib/Lua), not
   matcher-proposed; report by size, stub, indirect dispatch.
6. Naming: only targeted experiments on strongly anchored families, with structure context.

## Lessons (new this round)

- The main checkout's master is the primary session's: prepare an integration branch with plumbing
  (`GIT_INDEX_FILE=... git read-tree/update-index/write-tree`, `commit-tree`) and ask it to merge.
- Discovery candidates need the review gate (5 of 21 wrong).
- Signal value differs by region (B1 vs B3); evaluate on both before changing defaults.
- Hex-Rays writes nested offsets with suffixes (`16LL`): regexes must allow them.
- Publishing: snapshot + rollback-journal mode + rename; never replace a WAL database file in place.
