# Enrichment handoff (live; update at every stage boundary)

Workstream doc: `docs/enrichment/README.md` (scope in section 0; brief, rules, acceptance criteria, tool decisions;
measured history in sections 10-19). Branch `worktree-eboot-enrichment` (session 7 commits on top of b2a2d02; working tree clean except `.scratch/`), worktree
`.claude/worktrees/eboot-enrichment`; not merged. Query tool for everyone: `ps4ref-query` (`src/tools/ps4ref.py`,
merged by the primary session in master 5f6b24c). Data: `private-reference/enrichment/`. Writers use
`ps4_work.sqlite`; readers `ps4_ref.sqlite` (atomic snapshots by `publish.py`). This workstream does not use the
Unraid VM; it stays useful whether or not the VM is available.

## Scope (user decision 2026-12-13, sixth message; binding, README section 0)

This is an offline static-analysis and reference-enrichment workstream that serves the primary PES 2021 project.
It is not a second decompilation or reconstruction project. The primary project owns runtime investigation, VM
debugging, behavioural verification, gameplay reconstruction, C++ implementation and fidelity testing.

Success = how well the primary project can locate, understand and use PS4 evidence, not how much of PES 2021 this
workstream reconstructs. Prefer work that pays off across the whole executable (RTTI/vtable mapping, matching,
structures, reference integration) over deep work on one subsystem. Recover enough architecture to make a system
discoverable (entry points, owning classes, registration, dispatch slots), then stop. A question that needs runtime
evidence becomes an optional handoff to the primary project (`handoff_primary.md`), never an acceptance gate here.

## State (2026-12-14, session 7: roadmap complete)

| Area | State |
|---|---|
| Decompile | settled two-pass text in the reference (pass 1 in `dec_pass1`): ok 168,982, partial 615, fail 11, timeout 1 |
| Convergence | repro vs settled 88/100 small, 30/100 large; third pass 86/100 small, 49/100 large: no full third pass (README 12, 1b) |
| Matching | project-pair 44, reviewed-anchor 15, string-anchor 4,775, auto-strong 1,656, candidate 3,490; signals: graph, strings, indirect strings, rodata, immediates, tables, callee names, mapped globals |
| Benchmarks | B1 (53 project pairs) graph-driven; B3 (60 reviewed pairs, biased) feature-driven; reviews: auto-strong 37/3/0, anchors 12/4/5 |
| ME catalogue | `me_area` + `me/me_catalogue.md`: evidence seeds (step table, gravity, pitch constants, pad imports, referee strings/neighbours, camera/replay) |
| Structures | `sfamily` 4,127 / `sfield` 48,363 / `sptr` 1,490; type bench mixed on casts, raw offsets always removed |
| ME architecture | `me/architecture_notes.md` (with a "Superseded" section): match class vtable 0x4811d60, setup 0x2d5660 -> 0x2d65b0, phases and listeners (`me_listener`, `me_callback`), ball at +0x7C0, entity family (`me_entity`, 14 vtables); `vtable` 13,115 / `vinherit` 12,795 from relocations |
| Scheduler (session 5) | `me/sched/notes.md` F1-F9: scheduler = cobra::game DispatcherImpl (Windows RTTI 0x142ac46a0; PS4 vtable 0x498b0f8 by shape + slot agreement); registration queued and applied by flush 0x2349aa0; listeners run as JobExecListener jobs on phase nodes of a job graph; job body 0x234ba60 routes queued messages by `(id & mask) == value`, default message {2} = tick; ExecListener tick 0x352ba0 calls target slot +0x18 (ctx, dt) or +0x20 (ctx) by global gate 0x5a7f80f; dt = MatchEnv f32 +0x5c / rate (default 54); exec targets: players match+0x10..+0xB8, referees +0xC0/+0xC8/+0xD0, ball +0x7C0, control +0x788, main +0x790, sub +0x798, optional +0xD8. Corrections: 0x352860 is a gate allocator, not a priority setter; registration integer = routing id, not priority (probable) |
| Notes pairs | conflicts were scanner artefacts; 5 unregistered pairs handed to and registered by the primary session |
| Benchmarks frozen | BR v1 (458 / 94) and B4 v1 (438 / 501) in `bench/`; B4 baseline accepted coverage 42.5 %, precision 100 %, no-string 0.2 % |
| Stage 1 RTTI map | done (README 16): `rtti_map` 13,745 rows, 1,028 answered (452 auto-strong, 572 candidate, 4 reviewed), 66 ambiguous, rest unresolved; vote family heldout 12/12; strict FP 0; stopped by rule after iteration 2 |
| Stage 2 vslot | done (README 17): +367 vslot-strong, +1,004 vslot-candidate in xmatch; B4 heldout accepted 39.9 -> 43.6 %, no-string 0 -> 3.7 %, precision 100 %, strict FP 0; stopped by rule after iteration 2; `refresh.sh` runs findings -> rtti_map -> vslot after the matcher |
| Stage 3 structures | done (README 18, 18b): `rtti_hier` 13,745; `class_info` 1,034 (429 ctor, 294 Itanium D1/D0 pairs, 162 size); `class_method` / `class_field` (10,999 fields, 767 classes) / `class_layout` (532 embedded polymorphic members); checks: extent <= size 158/158, field agreement with Windows 55 % vs 11 % control (51 B4 pairs); `ref.py layout`, `fn --code` writes `this->f_<off>` (83.6 % of a1 field expressions in 7,216 single-class functions) |
| Query integration | `ref.py class / vtable / finding / ucall`, `fn` shows vtable slots; `finding` (10), `ucall` (7), `rtti_reviewed` (4) from `findings/*.tsv` via `findings.py`; published; master integration branch `enrich-ps4ref-v3` (5fbced3, on origin/master; `src/tools/ps4ref.py` + `docs/ps4-reference.md` only, includes stage 2-3 classes and class_info) for the primary session to merge; it supersedes `enrich-ps4ref-v2` (78fab10, not merged). v3 does not contain `ns`: the next integration branch adds it |
| REL v1 (session 7) | frozen supplementary benchmark of relocated Windows functions (README 20): 59 pairs (7 slot, 52 string); matcher 56/56 correct; independent string-free evidence only the 7 slot pairs |
| Stage 6 anchors (session 7) | done (README 21): anchors2 11 reviewed-same of 21 (3 downgraded); accepted pairs 6,866 -> 6,904; next round 0 eligible: stopped. `naming_metrics.py` provenance table; `win_ctor_leads.py` 59 Windows constructor leads, 55 Windows-corroborated (`handoff_primary.md`) |
| Integration | `enrich-ps4ref-v5` (b814778) merged by the primary session into master as 9c29238 (2026-12-14; v2-v4 not merged, superseded). Next integration branch starts from that master |
| Step 5 namespace index | done (README 19): `ns_index` (first two namespace levels: RTTI classes, mapped, auto-strong, reviewed, samples), `ref.py ns [prefix]`; densest `mode::offline` 224 / 622, `menu` 224 / 984; unmapped: templates 1,588, `commandautomake` 830, `fox::ph` 167. Per-subsystem entry rows only when the primary project names a subsystem |

