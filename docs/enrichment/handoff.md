# Enrichment handoff (live; update at every stage boundary)

Workstream doc: `docs/enrichment/README.md` (brief, rules, acceptance criteria, tool decisions; measured results in
sections 10-12). Branch `worktree-eboot-enrichment`, worktree `.claude/worktrees/eboot-enrichment`; not merged.
Query tool for everyone: `ps4ref-query` (a5a5bc9 on origin/master 589a1f0) approved by the user; the primary session
merges it after its rebuild_names, before the C27f post-merge gates (it owns the master checkout).
Data: `private-reference/enrichment/`. Writers use `ps4_work.sqlite`; readers `ps4_ref.sqlite` (atomic snapshots by
`publish.py`). Unraid / VM unavailable for about a week (user, 2026-12-13): do not try them.

## State (2026-12-13, fourth round + session 5 scheduler chain)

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
| Scheduler chain (session 5) | `me/sched/notes.md`: scheduler = cobra::game DispatcherImpl (Windows RTTI 0x142ac46a0; PS4 vtable 0x498b0f8 by shape + slot agreement); registration queued (cmd type 1) and applied by flush 0x2349aa0; listeners run as JobExecListener jobs between phase nodes of a job graph; job body 0x234ba60 routes queued messages by `(id & mask) == value`, default message {2} = tick; ExecListener tick 0x352ba0 calls target slot +0x18 (ctx, dt) or +0x20 (ctx) by global gate 0x5a7f80f; dt = MatchEnv f32 +0x5c / rate (default 54). Corrections: 0x352860 is a gate allocator, not a priority setter; registration integer = routing id, not priority (probable); referee targets +0xC0/+0xC8/+0xD0 |

## Decisions for the next session (user, 2026-12-13, after an external GPT review; all adopted)

Objective: an independent, evidence-backed reconstruction of the PS4 game's architecture, not a larger set of
Windows-PS4 matches. Reference preparation only: no match-engine implementation.

Evidence standards:
- Keep the existing confidence framework (`guess / probable / confirmed`; PS4 three confidences: identity, Windows
  equivalence, behaviour). Do NOT introduce a parallel E0-E3 scale. Add two fields per finding: static chain
  (`partial` / `complete`: complete = full assembly or structural chain read) and runtime (`unverified` /
  `verified`). Cross-platform corroboration recorded separately.
- Every substantive finding: platform + binary identity, addresses, the decisive instructions/pseudocode, evidence
  chain, confidence, alternatives, dependencies on other unverified findings. Never promote suggested names,
  synthetic structures (e.g. the majority "base implementation" of the entity family) or inferred relations into fact.
- Unresolved indirect calls are first-class records (call site, object source, slot offset, candidate targets,
  status) exposed by the query tool, never silently dropped.
- Deferred runtime-verification queue (blocked while the VM is down): hypothesis, addresses, expected observation,
  proposed probe, in the project's probe-plan form; PS4 cannot be run, so probes target Windows twins where they
  exist. Update frequencies (simulation vs animation vs render) mostly land here: static work records timestep
  constants, counters and phase conditions only; one scheduler tick is not assumed to be one frame.
- Where static evidence cannot settle something, record the blocker and move on; do not loop on dead ends.
- Method: targeted IDA assembly reads for specific unresolved links (registration triples in 0x2d65b0, delegate
  dispatch slot), not a general data-flow engine. Agents: CLAUDE.md limits stand (one Opus session, at most one
  Sonnet subagent at a time); parallelism = independent local scripts.

## Next actions (in order)

1. Scheduler chain: mostly done in session 5 (`me/sched/notes.md` F1-F9, runtime queue R1-R4, unresolved-call
   records). Remaining: the job-graph runner (DispatcherImpl +176, called from slot 4 0x23489c0) and phase executors
   (+192): where the phase graph (map +24 name -> begin/end nodes) is built, phase order, threading (Windows RTTI
   ThreadPool<JobExecutor>, JobExecJob, ExecTaskJob). Phase names have one string reference each (0x2d65b0), so
   the graph is probably defined from data or by interned names elsewhere; find the writers of map +24.
1b. New resource (use first for action 2): Windows RTTI (`private-reference/rtti/vtables.tsv`, 13,745 vtables with
   class names) mapped to PS4 vtables (`vtable` table) by slot agreement through already matched functions
   (xmatch) plus size/shape; gives class names for anonymous PS4 vtables (players, ball, referee, entity family).
   Store as a reference table with evidence and confidence, never as fact by name alone.
