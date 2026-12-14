# PS4 EBOOT reference enrichment (workstream, branch `worktree-eboot-enrichment`)

Started 2026-12-13 in an isolated worktree, separate from the Master League session. Brief: the user's
"Whole-Binary EBOOT Reference Enrichment" specification (stages A-J plus match-engine preparation), summarised in
section 1. Live status and next actions: `docs/enrichment/handoff.md`.

Nothing here changes `src/game/`, `src/engine/`, regression references, `db/seeds/` or the canonical databases.
Generated material (pseudocode, inventories, candidates) is derived from the eboot and stays under
`private-reference/enrichment/`. This branch carries tooling and documentation only. Merging to master needs the
user's approval.

## 0. Scope (user decision 2026-12-13, sixth message; overrides earlier briefs where they conflict)

This is an offline static-analysis and reference-enrichment workstream that accelerates and supports the primary
PES 2021 project. It is not a second PES 2021 decompilation or reconstruction project.

| Owned here | Owned by the primary project |
|---|---|
| PS4 static decompilation and pseudocode quality | runtime investigation and VM debugging |
| Windows-PS4 function matching, especially where Windows code is protected (Denuvo) or relocated | behavioural verification and fidelity testing |
| RTTI-based class identification | gameplay reconstruction (algorithms, scheduler behaviour, physics, AI) |
| structure, object layout and vtable recovery | C++ implementation in `src/game/` and `src/engine/` |
| function naming and type recovery where evidence supports it | promotion of PS4 findings into seeds (`db/seeds/ps4`) |
| architectural indexing and subsystem entry points | |
| structured, searchable reference data through the query tool (`ps4ref-query`) | |
| reproducible extraction and enrichment tooling | |
| targeted static reads that directly help the primary project | |

Rules:
- No VM runs and no separate runtime-verification programme. A question that needs runtime evidence is written as
  an optional handoff to the primary project (`handoff_primary.md`). Runtime verification is not an acceptance
  requirement here.
- Do not reconstruct gameplay algorithms or subsystems for completeness. Recover enough architecture (entry points,
  owning classes, registration, dispatch slots, Windows counterparts) to make a system discoverable, then stop.
- Prefer work that benefits the whole executable: RTTI/vtable mapping, function matching, structure enrichment and
  reference database integration.
- The reference must stay useful whether or not the VM is available.
- Success is measured by how effectively the primary project can locate, understand and use PS4 evidence, not by how
  much of PES 2021 this workstream reconstructs.

