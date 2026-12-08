# Guide v5: change summary (approved 2026-12-08)

Companion to `pes-workflow-guide-v5.md` (draft; v4 stays authoritative and unchanged until approval). Section numbers cited by `CLAUDE.md`, the plans and seeds (2, 7.5, 9.3, 10.4, 10.5, 17, 18.2a, 18.5) are unchanged. New sections: 5.1, 7.6, 7.7, 8.1, 10.7, 10.8, 11 items 4-8, 18.6-18.11.

## Retained (content as in v4, possibly shortened)

- Goal, honest scale statement (1); strategy table and three tracks (3).
- Hard rules 2 to 10: evidence before names, reading is not verification, counts beat traces, acceptance criteria first, community research as map, three material kinds, offline, uncertainty, portable code has no platform.
- Section 4 layout and material classes; third-party code read not copied; Sider as reference with the 2026-12-01 MIT attribution rule (9.3).
- Section 6 layout notes; stub-following rule; run-time versus file-image caution.
- Naming database columns and rules (7.3), constants decoding (7.4), AI naming procedure (7.5), referee and competition pilots (9.5, 9.6, shortened).
- Hook rules (9.2); behaviour verification (9.4); layering and portability contract (10.2); format table (10.3); fidelity tiers (10.4) and flow through tracks (10.5); original UI runtime requirements (10.6).
- Track A items (11); verification checklist for community research (12, condensed); pesrecomp keep list (13, condensed); tooling lessons (14).
- Milestone table 1-14 (15) with statuses; Master League phase decisions (15.2); reporting rules (17, 18.4); gates A-E (18.2); stage definitions S1-S2-UI-ME (18.2a, order unchanged); Mac-first contract (18.3); fidelity policy (18.5, all four amendments).

## Updated

| Item | v4 | v5 |
|---|---|---|
| Decompiler policy | Ghidra project from pesrecomp; IDA database "beside the exe" | 7.6: IDA 9.5 default interactive reader, corrected Ghidra for automation and second reading, corroboration rule, guarded MCP, canonical databases |
| Relocated-code rule | ".impdata is not analysed wholesale"; address-based wording in places | 6 and 2.1: allowlist (`relocated_ordinary.tsv`, classifier), fail closed, oracle may execute allowlisted bodies |
| Versions | one pinned exe; PS4 eboot as cross-check | 5: 1.01.00 pinned; 1.07.02 and PS4 are other versions; no assumed equivalence; 5.1 reference provenance |
| PS4 | matcher results, "treat as guess" | 8.1: three confidences, separate seeds, Windows corroboration before use in `src/game/` |
| Offline rule | repo pushed to GitHub; derived material stays local | 4: two-repo backup split, Gitea LFS for `private-reference/`, Unraid server and VMs allowed for derived material, no remote additions; public dashboard documented as an approved exception |
| Raw addresses | stated as "never hold a raw game address" in src/game | 2.10 and 10.2: provenance comments and RE tools allowed; production code never depends on addresses (decision 2026-12-01) |
| Hardware and efficiency | rule 11 with `-j2` and one run | 2.11 and 2.12: principle only; operational numbers stay in `CLAUDE.md` |
| VM | Windows VM for oracle, CrossOver as helper | 9.4: Unraid VM via `vm.sh`, never Parallels; probe rules |
| Milestone statuses | v4 18 table of 2026-11-20 | 15: statuses refreshed from the plan, handoff and assessment documents (see conflicts below for gaps) |
| Stage order | S1b, S1c, S1d, S2, UI, ME | 18.2a: S1e inserted after S1d (decision 2026-12-03), status column |
| Gate D | constructor in progress | 18.2: met for tested scope; both start types; unported branches raise issues |
| Gate E | save/load and lifecycle bullets | 18.2 and 10.8: versioned save, older versions refused, no migration yet, deterministic continuation; lifecycle unverified |
| Baselines | named C2, C8 | 18.7: procedure without identifiers (proposal, attribution, reproduction run, approval, provenance, historical refs) |
| Evidence levels | one sentence in 10.4 and 15.2 | 18.6: five classes, three source classes, FL27 never vanilla, 10-seed spread rules, gates once per integration |
| Fidelity vocabulary | exact / behavioural / approximate / free / unimplemented | 10.4: four levels (exact, behavioural, approximate, free); unimplemented is an implementation status; three separate axes (status, fidelity, confidence) |
| Modding | 11 plus 18.5 B | 11 items 4-8: tiers, resource versus hook compatibility, load order and conflicts, modded database under v1.01.00 rules |
| S2 list | 18.2a bullets | 18.2a S2 scope adds the 2026-12-01 audit items (MlTables split, player view, match-result type, decompiler wrapper) |

