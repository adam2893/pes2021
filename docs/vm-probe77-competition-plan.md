# Probe 77 plan: combined competition capture (B5 C2, C28, C29, reg 155 standings)

Written 2026-12-02. Status: **ready to stage** (2026-12-02: prerequisites 3a and 3c done, 3b partly; scripts in `private-reference/probe77/`). The probe needs one VM session.

## 1. What it must settle

| Item | Open question | Evidence the probe must produce |
|---|---|---|
| Reg 155 tie order (`split_stage_e2e` known failure) | the live standings comparator (runtime object, not read) | the standings rows of reg 155 (and its group children) as the game holds them, before and after the day its tied pair is ordered |
| C28 (5191/1195 in reg 115, 1208/2067 in reg 141) | the split groups' carried first-phase points: the first phase's records are freed on 1 January (probe 38 onward: 0 records for regs 115 / 141), so they live in the runtime standings | the runtime standings rows (points, goals, carried part if separate) of groups 156, 172, 148, 175 at season end |
| C2 | European-place replacement in a playoff (FUN_141352FC0) | the pick object's row decisions (0x1413B7B50 rows, 0x1413B80A0 country fill) on the reg 83 final day, with the clubs involved |
| C29 | CL qualifier duplicate rule (targets 2, 3), reg 131 list rule, reg 132 opponent | the same pick log for qual types 0, 1, 2 (regs 3, 2, 5) and the stored lists (row +0x234) after the step |

## 2. Probe design (one session, minimal interaction; generator `private-reference/probe77/gen77.py`)

- **Save:** `save-backup-pre-probe47` ML00000001, the probe 38-49 career in March 2022 (probe 47's start). Reg 155's split was already built (probe 46 dump 8, 11 March), so its standings rows are in the runtime block at load; the C28 split groups and the 24 June reg 83 final follow. The day script prints `WRONG_SAVE_DATE` if the first day is after 20 June (the in-game date is inferred from probe 47's log, not read from the file).
- **User action:** load the save, press Proceed until the log prints `PROBE77_DONE` (3 July 2022), then close the game. No match is played by hand.
- **Breakpoints:** four hardware slots, cold functions only, set at module load and on thread creation (probe 45/76 pattern; ct does not re-arm after the end): 0 `MatchSim_RunDay` 0x141333AD0 (DAY line, dumps, end), 1 `Competition_SlotPick_FillCountry` 0x1413B80A0 entry (country, qual type, the count after PickRows, the rows' picks, out-list size; offsets from the call site 0x1413B8483), 2 `Competition_Season_DrawByRegulation` 0x14155A600, 3 `Competition_Regulation_SetEntrants` 0x141522B50 (probe 45 formats).
- **Dumps (guarded `.catch`):** EditData (owner+0x48) and the runtime block (owner+0x78, decoder `decode_rt.py`) at RunDay entry on the first day after load and on days 174 (24 June), 175, 181 (1 July) and 182; five pairs, about 140 MB.
- **Restore:** `restore77.ps1` (probe-state saves to save-backup-post-probe77, live save back from save-backup-pre-probe77).
- Not covered: the December build (VM capture queue item 14).

## 3. Offline prerequisites (before staging)

a. **Done 2026-12-02.** Pointer chain (read): owner = qword [0x143705E10] (`EditData_GetOwner`); runtime block B = qword [owner + 0x78], 0x39A8F0 bytes: 100 index rows of 0xB4 (int kind; two 0x58-byte sub-entries at +4, u16 season tag at +4, up to 20 u32 object indices at +8), then 600 objects of 0x187C at B + 18000 (u16 regulation id at +0). Per object: result record at +4 (16-byte rows {handle, 0xFFFFFFFF, 0, position} at +0x10, position 0x2B = unset), standings at +0x318 (48 rows of 0x14, u32 count at +0x3C0). Decoder `private-reference/probe77/decode_rt.py`, dry run on probe 59's `rt59_bs.bin` (empty, as known) and `rt59_ret.bin` (76 objects, tag 2020, league row counts 20/18, every position 0x2B). Capture with one command, no code call: `.writemem <file> poi(poi(0x143705e10)+0x78) L0x39A8F0`.
b. **Partly done.** Result record rows: read (InitStandings 0x14158FB40, FUN_1415905F0). Standings rows: handle, 0xFFFFFFFF, three words zero at init; the packing of points and goals is not read. It is fitted on the capture against the EditData match records of the same day (fail closed: an unexplained field leaves the comparator open), or read from an updater if the fit is ambiguous.
c. **Done 2026-12-02.** gen77.py / stage77.ps1 / st77.ps1 / restore77.ps1 written from the probe 45/76 scripts; the dump and argument offsets are checked statically (decoder dry run on probe 59, FillCountry call site); the cdb scripts themselves cannot run offline. Original text: check the breakpoint list against `cdb-probe-pitfalls` (no breakpoints on hot code, guard dumps, ct must not re-arm).

## 4. Acceptance

- Reg 155's tied pair and the C28 pairs are ordered by a rule read from the decoded rows (no fitted exception); `split_stage_e2e` passes or the residual is attributed.
- Every C2/C29 row decision in the log is reproduced by `picks_for` / `slot_qualifiers`, or the difference is attributed to a named branch.
