# Probe 77 plan: combined competition capture (B5 C2, C28, C29, reg 155 standings)

Written 2026-12-02. Status: **not staged**. Offline prerequisites (section 3) come first; the probe needs one VM session.

## 1. What it must settle

| Item | Open question | Evidence the probe must produce |
|---|---|---|
| Reg 155 tie order (`split_stage_e2e` known failure) | the live standings comparator (runtime object, not read) | the standings rows of reg 155 (and its group children) as the game holds them, before and after the day its tied pair is ordered |
| C28 (5191/1195 in reg 115, 1208/2067 in reg 141) | the split groups' carried first-phase points: the first phase's records are freed on 1 January (probe 38 onward: 0 records for regs 115 / 141), so they live in the runtime standings | the runtime standings rows (points, goals, carried part if separate) of groups 156, 172, 148, 175 at season end |
| C2 | European-place replacement in a playoff (FUN_141352FC0) | the pick object's row decisions (0x1413B7B50 rows, 0x1413B80A0 country fill) on the reg 83 final day, with the clubs involved |
| C29 | CL qualifier duplicate rule (targets 2, 3), reg 131 list rule, reg 132 opponent | the same pick log for qual types 0, 1, 2 (regs 3, 2, 5) and the stored lists (row +0x234) after the step |

## 2. Probe design (one session, minimal interaction)

- **Save:** a save dated before the reg 83 final (24 June) of a season, in the probe 69/70 lineage (user club index 10). If no backup before 24 June exists, use the 26 June 2022 save for the standings part only (C2/C29 then need a second, later session; check `C:\games\PES2021\probe6\save-backup-*` first).
- **User action:** load the save, press Proceed until the log prints `PROBE77_DONE` (the day after the reg 83 final). No match is played by hand; the simulation is closed before the debugger detaches (probe-long-run-design rule).
- **Breakpoints:** software, cold functions only (no hot breakpoints). The hardware slots stay free.
  1. `Competition_Season_EventDispatcher` 0x14135EE70 entry, one-shot on the reg 83 final day: dump EditData and the runtime standings objects of regs 115, 141, 155, 156, 172, 148, 175 (addresses from prerequisite 3a).
  2. `Competition_NextList_FinalTablePicks` 0x141356BA0 and the pick object's row and country-fill methods (0x1413B7B50, 0x1413B80A0): log target, source regulation, position, club, taken flag and outcome per call.
  3. `Competition_Season_DrawByRegulation` 0x14155A600: regulation id, list in and out, generator state (ties C8's stored reg 2 to the draw once more).
  4. `Competition_Season_StoreEntrants` (row +0x234 writes): regulation and list.
- **Dumps:** EditData at the dispatcher hit and at `PROBE77_DONE`; no fixed dump count.
- **Restore:** the user's saves restored after the probe (save-backup-post-probe77), as for probes 75/76.

## 3. Offline prerequisites (before staging)

a. Locate the runtime competition object of a regulation and its standings table from a static read: `Competition_Runtime_StandingsRows` 0x1414FF0C0 (+0x318 rows of 0x14 bytes, count at +0x3C0) and how the object is found from a regulation id (the thunks at 0x14158B70A / 0x14158B72A; `Competition_Regulation_HasRuntimeObject`). The probe must read the pointer chain without calling code.
b. Read the 0x14-byte standings row layout from `Competition_Runtime_InitStandings` 0x14158FB40 (handle, 0xFFFFFFFF, 0, 0x2B at init) and one updater, so the dump can be decoded.
c. Write gen77.py / stage77.ps1 / st77.ps1 / restore77.ps1 from the probe 75/76 scripts; check the breakpoint list against `cdb-probe-pitfalls` (no breakpoints on hot code, guard dumps, ct must not re-arm).

## 4. Acceptance

- Reg 155's tied pair and the C28 pairs are ordered by a rule read from the decoded rows (no fitted exception); `split_stage_e2e` passes or the residual is attributed.
- Every C2/C29 row decision in the log is reproduced by `picks_for` / `slot_qualifiers`, or the difference is attributed to a named branch.