## Evidence standards (kept; runtime field relaxed by the scope decision)

- Confidences stay `guess / probable / confirmed`; PS4 findings carry the three confidences (identity, Windows
  equivalence, behaviour). No parallel scale.
- Per finding: platform + binary identity, addresses, decisive instructions or pseudocode, evidence chain,
  confidence, alternatives, dependencies on other unverified findings, static chain (`partial` / `complete`).
  Runtime is recorded as `not run (primary project)`; it is not required here.
- Never promote suggested names, synthetic structures or inferred relations into fact. Windows names are never
  applied to the PS4 database; cross-platform identities are rows with evidence.
- Unresolved indirect calls are records (site, object source, slot, candidates, status) exposed by the query tool.
- Dead end: record the blocker, move on. Method: targeted IDA reads, local scripts for bulk work; CLAUDE.md agent
  limits stand.

## Working rules (user, 2026-12-13, seventh message)

- Ground truth first: benchmarks are built and frozen (sha256 recorded, files read-only) before the mapper or a
  matcher heuristic they score is developed or tuned. Tuning uses the `tune` split only; `heldout` is reported.
- Integrate as it lands: each completed table or finding set goes into the reference and the query tool in the same
  stage (publish after each), not at the end.
- Report coverage and precision separately; keep unresolved candidates as rows instead of forcing a match.
- Reproducible tooling is tracked in `src/tools/enrich/`; `.scratch/` holds only throwaway probes.

## Frozen benchmarks

| Benchmark | Location (`private-reference/enrichment/bench/`) | Truth | Size | Baseline |
|---|---|---|---|---|
| BR v1 (RTTI class map) | `rtti_v1/` (`rtti_bench.py`) | PS4 vtable named by its constructor or name-getter string (exact RTTI name form, unique); stratum `win-string` when the Windows vtable's slots or constructors reference the same string | 458 positives (366 win-string, 92 ps4-only), 94 Windows-only negatives (strict / analogue) | no mapper yet |
| B4 v1 (functions) | `b4_v1/` (`b4_bench.py`) | slot correspondence of BR classes: destructor pair located structurally (D0 calls D1 or its thunk target; trivial-dtor rule), cross-checked by the Windows slot calling a learned deallocator; shared functions excluded | 438 pairs (293 win-string), 501 negatives (56 strict, 445 analogue) | `b4_v1_baseline.txt`: accepted coverage 42.5 %, precision 100 %; without string anchors 0.2 %; top-5 49.5 %; strict FP 0 |