## Removed (and the superseding decision)

| Removed from v4 | Superseded by |
|---|---|
| Rule 11 text "one long run at a time" and the "[superseded]" marker | `CLAUDE.md` hardware limits (2026-11-28); v5 2.11 states the principle |
| v4 header "v4 supersedes earlier cross-platform gates" and "What changed from v3" list | v5 header; the v3-to-v4 changes are history in v4 |
| Historical v3 changes list (goal is platform-agnostic, Track B as oracle, pesrecomp stopped) | Folded into 3 and 13; the original text remains in v4 |
| "[superseded in part]" owner/privacy paragraph (publication wording) | 4 (backup split, 2026-12-03) and owner decision 2026-11-21 |
| Section 5 "IDA database already exists beside the exe, move to `private-reference/pc/`" and the to-do list (record patched hash, get FL_2026, confirm CrossOver) | 7.6 canonical databases (2026-12-06 promotion); FL_2026/PES2020 unavailable (FINDINGS "Not available"); CrossOver not part of the plan |
| Section 7.2 seed address lists (Aoba names with addresses, hex) | Seeds in `db/seeds/` and `RE-INVENTORY.md`; addresses are provenance, not specification |
| 9.5 chain addresses and thresholds | Seeds and FINDINGS; v5 keeps the chain by role |
| 10.6 "UI research may run in parallel or later; does not displace the constructor" wording | 10.6 last bullet (sequential switching, simulation priority kept) |
| 15.1 historical status of 2026-11-18 | 15 status column; detail in FINDINGS |
| 18.1 Step 8 narrative (line counts, commit, baseline C2 files, three duplicated helpers) | `docs/engineering-audit-2026-11-18.md`; v5 18.1 keeps one line |
| 18.2 Gate D "Progress (2026-11-22)" K1-K6e list and "[superseded]" note | Plan sections 17-35; v5 18.2 Gate D states done |
| 18.5 amendment 1 "current approved baseline (now C8)" | v5 18.5.1 and 18.7 (no identifiers) |
| 18.5 closing paragraph (the bounded engineering audit and roadmap reassessment) | Done: `docs/engineering-audit-2026-12-01.md`; its durable findings are in 18.2a S2 scope |
| Reference to the 188,117-row Ghidra export and `ghidra_import.py` / `ghidra_query.py` as the project to reuse | Corrected Ghidra v2 (`ghidra_import_corrected.py`) in 7.6; the original is kept as history |
| Recommendation "Ghidra primary, IDA selectively" in `docs/ida-ghidra-assessment.md` section 1 (not v4, noted for completeness) | Decisions 2026-12-06 (assessment sections 11, 21; `CLAUDE.md` Decompilers) |

## Relocated (out of the guide, to a named place)

| Content | Now lives in |
|---|---|
| Commit hashes, baseline identifiers, branches, merge state, post-merge verification | `docs/session-handoff.md` |
| Work queue, session decisions, pending approvals, VM queue | `docs/session-handoff.md`, `docs/vm-capture-queue.md` |
| Baseline reference provenance entries | `private-reference/remediation/REFERENCE_PROVENANCE.md` |
| Individual findings, residuals of B3, B7a, B10, U9, C26-series corrections | `FINDINGS.md`, handoff section 3, S1b inventory and triage |
| S1b batch composition B1-B10 and row classification | `docs/s1b-triage-2026-11-29.md` (guide 18.2a points to it) |
| T7 per-criterion status table, measured spreads | `docs/t7-promotion-assessment-2026-12-05.md` |
| FL27 criteria C1-C2 and onward | `docs/fl27-acceptance-criteria-2026-12-07.md` |
| N0-N5 and L0-L5 acceptance wording | `docs/ml-career-lifecycle-plan.md` (v5 18.10 keeps one line each) |
| Exe version provenance details (version resource, build paths, PS4 eboot identity) | FINDINGS "Pinned exe" and "PS4 eboot identity" |
| Database and tool measurements (function counts, benchmarks, `.pdata` arbitration) | `docs/ida-ghidra-assessment.md` sections 19-21 |
| Engineering audit counts (CMake targets, markers) | `docs/engineering-audit-2026-12-01.md` |

