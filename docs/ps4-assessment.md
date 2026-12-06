# PS4 eboot: is deferring cross-binary analysis to S2 still justified? (2026-12-06)

Assessment only, bounded (about 2 hours, no database created, nothing mapped). Track B.
Derived outputs: `private-reference/ps4-assess/` (matcher subset run, decompiles of three PS4 candidates).

## 1. Inventory (all in pesrecomp, `/Users/Adam/Documents/deepseek-harness/default-workspace/pesrecomp`)

| Item | State |
|---|---|
| `data/ps4/eboot.bin` (79.2 MB) | fake SELF, no encrypted entries; `tools/ps4_extract.py` rebuilds `out/ps4/eboot.elf` (sha256 `d71d00c1...`) and fails closed on digest mismatch (`analysis/PS4_ROUTE_ASSESSMENT.md`, 2026-10-30) |
| Ghidra project `out/ghidra_ps4/PES2021PS4.gpr` (770 MB) | imported 2026-10-30 by pesrecomp's `ghidra_import.py`: 119,129 functions, 917 s. Same option set as the original Windows import: Switch Analysis, Function ID, ASCII Strings, Parameter ID, Create Address Tables and Apply Data Archives all set off |
| IDA database | `private-reference/ps4/ida-native/eboot.i64` (2026-12-06, 1.2 GB): SocraticBliss/ps4_module_loader (patched, isolated `IDAUSR`) + `src/tools/ida_import_ps4.py`; `e_type 0xfe10` is ET_SCE_DYNEXEC. Segments, relocations, imports and FDE-based function discovery verified independently (`docs/ida-ghidra-assessment.md` section 20) |
| Feature files | `out/features/{win,ps4}{,_v2}.jsonl`; matcher `tools/engine_match.py` |
| Import/NID tables | `tools/ps4_imports.py`, `analysis/PS4_IMPORTS.json`, platform-surface notes |
| Prior results | `analysis/PS4_MATCH_RESULTS.md`: 185,555 Windows vs 118,530 PS4 functions, 9,206 "matched", 4,260 ambiguous; the scorer needs a shared string, so it reaches only the 11 % of functions that reference one; only the 204 pairs scoring >= 0.85 were judged usable; a 0.68 candidate for a hand-verified function was wrong |
| This repo | guide section 8.4 (PS4 = cross-check, "treat every pair as `guess`"); FINDINGS mentions the dump twice; no PS4 address is in `db/seeds` |

How far it has been analysed: imported and auto-analysed once (with the flawed options), extracted, its platform
imports catalogued, and matched once by strings. No PS4 function has been read for a game-logic question in this
repo; no pair has been verified.

## 2. Measured differences that matter

| | Windows PES2021.exe | PS4 eboot |
|---|---|---|
| Build | strings carry `D:\pes2021\PATCH10100\...` (9,388 hits): a patch branch | strings carry `MASTER` paths (443) and `PES2021Master_ps4_Release`; CRI middleware built Jun 2020 vs Dec 2019 on Windows. **Different builds**; which is newer, and what gameplay changed between them, is not established |
| Game-logic code | `.trace`: ordinary MSVC output. The protection does not touch it | plain clang output |
| Protected code | 2,178 relocated bodies in `.impdata`; 594 ineligible. 472 ineligible stubs have direct callers (713 functions); the reverse call closure is 12,717 functions, 94 of our 1,442 named ones; 13 named functions call one directly, among them `ML_UserClub_DailyPointsRoll` (B10b) via `MLUser_Training_DefaultKindHelper` | none |
| RTTI | 11,196 MSVC type descriptors (`.?AV/.?AU`); IDA RTTI scan (native database): 9,119 classes, 20,257 vftables | **absent**, checked as Itanium RTTI: no `__cxxabiv1` typeinfo vtable imported or present, no `_ZTI` import, no typeinfo name string, no `__cxa_throw`/`__dynamic_cast` import. Built with `-fno-rtti` (absence, not stripping) |
| Symbols | none (exports only) | none (NIDs for `libSce*` imports only) |
| Compiler effects | MSVC: stack cookies, `.pdata` funclets | clang: more inlining (fewer, larger functions), different register allocation, SysV ABI, no FMA on Jaguar but different float instruction selection |
| Analysis quality now | corrected Ghidra project (v2) and a fresh native IDA database | native IDA database: 797 of 169,340 FDE functions missing. Existing Ghidra project (switch analysis and other analysers off): 51,135 missing (30 %); its decompiler still recovers switches in the functions it has |

## 3. S1b: what is actually blocked

- **T7** (CPU transfers): open items are runtime behaviour: which youth process gate stops in our run, club lists
  after a load, late-July and user branches. All the functions involved are in `.trace` and readable. The blocker
  is verification against captures, not readability.
- **B10b** (training growth `FUN_141535AE0`, `DailyPointsRoll` `FUN_1412DF260`): readable in both Windows
  decompilers (benchmark set); the open part is WeeklyStep's gate and capture evidence (VM queue).
- Protected or unreadable S1b functions: one. `ML_UserClub_DailyPointsRoll` calls `MLUser_Training_DefaultKindHelper`
  (stub 0x141534470, body ineligible `mut:write_rsp0`), the known "kind assignment is not readable" gap. A PS4
  reading of its twin could help; finding the twin is a mapping task (not started).