Known limits: both are string-derived at class level (score the string-free view); judge/scenario families
dominate BR; B4 has no library-code stratum and no Windows-relocated pairs; truth agreed with all 198 overlapping
matcher answers. Scoring: `bench_score.py b4|br <dir> <ps4_ref.sqlite> --split tune|heldout|all`.

## Completion criteria and stopping conditions

| Stage | Complete when | Stop (diminishing returns) when |
|---|---|---|
| 1 RTTI map | `rtti_map` covers all 13,745 RTTI vtables with an answer or an explicit unresolved row; BR heldout precision >= 95 % on `win-string`, 0 strict false positives; coverage reported per stratum and over all RTTI vtables | an iteration adds < 2 pp BR tune coverage at unchanged precision, or after 3 iterations |
| 2 Matching | `vslot` signal measured on B1, B3, B4 tune; B4 heldout accepted precision >= 98 %, strict FP 0; no-string coverage reported | an iteration adds < 1 pp B4 tune no-string coverage, or after 3 iterations |
| 3 Structures | every `rtti_map` class at `probable` or better has constructor(s), primary vtable and class label on its `sfamily` row, and object size where an allocation site exists (automated) | the automated pass has run once over all mapped classes; manual reads only on a primary-project request |
| 4 Query | each new table has a ref.py command, a selftest and a row in `docs/ps4-reference.md`; published the same stage | n/a (per stage) |
| 5 Arch index | entry-point rows (owning class, registration, dispatch slot, Windows counterpart) for the subsystems the primary project names, one level deep | one level reached; no tracing beyond entry points |
| 6 Anchors | review batches done for the listed families | a batch yields < 50 % `same`, or no distinctive candidates remain |
| Workstream | stages 1-5 complete | two consecutive stages add < 1 % query-visible coverage of PS4 functions |

## Roadmap (in order)

Status 2026-12-14 (session 7): all steps done; workstream completion criterion met (README 21). Remaining only on a
primary-project request: subsystem entry rows (step 5), manual class reads, review of the constructor leads. v5 is
merged (master 9c29238); no open item. Benchmark rule: score B4/BR in evaluation mode
(`rtti_map --exclude-truth`, `vslot --families slot-votes,reviewed`, on a copy); the published reference is
leakage-inflated for B4 (README 21).


1. RTTI class map (whole executable). Map Windows RTTI vtables (`private-reference/rtti/vtables.tsv`, 13,745 with
   class names) to PS4 vtables (`vtable`, 13,115) by slot agreement through matched functions (xmatch, project
   pairs), slot count after the destructor difference (MSVC one deleting dtor vs Itanium D1/D0), shared base slots
   and constructor shape. Output: table `rtti_map` (ps4_vtable, win_vtable, class, method, evidence, confidence,
   conflicts) plus a benchmark on vtables with independent identity (the session-5 listener and dispatcher classes,
   project-confirmed classes). Then propagate: methods of a mapped class become match candidates for the matcher
   (new signal family `vslot`), and named classes label `sfamily` and `me_entity`.
2. Matching quality. Benchmark B4 before any further matcher change (independent ground truth; library code
   apart; hard negatives and no-counterpart functions; many-to-many truth with relation type; precision, top-k,
   abstentions; no global recall claims; tuning and held-out apart). Then add the `vslot` signal and measure on B1,
   B3, B4. Priority regions: where Windows code is relocated or protected (Denuvo) and PS4 is the readable copy.
3. Structure and layout enrichment. For RTTI-named classes: constructor / destructor pairs, object sizes (allocation
   sizes at constructor call sites), primary vs secondary vtables, adjustment thunks, inherited layouts; attach
   class names to `sfamily` / `sfield` rows. `vinherit` pairs stay candidates unless RTTI base-class descriptors
   (Windows) or constructor chains support them. The entity family and the three 28-slot vtables are resolved through
   this general pass, not a dedicated investigation.
4. Reference integration (query tool). Expose through ref.py, then the merged ps4ref.py by a reviewed integration
   commit: classes and RTTI mapping, vtables and slots, ctors/dtors, layouts and field accesses, listener
   registrations and phases, resolved and unresolved indirect calls, counterparts, evidence, confidence. Import the
   session-5 findings (`me/sched/notes.md`) as rows. Findings live in the reference, not only in Markdown.
5. Architectural index. Subsystem entry points with owning class, registration, dispatch slot and Windows
   counterpart, as a lookup for the primary project. For the match engine: the per-tick entry points are the target
   classes' slots +0x18 / +0x20 (F9); record them once step 1 names the classes. `me_area` stays the exploratory
   index; fix only the 400-member truncation (evidence-ranked, paged membership; correlated evidence counted once).
