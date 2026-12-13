# PS4 EBOOT reference enrichment (workstream, branch `worktree-eboot-enrichment`)

Started 2026-12-13 in an isolated worktree, separate from the Master League session. Brief: the user's
"Whole-Binary EBOOT Reference Enrichment" specification (stages A-J plus match-engine preparation), summarised in
section 1. Live status and next actions: `docs/enrichment/handoff.md`.

Nothing here changes `src/game/`, `src/engine/`, regression references, `db/seeds/` or the canonical databases.
Generated material (pseudocode, inventories, candidates) is derived from the eboot and stays under
`private-reference/enrichment/`. This branch carries tooling and documentation only. Merging to master needs the
user's approval.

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
| ME | Cluster catalogue for the listed match-engine areas with evidence per cluster, all `suggested`. |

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