## Conflicts and unclear evidence (not resolved by guessing)

1. **Fidelity vocabulary versus port table.** `db/seeds/ports/` use `exact | behavioural | free`; v5 standardises on exact, behavioural, approximate, free. Port-table schema changes are planned for S2 (final correction 3).
2. **Milestone 9b status.** Last evidence is the v4 note of 2026-11-29 (placement, labels, fonts, compositor). v5 now says "partially implemented, paused pending the UI stage" (final correction 5).
3. **S1d status.** Resolved: S1d is active and partly implemented (N0, N1, N3 merged; N2 poster read, further posters open). The earlier "not started" in the plan (2026-11-29) is stale.
4. **Section 12 rows.** Resolved by FINDINGS 2026-11-02 (follow-up): debug strings 4 of 4 and stubs 2 of 2 passed; the position-compatibility bytes row stays open (final correction 11).
5. **Patched exe in mod tier 3.** Resolved by owner decision 2026-12-08: unsupported by design for direct execution and binary hooks (final correction 2).
6. **Milestone 7.** v4 said "Partial"; the 2026-12-01 audit and handoff do not update it. v5 keeps "partial, recorded-corpus replay not done" from v4 logic.
7. **Milestone 5 count.** v4 gave 1,141/1,141 cited addresses; the handoff says 1,492 cited. v5 drops the number (durable form: zero gaps), the exact current count lives in the handoff.
8. **Hooks path.** v4 plans a Sider-loaded hook DLL for Gate B. Later sources do not revisit it; the handoff has no Gate B work. v5 keeps it as a plan, not an implemented path.
9. **PS4 version.** Owner says v1.08 or v1.03; binary string says 1.00.00. Unresolved (FINDINGS). The eboot hash is authoritative for research identity; the update version is never inferred from the internal string. A `param.sfo` would settle it.
10. **Gate E wording on the baseline.** v4 18.2 has the national and club job states as unverified; no newer evidence found. Unchanged.
11. **Unraid server reach.** CLAUDE.md allows derived material on "the user's own Unraid server and its VMs"; the 2026-11-30 and 2026-12-03 decisions are recorded there only. v5 repeats it as a boundary, not extended.
12. **Handoff continuation prompt** still says "pes-workflow-guide-v4.md is the authoritative specification". It must change with approval (see below); not edited here.
13. **Handoff stage order.** Handoff section 1 lists "S1c ... S1d ... S1e ... S2, UI, ME" as in v5; the plan section 38 (the original definition) predates S1e. v5 follows the handoff and lifecycle plan.

14. **Public dashboard scope.** Resolved by owner decision 2026-12-08: kept and documented exactly in 4 as an approved exception to the offline rule (final correction 1).

## Proposed CLAUDE.md changes (minimal, no growth; apply only on approval of v5)

1. Line 3 (`The full plan is ...`): replace `pes-workflow-guide-v4.md` with `pes-workflow-guide-v5.md` (v4 and v3 are kept as history).
2. Keep "Section 18 holds the current status, the gates and the Mac-first rules": still true in v5 (18.1-18.11). No change.
3. Decompilers heading line: change `docs/ida-ghidra-assessment.md` sections 19-20 to sections 19-21 (21 holds the promotion and safeguards).
4. Fidelity policy line "guide 18.5": unchanged. Hard rules "(from guide section 2)": unchanged. "guide 7.5", "guide 9.3", "guide 10.4/10.5": unchanged (numbers kept).
5. Offline rule: add one short clause noting the approved public dashboard exception, with a pointer to v5 section 4 (no other CLAUDE.md growth).
6. No other edit. Verification and persistent-state principles in CLAUDE.md remain as the operational form of v5 18.6 and 10.7; do not copy v5 text into CLAUDE.md.

