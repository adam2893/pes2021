# Engineering audit and roadmap reassessment (2026-12-01)

Bounded, read-only pass at the C8 integration boundary required by guide 18.5. It builds on `docs/engineering-audit-2026-11-18.md` (sections 10.2-10.4) and the S2 list (guide 18.2a). Mechanical scans are local scripts; full outputs are in `private-reference/audit-2026-12-01/` (`platform.txt`, `rawaddr.txt`, `static_mut.txt`, `rand.txt`, `todo.txt`, `getenv.txt`, `abspath.txt`, `rawmem.txt`, `me_spike.py`). Tree: master fe51671.

## 1. What was checked and found clean

| Check (scope `src/game`, `src/engine`) | Result |
|---|---|
| Platform headers (windows, Cocoa, CoreFoundation, SDL) | 0 |
| Raw game addresses in code (outside comments) | 0 |
| Mutable `static` objects | 0 |
| `rand` / `srand` / `time` | 0 |
| `getenv` | 0 |
| `reinterpret_cast` / `memcpy` | 2, both benign (see 4.2) |

The 2026-11-18 priorities and its sequence 10.3 are done: membership invariants and `team0` on roster moves (`squad.h:134,147`), audit exit codes 3/4 (4668171), ctest labels and Skipped reporting (b0c0e68), generator uses inside blocks (3099cae), `set_morale` in the CPU post-match pass (7069b96), the production season driver `run_until` (d208d18, 7ae543d, b2c4b16), and an optimised build directory (`build-opt`, -O2 -g with asserts). The standard constructor has no stand-in and no dump-sourced field (FINDINGS 2026-11-27).

## 2. Findings

### 2.1 Critical (on the critical path to a playable Master League)

1. **No host save format.** `src/game/ml/world_state.h` serialises the World for state hashes only. Gate E needs a versioned save of `ml::World` plus the RNG state, with deterministic continuation (load reproduces the following days). Nothing blocks it on the reverse-engineering side; it is pure engineering and testable today against the five-season audit (save at day N, load, continue, compare the step trace).
2. **`run_audit()` holds process-wide state and runs once per process** (handoff 6). It blocks save/load, repeated new-career and restart tests in one process. Fix together with item 1.

### 2.2 Near-term

3. **Machine-specific defaults.** Absolute pesrecomp paths in `src/tools/toolchain.sh:5`, `src/tools/pe_dis.py:12`, `src/tools/rebuild_names.sh:7` and `CMakeLists.txt:99` (`PESRECOMP_PY` cache default). Replace with discovery (env var, then a repo-relative or `~`-relative default, fail closed with a message).
4. **Raw addresses in comments.** 566 `0x14xxxxxxx` occurrences in `src/game` and `src/engine`, all in comments (provenance citations). CLAUDE.md says these trees contain no raw game addresses; the code itself complies, the comments do not, read literally. Decision for the user: keep the citations as provenance comments (and amend the rule's wording to "no raw addresses in code"), or move them to `db/seeds` and cite names only. Recommendation: keep them; they are the traceability the fidelity policy relies on, and names already exist in the seeds for most.
5. **104 `shortcut:` markers** in `src/game` (top files: `ml/ml_day.cpp` 20, `ml/day_competitions.cpp` 9, `ml/creation_continental.cpp` 7, `ml/competition_rules.cpp` 6, `scout/player_search.cpp` 5). S1c owns them; none was found to label approximate behaviour as exact in this pass (not exhaustively read).
6. **Executable-table pinning versus executable patches.** Production reads tables from the user's own `PES2021.exe` (`src/platform/pc/exe_tables.cpp`, by hash pin; fails closed when not pinned). Allowed (no execution, user's install), but a patched exe (mod tier 3) fails closed rather than degrading. Record in the mod-compatibility tracking as "unsupported, by design" until a tier-3 use case asks for it.

### 2.3 S2 (do not interrupt current work)

7. **CMake.** One 575-line `CMakeLists.txt`, 101 executables, 2 libraries. `src/platform/pc/exe_tables.cpp` is compiled into 56 targets, `editdata.cpp` 53, `team_keys.cpp` and `career_files.cpp` 16 each, `construct_world.cpp` and `career_budgets.cpp` 9. A `pes_platform_pc` static library removes most of it.
8. **`MlTables` lives in `ml/ml_day.h` and is referenced by 60 files.** Split (match constants get their own loader before ME, 2026-11-18 10.4).
9. **Before ME:** one read-only player view and one match-result type (2026-11-18 10.4); the user-match skip branch (`ml_day.cpp:359`, `MlOptions::sim_user_matches`) is the engine's connection point.
10. Remaining 18.2a items unchanged: headless build, five-season idle-user audit as a tracked run, machine-readable progress, one owner and one writer per persistent World component, dashboard regeneration (not since C4).

### 2.4 Optional

11. `src/game/ml/dev_phase.cpp:12` reads a 4-byte table word with `memcpy` (host little-endian assumed; true on every current target).
12. `world_state.h:41` `pod()` is used only for `int64_t` (no padding bytes reach the hash).
13. `build-opt/construct_host.txt` (diagnostic report) still says "hybrid World, K1-K5a" although the constructor is dump-free; wording of the report only.

## 3. Roadmap reassessment

