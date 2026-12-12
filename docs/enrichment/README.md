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