2. Object provenance and class identity (exec targets now known from F9: match+0x10..+0xB8 players, +0xC0/+0xC8/+0xD0
   referees, +0x7C0 ball, +0x788 control 0x2e20f0, +0x790 main 0x348850, +0x798 sub 0x34a910, +0xD8 0x37efe0;
   their slots +0x18/+0x20 are the per-tick updates): trace writes to Match+0x7C0 (ball) and Match+0xD0 (referee) back to
   allocation and constructor; prove or refute vtable 0x48123e8 for the ball by provenance, not proximity; 0x4812530
   stays unassigned until evidence; recover player-array layout, indexing, element types, construction. For the 14
   entity vtables: ctor/dtor pairs, object sizes, inherited layouts; primary vs secondary vtables, adjustment thunks,
   genuine inheritance; the three 28-slot vtables 0x4841a38 / 0x4841b28 / 0x4841db8 as a possible intermediate
   family; explain members with only 2-3 signature hits. The 12,795 `vinherit` pairs stay candidates: shared trivial
   functions, identical-code folding and common destructors do not establish inheritance.
3. MatchCommandListener 0x4813b28 (0x34ef20, 0x34e3c0, 0x34f0d0, 0x34f5e0): responsibilities, callers, command ids,
   payload layouts, dispatch, producers/consumers, relation to the scheduler. No names from the listener string alone.
4. Then trace simulation subsystems: ball update -> integration / collision / gravity readers (distinguish ball,
   character, environment physics, animation, generic maths); player update -> movement / animation / input / AI;
   referee update -> fouls / offside / discipline / rules; controller acquisition -> gameplay input (scePad calls alone
   are platform handling, not control logic). Timestep and state commit where visible.
5. Architecture-derived catalogue, separate from the exploratory `me_area` index (kept). Explain the 400 cap exactly
   (CAP in me_catalogue.py: frontier visited in insertion order, no ranking; count the excluded candidates); replace
   truncation with evidence-ranked, paged membership; correlated evidence (same string/global) counts once; known
   noise: referee seeds hit clothing/props/audio, camera seeds hit menu settings, two-level expansion pulls utilities,
   direct-call traversal misses virtual dispatch. Roles: core simulation, orchestration/dispatch, subsystem support,
   shared engine utilities, presentation/audio/animation, middleware/platform, UI/configuration, unresolved;
   multi-membership allowed with evidence. Measure precision on independently reviewed samples.
6. Benchmark B4 (freeze before any further matcher change; B1 and B3 are development sets, their numbers are not
   held-out results): ground truth independent of the matcher. Report library code (zlib, Lua 5.1, OpenSSL 1.1.0i:
   source-level identity) separately from game code; separate independently discovered pairs from matcher-found,
   manually verified ones (selection bias); include hard negatives (structurally similar, semantically different)
   and functions without a counterpart (abstention is correct there); many-to-many truth table with relation type
   (exact / inlined-into / split-across) and scoring rules for partial credit and abstention; precision, recall
   where supportable, top-k, false positives, abstentions; no global recall claims. Tuning and held-out data apart.
7. Query tool: expose classes / candidate classes, vtables and slots, ctors/dtors, layouts and field accesses,
   listener registrations, scheduler phases and priorities, resolved and unresolved indirect calls, ownership,
   counterparts, evidence and confidence, by extending ref.py (then the merged ps4ref.py via a new reviewed
   integration commit), not a parallel database. Findings must live in the reference, not only in Markdown.
8. Anchors: Referee via Windows callers/callees; Team / PlayerSearch / OwnerObjective / Lineup / MatchSim; review gate
   mandatory; pair 11 stays unsure. Naming: only targeted experiments on strongly anchored families.

Checkpoint report must separate new discoveries from regenerated inventories and earlier knowledge, and list:
resolved execution paths, verified class identities and layouts, scheduler and delegate findings, catalogue changes
and measured precision, cross-platform findings, blockers with the specific evidence needed.

## Lessons (session 5)

- Windows RTTI names the framework classes the PS4 binary leaves anonymous; check `rtti/vtables.tsv` before
  inferring a class from strings. Windows decompiles are not in `win_ref.sqlite` (dec empty): use
  `ida_query.py --platform win` on `ida-bench/db/native.i64`.
- Hex-Rays drops a preloaded `rsi` argument at some virtual calls (0x2d65b0 referee binds): check the assembly
  before trusting an argument list.
- In this worktree the Write tool refuses the main checkout's `private-reference/`; write in `.scratch/` and copy.

## Lessons (fourth round)

- The main checkout's master is the primary session's: prepare an integration branch with plumbing
  (`GIT_INDEX_FILE=... git read-tree/update-index/write-tree`, `commit-tree`) and ask it to merge.
- Discovery candidates need the review gate (5 of 21 wrong).
- Signal value differs by region (B1 vs B3); evaluate on both before changing defaults.
- Hex-Rays writes nested offsets with suffixes (`16LL`): regexes must allow them.
- Publishing: snapshot + rollback-journal mode + rename; never replace a WAL database file in place.