Classes (guide 18.5): **F** functional (player-facing, mandatory), **G** on-pitch gameplay, **M** mod compatibility, **S** simulation integrity (shared state, long-run health), **B** behavioural improvement of a background system (may end at validated behavioural equivalence), **X** deferrable.

| Item (triage rows) | Class | Notes |
|---|---|---|
| B7a residuals (F1, F6): condition classes beyond the captured ids, match tasks 2 and 15..34, 0x14132E2A0 tail, two-leg outcome, type-6 regulation | F | Objectives and rewards are visible. Port by class family; classes without capture coverage ship as "unsupported, reported", never invented. |
| B1 post-match state (U4, U5, U7, U8, U15, U17 post-match, U18, U20, U21, F3) | F + S | Appearances, injuries, suspensions, stamina are visible and feed selection. Highest remaining S1b item after B7a. |
| B5 high rows (C1 split-league playoffs, C8 reg 2 list, C14 knockout draws from live standings, C24 Italy playoff, C27 World Cup 2026) | F | Missing competitions are missing features. |
| B5 other rows (C2, C5-C7, C9-C11, C13, C15, C20, C21 residuals, C23, C28, C29) | S / X | Bookkeeping and edge cases; run the 18.5 triage per row. |
| B6 finance: user side (F2 settlement, F6 prize filter) | F | User finances are visible. |
| B6 finance: CPU side (F4, F5, F7) | B | |
| B10 (D2b user player table, D7 July derived state) | F (D2b), S (D7) | |
| B3 scout wiring (T1, T2, T3, T6, T8, T11) | F (user scouting), B (CPU search) | `scout_step` exact on probe 66f; wiring moves C8 (approval). |
| B4 / T7 CPU transfers (T7d residual, late-July drift) | B + S | Background decisions: write the behavioural acceptance (amendment 3) before more reverse engineering of the drift; promotion needs the gate diff and approval. Offers to the user's club are F. |
| B2 user-match consumers (U6, U9, U10, U14) | S | Draw order and effects of user-match preparation. |
| Gate E management lifecycle (national job, club change) | F | Needs captures (VM). |
| S1c (B9 rows, shortcuts) | X / F per row | |
| S1d news and narrative | F | Not on the minimal playable path. |
| Save/load, `run_audit()` state (2.1) | F | Gate E requirement; no RE needed. |
| Mod tier 1 (CPK/livecpk order, EditData/DB formats) | M | Partly present in `src/engine/vfs` and formats; verify before claiming. |

### 3.1 Critical path to a playable Master League (Gate E, milestone 9a)

1. Simulation completeness for visible features: B7a residuals, B1, B5 high rows, B6 user side, B10 D2b.
2. Save/load with deterministic continuation and the `run_audit()` fix (2.1). Independent of 1; can be done between batches.
3. The UI path (9b, 9c, 9a): the AS3 frame-script layer (interpreter at 0x1429BEA60) is the largest unknown and the longest pole (estimated 6-10 weeks after S1b item 1).
4. User matches stay simulated and labelled headless until milestone 11.

Recommended order (changes from the handoff: save/load moves up; B4/T7 drift work waits for a written behavioural acceptance): **B7a residuals, B1, save/load + `run_audit()`, B5 high rows, B6 user side, B10, B3 wiring (approval), T7 behavioural acceptance then promotion (approval), B2**, then S1c, S1d, S2, UI, ME. Open question for the user: whether a read-only scoping of the AS3 runtime should start before S2, since it is the longest pole.

## 4. Match-engine feasibility spike

Question: is the match engine's code reachable for analysis under guide rule 1 (only relocated bodies classified ordinary may be analysed)?

Method: `private-reference/audit-2026-12-01/me_spike.py` (static). Seeds: the referee functions of `db/seeds/referee1.tsv` and every function in the match-constant JSON reader range 0x141E50000-0x141EA0000 (`docs/gameplay-discovery-2026-11-21.md`, confirmed range). Breadth-first over direct calls and tail jumps (`private-reference/callgraph/edges.tsv`) to depth 6; stubs classified from `db/functions.sqlite` table `relocated`.

Results (**confirmed** as counts; the interpretation is **probable**):
- Exe-wide: 2,178 relocation stubs among 233,322 catalogued functions (0.93%); 1,866 ordinary, 282 ret_odd, 30 no_ret.
- The reader range holds 1,320 functions and 112 stubs (8.5%, about nine times the exe average): 84 ordinary, 24 ret_odd, 4 no_ret. The 28 non-ordinary readers stay out of analysis; their modules' layouts must come from the shipped `.o` sections, field names and the type checks already used by the schema extractor, not from their code.
- From 1,337 seeds, depth 6 reaches 1,991 functions; the only out-of-bounds stubs reached are those 28 in the reader range. The referee neighbourhood reaches none.

Limits: direct edges only. Indirect calls (76,342 sites, vtables and task callbacks) are not followed, so the per-frame match update, physics and animation selection were not reached; their protection density is unknown.

Verdict: no blocker found. The match engine's parameters are data-driven (shipped constants, animation tables), and the analysed code is mostly ordinary. The first ME planning task is to locate the per-frame match update through an RTTI/vtable pass and repeat this count on it; until then, protection density in the core loop is the main open risk.