Earlier briefs (section 1 "match-engine preparation", section 3 row ME, and the handoff's 2026-12-13 "independent
reconstruction of the PS4 game's architecture" objective) are read through this section. Reduced, deferred and
transferred items are listed in `handoff.md`. All earlier discoveries stand.

## 1. Brief (summary)

Turn the decrypted PS4 eboot into a persistent, searchable, continuously enrichable reference: complete function
inventory (A), resumable bulk Hex-Rays export (B), searchable sqlite + FTS reference (C), import of project
knowledge as anchors (D), cross-platform matching against Windows research without bulk Windows decompilation
(E), anchor-driven call-graph propagation with error containment (F), targeted semantic enrichment (G), type
recovery on a derived database (H), integration with existing query tooling (I), incremental updates (J), and
match-engine cluster catalogues (no implementation). Local processing only; canonical databases immutable;
confidences kept separate; measured benchmarks decide which tools stay.

## 2. Rules carried from the project (CLAUDE.md, guide 8.1 and 18.13)

- PS4 quotes: platform, image base 0, RVA. PS4 identities and Windows-equivalence candidates live in the
  enrichment sqlite; promotion goes through `db/seeds/ps4/*.tsv` with the three confidences (identity, Windows
  equivalence, behaviour) by the normal review process. No PS4 address in Windows seeds.
- **Windows names are never applied to the PS4 database** (guide 8.1). Cross-platform candidates are stored as
  rows, not as IDA renames, even in the work copy.
- Automatic outputs have their own classes (section 6) and never become `probable`/`confirmed` by score alone.
- Windows inventory (not decompilation) is extracted for matching features, failing closed on protected space
  exactly like `ida_query.py` (`.impdata` / >= 0x143D14000 only for eligible relocated bodies).
- No upload of binaries, pseudocode or databases to third-party services (section 4 decisions).
- Resources: at most two heavy jobs on the Mac; the driver waits while free memory < 35 % and stops when free
  disk < 5 GB. One enrichment IDA process at a time.

## 3. Acceptance criteria (stated 2026-12-13, before the large runs)

| Stage | Criterion |
|---|---|
| A | Inventory row for every IDA function of the work copy (169,609 expected from section 20 of `docs/ida-ghidra-assessment.md`); call, data, string, immediate and displacement tables populated; FDE comparison reports missing, extra and boundary-differing functions with counts. |
| B | Every function has a `dec` row with status `ok`, `partial` (JUMPOUT/`__asm`/`__halt` in output), `fail` (error recorded) or `crash`; a crash or hang does not stop the run; rerun resumes without redoing finished rows. Report counts per status; failures stay searchable through the inventory tables. |
| C | FTS query over all pseudocode returns in < 1 s; lookups by address, name, string, constant, displacement, caller/callee work from the CLI; storage measured. |
| D | All `db/seeds/ps4` rows imported with their three confidences and evidence; conflicts listed, not resolved. |
| E/F | Held-out benchmark: the project's PS4<->Windows pairs with equivalence `probable` are withheld from the anchors; report top-1, top-5, false-positive and unmatched rates, by size band, with and without graph propagation. A second, larger benchmark withholds unique-string anchor pairs and scores rediscovery without string features. No candidate becomes more than `auto-strong` without review. |
| G | Semantic proposals carry `suggested` confidence and evidence; naming accuracy measured on held-out named PS4 functions before any bulk use. |
| H | Types applied only to a derived copy; effect measured on a sample (pseudocode size, casts, matching). |
| I | One CLI (`src/tools/enrich/ref.py`) answers the stage I operations in text and JSON without opening IDA. |
| J | Incremental re-index and re-match without full rebuild; seed changes detected by hash. |
| ME | Cluster catalogue for the listed match-engine areas with evidence per cluster, all `suggested`. Revised by section 0: an entry-point index (owning class, registration, dispatch slot, Windows counterpart), not a reconstruction. |
| RTTI (added with section 0) | `rtti_map` rows for Windows RTTI vtables mapped to PS4 vtables, each with evidence and confidence; precision measured on vtables with independent identity; conflicts listed, not resolved. |
| Query (added with section 0) | Classes, vtables and slots, layouts, listener registrations and unresolved indirect calls answerable from `ps4ref-query` without opening IDA. |

## 4. Tool decisions (measured or checked 2026-12-13)

| Tool | State | Decision |
|---|---|---|
| IDA 9.5 + Hex-Rays (idalib) | installed | core; headless through `~/Applications/ida-mcp/venv` |
| Isolated IDAUSR | `private-reference/enrichment/idausr` (ida.reg only) | global `~/.idapro/plugins` never loaded by the pipeline and never modified |
| Diaphora 3.5.1 (AGPL-3.0) | installed globally (`~/.idapro/plugins/diaphora`, commit fcd7bdf) | to be benchmarked against the custom matcher; whole-program Windows export did not fit earlier time windows; cross-compiler matching is its weak case (`docs/ps4-assessment.md` 5) |
| BinDiff / BinExport | no IDA 9.5 arm64 build (`docs/ida-ghidra-assessment.md` 14) | not used |
| HexRaysPyTools, Classy | installed globally (interactive) | candidates for Stage H on a derived copy |
| RevEng.AI toolkit | installed globally | **not used**: requires uploading the binary to their service |
| Gepetto | not installed | **not used for bulk**: sends pseudocode to a cloud LLM; replaced by the local pipeline driven from this session (section 7) |
| Lumina (public) | IDA built-in | **not used**: sends function metadata to Hex-Rays; no PS4 game coverage expected. Private Lumina needs a separate server licence |
| FLIRT | `glibc_amd64` gave 89 likely false positives; no PS4 SDK signatures exist | no further use |
| Rizzo / byte signatures | same-compiler only (`sigs.py` already covers Windows) | not useful MSVC vs clang |
| Python deps | `~/Applications/enrich-venv`: networkx 3.7, rapidfuzz 3.14.7, numpy 2.5.5, pyelftools 0.33 | analysis outside IDA; sqlite 3.45 with FTS5 |

## 5. Pipeline and storage

| Step | Command | Output |
|---|---|---|
| work copy | `cp -c private-reference/ps4/ida-native/eboot.i64 private-reference/enrichment/db/eboot_work.i64` (APFS clone, sha256 `9b1082d3...` = canonical) | |
| A + B | `src/tools/enrich/run_export.sh all` (resumable; log `private-reference/enrichment/export.log`) | `private-reference/enrichment/ps4_ref.sqlite` tables `func chunk call icall dref sref imm disp dec meta` |
| C + D | `~/Applications/enrich-venv/bin/python src/tools/enrich/build_index.py <ref> [--only-new]` | `code_fts norm known` |

Exclusions: `private-reference/.gitignore` lists the clone, the IDAUSR and the sqlite as regenerable (they are
rebuilt from the canonical database and these scripts); curated TSVs and notes under `enrichment/` are backed up.

## 6. Confidence classes for automatic output

- `candidate`: produced by a matcher or propagation step, any score.
- `auto-strong`: mutual best, margin over the runner-up, and at least two independent signal families (for
  example graph neighbourhood plus shared rare constants). Still unreviewed.
- `suggested`: semantic name or role proposed by analysis (AI or rules).
- Project classes `guess / probable / confirmed` come only from seeds and review, never from these tools.

## 7. Semantic enrichment approach

No local LLM of useful quality runs on this 16 GB Mac alongside the main session, and cloud plugins would upload
pseudocode. Proposals are therefore produced by this Claude session or a briefed Sonnet subagent reading small
clusters from the local reference (the project's existing authorised AI tooling), written back as `suggested`.

## 8. Additional requirements (user, 2026-12-13, second message)

| # | Requirement | Implementation |
|---|---|---|
| 1 | Import unregistered mappings from notes and history | `mapscan.py`: pairs written in FINDINGS, docs, research and private notes (Windows address or project name, then `PS4 0x..`/`PS4 twin sub_..` on the same line) -> table `known_notes` (class `noted`, with sources, excerpt, both-read/tentative wording). First scan: 31 pairs, 23 registered, 5 unregistered, 3 with the PS4 side registered under another or no Windows side. pesrecomp's 2026-11-02 string matcher output -> table `historical_match` (56,392 candidate rows, top 5 per Windows function; never anchors or truth). |
| 2 | No benchmark leakage | `match.py --bench`: B1 (project pairs + notes pairs, withheld) reported for strings on/off x graph on/off. B2 (string-defined pairs) is labelled NOT independent: its truth is unreviewed and string-derived; it measures only rediscovery by non-string signals. A sample of new `auto-strong` matches goes to an independent reviewer (pes-skeptic, Sonnet) with both readings. |
| 3 | Automated semantic pipeline | `suggest.py next/import/score/status`: priority-ordered cluster batches, one Sonnet agent at a time, validated import (name shape, grounded evidence, no collision with project names), rejected rows kept with reasons, accepted names shown to later briefs as "suggested, unverified". Naming benchmark: `next --bench` hides project names, `score` compares. |
| 4 | Keep proposed names, identities and equivalence apart | Tables: `suggest` (proposed), `known` (project identities, three confidences), `known_notes` (written pairs), `xmatch` (matcher classes `project-pair`, `string-anchor`, `auto-strong`, `candidate`). `match.py` reads no suggestion; its only name signal is callee names present in both IDA databases. |
| 5 | Retry queue | `dec` rows with status `fail`, `timeout`, `crash` are the queue (`ref.py stats`); after the main export: `ps4_export.py decompile --retry-failed` with a longer watchdog; failures stay searchable through the inventory tables. |
| 6 | Measurements | `export_stats.py` (sampled every 5 min into `private-reference/enrichment/export_stats.tsv`): rows per status, 10/60-minute throughput, rolling estimate, ordinary vs large functions, storage, exporter RSS, free memory. |
| 7 | Integrity | 2026-12-13 10:00: canonical PS4 `9b1082d3...` and Windows `881ad672...` unchanged; the packed work copy still hashes canonical after two killed runs. A killed run leaves unpacked `.id0/.id1/.nam/.til` (1.2 GB, real disk use, not shared with the clone); the next open resumes from them. `run_export.sh` now deletes them before each run. Limit: Hex-Rays stores each decompiled function's guessed type, so output depends on processing order and on the state a run starts from; runs 2+ of the first export started from a killed run's unpacked state (types only). |
| 8 | Read-only query interface for the primary session | `src/tools/enrich/ref.py` (section 9). |

## 9. Query interface for the primary session (read-only)

    python3 /Users/Adam/Documents/pes2021/.claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py [--json] <command> ...

Opens `private-reference/enrichment/ps4_ref.sqlite` read-only (`mode=ro`; safe while the exporter writes, WAL).
Commands: `fn <rva|name> [--code]`, `search <fts>`, `str <text>`, `const <value>`, `disp <offset>`,
`graph <rva> [--depth D]`, `win <win_va|name>`, `related <rva>`, `known [text]`, `stats`, `ida <rva>`.
Output classes are printed with every match and suggestion; nothing from it is evidence for `probable` or
`confirmed` without the normal reading (guide 18.13 step 4).

## 10. Measured results (2026-12-13)

**Stage A/B export** (`run_export.sh`, idalib 9.5, M1 16 GB, alongside the main session's gates): 169,609 functions;
`dec` 168,921 ok, 692 partial, 18 fail, 4 timeout (+26 orphan rows flagged in `anomaly`). Large functions (>= 4 KB,
1,296): mean 1.5 s, max 61.7 s; ordinary (168,313): mean 13 ms, max 1.3 s. Wall time about 1 h 25 min including
restarts (rolling estimates mid-run ranged up to 7 h because large functions cluster at low addresses). Exporter
RSS 100-400 MB. Inventory pass 93 s (PS4), 125 s (Windows, 194,152 functions, 1,584 eligible `.impdata` bodies, 0
ineligible). Reference sqlite after index: 351 MB. Failures: call analysis 7, positive sp 6, stack frame too big 2,
too big function 2 (deterministic; fix per function on a derived copy only when one matters).

**Boundaries vs .eh_frame** (`fde_check.py`): 169,340 FDEs; match 118,897, `ud2` tail 48,335, IDA shorter 881, longer
430, FDE start not a function 797, function without FDE 1,066 (same as the import assessment).

**Index** (`build_index.py`): 71 s, 188 MB peak; lookups 35-180 ms (`ref.py fn/const/search`).

**Matching** (`match.py`, 28-45 s per run, 1.9 GB peak). Full run: 42 project pairs, 4,775 unique-string anchors,
1,020 `auto-strong` (283 graph-only with callee and caller support from >= 2 anchors), 3,515 single-family candidates.
Benchmarks (`bench5.log`):

| Benchmark | Config | Accepted correct | Top-5 | Accepted wrong |
|---|---|---|---|---|
| B1: 53 project pairs, 5-fold CV | strings on, graph on | 30 % | 83 % | 0 |
| | strings off, graph on | 28 % | 83 % | 0 |
| | strings on/off, graph off | 0 % | 13 % | 0 |
| B2: string-defined pairs, strings hidden (NOT independent) | graph on | 6-7 % | 39-41 % | 1 of 4,775 |

By size (B1, graph on): 128 B-1 KB 13/31 accepted, 31/31 top-5; 1-4 KB 1/12, 8/12; < 128 B 1/9, 4/9. Graph
propagation is what finds Master League twins; strings contribute one pair. First B1 run (all project pairs
withheld at once, and withheld functions barred from acceptance by a bug) gave 0 % / 19 %: kept as a lesson.

**Independent review 1** (pes-skeptic, Sonnet, blind: both bodies, no class or score; `review/verdicts.tsv`, table
`xreview`): 24 stratified pairs (8 graph-only auto-strong, 8 other auto-strong, 4 string anchors, 4 single-family
candidates): 22 same, 0 different, 2 unsure (bodies truncated in the brief). Small sample: an upper bound on the
error rate is not established.

**Naming benchmark** (`suggest.py --bench`, pes-namer Sonnet, targets' own identities hidden, neighbours shown):
batch 1 void (agent read 130 of 1,862 lines, all `unknown`: led to 6-function batches). Batches 2-3, 12 names:
exact 0, same subsystem prefix 1, action part shares a word 8 (mean action Jaccard 0.30 and 0.10). The area is
usually right (offers, counter-offers, transfer events); the project's exact names are not reproduced. Proposals
therefore stay `suggested` hints. First production batch (5, cluster 13): 5 accepted, 1 unknown, 0 rejected.

## 11. Second round (2026-12-13, user requirements of the third message)

**1. Accounting and integrity.** Unique functions 169,609 = 168,911 ok + 683 partial + 13 fail + 2 timeout (after the
retry pass: 21 queued, each attempted twice, 6 recovered). 26 further `dec` rows are orphans (addresses that are not
functions in the clean inventory; created in runs that started from a killed run's unpacked state), flagged in
`anomaly` (`dec_orphan`) and excluded from all counts; earlier totals (169,635) mixed them in. Attempts are separate
from status (`dec.attempts`: 169,614 rows with one attempt, 21 with two). Canonical PS4 `9b1082d3...` and Windows
`881ad672...` and the packed work copy re-verified after all runs. Reproducibility (`repro_check.py`, 400 sampled
functions re-decompiled from a clean open): identical 51/100 (first run, small), 4/100 (first run, large), 68/100
and 14/100 (later runs); none equal after normalisation. The first run differs as much as the later ones, so the
cause is decompile order, not the killed-run state: Hex-Rays stores each function's guessed prototype, and callers
decompiled later show different argument lists and casts (example: stored `sub_1A16A90(a1)`, clean
`sub_1A16A90(a1, 4521993)`). Remedy in progress: `two_pass.sh` settles all prototypes in a saved derived copy
(`derived_settled.i64`, pass 1 done: 169.6k functions in 3,437 s) and re-exports from it into `ps4_settled.sqlite`.
A refresh is reproducible only for the same pass order from the same starting copy.

**2. Matching.** Rejection reasons and per-signal ablations (`match.py --ablate`, B1 5-fold CV, 53 pairs):

| Signals | Accepted correct | Rank-1 | Top-5 | Wrong |
|---|---|---|---|---|
| strings / callee names / tables alone | 0 | 0-2 % | 0-2 % | 0 |
| rodata values / immediates alone | 0 | 2-6 % | 6-9 % | 0 |
| graph alone | 38 % | 38 % | 87 % | 0 |
| graph + strings, + names, + tables | 38 % | 38-40 % | 87 % | 0 |
| graph + rodata / + immediates | 36 % / 28 % | 43 % / 45 % | 85 % | 0 |
| all | 30-32 % | 49 % | 83 % | 0 |

Rank-1-correct pairs that are not accepted fail on: single-family support (one anchor; 6-10), the 1.3 margin
(8-12), not mutual best (1-5). Constant features add rank-1 hits but narrow margins. Weights were not retuned on
53 pairs (that would fit the benchmark). New signal: value-table contents (`tables.py`: first 32 bytes of read-only
items without pointers; 835 shared hashes); neutral on B1, but the full run grew `auto-strong` from 1,020 to 1,540
(319 using the table family) and gave the first accepted twins in Competition (10) and MatchSim (1).
Coverage gap: named Windows subsystems Competition 430, OwnerObjective 92, PlayerSearch 80, Team 35, Lineup 33,
MatchSim 20, Referee 14 have 0-10 accepted twins: the graph cannot reach regions without anchors.

Independent review 2 (blind, 30 pairs stratified by method, subsystem, size; truncated bodies re-read with
declarations removed): cumulative over both reviews (54 pairs): `auto-strong` 37 same / 3 unsure / 0 different;
`string-anchor` 6 / 1 / 0; single-family `candidate` 5 same / 2 different (both const-only). Candidates stay out
of the anchors. Nothing is promoted.

**4. Indirect references.** `indirect_refs.py` (bounded: 64 slots, depth 2; full chain kept) + `reloc_mark.py` (ELF
R_X86_64_RELATIVE table, 230,264 slots; the loader recorded no IDA fixups): 494,623 inferred rows in `iref`
(func 457,154, of which 453,379 reloc-backed; string 19,883 / 19,878; data 17,586 / 3,333), 21,976 tables in
`ptable` (9,003 all-function tables >= 3 slots: vtable / dispatch candidates). 1,144 functions gain strings they do
not reference directly (e.g. the `Match.cpp|MatchRetryWork::STEP_*` table read by `sub_2D2C10`). Direct
references stay in `dref`/`sref`; `iref` is never mixed into `call`.

**5. Subsystems.** `subsystems.py`: seeds from project pairs and matched named Windows functions (their
`subsystem`), middleware from direct and indirect strings (OpenSSL, Enlighten, Lua, CRI, Fox engine core, zlib);
propagation over calls (hubs removed), shared read-write globals and vtable co-membership; keywords and SIMD
density stored as hints only. 18,425 functions labelled (anchored 2,783, strong 8,419, weak 7,223); most strong
labels are middleware. A first version without an absolute score floor labelled 4,161 functions `UserClub` from 6
seeds: fixed (strong needs score >= 0.15; rows under 0.02 dropped).

**3. Naming.** Semantic grading against the project's written descriptions (`suggest.py grade-brief/grade-import`,
criteria purpose, subsystem, inputs, outputs, state changes, relationships; 0-2): baseline batches 2-3 (12):
purpose 1.42, subsystem 1.17, relationships 1.86 (inputs/outputs/state mostly `na`: the project text rarely
states them). Batch 7 with family selection, subsystem candidates from neighbours, project notes on neighbours and
the prefix vocabulary: subsystem prefix agreement 5/6 (batches 2-3: 1/12), purpose 1.0 (the two 0 scores were
truncated bodies). Low prefix accuracy before was a convention problem (project codenames such as `ComAgent` or
`PlayerEvent` cannot be read from code); context fixes it. Bench leaks found and closed before dispatch: targets'
own subsystem seeds, and neighbour notes naming a target. Briefs now drop local declarations before truncating.

**7. Integration.** `ref.py` resolves `private-reference/` from its own checkout (or the main checkout, or
`PS4REF_ROOT`), has `--selftest`, shows indirect strings, review verdicts and `suggested_unverified`. Branch
`ps4ref-query` (commit 443c900, on origin/master 06ff1c3, not merged, not pushed) adds only `src/tools/ps4ref.py` and
`docs/ps4-reference.md`. Ingestion reads `db/seeds/ps4` and `db/functions.sqlite` from the main checkout (master),
so `refresh.sh` picks up new project knowledge without this worktree's copy.

**2b. Diaphora, targeted** (`diaphora_range.py` + `diaphora_eval.py`; Diaphora 3.5.1 on derived clones, decompiler
off; ranges Windows 0x140EE0000-0x140FB0000 and PS4 0x1200000-0x1340000, 45 truth pairs inside). Two Diaphora issues
on IDA 9.5, worked around: `to_address` goes through `ast.literal_eval` (pass it as a quoted string), and the
microcode exporter raises `ValueError: invalid literal for int() with base 16: '}"'` (microcode export off). Export
2,477 PS4 / 2,238 Windows functions in about 2 min each. Diff: 0 `best`, 255 `partial`, 58 `multimatch`. On the 45
truth pairs: 9 correct, 5 wrong, 31 unpaired (the custom matcher under CV: about 38 % accepted correct, 0 wrong). Of
the custom matcher's accepted pairs in range, Diaphora agrees with 8 and disagrees with 1. Decision: no
whole-program Diaphora export; not an anchor source (precision on truth about 64 %); its pairs could at most become
one weak signal.

**6. Types** (`types_bench.py`, derived copy of the settled database, not saved): accessor-group structures built
from the family's stored `a1 + N` accesses and applied as the first parameter of methods sharing one vtable:

| Family (vtable) | Fields | Functions | Casts / 100 lines | Raw `a1+N` | Tokens |
|---|---|---|---|---|---|
| 0x495caf8 | 5 | 5 | 23.7 -> 16.1 | 35 -> 0 | 4,639 -> 4,493 |
| 0x495c770 (identical bodies: template twin) | 5 | 5 | 23.7 -> 16.1 | 35 -> 0 | 4,639 -> 4,493 |
| 0x49f6298 | 4 | 6 | 43.2 -> 24.7 | 37 -> 0 | 1,772 -> 1,582 |

A family chosen by call-graph proximity (UserClubTracker, batch 7) had too few first-parameter accesses: families
must be chosen by shared `this` (vtable co-membership), not by community. Effect on matching: none by construction
(the matcher uses instruction-level features). Effect on naming: not measured yet. HexRaysPyTools and Classy are
interactive (no headless use); not benchmarked.

## 12. Third round (2026-12-13, user requirements of the fourth message)

**Integration.** `ps4ref-query` rebuilt on origin/master 589a1f0 (commit a5a5bc9: `src/tools/ps4ref.py`,
`docs/ps4-reference.md`; diff reviewed: 2 files, read-only access, no data; merge-tree clean; self-test ok). The
primary session owns the checkout of master and confirmed it will merge after its rebuild_names and before the C27f
post-merge gates. Publication is now atomic: writers use `ps4_work.sqlite`; `publish.py` snapshots it (SQLite backup
API), switches the copy to rollback-journal mode, runs quick_check and renames it onto `ps4_ref.sqlite`
(`refresh.sh` ends with it). Ingestion picked up the primary session's two new PS4 seeds (project pairs 42 -> 44).

**1. Settled decompilation** (`two_pass.sh`; pass 1 settle 3,437 s, pass 2 export complete; `settled_compare.py`):
of 169,591 functions exported both ways 64,910 are identical; 104,681 differ (call arguments up in 17,734, down in
40,485; call arguments in differing functions 1,742,343 -> 1,519,451). Prototypes changed 50,180 (return type
25,503, parameter count 9,999). Status: partial->ok 68, fail->ok 2, timeout->ok 1, ok->fail 2, ok->timeout 1.
Call sites agreeing with the callee's own prototype (2 % sample): pass 1 80.1 %, settled 96.5 %. This is internal
consistency with Hex-Rays' callee analysis, not verified correctness; one checked case (`sub_1A16A90(a1, 0x450009u)`,
callee uses a2) shows pass 1 dropping a real argument. The settled text now backs the reference (pass-1 text kept in
`dec_pass1`): ok 168,982, partial 615, fail 11, timeout 1. Reproducibility from a clean open of the settled copy
(200 sampled): identical 88/100 small, 30/100 large (pass 1: 51-68 small, 4-14 large). A third pass (settle again,
re-decompile) is running (`converge.sh`, log `converge.log`).

**2. Anchor discovery** (`anchor_discovery.py`): named Windows functions of Competition, OwnerObjective,
PlayerSearch, Team, Lineup, MatchSim, Referee without an accepted twin whose top PS4 candidate is distinctive (>= 1.5
x the runner-up, rare shared table/string/rodata/immediate/indirect-string tokens): 21-22 eligible (19 Competition, 2
Lineup, 1 MatchSim). Blind anchor review (`anchors1/`): 12 same, 5 different, 4 unsure (sibling tables: Windows
table rows not visible to the reviewer). The 12 enter as class `reviewed-anchor` (`anchor_reviewed`); different and
unsure never seed. Without the review gate 5 wrong anchors would have seeded propagation. Coverage after the anchors
and two new signals: Competition 11 -> 22, Lineup 0 -> 1, MatchSim 1 -> 2; OwnerObjective, PlayerSearch, Team, Referee
still 0. Windows Referee functions (foul judging, DOGSO, impact speed, foul zones) carry no distinctive constants
(25.0, 145.0, -1.0) and five are relocated stubs: they need call-graph anchors, not features.

**4. Matcher generalisation.** New signals: Windows indirect references (`indirect_refs.py --platform win`, fail-closed:
pointer targets in protected space are recorded as `protected`, no content read; 14,465 indirect strings, 303,483
function pointers, 18,962 tables) feeding an `istring` family; read-write globals paired through round-0 anchors (114
pairs; family `global`). Benchmark B3 = 60 reviewed `same` pairs outside the seeds (selection-biased: the matcher
proposed them):

| Signals (5-fold CV) | B1 project pairs (53): accepted / top-5 | B3 reviewed pairs (60): accepted / top-5 |
|---|---|---|
| graph | 38 % / 87 % | 0 % / 8 % |
| graph + tables | 38 % / 87 % | 2 % / 37 % |
| graph + strings | 38 % / 87 % | 28 % / 50 % |
| graph + constants | 28-36 % / 85 % | 5 % / 67 % |
| all (incl. istring, global) | 32 % / 83 % | 62 % / 98 % |

No accepted-wrong in any configuration. Region matters: Master League transfer code is graph-driven, other code is
feature-driven. All signals stay on by default (small loss on B1, large gain on B3); no weights were fitted.
Matcher totals after this round: project-pair 44, reviewed-anchor 12, string-anchor 4,775, auto-strong 1,653,
candidate 3,497.

**3. Match-engine catalogue** (`me_catalogue.py`, table `me_area`, `me/me_catalogue.md`): seeds from evidence, not
keywords: match_flow 8 (the `Match.cpp|MatchRetryWork` step table read by 0x2d2c10 and seven co-readers
0x2d2c40-0x2d9810), physics 10 (gravity 9.8 / 9.80665 readers, 0x76f720-0x914cd0), pitch 1 (16.5 and 105), input 7
(callers of scePadGetControllerInformation / ReadState / SetVibration), referee 78 (strings `RefereeListener`,
`RetryAuto_OFFSIDE...`, twins of Windows referee neighbours), camera and replay (strings). Expansion over direct and
indirect (pointer-table) edges, two levels, without hubs, middleware or UI. Five areas reach the 400-member cap:
the seeds are reliable, the expanded areas are wide; confidence >= 2 members per area: camera 45, input 7,
match_flow 8, physics 23, pitch 2, referee 83, replay 81. No area is claimed to be the system its name suggests.

**5. Persistent structures** (`structs.py`, tables `sfamily`, `sfield`, `sptr`): 4,127 vtable families (methods share
`this`), 48,363 fields (18,196 seen in >= 2 functions with one width), 2,209 conflicting offsets, constructor
candidates (functions storing the family's vtable at a1+0) for 3,521 families, 1,490 pointer fields with
sub-offsets. Readers and writers per field are stored; names stay `f_<offset>`. Type benchmark on 9 families (3
middleware, 3 match-engine areas, 3 game): raw `a1+N` removed in 9/9, casts per 100 lines down in 5/9 and up in 4/9
(14.2 -> 23.6 at worst; 30.1 -> 15.3 at best), tokens down in 7/9. Typing fields from observed access types did not
change it (accesses are mostly `_DWORD`/`_QWORD`). Effect on naming not yet measured.

**7. Notes pairs.** The three apparent conflicts with db/seeds/ps4 are attribution errors of the scanner (the seeds
stand); the five unregistered pairs are documented with wording and suggested confidences in
`mapscan/review_2026-12-13.md` and handed to the primary session, which will register them in a later seed pass.

**8. Outage.** No Unraid / VM access attempted; all work local. Disk 39 GB free; canonical hashes unchanged.

**1b. Third pass** (`converge.sh`): settle again on a clone of the settled copy (169,649 functions, 2,505 s), then
re-decompile the same 200-function sample and compare with the pass-2 text: identical 86/100 small (clean
re-decompile of pass 2: 88/100) and 49/100 large (30/100). A further pass does not improve ordinary functions and
only partly converges large ones (about 1.3k functions >= 4 KB): no full third-pass export. The remaining
differences come from order-dependent type propagation inside a run, not from missing passes; exact reproduction
requires the same starting copy and the same order.

## 13. Fourth round (2026-12-13, fifth message): match architecture, vtables

- `ps4ref-query` merged by the primary session (master 5f6b24c); it also registered the five review pairs and two I3
  twins (refresh: project-pair 51). The export stats sampler (no longer needed) was stopped.
- `vtables.py`: complete vtable inventory from the ELF's R_X86_64_RELATIVE addends (runs of relocated function
  pointers): 13,115 candidates (median 5 slots), 12,795 inheritance candidate pairs (identical targets at equal
  indices). Finds tables never referenced as data (the match class).
- `me_arch.py`: listener registrations across 38 functions calling the listener naming function 0x2348350 (52
  registrations, 150 callbacks resolved); `me_entities.py`: 14-member match-entity class family sharing base slots.
- Architecture evidence chain (match class 0x4811d60, setup 0x2d5660 -> 0x2d65b0, frame phases collision_init /
  collision / post_collision / collision_end / exec / draw / camera / commit_registry, per-player / ball / referee
  listeners, match-owned referee at +0xD0 and ball at +0x7C0, ball forwarders, entity family, physics / input seeds)
  is in `private-reference/enrichment/me/architecture_notes.md` with the unresolved relationships.

## 14. Session 5 (2026-12-13): scheduler chain, then scope decision

- Scheduler-to-entity chain read statically (`private-reference/enrichment/me/sched/notes.md`, findings F1-F9):
  Windows RTTI names the framework (cobra::game::Dispatcher / DispatcherImpl, Listener, JobExecListener,
  match::*Listener); PS4 DispatcherImpl vtable 0x498b0f8 found by shape and slot agreement; registration is a queued
  command applied by the flush 0x2349aa0; listeners run as jobs on phase nodes of a job graph; the registration
  integer routes messages (probable), it is not a priority; ExecListener tick 0x352ba0 calls each target's slot
  +0x18 (ctx, dt) or +0x20 (ctx); exec targets of the match object listed. Corrections to section 13's notes are
  marked in `architecture_notes.md` ("Superseded").
- New resource: the Windows exe's MSVC RTTI (`private-reference/rtti/vtables.tsv`, 13,745 named vtables) names
  classes the PS4 binary leaves anonymous. Mapping it to the PS4 vtable inventory is now roadmap step 1.
- Scope decision (section 0): runtime questions moved to `handoff_primary.md`; scheduler internals and simulation
  tracing deferred or transferred; roadmap reordered around RTTI mapping, matching, structures and query integration
  (`handoff.md`).

## 15. Frozen benchmarks before RTTI mapping and matcher changes (2026-12-13, seventh message)

- BR v1 (`rtti_bench.py`, `bench/rtti_v1/`): 458 PS4 vtables named by constructor or name-getter strings that equal
  one RTTI class name form (366 corroborated by the same string in the Windows class's slots or constructors), 94
  Windows-only negative classes. sha256: pos d66690b4..., verified 21ab639f..., neg 39dc506a....
- B4 v1 (`b4_bench.py`, `bench/b4_v1/`): 438 Windows<->PS4 function pairs from slot correspondence of BR classes
  (destructor pair found structurally, cross-checked on Windows), 501 negatives (56 strict, 445 render-backend
  analogue). sha256: pairs 2d2ba20d..., neg 0b8ebdd7....
- Baseline of the current matcher on B4 (`bench_score.py`): accepted coverage 42.5 %, precision 100 %; without
  string anchors 0.2 %; top-5 49.5 %; strict false positives 0; 19 accepted answers on analogue negatives.
- Completion criteria and stopping conditions per stage: `handoff.md`.

## 16. Stage 1: RTTI class map (2026-12-13)

`rtti_map.py` writes `rtti_map` (one row per Windows RTTI vtable, 13,745) from three families: `slot-votes` (a
Windows slot function with an accepted cross-platform match votes for PS4 vtables holding the matched function at
the same slot or one later; functions in > 3 vtables do not vote), `name-string` (`rtti_bench.name_evidence`, the
class's exact unique name form in the PS4 constructor or name getter) and `reviewed` (identities established by
reading, `findings/rtti_reviewed.tsv` via `findings.py`).

| Measure | Result |
|---|---|
| rows | 13,745: auto-strong 452, candidate 572, reviewed 4, ambiguous 66 (kept with candidates), unresolved 12,651 |
| coverage of all RTTI vtables | 1,028 answered (7.5 %) |
| BR, vote family alone, truth functions barred (`--exclude-truth`), heldout | coverage 12/218 (5.5 %), precision 12/12; tune 20/240, 19/20 |
| BR strict negatives | 0 false positives in every run; analogue (Dx11) 3 auto-strong, 8 candidate (backend analogues) |
| BR, production rows (not independent: name-string is BR's truth) | 457/458 answered, all correct |
| Iteration 2 (matcher `candidate` rows as anchors) | +1.3 pp tune coverage, candidate precision 87.5 %: rejected by the stopping rule (< 2 pp) |

Reading: slot votes are limited by function-match coverage (6,494 accepted pairs); classes whose only distinctive
slot is a name getter (the judge/scenario families that dominate BR) are separable only by the name string.
Further class coverage comes from stage 2 (new function pairs feed new votes). Integrated: `ref.py class`,
`vtable`, `finding`, `ucall`, `fn` (vtable slots with class); published; master integration branch
`enrich-ps4ref-v2` (78fab10: `src/tools/ps4ref.py`, `docs/ps4-reference.md`) awaits the primary session's merge.

## 17. Stage 2: vslot signal (2026-12-14)

`vslot.py`: for each class with a PS4 vtable in `rtti_map`, the destructor position is found with B4's structural
rule (`b4_bench.align_classes`, shared code) and the other slots are paired (table `xvslot`, every pair with
evidence and conflict). Pairs merge into `xmatch` as `vslot-strong` (class `auto-strong` or `reviewed`) or
`vslot-candidate`, only where the Windows function has no answer and the PS4 function is free. A class whose
alignment contradicts an accepted match (seen: `ntl::NtlHelper`, slot order differs, like the DispatcherImpl
overloads) merges nothing (`class-layout`). Inherited functions shared by several vtables are paired only when all
aligned classes agree in both directions (`consolidate`). `refresh.sh` runs findings, rtti_map and vslot after the
matcher.

| Measure (B4 v1; evaluation runs use `rtti_map --exclude-truth` and `vslot --families slot-votes,reviewed`) | Before | After |
|---|---|---|
| B4 tune: accepted coverage / precision | 111/250 (44.4 %) / 100 % | 132/250 (52.8 %) / 100 % |
| B4 tune: coverage without string anchors | 1/250 (0.4 %) | 22/250 (8.8 %) |
| B4 heldout: accepted coverage / precision | 75/188 (39.9 %) / 100 % | 82/188 (43.6 %) / 100 % |
| B4 heldout: coverage without string anchors | 0/188 | 7/188 (3.7 %) |
| B4 strict negatives answered | 0 | 0 |
| B1 / B3 pairs answered by vslot | - | 1/62 / 1/48, both correct (mostly non-virtual code) |
| Shared-function pairs (not in B4): agreement with existing accepted matches (proxy) | - | 39 agree, 1 conflict |
| Production (all families): xmatch accepted | 6,499 | 6,866 (+367 vslot-strong); + 1,004 vslot-candidate |

Iteration 2 (shared functions) adds nothing measurable on B4 (excluded there by construction): step 2 stops under
its rule; the shared pairs stay, 77 strong and 343 candidate, with the proxy figure above.

## 18. Stage 3: class structure (2026-12-14)

`class_struct.py` writes `rtti_hier` (Windows MSVC RTTI chain for all 13,745 RTTI vtables: type name, base classes
with member displacement) and `class_info` (each of the 1,028 mapped classes: PS4 constructors, destructors, other
functions storing the vtable, object sizes from allocate-then-construct sites, sfamily id, Windows bases with their
mapped PS4 vtables). Roles from the order of vtable stores at `*a1`: constructor = last store is the class and every
earlier one a mapped base; destructor = first store is the class, later ones bases. Sizes: allocator size argument
position learned per allocator (>= 10 sites, >= 80 % at one position; only 0x2c2070, argument 1, qualifies).

| Measure | Result |
|---|---|
| hierarchy parsed | 13,745 / 13,745 Windows RTTI vtables |
| mapped classes with constructor / destructor / size / one size | 433 / 2 / 160 / 156 (of 1,028) |
| with sfamily / with a mapped base | 449 / 116 |
| check against sizes read by hand in session 5 | ObjectListener 0x58, ExecListener 0x80, CameraListener 0xA8, CommitRegistryListener 0xDE0: all equal |

Limits: classes constructed inline (base constructor plus a vtable store in the caller, e.g. PostCollisionListener)
get no constructor or size; destructors are found only where bases are mapped; sizes come from one allocator.
Stopping condition met (one automated pass over all mapped classes). Query: `ref.py class` shows constructors,
destructors, sizes and bases. `refresh.sh` runs it after vslot.

### 18b. Stage 3 supplement: destructors, layouts, fields, validation, readability (2026-12-14, session 7)

The section 18 pass left destructors almost empty (2 of 1,028: its store-order rule needs inline base vtable stores,
which clang does not emit) and stopped at class facts without layouts. Supplement, one automated pass:

- `class_struct.py` now locates the Itanium destructor pair in the PS4 vtable alone (`dtor_pair`: slot k+1 calls
  slot k or its one-jump thunk target, the rule B4 v1 froze; in B4 the independent Windows deallocator check
  rejected 3 of its alignments) and stores it as `class_info.dtor_pair` (D1, D0). A D1 body whose only vtable store
  is the class's own looked like a constructor: such functions leave `ctors`.
- `class_layout.py` writes `class_method` (function -> class, role `slot` / `inherited` / `ctor` / `D1` / `D0`),
  `class_field` (a1 accesses in the class's own functions, origin `own`, or in inherited slots, origin `base`;
  width conflicts kept) and `class_layout` (size, largest mapped base size, field extent, embedded polymorphic
  sub-objects from constructors: vtable stores at a1+N or a mapped constructor called on a1+N, `base` when N is the
  displacement of a polymorphic Windows base, else `member`, with checks).

| Measure | Before (18) | After |
|---|---|---|
| classes with destructor pair (D1, D0) | 2 (store order) | 293 |
| classes with constructor | 433 | 426 (51 constructor-role functions were D1 bodies) |
| class-role functions (distinct, non-inherited) | n/a | 7,845; 7,216 belong to exactly one class |
| fields | sfamily only (not per class) | 10,968 in 762 classes (own 10,874, base 94; width conflicts 921) |
| embedded polymorphic members | n/a | 530 (class known for 63) |

Validation (all reported, none used for tuning):

| Check | Result |
|---|---|
| field extent <= object size (classes with one allocation size) | 156 / 156 |
| largest mapped base size <= derived size | 5 / 5 (few decidable) |
| polymorphic Windows bases at displacement > 0 found as PS4 sub-objects at the same offset | 2 / 2 (6 more classes have no constructor: not decidable) |
| cross-platform field check: PS4 a1 field (offset, width) also accessed as [reg + offset] with the same width by the paired Windows function (frozen B4 v1 pairs with a1 fields) | 71 / 129 (55.0 %), control with shifted pairs 14 / 129 (10.9 %); 51 pairs only |
| session 5 hand-read sizes | unchanged, all equal (section 18) |

The cross-platform check supports that MSVC and clang layouts of these classes coincide in most fields; the misses
include Windows accesses through registers other than the one holding `this` and inlining differences, so it is a
lower bound on agreement, not a precision figure. Fields are named only `f_<offset>`; types are Hex-Rays access
types (`_DWORD`, `float`, ...), not recovered declarations.

Readability (query output only; the IDA database and stored pseudocode are unchanged, Windows names are not applied
to the PS4 database): `ref.py fn --code` now heads the pseudocode of a function that belongs to exactly one class
with that class and its rtti_map status, and writes that class's a1 field accesses as `this->f_<offset>` when the
width matches the field. Over the 7,216 single-class functions: 2,606 rewritten, 20,009 of 23,923 a1 field
expressions (83.6 %) shown as fields; the rest keep their raw form (width differs from the field's main width).
`ref.py layout <class>` prints a C-like declaration (size, bases, fields with readers / writers, embedded
sub-objects, checks). `ref.py fn` lists `class_roles`.

Circularity: class membership comes from rtti_map (slot votes through matched functions and constructor strings);
fields, roles and layouts are derived from it and feed nothing back (not the matcher, not rtti_map). Correctness of
a field therefore rests on the class's rtti_map status, shown in every output.

Limits: classes without a constructor or one allocation size get no size; inline-constructed classes (section 18)
still lack constructors; inherited fields come only from slots shared with a mapped base; non-polymorphic embedded
members are not detected. Stopping condition unchanged (one automated pass; manual reads on request).

## 19. Step 5: namespace index (2026-12-14)

`class_struct.py` also writes `ns_index` (per namespace, first two levels: RTTI classes, mapped to PS4, auto-strong,
reviewed, samples); `ref.py ns [prefix]`. Densest mapped areas: `mode::offline` 224 / 622 (172 auto-strong),
`menu` 224 / 984, `onlinemode` 46 / 237, `process` 56 / 634. Unmapped areas: templates (1,588), `commandautomake`
(830), `fox::ph` (167), `fox::impl` (141). Entry-point rows for named subsystems (owning class, registration,
dispatch slot, Windows counterpart) are added when the primary project names a subsystem; the match-engine
entries from session 5 are in `finding` (S5-F8, S5-F9). `ns` is not yet in the master integration branch (v3).
Session 7: `ns`, `layout`, class roles and annotated pseudocode are in integration branch `enrich-ps4ref-v4`
(370091f, parent master 60e56a4, supersedes v3 and v2), itself superseded by `enrich-ps4ref-v5` (b814778, adds `ps4_class_roles` in `win`); v5 merged into master as 9c29238.

## 20. Supplementary benchmark REL v1: relocated Windows functions (2026-12-14, session 7)

BR v1 and B4 v1 stay frozen and unchanged. B4 has 7 pairs whose Windows slot function is a stub of a relocated
body and none in its `win-relocated` stratum (which tests the body address). `rel_bench.py` builds REL v1
(`bench/rel_v1/`, sha256 in `rel.sha256`, file read-only; the build refuses to overwrite) over the 1,584 relocated
bodies the classifier lists as ordinary (`db/relocated_ordinary.tsv`; nothing else in .impdata is used). A function
is its stub; answers on stub or body count. Truth without matcher output: `slot` (the 7 B4 v1 pairs) and `string`
(52 one-to-one unique-string pairs, strings >= 6 characters, unique on each side, stub and body counted as one
Windows function). Split by sha1 of the stub. No negatives. The first build was discarded before any scoring (a
string with an embedded newline broke the TSV; strings are now whitespace-normalised).

| Stratum | n | accepted coverage / precision | no-string coverage / precision | top-5 |
|---|---|---|---|---|
| all | 59 | 56 / 56 correct (94.9 %, 100 %) | 5 / 59, 5 correct | 51 / 59 |
| slot | 7 | 7 / 7 correct | 5 / 7, 5 correct | 2 / 7 |
| string | 52 | 49 / 49 correct (94.2 %) | 0 / 52 | 49 / 52 |

Reading: relocated functions with distinctive strings are already paired correctly, but by the string-anchor
family, which uses the same evidence as the `string` truth; the independent evidence is the 7 `slot` pairs (all
correct, 5 without strings). String-free matching of relocated functions is therefore measured on 7 pairs only; a
larger independent set would need reviewed pairs. Score: `rel_bench.py score <bench/rel_v1> <ps4_ref.sqlite>`.

## 21. Stage 6: targeted anchors and naming (2026-12-14, session 7); workstream close

Anchors. The listed families (Referee, Team, PlayerSearch, OwnerObjective, Lineup, MatchSim) have no distinctive
candidate left: `anchor_discovery.py select` re-proposed only the six anchors1 pairs already judged different or
unsure (it now skips reviewed pairs). Widened to every subsystem with named Windows functions: 21 candidates
(`anchors2/`), blind review by a Sonnet skeptic: 14 same, 5 different, 2 unsure; the main session downgraded three
caveated `same` (pair 13 truncated PS4 excerpt, 17 multipliers equal only modulo 2^31, 21 month table order not
read) to unsure (reviewer file kept as `verdicts.tsv.reviewer`). 11 enter `anchor_reviewed` (yield 52 %, above the
50 % stop line). After `refresh.sh --force`: accepted matches 6,866 -> 6,904 (reviewed-anchor 15 -> 26, auto-strong
1,656 -> 1,683). Next discovery round: 0 eligible, so Stage 6 stops (no distinctive candidates remain).

Benchmarks after the refresh, evaluation mode (`rtti_map --exclude-truth`, `vslot --families slot-votes,reviewed`,
on a copy, deleted after): B4 tune 132/250 accepted (52.8 %), heldout 82/188 (43.6 %), string-free 22/250 and 7/188,
precision 100 %, strict false positives 0: identical to section 17 (the new anchors lie outside B4 classes). Scoring
the published reference directly gives heldout 67.0 %: that number includes BR-truth leakage (class identity from
the truth strings feeds vslot, whose pairs are B4's truth form) and is not a measurement. REL v1 unchanged (56/56).

Naming by provenance (`naming_metrics.py`; PS4 functions 169,609):

| Source | Kind | PS4 functions |
|---|---|---|
| project identities (`known`) | reviewed | 64 |
| reviewed anchors / matcher review `same` | reviewed | 26 / 48 |
| accepted twin of a named Windows function | automatic | 73 |
| class role, class auto-strong or reviewed / candidate (new in 18b) | automatic | 2,731 / 4,528 |
| agent suggestions | automatic | 29 |
| any reviewed / only automatic / any | | 138 / 7,321 / 7,459 (4.40 %) |

Windows side: 6,752 anonymous Windows functions have an accepted PS4 twin; for 59 the twin is a mapped class's
constructor (`win_ctor_leads.py`, `leads/win_ctor_leads.tsv`); in 55 of them the Windows function (or its relocated
body) itself references that class's Windows vtable, a check independent of the pair and of the class map. Slot
functions are not leads (Windows RTTI already gives their class). `ref.py win` shows `ps4_class_roles`.

Circularity check: `match.py` rebuilds `xmatch` from seeds, project pairs and reviewed anchors and never reads
`suggest`, vslot rows or class tables; `rtti_map` votes exclude vslot statuses; class tables, naming metrics and leads
only read. Names are never written to IDA, `func.name` or `db/seeds`.

Workstream status: roadmap steps 1-7 done; stage completion criteria met (stage 5 subsystem entry rows remain on
request). Coverage added: stage 3b 4.3 % of PS4 functions (class identity), stage 6 0.02 % (pairs). Further work
only on a primary-project request (named subsystem entry rows, manual class reads, review of the leads).

## 22. Public dashboard section "PS4 Eboot Analysis" (2026-12-14, session 7)

Presentation only; no new analysis. The section lives in the existing public dashboard (`adam2893/pes2021-dashboard`,
`ps4.js`, mount `#ps4-eboot`) and is kept apart from the reconstruction's implementation and fidelity figures.

Data flow:
1. `refresh.sh` (after every refresh or targeted enrichment) runs `bench_eval.py` (leak-free BR / B4 / REL scores on a
   copy of the work database, stored in `meta('bench_eval')`), `class_layout.py` (stores validation and annotation
   metrics in `meta('class_layout')`), publishes the reference, then `win_ctor_leads.py` and
   `dashboard_export.py`, which writes `docs/ps4-eboot.json` in this branch.
2. The JSON is committed here and carried to master by an integration branch (plumbing commit, merged by the primary
   session, as for `ps4ref.py`); GitHub Actions cannot read `private-reference/`, so the file is generated locally.
3. On every master push, `.github/workflows/deploy-pages.yml` copies `docs/ps4-eboot.json` with `summary.json` and
   `data.json` to the public repository, where `scripts/validate.mjs` checks shape, accepted-only pair rows and the
   absence of path and pseudocode markers before deployment.

Sources (single source of truth: the published reference): `func`, `dec`, `vtable`, `vinherit`, `rtti_map`,
`rtti_hier`, `class_info`, `class_layout`, `class_field`, `class_method`, `xmatch`, `anchor_reviewed`, `xreview`,
`ns_index`, `finding` / `ucall` / `rtti_reviewed` (curated TSVs under `findings/`, extended this session with the
earlier architecture discoveries S4-A1..A9, S5-F2, S5-F10, S7-A1..A2), `me_listener`, `me_callback`, `me_entity`,
`me_area`, meta rows; `db/functions.sqlite` for Windows names and subsystems already public; and
`docs/enrichment/dashboard_history.json` for the stage narrative, historical measurements (earlier states, with README
references), the architecture diagram text and the leakage warning.

Deliberately excluded: pseudocode, disassembly, bytes, string and table contents (beyond curated finding summaries),
suggested names (counted only), candidate pair rows (counted only), the `source` column of findings (private note
files), file paths, databases and benchmark truth files. `dashboard_export.check_public` refuses an export containing
a path, a notes-file or TSV name, or a pseudocode marker; the public validator repeats the core checks.

Refresh by hand: `src/tools/enrich/refresh.sh` (or, without re-running the matcher, `bench_eval.py`, `publish.py`, then
`dashboard_export.py` with the arguments in `refresh.sh`), commit `docs/ps4-eboot.json`, and prepare the next
integration branch. Future targeted enrichment appears automatically: new curated findings enter the Architecture
list, new reviewed anchors and identities move the provenance counts, new class mappings and layouts extend the class
records, and benchmark scores are recomputed in evaluation mode. Narrative entries (a new stage) are added to
`dashboard_history.json`.