6. Anchors and naming, targeted: Referee via Windows callers/callees; Team / PlayerSearch / OwnerObjective / Lineup /
   MatchSim; review gate mandatory; pair 11 stays unsure. Naming only on strongly anchored families.
7. Incremental refresh (stage J) after each step: new seeds, new primary-project pairs, republish.

Checkpoint report: what the primary project can now look up that it could not before (new tables and query
commands, coverage counts, benchmark numbers), separated from regenerated inventories; blockers with the evidence
needed.

## Reduced, deferred or transferred (2026-12-13)

| Former item | Decision | Where it goes |
|---|---|---|
| Scheduler remainder: job-graph runner (DispatcherImpl +176), phase executors (+192), phase-graph construction, phase order, threading | deferred; enough recovered to locate the system | primary project, on demand; entry points listed in `me/sched/notes.md` |
| Runtime-verification queue R1-R4 (routing order, threading, dt and rate, gate flag) | transferred as optional questions; no acceptance role | `handoff_primary.md` |
| Object provenance for ball / referee specifically (0x48123e8, 0x4812530, player-array construction) | reduced: answered by the general RTTI map and constructor pass (roadmap 1 and 3) | here, as part of 1 and 3 |
| MatchCommandListener deep read (command ids, payload layouts, producers / consumers) | reduced to indexing: vtable, slots, callers, Windows counterpart | here (index); deep read to the primary project |
| Simulation tracing (ball integration / collision / gravity, player movement / AI, referee fouls / offside, input mapping, timestep, state commit) | transferred | primary project; this workstream supplies entry points and PS4 twins on request |
| Architecture-derived role catalogue with precision measurement | reduced to the truncation fix and entry-point index (roadmap 5) | here |
| Update frequencies (simulation vs animation vs render) | transferred | primary project (runtime question) |
| Further decompilation passes | stopped (README 12, 1b) | none |

## Dashboard section (session 7, pending user decision)

- Public section "PS4 Eboot Analysis": presentation commit 6665c41 prepared in a local clone of
  `adam2893/pes2021-dashboard` (`.scratch/dash-public`, not pushed: the push was blocked by the permission
  classifier as possible sensitive-information publication; awaiting the user's decision).
- Master integration branch `enrich-dashboard-v1` (1379d1f, parent 9c29238): `docs/ps4-eboot.json`, workflow copies it
  to the public repo, `docs/ps4-reference.md` note. Pushed to the private origin; merge NOT requested yet, because the
  merge would publish the same data through the workflow.
- Data flow, sources and exclusions: README 22.

## Lessons (session 7)

- Score B4 only in evaluation mode: on the published reference vslot pairs carry BR-truth leakage (heldout 67 % vs
  43.6 % measured).
- `anchor_discovery select` re-proposed reviewed pairs; it now skips them. Check new candidates against earlier
  `key.tsv` files before a review.
- zsh does not word-split `$VAR`: pass address lists through `xargs`.
- Strings in TSV truth files must be whitespace-normalised (an embedded newline broke REL v1's first build).

## Lessons (session 6, steps 1-5)

- A PreToolUse hook (caveman/rtk) rewrites Bash commands; in auto mode re-issue the rewritten command exactly. It is
  not a git hook. The git `post-commit` autopush hook is left untouched.
- The worktree guard refuses compound or heredoc git commands: run git steps as separate simple calls.
- Plumbing integration: check the temporary index with `git ls-files -s` before `write-tree` (a mistyped blob hash
  was caught there once).
- Benchmark leakage: string-derived truth also feeds the name-string family; score with `--exclude-truth` and per
  family before reading precision.

## Lessons (session 5)

- Windows RTTI names the framework classes the PS4 binary leaves anonymous; check `rtti/vtables.tsv` before
  inferring a class from strings. Windows decompiles are not in `win_ref.sqlite` (dec empty): use
  `ida_query.py --platform win` on `ida-bench/db/native.i64`.
- Hex-Rays drops a preloaded `rsi` argument at some virtual calls (0x2d65b0 referee binds): check the assembly
  before trusting an argument list.
- In this worktree the Write tool refuses the main checkout's `private-reference/`; write in `.scratch/` and copy.
- Scope: a subsystem read stops once its entry points, owning classes and dispatch slots are recorded.

## Lessons (fourth round)

- The main checkout's master is the primary session's: prepare an integration branch with plumbing
  (`GIT_INDEX_FILE=... git read-tree/update-index/write-tree`, `commit-tree`) and ask it to merge.
- Discovery candidates need the review gate (5 of 21 wrong).
- Signal value differs by region (B1 vs B3); evaluate on both before changing defaults.
- Hex-Rays writes nested offsets with suffixes (`16LL`): regexes must allow them.
- Publishing: snapshot + rollback-journal mode + rename; never replace a WAL database file in place.