- **Update 2026-12-06 (session 93):** done as a targeted search, not a mapping project. The twins (PS4 0x1B4EC50 SetKindWeights,
  0x1B525F0 DefaultKind, 0x1B52720 DefaultKindHelper) were found by an immediate scan and read; the style->kind rule was then confirmed
  on 4,233 of 4,233 Windows captured kinds and ported (baseline C25). First PS4-assisted reconstruction of a protected Windows rule
  (FINDINGS "session 93"; private-reference/b10b/evidence_s93.md).

## 4. Representative mapping trial (T7/B10b targets, existing matcher, unchanged)

Nine Windows targets (youth, retirement, DailyPointsRoll, TrainingGrowth) against all PS4 features:
4 unmatched or no shared evidence, 5 "string_supported" candidates at 0.42-0.68. Two were read:

| Windows | PS4 candidate | Supporting string | Constants/offsets shared | Verdict |
|---|---|---|---|---|
| `MLUser_TrainingGrowth_Player` 0x141535AE0 (649 lines) | 0xB3BC60 (451 lines) | `vector<T> too long` (generic STL) | 8 of 53, all small (0x10..0x50) | not shown to be the twin |
| `ML_UserClub_DailyPointsRoll` 0x1412DF260 (735 lines) | 0x10B4730 (522 lines) | same generic string | 11 of 62, generic stride values | not shown to be the twin |

So the existing string-anchored matcher cannot be trusted for this game logic: these functions have no
distinctive strings, and the "support" is an STL error message shared by thousands of functions. Reliable pairs
would need call-graph propagation from verified anchors (imports do not help: the PS4 imports are `libSce*`, the
Windows ones are Win32), plus constant/float tables, which is real work per subsystem.

## 5. Tools for mapping

- **Diaphora** (installed for IDA): the PS4 IDA database now exists (loader question closed), then a
  whole-program export per side (multi-hour each; the Windows one did not fit a 45-minute window for symless,
  Diaphora is heavier). Cross-compiler matching (MSVC vs clang) is its weak case; expect mostly
  call-graph-propagated, partial matches.
- **BinDiff/BinExport**: not available for IDA 9.5 arm64 (assessment section 14).
- **`sigs.py`** byte signatures: same-compiler only; useless across MSVC/clang.
- **Strings**: 11 % coverage, many generic. **RTTI**: absent on PS4. **Constants/float tables**: useful anchors
  for ME code (tuning tables are data, likely identical), but data layout must be checked per table.
- **Call graph**: the only route with wide coverage, and it needs verified anchors to start from.

## 6. Could PS4 be the preferred static source for some systems?

Not now. For the game logic we port, the Windows `.trace` code is not obfuscated, carries RTTI the PS4 build
lacks, is the exact build we capture from, and now has two independently analysed databases. A PS4 reading can
differ from Windows because of the build difference, inlining and platform code, so every PS4 reading would still
need a Windows confirmation before it could support a `probable` claim. The case where PS4 is strictly better is a
function whose Windows body is protected and ineligible: 594 bodies, 5 of them currently named. That is a narrow,
on-demand use, not a primary source.

## 7. Match engine implications

- ME code is SIMD/float heavy; MSVC and clang choose different instructions, so the PS4 build cannot be the
  numeric authority. Windows captures and Windows code stay the authority for exact behaviour (fidelity policy).
- PS4 can help ME structurally: names of nothing (no RTTI), but cleaner boundaries for any ME function that lives
  in an ineligible relocated body, and data tables to cross-check. Measure, before ME, how many ME-reachable
  functions sit in ineligible bodies; that number decides whether a PS4 mapping effort pays.

## 8. Estimated effort

| Step | Effort | Value now |
|---|---|---|
| Corrected Ghidra re-import of the PS4 ELF (separate project, `ghidra_import_corrected.py` adapted to ELF) | ~1 h work + ~20 min machine | low for S1b; prerequisite for any PS4 use |
| Native IDA database of the PS4 ELF | done 2026-12-06 (about 3 h including a loader fix and a re-import) | closes the loader question |
| Count ME-reachable functions in ineligible bodies (Windows only) | done: 94 named functions in the closure (MatchSim 4, Referee 4, BallPlayer 3, Match 1, MatchControlUpdate 1) | modest; re-count on ME roots when ME starts |
| Diaphora exports both sides + review of a subsystem | 2-4 days per subsystem, partial precision | only if the count above is large |
| Whole-program verified mapping | weeks; precision unknown | not justified now |

## 9. Recommendation

Deferral is still justified for S1b, but for a different reason than "PS4 is not worth it": S1b is blocked by
runtime verification, not by unreadable code, and the PS4 build is a different revision without RTTI. We are not
unnecessarily restricting ourselves on S1b.

Before ME (in S2, as already scheduled), do the cheap steps in order: (1) count ME-reachable ineligible bodies on
Windows; (2) if that count is material, re-import the PS4 ELF with corrected options and map only those
functions, anchored by call graph and data tables; (3) treat every PS4 reading as a `guess` until a Windows reading
or capture confirms it. No large mapping project without that count and a user decision.

## 10. Update after the PS4 IDA import (2026-12-06)

The checks requested after the GPT review are done (`docs/ida-ghidra-assessment.md` sections 19 and 20): RTTI is
absent (checked as Itanium, not only MSVC strings); the existing PS4 Ghidra project misses 30 % of the compiler's
functions, the native IDA database 0.5 %; on 10 representative PS4 functions IDA is materially better for SIMD
code (one intrinsic per instruction vs per-lane scalar expansion) and level on ordinary code. Reachability: one S1b
function (B10b) depends on an ineligible body. The recommendation stands: no mapping project now; the first PS4
use, if approved, is a targeted search for the twin of `MLUser_Training_DefaultKind`/`DefaultKindHelper`.