Also on approval (not CLAUDE.md): in `docs/session-handoff.md` continuation prompt, `pes-workflow-guide-v4.md` -> `pes-workflow-guide-v5.md`; header comment of the draft line in v5 removed; v4 gets no edit.

## Review corrections (main session, 2026-12-08)

- S1d status corrected from "partly researched; not implemented" to "active, partly implemented" (N0, N1, N3 merged; git history and handoff section 2 item 5). Conflict 3 resolved by that evidence.
- Tool names `aoba_symbols.py`, `aoba_xref.py`, `verify_aoba.py`, `verify_census.py`, `verify_strings.py` are pesrecomp tools (pesrecomp `tools/`), not repo paths: checked present.
- Milestone 2 wording corrected: "mobile half no longer required" was not a recorded decision; v5 now states the v4 definition (macOS only) and places the iPad attempt under milestone 13.

## Final corrections (2026-12-08)

Owner-approved; each grounded in the named sources.

1. **Public dashboard** (4): replaced with the exact workflow description (`deploy-pages.yml`, `summary.json`, `data.json`, `index.html`, published and unpublished scope, approved exception, scope change needs approval). Known stale item recorded: `docs/build_data.py` docstring still says `data.json` is not published.
2. **Patched executables** (11, tier 3): direct execution and binary hooks unsupported by design; data, assets and equivalent functionality via portable interfaces not precluded; other official versions possible as separately verified reference sources.
3. **Fidelity terms** (10.4, 10.5, 18.5, 18.11, 16): exact, behavioural, approximate, free; free defined; unimplemented is a status; three separate axes; port-table schema change planned for S2, no reclassification without evidence.
4. **PS4 package version** (5, 16): unresolved; eboot hash authoritative; never inferred from the internal string.
5. **Milestone 9b** (15): "partially implemented, paused pending the UI stage", evidence kept. UI stage row (18.2a) no longer says "in parallel".
6. **10.7**: observable transactional semantics (commit points, what readers observe) required; live snapshot copies not mandated (decided by evidence, A7); pointer and refcount layout mandate removed.
7. **8.1**: RTTI claim qualified as "not found in an independent parse of the dynamic tables" (assessment reads it as absence, scoped to that parse); PS4 may become preferred static source for ME subsystems if a feasibility assessment supports it; Windows remains authoritative.
8. **18.9, 18.8 A8**: VM as source of FL27 data distinguished from the Mac host that executes the reconstruction (Unraid only for headless offload).
9. **18.7**: representation-only refresh requires unchanged behavioural outputs, owner approval and a provenance record (5.1 aligned).
10. **Operational limits** (2.11, 7.6, 14): numbers removed; one line points to `CLAUDE.md`.
11. **Section 12**: table has eight rows; FINDINGS 2026-11-02 closed debug strings and stubs (7 of 8 passing); position-compatibility bytes stays open.
12. **Parallel wording** (3, 18.2a UI row): reconciled with one primary session and sequential task switching.
13. **T7** (18.8): transient status removed; A1-A8 criteria kept; status points to `docs/t7-promotion-assessment-2026-12-05.md`.
14. **This summary**: S1d conflict corrected; dashboard, patched-exe, fidelity and 9b conflict entries updated; CLAUDE.md proposals updated (line 3, sections 19-21, offline-rule clause).

## Applied on approval (2026-12-08)

- v5 draft markers removed; v5 authoritative; v4 unchanged.
- CLAUDE.md (gitignored; backed up through the local-extras Gitea repo, not this repo): guide reference v4 -> v5; ida-ghidra-assessment sections 19-21; one clause in the offline rule recording the approved dashboard exception (pointer to v5 section 4).
- Guide references v4 -> v5 in `.claude/agents/pes-namer.md`, `pes-porter.md`, `pes-skeptic.md` and `docs/session-handoff.md` (section numbers kept).
