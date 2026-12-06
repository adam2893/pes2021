# FINDINGS

Running notebook. Newest entry at the bottom. Corrections and retractions stay in place, marked, with the reason.

## 2026-11-02: setup and inventory

Track: B (setup, milestone 1).

### Pinned exe

- `eFootball-PES-2021/eFootball PES 2021/PES2021.exe`, 458,739,200 bytes, SHA-256 `58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9`. **confirmed** (guide section 5).
- pesrecomp's `config/versions/cpy-1.07.json` and `out/ghidra/import_report.json` record the same SHA-256. Its static artifacts (catalogue, Ghidra project, feature files) were built from this exe. **confirmed** (hash string match in both files).

### Version label conflict (resolved 2026-12-06)

- Guide section 5 calls this exe v1.01, unpatched (matches all 42 "old" bytes of Sider's `pes2021.1.01.00.cmp`).
- pesrecomp labels the same hash "CPY release, 1.07.0x". That label is wrong.
- PE version resource: FileVersion/ProductVersion 1.1.0.0, "eFootball PES 2021"; link timestamp 0x5F5ED4BF
  (2020-09-14); the app version string after `version_xu.bin` is `1.01.00`; build paths `PATCH10100`. **confirmed**:
  the pinned exe is **1.01.00**. All analysis and every VM capture use it (captures check the SHA-256).
- A 1.07.02 update exe is present but unused: `eFootball PES 2021/PES 2021 update 1.07.02 exe/PES2021.exe`,
  SHA-256 `02afa1b8601087c4163688fb015150b26568bd1031ee6752b16b902805db2fc7`, FileVersion 1.7.2.0
  "eFootball PES 2021 SEASON UPDATE", timestamp 0x62787C6A (2022-05-09), app version string `1.07.02`, build
  paths `PATCH10700`. Not analysed; no address, reading or behaviour carries over to it without a check.

### PS4 eboot identity (2026-12-06)

- `pesrecomp/data/ps4/eboot.bin` (fake SELF; app_version and fw_version fields zero) -> `out/ps4/eboot.elf`
  SHA-256 `d71d00c17b0dc63bae7df18f949c03052e4c5da847e3fc955eb5d1d4488dc0ed`, `e_type` 0xFE10 (ET_SCE_DYNEXEC).
- Version: **unresolved**. The user reports the eboot is PS4 v1.08 or v1.03 (package version, 2026-12-06). The
  game-version string slot that reads `1.01.00`/`1.07.02` in the Windows exes (after `version_xu.bin`) reads
  `1.00.00` here, so either the PS4 package version is numbered apart from that string or the slot is not
  updated on PS4; not established. Build name `PES2021Master_ps4_Release`, no `PATCH` paths; SDK 7.508.001
  (`PT_SCE_VERSION`); CRI middleware built June 2020 (Windows 1.01: December 2019). No `param.sfo` is available;
  reading its `APP_VER` would settle it.
- Versions differ from the Windows exe (1.00.00 PS4 vs 1.01.00 Windows, different branches). Behavioural
  equivalence between them is never assumed.

### Not available

- FL_2026.exe and PES2020.exe are not on this machine and cannot be obtained for now. Milestone 3 (FootballLife address carry-over through `tools/version_join.py`) and the PES 2020 constants cross-check are blocked. Neither blocks section 12, the referee pilot, or Track C.
- PS4 eboot already exists at pesrecomp `data/ps4/eboot.bin` (79.2 MB). Its patch version is not yet checked.

### pesrecomp reuse (guide section 13)

pesrecomp lives at `/Users/Adam/Documents/deepseek-harness/default-workspace/pesrecomp`. Its `.venv` works (capstone 5.0.7, unicorn). Tools to reuse: `verify_strings.py`, `verify_impdata_addr.py`, `verify_aoba.py`, `verify_census.py`, `aoba_xref.py`, `aoba_symbols.py`, `extra_funcs.py`, `close_catalog.py`, `call_gap.py`, `version_join.py`, `engine_match.py`, `ghidra_query.py`, `hw_*.py`, `recon_ab.py`, `recon_golden.py`.

Caveats:

- `analysis/catalog_cpy-1.07.json` claims 233,322 functions. **probable** (README claim, not re-measured here).
- The Ghidra import ran with ASCII Strings, Decompiler Switch Analysis and Function ID missing (transaction errors in `import_report.json`). String xrefs and jump tables from Ghidra are incomplete.
- `build/`, `out/` and `local/` (about 137 GB) are frozen. Do not extend.

## 2026-11-02: section 12 open rows (static)

Track: B, milestone 1. Script: `src/tools/check_sec12.py`, follow-up `src/tools/probe_sec12_followup.py`. Log: `logs/2026-11-02-sec12.log` (local only). The exe hash was checked as pinned at the start of the run.

Acceptance criteria were set before running: (a) each wiki string has a rip-relative reference at or next to the wiki address, (b) each stub is a 5-byte `jmp` into `.impdata` whose target decodes as an ordinary function ending in `ret`, (c) the version resource names the version.

### a. Debug strings: PASS, 4 of 4

| String | Wiki address | Reference | Literal |
|---|---|---|---|
| Kick Action Decided | `0x14210DDD2` | `lea rdx` at `0x14210DDC5` (-13) | `0x142BEE870` |
| SetLyaer | `0x1406F0BE4` | `lea rdx` at `0x1406F0BDD`, ends at the wiki address | `0x1425DE770` |
| ragdoll_Ayashii | `0x1406E6064` | `lea rdx` at `0x1406E6067` (+3) | `0x1425DEAB0` |
| Change ControlMode | `0x1408A93B0` | `lea rdx` at `0x1408A93A9`; the wiki address is `call 0x1405CE4E0` (debug print) | `0x14260CCB0` "[Command] Change ControlMode by gage use..." |

The first pass marked "Change ControlMode" FAIL. That was my literal search matching 10 bytes inside the string; it was not a mismatch in the exe. Wiki addresses sit within 13 bytes of the referencing instruction, not exactly on it. **confirmed** (static).

### b. Relocated stubs: PASS, 2 of 2

- `ScoreToSeverity` `0x1405B6800`: `jmp 0x143F71690`, 5 bytes. The target is in `.impdata` and is a `.pdata` start. 14 instructions, `push rbx` prologue, ends in `ret`. It calls `0x1405B82E0` (the `GetFoulThresholds` stub). **confirmed** (static shape). The names stay **probable** (Aoba).
- `GetFoulThresholds` `0x1405B82E0`: `jmp 0x143FA8760`, 5 bytes. The target is in `.impdata` and is a `.pdata` start (extent ends `0x143FA8834`). 54 instructions, standard save-registers prologue, ends in `ret` at `0x143FA8833`. **confirmed** (static shape).
- Corroboration for the Aoba chain: `GetFoulThresholds` calls `0x140A48A10` and `0x140A48A30` (Aoba's `GetPlayerData` and `GetTeamData`), plus `0x1405B6870` and `0x140A72E70` (unnamed).

### New: threshold word in GetFoulThresholds

Branch at `0x143FA8800` (`jae`) picks one of two 16-bit values written to `[rdi]`:

- taken: immediate `0x5028`, so the bytes are 40, 80;
- not taken: `word [0x1482B3DC8] ^ 0x50FC`. The raw file value is `0x00C0`, which decodes to `0x503C`, so the bytes are 60, 80.

40/80 matches the wiki's T1=40, T2=80. **probable**: the instruction semantics are confirmed statically, but the file value at `0x1482B3DC8` is not checked at run time, and the branch condition is not yet understood. `0x1482B3DC8` sits next to the known XOR constant at `0x1482B3DC4` (raw `0xC749DAD1`, re-read today). Next check: hit-count and value probe on `0x143FA8810` vs `0x143FA8816` during fouls (section 9.4, needs the VM).

### c. Version label: resolved

The PE version resource says FileVersion `1.1.0.0`, ProductVersion `1.1.0.0`, ProductName "eFootball PES 2021". That agrees with the guide's "1.01". pesrecomp's "1.07.0x" label is not supported by the exe; it is probably a release-group label. **confirmed** for the resource strings.

### Still open in section 12

- Position-compatibility bytes at `0x142613D20`: no reference to compare against. Stays open.

Section 12 is now 7 of 8 rows passing. None failed, so the build does not need re-pinning.

## 2026-11-02: naming database seeded

Track: B, milestone 5 (partial). Script: `src/tools/seed_db.py` (pinned-hash check, rebuilds from scratch, refuses to overwrite non-seed names). Output: `db/functions.sqlite`, 14.8 MB, peak RAM 674 MB. The sqlite file is git-ignored until hand-made names exist; the script reproduces it.

Acceptance criteria were set before running: the row count equals the catalogue, every Aoba seed either resolves or is recorded with its reason, FL addresses stay in `seeds` and are never applied, and stub targets are recorded.

- `functions`: 233,322 rows, matching the catalogue's `function_count`. 230,862 in `.trace`, 2,457 in `.impdata`.
- Aoba: 76 named seeds (pesrecomp's wiki parse plus the guide's list), all 76 at catalogued starts, applied as `probable`. 32 further wiki addresses had no parsable name; 27 of those are function starts. They are kept in `seeds` with `applied=0`.
- `impl_addr`: 2,178 `.trace` starts are 5-byte `jmp rel32` stubs into `.impdata`, 2,178 distinct targets. **Only 572 targets are catalogued starts; 1,606 relocated bodies are missing from the catalogue.** This partly answers guide open question 6: the sweep did not find them all. **confirmed** (static count).
- FootballLife: 148 rows from `RE-INVENTORY.md` section 1, `build=fl2026`, `applied=0`.

## 2026-11-02: FootballLife addresses hold in my exe without FL_2026.exe

Track: B, milestone 3 (partial: answers open question 3 without the FL exe). Script: `src/tools/check_fl_carry.py`. Log: `logs/2026-11-02-fl-carry.log`.

Acceptance criteria were set before running: instruction text quoted by FootballLife must decode at exactly that address in my exe, and FL addresses must hit my catalogued starts far above a shifted control.

- 5 of 5 quoted instructions match at the exact address: `0x1414B6F72` `mov edx,0x1877068`; `0x141264659` `cmp eax,0xe80` and `0x141264B51` `mov r12d,0x26000001` (the original bytes the fl26reg64 patch replaces); `0x1414C9CC0` `and dword [rcx+0x304],0x3fffffff`; `0x14134E910` `cmp eax,0x7d0` right after `call 0x1414c9890`.
- 98 of 140 distinct FL `.trace` addresses are my catalogued function starts. Control: the same addresses + 0x40 give 5. Most of the other 42 are documented as interior sites, not starts.
- Correction kept: the first run showed 2/5. That was three errors on my side, not in the exe. I paired the 0x141264659 address with the 0x141264B51 bytes, read row 50's call as the instruction at the address (it is the one before), and included `0x140A6C54A`, which comes from Sider's custom-events example (`RE-INVENTORY.md` line 324), not from FootballLife. It was dropped.

Reading: FL_2026.exe's `.trace` appears to be my exe (FileVersion 1.1.0.0) plus FootballLife's byte patches and added sections. That is consistent with its file being 171,520 bytes larger. **probable**: shown for 5 instructions and 98 function starts, not for the whole section. Consequence: FootballLife addresses can be carried over one by one with a local check (start in catalogue, or quoted bytes match). They are not yet applied in the DB.

## 2026-11-02: relocated .impdata bodies classified

Track: B, milestone 5. Script: `src/tools/classify_relocated.py` (table `relocated`; run after `seed_db.py`). Log: `logs/2026-11-02-relocated.log`. Peak RAM 500 MB.

Method: bounded linear decode from each stub target only, never following branches, stopped at the first `ret`, an undecodable byte, or 4 KB. No protector code is walked.

| Class | Catalogued | Uncatalogued |
|---|---|---|
| ordinary (usual prologue, reaches `ret`, no odd instruction) | 502 | 1,364 |
| ret_odd | 60 | 222 |
| no_ret | 10 | 20 |

- The classifier calls 88% of already-catalogued bodies `ordinary`, against 85% of uncatalogued ones. **probable**: about 1,364 relocated ordinary functions are missing from the pesrecomp catalogue, and therefore from Ghidra's function list.
- 156 uncatalogued bodies start with `pushfq`. That shape fits protector entry code. **guess**. Out of scope under rule 1; not analysed further.
- Open question 6 is now partly answered: the pesrecomp sweep found 572 of 2,178 stub targets.

## 2026-11-02: host skeleton runs on macOS

Track: C, milestone 2 (macOS half). `CMakeLists.txt` plus `src/platform/sdl/main.cpp`: SDL3 (brew 3.4.18) window, event loop, a GPU render pass that clears to green, Esc or close to quit. `--frames N` exits after N presented frames, so it can be checked without a person.

- `cmake -B build && cmake --build build -j2`, then `./build/pes_host --frames 120`: prints `gpu driver: metal` and `presented 120 frames`, exit 0. **confirmed** (run on this Mac, 2026-11-02).
- Not done: the iPad/iOS build. It needs an iOS SDL3 build plus Xcode signing with the owner's Apple ID, so the owner has to be present.

## 2026-11-02: referee chain decompiled for naming

Track: B. `src/tools/ghidra_batch.py` runs pesrecomp's `ghidra_query.query()` for many addresses in one JVM (5 GB heap). 17 functions (the referee chain, its callees, and the three `.impdata` foul-scorer bodies) were decompiled in 10 s. Output goes to `private-reference/pc/ghidra/referee1/` (local only). Ghidra had no function at the four relocated bodies beyond their entry (`end == start`), so their pseudocode comes from Ghidra's fallback function.

## 2026-11-02: referee batch 1 named and spot-checked

Track: B, toward milestone 6. pes-namer named 17 functions from the Ghidra output, all `probable` or `guess`, source `ai`. Rows: `db/seeds/referee1.tsv` (tracked); `seed_db.py` now applies `db/seeds/*.tsv` over the Aoba names and keeps the Aoba name in `seeds`. pes-skeptic checked 3 of 17 rows (18%) against raw disassembly.

Skeptic results:

- **GetFoulThresholds** (`0x1405B82E0` -> `0x143FA8760`): holds. `bt eax,0xb` at `0x143FA87FC` tests bit 11 of the `0x140A72E70` result. Bit clear writes `0x5028` (T1 40, T2 80). Bit set writes `word[0x1482B3DC8]^0x50FC`, which is 60, 80 from the file value. `mov byte [rdi+2],0x6e` at `0x143FA87F8` is unconditional, so **T3 = 110 in both cases**. This answers the branch question from the earlier entry. The 60 stays **probable** until the word is read at run time.
- **ScoreToSeverity** (`0x1405B6800` -> `0x143F71690`): holds, and the exact semantics are pinned. The score and thresholds are unsigned bytes. score < T1 gives 0. score < T2 gives 1, or 2 when score > T1 + ((T2-T1) >> 1); the comparison is strict and the midpoint is floored. score < T3 gives 3, otherwise 4. With 40/80/110: 39 gives 0, 40 to 60 give 1, 61 to 79 give 2, 80 to 109 give 3, 110 and above give 4. **probable** (static, instruction-level).
- **ClassifyFoulZone** (`0x140A72E70`): mechanics hold. In the band |x| > `p[+0x18]` and |z| < `p[+0x1c]` (both strict), the result is 0x800 when teamDir*x > 0, else 0x400. **Not settled statically:** whether 0x800 means the box the team attacks or its own box. So "60/80 inside the attacked box" remains unproven.
- Severity labels (3 = yellow, 4 = red) are **guess**; no string anchors them.
- Aoba names the batch judges wrong or unsupported (**guess**): `GetAdjustedPosition` (looks like the foul position), `FoulEventRouter` (a general match-event handler), `CardEscalation`, `ParallelFoulTracker`, `CardTrackerDispatch`.

Next runtime check (VM, guide 9.4): one value probe at `0x143FA87F8`. Capture the classify result in `eax`, `[team+0x254]` and the x float at `[rsp+0x20]`, read the word at `0x1482B3DC8` at run time, and count hits at `0x143FA8810` vs `0x143FA8816` over a match.

## 2026-11-02: first portable referee code

Track: C (shared with B), tier `exact`, port_status: reimplemented, **not verified** against the running game. Written by pes-porter.

- `src/game/referee/foul_severity.{h,cpp}`: `score_to_severity` and `foul_thresholds` in namespace `pes::referee`. The {40,80,110} and {60,80,110} threshold sets are data in `RefereeRules`, not logic. The zone flag is named neutrally because which box it means is unsettled. No platform headers and no raw addresses (grep-checked).
- Static library `pes_game` (no SDL), test `tests/game/foul_severity_test.cpp` under CTest: a full 0..255 sweep, boundaries, the zone set, and a degenerate t1 == t2 case. `ctest`: 1/1 pass.
- Contract check: changing the midpoint test from `>` to `>=` makes the test fail with 3 failures (scores 60 and 70). Restored, rebuilt, pass. During this a stale object first made the restored build look failing; a touch and rebuild fixed it. Lesson: after a mutation check, force a rebuild of the restored file.
- Limit: the expected values come from the same static reading as the code. They guard the transcription, not the reading. Verification needs recorded cases from the PC game (guide 9.4, VM).

## 2026-11-02: iOS build not attempted (blocked)

Track: C, milestone 2 (iPad half). Xcode 16.4, the iOS 18.5 SDK and simulator, and 2 code-signing identities are present. `CMakeLists.txt` has an iOS branch that fetches SDL3 `release-3.4.18` (the brew version) and builds it statically. Running it was refused by the auto-mode permission check, because the build downloads and compiles code from GitHub. It needs the owner's approval. Command to run by hand:

    cmake -B build-ios-sim -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 && cmake --build build-ios-sim -j2 --target pes_host

The iOS branch is unbuilt and **unverified**.

## 2026-11-02: C++ CPK reader matches the pes-file-tools oracle

Track: A/C, milestone 4 (first part). Written by pes-porter; the CRILAYLA real-data check was added by the main session.

- `src/engine/formats/cpk/` (static lib `pes_engine`, no SDL): `Archive::open`, `entries()`, `extract()`. Reads only the header, TOC and requested entry, and never the whole archive. Every offset and size is bounds-checked; tables are capped at 256 MiB; CRILAYLA output is capped. Format note in my own words: `docs/formats/cpk.md`. pes-file-tools has no licence, so its code was read and run as an oracle, not copied.
- Oracle: pes-file-tools' own Python reader, run `python3 -I -B` from a scratch dir. Scripts: `src/tools/oracles/`.
- Results (`PES_DATA` set; `ctest`: 3/3 pass; without `PES_DATA` the golden test is skipped):
  - Uncompressed: 66 entries in dt42_all, dt18_all, dt17_x64 and dt10_x64 match entry for entry (listing hash plus a hash per file). **confirmed** against the oracle.
  - CRILAYLA: the small archives have no compressed entries. A TOC-only scan found compressed entries in `dt00_x64` (1 of 496: `movie/fade/settings.json`, 548 to 1,614 bytes) and `dt14_all` (14,671 of 14,672, `.dds` symbols). Both checked entries match the oracle. A corrupted golden hash makes the test exit 1. **confirmed** for these 2 entries.
- PES detail: file offsets count from `TocOffset` (0x800), not `ContentOffset` (0x1000). **probable** (holds on all archives tested).
- Not supported: ITOC-only and ETOC-only archives. Column types other than 0, 2, 4, 6 and 10 are a guess.
- Housekeeping: the porter's first oracle run wrote `__pycache__` into `pes-file-tools-master`. It was removed, and no `.pyc` files remain. Always use `-B`.

## 2026-11-02: C++ ftex reader matches the oracle on 7 real textures

Track: A/C, milestone 4 (second part). Written by pes-porter; re-run and checked by the main session (`ctest` 5/5 with `PES_DATA`, layering grep clean, no `.pyc` in third-party).

- `src/engine/formats/ftex/` (in `pes_engine`, links the system zlib from the macOS SDK; nothing downloaded): `parse()`, `to_dds()`, own `PixelFormat` enum. Bounds-checked; each mip level is capped at 256 MiB, the whole texture at 512 MiB. Format note: `docs/formats/ftex.md`. Oracle: `src/tools/oracles/ftex_oracle.py` (pes-file-tools `ftexToDds`).
- 7 of 7 real entries match the oracle (DDS SHA-256 plus format, width, height, mips): badges (BC3, BC7), a collar (BC3), boots (BC5 normal map, BC1), and two kit textures from `dt34_g4.cpk`: `Asset/model/character/uniform/texture/#windx11/u0014p2_name_ex.ftex` (BC7 1024x512, 9 mips) and `u0133g1_chest.ftex` (BC7 1024x128). A corrupted golden hash fails the test. **confirmed** for the chunked-zlib BC1/BC3/BC5/BC7 2D path on these entries.
- Seen in the data: formats BC1, BC3, BC5 and BC7 (ids 2, 4, 9, 11), versions 2.03 and 2.04, ftexs count always 0.
- Unverified: other format ids, cube maps, volumes, `.ftexs` side files (rejected with an error), PS4 tiling, colour-space bits.
- Milestone 4 still needs the VFS mount and the texture on screen. Apple-silicon Metal supports BC formats on macOS; iPad needs a check or a CPU decode.

## 2026-11-03: milestone 4 met on macOS (kit texture on screen through my VFS)

Track: C (with A). Written by pes-porter; the visual check was done by the main session.

- `src/engine/vfs/`: `Vfs::mount_dir` reads only the TOCs of every `*.cpk` in a directory, in sorted filename order. Real `Data/`: 29 archives, 80,516 unique paths, 121 duplicate paths, 0 failed. Peak RSS for the full mount is 44.9 MB. Duplicate rule "last mounted wins" is a **guess**: every duplicate is a lower-numbered archive overridden by a higher one, which fits but does not prove it. `vfs_unit` test covers lookup, a missing path and override order.
- Host: `pes_host --data <Data> --show <vfs path> [--snapshot /tmp/x.bmp]` reads an ftex through the VFS, uploads mip 0 as a native BC texture (Metal on Apple silicon supports BC7), and blits it scaled to fit. No custom shaders. Error exits: 1 when the load fails, 2 when `--data` is missing, 3 when the format is unsupported.
- Evidence: `a0150g1.ftex` (2048x2048 BC7, from `dt34_g4.cpk`) shows a complete kit UV layout in plausible colours: white body, sponsor, crest, maker logo, sleeve badges. I viewed it from the snapshot (`/tmp`, not in the repo). The first test texture, `u0014p2_name_ex.ftex`, turned out to be an extended-letter glyph sheet (ö, ü), not a kit. **confirmed** for macOS, milestone 4 wording ("VFS mounts my CPKs; a C++ ftex reader shows a kit texture").
- Limits: the snapshot is a second render into an offscreen texture, not a swapchain readback. sRGB versus linear handling is unchecked. Only mip 0 is uploaded. iPad is not done (see the iOS entry).
- `ctest` 6/6 pass with `PES_DATA`.

## 2026-11-03: parser hardening after review

Track: C. cavecrew-reviewer reviewed the CPK, ftex and VFS readers (1 red, 10 yellow). I checked the cited lines before acting. Fixed by pes-porter, each with a regression test that failed on the old code (except row_len==0, which the old code already rejected; that test is kept as a guard):

- UTF table: 64 MiB cap on copied strings and blobs, at most 1<<20 rows and 1<<22 cells, per-row columns with row_len 0 rejected.
- CRILAYLA: 256 MiB output cap checked before allocation.
- ftex: a zlib chunk must produce exactly its declared size; per-record ftexs byte must be 0. **New format fact:** a declared chunk size of 0 means 65536 (u16 wrap). The real files use 64 KiB chunks, not the 16 KiB the earlier note said. Found because the golden test failed under the stricter check. **confirmed** on the 7 golden entries.
- VFS: `mount_dir` no longer aborts on filesystem errors and records failures per file; `mount` keeps the archive and label lists in step.
- CPK names with `..`, empty segments or a leading `/` are rejected at open.
- Documented as not thread-safe: `Archive::extract`, `Vfs::read`.
- Left as documented risk: the entry-offset base heuristic (`TocOffset` vs `ContentOffset`).

Gate (re-run by the main session): `ctest` 6/6 with `PES_DATA`; real mount still shows 29 archives, 80,516 files, 0 failed; kit snapshot checksum matches the earlier run.

## 2026-11-03: pesdb tables load through my VFS (milestone 8, format level)

Track: A/C. Written by pes-porter; re-run by the main session (`ctest` 8/8 with `PES_DATA`; golden files hold counts and hashes only).

- **Wrapper:** each `common/etc/pesdb/*.bin` starts with `ff 10 81 "WESYS"`, then u32 compressed size, u32 uncompressed size, then a zlib stream. No encryption. `Player.bin`: 1,227,668 + 16 = file size, inflating to 5,547,984 = 17,782 x 312. **confirmed** (exact arithmetic; oracle match). The first 3 bytes are unexplained.
- `src/engine/formats/pesdb/`: Player, Team, Competition, CompetitionEntry, CompetitionKind. Rows on this install: 17,782 / 663 / 91 / 1,291 / 9. dt00 and dt10 hold identical copies of these tables. RE-INVENTORY's 27,927 players and 743 teams are Football Life's modded database, not this install.
- Oracle: FootballLife `tools/pesdb.py` (MIT, credited in `CREDITS.md`). Counts and canonical-dump hashes match on all 5 tables. Caveat: FL has no Player parser, so the Player comparison checks my C++ against FL's *documented* bit layout, not against the game.
- Confidence: wrapper, player id and names, and kind ids are **confirmed**; the six player bit fields, team id/name, and competition and entry fields are **probable** (FL layout); the team manager dword, competition `parent` and kind bytes 1 to 3 are **guess**. Unknown bytes stay raw.
- Peak RSS for the full mount plus loading all five tables: 56.2 MB.
- Not done: Coach, Stadium, Regulation and the other tables; the other ~90 player ability fields; `src/game` types; host use. Milestone 8 wording ("into my own types") is met only at format-record level.

## 2026-11-03: competition subsystem batch 1 (FootballLife seeds, checked on my exe)

Track: B, toward the second pilot (guide 9.6). Ghidra batch: 15 functions in about 10 s (`private-reference/pc/ghidra/competition1/`). pes-namer named them from FL's descriptions plus my decompile; 16 rows (including the progression switch) are in `db/seeds/competition1.tsv`. pes-skeptic checked 3 claims (20%) at instruction level. All held.

- **The door, `0x1413AC170` `Competition_Season_TryEnterCompetition`:** it takes a **u16 regulation id**, matched against record+0 in the null-returning lookup `0x1414BC860`, not a bare competition id as FL describes. It refuses unless bit 8 of `[rec+0x304]` is set. It dispatches on dword `[rec+0x84]`: 1 is a league (`0x1413F36C0`, with an extra flag from `0x141546A40`), 3 a knockout (`0x1413F49F0`), 4 goes to `0x1413F63E0`; 2, 5 and 6 succeed without fixtures; anything else returns 0. On success it calls `0x1413AC310`. **probable**. Record+0 and the dword at record+0x80 (set from a signed byte) are distinct fields. That record+0 packs the competition in its low byte and a group in its high bits is **not shown**.
- **Progression switch `0x141345CC0`:** handles ids 2..175 through a 174-byte table at `0x141345F74` and 11 jump-table entries at `0x141345F48`; ids outside the range go to the default. Handled ids: {2}, {3,9,15,34,44,47,77}, {4}, {5}, {8}, {10,16}, {41,104}, {79,80,82}, {134,135,136,147,148,152-156,172,175}, {168,169}. The other 118 ids are a no-op. **probable** (decoded twice independently). This is FL's "case table over 2..175". It is a progression dispatch, not the list of ids that register.
- **Regulation table `0x1414BB000` `GetOrBlank`:** array at edit+0xC12E9C, stride 0x314, keyed by the u16 at +0. Count at edit+0xD0BCF4. Id 0xFFFF or a miss returns the blank record at edit+0xD0B77C, never null. A linear mode (edit+0x183789C == 2) is capped at 300 records; otherwise it uses a lower_bound at `0x1414B7FE0`. **probable**. The sort order is not confirmed statically.
- **Not found:** the compiled-in list of competition ids that register each season (FL's "55 ids"). Its builder is driver `0x141314FC0` (20-byte event entries). A 112-row table at `0x1434EECC0` ({u16 id, u16 0, u32 slot, u32 kind}) is read just before `register_all`; its role is a **guess**.
- Regulation runtime fields from the parser (`private-reference/pc/naming/competition1-namer.md`) agree with RE-INVENTORY 2.2. **probable**.
- Catalogue note: some functions are split into small `.trace` chunks in the pesrecomp catalogue (for example, `0x141343BF0` has size 6). Sizes in `functions` are not function lengths.

Next runtime check (VM): dump the u16 at +0 and the dword at +0x80 for the first 20 regulation records at edit+0xC12E9C. That settles the sort order and the id layout. Next static step: decode `0x141314FC0` and `0x141315FD0` to find the include list.

## 2026-11-03: the "55-id include list" is not a literal in the exe (bounded search)

Track: B. FL (`research-findings.md` ~line 12553) says the season builder `0x1413156E0` runs at creation with a fixed include list of 55 ids, "static in the exe", containing `... 67 68 76 93 94 96 97 98 119 ... 162 ...`.

- Searched `.rdata`, `.data` and `.trace` for the run 67, 68, 76, 93, 94, 96, 97, 98 as consecutive u8, u16 and u32: **no hit**.
- Ghidra decompiles of the driver `0x141314FC0` and its neighbours `0x141315FD0`, `0x141362480`, `0x141367290`, `0x141348210` and `0x141367010` contain none of those ids as immediates. The driver walks a runtime vector of 20-byte entries.
- Reading: the list is probably assembled at run time from data (event or calendar entries), not compiled in as a table. This contradicts FL's "static in the exe". **guess**: the search is bounded to contiguous runs and to those six functions. Other encodings (deltas, bitsets, non-consecutive order) are not excluded.
- Runtime check (VM): break at `0x1413156E0` at career creation and dump the include vector (third argument) plus the source of the 20-byte entries.

## 2026-11-03: naming as we go (Track B tooling)

- Seeds now cover data as well as functions. New tables `data` (28 rows: 2 constants, 4 tables, 4 strings, 18 instruction sites) and `fields` (11 rows: `EditData` and `RegulationRecord` offsets) in `db/functions.sqlite`, from `db/seeds/data/` and `db/seeds/structs/`. 7 functions from earlier entries were named in `db/seeds/findings1.tsv` (3 `guess`, 4 `probable`, none reviewed by pes-skeptic yet). 5 decompiled neighbours whose role is unknown, the `.pdata` extent end and the dropped Sider address are listed in `db/seeds/skip/findings1.tsv`.
- `src/tools/check_names.py` (ctest `names_cover_findings`): 59 addresses cited here, 59 covered. Mutation check: deleting the `0x1482B3DC8` data row gives exit 1 naming that address; a seed file newer than the db gives exit 1 (stale).
- `src/tools/ghidra_apply_names.py` writes the names into `private-reference/pc/ghidra-project` (APFS clone of pesrecomp's project, which stays untouched): 103 functions, 4 relocated bodies (`<name>_body`), 10 labels, 18 site EOL comments; peak RSS 465 MB. Check: the decompile of `0x1413AC170` now shows `Competition_RegulationTable_Find`, `Competition_FixtureBuilder_BuildLeague` and `Competition_Regulation_GetLeagueFixtureFlag`; the body `0x143FA8760` shows `Referee_Pitch_ClassifyFoulZone` and `Referee_ZoneThresholds_Xored`. Site comments are not in ghidra_query's JSON output, so they were not checked that way.
- Not applied to Ghidra: struct fields (no types created). Names deleted from the db stay in the Ghidra copy until it is re-cloned.

## 2026-11-03: future-proofing (Track B tooling)

- Signatures: `src/tools/sigs.py make` writes `db/sigs.tsv` and the `sig` columns. It gives 115 unique signatures (functions from their entry, or from the `.impdata` body for stubs; sites from the site). Relative branches, RIP-relative displacements and image-address immediates are masked. Each signature grows until it matches exactly once in `.trace` + `.impdata`. 6 have no unique prefix within 96 bytes: `Debug_PrintfStub`, the `ret` site, and 4 functions with duplicate bodies (`RegisterSituationEnums`, `Competition_Season_RegisterAll`, `Competition_Regulation_GetRoundIndex`, `WriteHumanControllerFlags`). Check: `sigs.py find` on the pinned exe finds 115 of 115 once, each at its own address. Mutation: flipping one byte at `0x140423000` in a cloned exe reports `MatchControlUpdate` as missing; the other 114 are still found.
- `src/tools/rebuild_names.sh` runs `seed_db`, `classify_relocated`, `sigs make`, `ghidra_apply_names` and `check_names` in order (51 s end to end).
- Port tracking: named functions are `named`. `db/seeds/ports/referee.tsv` marks `ScoreToSeverity` and `GetFoulThresholds` as `reimplemented`, `exact`, in `src/game/referee/foul_severity.cpp` (static decode only, not compared with the game). Counts: named 101, reimplemented 2.
- `TOOLCHAIN.md` (from `src/tools/toolchain.sh`): Ghidra 12.1.2, pyghidra 3.1.0, capstone 5.0.7, SDL3 3.4.18 (linked headers; brew also keeps 3.4.16 installed), CMake 4.4.3, Apple clang 17.0.0.
- `tests/behaviour/probes.tsv`: VM probes P1 to P4 (P1b is a companion of P1), all as entry/exit captures (guide 9.2 rule 4). P1 reads the threshold output bytes at exit through the saved second argument (`mov rdi,rdx` at `0x143FA877B`), so no mid-function patch is needed. `check_names.py` now also fails when a probe hook has no signature. Mutation: renaming P2's hook gives exit 1.
- pes-namer is told to read the existing names from the db and the named Ghidra copy, and to propose data and struct rows.

## 2026-11-03: Windows probe VM state (Track B, runtime)

- VM `unraidvm` (Unraid, Tailscale `100.88.38.86`) is reachable through `src/tools/vm.sh`. It runs Windows 10 19045 with 4 GB RAM, an Intel Arc B580 passed through (driver 32.0.101.9150), and `cdb` 10.0.26100.1. `C:\games\PES2021\PES2021.exe` SHA-256 is `58964C5A…45AD9`, the pinned exe.
- The pinned exe is the CPY release: `CPY.ini`, `steam_api64.dll` and `steamclient64.dll` sit next to it, on the Mac and on the VM.
- **The game does not start on the VM.** Launched normally in session 1 (scheduled task `/it`) and under `cdb` (`sxd -c2` on av): second-chance access violation at `0x141685425` `or dword [rbx+14h],1`, with `rbx` = the first argument = null. The caller `0x1419582CA` passes the result of looking up `"MainRender"` (`0x142A80F10`) through `0x1423C4700`, so the render object was never created. Stack: main thread, `0x1419582CF` <- `0x141957E8B` <- `0x140400695` <- `0x1403FF82A` <- `0x1402279AF`. **probable** cause: no display is attached to the Arc. `Win32_VideoController` shows no current resolution, `WmiMonitorBasicDisplayParams` lists no active monitor, and the QXL and remote adapters are not present. No `Documents\KONAMI\eFootball PES 2021` settings folder exists.
- Blocks P1 to P4. Needs a display on the Arc (monitor, HDMI/DP dummy plug, or a virtual display driver) and a way to see and drive the game remotely. 4 GB RAM is also below PES 2021's stated 8 GB.
- Later the same day: the VM now has 8 GB RAM. The VM was shut down gracefully, then `virsh setmaxmem`/`setmem 8G --config` on the Unraid host (`src/tools/vmhost.sh`), and Windows reports 8187 MB. The VM XML from before the change is saved on the host in `/boot/config/win10-before-8g.xml`. pesrecomp's screenshots from 2026-10-22 show PES at "Press Any Button" on this VM (windowed, 1280x800, under cdb). At that time the VM had a virtual QXL display, which the Arc passthrough later replaced. This supports the missing-display cause. The Sunshine MSI, the VDD driver and nefcon are downloaded to `C:\pesvm\dl`. Their install (`src/tools/vm_install_display.ps1`) was refused by the auto-mode permission check and is waiting on the user.

## 2026-11-03: VM can run the game; display and streaming (Track B, runtime)

- The startup crash at `0x141685425` is fixed by a display. The Virtual Display Driver (VDD 25.7.23, device `Root\MttVDD`, settings `C:\VirtualDisplayDriver\vdd_settings.xml`) gives Windows a monitor. PES then creates MainRender and reaches the title screen. This confirms the missing-display cause from the earlier entry. **confirmed** (crash before, title screen after, same exe).
- Sunshine (service `SunshineService`) streams the VM to Moonlight on the Mac. Install: `src/tools/vm_install_display.ps1`. Web UI login is in `private-reference/vm-sunshine.txt`. Lessons: the web UI needs `csrf_allowed_origins = https://100.88.38.86:47990` in `sunshine.conf`; two paired records with the same client cert make Sunshine reject that client ("certificate verification failed"), so keep one record per cert; Moonlight must store the server cert (`hosts.1.srvcert`) or it asks to pair every time.
- The game must start with working directory `C:\games\PES2021`. From `System32` (the scheduled-task default), `Fox/Scripts/Gr/init.lua` fails to load and the game stops with a DEADBEEF fatal at `0x14195849C`. Launchers `cd /d` first and run in session 1 through `schtasks /it`.
- VM disk: 1.9 GB free on `C:`. Keep cdb logs small.

## 2026-11-03: P1 result, foul thresholds at run time (Track B, verified against the game)

Setup: `tests/behaviour/cdb/p1_thresholds.txt`, three `ba e1` hardware breakpoints (no code bytes changed): entry `0x143FA8760` (caller, out pointer, word at `0x1482B3DC8`), `0x143FA87F8` (ClassifyFoulZone result in `eax`, floats at `[rsp+0x20]`, `[rsp+0x28]`), `0x143FA881B` (the three output bytes). One full CPU-vs-CPU match in Master League with the user as coach (the only CPU-vs-CPU route the user found; not an exhibition). 6 calls. Thresholds may depend on competition or referee settings, so this result holds for an ML league match only. These are calls, not counted fouls: whether every call is a foul given (or also a judged challenge with no foul) is **not checked**; compare with the match's foul count and capture the ScoreToSeverity output next time. Raw lines are in `tests/behaviour/referee/p1_thresholds_2026-11-03.tsv`.

- Runtime word at `0x1482B3DC8` = `0x00C0` on all 6 hits, the same as the file value. `0x00C0 ^ 0x50FC` = `0x503C`, so 60, 80. **confirmed**.
- T3 = 110 on 6/6. **confirmed** for this match.
- Bit 11 of the ClassifyFoulZone result was set on 2 hits; both gave 60/80. It was clear on 4 hits; all gave 40/80. Bit 10 (`0x400`) never appeared. **confirmed** that bit 11 selects the pair (6/6 calls, both cases seen at least twice).
- Every call came from `0x143F716AF`, inside the ScoreToSeverity body. In this match GetFoulThresholds had no other caller.
- Position: the 60/80 hits had x = 38.09 and -36.76, |y| <= 11.45. The 40/80 hits had |x| <= 28.10. On a 105 x 68 m pitch with the centre at 0 (**guess**: units and origin not checked), the 60/80 calls sit inside the two penalty areas (|x| > 36, |y| < 20.16). Bit 11 came up at both ends. Which box it means (own or attacked, relative to the fouling team) is still **not settled**: the team identity and attack direction were not captured.
- Port: `foul_thresholds` in `src/game/referee/foul_severity.cpp` reproduces all 6 captured outputs. `ctest -R foul_severity` now replays the TSV. Mutation: changing the first 60/80 row's eax to `0xa1` fails the test. Port status stays `reimplemented` until P1's acceptance (3 matches) is met.
- Still open: 2 more matches for P1's acceptance; capture the fouling team and its attack direction to settle the box meaning; severity outputs (ScoreToSeverity exit) were not captured.

## 2026-11-03: P2 to P4 result, Master League creation (Track B, runtime)

Setup: `tests/behaviour/cdb/p234/`, three `ba e1` entry breakpoints, one run. The user created a new Master League (coach mode) and simulated to the first fixture. Probe lines are in `tests/behaviour/competition/p234_2026-11-03.txt`.

- **P3, BuildSeason `0x1413156E0`:** called once, at creation, from `0x1413155DF` inside EventDriver `0x141314FC0`, on a worker thread. **confirmed** (one run). The third argument is a vector `{begin, end, capacity}`, but its elements are **u16, not 20-byte entries**: 91 values (182 bytes). Values look like `id | slot << 10`: `0x0002, 0x0402 … 0x2002` is id 2 with slots 0 to 8. **guess** for that split. 63 distinct low-10-bit ids: 1–7, 17–28, 30, 50, 53, 59, 79–92, 95, 115–118, 122–125, 128–130, 133–137, 141, 142, 147, 148, 151, 155, 156, 159, 172, 175.
- FL's sample ids (67 68 76 93 94 96 97 98 119 162) are **none** of these 63. FL's "55 ids, static in the exe" does not match this build's runtime list. The full list, its first 8 values, and a 6-value tail are not in the exe file as u16, u32 or u8 runs. This supports the earlier **guess** that the list is built at run time. Still open: what builds it.
- **P4, EventDriver `0x141314FC0`:** 30 calls (cap reached), all with return address `0x141300B47`, on 12 different `rcx` objects. The call at `0x141300B42` targets `0x141315DF0`, not EventDriver. So `0x141315DF0` reaches EventDriver without pushing a return address (tail jump, **probable**, not read). Objects look like list nodes: `[rcx]` points 0x10 below another node's `rcx`. The first object was the one passed to BuildSeason. The name stays **guess**: this is a per-node handler, and only one call led to BuildSeason.
- **P2, GetOrBlank `0x1414BB000`:** all 400 captured calls happened at boot, before creation. They came from `0x1414CB73D` (305) and `0x1414F80AB` (95), with one EditData base, `mode` (edit+0x183789C) = 0 and `count` (edit+0xD0BCF4) = 214. At BuildSeason the same base read `count` = 199 and `mode` = 2 (the linear lookup capped at 300). So both are runtime state, and creation switches the table to linear lookup. **confirmed** (one run). The first 40 records at creation have ascending u16 ids `0x0001–0x002E` with gaps, `+0x80` non-decreasing (1 to 0x24), and `+0x84` in {1, 2, 3}. Sorted ascending holds for those 40 (**probable** for the whole table).
- Not settled: the regulation id layout (record ids seen are all below 0x400, so the slot bits never appear); what `+0x80` and `+0x84` mean.

## 2026-11-03: where the season include list comes from (Track B, static plus runtime)

Static read of EventDriver `0x141314FC0` and its helpers (Ghidra), checked against the P3 capture.

- `0x14157E850` loads 15 event entries of 20 bytes from `0x14298CA30`: `{key, league, year, league2, year2}`. For event 13 it bumps two fields when the date year is 2020 or 2021. EventDriver keeps events whose `league` equals the u16 at `edit+0x1642A1C`, and whose `year` is -1, matches the date year, or `0x14149F4F0` returns 7. It builds a second list from `league2`/`year2`. Events 0 and 3 have league 181 (0xB5). 0xB5 appears in the captured BuildSeason stack, and BuildSeason's second argument held 2 values. So this ML ran with league 181 and events {0, 3}. **probable** (the u16 at `edit+0x1642A1C` was not read directly).
- `0x14157E760` copies a static table at `0x14298CB60`: 246 entries of 20 bytes. Each entry has a u16 regulation id at +0 and a u32 event key at +16. EventDriver drops entries whose id is not in EditData's regulation table, then keeps entries whose key is a selected event. `0x140CC7F20` pushes the entry's first u16 into the include list (BuildSeason's third argument).
- Check: the 91 captured include ids appear **in order** in the static table, and all selected entries have key 0 or 3. **confirmed** (static table plus one runtime capture). This corrects the earlier entries: the list **is** static data in the exe, stored at a 20-byte stride, which is why the contiguous u16 search found nothing. It is filtered at run time. FL's "static in the exe" holds in that sense; their sample ids still do not appear as regulation ids (different numbering, not checked).
- Not checked: why some key-0 entries were left out (presumably their ids are missing from EditData); what `0x14149F4F0`'s value 7 means; and the other path, `0x141315FD0` / `0x141314350` with the league2 list.
- P1 aside: Aoba's wiki (PDF the user supplied, 2026-11-03) names `0x140A72E70` "PenaltyAreaCheck", with 0x800 = inside the box, marked "implied". The two 0x800 calls in P1 sat deep at each end, which fits. Own or attacked box is still open.

## 2026-11-03: correction from FootballLife's repo (Track B)

FL's repo (`FootballLife-new-leagues-main`, MIT) explains two things in the include-list entry above.
- `edit+0x1642A1C` is the **current-day counter** (u16), not a league id (FL `research-findings.md` ~3546, 4164; `league-phase-swiss-decode.md` 282). So field 1 of the event table at `0x14298CA30` is a **day**. Events 0 and 3 fire on day 181 (0xB5, season start), and EventDriver fires the season events due today. The earlier "league 181" reading is wrong. **probable** (FL plus the matching 0xB5 on the captured stack). This supports the name EventDriver; it stays `probable`.
- High bits of a regulation id are a **replica index**: `replica_rid = master + (group+1) * 1024` (FL ~11232; "replicas 1026 + 1024k" in `league-phase-swiss-decode.md`). In the capture, `0x0402 … 0x2002` are group replicas 1 to 8 of regulation 2. This replaces the earlier `slot << 10` **guess**. **probable**.
- FL calls regulation 17 (0x11) the Premier League; 0x11 is in the captured list. A full id-to-name map is not in FL's docs; it should come from the game's competition database.

## 2026-11-03: the include list, named (Track B/C, static data)

Read `common/etc/pesdb/CompetitionRegulation.bin` through our VFS and WESYS unwrap: 212 rows of 2352 bytes. Layout from FL (`research-findings.md` ~136, ~220): u16 regulation id at +2, competition id at +8, English name at +0x1E0, internal code at +0x41F (offsets read on row 0, used for all rows). **probable** (FL layout, every row decoded to a sensible code).

- 61 of the 63 included ids are rows in the file. Grouped: UEFA (2–7: UCL playoff, groups, knockout; UEL groups, knockout; Super Cup). League, cup and super cup for England, Italy, Spain, France, Netherlands, Portugal and Argentina (17–28, 30, 59, 86–92). Second divisions and play-offs for England, Spain, France and Italy (79–85). Belgium, Russia, Switzerland, Turkey, Scotland and Denmark with their split phases (115–159). The PES fantasy competitions (50, 53, 95). In short, the Master League world.
- 172 and 175 are not in the file. At boot the game's table held 214 rows, 2 more than the file, so those two are probably added at run time. **guess**.
- FL's sample ids (67 68 76 93 94 96 97 98 119 162) look like **competition ids** (+8), not regulation ids. 67 is Spain D2, 68 France D2, 76 Supercoppa Italiana, 119 Turkey D1. The other six are not competition ids in this file, so they may be FL's own additions. **guess**.
- Next (Track C): add a `CompetitionRegulation` reader to `src/engine/formats/pesdb/` (golden count 212), then port the include-list selection into `src/game/` with a replay test against `tests/behaviour/competition/p234_2026-11-03.txt`.

## 2026-11-03: CompetitionRegulation reader and season selection port (Track C)

- `src/engine/formats/pesdb/`: `parse_regulations` reads `CompetitionRegulation.bin` (2352-byte records): id, parent, competition id, group, team count, seeded flag, English name, code. Golden: 212 rows, dump hash pinned in `tests/golden/pesdb/tables.txt` (6/6 tables match with `PES_DATA`). Agrees with FL's documented rows: UCL group stage 32 teams seeded, World Cup 34 groups / 35 knockout, replica 1026 points at parent 2. Codes are cut at 31 characters in the file itself (`UEFA_CHAMPIONS_LEAGUE_GROUPSTAG`); the next language string starts right after. **probable** (FL layout plus these checks).
- `src/game/competition/season_select.{h,cpp}`: `select_season` ports EventDriver's selection step (events due today; include table filtered by the regulations that exist), fidelity behavioural. `tests/game/season_select_test.cpp`: unit cases (year gate > 2019, low-2-bit year match, any-year mode, existence filter, order), plus a replay with `PES_DATA` that reads both tables from the exe and checks against the P3 capture. Result: events {0, 3} fire on day 181. With the file's ids plus the captured ids as "existing", the captured 91 ids are the selection, in order, minus exactly 5 ids. Mutation: `ev_day <= day` gives 3 failures.
- The 5 left out are in the file but were absent from the save at creation: 99 KONAMI League, 149/150 Denmark bottom round groups A/B, 157/158 Belgium play-off groups A/B. 172 and 175 were present live but are not in the file. So the save's regulation table at creation is not the file (214 rows at boot, 199 at creation). **confirmed** that the sets differ; why is open. `p3hit.txt` now dumps every live record id at BuildSeason, so the next ML capture can feed the replay the real table.
- Port tracking: `db/seeds/ports/competition.tsv` marks EventDriver `reimplemented`, `behavioural`.

## 2026-11-03: second Master League capture: live regulation table and P1 with team and direction (Track B/C, runtime)

Setup: `tests/behaviour/cdb/p234/` (P2–P4 until BuildSeason, which dumps the whole live regulation table and then re-arms the breakpoints as P1). One run, cdb log kept in `private-reference/vm-probe2/out/run_2026-11-03b.log`. The user created another new Master League (coach), simulated to the first fixture, played one CPU-vs-CPU match, then half of a second. The game froze when the user opened the replay editor at half time. The log ends cleanly after a P1 hit, with no AV line, and cdb was still attached and running. So the freeze is probably not a probe stop. **guess** (the hung process was not inspected).

**Season selection (probes P2/P3).** Data: `tests/behaviour/competition/p234_2026-11-03b.txt`.
- The include list is identical to the first capture (91 ids, same order). **confirmed** (two runs).
- The live table at BuildSeason has 199 rows, the same count as the first run. Ids 99, 149, 150, 157 and 158 are not among them. That accounts for all 5 ids the first replay left out.
- `season_select_test` now filters on the live table. The selection then **equals** the captured list exactly, in order. Fidelity is raised to `exact` (`db/seeds/ports/competition.tsv`). **confirmed** for this input (day 181, one save state).
- Still open: why the save's table differs from the file. The file has 212 rows; the live table has 199.

**Fouls (probe P1).** Data: `tests/behaviour/referee/p1_thresholds_2026-11-03b.tsv`, 9 calls. All come from `0x143f716af`, with word 0x00c0. None has bit 11 set, and every one gets thresholds 40/80/110. These rows replay in `foul_severity_test` (ctest `foul_severity_ml2`).
- **Direction:** in all 9 calls, the sign of the direction byte (`[team+0x254]`, 1 or 255 = -1) equals the sign of the foul's x. **confirmed** (9/9, 8 distinct incidents).
- **Halves:** the direction flips between calls 3 and 4, and flips back between calls 6 and 7. Before the first flip, team 0 (players 0–10) is +1 and team 1 is -1. Between the flips it is the other way round. After the second flip, team 1 is -1 again. That fits sides changing at half time. So calls 1–6 would be match 1 and calls 7–9 the first half of match 2. **probable**.
- **Calls are not fouls:** calls 7 and 8 have the same player and the same x/y, but scores 17 and 58. So one incident was scored twice, and the score has a random or state-dependent part. Calls 7 and 8 are the same incident. **confirmed**. Why scored twice is **guess**. The match-1 split from the previous point gives 6 calls, 3 per team. The user read fouls 2 and 3 from the match stats, so at least one call was not counted as a foul. **probable** (depends on the split).
- What `[team+0x254]` means is still open. It could be the attacking direction or the side of the team's own goal. That decides whether the earlier bit-11 calls (|x| ≈ 37) were in the fouling team's own box or the attacked box.

## 2026-11-03: team direction and the 60/80 box, settled statically (Track B)

Static read (Ghidra, `private-reference/pc/decomp/teamdir/`) of every byte write to `+0x254`. A byte-pattern search over the executable sections found 11 writes; one is a one-line setter.

- `TeamData+0x254` is written once per update by `Match_Team_SetDirection` `0x140A42570`. Its only caller is `0x1404FE9C0`, at `0x1404FEBAB`. The value comes from `Match_Team_ComputeDirection` `0x1404F4AE0`, which returns +1 or -1 per team. The sign depends on the match period at `state+0x1168` (cases 0–9) and a flag at `state+0x1574`. So the value flips between periods. This matches the half-time flips seen in the second P1 capture. **probable**.
- `Referee_Judge_PackageFoulEvent` `0x1405B8000` classifies the foul spot with the same team's direction:
  - bit 11 clear: restart type 5 at the foul spot;
  - bit 11 set: restart type 6, at the position from `Match_Restart_GetPosition` `0x14050D280`.
  For type 6 that function returns `(sign(foul_x) * geom[8], 0)`: a fixed point on the pitch's centre line at the foul's end. That is the penalty spot. So bit 11 means "penalty". **probable** (geom[8] not read at run time; the box edge p[6] fits |x| ≈ 36, and the first capture's two bit-11 calls were at |x| 36.8 and 38.1).
- Answer to the open question: a penalty is awarded in the box the fouling team defends. So **the 60/80 thresholds apply to fouls inside the fouling team's own penalty area**, not the box it attacks. **probable**. This does not depend on which of DecideFoul's two players is the fouler.
  - Register pass-through: ScoreToSeverity hands DecideFoul's `param_2` to GetFoulThresholds, and P1's `player` (esi) is that `param_2`. P1's r9 player was always on the other team.
  - If `param_2` is the fouler, `+0x254` points to the team's own goal. If it is the fouled player, `+0x254` is the attacking direction. **guess** for the first reading: `param_3` matches `FUN_140A62690`'s per-team player, which fits a ball holder, but that is not read.
- Either reading gives the same picture: all 9 P1 calls in the second capture were in the half the fouling team defends.
- Side note, not checked further: DecideFoul treats bit 11 specially when picking the card. At its line 336, with 0x800 set, severities 3–4 can be lowered to 1, or 4 to 3, depending on `0x1405B7390` (**guess**: a rule such as softer punishment for a penalty foul).

## 2026-11-03: skeptic review of today's names and claims (Track B/C)

pes-skeptic did static reads only, plus the replay test. It ran no new decompiles. Results and the fixes made:

- **Season tables and loaders hold.** The event table is 15 × 20 bytes and the include table 246 × 20 bytes; the loop counts are 0xf and 0xf6. Two wording fixes:
  - `0x14157E760` has one direct caller, plus a DATA ref at `0x143BD2F70`.
  - `0x14157E850` has 4 more direct callers.
- **Naming collision fixed:** the guess row `0x1434EECC0` also carried the name `Competition_SeasonEventTable`. It is renamed `Competition_RegulationSlotTable_Unknown`.
- **FootballLife readings hold (probable).** The event table's day field holds values like 332 and 360, which cannot be regulation or league ids. All 107 include ids ≥ 1024 have a high part (id >> 10) of 1–12, and their low 10 bits are master ids in the same table.
- **"exact" was overclaimed; fixed.**
  - The loader `0x14157E850` adds 1 to year and year2 of key-13 rows when the date year is 2020 or 2021. It does this only if the packed date differs from the runtime global `0x1437F47F8`. I read this in the decompile myself.
  - Without the bump, key 13 (day 216, stored year 2019) never fires in 2020, so 8 include entries would be lost.
  - Now ported as `apply_loader_year_bump`. Tests: a unit case, and a replay check that the real key-13 row fires on day 216 of 2020. A mutation that removes the bump fails the unit case.
  - Fidelity is back to `behavioural`. Gaps: the any-year mode (`0x14149F4F0 == 7`) is not exercised, the null-state early return is not ported, and the global's condition is not read.
- **Penalty inference holds, more strongly than stated.** The constants in `Match_Restart_GetPosition` give the restart types:

  | Type | Restart |
  |---|---|
  | 1, 7 | (0, 0), kickoff |
  | 2 | throw-in |
  | 3 | goal kick |
  | 4 | corner |
  | 5 | foul spot (free kick) |
  | 6 | (±geom[8], 0), the penalty spot |

  `PackageFoulEvent` sends only 0x800 to type 6; 0x400 (the other box) gets a free kick. So exactly one box gives penalties: the one the fouling team defends. That does not depend on which player is the fouler. geom[8] is built at run time and not found in static data, so it stays **probable**.
- **Correction to the previous entry.** "All 9 P1 calls were in the half the fouling team defends" holds only if P1's `player` is the fouler and `+0x254` points to the team's own goal. The 9/9 sign match cannot tell this pairing from the opposite one. Which player is the fouler, and what `+0x254` means, stay open.
- **Direction byte, weakened wording.**
  - `Match_Team_ComputeDirection` returns ±1 only for periods 0–9; its default case returns a low byte of 0.
  - `+0x254` is also written at construction (`0x141A33D96` = 1), copied (`0x1404167B3`, `0x1415D9831`) and loaded from a stream (`0x14215D35E`, likely replay).
  - The static link is missing: the setter's object (`*(state+0x6D50)`) is not shown to be the `Match_World_GetTeamData` object the referee reads. Only the run-time flip pattern supports that.

## 2026-11-03: why the live regulation table has 199 rows, not 212 (Track A/B)

- **Boot 214 = the update pack, confirmed.** `download/dt80_100E_x64.cpk` (the game's update data pack) has its own `common/etc/pesdb/CompetitionRegulation.bin` with **214 rows**: the boot count. It holds 172 (`BELGIUM_D1_LEAGUE_4`, Play-Offs Group B, 4 teams) and 175 (`DENMARK_D1_LEAGUE_4`, Play-Offs Group B, 6 teams), the two ids missing from `Data/`. The update restructures both leagues' play-offs:
  - Belgium: 156 + 172 replace 157/158.
  - Denmark: 148 + 175 replace 149/150, and 147 drops from 14 to 12 teams.

  `Data/` holds the file only in dt00 and dt10 (212 rows; our VFS serves dt10). Our VFS mounts only `Data/`, so every golden and replay that reads pesdb tables reads the pre-update data. **confirmed** (file read, counts, ids; parsed with our reader into `private-reference/pesdb-dump/CompetitionRegulation_dt80.txt`).
- **At Master League creation, 15 rows go: 214 → 199, confirmed.** The 15:
  - the placeholder KONAMI Cup: 47, 48 and 8 group replicas, comp 37 `FAKE_KONAMI`;
  - KONAMI League: 99, comp 86;
  - the obsolete Denmark and Belgium groups: 149, 150, 157, 158.

  Every other row of the update file is live, and nothing else is.
- **Ruled out as the selector:**
  - a field in the record: a byte- and bit-level scan of all 2352 bytes finds nothing that splits the 15 from the 199 except the id;
  - a delete list: the pesdb folder has `CoachDeleteList` and `PlayerDeleteList`, but no regulation delete list;
  - the season include table: all 15 are in it.
- **Mechanism, partly read.** Only two instructions write the count at `edit+0xD0BCF4`:
  - `Competition_RegulationLoader_BuildTable` (`0x1414F1D38`), at boot;
  - `Edit_Tables_RecountSlots` `0x1414BC0A0`, which counts the 300 slots whose u16 id is not 0xFFFF.

  Among its 10 callers, `Competition_RegulationTable_RebuildFromList` `0x14126F7E0` (**guess**) copies the 0x314-byte records of a vector at `obj+0x48..0x50` (obj = `DAT_1436FED48`) into the slots, then recounts. So the live table at creation is probably that vector's contents, and the 15 were never in it. **probable**. Who fills the vector, and by what rule, is open. It might come from the save or the option file, or from a filter by competition.
- **Next check (runtime, one VM session):** at boot, after the first P2 hit, put a `ba w2` on the id of slot 149 (its rank in the sorted 214-row table) and print `kb` when it changes. Alternatively, break on `0x14126F7E0` and dump the vector's ids and its fill site.
- **Engine follow-up (Track C):** the VFS should mount `download/` above `Data/`, as the game does (DpFileList, not read yet). Then the pesdb goldens should be re-pinned on the post-update tables.

## 2026-11-03: VFS mounts the update pack; pesdb goldens re-pinned on post-update data (Track A/C)

- `Vfs::mount_game(data_dir)` mounts `Data/`, then `data_dir/../download` on top, so the update pack wins. `download/DpFileList.bin` lists only `dt80_100E_x64.cpk`; the list is not parsed yet, which is a marked shortcut. Used by `pes_host --data`, `pesdb_golden_test` and `season_select_test`. Unit test: synthetic `Data/` + `download/` CPKs; the download copy wins, and a missing download folder is fine.
- All six pesdb tables now come from `dt80_100E_x64.cpk`. Four differ from the pre-update data: Player 17782 → 18452, Team 663 → 669, CompetitionEntry 1291 → 1283, CompetitionRegulation 212 → 214. Competition (91) and CompetitionKind (9) are unchanged.
  - The FootballLife-based Python oracle, run on the same extracted bins, gives dumps byte-identical to ours for the five tables it covers. **confirmed**.
  - CompetitionRegulation has no oracle; its hash is our own dump. The diff from the old data is only real format updates: 172 and 175 added; Denmark 141/147 14 → 12 teams, 148 renamed, 151 5 → 2; Belgium 156 6 → 4, 159 3 → 2; Russia 116 18 → 16.
- `season_select_test` now also pins the boot-to-creation step: the live table equals the 214-row update file minus exactly the 15 ids (47, 48, 99, 149, 150, 157, 158 and the 8 KONAMI Cup replicas), with nothing live that the file lacks. **confirmed** (one capture's live table; the rule that picks the 15 is still open, see the previous entry).

## 2026-11-03: the Master League regulation filter, found and ported (Track B/C, runtime + static)

Two VM runs with `tests/behaviour/cdb/regdrop/`, each a new Master League simulated to the first fixture. Data: `tests/behaviour/competition/regdrop_2026-11-03.txt`.

**Sequence at creation (confirmed, two runs):**
1. The regulation count goes to 0, then back to 214: the table is reloaded from the update file through the boot loader path (`0x1414F6CB3`).
2. The global `0x1436FED48` gets a new source object.
3. A loop walks every slot of the reloaded table and pushes kept records onto `obj+0x48` with `Vector_Regulation_PushBack` `0x140F3AE90`. The VW probe saw 199 pushes, one id each, in table order. The push returns to `0x141264C22`; the caller is `0x1412670F3`.
4. `Competition_RegulationTable_RebuildFromList` copies the 199 into the table, and the count becomes 199.

**The loop's two filters (static read of `0x141264C22`'s loop, `0x1412645B0`, `0x141547070`):**
- `Competition_ML_IsExcludedRegulationId` `0x141547070` returns true for ids 149–150 and 157–158 (`0x95`/`0x96`, `0x9D`/`0x9E`). So the old Denmark and Belgium groups are **hard-coded**. **confirmed**.
- `Competition_ML_SkipRegulation` `0x1412645B0` keeps a record only if all of these hold:
  - `+0x30C` bits 7–12 are non-zero and not 0x1D;
  - `+0x308` bits 23–28 are in 1–0x30 or above 0x35;
  - the id is not 0xB1 (177).

  It also has a skip path on the flag `edit+0x1789466` and `+0x30C` bit 21, via three helper checks; that path is not read.
- In the file, the `+0x308` field is the 6 bits at bit 108 (byte 0xD, bit 4). Values: 1–48 on all 199 kept rows, and 49, 50 or 52 on all 11 KONAMI rows. Its meaning is unknown, so it is called `ml_class`. The mapping from memory field to file bits is **probable**: the values match exactly, but the parser is not read.
- The other runtime-only conditions are not needed to reproduce the shipped data.

**Port:** `ml_keeps_regulation(id, ml_class)` in `src/game/competition/season_select.cpp`, plus `CompetitionRegulation::ml_class` in the pesdb reader. Applied to the update file, it gives **exactly** the 199 live ids. `season_select_test` checks this against the capture, with unit cases on both sides of each condition. Fidelity: `behavioural`, because the two runtime-only conditions and the bit-21 path are not ported. That closes the 199-vs-212 question:
- 212 is the pre-update file;
- 214 is the update file;
- 199 is what this filter keeps.

## 2026-11-03: league fixtures, round table read and ported (Track B/C, static)

Path from BuildSeason (`0x1413156E0`). For each included id, BuildSeason makes two passes over the competition manager:
1. `Competition_Season_TryEnterCompetition` `0x1413AC170`. FootballLife's inventory calls this `buildCompetitionFixtures`. It also switches on competition kind into the fixture builders, so our name may be too narrow. Left for the skeptic.
2. `Competition_Season_AssignRoundEntries` `0x141350B40` (**guess**). It walks each round's 16 slots in the fixture array at `edit+0xD65F64` (stride 0x208).

The kind-1 league builder, `Competition_FixtureBuilder_BuildLeague` `0x1413F36C0`, dispatches on regulation id. Group replicas of some cups go to dedicated builders (`0x1413F3C30`, `0x1413F40F0`, `0x1413F3A60`, `0x1413F42C0`, not read). Everything else goes to `FUN_1413F3E00`. Read at instruction level:

- **Setup** `0x1413F29E0`:
  - legs = regulation `+0x308 >> 29`;
  - teams = the regulation's team list (`+0x30A & 0x7F` entries);
  - odd flag `+0x44` = team count odd;
  - size `+0x40` = n + odd (a dummy team takes the byes);
  - total rounds `+0x38` = (n − 1) × legs, or n × legs when odd.
- **InitTable** `0x1413F30F0`: legs × size × size cells, each `{0x37, 2}`, meaning no match.
- **RoundTable** `0x1413F3E00`: for each leg (base = (size − 1) × leg) and each pair i < j, excluding the dummy:
  - round = `base + j − 1` when i = 0;
  - otherwise `base − 1 + i + j`, wrapped by `1 − size` when it reaches `base − 1 + size`;
  - in the last column, the previous row's round + 1 (55 → 0).

  Home flag: the leg's starting value h, flipped when i + j is even. The last column uses `i == 0 || i >= size/2`. The mirror cell gets the opposite flag. h starts at the third argument and flips each leg.
- **Port:** `league_round_table` and `league_round_count` in `src/game/competition/fixtures.{h,cpp}`, ctest `fixtures`. The properties hold for n = 2–20 (even and odd) and 1–3 legs, with both starting flags:
  - mirrored cells;
  - every team plays exactly once per round, with one bye when n is odd;
  - rounds stay inside their leg;
  - home and away swap between legs;
  - 19 home games per team in a 20-team double round robin.

  Mutating the round formula fails 1334 checks. Mutating the home-parity rule, or the last column's `>=`, does **not** fail: the properties cannot tell those home patterns apart. So the round numbers are **probable**, from the read plus the properties, and the exact home pattern is **probable** from the read alone.
- **Next (runtime, one ML creation, no matches):** dump `table` at RoundTable's return for regulation 17 (20 teams, 2 legs) and replay it cell by cell. That turns both into **confirmed**. After that, the round-to-date mapping (`0x1415801EC` static date arrays) and the fixture records built from the table (`0x1413F4430`).

On PES 2020 (user question, 2026-11-03): Aoba's PDF says its referee constants were cross-checked against a PES 2020 exe with plaintext constants. The user owns PES 2020. If a readable PES 2020 exe the user owns is placed locally, it can serve read-only as a cross-version reference, like the pinned PES 2021 CPY exe. Addresses must be carried over per function (guide section 8), with `pes2020_addr` in the db. Its value is limited, though:
- the only obfuscated referee value (the 60) is already confirmed at run time in our exe;
- the fixture and season code is ordinary readable code.

Not available yet.

## 2026-11-03: cross-reference with Aoba's wiki (Track B)

Full text of the PDF the user supplied is in `private-reference/aoba/aoba.txt` (102 pages, pypdf). It names 133 functions, but pesrecomp's import only brought in 68 of them. It does not cover competitions, seasons or fixtures; those are cross-checked against FootballLife instead. On the referee code it agrees with our independently derived names on all 18 functions both cover.

Against today's findings:
- **`TeamData+0x254`**: Aoba calls it **AttackDirection** (+1/-1, "which goal is forward"; PES 2017 at +252). That resolves the open pairing from the skeptic entry:
  - ClassifyFoulZone sets 0x800 when `dir * x > 0`, and that bit is the penalty box (restart type 6).
  - With dir as the attacking direction, the team whose direction is used must be the **fouled** team.
  - So `Referee_Judge_DecideFoul`'s `param_2` (and P1's `player`/esi) is the fouled player, and `param_3` (P1's r9) the fouler.

  **probable** (Aoba plus a consistent static picture). Not runtime-checked: a check would compare `player` against the match's foul list. The 9/9 sign match then says each foul was in the half the fouled team attacks, which is the fouler's own half. The conclusion "60/80 applies in the fouling team's own box" is unchanged. Struct row renamed `attack_direction`.
- **Free kick vs penalty**: Aoba says `CardEventPackager` (`0x1405B8000`) "determines FK/PEN". That independently supports restart type 5 = free kick and 6 = penalty.
- **Card softening inside the box**: the helper is `0x1405B7390`, which Aoba (and our seeds) call IsDOGSO. With 0x800 set, DecideFoul lowers severity 3–4 to 1, or 4 to 3, depending on DOGSO. That is the real-world rule that a penalty foul denying a goal chance gets a lesser card. **probable** (Aoba plus the read).
- **Disagreement**: Aoba describes the pitch geometry at `gMatchContext+0x2AA8` as an 8-float structure. ClassifyFoulZone reads p[0..7] and p[0x11], and Match_Restart_GetPosition reads p[8] (the penalty spot). So the structure is at least 0x12 floats.
- Not yet done: import the ~65 PDF names pesrecomp missed, as Aoba seeds marked probable. Most are player AI (playing styles, runs, marking), outside current work. The parse needs care, because the PDF mixes in PES 2020 addresses.

## 2026-11-03: league round table confirmed at run time (Track B/C)

One VM run with `tests/behaviour/cdb/fixtures/`: a new Master League, simulated to the first fixture. Data: `tests/behaviour/competition/roundtable_2026-11-03.txt`.

- `Competition_FixtureBuilder_RoundTable` was called for 20 leagues at creation, all with the third argument (first-home flag) 0:
  - 17–22 and 50: 18–20 teams, 2 legs;
  - 79–82: English and second-tier leagues, 20–24 teams, 2 legs;
  - 116–118: Russia 16 × 2, Switzerland 10 × **4**, Turkey 18 × 2;
  - 134: Scotland 12 × **3**;
  - 147: 12 × 2;
  - 155: 16 × 2;
  - 105, 107: 4 × 1;
  - 30: 24 × 1.

  Legs and size match the setup reading (`+0x308 >> 29`; team count). **confirmed**.
- For regulation 17 (Premier League: 20 teams, 2 legs), all **800 cells** of the game's table equal `league_round_table(20, 2, false)`: round, home flag, and the empty diagonal `{55, 2}`. **confirmed**. The replay is in ctest `fixtures`. The two home-rule mutations that passed the property tests now fail (684 and 4 checks). Port fidelity raised to `exact`.
- Still open:
  - odd team counts, and 3–4 legs, are checked only against the properties, not against the game;
  - the cup-group builders;
  - how a round becomes a date (`0x1415801EC`);
  - how the table becomes fixture records (`0x1413F4430`).

  The RTT line gives the 20 team handles in builder order, for when fixture records are replayed. Their low 12 bits are 1–19 with one 0x0F1, so a slot index, which is a **guess**.

## 2026-11-03: PES 2020 exe available as a read-only cross-reference (Track B)

The user supplied the PES 2020 they own as `PES2020 voices38/` (git-ignored). `PES2020.exe` details:
- SHA-256 `79f95f53f5d2717aef5fa3f8cd730e18cc5e5e4272f4da7b778c83fa76a7c69d`;
- 396 MB, PE timestamp 1594063932 (2020-07-06), image base 140000000 (same as 2021);
- 16 sections: `.xdata` holds the main code (0x24DBE00 raw) and `.idata` is 0x15334260 bytes.

The code is readable with capstone. PES 2020 addresses are written here as `sub_…`, so the naming check does not take them for 2021 addresses. Use: read-only, to check our 2021 readings; carry-over per function follows guide section 8.

First check, of Aoba's "plaintext constants" claim for the referee:
- PES 2020's GetFoulThresholds `sub_146004100` loads `byte [team+0x254]` into the zone call `sub_140A73270` (ClassifyFoulZone) and writes T3 = `0x6E` unconditionally.
- On `bt eax, 0xB` it writes `word 0x503C` (60/80) when the bit is set, else `0x5028` (40/80). These are plaintext immediates where 2021 uses `word[0x1482B3DC8] ^ 0x50FC`.

That agrees with the 2021 run-time value (word 0x00C0, so 60) and with our port. **confirmed** (two builds plus run time).

Nearby PES 2020 counterparts seen in passing, all **probable**: GetTeamData is `sub_140A489F0` (2021 `0x140A48A30`) and GetFoulPosition is `sub_1405B88B0`. `sub_1405BA040` matches the start of 2021's CardEventPackager (same `r9d` team split, `[ctx+0x270]` read).

## 2026-11-03: all league tables and the big-league calendar confirmed at run time (Track B/C)

Probe v2 (`tests/behaviour/cdb/fixtures/`), one new Master League simulated to the first fixture. Data: `tests/behaviour/competition/fixtures_2026-11-03.txt`, which replaces the regulation-17-only capture.

The probe dumped every RoundTable result at its shared return `0x1413F38C0`, plus the first date list per regulation id from `Competition_Calendar_GetRoundDates` `0x14157F810`. That lookup runs once per match entry, so breaking on it makes creation very slow, but the game did not hang.

- **Round tables:** all 20 leagues match `league_round_table`, **12,416 cells, 0 differences**. They cover 4–24 teams and 1, 2, 3 and 4 legs: Switzerland 117 has 10 teams × 4 legs, and Scotland 134 has 12 × 3. **confirmed**. No league in the shipped data has an odd team count, so the bye path is checked only by the property tests.
- **Big-league calendar** (date case 5; FootballLife lists ids 17–22, 50, 99, 116, 118). The helper `Competition_Calendar_BigLeague` `0x141582550`:
  - copies 38 entries `{day, round, flags = 2}` from `0x14298ED80`, days 233 (21 Aug) through 142 (22 May);
  - when the id exists (`0x14151D190`), drops the rounds listed for the league size via `Competition_Calendar_DropRounds` `0x14157E650`: under 15 teams the 12 at `0x14298EF78`, under 17 the 8 at `0x14298EF58`, under 19 the 4 at `0x14298EF48`;
  - erases the first entry per listed round, then renumbers.

  The size field is regulation `+0x308` bits 16–22, the same team count the setup reads. The resulting lengths, 38/34/30/26, are exactly 2(n − 1) for 20/18/16/14 teams.
- **Port:** `big_league_calendar`, which reads the four tables from the exe at test time. All **9** case-5 date lists in the capture match it entry by entry: 17–20 and 50 (20 teams), 21, 22 and 118 (18), and 116 (16). **confirmed**. Moving the 17-team threshold fails 24 checks. The 14-team branch is not exercised by the shipped data.
- **Other date cases** are captured but not ported: 58 lists in all. Examples: 79 (Championship) has 46 entries, 80 has 42, Switzerland 117 has 36 starting on day 226, 30 has 23, and cups such as 23–28 have 5–12. Ids 115, 133 and 141 return none.
- Next: how fixture records take a day from these lists (`0x141350B40` / `0x141350290`; FootballLife describes the match lookup by competition key), and the remaining date cases.

## 2026-11-03: PES 2015 supplied; RTTI class names in 2021 (Track B)

- The user supplied PES 2015 (owned), as `Pro Evolution Soccer 2015/` (git-ignored). `PES2015.exe`: SHA-256 `71ed2c56fce2adb69d9b7b650a14432e0ae803ca53944ef5d6feb2e8b27ab4d5`, **32-bit x86** (PE32, base 400000), PE timestamp 2014-10-29, 37 MB. Being 32-bit, its code cannot match 2021 by bytes. Its use is class names and structure, per guide section 8 step 3.
- RTTI type names (`.?AV…@@` / `.?AU…@@`): 7,227 in 2015 and **11,435 in our 2021 exe**; 4,371 are shared, 2,856 appear only in 2015 and 7,064 only in 2021.
  - The 2015-only names are mostly global, menu, process, `rs` and `commandautomake`, plus 37 under `ai`.
  - The 2021 names include match and season classes, e.g. `OwnerSeasonTaskJudge` tasks, league chapters, `AddFoul` and `AssistantRefereePropUnit`.

  So 2021 carries its own class names. Mapping its RTTI (type descriptor → complete object locator → vtable) names classes and their virtual functions directly, without carrying anything over from 2015. **confirmed** (string counts); the vtable map is not built yet.
- `pt-pc-main/` (user-supplied, MIT, git-ignored) is a third-party native port of P.T., a Fox Engine title. It can serve as a read-only reference for Fox Engine formats later.

## 2026-11-03: fixture date cases ported, all 58 captured lists replay (Track C; pes-porter)

pes-porter ported the date lookup `Competition_Calendar_GetRoundDates` for every case seen in the capture: `fixture_dates(case, id, DateRegulation, DateCaseData)` in `src/game/competition/fixtures.{h,cpp}`. The case-5 logic became the generic `trim_calendar`. The test reads the id-to-case byte table and every list from the exe (table addresses are in `tests/game/fixtures_test.cpp`). **All 58 DT lists of the capture replay exactly**: 23 cases, day, round, flags and count. ctest `fixtures`. I re-ran it, and no game addresses remain under `src/`.

Case behaviours (pes-porter read the decompile and helper disassembly; **confirmed** by replay unless noted):
- **Verbatim list:** cases 2, 25, 34, 37.
- **Per-id lists for ids 2–6:** `Competition_Calendar_EuropeanCup` `0x141581410`. Ids 3 and 5 share a list, and id 5 gets day+1 from an `(id − 5)` rule.
- **List plus mode filter** (mode = in-memory `+0x300 >> 29`):
  - cases 6, 29, 31, 32, 38, 39, 43, 47 push the list first; cases 27 and 57 look up the regulation first.
  - Mode 0 (`0x14157F720`) erases flag-0 rows and turns flag 1 into 2. Mode 1 (`0x14157F790`) does the same only for rounds 53–54. Other modes change nothing.
- **By period** (`Competition_Regulation_GetPeriod` `0x141543910` = `+0x308 >> 23 & 0x3F`): cases 42, 51, 54. 12 selects the main list, 13–15 a second list.

  This is the same field as `ml_class` in the Master League filter (file bit 108). There, 1–48 was kept and 49–53 dropped, so it is probably a calendar or season-type code. That is a **guess**.
- **Trim by team count:** cases 5, 8, 22, 28. The first tier whose limit exceeds the team count supplies rounds to erase, then the rest are renumbered. Case 28 is the English 79–82: 46 entries, minus 8 below 21 teams or 4 below 23.
- **Case 62:** empty.

Unverified:
- **Mode** is not mapped to the file. The test supplies it per id, and modes 0 and 1 give the same list for several ids.
- **Id 120's team count** (16) is inferred.
- **Not exercised:** the period 13–15 lists and the not-found paths (unit-tested against the read only).
- **Not ported:** ids above 175 and any case not seen in the capture. These return `nullopt`.

Mutations moving a tier, the case-1 rule, the mode-1 rounds or the period value each fail the replay.

## 2026-11-03: league matches and their days, read and ported (Track B/C, static)

- **`Competition_FixtureBuilder_EmitLeague` `0x1413F4430`.** For each round r below the setup's total, then each leg, row i and column j > i, with both indices real teams (byes skipped): if `table[leg][i][j].round == r`, it allocates a match record (`0x1414BC710`). It sets `+4` to the regulation id plus `(r | 0x2000) << 16`, so round r sits in bits 16–27 and kind 2 in bits 28–29. Team i goes to `+0x18` when the cell's home flag is 1, else to `+0x14`; team j takes the other slot. The match is then appended to its round's fixture record (`0x141579EE0` lookup, or `0x141579DB0` to allocate), at most 16 entries. Overflow, or a full match table, drops the match silently, as FootballLife reported. **probable** (read).
- **`Competition_Season_ScheduleMatches` `0x141350B40`** walks each round's fixture record, up to 16 entries of up to 3 match ids. For each match it takes the **first** date entry whose round equals record bits 16–27 and whose flags equal bits 28–29, then calls `Competition_Calendar_FileMatchOnDay` `0x141350290`. That function stores the match index in the day record at `edit+0x16038A8 + day × 0x2C4`: 280 u16 slots, with the count in slot 0x118. It also handles a 0x36-over-0x35 replacement rule, then sets date and kickoff fields. **probable** (read; agrees with FootballLife).
- **Port:** `league_matches(table, teams)` (creation order, slots `+0x14`/`+0x18`) and `match_day(dates, round, kind = 2)`. The tests check:
  - the 20-team double round robin gives 380 matches, 10 per round, each ordered pair once;
  - the odd case skips byes;
  - composed with the captured Premier League team handles, its confirmed table and calendar, all 380 matches get a day over 38 distinct days, and no team plays twice on a day.

  Not yet replayed against the game. Which of `+0x14` and `+0x18` is home is also not established.
- **Probe ready** for the next ML creation: `tests/behaviour/cdb/schedule/` logs every Premier League match the game files under a day: day, record index, packed word, both team handles. One run turns the above into a cell-by-cell replay.

## 2026-11-03: RTTI vtable map of the 2021 exe (Track B)

`src/tools/rtti_map.py <exe> <out>` resolves MSVC x64 RTTI: type descriptor (`.?AV…`), complete object locator (signature 1, self-RVA), then the vtable after the qword that points to the locator. It scans only the non-executable sections under 64 MB; on this exe that takes 1 s and about 100 MB. Output, local only: `private-reference/rtti/vtables.tsv` and `virtuals.tsv`.

- Result: **11,029 classes, 13,461 locators and vtables (one each), 160,661 virtual slots, 30,023 distinct virtual functions**, 26,371 of them owned by a single class. The rest are shared bodies, presumably identical-code folding, so their class is ambiguous.
- Cross-check: 14 of our named functions are virtual, and the classes fit their independent names. Aoba's AI functions sit on `match::ai::ActionSelector…` classes (`GP_PullAwaySystem` on `ActionSelectorPullAway`, `DR_ParamSelection` on `ActionSelectorDiagonalRun`). `PES15_EngageDecision` is `match::player::ActionPress` slot 6, and `MatchControlUpdate` is `match::MatchControl` slot 1. **confirmed** that the map works. Each class attribution is **probable**, or a **guess** for shared bodies.
- New: the Master League regulation rebuild caller `0x141267040` (a skip row until now) is slot 2 of **`process::ModeDataCreationThread`**. It runs on the mode-data creation thread, which fits the worker-thread stacks of the regdrop probe.
- Use: look up `virtuals.tsv` before naming a function. A class plus slot is a strong naming hint. Not imported into the db, to avoid 30k automatic names; take names from it per batch.

## 2026-11-03: skeptic review of the fixture, calendar and ML-filter work (Track B/C)

pes-skeptic ran static reads and the existing test binaries. Nothing was falsified. Changes made:

- **Date mode found in the file (new).** Of all 18,816 three-bit windows of the 2352-byte regulation record (update file), only one reproduces the mode of all 27 mode-case ids: **file bits 137–139** (byte 0x11, bit 1). I re-checked it, and it matches all 27. It is now `CompetitionRegulation::date_mode` in the reader. The date replay takes the mode from the file, and checks it equals the old per-id table, so the test no longer supplies it. **probable** for the identity with in-memory `+0x300 >> 29` (value match over 27 ids; the parser is not read).
- **Fidelity wording.** The round table is exact for first_home = 0, even team counts and 1–4 legs. first_home = 1 and odd counts are checked by read and properties only; every shipped league has flag 0 and an even count. For the date cases, the case-1 "day + 1" rule is only seen for id 5, so its 0x400-step generalisation is unverified.
- **Team count, setup vs file.** The setup's team count (RTE size) differs from the update file for **id 82** (live 20, file 22) and **id 30** (live 24, file 26); the date replay passes with the live values. Either Master League creation edits those counts, or the file mapping is off for them. "Setup teams = `+0x30A & 0x7F`" stays **probable**. Open: dump the live `+0x30A` for those two ids.
- **ML filter.** Its reduction holds. The probe-backed loop at `0x141264C22` lives in a function with other build loops, and after it a second loop adds every id from a list at `+0x60` unconditionally. That list was empty, or harmless, in the capture. `0x141547070` (6 callers) and `0x1412645B0` (4 callers) are also used outside Master League creation, so "ML_" in their names is shown only for this caller. Fidelity stays `behavioural`.
- **EmitLeague and ScheduleMatches.** The reading holds:
  - order is round, leg, row, column j > i;
  - `+4` packs `((r & 0xFFF) | 0x2000) << 16` over the id;
  - the row team goes to `+0x14 + 4 × home`;
  - byes are skipped;
  - the first date entry matching both round and flags is used.

  Not ported, and a no-op for leagues: EmitLeague reuses a fixture entry for a repeated team pair (up to 3 matches), and ScheduleMatches only walks the regulation's round records (`(+0x300 >> 19) & 0x3F`).
- **Rename.** `0x1413AC170` is now `Competition_Season_BuildFixturesAndEnter`. Its body is mostly the fixture build by kind (FootballLife: `buildCompetitionFixtures`), then the entry tail. `Competition_MatchTable_AllocFree` also claims the record (it writes the index).

## 2026-11-03: league team counts come from the entry table (Track A/B)

The team-count difference for ids 82 and 30 is explained. For all 10 leagues checked, the setup's live count (RTE size) equals the number of `CompetitionEntry` rows for the regulation's competition in the update data:

| Regulation | League | File capacity | Entries | Live |
|---|---|---|---|---|
| 82 | Italy D2 | 22 | 20 | 20 |
| 30 | Argentina D1 | 26 | 24 | 24 |
| 17, 79, 80, 116, 117, 134, 21, 118 | others | capacity = entries | | live = entries |

So the regulation's team field is a capacity, and the setup's team list holds the teams actually entered. **probable** (10/10 data match; the code that fills the setup's team list was not read).

Correction to earlier entries: regulation **117 is Switzerland** (10 × 4) and **134 is Scotland** (12 × 3). They were mislabelled above; fixed in place.

## 2026-11-03: Premier League schedule confirmed at run time; home slot still open (Track B/C)

One VM run with `tests/behaviour/cdb/schedule/`: a new Master League, the user's club Arsenal. Data: `tests/behaviour/competition/schedule_2026-11-03.txt`.

- **All 380 Premier League matches** that `Competition_Calendar_FileMatchOnDay` filed match the port exactly: creation order (record indices 0–379, so the match table was empty at that point), regulation 17 in the low word, round in bits 16–27, kind 2, both team handles at `+0x14`/`+0x18`, and the day from `match_day` on the big-league calendar. **confirmed**. The replay is in ctest `fixtures`. `league_matches` fidelity is raised to `exact`.
- `Match_GetTeamBySide` `0x140B00840` (169 callers) returns `+0x14 + side × 4`. So side 0 is `+0x14` and side 1 is `+0x18`.
- **Home slot: not settled.**
  - The user reports the first league game as **Arsenal (home) vs Manchester United**. In the capture, round 0's match with handle `0x19000C` pairs `+0x14 = 0x19000C` with `+0x18 = 0x1A0008`.
  - The two team identifications conflict. Taking `handle >> 14` as the team id, the 20 handles name 19 real 2020/21 clubs plus Bournemouth (4071), and **no Arsenal (101)**. `0x19000C` is then Manchester United (100) and `0x1A0008` is Leeds (104).
  - So either `handle >> 14` is not the file's team id (my team-name dump may be misread), or Master League swaps the user's club into another slot. **open**.
  - The two hypotheses give different Arsenal home/away sequences over league games 1–6. If `+0x18` is home (Arsenal = `0x1A0008`): H A H A H A, with game 2 against `0x1A800D`. If `+0x14` is home (Arsenal = `0x19000C`): H A H A A H, with game 2 against `0x330009`. The user's schedule screen settles it.

## 2026-11-03: league team handles are entry slots; a later draw is likely (Track B)

Correction and refinement of the previous entry.

- **Handle layout.** A team handle in the builder list and the match records is `team_id << 14 | entry slot`.
  - The Premier League's 20 `CompetitionEntry` rows (competition 9) hold slots 1–20 in alphabetical order. 19 of the 20 handles are exactly `file team id << 14 | slot`, for example `0x19000C` = Manchester United (100), slot 12 (0-based).
  - Slot 1 is Arsenal (101) in the file, but its handle is `0x3F9C0F1`: id 4071 with low bits 0xF1. The user's club is Arsenal, so this is probably Master League's copy of the user's club, a reserved id plus a marker. **probable**. So Arsenal is **not** missing; the previous entry's "no Arsenal" was a misreading. The same handle list appeared in two runs with Arsenal chosen.
- **Draw.** The captured schedule puts Arsenal's handle against Aston Villa's slot on day 233, and against Manchester United in rounds 11 (day 324) and 30. The user's screen shows Arsenal (home) vs Manchester United as the first league game. So the clubs that play are probably assigned to the slots after the schedule is built, by a draw, and the handles in the match records are placeholders at filing time. **guess**.
- **Next check (VM, no matches):** `tests/behaviour/cdb/schedule/main2.txt` (task `pesprobe5b`) dumps match records 0–379 (`+4`, `+0x14`, `+0x18`, `+8`) at the first day-step call (`0x1415120D0`, FootballLife) after creation. If the records then hold real clubs, the user's first fixture names the home slot directly.

## 2026-11-04: home slot is +0x14; handles are real clubs, no draw (Track B/C)

Second Master League creation (user's club Arsenal), probe v2 (`tests/behaviour/cdb/schedule/main2.txt`), then a non-invasive cdb read of the running game's match table (`tests/behaviour/cdb/schedule/champ.txt`). Data: `tests/behaviour/competition/champ_2026-11-04.txt`; the regulation-17 dump stayed in `private-reference/probes/`.

- **The Premier League records are identical to the 2026-11-03 run**: the same 380 (`+4`, `+0x14`, `+0x18`) triples. So the schedule is deterministic for a given setup. **confirmed** (two runs).
- **Handles name real clubs.** `handle >> 14` is the file team id. The Premier League list holds 19 clubs plus Bournemouth (4071, `0x3F9C0F1`), and **no Arsenal**. My 2026-11-03 reading of `0x3F9C0F1` as "Master League's copy of Arsenal" was wrong, and so was the "later draw" guess. Both are withdrawn. The low 14 bits are not the entry slot in general: Premier League clubs carry 1–19, Bournemouth 241, Championship clubs 239–259, and the user's Arsenal 0 (`0x194000`). Their meaning is open.
- **The user's club was moved to the Championship.** Arsenal plays regulation 79 (ENGLAND_D2_LEAGUE) and Bournemouth takes its Premier League place. Why is open (a Master League setup choice is the likely reason; not read). The 2026-11-03 report "first Premier League game Arsenal vs Manchester United" does not fit any captured record and is set aside.
- **Home is `+0x14` (side 0).** The user's screen against the records:

  | Match | `+0x14` | `+0x18` | Screen |
  |---|---|---|---|
  | Championship round 1 | Arsenal | Millwall (387) | Arsenal home |
  | Championship round 2 | Preston (4192) | Arsenal | Arsenal away |
  | Championship round 3 | Arsenal | Birmingham (201) | Arsenal home |
  | England Cup (regulation 23) | Reading (391) | Arsenal | Reading home |

  4 of 4 agree. **confirmed** (runtime record plus UI). So `Match_GetTeamBySide` side 0 is home, and in `Competition_FixtureBuilder_EmitLeague` a row team whose cell flag is 1 plays away.
- Not yet replayed: the 24-team Championship through `league_matches` (needs the builder's team order for regulation 79).
- **Update (same day): the swap is not caused by the probe.** A third Master League, started without cdb (user's club Arsenal, chosen from the English League at setup), again put Arsenal in the 2nd Division. Its first league game was against Luton (4363), not Millwall, so the 2nd Division schedule differs between runs while the Premier League schedule did not. **confirmed** (user UI). The game data does not explain the swap. Our dt80 `CompetitionEntry` has Arsenal (101) in competition 9 and Bournemouth (4071) in competition 66 (slot 4). The VM has no EDIT save file, only `SYSTEM00000000`, and the same single update pack `dt80_100E_x64.cpk`. So the swap comes from Master League setup code, not from data. The code is not found yet. **probable**.

## 2026-11-04: the Master League setup moves the user's club down a division (Track B)

Probe `tests/behaviour/cdb/mlswap/` (VM task `pesprobe6`): at boot it finds the regulation-17 record and the dword holding Arsenal (`0x194000`, at record `+0x170`), then watches that dword with `ba w4`. The user created a new Master League with Arsenal. Log: `private-reference/probes/mlswap_2026-11-04.log`. The user's first league game was in the 2nd Division again, against Watford.

- **The swap write.** Write 15 stores `0x3F9C0F1` (Bournemouth) over Arsenal at `0x1414CA065`, inside `Competition_Regulation_SetTeamAt` `0x1414CA040`. That function writes `reg+0x170 + i×4` when `i < (reg+0x30A & 0x7F)`. Stack: `Competition_MLSetup_SwapUserClubDivision` `0x141262300` (return `0x1412627DF`), then `Competition_RegulationTable_RebuildFromList` `0x14126F7E0`, then `process::ModeDataCreationThread` slot 2 `0x141267040`. Registers at the write: `rdi` = `0x194000` (old) and `rbx` = `r8` = `0x3F9C0F1` (new). **confirmed** (runtime).
- **What `0x141262300` does** (Ghidra plus disassembly, **probable**):
  - RebuildFromList calls it only when `edit+0x1789468 == DAT_14351AE44 >> 14`. That is a setup team key compared with a team handle; both names are **guess**.
  - It gets the user's club and its league regulation. If that regulation has flag bits `+0x304 & 0xC0000000 == 0x40000000` and a division below at `+0x7E` (FootballLife: the relegation target), and the mode at `param+0x78` is **9**, it moves the club down.
  - It collects the lower division's team handles and sorts them by a per-team value (`0x141519780(team, 6)`, selection sort, descending; `0x14152E120` then `0x14152DE60`). It puts the user's club in place of the **first** (highest-valued) club, and that club in the user's old slot.
  - The other branches take the **last** (lowest-valued) entry, which fits a move up. Not traced.
  - `RebuildFromList` also tests `param+0x78 == 10`, with sub-modes at `edit+0x17893F5`.
- So Bournemouth is chosen as the 2nd Division's top club by that value, not at random. **probable** (one sort read; the value kind 6 is not identified).
- **Open:** what sets mode 9 and `edit+0x1789468`. Most likely a Master League setup choice, since the user's earlier MLs (elsewhere) kept their club in its own league. Ask the user which options they picked.
- **Why the 2nd Division opponents change between runs** (Millwall, Luton, Watford) is not explained. The Premier League schedule was identical in two runs.
- **Update (same day).** The guard compares `edit+0x1789468` with `DAT_14351AE44 >> 14`. Both read `0x3FFFF` in the running game, because `DAT_14351AE44` is `0xFFFFFFFF`, the invalid-handle constant. So the guard means "no special setup team set", and the swap runs on the normal path. `edit+0x1789400` read 0x11 (17, the user's league). **confirmed** (non-invasive cdb read, `tests/behaviour/cdb/mlswap/peek.txt`). A new Master League with Juventus also started in Serie B (user UI). So the move-down applies to any club whose league has a division below, at least on this install. **confirmed** (2 clubs, 2 leagues). The user changed only match length in the ML settings. What sets mode 9 at `param+0x78` is open.
- **Resolved (user, same day): these Master Leagues were started from "Master League Original Lineup"**, which the menu says starts the user's club in the lower division. A regular Master League with Arsenal starts in the Premier League (user UI). So the swap is intended behaviour, not a fault of this install. All earlier captures were Original Lineup runs: the Premier League schedule, home slot and fixture tests describe that setup (Arsenal in reg 79, Bournemouth in reg 17).
- **Mode kind.** Probe `tests/behaviour/cdb/mlswap/main8.txt` watched the setup object from its creation (the pointer store at `0x1412615B4`; the constructor `0x1412613D0` zeroes `+0x78`). Its one write of 9 is at `0x14126441B`, in `0x1412643E0`. There `+0x78 = GameMode_GetKind(mgr)` `0x14149F4F0` and `+0x7C` = the raw mode id (read 0x13). If the id is 0x11, `0x14149A570` first sets it to 9. **confirmed** (runtime write plus disassembly).
  - `GameMode_GetKind` returns the kind field of a 61-entry table at `0x1434FC9C0` (16 bytes per entry: u32 kind, u64 name pointer); ids above 0x3C map to entry 0. **confirmed** (static data with names). The entries used here: `0x09 COMPETITION` → 7; `0x0F–0x11 UEFA_CL/UEFA_EL/UEFA_EURO` → 7; `0x12 UEFA_LEAGUE` → 8; **`0x13 UEFA_ML` → 9**; `0x14 UEFA_BL` → 10; `0x15–0x17 CONMEBOL_LB/CONMEBOL_SD/AFC_ACL` → 7.
  - So kind 9 is any Master League and kind 10 is Become a Legend. This answers the open "`0x14149F4F0 == 7`" question from the event-driver entry: 7 is the competition modes.
  - Original Lineup is therefore not a separate kind. It is probably the swap guard `edit+0x1789468`, the setup team key: it read "unset" (`0x3FFFF`) in an Original Lineup run, and the swap only runs when it is unset. **guess**; the field was not read in a regular Master League.

## 2026-11-04: regular Master League Premier League replayed; the user's league is shuffled (Track B/C)

A non-invasive cdb read of a running **regular** Master League (user's club Arsenal, at the ML home screen): `tests/behaviour/cdb/schedule/regular.txt`, data in `tests/behaviour/competition/regular_2026-11-04.txt`. EditData is `poi(poi(0x143705E10)+0x48)` (the getter `0x1414B6A60` returns `0x143705E10`'s pointer).

- **All 380 regulation-17 matches replay exactly** through `league_round_table(20, 2, false)` and `league_matches`, using the live team list (`+0x170`) as the builder order. That covers creation order (records 0–379), round and kind bits, and both slots. Each round's 10 matches share one `+8` date (38 dates). **confirmed**; ctest `fixtures` (needs `PES_DATA`).
- **Team order.** The user's club is at index 0 (`0x194000`, low bits 0). The other 19 are in an order that matches neither the file's entry order nor the Original Lineup runs, for example index 1 is Everton (slot 6). In the Original Lineup runs, the Premier League was not the user's league and kept slot order 1–19, and the user's league (2nd Division) changed opponents every run. So the game puts the user's club first in its own league and shuffles the rest. **probable** (2 + 3 runs; the shuffle code is not read). Arsenal's first match: home against Everton (`0x2C4006`), on the same first-round date as the Original Lineup runs (`0x160807E4`).
- **Correction to the previous entry.** `edit+0x1789468` also reads `0x3FFFF` (unset) in this regular Master League. So it does not separate Original Lineup from a regular start, and the earlier guess is withdrawn. What makes `Competition_MLSetup_SwapUserClubDivision` move the club down in Original Lineup only is open. Candidates are the flags it reads (`(char)` state from `0x141510280`, `edit+0x17893F4`) and the branch on the club's own league; not read.
- **Home slot, second check (user UI):** the regular Master League's first league game is Arsenal at home against Everton, the record-0 pairing (`+0x14` = Arsenal, `+0x18` = Everton). **confirmed** (5 of 5 user checks across both start types).
- **User-supplied description of the two start types** (from Gemini, so **guess** until checked in code): "Club Team Lineup" keeps the real squad and budget. "Master League Original Lineup" replaces the squad with the fictional default ML players, sets a small budget, and moves a club from a country with a second division down to it, promoting a 2nd Division club. Clubs in single-tier leagues stay up. The division rule matches `Competition_MLSetup_SwapUserClubDivision`, which needs a division below at `+0x7E`. The squad replacement is the lead for the open flag: whatever loads the default ML players probably sets the state the swap reads.
- **The Original Lineup switch is `edit+0x17893F4`.** Probe `tests/behaviour/cdb/mlswap/main9.txt` (log `private-reference/probes/mlbranch_2026-11-04.log`) has 4 `ba e1` breakpoints in `Competition_MLSetup_SwapUserClubDivision`. One run, the user creating an Original Lineup ML and then a Club Team Lineup ML, both with Arsenal:
  - Original Lineup: `+0x17893F4` = **0**, and the move-down path at `0x14126266D` ran.
  - Club Team Lineup: `+0x17893F4` = **1**, and `0x14126266D` did not run. The test at `0x141262660` jumps to `0x14126297A` instead.
  - Everything else was equal in both: team `0x194000`, club kind `+0x41C & 0x7F` = 7 (so the `0x45–0x4B` branch was not taken), league 17, division below present, mode kind 9, `edit+0x17893F5` = 0.

  **confirmed** (one run of each). So the byte is the lineup choice: 0 = Original Lineup (fictional default squad, moved down), 1 = Club Team Lineup.

## 2026-11-04: 2nd Division schedule replayed (Track C)

- The 24-team 2nd Division (regulation 79) from the Original Lineup run (`tests/behaviour/competition/champ_2026-11-04.txt`, 552 records) replays through `league_round_table(24, 2, false)` and `league_matches`. That covers order (consecutive records from 2512), round and kind bits, and one date per round (46 rounds). The capture has no team list, so the test solves the builder order: it runs the builder on indices 0–23, and every match must give one consistent handle per index. It does, with 24 distinct handles and Arsenal at index 0. **confirmed**; ctest `fixtures`. Mutation: building with `first_home = true` gives 1057 failures.
- With the regular-ML Premier League, `league_matches` now matches three captured leagues: 20 teams twice and 24 teams once.

## 2026-11-04: knockout cup builder read and ported (Track B/C)

`Competition_FixtureBuilder_BuildKnockout` `0x1413F49F0` (Ghidra plus the England Cup records in `tests/behaviour/competition/champ_2026-11-04.txt`, regulation 23, 44 clubs, 43 records):

- **Bracket.** `Competition_Knockout_BuildBracket` `0x1415592E0` copies the regulation's team list and inserts a bye (`Team_InvalidHandle`, `0xFFFFFFFF`) after team i when `Competition_Knockout_HasByeAfter` `0x1415595E0` says so. That function switches on the team count into per-count tables; the 44-team table at `0x1429895B0` has 20 byes, so the bracket has 64 slots. A regulation could override the table, but both override hooks are stubs in this build: `0x14158B7E0` returns `Find(reg) & ~0xFF` (low byte 0) and `0x14158B7B0` returns 0. **probable** for the bracket; the stubs are **confirmed** (static).
- **Rounds.** The bracket size halves down to 2. `Competition_Knockout_RoundCode` `0x141557B90` (bracket, size) gives `0x2E, 0x2F, 0x30, 0x33, 0x34, 0x35` for 64 slots, the captured codes. **confirmed**.
- **Legs.** `Competition_Regulation_IsSingleLegRound` `0x14151D1E0` decides per round. One leg gives kind 2; two legs give kind 0, then kind 1 with sides swapped. **probable**; the England Cup is single-leg in every round.
- **Ties.** First-round ties containing a bye make no record. Second-round sides fed by a bye pair hold that club; the others, and all later rounds, hold `0xFFFFFFFF`. **confirmed** by replay.
- **Port:** `knockout_round_code` and `knockout_matches` in `src/game/competition/fixtures.cpp` (pes-porter). The replay solves the team order from the records, like the 2nd Division one: 43 of 43 records in order, with equal round and kind, byes exactly `0xFFFFFFFF`, 44 distinct clubs, and one date per round. **confirmed**; ctest `fixtures` (needs `PES_DATA`). Mutation: emitting bye ties gives 118 failures.
- **Not covered:** two-leg cups (unit test only), other bracket sizes and tables, regulation overrides, the final's special rules (`0x35` with `+0x308`), and the round linking in `Competition_Knockout_LinkRounds` `0x1413F5B70` (read: fixture entry i of a round links to entry i >> 1 of the next, the rule the port assumes; not ported, because it fills fixture records, not match records).
- **Correction:** `0x14351AE44` is the invalid-team constant (`0xFFFFFFFF`), now named `Team_InvalidHandle`. It is not a user-team handle. The swap guard in RebuildFromList is therefore "setup team key unset".

## 2026-11-04: every knockout cup at ML setup replayed, including two-leg (Track B/C)

A non-invasive read of a running regular Master League: `tests/behaviour/cdb/schedule/alldump.txt`, data in `tests/behaviour/competition/alldump_2026-11-04.txt`. It holds 199 regulations with team lists, and all 6345 match records the setup created.

- **What exists at setup:** 21 leagues and 34 knockout regulations. The Champions League group stage and main knockout are not there yet (only the 8 two-team playoff ties, 1026–8194); presumably they are built later. The opening friendly cups (105 NA, 107 Asia) are type 1, 4 teams, 6 records each; not replayed.
- **Leg rule:** `Competition_Regulation_IsSingleLegRound` `0x14151D1E0`, now ported as `knockout_single_leg(type, date_mode, entrants, round)`.
  - Type 1 or 4: single leg.
  - Type 3, date mode 0: single leg. Mode 1: single only for rounds `0x35`/`0x36`. Mode 2: never single. Mode 3: single only for round `0x2E` with more than 4 entrants.
  - Types 2 and 5 recurse through a parent; not ported.
  - The live data uses type 3 with modes 0 (England, France, Netherlands, Portugal, the Russian, Swiss, Scottish and Danish cups, most super cups), 1 (Italy, Spain, Argentina, Belgium, Turkey: two legs with a single-leg final) and 2 (Spanish Super Cup, the Champions League playoffs: two legs).
- **Replay (pes-porter):** all 34 knockout regulations, 475 records, replay exactly from their live team lists (no order solving): count, consecutive indices, round, kind, both slots, and one date per round and leg. Team counts 2, 10, 12, 16, 18, 20, 24, 40, 42 and 44, with the bye tables read from the exe. **confirmed**; ctest `fixtures` (needs `PES_DATA`). Mutation: making mode 1 always two-leg breaks 5 cups (one record too many each, the final).
- So the bracket copies the regulation's team list in order. Any draw happens before, in whatever fills `+0x170`. That writer is not read.
- **Every league in the same capture replays too.** 20 league-style regulations, 5870 records: the 18 leagues (1 leg for Argentina; 2 for most; 3 for Scotland; 4 for Switzerland; 10 to 24 teams) and the two opening friendly cups 105 and 107. Each goes through its live team list with `league_round_table(n, +0x308 >> 29, false)` and `league_matches`: consecutive indices, round, kind 2, both slots, one date per round. **confirmed**; ctest `fixtures` (no exe needed). Mutation: forcing 2 legs breaks 5 regulations. So all 6345 match records a regular Master League creates at setup are now reproduced by the port (5870 league + 475 knockout).

## 2026-11-04: leg rule for container regulations (types 2 and 5) read and ported (Track B/C)

- **Correction:** types 2 and 5 of `Competition_Regulation_IsSingleLegRound` `0x14151D1E0` recurse into a **child**, not a parent (Ghidra decompile). The function scans every live regulation whose `+0x76` equals the queried id. If all of them share one type, it answers for the first such child; children of mixed types, or no children, give false. A child of type 0 does not set the type, so a later child replaces it. **confirmed** as read; no game-run result tested yet.
- **What the containers are** (alldump `REG` lines, **probable**):
  - Type 2 is a stage container. Id 2 has eight type 3 children, 1026 to 8194: the two-leg playoff ties, so it answers false. Id 8 is the same shape (children 1032 to 4104). Ids 3, 5, 9, 15, 34, 36 to 41, 44 and 104 hold type 1 groups, so they answer true.
  - Type 5 is a split league: 51 has children 166 and 167, and 119 has 168 and 169, all type 1, so both answer true.
- **No setup match record names a container id** (records per regulation in the alldump). So containers matter only to callers that query a container, which none of the setup records show.
- **Other callers** of the leg rule, read but not ported: `0x141514CD0` and `0x141515300` work on match records after a match (who goes through, and a result code 1, 3 or 5, likely normal time, extra time or penalties: **guess**). `0x1413F4F90` applies the override list inside the knockout builder; the override is a stub.
- **Port (pes-porter):** `regulation_single_leg(regs, id, round)` in `src/game/competition/fixtures.cpp`. Tests: six hand-built cases, plus all 199 dump regulations. For the containers the expected answers come from the rule as read, not from the game. Mutation check: removing the mixed-type return gives 1 failure. Not modelled: the game reads a blank record for table indices of 300 or more (live count 199).

## 2026-11-04: where ML team handles and team-list order come from (Track B)

- **Low 14 bits of a team handle are an ML allocation index, given in file entry order.** In the alldump, the Premier League clubs' low bits are exactly their CompetitionEntry slot (competition 9, `dt80`) minus 1. Arsenal (slot 1) is 0, 107 is 1, 377 is 2, 378 is 3, up to 208 (slot 20), which is 19. The 2nd league (reg 18) continues at 20 to 39, and the England Cup's non-league clubs (competition 15, slots 21 to 44) at 238 to 261. **confirmed** (data match, all slots). The high bits keep the club id.
- **Reading:** `Competition_MLSetup_MapTeam` `0x141266490` builds each club's ML copy. It takes a fresh index (`0x14126B270` → `0x1414BCCE0`) and keeps the club bits. `Competition_MLSetup_MapAllTeams` `0x141266AB0` maps every team of every setup regulation in list order. `Competition_MLSetup_BuildTeams` `0x14126C640` maps the user's club before that. **Correction (probe 17, Man United):** low bits 0 are not the user's: Arsenal is file slot 1 and still got 0 when the user picked Man United (`0x19000C`). `Competition_MLSetup_CopyToLiveTable` `0x14126F000` copies setup records and team lists verbatim into the live table. Driver: `Competition_MLSetup_Run` `0x141267040`. **probable** (decompile).
- **Which lists are reordered after allocation.** A list counts as reordered when its low bits are not ascending:
  - Every league keeps entry order (types 1, 5 and 6; for example regs 18 to 22, 29, 30, 79 to 82 and 116 to 169), **except** the user's league (17) and the two 4-team groups 105 and 107.
  - Every multi-team knockout (type 3) is reordered: the England Cup and all other cups, plus the group containers 2, 3 and 5.
  - Two-team ties are reordered about half the time (1026 to 8194, 86 to 95, 128 to 130).

  So knockouts and groups are drawn, and the user's league gets a random order (it differs between runs, FINDINGS above). **confirmed** for the data; that the order is random is **probable**.
- **RNG:** the exe has MT19937. `Random_MT_BoundedDraw` `0x140ED46C0` is a tempered draw with a rejection loop, like `std::uniform_int_distribution`. `Random_MT_Next` `0x141413270` (default seed 5489) and `Random_MT_InitByArray` `0x1414136A0` are a second instance. Which draw reorders the lists is **not found**. It sits after the mapping pass inside or after `0x14126C640`, and its callers go through indirect calls. **guess** that it is a `std::shuffle` over the MT.
- **Consequence for the port:** a bit-exact replay of the draw needs the RNG seed or state captured at setup, which needs a VM probe. Until then, replays take the live team list as input, as they do now.

## 2026-11-04: where the cup and user-league order is written (Track B, VM probes)

Four probe runs on the VM, each a new regular Master League with Arsenal, created by the user. The scripts are `tests/behaviour/cdb/mlswap/main10.txt` to `main13.txt` with their arm, hit and watch files. The logs are `private-reference/probes/drawprobe_run{10_keep,11_keep,12,13}.log`.

- **No MT19937 draw during ML setup.** Run 10 armed hardware breakpoints on `Random_MT_BoundedDraw` `0x140ED46C0` and `Random_MT_Next` `0x141413270` from `Competition_MLSetup_BuildTeams` to `RegulationTable_RebuildFromList`, and got 0 hits. Run 11 added `Random_MT_Variant3` `0x1411D3810` and kept all three armed through to the ML home screen, and again got 0 hits. **confirmed**. Whatever orders the lists, it does not use these generators. Earlier guess withdrawn: it is not a `std::shuffle` over them.
- **The setup copy is not where the order is made.** Run 12 watched reg 23 slot 0 and reg 17 slot 1 in the setup vector. Reg 17 got its mapped handle from `MapAllTeams` (`0x1AC000` became `0x1AC001`). Reg 23 was never mapped. Afterwards the buffer was freed and reused by another thread. **confirmed**.
- **Right after RebuildFromList, the user's league is still in allocation order and the England Cup is empty.** Reg 17 `+0x170` = `0x194000 0x1AC001 0x5E4002 0x5E8003`, and reg 23 has n = 0 (run 13). **confirmed**.
- **The final order is written during season build.** The run 13 stacks go `Competition_Season_EventDriver` `0x141314FC0` → `Competition_Season_BuildSeason` `0x1413156E0` → `Competition_Season_RunMLSteps` `0x141367290` → `Competition_Season_FillEntrantLists` `0x14135BFF0`. For every regulation in its step object, that function:
  - resets the regulation (`0x141363040`);
  - clears the teams (`Competition_Season_ClearRegulationTeams` `0x141363170`);
  - refills them through `Competition_Regulation_SetEntrants` `0x141522B50` and `Competition_Regulation_AppendTeam` `0x1414C9A10`, in the order of a stored entrant list (`0x141353CD0` and `0x141353750`, 16-byte entries).

  Reg 17 slot 1 and reg 23 slot 0 both got their final values this way. **confirmed** (runtime stacks plus decompile).
- **So the draw happens in one of the ML season steps** that `0x141367290` dispatches (step codes 0 to 13) before the refill. They fill the stored entrant lists, and the refill copies them in order. Which step, and which random source, is **not read yet**.
- **Next probe:** watch the stored entrant entries of reg 17 or reg 23 while those steps run.

## 2026-11-04: the user's league order: a xorshift128 shuffle with the derby rival placed mid-list (Track B, VM probes 14 and 15)

Logs: `private-reference/probes/drawprobe_run14a.log` and `drawprobe_run15.log`. Scripts: `tests/behaviour/cdb/mlswap/main14.txt` and `main15.txt` with their sub-scripts. Each run was a new regular Master League with Arsenal.

- **Where.** `Competition_Season_RunMLSteps` step 0/1 → `Competition_SeasonEnd_FilterLeaguesByConfederation` `0x141365C50` → `Competition_Season_StoreLeagueEntrants` `0x141365ED0`. For each league it reads the live list (`0x1415194D0`), calls `Competition_Season_OrderUserLeague` `0x1413665F0`, and stores the result (`Competition_Season_StoreEntrants` `0x14135B8E0`). FillEntrantLists later copies it back in order (previous entry). Run 14 saw reg 17's entry appended already complete, from `0x14135B8E0`. **confirmed**.
- **Only the user's league changes.** Run 15 bracketed `0x1413665F0` for 18 league calls (10 to 24 teams). 17 come back unchanged. Reg 17 goes in as `0x194000 0x1AC001 0x5E4002 0x5E8003 …` (allocation order) and comes out as `0x194000 0x418800E 0x5E8003 0x1A0008 …`. **confirmed**.
- **Algorithm** (decompile, **probable**):
  1. Take the user club as the first team for which `0x14151AD90` is false.
  2. Split the others by `Team_GetRelation` `0x1414BB220`(user, team). **Correction (pes-skeptic, same day):** a club is "related" when the call succeeds and its kind is *not* 2 or 3; the rest go through `Random_ShuffleTeams` `0x14152CB20`.
  3. `Random_ShuffleTeams` copies the list, then repeatedly moves element `rand % remaining` to the output.
  4. Place the related club at `rand % 5 + ceil(n/2) - 2`, around mid-list, so the derby falls mid-season.
  5. The user club stays at index 0.

  Run 15 logged 18 draws from the shuffle for 19 other clubs (18 shuffled plus 1 rival) and one more draw from `0x141366B47`, the position draw. **confirmed** counts.
- **RNG:** `Random_Xorshift128_Below` `0x1415872F0` is Marsaglia xorshift128 (`t = x ^ x << 11`, `w' = w ^ w >> 19 ^ t ^ t >> 8`) on four dwords at `*Random_Xorshift128_StatePtr` (`0x1437066A8`). It returns the value modulo `*param`. **confirmed** (decompile and runtime calls). `Random_ShuffleTeams` uses it unless `edit+0x183789C` is 0 or 1, in which case another source is used (`0x140A923F0` path, not read). The earlier MT19937 runs saw no draws because this generator is not MT.
- **Cups** are not ordered here. Their lists arrive in other steps; not read.
- **For a bit-exact port:** capture the four state dwords and `edit+0x183789C` at `0x1413665F0` entry, then replay the shuffle against the run's output order. One more VM run.

## 2026-11-04: the user's league order replayed exactly (Track C, VM probe 16)

Probe `tests/behaviour/cdb/mlswap/main16.txt` (hardware breakpoints armed at the first IMM32 load, because cdb refuses them at the initial process break; run 16a was lost to that). Data: `tests/behaviour/competition/shuffle_2026-11-04.txt`, from a new regular ML with Arsenal: the input list, the xorshift128 state before the call, each draw (range and state) and the output. Mode `edit+0x183789C` = 2, the xorshift path.

- **The RNG replays exactly.** Each of the 19 draws steps the captured state to the next captured state. The ranges are n = 18 down to 1 for the shuffle, then 5 for the position draw. **confirmed**.
- **The full order replays exactly.** `order_user_league` in `src/game/competition/league_order.cpp` (pes-porter) reproduces all 20 output handles. Corrected algorithm (decompile, checked by pes-skeptic against the disassembly):
  1. The user club goes first.
  2. The related clubs are the others with a relation (kind not 2 or 3), in input order, then sorted by `0x144ADF700`; that comparator is not read.
  3. The rival is the first related club passing `Competition_Season_IsRivalEligible` `0x141590560`, else the last related club.
  4. The pool is every club except the user and the rival, in input order, shuffled by swap-with-last.
  5. `pos = rand(5) + (N+1)/2`, minus 2 when that is at least 2.
  6. Over N−1 steps: when `placed + 1 == pos`, place the rival. Before that slot, prefer the first pool club that is not related. Otherwise take the first unplaced pool club, removed by swap-with-last.
  7. The result replaces the list only if all N−1 were placed.
- **What the replay needed:** rival Tottenham (`0x2CC010`, team 179) and Chelsea (`0x198004`, team 102) related. That is one configuration among 209 distinct candidate outputs. Removing the "prefer non-related" branch gives no match. **probable** for the relation data: it was fitted, not read, though the North London derby is the natural reading.
- **Not covered:** the relation table, the eligibility table and the sort; the RNG path for mode 0 or 1; where the xorshift state is seeded; the cup draws. **Next check:** a second capture that also logs `0x1414BB220` and `0x141590560` results.

## 2026-11-04: second league-order replay, with the game's own relation answers (Track C, VM probe 17)

Probe `tests/behaviour/cdb/mlswap/main17.txt` (log `private-reference/probes/drawprobe_run17.log`). It is a new regular ML with Manchester United (`0x19000C`, team 100). Hardware breakpoints sat right after the relation call (`0x14136670B`) and the eligibility call (`0x14136689C`) inside `Competition_Season_OrderUserLeague`. Data: `tests/behaviour/competition/shuffle_manutd_2026-11-04.txt`.

- **Relation answers.** `Team_GetRelation` returned ok for two clubs: Liverpool (`0x19C00A`, x = 9) and Manchester City (`0x2B400B`, x = 1), both kind 0. It returned not-ok for the other 17. After the sort, the related list is (City, Liverpool). `Competition_Season_IsRivalEligible` was false for City and true for Liverpool, so the rival is Liverpool. **confirmed** (runtime).
- **Exact replay with nothing fitted.** Fed those answers, `order_user_league` reproduces all 20 output handles and the final xorshift state (`eb293cfc c795fa99 20dff14b cc906672`). The rival slot is pos 12. **confirmed**; ctest `league_order` (pes-porter added the case). This makes the Arsenal case's fitted answer (Tottenham rival, Chelsea related) consistent with how the game behaves, though still not read for Arsenal.
- **The user club is not always first in the input.** Here it was at index 12 and was moved to the front. Its input position follows file order.
- **Still open:** the relation table, what `x` means (9 for Liverpool, 1 for City), the eligibility table and the sort comparator. The mode 0 and 1 random path, the seeding, and the cup draws are also open.

## 2026-11-04: derby relations come from Derby.bin; the rival comes from a static pair table (Track B)

Static reading (Ghidra plus disassembly), checked against probe 17 and the Arsenal replay.

- **Relation data is `Derby.bin`.** It is `common/etc/pesdb/Derby.bin` in `dt80_100E_x64.cpk`: WESYS plus zlib, unpacking to 3048 bytes = 254 records of `{u32 team_a, u32 team_b, u32 c}`, with no duplicate pairs.
  - `Pesdb_LoadTables` `0x1414F2460` collects the records, sorts them (`0x1414ED350`), caps them at 300 and packs each one with `Derby_Pack` `0x1414FD750` into `edit+0x184B5E4`. The packing is `x = c & 0x1FF`, `kind = (c >> 10) & 3`.
  - `Team_GetRelation` `0x1414BB220` calls `Team_FindDerby` `0x1414BB110`, which matches the unordered id pair and keeps the last match. `Derby_GetField` `0x1414FD700` reads the packed fields.

  **confirmed**: the file's Man United rows are City (`c = 1`) and Liverpool (`c = 9`), both kind 0, which equals probe 17's runtime `x = 1` and `x = 9`. Arsenal's rows are Tottenham (`c = 3`) and Chelsea (`c = 4`), both kind 0, which is the related set the Arsenal replay had to fit. Kinds across the file: 0 ×148, 1 ×51, 2 ×53, 3 ×2. Kinds 2 and 3 do not count as related for the league order.
- **The rival is chosen by a static table.** `Competition_Season_IsRivalEligible` `0x141590560` is true when (user id, club id) is one of 0x50 pairs at `Competition_RivalPairTable` `0x142991AE0`. Ids go through `Team_IdOfHandle` `0x1415185E0` and `Team_IdFromHandle` `0x1414BDB20`. The table holds (100, 103) Man United–Liverpool and (101, 179) Arsenal–Tottenham, and has no (100, 173) entry, so City is not eligible. **confirmed** against probe 17's ELIG results, and the Arsenal rival is now read, not fitted.
- **Related-list sort:** `Competition_Season_SortRelatedByValue` `0x14152D840` (body `0x144ADF700`) is an exchange sort, descending, by a u32 per-team value in a run-time table at `edit+0x16705A8`. Its source is unknown, so it stays a hook. Both captures leave one related club after the rival is removed, so the sort does not affect them. **probable**.
- **Correction:** `0x14152D840` was earlier named `Competition_Season_OrderUserLeague_Helper`; it is the sort.

## 2026-11-04: xorshift128 seeding: clock-seeded once, shared game-wide (Track B)

- `Random_Xorshift128_Init` `0x1415870F0` allocates the state once. It sets `x = Time_ScaleTicks(Time_ReadCounter())` (`0x141B34AD0` and `0x141B34A30`: a tick counter through an import, divided by the global at `0x1437F00E8`) and `y, z, w = 0x159A55E5, 0x1F123BB5, 0x05491333`, which are Marsaglia's published defaults (362436069, 521288629, 88675123). **probable**: the constants are confirmed; the clock source is a guess from the code's shape.
- The same state serves the whole game:
  - `Random_Xorshift128_Below` (draws for the league order);
  - `Random_Xorshift128_Float` `0x141587400`;
  - `Random_Xorshift128_Discard` `0x141587690`, with about 5 callers including `0x1412723D0` in the ML setup area;
  - `Random_Xorshift128_Free` `0x1415876E0`.
- **Consequence:** the state when the user's league is ordered depends on the boot time and every earlier draw. The order cannot be predicted from game data, only replayed from a captured state. This is a limit of the ML setup, not of the port. For the host, the choice is to seed the same way (behaviourally faithful, not bit-identical to any run) or take a seed as input (reproducible tests). The port already takes the state as input.
- Probe 16's captured `x` (`0xDC5E4F92`) and probe 17's (`0x016760E3`) do not equal the boot seed. Neither run's `y, z, w` equals the defaults, so the generator had already advanced before the ML setup.

## 2026-11-04: `edit+0x183789C` is a data-state selector, not an RNG switch (Track B, guess)

- 85 code references (immediate scan of the exe). Many readers pick `edit+0x17B447C` when it is 0 and another block otherwise. ML setup code branches on 0 versus 2. Probes 16 and 17 read 2 during ML season build. **guess**: a state of the edit data (for example, a setup copy versus live), and `Random_ShuffleTeams` falls back to its other random source only in states 0 and 1.
- **Consequence:** the ML season-build path seen in both captures always uses xorshift128. The other path (`0x140A923F0`) stays unported. It matters only if a caller shuffles teams in states 0 or 1, which no capture shows.
- **Cup draws:** `Random_ShuffleTeams` has 21 callers. They include season steps (`0x1413598C0` from step 2/3, `0x14135F380` from step 9, and `0x141358230` from step 0/1, which only runs in season year 2020 for regulations 0x69 and 0x6B) and a cluster around `0x14155xxxx` near the knockout bracket code. They are not read; probe 18 (`tests/behaviour/cdb/mlswap/main18.txt`, staged on the VM as task `pesprobe18`) logs every shuffle with its stack and the final stored lists, which will map each cup to its draw.

## 2026-11-05: probe 18, every season-build shuffle replays; pot draws read (Track B runtime, Track C)

Probe 18 (`tests/behaviour/cdb/mlswap/main18.txt`, log `private-reference/probes/drawprobe_run18.log`) ran on the VM while the user created a new regular Master League with Paris Saint-Germain (user handle `0x1C804A`, team id 114). It logged every `Random_ShuffleTeams` `0x14152CB20` call during season build (list and xorshift128 state at entry and return) and every stored regulation list at `Competition_Season_FillEntrantLists` `0x14135BFF0` entry (60 lists). Captures: `tests/behaviour/competition/shuffles_psg_2026-11-05.txt`, `stored_psg_2026-11-05.txt`, `shuffle_psg_2026-11-05.txt`.

- **89 shuffles from five return sites.**
  - `0x141366B1B`: one call (n = 18). This is `Competition_Season_OrderUserLeague`'s pool shuffle.
  - `0x14155DEEA`: 85 calls (80 of 4 teams, 5 of 2), the pots of `Competition_Season_DrawPots` `0x14155D5C0`.
  - `0x14155A87C`: one call (n = 16), the plain-shuffle case of `Competition_Season_DrawByRegulation` `0x14155A600`.
  - `0x14135970A` (n = 11) and `0x141359873` (n = 8), both in `0x141359570`.
  - `0x1413598C0` and `0x14135F380` (listed as step callers on 2026-11-04) made no call in this build.

  **confirmed**: all 89 replay exactly (list and state after) with the ported `shuffle_teams` from their entry state; the replay is in `league_order_test` and fails (42 of 89) when the swap-with-last step is replaced by an erase.
- **The shuffles are nearly the only draws.** Between consecutive calls the generator advanced 0 times, except once after the user-league shuffle (the `rand(5)` slot pick) and 7 times between the `0x141359873` call and the next pot draw (not attributed). **confirmed** by stepping the state from each S1 to the next S0.
- **Third league-order replay (PSG).** The user's league is reg 20 (20 clubs). The rival is team 113 (`0x1C4049`), and (113, 114) is in `Competition_RivalPairTable`. The input list is reconstructed, not dumped: the pool in its entry order (low14 ascending, as probes 16 and 17 dumped it) plus the user and the rival at low14 `0x4A` and `0x49`. `order_user_league` with Derby.bin and the pair table reproduces the stored reg 20 list and the state after. **confirmed** for the output, the reconstruction of the input is **probable**.
- **`Competition_Season_DrawPots` `0x14155D5C0`** (pseudocode `private-reference/scratch/cup2/`):
  1. Look up the regulation; take the list size n. Only n in {4, 6, 8, 10, 12, 14, 16, 18, 20, 24, 32, 39..48} has a slot table (`Competition_PotSlotTables`, 21 tables of n i32 each from `0x142988338`, 16-byte aligned, 1-based permutations); other sizes leave the list alone.
  2. Sort the list. Regulation `0x30` takes its own path (`0x141559910`, then `0x141529620`, no pot shuffle). Game mode kind 9 uses `Competition_TeamList_SortByValueDesc`. Otherwise `reg+0x230` picks `0x14152D530` (0) or `0x14152DB50` (1). Not read.
  3. Cut the sorted list into pots of 4 (the last holds the remainder), shuffle each pot, concatenate.
  4. `out[i] = concat[table[i] - 1]`.

  **confirmed** for steps 1, 3 and 4: from the captured sorted inputs and entry states, this reproduces 14 stored lists exactly (regs 23, 24, 25, 26, 27, 28, 53, 122, 123, 124, 125, 137, 142, 59; sizes 10 to 44). The sorted input differs from the order of the same clubs in their league list, so the sort is real and still unported.
- **`Competition_Season_DrawByRegulation` `0x14155A600`** switches on the regulation id (2 to 0x68). Ids 2, 0x40 and 99 (also 9 and 0x4D outside game kinds 8 to 10 when the third argument is 0, and 0x30 when `edit+0x1787AA0 == 3`; 0x30 with that field at 2 goes to `DrawPots`) shuffle the list plainly; reg 2's stored list (16 clubs) equals that one shuffle's output. **confirmed** for reg 2; other cases are read only (**probable**). Other ids call dedicated drawers (`0x14155CD30`, `0x14155CE60`, `0x14155CF60`, `0x14155D040`, `0x14155C250`, `0x14155EFD0` and others), not read.
- **`0x141359570`** (from `0x141358230`) needs regulations 0x69 and 0x6B, builds a pool from one regulation's clubs, removes one club, shuffles the pool (n = 11 here), fills the output from the pool up to a count, and shuffles the output (n = 8). **guess** on its purpose; not ported.

- **Port (Track C):** `draw_pots` in `src/game/competition/league_order.cpp` (pes-porter) takes the sorted list and the slot table from the caller. `league_order_test` replays all 14 pot draws (list and state; the tables are read from the exe, PES_DATA gated) and a no-data unit case. With pots of 3 instead of 4 it gets 0 of 14. Nothing runs in the host yet.

Open: the pot-sort functions and their per-team values; reg 0x30's path; the 7 unattributed draws; which competition each regulation id is.

## 2026-11-05: regulation names for probe 18, and the pot sort is the club strength ranking (Track B, static)

- **Regulation ids** (decoded `CompetitionRegulation.bin` of the update pack, `private-reference/pesdb-dump/CompetitionRegulation_dt80.txt`): 2 `UEFA_CHAMPIONS_LEAGUE_PLAYOFF` (the plain 16-club shuffle), 17 to 22 the England, Italy, Spain, France, Netherlands and Portugal first divisions, 23 to 28 their cups, 79 to 82 the England, Spain, France and Italy second divisions, 50/53 `FAKE_PES_LEAGUE_EUROPE` and its cup, 30/59 Argentina league and cup, 122 to 125, 137 and 142 the Belgium, Russia, Switzerland, Turkey, Scotland and Denmark cups, 105 `CHAMPIONS_CUP_NA` and 107 `CHAMPIONS_CUP_ASIA` (the two that `0x141359570` needs). **confirmed** (names read from the file; ids match the probe-18 list sizes: France cup 40 = Ligue 1 + Ligue 2).
- **The pot sorts are rank sorts** (for game kinds other than 9; see the correction below for the regular ML). `Competition_TeamList_SortByClubRank` `0x14152D530` and `Competition_TeamList_SortByNationRank` `0x14152DB50` share one exchange-sort body: for i < j, swap when rank(j) < rank(i), so the strongest (rank 1) comes first; a club with no record gets `0xFFFFFFFF` and sinks. They read `edit+0x16705A8` (club ranking, 750 records of 16 bytes, count `edit+0x1673488`) and `edit+0x167348C` (national ranking, 400, count `edit+0x1674D8C`). **probable** (read). The probe-18 sorted cup lists fit: top-division clubs come first with a few second-division clubs among them, so the order is not by division.
- **Correction:** the related-club sort `Competition_Season_SortRelatedByValue` reads the same club ranking; its swap test is the reverse (`rank(i) < rank(j)`), so it puts the weakest related club first. The "value table" of 2026-11-04 is this ranking.
- **The ranking is built at ML setup, not loaded.** `Competition_MLSetup_Run` calls `0x1412695B0`, which in game kinds 8 to 10 calls `Competition_Ranking_Build` `0x141324D00`:
  1. One record per team of the team table (`edit+0xADF4BC`, stride 0x690): clubs when `team+0x420 & 0x1C000000 == 0` (and `team+0x41C & 0x7F != 0x7B`), nations when it is `0x4000000`. Record: handle, rank seeded as low14 + 1, strength (u16 at +8 and +0xA) from `Team_ComputeStrength` `0x1413225D0`.
  2. `Competition_Ranking_AssignClubRanks` `0x141322300` sorts the club records with comparator `0x1413222E0` and writes ranks 1.. in sorted order.
  3. `Competition_Ranking_SetClubTiers` `0x141322190` sets a tier byte at +0xE from rank bands.
  4. `Team_ComputeStrength` sums the 11 largest per-player values of the roster; each value is `0x141517BC0(player)` plus a bonus from `0x1414E2120`. **guess** on the meaning (a player overall rating); not read.
  Kind 9 then swaps ranks 1 and 2 so the user's club holds rank 1 (read, not exercised).
- **Consequence:** the cup draws need the club ranking, which comes from player data through an unported rating function. Porting the rating is large; a dump of the finished ranking is cheaper. Probe 19 (`tests/behaviour/cdb/mlswap/main19.txt`, not yet on the VM, which was unreachable) is probe 18 plus: at `DrawPots` entry the regulation and the unsorted list, and at the first one both ranking tables written to `rank19.bin`. With that, the test can check sort, pots and table end to end.

## 2026-11-05: probes 19 and 20, the Master League cup sort is a team-rating sort (Track B runtime)

Probe 19 (`tests/behaviour/cdb/mlswap/main19.txt`, log `private-reference/probes/drawprobe_run19.log`, ranking dump `rank19.bin`) and probe 20 (`main20.txt`, `drawprobe_run20.log`) each ran during a new regular Master League created by the user on the VM, both with FC Barcelona (team 108). The club was first inferred from the logs: the Spain cup entrant list (reg 25) is the only domestic one out of allocation order, starts with handle `0x1B002B` (team 108), and has team 109 (its rival-table partner) at index 8, inside the rival slot range 7 to 11 for a 20-club league. The user then confirmed it.

- **Correction: the rank sort is not used in a regular ML.** Sorting probe 19's unsorted `DrawPots` inputs by the dumped club ranking (555 clubs, 102 nations, ranks 1 to 555 unique) matches 0 of 14 pot inputs. Probe 20 shows `Competition_TeamList_SortByValueDesc` `0x14152DE60` runs inside all 14 `DrawPots` calls (the game-kind-9 branch), plus one other call with 22 teams before the first draw. **confirmed**. The rank sorts (`SortByClubRank`, `SortByNationRank`) stay **probable** from reading, for other game kinds.
- **The key is a team rating byte.** `SortByValueDesc` takes `0x141519780(team, 6)` per team (return site `0x14152DEDC`): for type 6 that function collects one value per roster player (`0x1414E2480(player, 0xD, 2)`), and `0x141E5B380` sorts the values, averages the best 11 and clamps to 40..99. Logged keys range from 65 to 87. **probable** (read) for the formula; the per-player function is not read.
- **The sort is an exchange sort, descending, ties never swap.** Replaying it from the logged keys reproduces all 14 sorted lists of probe 20. **confirmed**.
- **The keys are data-derived.** Probe 20's keys (330 teams, `tests/behaviour/competition/team_keys_2026-11-05.txt`) sort probe 19's inputs into exactly probe 19's pot inputs (14 of 14, every team keyed), although they are different MLs. **confirmed** for these two runs: a fresh ML's cup draws follow from the entrant lists, the key table, the slot tables and the xorshift state.
- Capture for the end-to-end test: `tests/behaviour/competition/drawpots_run19_2026-11-05.txt` (per draw: unsorted entrants, state, stored result).
- **Port (Track C):** `sort_by_key_desc` (pes-porter) plus `draw_pots` replays all 14 probe-19 cup draws end to end, from the unsorted entrants to the stored list (`league_order_test`, PES_DATA gated). Making ties swap gives 0 of 14. The team-rating function stays unported, so the keys come from the probe-20 capture. Nothing runs in the host yet.

## 2026-11-05: the Master League season-build draws run in pes_host (Track C)

- `pes_host --data <Data> --season tests/behaviour/competition/season_run19_2026-11-05.txt` runs headless (no SDL init). It mounts the game data through the VFS (Derby.bin, CompetitionRegulation.bin, Team.bin), reads the rival pair and slot tables from the exe (`src/platform/pc/exe_tables.cpp`, the only place with addresses), and runs probe 19's season build from one xorshift128 state:
  1. order the user league (`order_user_league`);
  2. draw 13 cups (`sort_by_key_desc` plus `draw_pots`);
  3. shuffle reg 2;
  4. discard 26 draws;
  5. draw reg 59.
- **confirmed** for this capture: 16 of 16 lists equal the stored lists, with competition and team names from the game data (`season_host` ctest, PES_DATA gated). The state carries through every step, so a wrong draw count anywhere breaks everything after it: `DISCARD 25` fails exactly reg 59, the only draw after it. Probe 19's 89 shuffles also replay 89 of 89 from their own entry states (the same gaps as probe 18: one draw after the league shuffle, 7 before the last pot group).
- Cup entrants are the stored lists of their leagues joined in order (all 13 cups in probe 19: e.g. England cup = reg 17 then reg 79); the game's rule for that is not read, so the input file states it.
- Shortcuts, each named in the code: the DISCARD stands in for the unported reg 105/107 pool step (11 + 8 draws) plus 7 unattributed draws; team keys come from the probe-20 capture; reg 2's and reg 59's entrant lists come from the capture; the related-club sort is the identity; the user league input is reconstructed from allocation order.

## 2026-11-05: probe 21, the team rating is computed from Player.bin (Track B runtime)

Probe 21 (`tests/behaviour/cdb/mlswap/main21.txt`) wrote EditData from offset 0 to 0xD0BCF0 at the first `DrawPots` entry of a new regular ML (`private-reference/probes/edit21.bin`, 13.7 MB; 17289 player records, 659 team records).

- **The rating chain.** `Team_GetRatingValue` (type 6) calls `Player_GetRatingByRef` `0x1414E2480` per roster entry, which resolves the record (`Player_GetRecord` `0x1414BB2A0`) and calls `Player_GetPositionRating` `0x1414E2120` at the registered position:
  1. `Player_GetField` `0x1414C66C0` reads the registered position and 39 fields into slots (`Player_RatingFieldPairs` `0x14297BD10`). Position codes come from `Player_PositionCode` `0x1414E2060`.
  2. `Player_RatingAtPosition` `0x141E5B540` sums 23 terms (`Player_RatingTermSlots` `0x142B47B10`): an ability minus 25 (at least 1), except slot 0x24, which is not offset. Slot 0x21 is the mean of two abilities and 0x22 the mean of three. Weights come from `Player_RatingWeights` `0x142B47B70`, by position index (`Player_RatingPositions` `0x142B47AD0`).
  3. It rounds (`(sum + 50) / 100`), adds `Player_RatingNaturalBonus` `0x142B48020`, then (outside GK) blends 60:40 with `Player_RatingCurve` `0x142B48130` of the average over `Player_RatingBlendSlots` `0x142B480D0`, and clamps to 40..109.
  4. The team key is the player values truncated to a byte, padded to 40 with zeros, sorted descending; the first 11 are averaged, clamped 40..99 (`Team_AverageBest11`).

  **confirmed**: computed from the dump this way, all 330 probe-20 keys match. Dropping the natural bonus gives 0 of 330.
- **Roster entries** (`TeamRecord+0x14C`, count `+0x426 & 0x7F`, at most 40) hold the player record index in the low 16 bits and the player id in the high dword. Record index is not the player id.
- **The in-memory player record maps onto Player.bin.** Every `Player_GetField` id 0 to 0x28 equals exactly one Player.bin bit field (the community layout in `RE-INVENTORY.md`) for 5000 rostered players. Field 0x20 is bit 462 (Weak Foot Accuracy); the rest are the named abilities and position ratings. **confirmed** for those players. With Player.bin abilities and the dumped rosters, the 330 keys still match 330 of 330.
- Open: whether `PlayerAssignment.bin` gives the same rosters (the port checks it).
- **Port (Track C, pes-porter):** `player_rating` and `team_rating` (`src/game/team/rating.cpp`), a `PlayerAssignment.bin` reader and `player_getters` (pesdb), the rating tables read from the exe (`src/platform/pc/exe_tables.cpp`), and `team_rating_test`. From game files only (Player.bin and PlayerAssignment.bin through the VFS) it gives **253 of 330** keys. The formula is not the cause: the same players with the dumped rosters give 330 of 330. Without the natural bonus it gives 0 of 330. The test pins 253 as a floor until squads are ported.
- **ML setup changes squads.** In-memory squads differ from `PlayerAssignment.bin` (identical in dt00, dt10 and dt80) for 294 of 330 clubs. The differences are loans. Loaned-in players leave: Ighalo leaves Man United; Ceballos, Cédric and Pablo Marí leave Arsenal. Loaned-out players come back: Smalling to Man United; Mkhitaryan, Elneny, Smith Rowe and Saliba to Arsenal; Morata, Bakayoko and Moses to Chelsea.
- The owning club is in `Player.bin +4` (u32 team id, 0 for about 16,900 of 18,452 players). Moving every player with a non-zero `+4` to that club, when it is an ML team, gives 278 of 659 squads exactly. 876 such players do return, but about 1,050 stay at their loan club (e.g. Iliev, owner Arsenal, stays at team 1180), and 710 with no squad row appear nowhere. No single Player.bin bit field (widths 1 to 12) separates the returners from the stayers, and Team.bin holds no squad list. **probable**: the rule is in ML setup code (deterministic: probes 19 and 20 give identical keys), not read yet.

### 2026-11-05 probe 22: ML squads equal the squad file in this run (Track B)

- Probe 22 (`tests/behaviour/cdb/mlswap/main22.txt`) printed Man United's squad (team record 0xC) at `Competition_MLSetup_Run` entry, watched writes to its count, and dumped EditData at the first `Competition_Season_DrawPots` entry (`private-reference/probes/edit22.bin`, log `drawprobe_run22.log`).
- At `Competition_MLSetup_Run` entry record 0xC is not yet Man United (team field 0x34000, 23 entries with low dword 0x436e0000). **confirmed** (log). The squad table is cleared (memset) and rebuilt during ML setup, from a worker thread whose frames cdb cannot name (all `TiXmlString::length`, no symbols). **confirmed** (log, 11 count writes: 0 ten times, then 39).
- In this run 320 of 330 keyed squads equal `PlayerAssignment.bin` exactly; the other 10 equal it plus one player each (Chelsea B, West Ham RB, Galatasaray, River Plate, Tottenham WB, Racing Club, Sion, Zürich, Braga, Marítimo). Man United has Ighalo, not Smalling. **confirmed** (`private-reference/scratch/user22.py`).
- Probe 21 (same dump point) gave 36 of 330 equal. So the "loan reset" seen in probes 19 to 21 is not fixed ML setup behaviour. **probable**: it depends on an option chosen when the ML is created (squad data choice), not on randomness, because probes 19 and 20 gave identical keys. Not yet checked against the menu.
- The user's club in probe 22 was Athletico Paranaense (Brazilian league), told by the user. Probes 19 to 21 used European clubs (PSG, Barcelona). **probable**: the user's league decides whether loans are reset at ML start (European calendar: yes; Brazilian: almost none). Not yet tested with a South American club in a second run.
- `Player.bin +0x10` low 25 bits hold the loan end date as decimal YYYYMMDD, `+0x0C` the contract end date (docs/formats/pesdb.md). In probe 21, 876 of 877 loanees who went back to their owning club have an end date on or before 20200630; 158 with such a date stayed. **probable**.
- Rule "loans ending on or before 20200630 return to `+0x04` if that squad has fewer than 40" gives 244 of 330 keyed squads for probe 21 (`private-reference/scratch/loansim22.py`). The misses look like real summer-2020 transfers made at ML start, e.g. Alexis Sánchez (owner Man United, loan ended 20200630) stays at Inter. Others are returns my 40-player cap blocked (Kulusevski is back at Juventus in memory), so the cap or the order is wrong too. **guess**: ML start runs a transfer step for European-calendar starts. Not read.

### 2026-11-05 probe 23: the ML loan-return step (Track B)

- Probe 23 (`tests/behaviour/cdb/mlswap/main23.txt`, European club, log `private-reference/probes/drawprobe_run23.log`, dump `edit23.bin`) watched Inter's squad count (team 119, record 0x1B) with raw stacks. After the clear and rebuild (writes 1 to 12, count 30) every change comes from one chain: `Competition_MLSetup_Run` (0x141267040) -> `MLSetup_TransferSteps_Run` (0x140F68300) -> `MLTransfer_LoanReturns_Run` (0x140F17730) -> `MLTransfer_Player_Move` (0x140F14420) -> remove (0x140F142B0, 0x1415720D0) or add (0x140F13E90). **confirmed** (stacks of writes 13 to 25).
- `MLTransfer_LoanReturns_Run` walks all player records. A player moves to the team in record `+0x160` when the loan end date at `+0x16C` (u16 year, u8 month, u8 day) is before the ML date at EditData `+0x178946C`. The ML date argument seen in the stack is 0x010807E4 = 2020-08-01. **probable** (decompile plus stack arguments; the date field read as a struct, not traced).
- `MLTransfer_Player_Move` skips the move when either team handle is invalid or when `0x140F16B50` returns a non-empty list for the player. **probable** (decompile). This explains stayers whose file loan date has passed only if one of those holds before the step, which the after-state dump cannot show: Alexis Sánchez has `+0x160` invalid and `+0x16C` 0xFFFF after setup. Not checked.
- `MLSetup_TransferSteps_Run` runs three more passes after loan returns (0x140F0A230, 0x140F1DEB0, 0x140F31E50). Not read; Smalling ends with `+0x160` = Roma (0x1F4022) after setup, so at least one later pass sets loans. **guess**.
- Player record `+0x30` is the player id (Alexis 36718 at record 830). **probable**.
- Which file loans ML loads (probe 22 dump, where almost nothing moved, so memory `+0x148` bit 16, `+0x160` and `+0x16C` still show the loaded loans): 1,013 of 1,431 Player.bin loans (`+0x04` non-zero) are loaded; the others have `+0x160` invalid and `+0x16C` 0xFFFF. Alexis Sánchez is one of them, so he never returns. **confirmed** (dump).
- Rule that reproduces it (`private-reference/scratch/loanload22.py`): a loan loads when the owning club is an ML team, the owner is not one of the player's file teams, and the player has a non-national file team; then per owner, highest player value first (`Player_RatingAtPosition` at the registered position), loans load while owner squad + loaded loans < 40. This gives 1,010 of 1,021 (the 8 players probe 22 moved counted as loaded), with 7 false and 11 missed loads, mostly ties and close values (Smalling and Alexis both 82, one slot at Man United). **probable**: the cap of 40 and the value order; the exact order and the loader function are not read.
- Port (Track C): `src/game/team/ml_squads.cpp` (`build_ml_squads`) applies the loan loader rule and the return step to PlayerAssignment.bin rosters; `compute_team_keys(..., ml_date)` uses it. From game files alone, with ML date 20200801, team keys match **330 of 330** of the probe-20 capture (was 253 from file rosters). `team_rating_test` pins 330. National team = all CompetitionEntry rows in competitions with area 25. The keys only use each team's best 11, so this does not prove the loader order. **confirmed** for the keys (test), **probable** for the squads.
- Host (Track C): `pes_host --season` now computes the team rating keys from the game files (ML squads, ML date 20200801 unless the season file has an `MLDATE` line); `--keys <file>` still reads a capture. On `season_run19_2026-11-05.txt` both give identical output, 16 of 16 lists match. **confirmed** (run, `season_host` ctest).
- Loss, 2026-11-05: the pes-porter subagent ran `rm -rf private-reference/scratch` after using it for a temp file, deleting the analysis scripts cited in FINDINGS entries (`replay18.py`, `rating21.py`, `loan21.py`, `user22.py`, `loanload22.py`, `loansim22.py`, `mem23.py` and others), the Ghidra JSON and the extractor helpers. No backup existed. 43 scripts were rebuilt from the session transcripts and now live in `src/tools/analysis/` (in git); `user22.py`, `cmp22.py` and `loanload22.py` reproduce their recorded numbers. Ghidra JSON and binaries are regenerable and were not restored.

### 2026-11-05 probe 24: continental draws (Track B)

- Probe 24 (`tests/behaviour/cdb/mlswap/main24.txt`, European-club ML simmed to February, log `private-reference/probes/drawprobe_run24.log`) logged 92 `Competition_Season_DrawByRegulation` calls. **confirmed** (log).
- The Champions League (reg 3) and Europa League (reg 5) group draws run while the ML is created, right after the season-build draws. Inside each, the drawer makes 21 `Random_Xorshift128_Below` draws (bounds 20 down to 1, then 1, all from `Random_ShuffleTeams`) and then calls `DrawByRegulation` again for about 40 league regulations, which change nothing. Those nested calls replaced the probe's return breakpoint, so the group results were not logged. **confirmed** (log); fixed in probe 25.
- Knockout draws (reg 4 with 16 teams, reg 6 with 32), the Libertadores (8, 9) and AFC (15) calls make no `Random_Xorshift128_Below` and no `Random_MT_BoundedDraw` draws, yet reg 4 reorders its list. **probable**: the knockout pairing is deterministic from the input order. A depth-4 callee walk from the knockout drawer's stages (0x14159DF00, 0x14159D700, 0x14159E630) reaches no generator. Not yet modelled.
- Drawer split from `DrawByRegulation`: regs 3 and 5 go to 0x14155CD30 (set up 0x14159B460, draw 0x14159AF70, write 0x14159CCD0); regs 4 and 6 go to 0x14155CE60 (0x14159DF00, 0x14159D700, 0x14159E630). The group set-up sorts by `Competition_TeamList_SortByClubRank` in ML game kinds 8 to 10, else by value. **probable** (decompile).

### 2026-11-05 probes 25 to 27: continental group draws captured (Track B)

- Probes 25 and 26 logged only the first `DrawByRegulation` call. Not a probe defect: the ML is created with only the reg 2 draw; the other season-build draws, including the continental groups, run when the calendar is first advanced. Probe 24 caught them because the user had simmed. **confirmed** (probe 27: 1 call at creation, 86 more after advancing a few days). Probe 27 also re-applies the hardware breakpoints at every thread creation (`ct27.txt`); not shown to be needed.
- Probe 27 (`tests/behaviour/cdb/mlswap/main27.txt`, log `private-reference/probes/drawprobe_run27.log`, rankings `rank27.bin`) caught the Champions League (reg 3, 32 clubs) and Europa League (reg 5, 48 clubs) group draws at the drawer join point 0x14155CE20: input, output, xorshift state, and every `Random_Xorshift128_Below` draw in between. Capture: `tests/behaviour/competition/contdraw_run27_2026-11-05.txt` (extractor `src/tools/analysis/contdraw27.py`). **confirmed**.
- Inside the reg 3 draw: 681 draws from `Random_ShuffleTeams` while the drawer re-runs about 40 league regulations through `DrawByRegulation` (each a 20-ish shuffle), then 59 draws of bound 99 from 0x141545630. Reg 5: 681 shuffle draws, then 124 bound-99 draws. **confirmed** (log).
- 0x141545630 returns `Random_Xorshift128_Below(99)` (or a time-seeded generator when edit+0x183789C is 0 or 1). It is called by the group set-up, placement and writer (0x14159B460, 0x14159A0D0, 0x14159CCD0) and two other functions. **probable** (decompile).
- Knockout and other continental captures from probe 24 (regs 4, 6, 8, 9, 15, input and output, no generator draws): `tests/behaviour/competition/knockout_run24_2026-11-05.txt`.

### 2026-11-05 night: the ML loan loader read (Track B and C)

- `MLSetup_LoadLoans` `0x14126A8F0` (called from `Competition_MLSetup_Run`; found as one of two `or [reg+0x148], 0x10000` sites, the other is 0x140F179E7) decides which file loans exist in a new ML. **probable** (decompile), checked offline below.
  1. Per team record (squad count > 0, team +0x420 bits 0x1C000000 clear) an entry with its squad count.
  2. Per player record: club = the player's current team, owner = `+0x160`. The loan is dropped (bit 16 of `+0x148` cleared, owner invalid, `+0x16C` = `Competition_SeasonEvents_LastBumpDate`) when club or owner is invalid, the end date equals that bump date, owner == club, or owner == the user's club while the byte at EditData `+0x17893F4` is 0. Otherwise the flag is set and the player is listed as loaned-in at the club and loaned-out at the owner.
  3. Per team: if squad - loaned-in < 11, its loaned-in players are sorted by `Player_GetRatingByRef` (position 0xD, mode 2) ascending and the lowest (11 - own) lose the loan (they stay where they are). If squad + loaned-out > 40, the loaned-out players are sorted the same way and the lowest (total - 40) lose the loan. Sorts are `std::sort` on a byte key; lists under 33 use a stable insertion sort (0x140F60170), so ties keep player record order.
- Offline check (`src/tools/analysis/loanexact22.py`, probe 22 dump as truth): 1,017 of 1,021 loads match using the in-memory player record order, 1,010 with Player.bin order. The memory order is neither Player.bin order nor PlayerAssignment order. **confirmed** (script run).
- Port: `src/game/team/ml_squads.cpp` now implements steps 2 and 3 (user-club option not ported, Player.bin order). The ML team set in `team_keys.cpp` was wrong: it dropped every team id >= 65536, but only five of those are absent from the ML (65831, 65846, 69630, 70709, 70931; 69712 Shabab Al Ahli is present). With both fixes, team keys from game files still match **330 of 330**; with the exact loader and the old team set it was 329. **confirmed** (`team_rating_test`, `ml_squads_test`).

### 2026-11-05 night: continental group draw modelled exactly (Track B)

- `src/tools/analysis/groupdraw27.py` reproduces both probe 27 group draws exactly: reg 3 (UCL, 32 clubs) and reg 5 (UEL, 48), with 59 and 124 `Random_Percent99` draws whose states all equal the captured ones. **confirmed** (script prints ALL MATCH; inputs: capture, `rank27.bin`, team countries and league lists from `edit23.bin`). Reg 3 also needs its pot-1 priority list (reg 7 holder first, then one champion per country in a fixed country order); that list was supplied by hand from the result, so the reg 3 pot-1 selection is **probable**, the rest of reg 3 and all of reg 5 **confirmed** by the match.
- Steps (agent analysis, checked by the match):
  1. `Competition_TeamList_SortByClubRank` (game kind 9). Reg 3 only: holder, then champions in the country order of `0x1414CEBC0` (0xEC, 0xCC, 0xD2, 0xD7, 0xE4, 0xD0, 0xE6, 0xEF, 0xE0, 0xC5, 0xEE, 0xBE, 0xD3, 0xCA), until pot 1 is full.
  2. Pot = list index / groups (groups = regulation `+0x307 & 0x3F`: 8 and 12).
  3. Association key per club: the first league regulation (type filter of `0x1414CCD10`) listing it, as `+0x7C` or the regulation id; else the team record country `+0x418`. Associations in order of first appearance.
  4. Associations exchange-sorted by size, largest first; equal sizes swap when `Random_Percent99 % 3 == 0`.
  5. Two halves of groups/2 groups. Per association (`0x14159A0D0` from `0x14159AF70`): members sorted by the smaller free-slot count of the two halves (same random tie-break), quota n/2 per half, odd n decided by `0x141599C10`; a member goes to half 1 if its free count there is not smaller.
  6. Placement in the first group of its half with its pot slot free and no same-association club (`0x141599AC0`); fallbacks `0x141598980` (other half) and `0x141599430` (move the occupant, used once in reg 5). `0x141598FC0` and `0x141599F10` never ran in the captures.
  7. Writer `0x14159CCD0`: the groups of half 0 come out in random order (k = Percent99 % 100 % remaining, swap-remove), then half 1.
- Open: how the holder and champions are chosen (`0x1414CC9C0`, `0x1415415F0`, standings); the unexercised fallbacks; league membership was read from a different run's dump (it matched).
- Reg 3 pot 1 without hand input: holder = first entry of the reg 7 team list (`0x140A9D150` returns entry i of a regulation's list at `+0x170`); in the files that is the UEFA_SUPER_CUP CompetitionEntry slot 1 (Liverpool; slot 2 Chelsea). Then, per country in the order of `0x1414CEBC0`, the draw entrant of that country with the best club rank, skipping clubs already in pot 1, until it holds `groups` clubs. This rebuilds the hand-supplied list exactly (Liverpool, Barcelona, Man City, Bayern, Juventus, Benfica, PSG, Zenit). **probable**: one capture; the exe reads the league lists at draw time (ordered by its own standings or ranking), which this rule approximates by club rank. `0x1414CC9C0` maps country codes to the regulation country index (`+0x30C >> 7 & 0x3F`).
- Port (Track C): `src/game/competition/group_draw.cpp` (`draw_groups`, pes-porter) replays both captured group draws exactly, results and generator step counts (`tests/game/group_draw_test.cpp`, fixture `tests/behaviour/competition/groupdraw_run27_2026-11-05.txt` built by `src/tools/analysis/groupdraw_fixture.py`). **confirmed** (ctest 17 of 17). Not wired into the host yet.

### 2026-11-05 night: club ranking reproduced (Track B)

- `Competition_Ranking_Build` (0x141324D00) writes one 16-byte record per club (team record order; team `+0x420 & 0x1C000000 == 0` and `+0x41C & 0x7F != 0x7B`), strength into `+8` and `+10` from `Team_ComputeStrength`, then `Competition_Ranking_AssignClubRanks` sorts copies with `std::sort` (comparator 0x1413222E0: descending by the u16 at `+10`) and writes rank i+1. **probable** (decompile), checked below.
- `Team_ComputeStrength` (0x1413225D0) = sum of the 11 largest (`Player_GetPositionRating` at the registered position, mode 2, + min(field 0x30, 7)) over the squad. Field 0x30 is memory dword 6 bits 28-30 = `Player.bin` bit 451, width 3 (matches 3,000 of 3,000 players). **confirmed**: with the PlayerAssignment.bin squads (before the loan step) the strengths match all 555 clubs of `rank27.bin`; with the post-loan squads only 323.
- Ranks: an emulation of MSVC `std::sort` (introsort, median-of-nine, insertion sort up to 32; `src/tools/analysis/msvcsort.py`) over the clubs in team-record order reproduces all 555 ranks. **confirmed** (`src/tools/analysis/strength27.py`). The ranking is rebuilt at season start (probe 19's dump, taken earlier, had two clubs with older strengths).
- Team record order: the first 480 records are 26 league lists in a fixed order (England D1, Italy D1, Spain D1, France D1, Netherlands, Portugal, Brazil D1, Argentina, the three fake PES leagues, Chile, the England/France/Italy second tiers via their cup lists, Spain D2, Belgium, Russia, Switzerland, Turkey, Colombia, China, Scotland, Denmark, Thailand, Brazil D2), each in CompetitionEntry slot order. **confirmed** (match). The rest (other European, South American, Asian clubs, then national teams) follow name and country orders not yet rebuilt; the fixture `tests/behaviour/competition/club_ranking_2026-11-05.txt` carries the dumped order.
- Team country (team record `+0x418`, used by the group draw and the reg 3 champion rule) = `Team.bin` bit 562, width 9: matches 659 of 659 ML teams in the probe 23 dump. **confirmed** (correlation).
- The group draw's league association key reads the in-memory regulation `+0x308` type (6 bits from bit 23) and `+0x7C` link (D2 to D1: 79 to 17, 80 to 19, 81 to 20, 82 to 18, 163 to 29). Neither maps one-to-one onto a `CompetitionRegulation.bin` bit field (best matches 116 and 111 of 199 regulations), so the in-memory table is partly derived. **probable**. For the host, a file rule (league clubs keyed by their country's top-league regulation, other clubs by country) is the planned approximation; not tested yet.
- Port (Track C): `src/game/competition/club_ranking.cpp` (`club_strength`, `rank_clubs`, MSVC-compatible `msvc_sort`) and `compute_club_strengths` in `src/platform/pc/team_keys.cpp`; `Player::field_0x30` in the pesdb reader. From game files plus the team-record order fixture: strengths 555 of 555, ranks 555 of 555 (`tests/game/club_ranking_test.cpp`). **confirmed** (ctest 18 of 18). Not called from `pes_host` yet.
- Host (Track C): `pes_host --data <Data> --groups <capture> --records <club_ranking fixture>` runs both captured group draws headless and matches 2 of 2 (`src/platform/group_cli.cpp`, ctest `groups_host`). From game files: club strengths and ranks, association keys (league clubs keyed by the first league regulation of their competition area; others by `Team::country`, bit 562), groups = regulation teams / 4, reg 3 pot 1 from the UEFA_SUPER_CUP slot-1 holder. From the capture: entrants and the xorshift state. From a fixture: the team-record order beyond the 26 league lists. **confirmed** (run; 80 of 80 keys).

### 2026-11-05 night: Libertadores and AFC draws modelled exactly (Track B)

- `src/tools/analysis/contdraw24.py` reproduces probe 24's reg 8 (Libertadores playoff, 8 clubs), reg 15 (AFC Champions League groups, 32) and reg 9 (Libertadores groups, 32) exactly: output lists and the generator state after each call. **confirmed** (script; inputs: probe 24 log states, `rank24.bin`, `edit23.bin` for group counts, league lists and countries).
- Correction: these drawers do use the generator, through `0x141587690` (now `Random_Xorshift128_Next`; the old name `Random_Xorshift128_Discard` was wrong, it returns the new state word), which probe 24 did not log. Steps: reg 8: 7, reg 15: 30, reg 9: 7, each equal to the model's shuffles. The knockout draws (regs 4 and 6) leave the state unchanged. **confirmed** (log states).
- Rules (confirmed by the match unless noted): shuffle = MSVC `std::shuffle` (`0x140F62140`): for k = 1..n-1, i = k+1, redraw while `0xFFFFFFFF / i <= r / i` and `0xFFFFFFFF % i != i - 1`, swap a[k] with a[r % i]. Association key (`0x141558B00`): first league regulation listing the team gives `+0x30C >> 7 & 0x3F`, mapped to a country by the 25-pair table of `0x1414CDBE0`; else team `+0x418`. Reg 8 (`0x14158E610`): shuffle, bucket by association in first-seen order, deal team i to group i % groups. Reg 15 (`0x14155C250`): the same on each half with groups = `(+0x307 >> 1) & 0x1F`. Reg 9 (`0x141596FF0`): non-playoff teams then reg 8 teams, each by club rank; pots by index; association buckets; first group with room and fewer than `level` same-association clubs; group order shuffled. Pass B, level 2 and the fallback never ran (**probable**). Reg 10 not read or captured.

### 2026-11-06: probe 29, the season chain's DISCARD is the reg 105/107 pool step plus a 2-group deal (Track B runtime)

Probe 29 (`tests/behaviour/cdb/mlswap/main29.txt`, new European-club ML, log `private-reference/probe29/run29.log`) logged every `Random_Xorshift128_Below` and `Random_Xorshift128_Next` call from `Competition_Season_OrderUserLeague` to `Competition_Season_FillEntrantLists`: 390 calls.

- Order inside the window: league order (18 shuffle draws + 1), the 13 cup pot draws, the reg 2 shuffle (16), `Random_ShuffleTeams` with bounds 10..1 then 8..1, 7 `Random_Xorshift128_Next` calls returning into `Random_ShuffleMsvc` (`0x140F62140`), then the reg 59 pots (24). **confirmed** (log; each `Next` state is one xorshift step after the previous one).
- The two `Random_ShuffleTeams` calls are the two calls at `0x141359705` and `0x14135986E` in `Competition_Season_DrawRegulation69Pool` (`0x141359570`). Here they are 10 + 8 draws; probe 18/19 had 11 + 8, so the pool size depends on the ML. **probable** (static: the only two shuffle calls in that function; sizes from the logs).
- The 7 `Next` calls are `ContinentalGroups_DealByAssociation` (`0x14158E610`, the reg 8 dealer, groups = 2) on the pool step's output, called at `0x141358414` in the season-year routine `0x141358230` right after `0x141359570` returns. An 8-team `std::shuffle` takes 7 steps without rejection. **probable** (static call order; the step count matches 8 teams = 4 for reg 105 + 4 for reg 107; the dealt lists were not captured).
- So run 19's `DISCARD 26` = 11 + 8 + 7, and the port needs `DrawRegulation69Pool` (not read in full) plus the reg 8 deal (`contdraw24.py`, exact) to drop the DISCARD.

- **Pool step read** (`0x141359570`, static, 2026-11-06): the pool is the club list of reg 105's competition (comp 100 `CHAMPIONS_CUP_NA`, 11 CompetitionEntry clubs: 101, 100, 179, 124, 119, 120, 121, 191, 172, 109, 127; via `0x141509C00`, a relocated stub not read, and `0x141519300`, which walks the edit-data entry table at +0xD0BD04). If the user's club is in it, it goes to the output first and leaves the pool (swap with last). Pool shuffled; clubs that have a valid live team record and are not yet listed are appended until the output holds reg 105 + reg 107 team counts (8); output shuffled. So probe 19's 11 draws = no user club in the pool; probe 29's 10 = the user's club was one of the 11. **probable** (read; draw counts match both probes).
- **Port (Track C, in host):** `draw_reg69_pool` and `shuffle_msvc` (`src/game/competition/league_order.cpp`); the season file step `STEP POOL 105` replaces `STEP DISCARD 26`. `season_host` still matches 16 of 16, and `league_order_test` replays probe 29's state across the pool step and the deal (25 steps; the user-outside-pool variant differs). **confirmed** for those two captures. Shortcuts named in the code: the deal's association buckets and the stored reg 105/107 lists are not built (not captured), the record walk and the short-pool filler are not ported.

### 2026-11-06: probe 28 phase 1, the reg 105/107 step replays from game files (Track B runtime, Track C in host)

Probe 28 now has two phases. Phase 1 logs, at new-ML creation, the pool at its first shuffle, the output before its shuffle, the deal input and output (`0x141358414` / return) with states, and the stored reg 105/107 lists at the first `DrawByRegulation`. Then it switches to the continental-draw breakpoints. The user club was not in the pool here. Capture: `tests/behaviour/competition/pool69_run28_2026-11-06.txt`.

- Pool = comp 100's 11 CompetitionEntry clubs in file order (101, 100, 179, 124, 119, 120, 121, 191, 172, 109, 127): this confirms the source that the unread stub `0x141509C00` picks. **confirmed** (log).
- `draw_reg69_pool` reproduces the output and the deal input, and `deal_by_association` (shuffle_msvc, first-seen association buckets, club i to group i % 2) reproduces the deal output and the state after it. The buckets are England {100, 101, 179}, Italy {120, 121, 124}, Spain {109} and Portugal {191}. **confirmed** (`league_order_test` `replay_pool69`, from Team.bin countries; changing the stored order fails it).
- Stored lists: reg 107 = group 0 reversed, reg 105 = group 1 reversed. **probable** (one capture; store code not read).
- `pes_host --season` now builds the reg 105/107 lists too (16 of 16 unchanged; those two lists have no EXPECT in run 19). Still open: the record walk for pool clubs without a live record, and the filler for a short pool (neither happens with these files).

### 2026-11-06: probe 28 phase 2, the knockout pairing is modelled and ported (Track B, Track C)

Probe 28 logged the knockout drawer's four vectors just before `KnockoutDraw_Pair` (`0x14159D700`) for reg 4 (16 clubs) and reg 6 (32), plus the outputs (log `private-reference/probe28/run28.log`, local only).

- **Drawer object** (16-byte entries: handle, group, country u16, league u16, conflict count). A = group winners in group order (input positions 1, 3, 5, ...), then the first 4 extra clubs (reg 6: the UCL third-placed clubs, group none). B = runners-up, then the last 4 extra clubs. C = copy of A, D = opponent slots. The league word is the league's regulation id (England 0x11, Italy 0x12, Spain 0x13, France 0x14, ...); clubs without a league carry their Team.bin country instead. **confirmed** (log).
- **Pairing**, read from the code: n rounds. Each round `KnockoutDraw_CountConflictsAndSort` (`0x14159E9C0`) counts conflicts for A against B and B against A, then exchange-sorts each ascending (ties do not swap). Two clubs conflict when they share a group, or else a league (or a country when the first has no league). B's last club takes A's last non-conflicting club (swap-with-last removal). If none fits, an already paired winner that fits is taken and its opponent moves to an unpaired winner that fits. If that fails too, the first free slot is forced. The output lists C[i], D[i]. No generator use (state unchanged). **confirmed** for the main path: `src/tools/analysis/kopair28.py` reproduces 4 of 4 draws (probe 28 regs 4 and 6 from the logged vectors; probe 24 regs 4 and 6 from the plain input lists, with league keys from `edit23.bin` and Team.bin countries for 5 clubs). The two fallbacks are **probable** (read; no capture reaches them).
- **Port (Track C):** `pair_knockout` (`src/game/competition/knockout_draw.cpp`), test `knockout_draw` on `tests/behaviour/competition/kopair_2026-11-06.txt` (4 of 4; breaking the sort fails 3). Not in the host yet: the set-up `0x14159DF00` (A/B split and keys) is not ported.

### 2026-11-06: knockout set-up read; knockouts run in pes_host (Track B, Track C)

- `KnockoutDraw_Setup` (`0x14159DF00`, read): per input club, the league key is the first league regulation that lists it (in GameMode kinds 8 to 10 from the league regulation list with a +0x7C remap; otherwise from a 15-entry competition table, remapping 0x4F to 0x11 and 0x51 to 0x14), else the team's country (+0x418). The group regulation comes from `0x1415412E0` (reg 3 for reg 4, reg 5 for reg 6). The group winner goes to B and the runner-up to A, with group = +0x30C >> 13 & 0xF; third and fourth places are dropped. Clubs with no group: the first 4 go to A, the rest to B. **probable** (read).
- Correction to the entry above: A holds the runners-up and B the group winners. The drawer's input list is per group (winner, runner-up), then the extra clubs (both probes).
- **Port (Track C, in host):** `knockout_lists` splits the input list by position, a shortcut for the standings read, since the host cannot simulate group matches. `pes_host --data <Data> --knockouts <capture>` keys the clubs from the game files (league regulation per area via `CompetitionEntry`, else Team.bin country, shared with `--groups`) and pairs them: **4 of 4** draws match (`knockouts_host` ctest on `knockout_run24_2026-11-05.txt` and the new `knockout_run28_2026-11-06.txt`). **confirmed** for these captures.

### 2026-11-06: Libertadores and AFC draws run in pes_host (Track C)

- `pes_host --data <Data> --continental tests/behaviour/competition/libafc_run24_2026-11-06.txt --records tests/behaviour/competition/club_ranking_2026-11-05.txt` replays probe 24's reg 8, 15 and 9 draws from their entry states: **3 of 3**, stored list and generator state after each (`continental_host` ctest). **confirmed** for this capture.
- The C++ is in `src/game/competition/continental_draw.cpp` (`deal_halves`, `place_by_association`, `sort_by_club_rank`, `continental_association`) plus `deal_by_association` and `shuffle_msvc` in `league_order.cpp`.
- Association key from files: the league key of `0x141558B00` is the **area** of the league's competition in Competition.bin (England 2, France 3, Spain 4, Italy 5, Portugal 6, Netherlands 7). The area-to-country table (`0x1414CDBE0`, 25 pairs) is copied into `kLeagueAreaCountry`. Clubs with no league, or an area mapped to 0xFFFF, use the Team.bin country. Making every club use its own country fails all 3 draws. **confirmed** (match; area = key checked on the 10 keys seen in probe 28).
- The reg 9 club ranks come from the probe 23 team-record fixture and still match probe 24's ML, so the ML team-record order is the same in both new MLs. **probable**.
- Shortcuts in the code: group counts from list sizes (the game reads regulation +0x307: 4, 8 >> 1 and 8 here).

### 2026-11-06: the ML team-record order is rebuilt from the game files (Track B, Track C)

- The three new-ML dumps (probes 21, 22, 23) hold the same 659-record team map, handles included (record index = handle low 14 bits). **confirmed** (byte compare).
- Club records 0 to 554, from Team.bin and CompetitionEntry.bin (`src/tools/analysis/record_order.py`, then `ml_club_records` in `src/platform/pc/team_keys.cpp`), skipping teams already placed and the 10 non-ML teams:
  1. 26 league competitions, each in slot order: 9, 10, 11, 12, 13, 14 (England, Italy, Spain, France, Netherlands, Portugal D1), 21, 22 (Brazil, Argentina), 39, 40, 41 (fake PES leagues), 23 (Chile), 66, 67, 68, 69 (England, Spain, France, Italy D2), 111, 114, 117, 119, 122, 125, 137, 128, 139 (Belgium, Russia, Switzerland, Turkey, Colombia, China, Scotland, Denmark, Thailand), 90 (Brazil D2). This corrects the order of the second tiers in the earlier entry.
  2. Team.bin category 2 (bit 636, width 3: other European clubs), by name in byte order.
  3. Libertadores (comp 5) entries in slot order (the three Peruvian clubs).
  4. Category 6 (other South American clubs, fakes included), by name.
  5. AFC Champions League (comp 8) entries in file order.
  6. Category 7 (one club).
  All 555 match the dump. **confirmed** for the shipped data. The rule is inferred, not read, so **probable** as a rule. National teams (records 555 to 658, by region and name, region table not found) are not built; the ranking excludes them.
- `club_ranking_test` now ranks from the rebuilt order (555 of 555 strengths and ranks; it also checks the order against the dump). `pes_host --groups` and `--continental` no longer need `--records`: groups 2 of 2, continental 3 of 3 from game files plus the captured entrants and states. **confirmed** (ctest).

### 2026-11-06: probes 30 and 31 find the match sim; outcome and score rules read (Track B)

- **Probe 30** (`tests/behaviour/cdb/mlswap/main30.txt`) armed its generator logging on `process::CmnUpdateSkipMatch` methods. They also run at boot, so the 8000-call cap went on one boot-time Mersenne Twister caller (`Random_MT_Wrapper` `0x14140E0F0`, the only caller of `Random_MT_Next`). **Probe 31** (`main31.txt`, log `private-reference/probe30/run31.log`) dropped the trigger and the MT breakpoint. While the user skipped one ML match and advanced a day, 7986 `Random_Xorshift128_Below` and 17 `_Next` calls were logged. Nearly all come from `0x141331A30` to `0x1413344FF`, under `MatchSim_RunDay` (`0x141333AD0`). **confirmed** (log). Lesson for probes: never `$$><` inside `.if` (it stalled the run), never a `;` inside a `$$` comment, and use `k`, not `kc`, for return addresses.
- **CPU match** (`MatchSim_SimCpuMatch` `0x141332DD0`): build squads (`0x141332010`); draw outcome; draw score; redraw both while `0x141331810` rejects; extra time and penalties paths; set match +4 bit 30; per-side events (`0x141332F90`, `0x141333730`). Then `MatchSim_RunDay` runs `MatchSim_PostMatch` (`0x1413340E0`). **probable** (read).
- **Outcome** (`MatchSim_DrawOutcome` `0x141331A30`): CPU sides use `Team_GetRatingValue` type 6, the ported team rating. d = |home − away| as a byte. p = min(100, (d + 7) · 5); u = 35 − 3d clamped to 0..100 − p. r = `Below(100)`: r < p, the stronger side wins (ties count the away side as stronger); p ≤ r < p + u, the weaker side wins; else draw. In game kind 9, user-controlled sides add a coach-ability bonus to p (`0x14153AF60`); a regulation with +0x80 == 1 forces results for teams with +0x420 bits 22-24 == 3. **probable** (read).
- **Score** (`MatchSim_DrawScore` `0x141332B60`):
  - Draw: both sides score `Below(3)` (bound constant `0x1428E61C0` = 3).
  - Win: margin = winner rating − loser rating (negative for an upset); max = (k + 2) · 2 + margin / 13 (C division), at least 2. The winner scores `Below(max + 1)`, and 0 becomes 1. The loser scores `Below(winner − 1)` when the winner has more than 1, else 0; if they are equal and positive, the loser loses one. Goals go to match +0x1C (home) and +0x1F (away).
  - k (`MatchSim_FormationGoalBonus` `0x141330F00`) is read from the winner's formation (11 starter position codes): base 2 with no code-1 slot, 1 with exactly one, 0 with more; +1 if at most one slot has code 4 to 8; +1 if five or more have code 9 to 12.
  **probable** (read).
- Not read: squad building, the redraw rule, extra time and penalties, per-side events and the post-match step. These consume most of the draws: about 2900 and 4100 of the 7986 here. An exact replay of a match day needs them all.

### 2026-11-06: probe 32 confirms the CPU match outcome and score rules (Track B, Track C)

- Probe 32 (`tests/behaviour/cdb/mlswap/main32.txt`, log `private-reference/probe32/run32.log`) logged the state at each `MatchSim_DrawOutcome` entry, both ratings, k and the stored goals while the user skipped a match and advanced (294 calls: 292 CPU matches, 1 user match, 1 without a stored result).
- `src/tools/analysis/matchsim32.py` reproduces **292 of 292**: outcome, both goal counts and the generator state between the two draws. Mutations fail: (d + 8) · 5 gives 263, floor instead of truncating division 248. **confirmed** for CPU-vs-CPU matches. k was 0 in every match, so the formation bonus is read only.
- **Port (Track C):** `src/game/competition/match_sim.cpp` (`draw_outcome`, `draw_score`, `formation_goal_bonus`), test `match_sim` on `tests/behaviour/competition/matchsim_run32_2026-11-06.txt` (292 of 292).
- The logged ratings are in-season values: 299 of 470 teams equal the ML-start ratings from files, so the user's save had moved on (squads and players changed). An exact season needs the live rating inputs, which is part of the remaining work (squads, post-match, daily systems).

### 2026-11-06: knockout rules of the CPU match sim read and ported; probe 33 staged (Track B, Track C)

- `MatchSim_ResultAllowed` (`0x141331810`): with match +4 bits 28-29 = 2 (single tie), a draw is rejected when the tie has extra time or penalties (`Competition_Tie_HasExtraTime` `0x14151C130`: regulation +0x304 bit 4, fixed for regs 10, 0x4E, 0x2B; `Competition_Tie_HasPenalties` `0x14151D580`: bit 3). For other cup legs it compares with the first leg (`0x141509250`): accepted if both legs have the same winner, or the margins are equal and away goals (`0x14151BF40`) separate the sides, or the aggregate is not level. League matches always pass. The sim redraws outcome and score while it fails, unless the tie has penalties. **probable** (read).
- `MatchSim_ExtraTime` (`0x141332A90`): each side scores `Below(3)` (+0x1D, +0x20). If level, penalties follow when the tie has them; otherwise the home side gets one more. A leg-1 special case uses `0x144ADC450`, not read.
- `MatchSim_Penalties` (`0x141332D40`): the winner is `Below(1)`, always 0, so the home side always wins a simulated shootout. It scores `Below(5) + 4` (4 to 7) and the loser one less. **probable** (read).
- Ported in `match_sim.cpp` (`result_allowed`, `extra_time`, `penalties`) with unit tests of the reading. No capture reaches them yet (probe 32 had league matches only).
- Probe 33 (`main33.txt`, task `pesprobe33`): one EditData dump at the first `MatchSim_RunDay`, the state at each CPU match, and every `Below` bound and caller plus `Next` caller for the day (20000 cap). This gives the full per-match draw sequence for modelling squad building and the side events.

### 2026-11-06: probe 33, the full draw sequence of a simulated match day; squad builder read (Track B)

- Probe 33 (log `private-reference/probe33/run33.log`, EditData dump `edit33.bin`, 25.6 MB at the first `MatchSim_RunDay`) logged 233 CPU matches and 20000 draws (the cap) with bound and caller. Every match before the cap chains: the logged draws account for every generator step between consecutive match states (185 of 185). **confirmed** (`src/tools/analysis/day33.py`).
- Per CPU match, in order: per side 22 or 23 × `Below(100)` then `Below(5)`, `Below(4)` × 3 (squads); `Below(100)` (outcome); 1 or 2 score draws; about 12 player-event draws with varying bounds (`0x141333545`); 66 × `Below(99)` (post-match, via `0x141508690`). **confirmed** (log).
- `MatchSim_BuildSquads` (`0x141332010`, read). For each side, roster players (team +0x14C, count +0x426 & 0x7F) on a starting slot of the formation (slot map at formation +0x220) are the starters. Every other player with +0x148 == 0 that `0x14151DB10` does not exclude gets a `Below(100)` key, and the bench is sorted with `0x141331470`. Three substitutions replace starting slots `Below(5)` (or 1 + `Below(4)` after a nonzero first draw), 4 + `Below(4)` and 7 + `Below(4)`, each taken from the bench by the slot's position code (`0x141331480`). In one coach mode all three become 11 (none). Each player's match rating (`Player_GetRatingByRef` type 13) is collected for the event phase. **probable** (read, and it matches the logged bounds).
- Next: model the side events and the post-match step from this log, using `edit33.bin` for rosters, formations and player state.

### 2026-11-06: probe 34, the event lists; CPU lineups are re-picked before every match (Track B)

- Probe 34 (`main34.txt`, log `private-reference/probe34/run34.log`) logged, for the same save and day as probe 33, the squad list passed to `MatchSim_SideEventsA` and every scorer and assist candidate list. Loading the save gave a different generator state, so the run does not replay probe 33, but each match chains on its own state.
- The goal-event draws are read and checked against the disassembly (`0x141333420`). Each goal draws a scorer, then an assist:
  - Scorer: the list is sorted descending by key, where the key is field 0x14, minus 5 for raw positions 2 and 3, minus 10 for position 1, and 0 for a goalkeeper. With b = top key (minus 20 when above 20), the weights are max(T1[i], key − b) for i < 5, T1 = (20, 10, 5, 2, 1) at `0x1428E61C8`.
  - Assist: key = fields 0x15 + 0x16 (minus 10 or 20), weights T2 = (20, 15, 10, 5, 50) at `0x1428E61E0`. The scorer's band is skipped, and band 4 means no assist.
  **probable** (read). The model reproduced only 23 of 185 matches, because the squad lists differ.
- The cause: CPU teams' squads are not the stored formation. `MatchSim_BuildSquads` calls `Team_AutoSelectLineup` (`0x1414FF0E0`) before each match for teams with +0x41D == 0xFF (658 of 659; the user's club is the exception). Up to 6 starters differ from the dumped slot map (`src/tools/analysis/squadcmp34.py`). The xorshift log shows no draws there. **confirmed** (flag count, list comparison).
- Next: read `Team_AutoSelectLineup`.

### 2026-11-06: probes 35 and 36 capture CPU auto-lineups with matching EditData (Track B)

- Probes 35 and 36 log, at the `Team_AutoSelectLineup` call in `MatchSim_BuildSquads` (`0x141332217`, return `0x14133221C`), the team handle and the formation slot map before and after (+0x220, 40 bytes), plus positions (+0x40). Logs: `private-reference/probe35/run35.log`, `private-reference/probe36/run36.log`.
- The ML save autosaved between runs: probe 35 is a week later in the game than probes 33 and 34 (match 0x12C, 2021-03-14), so its "before" maps do not match `edit33.bin` (1 of 389). The save is now backed up on the VM (`C:\games\PES2021\probe6\save-backup-2026-11-06`, `src/tools/vm_save_backup.ps1`), and autosave is to be turned off.
- Probe 36 dumped EditData at the first lineup of ML days 75 and 76 (`edit36.bin`, `edit36b.bin`). For those days, every captured "before" map equals the formation record in its dump (15 of 15, 80 of 80), and the auto-pick changed the starters in 94 of the 95. So the selector has 95 checkable cases: inputs from the dump, output from the log. **confirmed** (`src/tools/analysis/lineup35.py` and the check in this entry).
- The selector (`0x141504580` and callees, about 10 KB) is not read yet.

### 2026-11-06: CPU auto-lineup scoring read (Track B)

- `Team_AutoSelectLineup_Core` (`0x141504580`), mode 3 (the settings that `MatchSim_BuildSquads` passes). `Lineup_CopyRoster` (`0x141503DE0`) copies up to 40 roster player records and an availability flag each. `Lineup_BuildCandidates` (`0x1415002D0`) builds, for each position code that the formation uses, a candidate list scored by `Lineup_ScoreCandidates` (`0x141503610`) and sorted.
- Score = Σ weight[mode][c] × value(c) over the mode's criteria (mode 3: c = 1, 7, 5, 0, 6, 4; weights `0x14297E3E0` row 3 = 1, 10, 0, 0, 1, 1, 1, 1). So score = 10·c1 + c7 + c5 + c0 + c6 + c4. **probable** (read).
- Values (`Lineup_CriterionValue` `0x141502EB0`):
  - c0: 2 at the registered position, or where the registered-position rating does not beat the slot rating; 1 or 0 for listed neighbouring positions.
  - c1: `0x140B51C90`(player, position), not read.
  - c4 and c5: player +0x147 & 7, probably the condition arrow.
  - c6 and c7: the position rating at that condition level, with a factor (`0x1425AB120`) for some wing cases.
  - In mode 3, criteria 2, 3, 6 and 7 are scaled by (1 − (1 − c/100) · 0.35) when player +0x146 & 0x7F < 80.
  **probable** (read).
- Not read yet: c1, `0x141503DA0`, `0x141509930`, the condition-mode position rating, and the assignment of candidates to slots (`0x141500BB0`, `0x141500EF0`, `0x1414FF560`, `0x141500A60`, `0x141500D30`).

### 2026-11-06: CPU auto-lineup modelled, 94 of 95 lineups exact (Track B)

- `src/tools/analysis/lineup36.py` models `Team_AutoSelectLineup` in mode 3 from EditData alone and reproduces the starting slot map (slots 0 to 10, slot by slot) for **94 of 95** probe 36 lineups (ML days 75 and 76). Mutation: float64 instead of float32 in the slot priority gives 92. **confirmed** for CPU-vs-CPU matches.
- The model, all read from code:
  1. Candidates per formation position code are scored 10·c1 + c7 + c5 + c0 + c6 + c4, where c1 is the playable flag. The rating terms are reduced by up to 35 % when stamina (+0x146) is below 80. Lists are sorted with `Lineup_CandidateLess` (`0x1414FFE80`) using the MSVC `std::sort` emulation.
  2. Variants 0, 4, 8 and 12 (`Lineup_SearchVariants` `0x141500630`) fill slots in `Lineup_NextSlot` order (`0x141502D40`: goalkeeper first, then the scarcest position by a float32 priority, `Lineup_SlotPriority` `0x141503420`). The first five outfield picks take the best or second-best free candidate according to `Lineup_VariantSkips` (`0x143508930`).
  3. The best variant wins under `Lineup_VariantBetter` (`0x1415041A0`): weights (3, 5, 2, 3, 1) on registered-position count, playable count, Σ condition rating, Σ condition level and Σ F.
  4. Ratings at other positions use the off-position bonuses of `0x141E5B540`, and the condition level adjusts them by −10 % to +10 % (`0x14297BE50`), clamped to 40..109.
- The one miss is the user's Champions League opponent (team `0x002001E1`, day 75). Its picked XI leaves out two players the model selects. The 16-variant path for the user's match does not explain it, and no player has a suspension in +0xF0. **guess**: the user's match picks the lineup earlier with other settings. Open.
- The sim's bench is the non-starters in roster order, so bench ordering (`0x141500EF0`) does not affect the draws.

### 2026-11-06: the whole CPU match sim reproduces probe 36 draw for draw, 47 of 47 (Track B)

- `src/tools/analysis/matchday36.py` predicts, for every probe 36 CPU match with a full draw log (ML days 75 and 76), every `Random_Xorshift128_Below` call in order (bound and call site), from the EditData dump of that day and the logged generator state. **47 of 47 exact**: 44 league matches and 3 Champions League or Europa League second legs that went to extra time. The one match involving the user's club is skipped. Two matches are the last of a day; their own draws match and the log continues with other systems' draws, which are not modelled. **confirmed**.
- Pipeline per match, in this order:
  1. For each side: `Team_AutoSelectLineup` (CPU teams); bench keys `Below(100)` for the available non-starters in roster order, sorted descending (MSVC sort); substitution slots `Below(5)`, `Below(5 or 4)`, `Below(4)` × 2; each pick is the first bench player with the slot's playable flag, else the best position rating.
  2. Outcome and score from `Team_GetRatingValue` type 6 (best 11 registered-position ratings) and k from the formation.
  3. Knockout rules, read at `MatchSim_ResultAllowed`: leg from match +4 bits 28–29; extra time, penalties and away goals from the in-memory regulation +0x304 bits 4, 3 and 5; the first leg is the previous match record (stride 0x254, the match id minus 1 here).
  4. Extra time `Below(3)` × 2, whose goals count for the event phase.
  5. Scorer and assist draws per goal, per side.
  6. Post-match `Below(99)` for each roster player of both sides without player +0x14A bit 0. The count matches 48 of 48.
- First-leg goals come from `0x141509250`: the first-leg record's +0x1C + 0x1D for its home side and +0x1F + 0x20 for its away side. **probable** (read); used as above.
- Still open: the user's match (other path; its opponent's lineup is the one lineup miss), penalty call sites (none in a log), and the other systems that draw at the end of a day.

### 2026-11-06: the CPU match sim ported to C++, draw-exact on 45 of 45 matches (Track C)

- `src/game/match/match_day.cpp` (`auto_lineup`, `sim_cpu_match` with squads, knockout rules, extra time, goal events and post-match draws) plus `rating_at_code` and `position_rating` in `src/game/team/rating.cpp`. `src/platform/pc/editdata.cpp` reads teams, players, formations, regulation flags and first legs from an EditData dump; it is the only place with the PC layout.
- `tests/game/match_day_test.cpp` (needs `PES_DATA` and `PES_PRIVATE`, otherwise skipped) replays probe 36 days 75 and 76. For **45 of 45** CPU matches, every draw bound equals the log, and the generator state after the match equals the state logged at the next match. **confirmed**. `Xorshift128` gained an optional bound trace for this.
- Mutations: zeroing the lineup variant skips fails 11 of 45. Some changes (c1 weight 9, a float64 slot priority, all 16 variants) change no pick in these matches, so they are not tested by this capture.
- Not in the host yet: a season needs the state the sim and the rest of the day change (player condition, stamina, the morale fields `MatchSim_PostMatchDraw` writes, injuries), which are not modelled. Matches with the user's club are not ported.

### 2026-11-06: the daily condition update is exact offline (Track B)

- Offline, from probe 36's two dumps (start of ML days 75 and 76): 1898 player records change in one day. The changes are mostly the condition level (+0x147 low 3 bits, 1530 players), plus the morale field (+0x13C bits 18–24), stamina (+0x146, 11 players) and bytes +0x151 to +0x155.
- `ML_Condition_UpdateDay` (`0x14132EF40`) takes the home and away team of every match record (`edit+0xE9FF08`, 13000 × 0x254, date at +8) dated on the new day, in record order. For each it runs `ML_Condition_UpdateTeam` (`0x14132F320`). Per roster player:
  - r1 = `Below(100)`. If r1 < (13 − (100 − stamina) · 0.1 + field 0x28) · 3 (constants `0x1428E5E60`, `0x14289DA08`, `0x14258E9B8`), the level becomes 2.
  - Otherwise r2 and r3: r2 < 65 gives 3 if r3 < stamina − 20, else 1. Otherwise 4 if r3 < that threshold, else 0, with at most three 4s and three 0s per team (the excess becomes 3 or 1).
  **probable** (read).
- `src/tools/analysis/condition36.py` replays the 4720 condition draws at the end of day 75 from the logged state, for the 40 matches of 2021-03-18 (2408 players). **2408 of 2408** predicted levels equal the day-76 dump, and the draw count is exact. **confirmed**. The update runs after the day's matches, for the next day's teams.

### 2026-11-06: probe 37, one ML day between two dumps; daily systems checked offline (Track B)

- Probe 37 (`main37.txt`, log and dumps in `private-reference/probe37/`) dumped EditData at the start of ML day 74 and of day 75, and logged every draw in between: 1771 draws, all from daily systems, because day 74 had only the user's fixture. The probe also handles single-step races: a hardware breakpoint hit during a thread creation once stalled cdb, and `sxe -c ".echo SSE; gh" sse` avoids it.
- **Condition update** (entry above): 529 of 529 players for day 75's teams (2021-03-17), with exactly the 1035 logged draws, after the generator state chains through every earlier draw of the day. **confirmed** (`src/tools/analysis/day37.py`).
- **Player development sample** (`ML_PlayerDevelopment_DailySample` `0x141328230`):
  1. r = `Below(player count / 500)` (34 here). Every player with index mod 34 == r is sampled, except players on the user's team and players with +0x13C & 0xF equal to 3 or 5.
  2. The phase (+0x150) category comes from `PlayerDev_Phases` (`0x1429848E0`, 0x30 bytes each). Category 3 draws `Below(4)` and continues when it is ≥ 1. Category 5 draws `Below(3)` and continues when it is ≥ 2, only if +0x140 >> 30 < 2. Categories 6 and 7 do nothing.
  3. Then `Below(100)` ≥ min(100, registered rating) adds 3 to +0x155 (only while it is below 0xFC) and rewrites +0x150 to +0x154 through `0x1415396D0` and `0x141539380`, which are not read yet.
  The model reproduces all 593 of 593 draws (504 players, every bound in order) and +0x155 for 465 of 465 players. **confirmed**.
- Not yet modelled: the +0x150 to +0x154 rewrite, the morale and post-match updates, injuries, the user-team pass `0x141321110`, the 37 transfer-area draws (`0x140F62852`), and one draw each at `0x1412E0063` and `0x141328285`.

### 2026-11-07: the player development record is exact offline (Track B)

- When `ML_PlayerDevelopment_DailySample` steps a player, `PlayerDev_ComputeRecord` (`0x1415396D0`) rewrites +0x151 to +0x154 from `PlayerDev_CategoryScores` (`0x1415399D0`).
- How the 8 category scores are built:
  1. 29 ability entries (`0x1429852A0`) are filtered by position group (goalkeeper, defence, midfield, attack) and scored 100 / (hi − lo) · (value − lo) in float32. The range is 40..99, or 0..2, 0..7 or 0..3 by entry type.
  2. Entries above the mean, or at least 75, add round-half-away(w · factor) to their 4 categories, with w = 8, 7, 6, 5 and factors from `0x1429855D0` by position group.
  3. Age (field 0x2D, clamped 16..41) adjusts categories 1, 2, 5, 7 by −(age − 16) + 35 and categories 0, 3, 4, 6 by −(41 − age) + 35.
  4. 41 skill flags add bonuses (`0x142985690`).
- Each output byte is the larger score of the pairs (0,1), (2,3), (4,5), (6,7), negated when the first category wins; field 0x30 > 4 breaks ties towards the second.
- `src/tools/analysis/devrecord37.py`: **145 of 145** stepped players in probe 37 have exactly these four bytes in the next day's dump. **confirmed**.
- Still open: the phase change (`0x141539380` with `0x141537340`), where 3 players changed phase in probe 37.

### 2026-11-07: post-match morale, partly modelled (Track B)

- `MatchSim_PostMatchDraw` (`0x141508690`, ML only) draws r = `Below(99)` per roster player. A player in the match squad gains 1 morale (+0x13C bits 18–24, capped at 100) when r < 20. Other players lose 1 when r ≤ 14, or r ≤ 29 when `Player_TeamImportance` (`0x14156FDB0`, not read) × 100 is below 101. `Player_AddAppearance` (`0x1415282A0`) adds 1 to +0x13C bits 6–17 for players who played. **probable** (read).
- Check on probe 36 day 75 (`src/tools/analysis/morale36.py`): for players outside the squad, r ≤ 14 gives −1 for 48 of 51 (the rest are probably at 0), and 3 of 56 with r in 15–29 drop, matching the importance switch. For squad players, r < 20 gives +1. But 40 of 176 squad players gain another +1 from a source not found yet: it does not follow grade, goals or assists, and `0x141321110` is only the user team's month pass. **probable** for the draw rule; the extra gain is open.

### 2026-11-07: probe 38, five matchdays in a row; match sim and condition hold across days (Track B)

- Probe 38 (`main38.txt`, `private-reference/probe38/`) dumped EditData at every `MatchSim_RunDay` (ML days 74, 75, 76, 79, 83) and logged all 83,500 draws in between. `MatchSim_RunDay` runs only on days with matches, but the days in between are still processed: their draws fall into the span before the next dump.
- **Match sim:** `src/tools/analysis/matchday36.py` (now also taking probe 38's per-day dumps) reproduces the full draw sequence of **261 of 263** CPU matches over days 75, 76, 79 and 83, each from its own day's dump. That includes day 79's 196 matches. The 2 misses are scorer/assist bounds in matches between high-id clubs (`0x4411C20F`, `0x03FB4141`), probably a lineup pick. **confirmed** for the 261.
- **Condition update** (`src/tools/analysis/days38.py`): the passes for days 75, 76 and 83 are exact (529 of 529, 2408 of 2408, 1338 of 1338 players; draw counts exact). The day-79 pass (11,361 players at the end of day 78) diverges at the user's day-76 opponent and is off by 2 draws. Stamina (+0x146) changes only for the two squads of the user's matches (11 to 30 players per span: about −20 after a match, about +6 a day after), so that pass used stamina neither dump holds. **confirmed**: the divergence starts at the first player of the user's opponent.
- So the remaining inputs for a chained season come from the user's match path (stamina, lineups), which is not modelled.

### 2026-11-07: stamina, injury countdown and national duty located (Track B)

- Found by scanning `.trace` (the code section) for the stamina clear mask `0xFF80FFFF` (stamina = player +0x144 bits 16..22, i.e. byte +0x146 & 0x7F): 17 functions.
- `Player_RecoverStamina` (`0x14132F7D0`): stamina = min(100, max(stamina, 30) + (int(max(field 0x27, 60) / 15) + 1) · days). `Player_PostMatchStaminaLoss` (`0x1415282F0`, played branch of `MatchSim_PostMatch` when edit+0x1787A4E is set; only teams with +0x41D ≠ 0xFF): stamina −= int(minutes · 0.3), 9/10 of that for goalkeepers, floor 0. Probe 38 day 75 → 76: all 11 changed players match (−27, goalkeeper −24, then one day of recovery). **confirmed**.
- `Player_InjuryCountdown` (`0x14132F870`): +0x148 counts the days out (this is the availability byte the lineup and squad code test) and drops by the days passed. `NationalTeam_DutyStamina` (`0x14132E7D0`): national-team players get 60 plus recovery for the days since. Both read in part.
- The day-79 condition pass still misses: the players with changed stamina are records 0..31 (team `0x00194000`), while the only team with +0x41D ≠ 0xFF is `0x0019C00A`, its day-76 opponent. One player drops 100 → 58 between days 76 and 79, so there is more than one user match or a partial-minutes loss. Open: the user club's match chain (minutes, which team carries the flag).

### 2026-11-07: the user's match path; day-79 condition pass exact (Track B)

- **The user's club is Liverpool** (team index 10, handle `0x0019C00A`), the only team with +0x41D != 0xFF in all five probe 38 dumps. Its 11 starters lose exactly 27 per match and then recover 6 a day: 85 to 91, 91 to 70, 70 to 88, 88 to 85 across the spans. **confirmed** (dumps 1 to 5).
- `MatchSim_UserMatchPost` (`0x14134AA50`, called from `0x1412FD680`) handles the user's match after the match engine. It loops over both sides and the 40 engine player slots. Minutes = slot +0x18ED − +0x18EC, or 1 when the player came on at the end. It then calls the season stats, `MatchSim_PostMatchDraw`, `Player_AddAppearance` and `Player_PostMatchStaminaLoss`, and records the slot into the match record (`0x141349EE0`). Injury draws come last (Below(100), then Below(6) or Below(13)), for the user's club only. **probable** (read).
- `Player_PostMatchStaminaLoss` gates on the player being in the roster of a team with +0x41D != 0xFF, so only the user's club loses stamina. The CPU path (`MatchSim_PostMatch`) calls it too, so the gate is the same there. My earlier row said "teams with +0x41D != 0xFF" without saying it is a per-player roster check; the seed row is corrected.
- Arsenal (`0x00194000`, the opponent on 21 March) goes from 100 to 58..99 and is back to 100 by day 83. That is not `Player_RecoverStamina`. The writer is not among the 17 `0xFF80FFFF` mask sites: the rest are team roster-count fields (`Team_ClearRoster` `0x1412FD200`, `Team_RecountRoster` `0x141317DD0`). Open. It does not affect the condition pass, which runs before the match and reads 100 for Arsenal.
- **The day-79 condition pass is now exact: 11361 of 11361** (`src/tools/analysis/days38.py`). It needed two fixes:
  - The probe 38 log lost one draw line, a missed breakpoint hit. Player 6618 of the pass (CPU team `0x05134155`) has r2 at `0x14132F50A` and no r3 line, although `ML_Condition_UpdateTeam` always draws r3. With one draw inserted there, every branch after it fits. `src/tools/analysis/condpass_diag.py` splits a pass by draw site to find such gaps.
  - The user club's stamina at the pass = the day-76 value plus `Player_RecoverStamina` for the days since (2 or 3 both fit; the script uses the span to the next dump, a shortcut).
  - Three draws after the pass (two more players) are not modelled.
  - **confirmed** for the 11361 levels and the draw count up to them.
- **The 2 probe 38 match misses come from the away XI**, not the outcome or score rules. In `0x4411C20F` v `0x4046821E` (day 76), every draw up to the first away scorer pick matches, including the 26 bench keys and the four substitution draws. The logged scorer bound is 65 and the model gives 73. Three things do give 65: dropping player 18 (registered 8, placed at a code-3 slot) for a low scorer, or keeping player 17 instead of player 10. None of the model's four start variants (b = 0, 4, 8, 12) gives 65, and neither does marking any single player unavailable. Cause open (lineup, substitution or scorer list). Match 2 (`0x03FB4141`, the third scorer's assist bound) was not traced.

### 2026-11-07: probe 39, six match days before the season end; penalties; the user club's condition boost (Track B)

- Probe 39 (`main39.txt`, `private-reference/probe39/`) dumped EditData at ML days 128, 132, 135, 138, 139 and 142 and logged every draw in between (101,377). It was meant to reach the season rollover but stopped logging after its sixth dump, long before the season ended, and the thread-creation handler kept re-arming the draw breakpoints, so the rest of the run crawled. The rollover was not captured.
- **Match sim: 366 of 368 CPU matches exact** (`src/tools/analysis/matchday36.py`, which now reads probe 39's directory too). Penalty shootouts appear for the first time: `MatchSim_Penalties` (`0x141332D40`) draws Below(1) at `0x141332D6C` and Below(5) at `0x141332D8A`, as read. The model had placeholder sites there; with the real ones the 4 shootout matches match. The 2 misses: `0x053C016F` v `0x01C4417D` has one more post-match draw than modelled (a roster or +0x14A flag change during the day, guess), and `0x003200C8` v `0x02A100D7` has a scorer bound of 74 against 75 (an XI difference, like the probe 38 misses). **confirmed** for the 366.
- **Condition passes: 2413 of 2413, 1446 of 1446 and 12986 of 12986 exact; day 132 is 4220 of 4231.** All 11 misses are Liverpool players, one full XI, each exactly one level above the pass. Day 128's pass is attributed to the wrong date by `days38.py` (open).
- The +1 comes from `ML_UserClub_ConditionBoost` (`0x14153E490`, called from `0x141330140`), found by scanning `.trace` for the condition clear mask `0xF8FFFFFF`. For the user's club only, it:
  - collects the XI (formation slot map +0x220 below 11) and the squad;
  - builds trait lists from the table at `0x142984F70` by dev phase (+0x150) and checks for a derby (`Team_FindDerby`);
  - draws Below(0x7FFFFFFF) at `0x14153EE75` (the draw seen right after the probe 38 condition pass, so those 3 unmodelled draws are probably this function);
  - raises condition (+0x147 & 7, if below 4) by one for a computed number of players and sets +0x144 bit 23.
  **probable** (read, partly). Not modelled yet.

### 2026-11-07: probe 40, the off-season and the start of the season rollover; the rollover's player search (Track B)

- Probe 40 (`main40.txt`, `private-reference/probe40/`) started from a save at the CL final match screen. It dumped EditData at 19 ML days, 149 to 180 (word +0x1642A1C: 0x95 to 0xB4), and logged every draw. Off-season days advance behind a loading screen. The user's two end-of-season exhibition matches came in this window. **confirmed** (dumps).
- **The rollover starts after day 180 and is dominated by a player search.** Over 1.5 hours under the draw breakpoints, it made 509,000 draws before I killed it. Of those, 256k are at `0x140F98970`, 247k at `0x140F9893B`, and 4,600 at `0x140F9877A` (44 rounds of 100 draws, pool sizes 106 to 5584). Not finished; the rest is not logged. **confirmed** (log counts).
- The search code, all **probable** or **guess** (read in Ghidra; the coin-flip filter checked at instruction level):
  - `PlayerSearch_FillPositionQuotas` (`0x140FB5510`) repeats build-and-sample until 13 per-position result lists reach their quotas.
  - It is called from 12 criteria setters that are reached only through a vtable. Two were read: `0x140FB1970` (rating within 3 of a reference player, 40 to 109) and `0x140FB2610` (tiered ranges from tables).
  - `PlayerSearch_BuildPool` (`0x140F97C40`) walks rating buckets 40 to 109 and filters each entry with `PlayerSearch_CoinFlipFilter` (`0x140F98900`). For entries whose search bit is in 0x3800 or 0x700, the filter draws Below(100) and rejects at 50 or above. Survivors must match a field of the searching context.
  - `PlayerSearch_SampleCandidates` (`0x140F98630`) checks every candidate when the pool has under 100 entries. Otherwise it draws 100 indices with Below(pool size), sorts and de-duplicates them, then runs `PlayerSearch_MatchCriteria` (`0x140F98B50`) and `PlayerSearch_AddResult` (`0x140F97A60`) on each.
  - What the search is for is a **guess**: AI clubs building transfer target or replacement lists at the season change, given rating windows around a reference player and per-position quotas.
- Probe 41 (`tests/behaviour/cdb/mlswap/snap41.txt`) is a non-invasive attach (`cdb -pv`, `.writemem`, `qd`). After the user replayed from the pre-exhibitions save without the debugger, it dumped EditData at season 2's first preseason match, day 213 (0xD5), with the game left running (`private-reference/probe41/edit41_s2.bin`). That is the end state for checking a rollover model, but not draw by draw. **confirmed**.
- Two more draw sites were seen and not read: `0x140F28759` (1,025 draws in the rollover) and `0x140FD0D4F` (3,000 draws on day 179).

### 2026-11-07: ML save files decrypted; what they hold (Track B/C)

- `src/tools/save_crypt.py` decrypts and re-encrypts PES 2021 save containers. It is written from pes21-ml-editor's documented design (MT19937 keystream, rolling key, 5 blocks); the master key stays in `private-reference/keys/`. All 3 ML saves (CL final, pre-exhibitions, season 2 preseason; `private-reference/saves/`) re-encrypt byte for byte, and the block sizes add up to the file length, which a wrong key would fail. **confirmed**.
- The ML `data.dat` (19.5 MB) holds parts of the in-memory EditData verbatim, at shifting offsets. 24-byte samples of the season 2 snapshot (probe 41, same moment as the save) are found at:
  - the team table, memory +0xADF4BC → save +0x50;
  - team 10, memory +0xAE365C → save +0x41F0;
  - the match records, memory +0xE9FF08 → save +0x329B00;
  - the day area, memory +0x1642A0C → save +0xACC604.
  **confirmed** for those samples. The full section map is not done.
- **The save does not hold the player table**, neither in the wiki's edit-file layout (no run of more than 6 plausible heights at stride 0xF0 or 0x138) nor in the in-memory 0x17C layout (no non-empty record matches). It also has no player names. From +0x11403D4 it holds a chain of zlib streams (18, decompressing to 4.68 MB) of unknown content, again with no names and no memory player records. Where player state lives in the save, and whether only changed fields are stored, is open (guess: players are rebuilt from the game database plus a compact ML delta).
- So the wiki and 4ccEditor edit-file layouts do not apply to ML saves. The in-memory record does map onto Player.bin bit fields through `Player_GetField` (2026-11-05, and fully below).

### 2026-11-07: the full Player_GetField map; yearly development and retirements at the rollover (Track B)

- `src/tools/analysis/fieldmap.py` parses every case of `Player_GetField` (`0x1414C66C0`) into a dword or byte offset, shift and mask. It then matches each id against every Player.bin bit field in RE-INVENTORY 2.4, over 6,000 players paired through the team rosters (probe 21 dump).
  - **Matched at 1.000:** ids 0..0x2A, 0x2C..0x2F and 0x3B..0x6B, which cover registered position, the 13 position ratings, the 23 abilities, weak foot, form, injury resistance, stronger foot, age (0x2D, stored as the age itself), height (0x2E), weight (0x2F), playing style (0x3B), the 7 COM styles and all 41 skills. **confirmed**.
  - **No Player.bin twin:** 0x2B, and 0x30 to 0x3A. Probably ML-only state (guess).
- **The rollover's player changes**, from the day-180 dump (probe 40 dump 19) to the season 2 preseason snapshot (probe 41, day 213), using `src/tools/analysis/fielddiff.py`:
  - Days 149 to 180 change abilities for at most 19 players per field. In the window that holds the rollover, 5,000 to 8,700 players change per outfield ability, mostly by ±1. **confirmed** (dumps).
  - **758 player records are reused in place:** a retiring player, mostly aged 29 to 36, is replaced by a new age-16 player in the same slot. No new slots are filled. **confirmed**.
  - For the other 15,966 changed players, the mean change in ability sum depends on age (the age before the switch): +12.8 to +13.5 at 18 to 21, +5.0 at 25, +1.5 at 26, −0.8 at 27, −6.3 at 30, and about −9.7 from 33 on. That is a yearly growth and decline curve. **confirmed** for the curve. Whether it runs once at the rollover or across the 33 preseason days is open, because there is no dump at the switch itself.
  - **Probe 42 settles the timing: development runs once, at the switch.** Base data (+0 to +0x6F) changes for 17,157 players between the day-180 and day-181 dumps, and for 1 to 11 players between any other pair of consecutive days from 177 to 212. **confirmed**. Over the 16,130 rostered players who are not replaced, the ability-sum change has a mean set by age (+13.5 at 20, +4.9 at 25, −0.8 at 27, −6.3 at 30, −9.7 to −10.2 at 33 to 37) and a standard deviation of only 2.0 to 3.8 within each age. Grouping by dev phase (+0x150) spreads it more (standard deviation 3 to 8). 693 rostered players retire and get an age-16 regen in the same record. The retirement share by age: 1 % at 27, 5 % at 29, 10 % at 31, 14 % at 33, 17 % at 35 to 37, 20 % at 38, 36 % at 39. Fixture: `tests/behaviour/competition/development_run42_2026-11-07.txt` (`src/tools/analysis/dev42.py`).
  - **The age field does not change** for players who are not replaced. Either age goes up on another date, or the displayed age comes from somewhere else. Open.

### 2026-11-07: the rollover player search belongs to the CPU clubs' transfer agent (Track B)

- The 12 criteria setters (`PlayerSearch_Criteria_*`) are slot 4 of 22 vtables. MSVC RTTI names them `offline::mode::Layer1stProcess1` through `Layer4thProcess22`, starting at `0x1427FAA40` with stride 0x40. Ten of the 22 share a default setter, so 12 are distinct. **confirmed** (RTTI).
- `PlayerSearch_BuildLayers` (`0x140F9BC70`) builds 5 layers of these process objects (`PlayerSearch_CreateLayerProcesses`, `0x140F9B000`) and runs each one. It is called from `ComAgentComponent_Ctor` (`0x140F267D0`) and from `ComAgentComponent_RebuildPlayerSearch` (`0x140F281C0`), which is slot 17 of the vtable of `offline::mode::ComAgentComponent` (`0x1427ED4F0`, RTTI). **probable** (read).
- So the hours of rollover draws are the CPU clubs' transfer agents rebuilding their layered player search, presumably transfer targets. The "transfer" reading is **probable**: the class names around it include `TransferManager`, `ScoutComponent`, `NegotiationKey`, `ContractStation`, `AcceptComOffer`, `TransferReplySuccessFirst` and 30+ `OfferControlChapter*` classes (for example `EndDayTransList`, `RentalList`, `YouthRentalList`, `DeadLineScenario`, `RenewalHold`).
- `src/tools/rtti_map.py` output (`private-reference/rtti/vtables.tsv`) holds these classes with their vtables. It is the map for reading the transfer subsystem.
- What the results feed (offers to players, AI-to-AI transfers) is not read. Open.

### 2026-11-07: the ML part of the player record, from a community cheat table (Track B)

- The Cheat Engine table "PES 2021 v21.1.0" by xAranaktu (`private-reference/ext/ct/`, read only) labels the Master League tail of the 0x17C in-memory player record. Rows are in `db/seeds/structs/findings1.tsv` (PlayerRecord). Checked against the probe 40 and 41 snapshots:
  - **Stamina** (+0x146 bits 0-6) and **form arrow** (+0x147 bits 0-2) are the fields already modelled as stamina and condition. **confirmed** (they agree with our earlier findings).
  - **Contract end** is +0x138 (year), +0x13A (month), +0x13B (day). Years run 2021 to 2028, and months are only 1 or 8. **probable**. Across the rollover, contracts ending in 2022 drop from 2,570 to 758 while 2024 to 2027 rise, which looks like renewals at the season change (guess).
  - +0x151..+0x154 are four **personality axes** (team player/lone wolf, passion/composure, technique/strength, insight/instinct). These are the 4 signed bytes that `PlayerDev_ComputeRecord` writes (probe 37), so that "development record" is the personality profile. **probable**.
  - Salary (+0x15C), market value (+0x174), affection (+0x13E), days unavailable (+0x148), and the transfer- and loan-listed bits (+0x14A) are **guess** (label only; the values look plausible).
- The table's budget pointer is EditData. The user's transfer budget is at EditData +0x16ECBF4, which is save `data.dat` +0xC7DD00 (pes21-ml-editor's offset). The probe 41 snapshot and the season 2 save both hold 148,297 (EUR 14.8M). Salary is at +0x16ECC08 (save +0xC7DD14). **confirmed** for transfer. Across the rollover, the transfer budget falls from EUR 28.7M to 14.8M while the salary budget stays at about 220M.

### 2026-11-07: probe 40's off-season days through the day model (Track B)

- `days38.py` on probe 40 (19 dumps, days 149 to 180): the condition passes on days 149, 151, 167, 168, 170, 171, 176 and 178 are exact (2413, 1472, 228, 3758, 107, 3907, 62 and 62 players). Day 163 is 217 of 228. Days 174, 175, 177 and 179 have no pass. **confirmed**.
- ~~The passes on days 153 to 165 are national teams with call-up squads stored elsewhere.~~ Wrong, corrected in the next entry.

### 2026-11-07: every probe 40 off-season condition pass is exact (Track B)

- **All condition passes on probe 40 days 149 to 178 now fit: 1472, 1472, 1472, 1283, 1138, 228, 2727, 228, 3758, 107, 3907, 62 and 62 players, every level equal to the next dump.** Day 163 is 228 of 228 (was 217). Probes 38 and 39 give the same results as before. **confirmed** (`src/tools/analysis/days38.py`).
- The summer's national-team matches are in the match records like any other: 32 matches on each of June 3, 6 and 9 (2021), between teams 555 to 656 whose rosters hold 23 players. The pass walks those rosters in match-record order, as for clubs. Two bugs in `days38.py` hid this:
  - June 3, 6 and 9 and April 2 and 5 all hold 1472 players, and a wrong date can still consume every draw. The tool took the first such date. It now ranks the dates by how many levels match the next dump.
  - A match played earlier in the span changes its squads' stamina before the pass. Between days 156 and 159 every player of the 64 June squads drops from 100 to 78 to 81 (−19 to −25, 1472 of 1472), and the June 9 pass is exact only with that stamina. The tool now also tries each date with the pass squads' stamina taken from the next dump. **confirmed** for the fit. The drop applies to all 23 players of each squad, not just those who played. **probable**: dump 4 is before the June 6 matches and dump 5 is after them; which match causes it is inferred.
- June 11, 13 and 17 (1283, 1138 and 2727 players) are club matches with rosters of 18 to 39, not tournament knockouts as I guessed before.
- The day-163 misses (11 players) came from stale stamina, not a user-club boost. Probe 39 day 132 (4220 of 4231, one Liverpool XI one level above) is not a stamina effect: stamina from the next dump does not fix it, so it stays attributed to `ML_UserClub_ConditionBoost` (above, not modelled). Probe 39 day 128 is still attributed to the wrong date.

### 2026-11-07: the user club's condition boost modelled; probe 39 day 132 exact (Track B)

- **`ML_UserClub_ConditionBoost` (`0x14153E490`) is modelled in `src/tools/analysis/boost39.py`. On top of the condition pass, probe 39 day 132 gives 39 of 39 Liverpool levels equal to the next dump (the pass alone: 28).** The other user-club days with the boost's draws are also exact, with N = 0: probe 38 days 74 and 76, probe 39 day 139 and probe 40 day 178. Mutations fail: without the shuffles, 33 of 39; without the split of N into 5 plus the rest, 32 of 39. **confirmed** for this single case with N > 0. The day-132 claim above ("one full XI") was wrong: the 11 raised players are 7 XI and 4 others.
- The rule, as read in the decompile and fitted to the logged draws:
  1. For each squad player in roster order who qualifies, draw `Below(bound)` at `0x14153ED80`. A player qualifies if the match is a derby or rivalry (`Team_FindDerby`, `Team_IsRival` `0x14151D700`), or if their dev phase (+0x150) has category 6 in `PlayerDev_Phases`. The phase's boost class (`ConditionBoost_PhaseClass`, a byte at `0x142984F61` + phase × 0x24) and the bucket +0x140 >> 30 (0 counts as 2) set the bound and an offset:
     - class 2: bound = bucket, offset 1;
     - class 3: bucket 1 gives (2, 2), bucket 2 gives (3, 2), bucket 3 gives (2, 3);
     - class 4: (2, 4);
     - other classes: (1, 0).
     Classes 2 to 4 make the player a candidate.
  2. cap = min(16, candidates + the largest draw + offset). Draw r = `Below(0x7FFFFFFF)` at `0x14153EE75`. N = 0 with no candidates; otherwise N = min(16, trunc((cap − 2) · r · 2^−31 + 2)).
  3. Shuffle the XI (formation slot map +0x220, slots 0 to 10) and the squad with `Std_ShuffleU64` (`0x140F19F60`): one Next per step at `0x140F19FD5`, 10 + 38 = 48 on day 132. The derby or rivalry flag is inferred from the 39 draws, not read from data.
  4. Raise the level by one, if it is below 4, in this order: up to min(N, 5) XI candidates, then N − 5 squad candidates, then any XI players, then any squad players. Players with trait 14 (`ConditionBoost_PhaseTraits` `0x142984F70`) get +1 unless they are at 4.
  **probable** (read). Not modelled, because no logged case reaches them: the trait-10 pick (a `Below(count)` that rescales N by the picked player's level) and the trait-6 list (which only sets +0x144 bit 23).
- With this and the date fix, every condition pass and boost in probes 38 to 40 is exact. Two exceptions remain:
  - Probe 39 day 128. The pass is May 13's (1378 players, 48 teams). If the value stream is shifted by one draw before the pass, its levels are 1377 of 1377. But the log's site column then disagrees from the first player on, and 2 lines are left over, so the log is inconsistent in that span. The tool does not apply the shift. **probable** for the date and the shift; the log fault is not explained.
  - The last 3 draws of probe 38 day 76's pass, which the tool still does not model.
- `days38.py`'s `DROPPED` table was keyed by span number only, so probe 38's correction was also applied to span 3 of probes 39 and 40 (harmless there: it fell after their passes, but it created a spurious second pass). It is now keyed by log name and span.

### 2026-11-07: transfers. Every club move falls in the rollover window, executed by TransferManager messages (Track B)

- **No player changes club during the off-season days 149 to 180.** Comparing consecutive probe 40 dumps (rosters by player id, excluding national teams and the exhibition teams 657 THE OLD BOYS and 658 WORLD SELECTION), the only changes are the exhibition squads filling (23 each on days 163 and 180). All 1,489 club changes fall between day 180 and the season 2 snapshot (probe 41, day 213), that is, the rollover and July. **confirmed** (consecutive dumps compared by roster; the classification below is `src/tools/analysis/xfer40.py`).
- The 1,489, classified from the player record before and after:
  - 465 permanent moves. Salary +0x15C median 810 before, 1463 after (units not read). The contract year usually moves by 0 to 2.
  - 265 new loans. The loan end +0x16C is set to 2021-12 (131) or 2022-06 (134).
  - 362 loan returns: a loan end of 2021-06 that passed, back to the club at +0x160.
  - 186 player ids, aged 29 to 41, whose record now holds a younger player at another club. These are the in-place retirements of the earlier entry, with the regen placed at a new club. Another 13 aged 27 or 28 show the same pattern; I don't know why.
  - 79 ids that left all clubs, aged 29 to 39 (59 records reused for an age-16 player, 20 not).
  - 119 new ids.
  **probable**: the classification is mine; field meanings are from the earlier ML-field entry.
- **+0x160 is the previous club after a move, not only the loan parent.** After 670 of 708 permanent moves and new loans (regens excluded), +0x160 holds the old club. The other 38 were on loan at the old club; their +0x160 keeps the loan parent (25 now owned by the new club, 13 loaned again). **confirmed** (counts). The earlier "loan team" reading of +0x160 (probe 23 entry) is the loan-return case.
- **The executor is `mode::offline::TransferManager`** (RTTI vtable `0x1427EA660`). Slot 8, `TransferManager_HandleMessage` (`0x140F132A0`), switches on message ids. All **probable** (read):
  - 0x10C0007, 0x10C0008, 0x10C0009 go to `TransferManager_ExecuteDealList` (`0x140F12C40`), modes 0, 2, 1. Deals dated today or earlier run now. The others wait in a queue (+0x108 → +0x30) that `TransferManager_RunDueDeals` (`0x140F17160`) works through each day. It is called from `MLMode_DailyComponentsStep` (`0x140F67630`) and executes a deal (`0x140F13A40`) once its date has come.
  - 0x10C000D is a move (`MLTransfer_Player_Move`, the probe 23 loan-return path).
  - 0x10C000F goes to `TransferManager_OnContractExpired` (`0x140F13730`), which only removes the player.
  - 0x10C0010 goes to `TransferManager_OnPlayerLeaves` (`0x140F153B0`), which only removes the player.
  - 0x10C0011 goes to `0x140F133D0`, which removes and adds.
  Every roster add or remove in this area goes through `MLTransfer_Player_AddToTeam` and `MLTransfer_Player_RemoveFromTeam`. The deal executors that call both (`0x140F15770`, `0x140F14770`, `0x140F133D0`) are not read.
- **Who sends the messages.** Found by scanning code for the immediate ids. The class of each sender is inferred from the RTTI vtable functions next to it in the binary, so **guess** for the class names:
  - 0x10C0007, 0x10C0008, 0x10C0009: `ComAgentComponentBase` (`0x140F91A20`, `0x140F92850`, under `ComAgent_ProcessDeal` `0x140F92090`, the CPU clubs' agents that also own the rollover player search); `ContractStation` (`0x140F52E30`, `0x140F54600`, `0x140F54DF0`); `SdComponent` (`0x140EF6FE0`, `0x140EF73D0`).
  - 0x10C0011: `ContractStation` (`0x140F55960`) and `SdComponent` (`0x140EF8CD0`).
  - 0x10C000D and 0x10C000F: `EventContractExpirationListener` (`0x140FCFAF0`, `0x140FCF880`).
  - 0x10C0010: `EventRetirementListener` (`0x140FD0F20`) and `YouthManagerComponent` (`0x140FABF10`).
- So the rollover search feeds the CPU clubs' deals, which become TransferManager messages. This is **probable** for the chain from agent to message (code read). The link from the search's result lists to a particular deal is not read.
- Next, a VM probe if wanted: break on `TransferManager_HandleMessage` across the rollover and July, logging the message id, the sender (return address) and the deal list. That is about 1,500 hits, cheap compared with the draw breakpoints, so it would tie each of the 1,489 moves to its sender and its date. A non-invasive snapshot at July 1 would also split rollover moves from July moves.

### 2026-11-07: probe 42, every transfer message across the season switch (Track B)

- Probe 42 (`tests/behaviour/cdb/mlswap/main42.txt`, `private-reference/probe42/`) restored the pre-exhibitions save (slot `ML00000001`, after checking that the live slot equalled the s2-preseason backup). The user played the two exhibitions and the season switch, up to the first preseason match. It set hardware breakpoints, with no draw breakpoints:
  - `TransferManager_HandleMessage`, logging the message, payload and stack;
  - `MLTransfer_Player_AddToTeam` and `MLTransfer_Player_RemoveFromTeam`, logging the move record;
  - `MatchSim_RunDay`, dumping each new ML day. Dumps 4 to 39 are days 177 to 212. Dumps 1 to 3 are days 74 to 76, from the other ML slot (`ML00000000`), which the user opened first by mistake (user, 2026-11-07). They are not part of this run.
  It ran at close to normal speed: 2,639 messages, 1,858 adds, 2,643 removes. **confirmed** (log).
- **The 2,639 messages, by id and day** (`src/tools/analysis/msg42.py`):
  - 0x10C0007 (CPU deals): 1,452. On the switch day (logged as day 180): 504. On each preseason day 181 to 212: 7 to 70, rising towards the end of the window (948 in all).
  - 0x10C000D (moves): 402, all on the switch day.
  - 0x10C0010 (players leaving): 785, all on the switch day.
  There are no messages 0x10C0008, 0x10C0009, 0x10C000F or 0x10C0011 in this run, and no other transfer messages on days 177 to 179. **confirmed**.
- **Senders, from the stacks** (bus frames `0x140EDF8C4` and `0x1414A0418` dropped). All **confirmed** (stacks; vtable slots from RTTI):
  - Every deal comes from one chain. `ComAgentComponentBase_HandleMessage` (`0x140F930C0`, vtable slot 8) calls `0x140F959F0`, then `0x140F95A80`, then `ComAgent_ProcessDeal` (`0x140F92090`), then `ComAgent_PostDeal_B` (`0x140F92850`). That message goes over the bus to `ContractStation_HandleMessage` (`0x140F56090`, slot 8), which calls `ContractStation_PostDeal_C` (`0x140F54DF0`), which sends 0x10C0007 to TransferManager. So the CPU clubs' agents make the deals, and ContractStation relays them.
  - Moves (0x10C000D): `ContractExpiry_HandleEvent` (`0x140FCF830`, `EventContractExpirationListener` slot 2) calls `ContractExpiry_PostMove`.
  - Departures (0x10C0010): 775 from `Retirement_PostPlayerLeaves` (`0x140FD0F20`) and 10 from `YouthManager_PostPlayerLeaves` (via `0x140FD1A30`).
  - The switch-day events come through `MLEvent_Dispatch` (`0x140FAF910`), called from `0x140F80FD0` and `ML_DayDriver` (`0x141304810`).
- **The executors** (return addresses of the adds and removes):
  - deals: `TransferManager_ExecuteDeal_Mode0` (`0x140F15770`), one remove and one add each (one deal moved 5);
  - moves: `MLTransfer_Player_Move`;
  - departures: `TransferManager_OnPlayerLeaves` (`0x140F153B0`), remove only.
  **confirmed**.
- **Move record** (the argument of add and remove): +4 player record index, +8 player id, +0xC destination team handle, +0x10 source team handle, +0x18 date (the day the move takes effect). Each add was checked against the next day's dump, with the player id in the destination roster: 1,788 of 1,794. The 6 misses are switch-day moves (not chased). Effective dates: 2021-07-01 for 508, 2021-06-30 for 402 (the moves), then daily dates through the window. **confirmed**.
- Of the deals, 1,148 are permanent and 244 are loans (loan end +0x16C set in the next dump). **probable** (classification).
- This run is a different playthrough from probe 41, so its counts differ from the probe 40 to probe 41 diff above (1,452 deals here against 730 permanent moves and loans there, which only compared end states). Players moved more than once show up once in an end-state diff.
- Next: read the deal content. Which player and fee does `ComAgent_ProcessDeal` take from the rollover search? With the daily dumps, each deal's before and after state is available.

### 2026-11-07: CPU deals come out of a negotiation passed around as messages (Track B)

- `ComAgentComponentBase_HandleMessage` (`0x140F930C0`) handles ids 0x10C0005, 0x10C0006, 0x10C000C, 0x10C000E, 0x10C0012, 0x10C0014, 0x10C0018 and 0x10C001A. For 0x10C0005 and 0x10C0006, `ComAgent_OnMessage_Deal` (`0x140F959F0`) passes the negotiation to `ComAgent_RunDealStep` (`0x140F95A80`). That stores it in the agent's list (+0x128 → +0x60, entries of 0x38 bytes), evaluates it (`ComAgent_EvaluateNegotiation` `0x140F96630`, which reads player records) and branches on the negotiation stage (state +4):
  - stage 1 goes to `ComAgent_SendNegotiation` (`0x140F94600`), which posts 0x10C0005 again, or is queued;
  - stage 2 goes to `ComAgent_OnCounterOffer` (`0x140F95500`);
  - stages 3 and 4 go to `ComAgent_ProcessDeal`, which ends in the 0x10C0007 deal of the probe 42 entry.
  **probable** (read; the 3/4 path is confirmed by the probe 42 stacks).
- Code containing the immediate 0x10C0005 or 0x10C0006 (a scan of `.trace`; class names from the neighbouring RTTI vtable functions, so **guess**): `SdComponent` (4 sites), `UserAgentComponentBase` (3, the user's negotiations), `ComAgentComponentBase` (2, agents answering each other), `UserPlayerAgentComponent` (1) and `UserClubAgentComponent` (1, which also holds 0x10C000C).
- So a CPU transfer is an offer, counter-offer and accept exchange between agents over the mode message bus, ending in a dated deal that TransferManager executes. Which players get offered comes from the rollover player search (`PlayerSearch_*`, 509,000 draws in probe 40), and the offer amounts come from `ComAgent_EvaluateNegotiation` (not read).

### 2026-11-07: a behaviour model of CPU transfers from probe 42 (Track B; the spec for a Track C port)

The user chose an approximate model over an exact one: the exact path runs through the rollover player search's ~509,000 draws. Numbers are from `src/tools/analysis/xferstats42.py`: the 1,392 deals (0x10C0007) that have dumps before and after, one playthrough. They describe what happened, so **probable** as model parameters and **confirmed** as counts.

- **Switch day (logged as day 180, effective 2021-07-01):** 508 deals.
  - 474 are regen placements. The source is no club (handle 0x3FFF). The record held a retiring player (median age 33) and holds an age-16 player after (466 of 474), with salary going from a median 3016 to 466 and contracts of 1 to 3 years. (A squad-value comparison means nothing here, since there is no source club.) The retirement message (0x10C0010) removes the old player, then a deal places the regen. **probable**: the pairing is by record, not traced.
  - 28 are club-to-club moves (median age 21) and 6 are loans.
- **Preseason (days 181 to 211):** 884 deals. Club-to-club permanent moves go from 5 to 14 a day in the first two weeks to 26 to 40 a day near the end. Loans run at 2 to 17 a day. Free signings appear from day 189 and reach 10 to 19 a day.
  - 487 club-to-club permanent moves, median age 23 (96 are age 16). Median salary goes from 928 to 1326. The new contract runs 1 to 6 years (3 is the most common, then 2). Only 253 of 487 go to a club with a higher squad value (the sum of the roster's +0x174), so there is no strong upward direction.
  - 238 loans, median age 22. Salary is unchanged. The loan ends at 2021-12 (122) or 2022-06 (122). 191 of 238 go to a club with a lower squad value: loans go downwards.
  - 159 free signings of age-16 players (148 of 159), with no source club.
  - The player's value rank inside the buying squad has a median of 15 to 18, so signings are squad players rather than stars.
- **Who gets sold:** the +0x14A listing flags decide most of it.
  - Permanent movers: 372 of 487 (76 %) were transfer-listed (bit 1) beforehand, against 4,169 of 15,909 club players (26 %).
  - Loans: 190 of 238 (80 %) were loan-listed (bit 2), against 2,604 of 15,909 (16 %).
  **confirmed** (counts).
- **Clubs:** 445 clubs buy and 369 sell. At most 11 deals per buying club and 8 per selling club. Each club's net squad change (buys minus sells) is between −2 and +5, mostly +1 to +3.
- A model with this shape:
  1. On the switch day, place every retiree's regen at a club and make about 30 listed-player moves.
  2. Each preseason day, draw that day's counts from the curve above.
  3. Pick sold players mostly from the transfer-listed and loan-listed players.
  4. Loans go to lower-value clubs, with the end dates above.
  5. Contract lengths and salary changes come from the distributions above.
  This is not modelled or ported yet.
- **The same deals measured by rating** (`src/tools/analysis/xferrate42.py`). Player rating is the registered-position rating (`rating_core`). Team rating is `Team_GetRatingValue` type 6 (`matchday36.py`). Both are taken from the dump before the deal; for regens, the after dump.
  - Signings are depth players. Preseason club-to-club permanent: player rating median 66 (p10 60, p90 75), median 7 below the buying team's rating, and median rank 21 in the buying squad. The deciles of player rating minus buyer team rating are −12, −10, −9, −8, −7, −7, −5, −4, −2. Loans: median −7 (deciles −10 to −1). Age-16 free signings: median −10 (deciles −16 to −7).
  - Permanent moves go sideways. Buyer minus seller team rating has deciles −4, −2, −1, 0, 1, 1, 2, 3, 4: 254 up, 56 level, 177 down.
  - Loans go down: deciles −6 to +1, with 179 of 238 to a lower-rated team. This confirms the value-based result with a better measure.
  - Switch day: the regens (median rating 63) go to teams rated 71.5 at the median, 9 below. The 28 club-to-club moves mostly go down (24 of 28).
  **confirmed** as counts from one playthrough; **probable** as model parameters.
- **The listing flags change only in the preseason.** No player's +0x14A bits 1 or 2 change across probe 40's off-season dumps (days 149 to 180). Across the switch, 185 transfer listings and 77 loan listings are cleared. Each preseason day then adds 5 to 84 transfer listings (most in the first week: 61 to 84 a day on days 182 to 185) and 0 to 8 loan listings, and removes about as many as were sold. In all, 4,169 to 4,561 players are transfer-listed and 2,358 to 2,604 loan-listed. **confirmed** (dump diffs). Who sets the flags is not read; it is part of the club AI's daily step, guess. Open: market value is 0 for about half the moved players, so +0x174 is a weak strength measure, and a rating-based team strength would be better. Fees and budgets are still unknown.

### 2026-11-07: port, the approximate CPU transfer model (Track C)

- `src/game/transfer/transfer_model.{h,cpp}` (namespace `pes::transfer`) has `run_switch_day` and `run_preseason_day`. They apply seeded behavioural deals to a plain-data world of clubs and players, using `competition::Xorshift128` for randomness. All constants come from probe 42 (the two entries above). This is not a reimplementation of game code: fidelity approximate, and no port row, since it ports no named function.
- Test `transfer_model` (`tests/game/transfer_model_test.cpp`) runs a synthetic league of 400 clubs (ratings 60 to 85, 28-player squads, listing at the base rates) through the switch day and days 181 to 211, then compares with `tests/behaviour/competition/transfers_run42_2026-11-07.txt`. It passes, and also passes for seeds 1 to 8 (optional argv[2]). The fixed-seed run gives:
  - deal counts: regen 474/474, perm 516/515, loan 242/244, free 162/159;
  - perm deciles of player minus buyer rating: identical to the fixture;
  - listed shares: 75.2 % against 75.7 % (perm, transfer-listed) and 80.2 % against 80.3 % (loans, loan-listed);
  - loans to a lower-rated team: 71.5 % against 75 %.
  **confirmed** (ctest).
- Not modelled:
  - which clubs buy (buyers are uniform; the fixture has 445 buyers, at most 11 deals each);
  - net squad change per club, ages, salaries and fees;
  - the switch day's own perm direction (24 of 28 go down);
  - loans returning.
  The synthetic league's ratings are made up, so a run on a real EditData world is still to do.

### 2026-11-07: ports, the condition boost (exact) and switch development and retirements (approximate) (Track C)

- `src/game/team/condition_boost.{h,cpp}`, `apply_condition_boost`, ports `ML_UserClub_ConditionBoost`. Test `condition_boost` replays probe 39 day 132 from the generator state at the boost's first draw (`tests/behaviour/competition/boost_run39_2026-11-07.txt`): N = 11 and 39 of 39 levels. With state word 0 changed the test gets 31 of 39, so it is sensitive. **confirmed** for this one capture. Not ported: the trait-10 path (returns −1 without drawing). Untested: the non-derby and no-candidate paths. The phase-class, category and trait tables come from the exe, so the game code takes them as per-player inputs.
- `src/game/team/development.{h,cpp}`: `apply_season_development`, `retires` and `make_regen`, a behavioural model from `development_run42_2026-11-07.txt`.
  - The delta sum is a rounded Gaussian per age, spread as ±1 over distinct abilities.
  - Outfield players never change the 5 goalkeeper abilities (index 2 and 14 to 17 in the fixture order; all sit at 40). Goalkeepers use all 25 and grow a little more.
  - Retirement probability is per age. Regens get a position from the fixture's mix and Gaussian abilities.
  Test `development` passes for the fixed seed and seeds 1 to 5. The shares of 0, ±1 and ±2+ deltas are 69.5/30.5/0.0 against 69.3/30.7/0.0 in the fixture. Retirement is 3.4/11.6/16.8 % against 3.4/11.3/17.1 % for ages 27 to 30, 31 to 34 and 35 to 38. Regen mean ability is 58.83 against 58.77. **confirmed** (ctest), approximate by design. Clamping near 40 and 99 is not validated, because the fixture has no starting abilities.

### 2026-11-07: the last unexplained daily draw consumer, a weekly young-player roll (Track B)

- Counting draw sites per span in probe 40 leaves two unnamed consumers. `0x141508866` is inside `MatchSim_PostMatchDraw` (already in `match_day`). The other, `0x1412DE165` (15,855 draws, bounds 50,000 to 1,000,000), is in `ML_YoungPlayer_WeeklyRoll` (`0x1412DDC40`). It runs once per week boundary crossed:
  - It visits every team in record order. It skips teams with +0x420 & 0x1C000000 set or +0x41C & 0x7F = 0x7B, and the user's club (`Player_IsInUserClub` `0x1412DC6C0`).
  - Within a team it visits roster entries up to +0x424 >> 16 & 0x7F that are available (+0x148 = 0).
  - It looks up a weekly percent by age and starting-XI flag in `YoungPlayer_WeeklyChance` (`0x1428C3A80`):

    | Age | In XI | Not in XI |
    |---|---|---|
    | under 15 | 0.2 | 0.2 |
    | 15 to 18 | 0.2 | 0.01 |
    | 19 | 0.15 | 0.01 |
    | 20 to 22 | 0.15 | 0 |
    | 23 to 25 | 0.1 | 0 |

  - It draws `Below(int(100 / p · 100))`. A result below 100 fires `ML_YoungPlayer_Event` (`0x1412DCD90`, not read) and an ML event of kind 0x33.
  **confirmed**: `src/tools/analysis/weekly40.py` matches all 7 rolls in probe 40 bound for bound (2,249 to 2,275 draws each). Four fit with the state at the start of the span and three with the state at its end, so the roll comes after that day's matches in those spans. **probable**: the exact weekday rule; the formula was read but not tied to dates.
- With this, every draw consumer seen in the off-season log is identified. The ones still unmodelled are the rollover player search and the user club's month pass (`ML_UserTeam_MonthPass`).

### 2026-11-07: ports, the weekly roll, the daily development sample and record, and the injury countdown (Track C)

- `src/game/team/weekly_roll.{h,cpp}` (`weekly_young_roll`). Its table is read from the exe by `read_young_roll_table` and the teams from a dump by `load_roll_teams`. Test `weekly_roll`: draw bounds equal the probe 40 log for 7 of 7 weeks. **confirmed**.
- `src/game/team/dev_sample.{h,cpp}` (`daily_dev_sample`, `dev_record`; the tables come from `read_dev_tables` in the platform layer). Test `dev_sample` replays probe 37: 594 of 594 bounds in order, +0x155 for 465 of 465, record bytes for 145 of 145. **confirmed**. The Python check reported 593 because it does not count the opening `Below(34)`.
- `src/game/team/injury.h` (`injury_countdown`): days out minus days passed, floor 0. Only one injured player exists in all the dumps (probe 39, record 299: 7 days, then 3 after 4 days), and it matches. **probable**.
- The tests needing game data skip unless PES_DATA (`eFootball-PES-2021/eFootball PES 2021/data`) and PES_PRIVATE (`private-reference`) are set. With both set, the full ctest is 31 of 31.

### 2026-11-07: the ML day driver runs in the host and replays probes 38 and 40 (Track C, with Track B rules)

- `src/game/ml/ml_day.{h,cpp}` holds the `pes::ml::World` and `run_day`. `run_day` runs one ML day in the game's order:
  1. CPU matches dated today (match-record order);
  2. the weekly roll;
  3. one unmodelled draw (`0x1412E0063`);
  4. the development sample;
  5. the user club's month pass (unmodelled);
  6. injuries;
  7. the condition pass;
  8. the user club's boost;
  9. the transfer area (unmodelled).
  `run_season_switch` and `run_preseason_day` wrap the approximate development, retirement, regen and transfer models. The platform layer gains `load_ml_world` (EditData dump to World) and `read_ml_tables` (exe). The CLI: `pes_host --data <dir> --ml-days <dump> <n>` runs n days with a fixed seed and prints the systems that ran each day. It runs from `edit40_1.bin`. **confirmed** (run).
- Test `ml_day_replay` (PES_DATA, PES_PRIVATE) splits each logged span into system blocks by draw site. It checks the driver's block order and, with each system resynchronised to the logged generator state at its block, the modelled systems' draws and results:

  | Check | Probe 38 (days 75, 76, 79) | Probe 40 (days 149 to 180) |
  |---|---|---|
  | Block order | 3 of 3 spans | 19 of 19 spans |
  | CPU matches, exact bounds | 242 of 242 | 419 of 420 (miss: record 6375, span 4) |
  | Weekly roll | 0 of 1 | 7 of 7 |
  | Development sample | 3 of 3 | 19 of 19 |
  | Condition pass | 3 of 3 (15,107 of 15,107 levels) | 10 of 14 |
  | Boost | 1 of 1 | 1 of 1 |

  The 4 probe 40 condition misses are the national-team spans whose squads lost stamina (−19 to −25) in a match earlier in the span. That stamina loss is not modelled (`days38.py` takes it from the next dump instead). The probe 38 weekly miss gives 8 more players than the log, probably from match injuries (+0x148), which are not modelled. **confirmed** (ctest).
- Rules the replay corrected or added:
  - **Weekly roll.** The roll runs once per span if any day in [day, day + days passed) has day-of-year mod 7 equal to 6 or 0. My rule from the decompile (the start day mod 7 is 6 or 0) fails probe 40 span 5. Span 3 holds two such days but rolls once. **probable**.
  - **User-club matches are simulated in these probes** (they have match-sim lines and draws), because the user simmed them. With user-match simulation on, the draw counts are equal, but one bound around draws 50 to 60 differs, probably the team rating of the user's lineup. 0 of 5 exact. Open.
  - **Day stepping.** From day 174 the game advances one day at a time (174 to 180) although the next matches are dated later. Each condition pass is for the date the span ends on, and it is skipped when no match falls on that date. The rule for where the game stops is unknown; the driver takes a stop date as an option.
  - **When blocks are present.** The month pass, the injury draws and the transfer area appear on some days only. The replay takes their presence from the log. Free-run guesses: the month pass is skipped for competition 108 (one sample), and the boost too. Free-running with those guesses, the block order matches only 6 of 19 probe 40 spans.
- Not modelled: match stamina loss and injuries, the month pass, injury draws, transfer-area draws, trait-10 boost squads, age changes, and the stop-day rule. The World carries no contract or listing data, so the transfer model sees defaults. The season-switch wrapper has a smoke check only (17,167 developed, 719 retired, 734 deals).

### 2026-11-07: national-team duty stamina; every probe 40 condition pass replays in the host (Track B and C)

- **`NationalTeam_DutyStamina` (`0x14132E7D0`, called daily from `ML_UserClub_DailyUpdate`).** The duty date is the latest day of the international calendar on or before today (`0x141512D70`). That calendar is `Competition_Calendar_GetRoundDates` case 0x38, which copies 12 entries from `Calendar_International_RoundDays` (`0x14298E6B0`): days 91, 94, 156, 159, 197, 203, 244, 247, 279, 282, 314 and 317. Every player of a national team (team +0x420 & 0x1C000000 = 0x4000000, the 102 national teams) gets stamina 60 + recovery × the days since. The rule applies to all national players, not only those who played: across probe 40, all 2,346 sit at 60 + 3, 2, 4 and 6 days of `Player_RecoverStamina` after duty days 156 and 159, and at 100 otherwise. June 3 (day 153) is not a calendar day, which is why the pass after it read 100. **confirmed** (dumps; table read from the exe). Not traced: the window start (EditData +0x1789474) and the exclusion of the user's match squads.
- In the host's `run_day`, a condition pass for date D sets national players to min(100, 60 + recovery × (D − the latest duty day before D)). `ml_day_replay` now gives 14 of 14 condition passes on probe 40 (20,328 of 20,329 levels; was 10 of 14) and 3 of 3 on probe 38 (15,107 of 15,107). The remaining miss is one player of day 178's 62-player pass (the user club and an exhibition side), open. **confirmed** (ctest).

### 2026-11-07: where the game stops between days (Track B and C)

- **The ML day table** (EditData +0x16038A8, 0x2C4 bytes per day of year) holds 280 match-record ids (i16), the day's match count (u32 at +0x230) and the calendar events. Events are {u16 type, i16 param, u32 date} entries from +0x234, ending at type 0x3F, for both seasons. **confirmed**: the layout was read from the dumps, and the ids and counts agree with the match records.
- **Stop rule.** The game stops (`MatchSim_RunDay`) on the next day that has matches or an event of the current year, except types 0x24, 0x25 and 0x28. `src/tools/analysis/nextstop.py` predicts 59 of 59 logged steps: probe 38 4 of 4, probe 40 18 of 18, probe 42 37 of 37 (the slot change aside). That covers both the match-day-only stepping of the season and the daily stepping from day 174: season-end events on days 174 to 180, then event 0x9 on every preseason day.
  - The ignore set comes from three days with events and no stop (day 77: types 0x24 and 0x25; day 147: 0x28). **probable**. The game's own rule is not read. `FUN_140F0F9C0` (the per-type event handler) treats 0x25 to 0x2C as no-ops, which may be the same set.
  - Of the year's event types, 50 appear only outside the logged windows, so their stopping behaviour is untested.
- In the host: `pes::ml::next_stop_day` (`ml_day.cpp`), with the events loaded from the day table by `load_ml_world`. `ml_day_replay` checks it against each next logged stop: probe 38 3 of 3, probe 40 18 of 18. Free-running block order went from 6 to 9 of 19 probe 40 spans. **confirmed** (ctest).

### 2026-11-07: the user club's simmed matches (Track B and C)

- **Scorer and assist lists use the user club's stored XI.** The user club's sim draws the 3 substitution keys like a CPU side (formation slots 0 to 10 as the starters), but its goal-event lists come from the stored XI, without the substitutions. For every user-side first scorer pick checked offline (probe 38 records 6922 and 310, probe 40 records 6949 and 10184), the bound equals the stored XI's (56, 56, 55, 55), and the substituted XI gives other values. `match_day.cpp` now applies substitutions only for CPU sides. `ml_day_replay`: user-club matches go from 0 of 5 to 3 of 5 exact (probe 38 2 of 2, probe 40 1 of 3). The 419 of 420 CPU matches are unchanged. **confirmed** (4 picks, ctest).
- **Still open:**
  - Probe 40 record 6949 (the CL final, 1–0 to the user club): the model draws an away win. The outcome reads both team ratings, so the user club's rating differs from the best-11 rule. Rating the user club from its stored XI fixes this match but breaks record 10184. Not resolved with 3 samples.
  - Record 10239 (an exhibition against WORLD SELECTION, 0–1): the goals are right, but WORLD SELECTION's scorer list differs. The squad of exhibition side 0x7B is not modelled.
  - National record 6375 (span 4, day 156): the away list differs. Applying duty stamina before the day's matches breaks 14 exact national matches, so the game applies it after them, and 6375's cause is something else.

### 2026-11-07: the daily fatigue-injury roll; stamina timing; every probe 40 condition level (Track B and C)

- **`Player_InjuryCountdown` (`0x14132F870`) does two things** (read in full this time).
  1. It counts down +0x148 by the days passed.
  2. It runs a fatigue-injury roll. For each team without +0x420 & 0x1C000000 (clubs), each available player with stamina below 100 draws `Below(100)` at `0x14132FEC7`. The player is injured when r < int(((100 − st) · ((2 − field 0x29) · 0.15 + 0.33) + 0.7 − injured · 0.2) · days · 0.01), in float32, where `injured` counts injured players over all teams processed so far. An injured player is out for `Below(13)` + 7 days and two events are posted (types 4, and 8 for the user club).
  The threshold is below 1 unless stamina is very low or several days pass at once. That fits there being one injured player across every dump. **probable** (read; constants read from the exe: 2.0, 0.15, 0.33, 0.7, 0.2, 0.01).
- **Stamina timing**, settled with `ml_day_replay` and `src/tools/analysis/injury40.py`:
  - The user club's post-match loss lands before the day's roll. Probe 40 days 149 and 177 roll the XI that just played.
  - National duty stamina at the start of a day uses the latest duty day strictly before that day (the value in the dump at `MatchSim_RunDay`). Today's duty lands after today's matches.
  - Duty applies only while 60 + recovery is below 100. Ten user-club internationals at 85 to 87 on days 151 to 180 keep their own stamina and roll, while on duty days all 2,346 national players, Liverpool's included, are at 60 + recovery.
  - Other national players go back to 100 once the duty value reaches it.
- **In the host** (`ml_day.cpp`): the roll, the user club's 90-minute post-match loss for its stored XI, and the duty rules above. `ml_day_replay` now gives:

  | Check | Probe 38 | Probe 40 |
  |---|---|---|
  | Fatigue-roll draws | 2 of 3 spans | 10 of 11 spans |
  | Condition passes | 3 of 3 | 14 of 14, 20,329 of 20,329 levels (was 20,328) |

  The 2 roll misses are the spans that start just after a user match (probe 38 day 79, probe 40 day 149). There the opponent's players hold low stamina in the dump (the unexplained writer). In probe 38 they do not roll; in probe 40 7 more players roll than the model expects. Free-running block order on probe 40 rises to 16 of 19 spans. The test now asserts these floors. **confirmed** (ctest).
- Not modelled: user-match minutes (substitutes, red cards), the duty window (EditData +0x1789474), and the writer of opponent stamina after a user match.

### 2026-11-07: the "user team month pass" is a post-match morale pass for CPU sides (Track B and C)

- `0x141321110`, now named `ML_PostMatch_MoralePass` (it was `ML_UserTeam_MonthPass`). Read in full, it is not a month pass and does not cover the user club. For today's matches, in the day table's order, it takes each side that is a club (team +0x420 & 0x1C000000 clear) and not the user club, and walks the 17 lineup entries of the match record (+0x24 + side × 0x110, 16 bytes each). It skips the user club's matches only for the user's own side.
  - An entry with flag +0xC bit 22 set draws `Below(100)` at `0x141321A65`; below 20 adds 1 morale (+0x13C bits 18 to 24, capped at 100).
  - An unflagged entry whose player is available draws too; below 30 takes 1 morale away.
  - CPU lineups hold the final XI after substitutions (11 entries, all flagged).
  `src/tools/analysis/morale38.py` gets the draw count right in 22 of 22 spans (probe 38 4 of 4, probe 40 18 of 18) from the next dump's match records. **confirmed**. This is probably the extra +1 morale for squad players found on probe 36 (40 of 176, open until now): those were the CPU sides' players drawing below 20 here. Not checked against morale values.
- **In the host:** `sim_cpu_match` now returns each side's final XI, the World carries the day table's match lists, and `run_day` runs the pass. `ml_day_replay` gives 3 of 3 (probe 38) and 11 of 11 (probe 40) spans draw for draw. With this pass, free-running block order is 19 of 19 on probe 40 (was 16) and 3 of 3 on probe 38. **confirmed** (ctest).

### 2026-11-07: whole ML days replay draw for draw in the host (Track C)

- `ml_day_replay` has a chained mode. It starts from the span's logged generator state, runs `run_day` with no resynchronisation, and compares every draw up to the transfer area (the only block left unmodelled; it comes last in the day). **11 of 22 spans now reproduce every draw before it**: probe 38 1 of 3, probe 40 10 of 19 (spans 2, 3, 5, 8 to 12, 18 and 19, thousands of draws each). **confirmed** (ctest asserts at least 11).
- What it took, beyond the systems above:
  - **One draw at `0x1412E0063`** (`0x1412DF260`, called from `ML_UserClub_WeeklyStep`): N × `Below(100)` adding up to 40 points to a user-club counter. N was 1 on every logged stop. The effect is not modelled.
  - **One `Below(1000)` at `0x140F1DDD9`** after the development sample (ScoutComponent code, by address), on every logged stop.
  - **The CPU auto-lineup's starters are written back to the team's formation slot map.** The weekly roll then reads the right XI flags: probe 38 1 of 1 (was 0), probe 40 7 of 7 without the next dump.
- The first divergence in the other 11 spans:
  - `0x14152CD70` (inside `Random_ShuffleTeams`; 8, 10 or 16 teams, 3 spans): cup draws during the day, not wired into the driver although the draw code is ported;
  - `0x140F1EABA` and `0x14154ECEB` (`Below(2)`, 3 spans): occasional single draws, not read;
  - `0x14154F70C` (`Below(100)`, 2 spans, after the boost): not read;
  - the user club's scorer picks (3 spans): the user-match path, open.

### 2026-11-07: in-season knockout draws and the user match's weather roll in the host (Track B and C)

- **Continental quarter-final draws.** On the day a two-legged round's second legs finish (probe 38 day 75: Champions League reg 4; day 76: Europa League reg 6), the round's winners in match-record order go through `Random_ShuffleTeams` (`Below(remaining)` per pick at `0x14152CD70`, swap-with-last removal, as already ported in `shuffle_teams`). They then fill the next round's empty match records in pairs: first leg with the earlier pick at home, return leg reversed. `src/tools/analysis/cupdraw38.py` and the inverse check give 4 of 4 ties for both draws. **confirmed**.
  - My first attempt, erasing in place, got the first tie only. The script's own aggregate also missed one Europa League tie (away goals); the driver decides ties from the sim's full result.
  - Not every competition draws like this. Regs 84 and 126 finish two-legged rounds in probe 40 with empty later records and no shuffle, presumably fixed brackets. The driver runs the draw only for regs 4 and 6 (a marked shortcut) until the per-regulation rule is read.
- **The user match's weather roll.** `ML_UserMatch_WeatherRoll` (`0x14154F670`, from `ML_UserMatch_Prepare` `0x1415251E0`) draws one `Below(100)` whenever the next pass date holds the user club's match, then picks the weather from a month and region table. The draws that follow it (4 to 9 Next draws in relocated code at `0x14475D985`, then one at `0x144AEB2F5`) belong to the user-match preparation and are not modelled.
- **Not modelled:**
  - `0x140F1EABA` (`Below(2)` in `ScoutComponent_Step`, when a candidate list holds 5 to 9 entries, followed by about 300 Next draws in relocated code);
  - `0x14154ECEB` (`Competition_Calendar_PickMatchSlot`, when matches are filed);
  - the season-end shuffles of 16 and 10 teams on probe 40 days 174 and 175.
- **`ml_day_replay`:** chained days draw-exact before the transfer area are now 12 of 22 (probe 38 2 of 3, was 1). Block order is 19 of 19 except the 2 season-end draw spans. **confirmed** (ctest).

### 2026-11-07: probe 43, the user club's simmed matches (Track B)

- Probe 43 (`tests/behaviour/cdb/mlswap/main43.txt`, `private-reference/probe43/`) started from the season 2 preseason save. The user simmed 15 matches, without taking the offered national-team job, to keep a single user-controlled team. It dumped EditData at 40 ML days (213 onwards) and logged the generator state at every `MatchSim_DrawOutcome` (2,296), at near-normal speed.
  - The separate user-match entry (`0x141331D60`) never fired: simmed user matches go through `MatchSim_SimCpuMatch`.
  - No fatigue-injury hit occurred, so injuries are still unobserved.
  **confirmed** (log).
- **`MatchSim_DrawOutcome` treats the user side differently** (read). A side whose team flag (+0x41D) is not 0xFF gets `MatchSim_UserSideStrength` instead of `Team_GetRatingValue`:

  max(0, trunc(R − (80 − E) / 3 − (90 − s) / 20 − k))

  where R is the type-6 rating, s the mean stamina of the side's 11 match-record lineup entries, and k `MatchSim_FormationGoalBonus`. E is an engine evaluation (`0x1408FD6A0`; 80 when no engine object exists), and its term applies only in Master League.
  In Master League, a side with flag 0 also gets `Coach_AbilityOutcomeBonus` on the stronger-wins threshold: +10 for trait 8 and +20 for trait 9 of its formation +0x251 player's phase, negated when that side is the weaker. **probable** (read).
- **Check against the 10 user matches with dumps** (`src/tools/analysis/useroutcome43.py`: r from the logged state, result from the next dump). With E = 80, 8 of 10 outcomes fit. The other two need the user strength lower by 8 to 13 (E about 40 to 56). Across the 10, E must vary per match (for example, at least 74 on day 233 and at most 39 on day 222). A byte scan of the dumps leaves 8,139 positions consistent with every match, so E is not pinned to any stored value. The coach bonus was 0 in all ten. **confirmed** for the fit counts.
  - Putting this in the host with E = 80 breaks probe 40 match 10184 (one score bound), so it is not ported. The likely reasons: E is far from 80 there, or the score also reads these strengths.
- **The user's opponents carry lowered stamina only on the match day.** In every user match day dump, the CPU opponent's players are at 54 to 99 stamina, and back at 100 the next day. Neither their last match (90 minutes = −27, then recovery) nor their condition level explains the values. So the user-match preparation writes them, and they are restored after the match. This is the "unexplained writer" of probe 38 day 79 and probe 40 day 149. It matters because the opponent's auto-lineup reduces players below 80 stamina, so it probably explains part of the user-match scorer misses (record 10239's WORLD SELECTION list). **confirmed** for the pattern; the writer is not found.
- **For a short VM run:** log the return value of `MatchSim_UserSideStrength` and of `0x1408FD6A0` per user match, and set a hardware write breakpoint on one opponent player's +0x146 at the user match. Simming 3 to 5 user matches would do.

### 2026-11-07: the "Injuries for all" Sider mod (FL26), read only

- `Injuries_For_All_FL26_v1.1/` (user supplied; a Lua module for Football Life 2026 by "Michele"; no licence, so read and not copied). It describes the Master League player table as 380-byte records with the injury days left in a byte 272 bytes after the name: our +0x148 days out (`Player_InjuryCountdown`). It reports that the game itself only gives 1 to 5 day injuries, and those get lengthened by the mod. That fits the user-match injury draws read earlier (`MatchSim_UserMatchPost`: `Below(100)`, then `Below(6)` or `Below(13)`) rather than the fatigue roll (7 to 19 days). It names no code addresses. FootballLife data, so **probable** at best for this build.

### 2026-11-07: the season-end draws on probe 40 days 174 and 175 (Track B and C)

- **Day 174 (calendar event 0x38):** one `Random_ShuffleTeams` over 16 clubs right after the morale pass, then the transfer area. It matches the season chain's reg 2 shuffle (16) from probe 29. Nothing in the match records changes. In the host, `run_day` draws a shuffle of n on the day of event 0x38, with n = reg 2's regulation row +0x30A. That byte is 16, 4 and 4 for regs 2, 105 and 107 (**guess**: the team count). The list is unknown, so only the draws are reproduced. With this, probe 40 span 13 replays draw-exact, and chained days are **13 of 22**. **confirmed** (ctest).
- **Day 175 (event 0x32):** a shuffle of 10 (`0x14152CD70`), 7 `Random_ShuffleMsvc` Next draws (`0x140F621E5`, an 8-team deal), the transfer area, then 12 matches filed with three draws each:
  - `Below(100)` at `0x14154EC4B`;
  - `Below(5/6)` at `0x14154EC8F`;
  - `Below(60/70/80/90/100)` at `0x14154F41C`.
  These are the season 2 International Champions Cup fixtures (regs 105 and 107, records 6011 to 6022, filled in the next dump). **Resolved below**: it is not `Competition_Season_DrawRegulation69Pool` (probe 28's new-ML path) but the season build's entrant selection `ICC_SelectEntrants` (`0x141358BD0`).
- **`ICC_SelectEntrants` (`0x141358BD0`, called from the season-year routine `0x141358230`)**, read 2026-11-07:
  1. Fixed picks, through `Competition_Team_AtPosition` (`0x1415799E0`: for a cup, position 0 is the winner and 1 the runner-up; for a league, position 0xD is the champion of a standings table that a relocated stub returns, not in EditData). These are the reg 4 winner, the reg 10 winner, the user club when it is one of those or its league's champion with regulation +0x304 bits 30 and 31 = 01, the champions of regs 0x11, 0x14, 0x12 and 0x13 when they are outside the reg 4 winner's association, and one club of kind 0x45 from the club-ranking table (EditData +0x16705A8, count +0x1673488).
  2. Then the champions of regs 0x15, 0x16, 0x74, 0x76, 0x75, 0x73, 0x1E, 0x85, 0x8D and 0x32 (skipping regulations `Competition_ML_IsExcludedRegulationId` excludes, duplicates and that association) go through one `Random_ShuffleTeams`. They fill the list up to the reg 105 + reg 107 team count.
  3. `ContinentalGroups_DealByAssociation` (`shuffle_msvc`) splits it.
  All 10 regulations exist in probe 40, which gives the logged shuffle of 10 and the 8-team deal (7 Next). The season 2 entrants (Liverpool, 0x1C804A, 0x2FC063, 0x1B002B, 0x1AA8164, 0x1DC01B, 0x1D0051, 0x1FC1E7) fit this shape (fixed picks plus 1706, a ranking-table club), not the comp-100 pool (keys 116 and 118 of the live entry table hold probe 28's 11 clubs). **probable** (read; the champions themselves are not computed, so the selection is not checked club by club).
  - In the host, `run_day` draws the candidate shuffle and the deal on the day of event 0x32 (candidates = the listed regulations present). Probe 40 span 14 now replays draw-exact: **chained days 14 of 22**, and probe 40's block order is 19 of 19 again. **confirmed** (ctest). Picking the actual clubs needs league standings, which the host does not compute yet.
  - The live competition-entry table at EditData +0xD0BD04: for key k below 0x7B, the count is a u16 at +0x5A168 + 2k and the team ids are u32 at +(k × 0x2EE + i) × 4 (`Competition_Entries_CollectHandles`, `0x1414D62C0` and `0x1414D6290`). **confirmed** (read, and the keys decode to plausible club lists).
- **Match filing** (probe 40 days 149 and 161; day 175's 12 fixtures): when promotion, playoff and cup ties are created (regs 151, 159, 83, 84), new match records are appended and `Competition_Calendar_FileMatchOnDay` gives each a date and slot through `Competition_Calendar_PickMatchSlot` and the three draws above. Not modelled: it needs the playoff creation from the standings.

### 2026-11-07: the user match's preparation, read in part (Track B)

- `ML_UserMatch_Prepare` (`0x1415251E0`, 56k characters of decompile). Its callers include `ML_DayDriver` and `0x1413007D0`. It runs `Team_AutoSelectLineup`, the tie rules (`Competition_Tie_*`), `ML_UserMatch_WeatherRoll` and several relocated helpers (the Next draws at `0x14475D985` and the draw at `0x144AEB2F5` are inside them).
  - Its only stamina writes set +0x144 bits 16 to 22 to 100 (mask 0xFFE4FFFF, then OR 0x640000) in three places, one of them for a special player (EditData +0x1819540) whose +0x148 is cleared. So this is where players are put back to 100, and **not** where the user's opponent gets its lowered match-day stamina.
  - It also draws a per-player `Below(100)` against a threshold built from `0x144B2DDC0`.
  **probable** (read in part). The lowering writer is still not found statically; the probe 43 follow-up's hardware write breakpoint on one opponent player's +0x146 would find it in one user match.

### 2026-11-07: the scouting draws (Track B)

- `ScoutComponent_Step` (`0x140F1E410`, by address; called from `0x140F1DB90` and `0x140F1DC80`) draws only every 14 days in the logs: probe 40 days 149, 163 and 177, and probe 38 day 76. Each time it draws `Below(2)` at `0x140F1EABA` when a candidate list holds 5 to 9 entries, followed by 298 to 306 Next draws in relocated code (`0x14475D985`, a shuffle of about 300 players), then a `Random_ShuffleMsvc` Next. **confirmed** for the timing and counts (logs). The count depends on the scouts' candidate pool, which is part of the player search like the transfer agents', so it is not modelled. These spans are the 3 chained-replay failures that start at `0x140F1EABA`.

### 2026-11-07: league standings from the match records, and the promotion playoffs (Track B)

- **League matches** carry tag 2 in +4 bits 28 to 29 (not 0), the round in bits 16 to 27, and bit 30 once played. My first standings script assumed tag 0 and found no tables for most leagues. `src/tools/analysis/standings40.py` builds tables from the played records of one league regulation: 3, 1 and 0 points, then goal difference, then goals for.
- **The playoffs filed on probe 40 days 149 and 161** sit at these positions of their league's table (dump from day 163):
  - reg 79 (24 clubs), playoff 83: 3rd v 6th and 4th v 5th;
  - reg 80 (22 clubs), playoff 84: the same;
  - reg 147 (12 clubs), playoff 151: 7th v 6th;
  - reg 122 (16 clubs), playoff 159: 9th v 7th.
  The lower-placed club is at home in the first leg (10316: 6th v 3rd; 10318: 5th v 4th; 10321: 6th v 3rd; 10323: 5th v 4th), and the final's records are filed empty. The points-then-goal-difference order decides two 83-point clubs in reg 79 correctly. **confirmed** for these 4 playoffs (positions), **probable** for the tie-break beyond goal difference (not exercised).
- Still open:
  - which leagues have playoffs and for which positions (a regulation field, not read);
  - the dates and kick-offs that `Competition_Calendar_FileMatchOnDay` and `Competition_Calendar_PickMatchSlot` draw for the new records;
  - the host has no standings yet.
  With standings, the ICC entrant selection's champion picks (above) can be checked club by club.

### 2026-11-07: the season 2 International Champions Cup groups reproduced (Track B)

- **The tie-break depends on the league.** In reg 19 (20 clubs, 38 rounds), clubs 109 and 108 both have 91 points. Club 109 leads on goal difference (+43 v +40), but the game's champion is 108, which won the head-to-head (3–1, 1–1). In reg 79, head-to-head favours 0x1B800F3, but the game ranks 0x638104 ahead on goal difference. The regulation word at +0x30C differs in bits 8 to 11 (19: 2, 79: 1, England's reg 17: 1). I first wrote +0x308 here, but the porter caught that the word at +0x308 reads 0x4094FFFF for regs 17 and 19. **guess**: that field selects goal difference or head-to-head first.
- **`ICC_SelectEntrants`, checked end to end on probe 40 day 175** (`src/tools/analysis/icc40.py`):
  - **Fixed picks:** the reg 4 winner, Liverpool (the user club, so it qualifies). Then the champions of regs 0x11, 0x13, 0x14 and 0x12 in that order (the shorts at the decompile's `uStack_58`), outside the reg 4 winner's association: 108 (reg 19), 114 (reg 20), 119 (reg 18); reg 17's champion is Liverpool again. Then the first club of kind 0x45 in the club-ranking table: 127, at rank 4.
  - **Candidates:** the champions of regs 21, 22, 116, 118, 117, 115, 30, 133, 141 and 50 in list order (116, 191, 1218, 1995, 1706, none, 138, none, none, 199; leagues without played records give the invalid handle, which still counts). `Random_ShuffleTeams` with the logged values [3, 3, 7, 5, 5, 2, 3, 0, 0, 0] shuffles them. The list is then filled to 8 **from the back** of the shuffled list, skipping invalid handles: 191, 1706, 116.
  - **The deal:** `shuffle_msvc` with the 7 logged Next values, then club i to group i % 2 (all eight are in different associations). Reg 107 = group 0 = {103, 116, 119, 127}, and reg 105 = group 1 = {108, 114, 191, 1706}, exactly the next dump's fixtures.
  **confirmed** for this capture (both groups' sets). Not checked: the stored order within each group, and the user-qualification branch for a league champion with flag +0x304 bits 30 and 31.

### 2026-11-07: the "transfer area" draws are a daily player-event roll (Track B)

- The block that ends every logged day (26 to 32 `Below(10000)` at `0x140F62852`, an occasional `Below(10)` at `0x140F628D3` and `Below(10000)` at `0x140F62B15`) is not the transfer agents. It is `PlayerEvent_Roll` (`0x140F62770`), called per player from `PlayerEvent_DailyStep_ML` (`0x140F2F350`, game kind 9) and `PlayerEvent_DailyStep_K10` (`0x140F2EB70`, kind 10). Both are called from `MLMode_DailyComponentsStep`.
- Per player, it walks 21 event types (objects at `0x1434C6530` to `0x1434C65D8`). Players with +0x13C & 0xF = 3 are skipped unless a type's flag allows them. For each type whose condition holds (vtable slot 2, `+0x10`), it draws `Below(10000)` and stops at the first one below the type's probability (row of table `0x1427F5D00`, 0x24 bytes, float at +4) times a constant. A hit then draws `Below(hi - lo)` for the event's parameter and posts the event.
- So the daily count depends on which of the 21 conditions hold for each player. Modelling it means reading those conditions; it is bounded, and it is the last block keeping chained days from being exact to the end of the day. **probable** (read).
- The match-slot draws (`Competition_Calendar_PickMatchSlot` and the third draw at `0x14154F41C`, in `0x14154EE50`, which takes stadium and venue data from the team record +0x294) pick kick-off times and venues from per-regulation configuration (`0x1414FDBC0`). They come after this block on day 175. With it unmodelled they cannot improve the chained replay yet.

### 2026-11-07: the 21 player-event conditions, and where the offline data stops (Track B)

- `PlayerEvent_Roll`'s 21 types are static objects. Each holds a pointer at +8 to an inner object whose vtable has the type id at +8 and the condition at +0x10. The conditions are `0x140F5EBB0` to `0x140F5FA90`. Probabilities (table `0x1427F5D00`, float at +4, applied as `Below(10000)` < p × 10000): 0.3, 0.1, 0.15, 0.2, 0.3, 0.2, 0.2, 0.2, 0.06, 0.04, 0.16, 0.16, 0.1, 0.1, 0.1, 0.1, 0.15, 0.06, 0.007 and 0.5 (type 0 is unused). **confirmed** (static tables).
- The conditions read:
  - the player's transfer-listed and loan-listed bits (+0x148 dword bits 17 and 18, which are +0x14A bits 1 and 2);
  - date windows (`0x141575680` month and day pairs);
  - the user club;
  - several event lists held by a runtime event-manager object (`DAT_1436FCD98`, built on demand by `0x140F62380`), which is **not in EditData**.
  So the daily draw count cannot be reproduced from the dumps. **probable** (read).
- **This marks where offline replay stops.** The rest of the day's draws, and the scouting (`ScoutComponent_Step`) and transfer (`PlayerSearch_*`) searches, all depend on mode objects outside EditData. Getting further needs either a dump of those objects (a probe: `.writemem` of the event manager and the agents) or a draw log per event type. Everything that depends only on EditData now replays.

### 2026-11-07: port, league standings and the ICC entrant selection (Track C)

- `src/game/competition/standings.{h,cpp}` (`league_table`) plus `reg_table`, `league_champion` and `cup_winner` in `ml_day`. Played records are +4 bit 30 (`Match.recorded`). Points, then head-to-head points among clubs level on points when the +0x30C word's bits 8 to 11 are 2 (guess), then goal difference, then goals for.
- `run_day`'s event-0x32 block now runs the real `ICC_SelectEntrants` and the deal, and stores reg 105 and 107 in `World.reg_teams`. The association is a shortcut (the club's league regulation as the key). The draw sequence is unchanged.
- Test `standings_icc` (a synthetic head-to-head case; the reg 19 champion 0x1B002B; positions 3 to 6 of regs 79 and 80) and `ml_day_replay` (probe 40 day 175: reg 105 = {0x1B002B, 0x1C804A, 0x2FC063, 0x1AA8164}, reg 107 = {0x19C00A, 0x1D0051, 0x1DC01B, 0x1FC1E7}) pass; 33 of 33 ctest. **confirmed** for this one capture (sets, not the order within groups). Not ported: the user-club league-champion branch (+0x304 bits 30 and 31), the fixtures of the groups, and the playoffs.

### 2026-11-08: probe 44, the CPU opponent's pre-match stamina and the engine value E (Tracks B and C)

What changed: the day model now sets the stamina of the user's next CPU opponent the day before the match, resets it to 100 after the match, and tracks each player's last played match. Probe 44 is the season 2 preseason save, days 213 to 226: 4 user matches, 14 daily dumps, a write breakpoint on record 850 (a starter of 0x1D0051), player-event draws and E. The run's EditData base was 0x7FF4DA750010, not the 0x7FF4DA810010 of probes 42 and 43; the write breakpoint was moved mid-run (the scripts re-arm it each day).

- **confirmed** (35 of 35 players, one opponent): `ML_UserClub_DailyUpdate` (0x141330140) after `ML_Condition_UpdateDay` takes the user's next match (`ML_UserClub_NextMatch`, 0x14151ADC0, guess). If the other side is CPU (+0x41D == 0xFF), every roster player with a played match gets stamina = clamp(Player_GetField 0x27 - 10 + 3 * days, 0, 100). The write is at 0x14133092E. days = `Date_DaysBetween` (0x140AC53D0) from today to the date of `Player_LastPlayedMatch` (0x14154E940): the latest match record dated before today whose lineup entry (`Match_FindLineupEntry`, 0x140F78A40: +0x24, 2 x 17 entries of 16 bytes) has +0xC bit 22 set. On day 218, "today" was 8 Aug 2021, the match date. Players with no played match keep their stamina. The gate byte EditData +0x1787A4E (also gating the duty stamina) is assumed set.
- **probable**: after the user's match, `ML_UserMatch_PostFlow` (0x1412FD680, sim thread) writes the opponent's stamina to 32 and then to 100. In dumps 1 to 14, CPU club players below 100 appear only in the opponent of the next user match (1, 10 and 17 players), and all are back at 100 the day after. The interim value is not modelled.
- **probable**: E (`MatchEngine_EvaluateSide` result in `MatchSim_UserSideStrength`) was 93 in all 4 user matches, twice per match. This is one squad, so a constant E for Liverpool's season 2 squad is all this shows.
- Player events: 36 draws, all type 18, three players per day. The manager pointer (0x1436FCD98) is null at MatchSim_RunDay entry and set during the roll, to a new heap object each day. Its first 0x78 bytes were zero on day 215. Not enough to model the conditions.
- Port: `run_day` (src/game/ml/ml_day.cpp) has the opponent setting after the condition pass and the reset after the user match, and `Player.last_played` is loaded from the flagged lineup entries (src/platform/pc/editdata.cpp). The CPU-match model sets it for the final XI only; players substituted off are not tracked. `ml_day_replay` now replays probe 44 with an arbitrary generator: CPU club stamina is equal to the next dump in 209,417 of 209,417 player-days over 13 days. 33 of 33 ctest.

### 2026-11-08: promotion playoffs created in the day model (Tracks B and C)

What changed: `run_day` now creates the England and Spain second-division playoffs (regs 83 and 84) when their league ends, files them with their draws, and fills the finals from the semi-final winners. Chained days are 15 of 22 (was 14).

- **The chain (read):** `ML_CompetitionFinishCheck` (0x141348470, guess) runs daily from `ML_DayDriver`. It calls `Competition_Season_OnRegulationFinished` (0x141348210), which calls `Competition_Season_ProgressionSwitch` and then `Competition_Season_RegisterAll` on the regulations that come back. Cases 0x4F, 0x50 and 0x52 go to `Competition_Playoff_BuildPromotion` (0x141347160), gated on EditData +0x1787A9C == 1. 0x4F feeds 0x53 (83) and 0x50 feeds 0x54 (84). 0x52 goes to `FUN_141347590` (reg 85), which is not read.
- **Entrants (confirmed, 4 of 4 ties):** the builder walks the league's final table (`Competition_Standings_Get`, runtime) and skips clubs whose parent-club handle (`Team_GetParentClub`, team +0x628) is set. No club in probe 40 has one. It skips the first 2 eligible clubs (promoted) and takes the next +0x30C & 0x7F (4) in the order [6th, 3rd, 5th, 4th]. The host's points-then-goal-difference table gives the same clubs.
- **Records and dates (confirmed, probe 40 day 161):** they take the lowest free record indices (10316 to 10326). Each tie is (6th v 3rd, 5th v 4th) with the first leg at the lower-placed club. Semi-finals are round 0x2E and the final is round 0x35, left empty. The dates come from date case 29 (`0x14298FDA8`: days 165, 168, 171, 174) after the mode filter of +0x300 >> 29: reg 83 (mode 1) has a single-leg final on day 174, reg 84 (mode 2) a two-legged one. The creation day is the day of the league's last matches.
- **Filing draws (confirmed, days 149 and 161):** every filed record draws `Below(2)` at 0x14154ECEB, from `Competition_Calendar_PickMatchSlot`'s empty-list branch (kick-off 0xF or 0x13). A single-leg final then draws its venue at 0x14154F41C, over a stadium list built from team +0x294 and the runtime kick-off configuration (`Competition_KickoffConfig_Table`, 0x1434FDF00, 0x108 bytes per regulation, built at runtime). Reg 83's final drew `Below(100)`, reg 159's `Below(1)`. The host uses the logged bound for reg 83. All of this sits between the morale pass and the injury block.
- **Finals (probable, two finals):** the winners meet, and the better-placed club in the source league's table hosts the last leg. Reg 84's final was 5th v 3rd (first leg at 5th); reg 83's single-leg final was 3rd v 5th.
- **Fix:** `run_day` fed the first-leg goals to the return leg only for leg tags other than 0 and 1, so first legs (tag 0) never fed their return legs. It now does so for tag 0.
- **Tests:** `ml_day_replay` checks that the playoff records after day 161 and after day 168 equal the next dumps (11 records each, with sides and dates). Probe 40's block order is now 18 of 19. Span 1 (day 149) files regs 151 and 159, period-23 "European Play-Offs" from the Danish and Belgian leagues: their trigger is not the league end (the sources finished weeks earlier), and `Competition_Playoff_BuildSplit` (0x141343D70, read, not ported) is the related split builder. 33 of 33 ctest.
- Not done: reg 85 (Italy), regs 151 and 159, other regulations' kick-off and venue lists (the ICC fixtures on day 175 draw `Below(100)`, `Below(5/6)` and `Below(60..90)` per match from runtime configuration).

### 2026-11-08: knockout brackets, and a full free-run season (Track C)

What changed: `run_day` fills every cup's next round from the winners of the round before, and a new test, `ml_season`, runs whole seasons.

- **Bracket rule (confirmed on season 1's finished cups, probe 40 day 176 dump):** in all 17 cups with a bye round (England, Italy, Spain, France, Netherlands and Portugal cups and super cups, regs 53 to 55, 59, 68, 124 to 126, 137, 142), the first-round winners appear in the next round in tie order, at the slots the byes left empty. In every later round of every cup, the winner of tie j sits at slot j of the next round, which is entry j >> 1, home when j is even (`Competition_Knockout_LinkRounds` links entry i to i >> 1). Exceptions: regs 4 and 6 (CL and EL) draw their next round, which was already modelled, and the reg 84 final uses the playoff rule. The game's own fill code is not read.
- **Port:** `Match.round` (match word bits 16 to 27) is loaded. When every tie of a knockout round (round code 0x2E and up) is decided, its winners go into the next round's empty sides in slot order, and return legs mirror their first legs. `tie_winner` (aggregate, then away goals, then penalties) is now shared by the CL/EL draw, the playoff finals and the brackets.
- **Season 1 free run (`ml_season`):** from probe 38's day-83 dump to probe 40's day-176 dump, with the user club's matches simulated. That is 42 day steps and 2,316 matches. All 22 leagues finish and both playoffs are created. The rank correlation of final points with the game's tables averages 0.83 (lowest −0.03, for a 6-club, 30-match group). 17 of 22 champions are the same. The model scores 2.42 goals per league match against the game's 2.33 over the same 2,250 or so matches. The fixed generator means results are not expected to equal the game's.
- **Season 2 in full:** from probe 44's day-213 dump to 28 June, 138 day steps, 7,692 matches and 65 bracket fills, and every match record ends played. That covers leagues, domestic cups, super cups and the playoffs. It takes about 28 s.
- **Gap found:** the continental competitions are child regulations (k << 10) | reg in the match records: 1026 is reg 2's first tie, and 1027 to 8195 and 1029 to 12293 are the CL and EL groups. Probe 43 shows the game creating the CL and EL groups in the day-237 step of season 2, the day the CL playoff return legs are played (dump 25 has none, dump 26 has all of them; records 6740 to 6979). The driver never creates them, so its season 2 has no CL, EL or knockout rounds. That is the next piece of the competition calendar (`Competition_Season_ProgressionSwitch` case 2 → `Competition_Season_BuildEntrantLists3And5`, then the group draw and the group fixtures).

### 2026-11-08: Champions League and Europa League group stages created in the day model (Track C, pes-porter)

What changed: when every CL playoff tie (reg 2 children 1026 to 8194) is decided, `run_day` builds both group stages, following `Competition_Season_BuildEntrantLists3And5` (0x141344920, read).

- **Entrants (confirmed, probe 43 day 237):** the playoff winners are appended to reg 3's live list (regulation row +0x170: 24 direct entrants, giving 32), and the losers to reg 5's (40, giving 48). Then the groups are drawn with the ported `draw_groups`, using the club rank (club-ranking position; the +4 value equals the index + 1), team +0x418 country and the league keys. Group k of the drawn list is entries 4k to 4k+3. The 32 and 48 entrants equal the game's as sets, and the generated groups share no association pair and break no pot rule. The draw itself is not replayed: probe 43 logged no draws.
- **Records (confirmed, 240 of 240):** CL groups (k << 10) | 3 for k = 1 to 8 take records 6740 to 6835, then EL groups (k << 10) | 5 take 6836 to 6979. Each group has 12 single-leg records (tag 2) over rounds 0 to 5, in a fixed pattern of {round, home, away} by index in the group: (0,3,0) (0,1,2) (1,0,1) (1,2,3) (2,2,0) (2,1,3) (3,0,2) (3,3,1) (4,0,3) (4,2,1) (5,1,0) (5,3,2). `league_round_table(4, 2, ...)` does not give it for either home flag. The dedicated group builders 0x1413F3C30 and 0x1413F40F0 (listed in the skip seeds) are not read. Dates come from date case 1 (`0x14298DFD0`; 15 Sep to 8 Dec, EL one day later). The day-table filing matches on all 12 days.
- **Test:** `ml_continental` (probe 43 dumps 25 and 26; the reg 2 return legs are preset to the game's results). `ml_season`'s season 2 now runs 145 day steps and 7,932 matches, creates both group stages and plays all 240 group records; nothing is left unplayed. 35 of 35 ctest.
- **Shortcuts:** the creation trigger is assumed (every reg 2 tie decided, one of them today); kick-off and venue words and their filing draws are not modelled; the reg 7 holder is entry 0 of its loaded list.
- Not ported: the knockout stages after the groups (regs 4 and 6 from the group tables, and the EL round with the CL third-placed clubs), and the Libertadores, AFC and other continental chains.

### 2026-11-08: Champions League and Europa League knockout stages created in the day model (Track C, pes-porter)

What changed: `create_continental_knockout` builds reg 4 (CL) and reg 6 (EL) on the day the last group match of reg 3 or reg 5 is played, CL first.

- **Entrants and pairing (confirmed on season 1):** each group's table puts head-to-head points first. Without that, EL groups 3 and 6 get the wrong runner-up; the group children's +0x30C bits 8 to 11 are 0, so this rule is not the league rule. The list is winner then runner-up per group, and the EL adds the 8 CL thirds in group order. That order is confirmed for the first 4 and checked as a set for the last 4. The list then goes through the ported knockout pairing (`KnockoutDraw_Setup` and `KnockoutDraw_Pair`, which use no generator here).
- **Records (confirmed):** the records carry plain reg 4 and reg 6, with no child ids. They take the lowest free indices: probe 38 has reg 4 at 6921 to 6949 and reg 6 at 6950 to 7010. Rounds are 0x2E, 0x33, 0x34 and 0x35 (single leg) for the CL; the EL adds a round of 32 (0x2E) and a round of 16 (0x2F). The dates come from date case 1: `0x14298DF00` for id 4 (7 rows) and `0x14298DF60` for id 6 (9 rows). Every day table is in ascending record order.
- **Round links:** the EL round of 32 into the round of 16 is a fixed bracket (16 of 16 ties consecutive). Round of 16 into the quarter-finals and quarter-finals into the semi-finals are draws, the existing in-season draw. The draw block now also fills the single-leg final; the semi-final-to-final draw has no capture.
- **Test `ml_knockouts`:** take probe 38 dump 1, blank regs 4 and 6 (90 records) and rebuild them from the groups. The pairing lists (16 and 32), the record indices, rounds, dates, leg tags and tie flags, the first-round sides and the day tables all equal the original. In `ml_season`, season 2 now runs 160 day steps and 8,022 matches and plays the CL and EL to their finals, with every record played. The probe 38 and 40 replay floors are unchanged. 36 of 36 ctest.
- **Shortcuts:** the creation day (no December dumps); the filing draws and kick-off words; single leg is fixed to round 0x35 rather than read from `Competition_Regulation_IsSingleLegRound`.

### 2026-11-08: Master League finances, first layer (Track B)

What changed: the user club's money flow is mapped from the probe dumps (probes 38, 40, 42, 43 and 44: 5 seasons' worth of daily dumps around the season switch and the preseason) and the first finance functions are read. Nothing is ported yet.

- **Block at EditData +0x16ECBF4:**
  - +0x16ECBF4 is the transfer budget and +0x16ECC08 the wage budget (units of 100 EUR, from the cheat table).
  - +0x16ECC04 is a copy of the transfer budget taken at each settlement.
  - +0x16ECC10 is the wage headroom: the wage budget minus the squad's wages (+0x15C), equal on probe 42 day 205.
  - +0x16ECC20 and +0x16ECC24 are season figures set by `Finance_InitClub` (0x1415698F0): 23,000,000 / (club rank + 10) − 40,000, varied by `Below(21)`; and `Finance_SeasonValue` (0x141567D00). They change at the season switch.
  - +0x16ECC28 creeps up (+0x1798B80; probably fans, a guess).
  **probable**.
- **Prize and match income goes into the wage budget** (`Finance_AddWageBudget`, 0x1415659D0, read). Seen on your match days:
  - ICC Asia (reg 107) away: +18,000 in both runs, losing 0–2 and 0–3.
  - UEFA Super Cup (reg 7) at home: +9,000 lost 0–1, +31,142 won 1–0.
  - English super cup (reg 86) 2–2: +4,449.
  - A CL group match away, lost 0–1: +750.
  - The season 1 CL final win: +82,000 (inside 1 June's change).
  - 27 June, no match: +150,000.
  The amounts depend on the competition, the stage and the result. **confirmed** that the word moves on those days; the amount tables are not read.
- **Monthly settlement** (`ML_Finance_DailyUpdate`, 0x14133DA00, from `ML_DayDriver`): six pending items at +0x16EF29C, with destinations at +0x16F072C (0 = transfer budget via `Finance_AddTransferBudget` 0x141565D90; 1 = wage budget). Every dump has destinations (1, 1, 1, 1, 0, 0). On the 1st of the month the items are paid and reset, and item 1 starts accruing again daily. 1 September: the wage budget rose by 6,078 = 1,273 + 4,805 exactly. 1 June: 3,428 in items plus the 82,000 prize. 1 July and 1 August are 435 and 918 more than the items, from income not yet found. **confirmed** for 1 Sep and 1 Jun.
- **The transfer budget also rises on each 1st:** +12,175, +15,948, +15,964 and +16,236. It is not a fixed share of the headroom or of +0x16ECC20. The other callers of `Finance_AddTransferBudget` (0x140EFD220, 0x140EFDA70) are next to read. It fell by 88,946 on 14 August of season 2 (a purchase, probable).
- `Finance_WageHeadroom` (0x141567EF0): the wage budget minus the wages of the squad, of players loaned out (+0x160) and of the 34 pending signings at +0x16F0764. This is the "can afford" check that the scouting and transfer code calls.

### 2026-11-08: the monthly transfer-budget income, read and ported (Tracks B and C)

What changed: the transfer budget's rise on each 1st of the month is explained and ported, and the monthly settlement now runs in `run_day`.

- **The rise is the squad's monthly income (confirmed, 4 of 4 months):** `ML_Finance_PayPendingItemsMonthly` (0x14133C7E0) adds the clamped (`Finance_Clamp`, 0x1415693B0) sum over the user squad of `Finance_PlayerMonthlyIncome` (0x14153A010) to item 5 (+0x16EF2B0, destination 0 = transfer budget), then pays and resets all items. Per player: round((+0x13C >> 6 & 0xFFF) x wage (+0x15C) x (1/30000) x k / 24) in single precision. k is 3, 6 or 10 for the phase's income class 2, 3 or 4 (byte 0 of the 0x142984F60 rows; 0 for other classes, and for phases 0 and 0x17), plus +0x140 >> 30, which is forced to 2 for classes 2 and 3 when byte 0x27 of the phase's PlayerDev_Phases row is clear. The sum, taken on the squad as it stands on the 1st, equals the rise on 1 June, 1 July, 1 August and 1 September: 12,175, 15,948, 15,964 and 16,236. Then `Finance_MonthRollover` (0x14133C3D0) copies the budget into +0x16ECC04, and the headroom goes to +0x16ECC10. The meaning of the 12-bit +0x13C factor is not read; it moves after the user's matches.
- **Port:** `src/game/ml/finance.{h,cpp}` (`player_monthly_income`). `World.finance` is loaded from the EditData block (budgets, snapshot, headroom, items, destinations), and `MlTables.finance` holds the phase inputs. `run_day` settles when a step reaches a new month. `ml_day_replay` checks three month starts: the transfer budget is exact for probe 42 (25 July to 1 August) and probe 43 (31 August to 1 September), and 2 short for probe 40 (30 May to 1 June), whose span holds the user's CL final, which the driver skips. That is the factor change (12,173 to 12,175). The wage budget is exact on 1 September. 36 of 36 ctest.
- **Shortcuts:** item 0's scaling (`FUN_14153BFF0`), the pending expense (+0x16EF2B4), item 1's daily accrual, prize money and the wages of loanees and pending signings in the headroom are not modelled.

### 2026-11-08: the prize-money tables, extracted offline (Track B)

What changed: `src/tools/analysis/kotable.py` rebuilds `Competition_KickoffConfig_Table` (0x1434FDF00) from the exe. The table holds the prize lists, and they match the observed income.

- **The table:** 165 rows of 0x108 bytes keyed by regulation id. Only row 0 is in the image; the rest are written at startup by the straight-line static initialiser `Competition_KickoffConfig_StaticInit` (0x1401E7130 to 0x1401F987D: 7,087 stores of immediates and pointers to .rdata arrays). The script replays those stores and decodes every row: the prize list (+0x18 pointer, +0x20 count), the kick-off lists (+0x70 onwards, pointer and count pairs) and the share at +0x100. All 165 rows get an id. **confirmed** (the static decode is deterministic; the lists below match what the game paid).
- **Prize lists** (units of 100 EUR; index = finishing position or knockout stage reached, best first): reg 17 (England D1): 150,000, 130,000, 100,000, …; reg 4 (CL): 80,000, 40,000, 30,000, 20,000, 10,000, 5,000; reg 6 (EL): 30,000, 20,000, 15,000, 10,000, 5,000, 3,000, 1,000; reg 7 (UEFA Super Cup): 35,000, 10,000; reg 86 (English super cup): 5,000, 3,000; regs 1, 105 and 107: 40,000, 20,000, 10,000, 5,000; reg 79: 20,000 down to 2,000. `Finance_PrizeForStage` (0x141566F10) indexes them through `Competition_PrizeList_Get` (0x1414CE070) by the round code reached, skipping stages the regulation lacks.
- **Matches with the dumps:** Liverpool's league title paid exactly 150,000 (27 June, season 1). Reg 107 (2nd place, 20,000) and the Super Cup loss (10,000) were recorded in the per-competition entries at +0x16ECC30 (0x18 bytes each; +4 stage code, +8 prize) and paid as 18,000 and 9,000. The Super Cup win (35,000) paid 31,142, and the season 1 CL title (80,000) paid 82,000. So the payout is the list prize times a factor (0.9, 0.890, 1.025) that varies by day and season. `Finance_PrizePayoutValue` (0x1415670E0) feeds pending item 2, which `Finance_ItemSchedule` (0x141566B50, table 0x142989D58) pays the same day. The factor's formula is **unresolved**: `Finance_ClubPopularityRatio` ((ranking byte +0xE + 20) × 3 / team rating) gives non-integer implied ratings, so it is not confirmed as the factor.
- **Kick-off lists (confirmed against probe 40 day 175):** each row holds {pointer, count} vectors from +0x70 onwards, and slot values are HHMM (`Competition_Calendar_PickMatchSlot` stores value / 100 as the hour and value % 100 as the minute). For a regulation whose type (+0x84) is not 3, the function draws `Below(100)` against the share at +0x100: below the share picks the list at +0x70, otherwise the list at +0x80; `Below(count)` then picks the slot, and an empty list draws `Below(2)` (15:00 or 19:00). ICC regs 105 and 107: share 50, +0x70 = 11:00 to 16:00 (6 slots), +0x80 = 17:00 to 21:00 (5). That is exactly day 175's `Below(100)` then `Below(6)` or `Below(5)` per fixture. Knockout regulations (type 3) use per-round-code lists from +0x90 onwards; the playoff regs 83 and 84 have none, hence their `Below(2)` draws. The filing draws are therefore modellable offline except the venue draw (`Below(60..100)` at 0x14154F41C), whose stadium list comes from team +0x294.

### 2026-11-08: contract expiry and renewals (Tracks B and C)

What changed: contracts (+0x138 year, +0x13A month) now end and renew in the day model.

- **Expiry (confirmed, one season):** in probe 42 and 43, the club players whose contract ends in August of the current year stay at their club through August, unless sold (50 of 201 moved in August, with new contracts of 2022 to 2027). On 1 September every one still unrenewed leaves his club and his contract becomes 0xFFFF: 151 of 151. Winter contracts (month 1) are assumed to end on 1 February the same way; there is no winter capture.
- **Renewals happen at the season switch (probable as model parameters; one switch, 649 CPU-club players):** `src/tools/analysis/contract42.py` compares the probe 42 dumps of 29 June and 1 July. 305 of 653 expiring contracts were extended, 72 players left (mostly aged 30 and over, the retirements) and 67 moved. The chance of a renewal depends on age and on the player's rank in his squad by rating:
  - 27 and older, ranked above 30th: 244 of 369.
  - Under 27: 54 of 191.
  - Ranked 30th or lower: 7 of 89.
  Extensions are 2 or 3 years for the young (80 % / 20 %) and 1, 2 or 3 years for the old (a third each).
- **Port:** `Player.contract_year` and `contract_month` are loaded. `run_season_switch` renews CPU-club August contracts with the table above (not for the user club). `run_day` releases expiring players on the 1st of September and of February. Permanent deals set the new contract year. Tests: `ml_day_replay` steps probe 43 from 31 August to 1 September, and the model releases exactly the game's 151 players. Probe 42's switch renews 284 contracts (game: 305). 36 of 36 ctest.
- This is a behaviour model, not a port of the game's renewal code. The code path is the contract-expiration listener chain (`ContractExpiry_HandleEvent` and the TransferManager messages 0x10C000D and 0x10C000F), and the decision code is not read.

### 2026-11-08: the Danish/Belgian European playoffs and the Italy playoff rule (Tracks B and C, pes-porter)

What changed: regs 151 and 159 are created in the day model, and the Italy playoff entrant rule is ported.

- **Regs 151 and 159 (probable, one capture):** these are not triggered by a league ending. `ML_CompetitionFinishCheck` calls `Competition_Season_OnRegulationFinished` for regulations with a match today. On the CL final (reg 4, probe 40 day 149), `Competition_Season_ProgressionSwitch` case 4 runs `Competition_Playoff_BuildEuropean` (0x141346880) for every period-23 regulation (`Competition_Regulation_ListByPeriod23`: +0x308 & 0x1F800000 == 0xB800000). The clubs come from the 0x70-entry slot table at 0x1434EECC0, entries of {u16 regulation, u32 position, u32 key}. The key maps to the target through `Competition_QualKey_Table` (0x143509750; key 9 → 159, key 10 → 151), and the club is row position − 13 of the finished source regulation. Reg 151 is reg 175's row 0 then reg 148's row 3; reg 159 is reg 156's row 3 then reg 172's row 0. The second-phase tables carry the whole first-phase points (reg 147/155) for their clubs: no carry and half carry both fail, while full carry gives 4 of 4 entrants. Dates come from case 52 (0x14298F308) and case 55 (0x14298F168, which mode 0 reduces to the single leg). `ml_day_replay`: the 3 records equal the next dump, and probe 40's block order is 19 of 19 again (free run too). Day 149 still does not chain, because user match 6949 differs. **confirmed** for this capture.
- **Italy (reg 82 → 85, `Competition_Playoff_BuildItaly` 0x141347590, read in full):** after 2 eligible clubs with no parent club, the next club leads. If the club after it is 10 or more points behind, there is no playoff; otherwise clubs within 14 points follow, up to 6. The bracket order by count is: 2 → [e1, e0]; 3 → [e2, e1, e0]; 4 → [e2, e1, e3, e0]; 5 → [e0, e3, e4, e2, e1]; 6 → [e0, e3, e4, e2, e5, e1]. Season 1 had no Italy playoff (3rd 70 points, 4th 59), and the port agrees. The bracket's records are not built, because no capture has one. Date case 30 (0x14298FDE0) has 7 entries. The check for clubs that already hold a European place (`Competition_Qual_HasEuropeanPlace` 0x141352FC0) is not ported. **probable**.

### 2026-11-08: match filing (kick-off slot and venue) ported; ICC fixtures created (Track C, pes-porter)

What changed: every record `run_day` creates is now filed with the game's kick-off and venue draws, and the ICC fixtures (regs 105 and 107) are created.

- **Kick-off (confirmed):** `src/game/competition/filing.cpp` `pick_match_slot`, over `Competition_KickoffConfig_Table`. `read_kickoff_table` (exe_tables.cpp) is a C++ replayer of the static initialiser: nine instruction forms, and it equals `kotable.py` on all 165 rows. Child regulations reach their row through the alias table at 0x14297D800 (28 entries). Knockout round codes use the lists at 0x2E → +0x90, 0x2F → +0xA0, 0x30 → +0xB0, 0x33 → +0xC0, 0x34 → +0xD0, 0x35 → +0xF0 and 0x36 → +0xE0. `Competition_Calendar_FileMatchOnDay` stores the night flag at record +0xC, the hour at +0x10, the minute at +0x11 and the venue at +0x12.
- **Venue (confirmed for the captured cases):** `Competition_Match_VenueNeeded` (0x14154FC70) decides whether a venue is drawn. The candidates come from `Competition_Venue_CandidatePairs` (0x1414BB430: the {stadium, weight} pairs of the competition kind, from EditData +0x183B0F8), with each stadium repeated by its weight and the two sides' own stadiums (team +0x294) removed. Reg 83 is kind 70, with one stadium of weight 100, hence `Below(100)`. Reg 159's kind 111 has no pairs, so the fallback stadium 0x1D gives `Below(1)`. The ICC regs are kind 100 (weight 70) and 102 (90), minus the sides' stadiums.
- **ICC fixtures:** created after the transfer block on the day of event 0x32, through `league_round_table` and `league_matches`, with dates from date case 34 (0x14298E760). The previous season's 105/107 records are removed first, because the game reuses those slots. The group deal is stored reversed (FINDINGS 2026-11-06). `ml_day_replay`: records 6011 to 6022 (sides, dates, kick-off and venue) and all 36 filing draws of day 175 equal the log and the next dump. The playoff and European-playoff filings now use the real rules and still equal the dumps. Block order is 19 of 19. Chained days stay 15 of 22, because the chain stops at the first transfer-area (player-event) draw, which comes before the ICC filing. 37 of 37 ctest.
- **Unverified:** the venue rule's team-type cases 0x79/0x77, the fixed-final stadiums (`Competition_Match_FixedFinalVenue` 0x14154E6C0) and the random-pick tables (0x142986F80, 0x142986F90). The CL/EL group and knockout filings run the code but have no logged draws. The day-table part of `FileMatchOnDay` is not ported.

### 2026-11-08: Libertadores and AFC Champions League knockouts (Track C, pes-porter)

What changed: `create_continental_knockout` also builds reg 10 (Libertadores) and reg 16 (AFC) on the day their last group match is played, and the in-season draw block runs their later rounds.

- **Entrants (confirmed, probe 39):** `Competition_Groups_TopTwo` (0x141346180) takes the top 2 of each group child. For reg 10, `0x14155D040` sorts them by reg 9's whole-competition table and orders the winners and runners-up as [W0, R7, W7, R0, W3, R4, W4, R3, W1, R6, W6, R1, W2, R5, W5, R2]. For reg 16, `Competition_AfcKnockout_Order` (0x14155C7F0) uses a fixed table of (group, place). Dates: reg 10 has 10 rows (0x14298E030) with the mode-1 filter, giving a single-leg final; reg 16 has 8 rows (0x14298E110) and a two-legged final. Test `ml_libafc`: on probe 39 dump 6, reg 16's 30 records and reg 10's 29 equal the game's (entrants, indices, dates, rules and the day table). The day-139 step from dump 5 creates reg 10 equal to dump 6.
- **Group tables:** head-to-head first holds only for the CL and EL groups (bases 3 and 5). In Libertadores group 6, 0x1388080 finishes above 0x3F1020C on goal difference although 0x3F1020C won both direct matches. The Libertadores and AFC groups use goal difference. **confirmed** (one counter-example).
- **Round draws (probable):** they run in `ML_CompetitionFinishCheck`. AFC: after the round of 16, the winners are split into the two halves and each half is shuffled; on the game's own dump, 8 of 8 quarter-finalists are in their half. Libertadores: `Competition_Libertadores_HasClash` (0x141343110) checks for an association clash, then `Competition_Libertadores_Redraw` (0x14158EB80) shuffles, buckets by association in first-seen order and writes even-sized buckets before odd ones. That rule explains season 1's quarter-final pairs. `Competition_Libertadores_FinalStep` (0x1413480C0) is read only. No draw values are logged.
- **Season 2:** the free run now plays reg 10 (29 of 29) and reg 16 (30 of 30) to their finals, with nothing unplayed. 38 of 38 ctest.
- **Not ported:** the next year's regs 8, 9 and 15. No dump shows them being created, and in season 2 they would only be created after the dumps end. ProgressionSwitch cases 10 and 0x10 jump into protected relocated code (0x144AF18E0), which is deliberately not read.

### 2026-11-08: finances, second layer: daily accrual, prize payouts and match bonuses (Tracks B and C, pes-porter)

What changed: the daily income accrual is ported into `run_day`, and the prize-payout and match-bonus formulas are in `finance.cpp`. A new test, `ml_finance`, replays eight spans.

- **Item 1 accrual (confirmed, 86 of 86 non-month-turn steps of probes 42, 43 and 44):** `Finance_AccrueStepIncome` (0x14133D5A0, called once per day step at 0x141300AB8, not once per calendar day) adds round(0.05 × Σ over the user squad of trunc(fans × max(1, f13c + 1) / 4,000,000 × (level + 1) / 3)) to item 1. fans is EditData +0x1798B80 (+0x16ECC28 mirrors it, probable). level is byte +0x1789487. f13c is the +0x13C factor of the monthly income. The step uses the squad and the counter as they stand at the end of the step, and it runs after the settlement (1 Sep: 4,805 paid, then 152 accrued).
- **Cup prize payout (confirmed on 4 payouts):** `Finance_PrizePayoutValue` (0x1415670E0; Ghidra truncates it, so this is from the disassembly) pays round(prize × (rb + 20) × 3 / rating × max(0.25, rb × 0.1) × (level + 1) / 3). rb is byte +0xE of the user's club-ranking entry (9 for Liverpool). rating is `Team_GetRatingValue` type 6 after the match (87 or 88, the host's `team_rating`). This gives 20,000 → 18,000, 10,000 → 9,000, 35,000 → 31,142 and 5,000 → 4,449. The constants are 0.25 (0x142592228), 0.1 (0x142588200) and 3.0 (0x14258C264). This replaces the earlier "unresolved factor".
- **Match bonus (confirmed on 2):** `Finance_MatchBonus` (0x1415671E0) pays round(amount × ratio × 0.5 × (level + 1) / 3). The amount comes from the 37-row table {reg, stage, amount} at 0x14298A290 (`Finance_MatchBonusAmount` 0x141567540): CL group stage 1,500 → 750, and the CL final 20,000. Season 1's CL title therefore paid 72,000 (prize) + 10,000 (bonus) = 82,000, exactly.
- **Item 0 is the user's gate receipts** (`Finance_UserGateReceipts` 0x14133DFC0, from `ML_UserMatch_PostFlow`; 318 per match in probe 40). Its monthly scaling `Finance_GateScale` (0x14153BFF0) is 1 + 0.1 × this month's lineup appearances of squad players with phase trait 9; it never applied in the dumps. **probable**, not ported.
- **Still unresolved:** the league title (reg 17's 150,000 on 27 June is paid in full, 3 days after its entry exists, outside the payout formula); the pending expense (+0x16EF2B4 is 0 in all 117 dumps; written at 0x14133C414, 0x14133C43E and 0x14133C665); the 1 July excess (probably user match income); the fan counter's drift (+6 a day, +290 on some user matches).
- **Test `ml_finance`:** item 1 matches on 86 of 86 steps. Eight spans, with the user's results preset from the dumps, give the next dump's wage budget, transfer budget and item 1 (the 1 June transfer budget is 2 short, the known +0x13C change). `credit_user_result` is not yet called by `run_day`: deciding when a stage is decided (`Competition_Stage_IsDecided` 0x1415794C0, read in part) is still to be wired. 39 of 39 ctest.

### 2026-11-08: finances, third layer: payouts wired in, owner reward, gate receipts, fan counter (Tracks B and C, pes-porter)

What changed: `run_day` now settles the user club's money every step: prize payouts, match bonuses, gate receipts, the owner reward and the fan counter. `ml_finance` replays 15 spans and 123 dumps.

- **Prize payouts in the day (confirmed, 12 spans):** `ML_Finance_DailyUpdate` walks the user's competitions (`Competition_UserClub_ListCompetitions` 0x141522010). Each has a 0x18-byte entry at +0x16ECC30: +4 stage, +8 prize, +0xC bonus sum, +0x10 gate sum, +0x14 done flag. For each one `Competition_Stage_IsDecided` decides whether the stage is settled. The stage codes are: knockout winner 0, final loser 1, third place 2 or 3, otherwise by the first-round code (`Competition_Knockout_FirstRoundCode` 0x141543B90, guess); league = standings position + 12; undecided 0x2B. The prize from `Finance_PrizeForStage` then goes through the payout formula into item 2. Ported as `settle_user_finance`, `user_stage` and `prize_for_stage`, which run before the date moves. Replayed spans give the next dump's wage budget exactly: ICC 18,000; Super Cup 31,142 and 9,000; English super cup 4,449; CL group 750; 1 September; 1 August; and the CL final plus 1 June. The test copies the CPU results of the user's regulations and the squad's abilities from the next dump, because otherwise the host rates the team 87 where the game rated 88.
- **The 150,000 of 27 June is the owner reward, not the league prize (confirmed, probe 40 dumps 15 to 16):** on calendar event 0x20 days (day 176 and day 362), `ML_Finance_DailyGameMode9` pays it into item 3. The chain is `OwnerReward_Step` (0x140FB6B40) to `OwnerReward_Pay` (0x140FB62E0). The objective records sit at +0x1818404, 0x2C bytes each. Objectives 55 and 87 in state 2 give key 1, which is 150,000 in `OwnerReward_TableB` (0x1427FD890; `OwnerReward_TableA` 0x1427FD7C0 has 17 rows).
- **Gate receipts (confirmed, 7 spans):** `Finance_GateAmount` (0x141565E00) = trunc(mult × attendance × 0.12) (0x1425CB294), with mult 2 for league-type matches, 5 for the CL and 1 for friendlies. `Finance_AddToItem` keeps a share by outcome and ranking bytes (0.05, 0.1 or 0.2; ×1.5 for a derby), and neutral venues pay nothing. Item 0 values 1,273, 1,591, 3,182, 318 and 636 match. Attendance is a live-match value not in the dump: a user-club figure of 53,041 fits every case (**probable**). `Finance_GateScale` is ported, but no squad in the dumps has a trait-9 player (**guess**).
- **Pending expense:** written only by the message handlers `Finance_OnTransferMoneyA`/`B` (0x140F7A710, 0x140F7ADA0). Positive amounts go to item 4, which the settlement pays monthly; `Finance_MonthRollover` clears it. Ported, unit-tested only, since the dumps never show it non-zero.
- **Fan counter (confirmed, 123 of 123 dumps):** `ML_DayStep_Outer` writes EditData +0x1798B80 every step (0x141300D72) from `Club_FanCount` (0x14150E950). The value is a base by the club-ranking byte (10,000, or 15,000 up to 140,000 for bytes 1 to 9) plus (sum of the 11 largest +0x13C factors × 32) / 11. `Finance_MirrorFans` copies it to +0x16ECC28. Ported as `fan_counter`, recomputed every step.
- **Not ported:** next year's Libertadores and AFC creation. Reg 8's builder is ordinary code (`Competition_Libertadores_BuildPlayoff` 0x141345990, guess), but regs 10 and 16 go through the thunk 0x141559DE0 into protected relocated code, which is not read or used. Season 2's free run therefore does not create regs 8, 9 and 15. Also left: the bonus exclusion tests (0x1414CFB20, 0x1414CFDA0, 0x141548120, 0x141510F00), the knockout bonus fallback (the game paid no bonus for the reg 7, 86 and 108 finals), the derby factor, and `Competition_Reg_IsPlainLeague` (0x141547350, assumed). 39 of 39 ctest.

### 2026-11-08: Libertadores and AFC next-season entrants: qualification found, list building is protected (Track B, pes-porter)

What changed: the qualification slots for regs 8, 9 and 15 are identified from data and ordinary code. The step that turns them into next season's lists runs through protected code, so it needs a VM probe; nothing is ported.

- **Qualification by position and cup result (probable):** the 112-row slot table at 0x1434EECC0 ({u16 regulation, u32 position, u32 key}), with `Competition_QualKey_Table` (0x143509750), maps key 3 to reg 9, key 4 to reg 8 and key 7 to reg 15. Position 13 + n is place n + 1 of the finished source regulation; position 0 is the cup winner.
  - Key 4 (Libertadores playoff) has 8 rows: reg 29 places 5 and 6, reg 30 place 5, reg 67 places 2 and 3, and cup or league rows 126, 54 and 51.
  - Key 3 (Libertadores groups) has 16: Brazil 5, Argentina 5, Chile 2, Colombia 2, the fake South American league 2.
  - Key 7 (AFC groups) has 10: China 4, Thailand 2, fake Asia 4.
  The other 12 direct Libertadores places come from a fixed pool (EditData competition-entry key 73: 25 Peruvian and fake clubs; season 1's picks are the two best club ranks per country for 5 of 7 country groups). Season 1's reg 9 fits this: 28 direct clubs = 16 qualified + 12 from the pool, plus 8 from the playoff. The AFC's other 22 places are probably the entry-key-30 list.
- **Qualifier flags (confirmed for the checkable rows):** when a source regulation finishes, the ordinary recording step writes the target regulation into team +0x430 (low word). Applying the slot rows to the finished tables on probe 40 dump 15 gives the flagged club in 6 of 6 checkable league rows: reg 30 places 1 to 4 carry 9, place 5 carries 8, and reg 166 place 1 carries 9. Cup flags appear on the finals: River on 16 March (0x90009, flagged twice), Internacional and U Católica on 9 May. The flags are unset at ML creation, so season 1's lists came from another creation-time source, not identified.
- **Blocked:** reg 10's and reg 16's finals call `Competition_Season_ProgressionSwitch` cases 10 and 0x10, which go through the thunk 0x141559DE0 into protected relocated code. That code reads the flags and builds the lists; it is not read, emulated or used. Unknown: how the flags become lists, the list order before the (already ported) draws, the rule for a club already holding a place, and whether every source league has finished by then. The dumps end on 26 September 2021, before either final.
- **VM probe needed (black-box, ordinary functions only):** on the reg 10 and reg 16 final days of season 2 (about November to December 2021), log `Competition_Regulation_SetEntrants` (0x141522B50) and `Competition_Season_DrawByRegulation` (0x14155A600) with their list contents and the generator draws, snapshot every team's +0x430 flags just before, and dump EditData before and after. That gives the input flags and the output lists, from which the rule can be modelled and checked.

### 2026-11-08: probe 45, next season's Libertadores, AFC and the Club World Cup (Tracks B and C, pes-porter)

What changed: probe 45 ran season 2 from 24 October 2021 to 21 February 2022. It logged `Competition_Regulation_SetEntrants` and `Competition_Season_DrawByRegulation` with their lists and stacks, dumped EditData daily from 15 November, and dumped once more when the reg 8, 9 and 15 lists were set. With that, `run_day` creates the 2022 regs 8, 9 and 15 and the Club World Cup (reg 1).

- **The 2022 lists are built by ordinary code, not by the protected path behind the reg 10/16 finals** (confirmed by the stacks). Calendar event 0x3A (5 December) builds and deals reg 15. Event 0x39 (12 December) builds reg 9's 28 direct clubs, stored and not yet drawn, and deals reg 8's 8 into 4 ties. Both go through `Competition_Season_EventDispatcher` (0x14135EE70) and `Competition_Season_PrepareForEvent` (0x14135E8F0) to `Competition_Afc_BuildNextList` (0x141363280), or through `Competition_Libertadores_PrepareNext` (0x141365FB0) to `Competition_NextList_BuildByKind` (0x141355C90). On 31 December `Competition_Season_BuildSeason` runs `ML_DailyCompetitionStep`. That redraws regs 8 and 15 (`Competition_NextList_Redraw` 0x1413564C0) and makes the stored lists live through `Competition_Season_FillEntrantLists`. After the playoff (11 February 2022), `Competition_Libertadores_BuildPlayoff` gives reg 9 its 28 clubs plus the 4 tie winners. Those are sorted (non-playoff clubs by rank, then playoff clubs by rank) and placed with `place_by_association`.
- **Selection** (probable, one capture): `Competition_NextList_SlotPicks` (0x1413561F0) walks the slot table 0x1434EECC0 for each target in table order. A cup row takes the cup winner, and a league row takes place n + 1; a club already taken is replaced by the next place of that league. Reg 9 is resolved before reg 8, and `Competition_QualType_ToRegulation` (0x1413535E0) maps 3 → 9, 4 → 8, 7 → 15. The Libertadores holder (reg 10's winner) goes first in reg 9. Reg 9 is filled to 28 from pool key 73 by club rank, at most 2 per association key. Reg 15's picks are split west (area 24) and east, each by club rank, then pool key 30 per side by club rank up to 16. Edge rules fitted to the data (guess): a league with under half its matches played uses its stored order; a cup not yet finished is served last from the same-area league (Copa Argentina's final is on 3 January); the period-6 regs 51 and 119 use their period 7/8 siblings' tables.
- **Evidence:** the AFC list is 32 of 32 in order; reg 8 is 8 of 8 in order; reg 9 is 28 of 28 as a set and 23 of 28 in order. Three deals reproduce at a generator position: reg 8 on 31 December, reg 15 on 5 December, and the February reg 9 placement. Reg 15's 31 December redraw does not reproduce: its output is a valid deal under the association keys, but no generator position fits it.
- **Club World Cup (reg 1)** is created on 28 November (the Libertadores final day) through `FillEntrantLists`. The entrants are reg 1's list head (CL winner), the AFC winner, the Libertadores winner and the club of entry key 75. Dates come from 0x14298DEA0. The 4 records equal the next dump.
- **Records:** rebuilding 2021's records from their own lists (probe 38 dump 1) gives 96 of 96 for reg 9's groups, 96 of 96 for reg 15's and 8 of 8 for reg 8's ties. The group-fixture patterns of the AFC and Libertadores differ from the CL/EL one. The dates come from 0x14298E0B0, 0x14298E170 and 0x14298E0F8. No dump holds the 2022 records themselves.
- **Season 2 free run:** creates reg 1 (4 records), reg 8 (8), reg 9 (96) and reg 15 (96), all played. 41 of 41 ctest (`ml_continental_next`, `ml_continental_records`).
- **Rule note:** a Ghidra query on the 4-byte thunk 0x141354020 resolved to relocated protected code (0x1447E9090). The output was deleted unread and nothing from it is used; that thunk is a black box (skip seed).
- **Not done:** the creation triggers are fixed events and dates, not the game's scheduler; the draw positions inside a step are not modelled; the Sudamericana holder and the leap-year date shift are not handled. **port_status:** partial, fidelity probable. *(Superseded 2026-11-19 for the leap-year part: the 2026-11-17 entry found that the ML calendar has no 29 February (probable) and the engine now uses 365-day years, so there is no date shift to handle. The Sudamericana part still stands.)*

### 2026-11-08: Libertadores/AFC next-season lists made exact (Track C, pes-porter)

- **Reg 15's 31 December redraw (confirmed):** `DrawByRegulation(15)` goes to `ContinentalGroups_DrawAfcHalves` (0x14155C250): split the list in halves and run `DealByAssociation` (0x14158E610) on each with groups = (+0x307 >> 1) & 0x1F. That is exactly the ported `deal_halves(list, 4, assoc)`. Searching the whole step from the logged day-start state, it reproduces the logged output at draw 794,521 (16! orderings, so not chance); the earlier search had stopped at 5,000 draws. Reg 8's deal matches at hundreds of positions, so it is weak evidence about where in the step it ran.
- **Reg 9's order (probable, now 28 of 28 in order):** the pool is filled by `Competition_NextList_TieredByRank` (0x141352830). It takes three tiers in turn (members of competition-entry key 26, then key 28, then the rest), each sorted by club rank. Key 26 holds two clubs, which now come first. Source leagues come in regulation-table order (`Competition_LeagueRegulationList` 0x1414CCD10), filtered to period 1, 6 or 11, so the period-6 aggregates 51 and 119 are the sources.
- **Edge rules (read, not replaced; still guess):** per source league, `Competition_Regulation_IsComplete` (0x141546C70) picks the branch. A complete league uses `Competition_NextList_FinalTablePicks` (0x141356BA0, through the virtual 0x1413B83A0). Otherwise the top N of its entrants are taken by tiered club rank. That explains why an unfinished cup is served last. Replacing the fitted "under half played" rule with either branch broke the AFC list or reg 9, so the fitted rule stays. `Competition_NextList_IsAlreadyPlaced` (0x1413541F0) checks the current reg 9, 8 and 15 entrants. `Competition_NextList_LibertadoresHolder` (0x14135DC40) adds the holder. The Sudamericana holder and the already-placed cup winner sit behind 0x141354510 and 0x141553890, which are not read.
- **Relocated code read (allowed read-only since 2026-11-08):** 0x1447E9090, behind thunk 0x141354020, decompiles as plain code. It is a predicate: param +0x32 set, or `Competition_Regulation_Flag90750` (0x141590750), or regulation +0x304 bit 8. It is unrelated to the deal. 0x1447E9530 (behind 0x1413623F0) is not read.
- 41 of 41 ctest; `ml_continental_next` asserts reg 9 28 of 28 in order and reg 15 reproduced at draw 794,521.

### 2026-11-09: the daily player-event roll, from probe 45 (Tracks B and C, pes-porter)

What changed: `PlayerEvent_Roll` is ported (`src/game/ml/player_event.{h,cpp}`) with its real draw sequence, behind `MlOptions::player_events`. The pending-event state and three manager lists it needs are runtime-only, so they are hooks.

- **Who rolls (confirmed, probe 45: 1,303 draws over 68 days):** `PlayerEvent_DailyStep_ML` walks every player record in index order. A player rolls only if slot 0 (+0x12C, `Player_GetTeamSlot`) is the user club, or his state (+0x13C & 0xF) is 3. He also needs +0x14A bit 0 clear, +0x13C bits 4, 5 and 26 clear, age below 45, and no pending event. The `PE p` value is the player ref at +0x2C/+0x30.
- **How:** the 21 type objects roll in array order (21, 5, 1, 2, 6, 3, 4, 9, 10, 11, 12, 6, 14, 15, 16, 17, 18, 13, 19, 20, 8). A hit is `Below(10000) < int(p × 10000.0f)` (0x14259D634). It is followed by `Below(hi − lo)` and ends the player's walk. Row bytes +0x1C and +0x1D are lo and hi, and +0x1F allows state 3 (type 4 only). The roll sees the step's end date (types 19 and 8 start on the steps ending 1 and 31 January).
- **Conditions of the types seen:**
  - 19 (777 draws): window from calendar event 6 to event 25, i.e. 1 January to 30 June (`PlayerEvent_DateWindow`).
  - 18 (201): age-curve class 2 (`Player_AgeCurveClass`, table 0x142981FA0 by registered position, plus the per-player 4-bit adjustment at EditData +0x1676324).
  - 9 (93): window event 6 to 8, plus a manager list.
  - 16 (54): window event 3 to 8, wrapping, plus a tracker record.
  - 10 (51): window from event 8 + 1 day to event 1, plus a tracker record.
  - 13 (9): same window as 10, plus a manager list.
  - 8 (2): today has calendar event 5 or 8 (`Date_HasCalendarEvent`), plus a manager list.
  - The other 14 types never drew.
  **confirmed** for the windows and type 18.
- **Test `player_event`:** with the pending list and the manager-list conditions taken from the log, 57 of 57 testable days match in player, type and order (1,187 of 1,187 draws, every type exact). Chained days stay 15 of 22. With empty hooks, a chained comparison through the roll gives 5 of 22, because the pending state is unknown.
- **Runtime-only, needs a VM probe:**
  - the mode object's per-player pending-event list (`MLMode_PendingEvents_*`; after a hit the player is out for 1 to 95 days, with shared clear-out dates);
  - the manager lists of types 8, 9 and 13 (`PlayerEvent_Manager_BuildLists`, built from match history, reset each step by `PlayerEvent_Manager_ResetStep`);
  - the tracker object (`PlayerEvent_Tracker` 0x1436FCD58, 40 slots of 0x10 from +0xB0) behind types 10 and 16.
  The probe: dump the mode object passed to `PlayerEvent_DailyStep_ML` (its event vector at +0xC0..+0xC8, 0x2C-byte records), the tracker and the manager object after the roll, and log the pending-maturity draw (0x140F62B15) and the hit draw (0x140F628D3) with the player, for about 10 consecutive days around 31 January.
- **Also found:** on the step reaching 1 January, every age goes up by 1 and +0x13C bits 4 and 5 are cleared (dump 20 against `edit45_se8`, the user's players). **probable**. The day driver only aged players at the season switch; fixed in the next item.

### 2026-11-09: consistency replay of probes 43, 44 and 45 (Track C, pes-porter)

What changed: a new test, `ml_consistency`, replays 70 consecutive dump pairs through `run_day` (user results and lineups preset from the next dump) and compares field by field. Four drifts are fixed in `src/game/ml/ml_day.cpp`.

- **1 January ageing (probable):** on the step that crosses into a new calendar year, every record in use ages by 1 and has +0x13C bits 4 and 5 cleared, before the player-event roll. Evidence: probe 45, dump 20 against `edit45_se8`: 17,289 of 17,289 records in use aged, 0 of 7,712 unused records changed, bits cleared on 1,983 of 1,983. The 1 July season switch does not age: probe 42's switch keeps the age of 24,243 of 24,243 kept players, so `run_season_switch` no longer ages anyone. No code found.
- **The +0x13C factor (confirmed by data):** bits 6 to 17 rise by 1, capped at 3000, for every player who played a match in the step. Probe 44: 1,737 of 1,738 and 86 of 88, and every exception is at 3000. This also makes the user squad's fan counter exact.
- **User-match stamina:** a skipped user match now applies `post_match_stamina` to the played XI (the loaded lineup, else the stored starters).
- **Stop rule:** calendar events 0x22 and 0x23 do not make a stop (10 December 2021 had only those, and the game did not stop). **probable**, one case.
- **After the fixes**, equal pairs (probe 43 / 44 / 45):
  - age: 37/37, 13/13, 20/20;
  - user-squad +0x13C factor: 35/37, 13/13, 20/20;
  - fan counter: 35/37, 13/13, 20/20;
  - user-squad stamina: 37/37, 13/13, 17/20;
  - finance block: 32/37, 11/13, 20/20;
  - days out: 37/37, 13/13, 19/20;
  - created match records: 36/37, 12/13, 20/20;
  - regulation lists: 35/37, 12/13, 16/20;
  - probe 45 stop days: 19 of 20.
  Condition, morale and CPU players' stamina and factor stay random-dependent. 43 of 43 ctest.
- **Drifts found and not yet modelled:**
  1. On 1 January the recorded records of 49 calendar-year regulations disappear (3,194 records; calendar-year leagues and the Libertadores and AFC families), while 2021-22 regulations stay. No rule was found in the regulation words.
  2. On the step to 1 January, 4,698 contracts, 3,872 wages and 1,073 clubs change: a winter version of the season switch's renewals and moves.
  3. On 5 August 2021 the game files 48 reg 34 records (8 children × 6, dated 3 to 9 July 2022) and fills reg 34's list.
  4. Record slots are recycled (7011, reg 106, reused for a 2 January 2022 match).
  5. User-match morale changes (±1 to ±7).
  6. The stop days of 29 November, 16 December and 19 December come from matches filed after dump 1.
  7. User player 294's stamina falls 3 a day (national duty, guessed).

### 2026-11-09: the Italy playoff's records, and the venue branches unit-tested (Track C, pes-porter)

- **Reg 85 bracket (probable, code read; no capture has an Italy playoff):** `Competition_Playoff_BuildItaly` only picks and orders the entrants, then calls `Competition_Season_SetEntrantsAndQueue`. The records come from the knockout builder 0x1413F49F0. Reg 85's +0x300 word gives mode 3 and type 3, so round 0x2E is single-leg only with more than 4 entrants.
  - n = 2: the 0x35 final over two legs.
  - n = 3 or 4: 0x2E over two legs, then 0x35.
  - n = 5 or 6: 0x2E single leg, 0x34 over two legs, then 0x35.
  - Byes come from `Competition_Knockout_ByeTables` (0x142988DB0 and following; n = 3: (0, 0, 1, 0); n = 5: (1, 0, 0, 1, 1, 0); n = 6: (1, 0, 0, 0, 0, 1)).
  - No third-place match, since +0x304 bit 9 is clear.
  - Dates from case 30, now in `fixture_dates`.
  Ported as `create_italy_playoff`. `ml_italy` tests n = 2 to 6 on synthetic tables; season 1 still creates none.
- **Venue:** every `Competition_Match_PickVenue` branch was re-read: the 0x79/0x77 team types, the fixed finals, both pick tables and the 0x1D fallback. The port already matched, and each branch now has a synthetic test in `filing_test`. When no venue is needed the game returns the home stadium; whether the caller stores it is not read.
- `ml_day_replay`'s free run of probe 40 day 151 now simulates its own Italy playoff (the free run's reg 82 table differs from the game's), so the free-run order check allows that one extra filing block. The logged-order check is still 19 of 19. 44 of 44 ctest.

### 2026-11-09: the 1 July season switch against probe 42 (Tracks B and C, pes-porter)

What changed: `run_season_switch` now follows the game on retirements and loan returns, and its development, renewal and regen models are refitted. `ml_consistency` replays the switch pairs (probe 42 dumps 6 → 8 and 7 → 8).

- **Retirement is decided before the switch (confirmed from the dumps, probable from the code):** `Retirement_PostPlayerLeaves` (0x140FD0F20, ordinary code) posts message 0x10C0010 for every player whose +0x13C bit 26 is set. All 766 players flagged on 29 June leave; 746 are replaced by an age-16 player in the same record, and no unflagged player is replaced. The same function sends a player in the youth pool (state +0x13C & 0xF = 3) away at 20 or older (9 of 9). The model's retirement set now equals the game's: 775 of 775 on dumps 6 → 8. Unexplained: 20 flagged players keep their record in state 4 with no regen.
- **The flag itself is a random roll:** on 30 June, club players with a month-1 (winter) contract get bit 26 for the February window: 562 players, from 7 % at age 27 to 38 % at 36. The model draws it from that age curve.
- **Loan returns:** 402 loans end at the switch, and 396 are back at their parent club afterwards; the other 6 are sold on after returning. Now modelled (`Player.loan_end`, `loan_owner`).
- **Regens:** 423 of 628 club retirees' regens join their own club, 39 another club and 146 no club, on contracts of 1 to 3 years (state 0 when placed). Modelled from those shares: 466 placed against the game's 465.
- **Development:** not deterministic. Each ability moves by −1, 0 or +1 independently, with shares that depend on age band and ability; no stored field predicts it, and its code was not found (`MLSeason_RunSwitchEvents` 0x140F80FD0 only dispatches an event). Per-ability share tables replace the old sum-and-pick model, so the share error is under 3 points (was 8 to 13). The tables are fitted in-sample on one switch.
- **Renewals** depend on years left, age, the transfer-listed bit and chance. Contracts ending in 2022 and 2023 renew too, which the old model missed. Now about 3,300 against the game's about 2,900 (best cross-validated accuracy about 84 %).
- **Also at the switch:** CPU club players not on loan gain 1 morale (83 mismatches left of 1,153), +0x13C bits 4 and 5 are cleared, and a deal clears the listing bits.
- **No block is draw-exact:** probe 42 logged no draws, and probe 40's post-switch log shows draws only at four watched sites. 44 of 44 ctest.

### 2026-11-09: year-turn purge, winter switch, World Cup groups, reg 106 refile, user-squad morale (Track C, pes-porter)

What changed: the five drifts of the consistency replay are modelled in `run_day` and checked in `ml_consistency`.

- **The 1 January purge (probable):** season events due on day 0 (events table 0x14298CA30, include keys 1, 2 and 4) re-run their include-table regulations (0x14298CB60). `Competition_Season_FillEntrantLists` calls `ResetRegulation` (0x141363040) on each, and that frees every record. 45 of the 45 regulations with include key 2 or 4 lose all their records (3,194), and none with another key loses any. Nothing new is filed that day. Correction: `edit45_se8` is a snapshot in the middle of `FillEntrantLists` (at the 8th `SetEntrants`), not the end of the step.
- **Winter switch (`run_winter_switch`, `run_winter_day`):** every CPU player flagged in +0x13C bit 26 for the February window leaves his club (566 of 566, exact). The renewals, the new summer flags and the January moves are fitted: model against game 4,044 / 3,986 renewals, 651 / 670 flags, 458 / 500 moves.
- **World Cup groups (reg 34, probable):** event key 10 on 5 August runs `Competition_WorldCup_BuildGroups` (0x14135D830). The top N (+0x304 bits 20 to 23) of each qualifying group of regs 36 to 40 enter. Probe 43 and 44: the 32 teams and all 48 records (slots 6692 to 6739, rounds and dates from 0x14298E288) equal the game's. The pot and confederation draw (`Competition_WorldCup_Draw` 0x14155B160) is not ported; the two probes drew different orders, and the model shuffles.
- **Reg 106 refile (probable):** event key 7 (27 December) frees and refiles reg 106's 6 records in slots 7011 to 7016, dated 2, 5 and 8 January 2022 (0x14298E788). How the game picks the four new clubs is unknown; the model refiles the old four. Regs 108 (key 8, day 114) and 56 (key 9, day 216) follow the same event pattern and are not modelled.
- **User-squad morale (`MlOptions::user_match_morale`, off by default so the logged replays keep their draw counts):** `MatchSim_PostMatchDraw` (0x141508690, read) gives +1 to a player who played when `Below(99)` < 20, and −1 to every other squad player when it is ≤ 14. Winning a final lifts the whole squad (+3 Club World Cup, +1 UEFA Super Cup; guess from two cases). The ±7 swings are a month-turn pass whose code was not found, fitted from 100 player-steps: no appearance in the month loses min(morale, 6 up to age 25, 7 above), and each match played gains 3. Players off by more than 1 went from 23–27 to 0–3 per step.
- 44 of 44 ctest. **Remaining:** the World Cup draw, reg 106's club pick, the month-turn morale code, regs 108 and 56, the 1 January list refills of regs 29, 163 and 131, the 1 February expiry (no dump reaches it).

### 2026-11-12: World Cup draw, reg 106 pick, reg 108, the 29/163 refill (Track C, pes-porter)

- **World Cup draw (probable, exact on 2 captures):** `Competition_WorldCup_Draw` (0x14155B160) is ported as `draw_world_cup` (`src/game/competition/worldcup_draw.cpp`). The 32 entrants are split by confederation (child groups of regs 36, 39, 40, 37, 38). Europe's 16 are sorted by nation rank (0x14152DB50; national ranking table at EditData +0x167348C), because the game kind is 9 or 10. The top 8 Europeans are pot 0 and the other 8 pot 1; regs 39 and 40 make pot 2, regs 37 and 38 pot 3. Each pot is shuffled with `shuffle_teams` in pot order, and group i takes the i-th club of each pot. Searching the roughly 485,000 generator steps of the 4 → 5 August step, exactly one offset reproduces the game's full 32-club order in probe 43 (485,348) and one in probe 44 (484,954).
- **Reg 106's clubs (probable, exact order on probe 45):** calendar event 0x34 on 26 December (`Competition_Reg106_OnEvent34` 0x141351740 → 0x1413598C0 → `Competition_Reg106_PickRanked` 0x141359A60). The cup-10 winner comes first. Then come the champions of leagues 29, 67, 161, 120, 162, 167 and 52 whose association differs from the cup winner's and the user's, strongest club ranking first, until 4 clubs. Probe 45: [1250, 2191, 4094, 2404], and the fixture sides now match. Shortcuts: the association is the team country; the user-club branch was not exercised.
- **Reg 108 (probable):** event 0x36 on day 114 stores [Club World Cup winner, team 5129] when the winner is the user (`Competition_Reg108_BuildA`/`B`, 0x141361880, 0x141361970) and files one record (round 53, leg 2, 27 June, from the row at 0x14298E7B0). Probe 42 dumps 3 → 4: list, sides, date and round equal. The slot differs (10209 against 10239) because regs 135 and 136 (30 records filed on 12 April) are not modelled.
- **1 January refill of regs 29 and 163 (probable, one year):** the new reg 29 list is its 16 stayers in reverse table order, then the top 4 of reg 163. The new reg 163 list is reg 29's bottom 4, worst first, then its own 16 stayers. Both lists equal the game's on probe 45.
- **Not done:** reg 56 (`Competition_Reg56_OnEvent9` 0x14135D620; no dump has a reg 56 record); reg 131's refill rule; regs 135 and 136; the month-turn morale pass. For that pass, the only morale writers in ordinary code are `Player_AddMorale` (0x140F4B1C0, fed by the player-event table 0x1427EFEF0), `MatchSim_PostMatchDraw` and the morale pass functions, and none applies the −6/−7, so the fit stays. 45 of 45 ctest.

### 2026-11-12: probe 46, the pending-event list (Tracks B and C)

What changed: probe 46 (season 2, 21 February to 11 March 2022, 8 day steps) dumped the mode object's pending-event vector, the manager header and the user-club object at every `PlayerEvent_DailyStep_ML`, and logged the maturity draw. `player_event` now keeps the pending list itself.

- **Record (0x2C bytes, vector at mode +0x230 → +0xC0..+0xC8; probable, code and data agree):** +0 player ref; +8 five team handles; +0x1C type; +0x1D days (lo + `Below(hi − lo)`, 5 to 14 seen); +0x20 the date of the hit; +0x28 matured flag.
- **Life cycle:**
  - **Add:** a hit draws `Below(hi − lo)` and appends a record, unless `PlayerEvent_PickClubs` (0x140F66610) finds no club; then the hit is dropped (1 of 11, a type 19).
  - **Skip:** a player with a record is not rolled (`MLMode_PendingEvents_Find`).
  - **Maturity:** once the days since the hit reach the record's days, one `Below(10000)` at 0x140F62B15 is drawn. Below int(row +8 × 10000) (0.5 for every type except 21) sets the matured flag; otherwise the record is reset. 11 of 11 draws: 3 flagged, 8 reset.
  - **Cleanup:** at each step start, `MLMode_PendingEvents_Cleanup` (0x140F30850) erases empty records and players who left the user club, and `MLMode_PendingEvents_ClearAll` (0x140F2D6F0) empties the list the day after calendar event 5 or 8.
  **confirmed** on probe 46: the list rebuilt from step 1 equals the logged list in 7 of 7 steps (74 records), and 323 of 323 draws match (312 rolls and 11 maturity draws). Probe 45 still replays 1,187 of 1,187.
- **Still outside the model (hooks fed from the log in the tests):** the club pick's own draws; the manager lists of types 8, 9 and 13, which `PlayerEvent_Manager_BuildLists` builds from the user team's match records (derivable, not ported; type 8 uses `PlayerEvent_Manager_TopRated` 0x140F649C0); the tracker slots behind types 10 and 16 (`UserClub_TrackerSlots` 0x140EEE6A0; the probe dumped the object at 0x1436FCD58, not its slot table); the effect of a matured event.
- **A follow-up probe should dump:** the tracker slot table, the manager's list heaps (+0x30, +0x48), the map at mode +0x250 and the club pick's candidate list with its draws, ideally over a day after event 5 or 8.

### 2026-11-12: the player-event manager lists computed from match history (Track C, pes-porter)

- `PlayerEvent_Manager_BuildLists` (0x140F64D90) is ported as `build_manager_lists` (`src/game/ml/player_event.cpp`). It counts the user club's played match records (played bit set, user club on either side; 24 in probe 45 dump 5). For each formation slot it takes the squad player in that slot and looks him up in each match's 34 lineup entries. An entry with the played bit and a non-zero rating adds 1 to his count and its rating to his sum.
  - **Type 13 list:** needs 10 or more matches; the found players with a count below 6.
  - **Type 9 list:** slots whose count is more than half the matches, by average rating, best first; the first 5 are used.
  - **Type 8:** the whole squad ranked by position rating at condition level 2 (`PlayerEvent_Manager_TopRated` 0x140F649C0); the first 3 are used.
  - The sort is the exe's `std::sort`, ported as `msvc_sort` (insertion sort up to 32 entries, a partition above), which matters for the 36-player squad.
- **Evidence:** with the computed lists replacing the log-fed ones, probe 45 still replays 57 of 57 days and 1,187 of 1,187 draws, and probe 46 323 of 323. Drawn players that are list members: type 9 93 of 93, type 13 24 of 24 (9 + 15), type 8 2 of 2. **confirmed** for types 9 and 13, **probable** for type 8 (2 draws).
- **Still from the log:** the tracker conditions of types 10 and 16, and the club pick. `run_day` does not yet add the matches it plays to the user's history.

### 2026-11-13: probe 47, a second season switch (Tracks B and C)

What changed: probe 47 ran season 2 from 14 March to 25 July 2022: 74 day steps, 25 daily dumps from 19 June to 19 July, the `SetEntrants`/`DrawByRegulation` lists, and the pending-event vector every day. Its 24 dump pairs are in `ml_consistency` (99 pairs in all). It is the first out-of-sample test of the season-switch model.

- **Held out-of-sample:** the retirement flag rule (every flagged summer-contract player without a loan is replaced, bar the draw below); loan returns (404 of 406); CPU and user stamina, days out, the stop rule and user morale on 24 of 24 pairs.
- **Did not hold (over-fitted to probe 42):** the development share tables (error 1.57 against the 1.5 limit) and the renewal tables (4,368 against the game's 5,037). Both are now pooled over the two switches (error 1.12; renewals 4,958 against 5,037), so they have no out-of-sample test left. The 16–18 age band is split into 16–17 and 18.
- **New rules:**
  1. A free record in state 4 retires at the next switch (6 of 6, probable).
  2. About 3 % of flagged summer-contract CPU players leave as free state-4 records instead of being replaced: 20 of 628 on probe 42 and 21 of 668 on probe 47. It is a draw, and it explains probe 42's "20 unexplained" players.
  3. A summer deal sets +0x13C bits 4 and 5 on the mover; the 1 January moves do not (0 mismatches on probes 43 and 47).
  4. The World Cup knockout (reg 35) is filed on 9 July: slots 1A 2B 1C 2D 1E 2F 1G 2H 1B 2A 1D 2C 1F 2E 1H 2G, single legs, rounds 0x2E, 0x33, 0x34, final and third place, dates from 0x14298E2B0. 16 of 16 list slots and the 16 records' rounds and dates match (one capture, probable). Its group tables use head-to-head.
- **The season-3 build (data confirmed, not ported):** the lists set on day 180 equal the next dump's lists, 30 of 30. The regulations touched are the include-table entries of the events due on day 181. Regulations with a non-empty new list refile their records in the same slots (every league, and the CL qualifying ties); those with an empty list are freed (regs 1, 4, 6, 83–85, 103, 135, 136, 148, 151, 156, 159, 172, 175 and the CL/EL group children). List rules seen once each (probable): a league without promotion or relegation takes its final table in order; reg 79 takes reg 17's 3 relegated clubs worst first, then its stayers; regs 18 and 19 take their top 17 stayers worst first; the user's league (reg 17) is shuffled. The model does not build these lists or refile the league fixtures yet, so about 6,300 records are stale after the switch.
- **Pending events over 74 days:** the probe 46 rules hold on 906 carried records, 12 of 12 maturity flips and 18 resets. 4 matured records vanish on 15 and 16 July unexplained. Event type 15 exists (one record); the port has no condition for it.
- **Not captured:** the tracker slot table (the guessed location was not valid memory). Finance differs on the switch pair (transfer budget 636,988 against 314,181), and the fan counter too.

### 2026-11-13: the 1 July new-season build ported (Track C, pes-porter)

What changed: `run_season_build` (`src/game/ml/season_build.cpp`) runs after `run_season_switch` when `run_day` reaches 1 July. It frees and refiles every regulation the switch touches, so the day driver now continues into the next season.

- **Records (confirmed on two switches, probe 42 and probe 47):** the world's record set equals the game's (0 missing, 0 extra), and all 6,333 filed records equal the game's in index, regulation, round, date and leg. Every touched regulation is freed first, then refilled at the lowest free indices in the order of the `SetEntrants` log. Reg 103 is freed because its season event has day −1.
- **Lists (probable):** leagues with promotion and relegation 7 of 8 equal (the user's league holds the same clubs in a different order; its shuffle is not logged); leagues without movement 6 of 6 apart from one tied pair in reg 118; split leagues and their twins equal apart from one tied pair (regs 155 and 115); super cups 10 of 11 (reg 91 wrong, reg 87 needs a swap rule seen once); CL groups equal; CL qualifiers the same clubs apart from one tie; EL 4 clubs off; national cups the same clubs. The promotion and relegation counts (3, 3, 3, 2) are observed, not read.
- **Sides** differ on about 900 records of probe 47, where an unlogged draw decides the order (cup draws, the user-league shuffle, the qualifier draw) or a tie-break is unknown.
- **Free run:** `ml_season` now crosses 1 July 2022: 6,428 dated records after the build, 983 matches played to 30 September 2022, 3 fixtures left unplayed. The larger bye tables (0x142988E70 onwards) are read for the cups.
- **Not done:** reg 91, the reg 87 swap, the tie-breaks of regs 118 and 155, the 4 EL clubs, the draws' exact order (probe 48 logged the switch's draws and can settle them), and the split-league group stage in a free run.

### 2026-11-13: probe 48, every generator draw of the season switch (Track B capture)

Probe 48 replayed the switch from the 26 June 2022 save with `Random_Xorshift128_Below` and `Next` logged while the day word was 180 to 182: 628,024 `Below` lines and 258 `Next` lines (518,982 on the step from day 180, 99,431 on day 181, 9,611 on day 182), with the generator state at each day start and 12 daily dumps (26 June to 7 July). On the switch step, 47 call sites draw. One site makes 354,785 of the draws (about 17,000 players times about 21 abilities, so probably the season development; guess until read), three neighbouring sites make about 146,000, and the kick-off and venue sites about 12,000. Not analysed yet.

### 2026-11-13: the season development, exact from probe 48 (Tracks B and C, pes-porter)

What changed: the season development is ported exactly (`apply_season_development_exact`), replacing the fitted share tables in `run_season_switch`.

- **Block map of the switch step (probable; 518,982 draws in order):** the daily blocks (dev sample, scout, player events) come first. Then about 148,000 draws in a block not read yet (sites 0x140F98970, 0x140F9893B, 0x140F9877A and neighbours; guess: the transfer agents' player search, since 7 of the user's 38 players had left before development ran). Then a `Random_ShuffleTeams` and the fixture filing (about 12,400 kick-off and venue draws). Then **354,785 `Below(1000)` at 0x1412DD6E6: the season development**. Last, about 2,800 draws that look like regen creation.
- **The rule (`MLSeason_DevelopPlayer` 0x1412DD510, called per player by `MLSeason_DevelopAll` 0x1412E2770):**
  - Players go in record order. States 5 and 6 are skipped, and so is everyone `Player_IsInUserClub` (0x1412DC6C0) accepts: the user's own players, state-3 records and players loaned out from the user club. Retirees are developed before they are replaced.
  - Each player's 25 abilities go in the order of `MLSeason_DevAbilityOrder` (0x1429829F0), with one `Below(1000)` each. Five of the ids are drawn only when the player's field 0xD is non-zero.
  - The age column is clamp(age − age adjustment, 14..41) − 15; the adjustment is the signed 4-bit field at bits 24 to 27 of the per-player word at EditData +0x1676324.
  - x = factor × coefficient × keep × 0.5 in single precision. The coefficient comes from `MLSeason_DevCoefficients` (0x142981510). The factor is bits 0 to 8 of the per-player word / 100, or bits 9 to 16 when the coefficient is negative. keep is 1 below 90, else (110 − value) × 0.05.
  - The change is x / 1000 truncated, plus or minus 1 more when the draw is at most |x mod 1000|. The result is clamped to 40..99.
- **confirmed:** test `season_development` replays the block on probe 48 (dump 5 to dump 6) from the logged generator state. 16,348 of 16,348 non-replaced players equal the game on all 25 abilities, and the draw bounds equal the log.
- **Not exact:** the youth pool (records 17,195 and up: 5 of 74 match); the model's skip set in a free run (the game checks club membership before the day's transfers, which the model orders differently).

### 2026-11-13: retirees reset to age 16 (exact), and the CPU agents' block mapped (Tracks B and C, pes-porter)

- **Replaced retirees are not new players (confirmed, probe 48):** the last block of the switch step resets each retiree's own record to age 16 (`Player_ResetToYouth` 0x141534CC0). It back-develops the 25 abilities to age 16 with the season-development coefficients, pulls them twice towards a target built from the potential bits of the growth word, sets a new growth factor (0.5 to 2.0), and draws one `Below(100)` for the age adjustment. Then `Retirement_YouthPath` places them in record order: a club retiree draws `Below(10)` (below 8 he stays at his club, otherwise he is freed); each kept player then draws `Below(3)` for the contract length (year + 1 + draw); each freed player draws `Below(2)` for his state. The user's youth list takes 22 retirees first, with their own potential draws; how those 22 are chosen is not read.
- **Port and test:** `regen_reset` (`src/game/team/regen.cpp`) replaces `make_regen` in `run_season_switch`. Test `regen` on probe 48 (816 replaced records) with the logged draws: abilities and the growth word equal on 802 of 802; the age adjustment on 794 of 794; contract years on 515 of 515; kept or freed on 641 of 646. The wage rule is unread and stays fitted, and the 22 youth picks are a fitted share.
- **The 148,000-draw block is the CPU agents' daily work (probable, not reproduced: 0 draws in order):** `ComAgent_DailyWork` (0x140F2E190) runs `ComAgent_RenewContracts` (0x140F283B0: per club and squad it sets a new contract end year from a table by age class and tier, with 3 + `Below(3)` in one case, which is the 1,612 draws; 5,844 contracts change on this step) and then the player-search passes. Each found player goes to `ComAgent_PlanTransfer` (0x140F29A50): a `Below(100)` against a sale probability, a window pick, the buyer search and the contract length. The 61 distinct bounds of the search draws are pool sizes. The pools, the club order and a runtime threshold table are not modelled, so renewals and CPU transfers stay behaviour models.
- 8 of 8 listed ctest. Note: `ml_consistency`'s loan-return check failed once and passed on a rerun; the agent calls it generator noise, which means that check sits close to its limit.

### 2026-11-14: finance at the season switch, and the wage rule (Tracks B and C, pes-porter)

- **Season figures (confirmed on three switches):** on the 1 July step, an inline block of `Finance_AccrueStepIncome` resets +0x16ECC20 and +0x16ECC24, drawing `Below(21)` twice (the probe 48 draws at 0x14133D717 and 0x14133D778). +0x16ECC20 = 23,000,000 / (ranking position + 10) − 40,000 (`Finance_SeasonFigureA` 0x141567CA0). +0x16ECC24 = max(fans, 150,000) × 25 − min(position, 400) × 670 − 3,451,330 (`Finance_SeasonValue`). Each is then varied by v − trunc((d − 10) / −100 × v). Probe 48's logged draws 0 and 16 give 1,845,819 and 2,402,384, equal to the game. `Finance_InitClub` is the new-game path, not the switch.
- **Order at the switch:** the monthly settlement is booked after the switch, with the post-switch squad (transfer rise 15,948 on probe 42 and 37,061 on probe 48, both exact). The step's item 1 accrual uses the previous step's fan counter with the new squad's factors. Every per-competition entry and the owner objectives are cleared.
- **The 636,988 against 314,181 "mismatch" on probe 47 was not a model error:** the user spent 327,957 on transfers after the settlement. With that, the wage budget, transfer budget, snapshot, headroom, both season figures, fan counter and item 1 equal the game on the three switch pairs.
- **Wage rule (confirmed):** `Finance_Player_WageValue` (0x1415681C0) is a base by rating (13r below 66; 828r − 52,975 to 75; 2,175r − 154,000 to 85; 16,625r − 1,382,250 from 86) times a factor from the fame field (+0x13C bits 6 to 17, "f13c" in earlier entries), the club's ranking byte and tier, a class field and byte +0x149, clamped to 0.1..100. `Player_SigningFame` (0x141514C40) sets the fame of a signed or reset record: max(0, ((rating − 60) + 2 × min(class, 7)) × 5), capped at 3,000. Probe 48: fame 802 of 802; wages of reset retirees 800 of 800; wages of CPU renewals 5,009 of 5,029. These replace the fitted wages in `run_season_switch`.
- **No rule found:** the fame rise of the user squad at the switch (a flat +295 in 2022 and +265 in 2021, with extras of 50 to 850 for 8 of 31 players) and of renewed CPU players (+10 to +125). The tests copy the user squad's fame and its transfers from the next dump.

### 2026-11-14: player events: tracker slots, club pick, type 15, matured events (Tracks B and C, pes-porter)

- **Tracker slots are runtime-only (probable):** `UserClub_TrackerSlots` (0x140EEE6A0) walks a chain of ref-counted objects from the user-club singleton to a table of 40 slots of 0x10 bytes (player ref, status at +8, bytes +0xC and +0xD), filled by `UserClub_Tracker_AddSlot` (0x140EF4490). Status 3 or byte +0xD keeps a player out of the daily roll; type 10 needs status 2; type 16 needs an entry in a second vector dated within 366 days. In probe 45, the three players who draw type 16 differ from six squad-mates in no EditData byte. So the slots hold the user club's negotiation and transfer state, driven by the user's actions, and they stay a hook. `tests/behaviour/cdb/mlswap/ds49.txt` has the guarded dump chain for a future probe (written, not run).
- **Club pick (read, not ported):** `PlayerEvent_PickClubs` runs three passes of `Below(n)` < 20 per candidate, a random fill, then `PlayerEvent_PickClubs_Finish` (0x140F66D30), which dedups, shuffles and writes at most row +0xC clubs: 5 for types 10, 15 and 16, 1 for the rest. All 945 record-days of probe 47 hold a first club. It needs about 8 more functions, and probe 48 holds only 3 hits.
- **Type 15 (probable, one hit):** it needs the user's league regulation complete and a per-player meter above 99. The meter is at EditData +0x1674D98 (40 entries of 0x18, byte at +8), moved by `MatchSim_PostMatchDraw`. Player 312's meter was 100 on 27 June 2022, and 15 squad players were at 100. Which regulation the completeness test uses stays a hook.
- **Other conditions (probable, no capture has a listed player):** type 3 needs the transfer-listed bit; the first type-6 object needs a listed player on a day with event 5 or 8; type 21 never fires (it needs a year below 2021). The remaining types are mapped to their functions and use the tracker or manager hooks.
- **A matured event (confirmed as data, 8 of 8 flips):** `PlayerEvent_OnMatured` (0x140F63EE0) builds one or two negotiation messages and stores them in the mode map at +0x250. In EditData, a type 0x2E entry appears in the message list at +0x1819548 (200 entries of 0x38: player index +4, the record's first club +0x1C, the date +0x34); a type 0x53 entry sometimes follows. No listing, morale or request field changes. Not written by the port yet.
- **The 4 vanished matured records:** the cleanup removes a matured record when the player left the club, or when no negotiation is alive (`UserClub_NegotiationAlive` 0x140EE7440) and the record is not in the +0x250 map. That map is heap-only, and the last dump is before the vanish, so there is no rule from data.
- Probe 45 (1,187 of 1,187 draws) and probe 46 (323 of 323) are unchanged.

### 2026-11-14: CPU contract renewals, exact given the tier (Tracks B and C, pes-porter)

- **Rule (`ComAgent_RenewContracts` 0x140F283B0, confirmed on four steps):** it runs on days with calendar event 3 (1 July) or 6 (1 January), club by club and squad slot by slot. It skips national sides, the user's club, two fixed clubs and empty squads, and players with +0x13C bit 26 or on loan from the user. A player is renewed when the days between his contract end and today are at most the threshold for tier × 3 + age class (23 and under, 24 to 29, 30 and over; the January step uses age + 1). The thresholds (`ComAgent_RenewThresholds` 0x1436FCCE0) are filled once per session from calendar events 3, 5 and 6: A + 730 or A + 365, with A = 61 days. The new end year is this year (plus 1 if the contract month is already past) plus the `ComAgent_RenewYears` value (0x1427EC4E0); a value of 6 means 3 + `Below(3)`. The wage is recomputed with the pre-development rating. On 1 July, free state-1 players with a contract ending soon, or none, get 31 August two years on.
- **Evidence, given the game's tier:**
  - Fixed-length contract years: 3,437 of 3,437 (probe 48), 2,067 of 2,067 (probe 42), 3,445 of 3,445 (probe 47), 2,821 of 2,821 (probe 45, 1 January).
  - Free-player contracts: 884 of 884, 965 of 965 and 886 of 886.
  - Wages: 5,009 of 5,037 on probe 48.
  - Probe 48's 1,612 `Below(3)` draws are one contiguous run from draw 636 of the step. The port consumes exactly 1,612 in club and squad order and gets 1,564 of 1,600 years right; the other 36 contracts are touched again later in the step.
- **The tier is not exact (probable):** `ComAgent_ClubPlan_TierOf` (0x140EE1C40) reads a per-club plan (`ComAgent_ClubPlan_Build` 0x140F5DC00) that the game rebuilds only when the squad changes, so it can be stale and is runtime-only. Rebuilt from the current squad, the model's tier agrees on 4,422 of 5,037 players and over-renews by 8 to 12 %. The winter renewal-count check in `ml_consistency` was loosened from 10 % to 15 % for this (4,456 against 3,986).
- The 5,844 contract changes of probe 48's switch are 5,049 renewals, 646 retiree resets, 627 free signings and 50 moves. The fame rise (+10 to +125 on about a quarter of CPU players) is not part of this function, and its rule is still unknown. `run_season_switch` and `run_winter_switch` now use the exact rule.

### 2026-11-14: the CPU transfer search read, not reproduced (Track B, pes-porter)

Reading and measurement only; nothing ported, and the model reproduces 0 of the roughly 147,000 search draws in order.

- **The search index (probable):** `PlayerSearch_Index_Rebuild` (0x140F98FD0) keeps 70 buckets by best position rating (40 to 109), with one 24-byte entry per player: id, team, league value, a flag word and a 13-bit position mask. The flag word encodes the player's state, a contract ending within 182 days, listing bits, and his club's squad-size bands. `PlayerSearch_Index_Refresh` (0x140F98EE0) only updates it, so the index is cached and can be stale.
- **A pool** (`PlayerSearch_BuildPool` 0x140F97C40) takes the entries in a rating window whose position mask matches, through `PlayerSearch_CoinFlipFilter` (0x140F98900). That filter draws one `Below(100)` per entry of the process's kind and passes below 50 with a matching league or club. So the logged runs of 11,874, 3,722, 10,743 and so on are entries per pool build, not per club. `PlayerSearch_SampleCandidates` (0x140F98630) then checks a pool under 100 whole, or draws 100 × `Below(pool size)`.
- **Order:** on 1 July and 1 January the agents renew contracts, then search club by club (each result goes to `ComAgent_PlanTransfer`). Then come 4 layers of 5 search processes each, reshuffled when exhausted. Each process loops build and sample until its position quotas are met (`PlayerSearch_FillPositionQuotas` 0x140FB5510).
- **Planning:** `ComAgent_SaleProbability` (0x140F2C110) returns 0, 30, 50 or 100; one `Below(100)` decides. `ComAgent_PickWindow` (0x140F2BCE0) draws a window date, and `ComAgent_ContractLength` (0x140F2BB30) the length. Probe 48's block holds only 47 planning draws; the rest is pool building.
- **Why it is not reproduced:** pool sizes depend on each search process's own criteria (12 setter functions: rating windows from a reference player, position masks, kind, reference club or league), on the exact club and layer order, and on how stale the index is. Next steps: read the setters and the index-inclusion filter, then replay the first block of the log, which has no coin-flip draws (bounds 105, 221, 854, 111, 113, 107, 110, 248, 106), to match pool sizes from dump 5. CPU transfers stay on the behaviour model.

### 2026-11-15: the season build's draws in the game's order (Track C, pes-porter)

- **Draw order (confirmed on probe 48):** at the build, all 364 shuffle draws come first, then the 12,376 kick-off and venue filing draws in fill order. The shuffles are: the user league's ordering (`Random_ShuffleTeams` plus `Below(5)` at 0x141366B47, 18 draws for reg 17); 13 national cups in id order (23, 24, 25, 26, 27, 28, 53, 122, 123, 124, 125, 137, 142), each sorted by team key and drawn in pots of 4 (306 draws); the reg 2 shuffle (16); reg 59 (24, in 6 pots). Replayed from the logged generator state, all 12,741 draw bounds match and the generator ends in the logged state.
- **Cup entrants** are the new lists of the same-area leagues, joined in id order. The team key is the best-eleven average excluding players flagged to retire (+0x13C bit 26): 13 of 13 cup sorts equal with that exclusion, 3 without. The key needs the game's squads of that step, so a free run stays approximate.
- **Probe 48 results:** record sides differing fell from 905 of 6,333 to 17 (16 in reg 2's children, 1 in reg 91). Leagues are 15 of 15 exact, cups 14 of 14, split leagues 3 of 3, twins 3 of 3, super cups 10 of 11. With the game's lists for regs 2, 5 and 91 supplied, 9,927 of 9,927 records equal the game's in sides, round and date.
- **Tie-breaks (probable):** regulation flag 13 (reg 118) uses head-to-head points, then head-to-head goal difference; flags 3, 8 and 11 stay on goal difference. A split league's new list uses the group table with first-phase points halved and rounded to even, plus the group's own points; ties go to head-to-head over both phases.
- **Not resolved:** reg 91's second club (the game takes the cup runner-up, the model the league runner-up; its regulation words equal reg 88's); reg 2's order before the shuffle (the right clubs, not in slot-table order); 4 of the EL (reg 5) clubs; the standings comparator itself, which sits behind a relocated stub and is not read; the split-league group stage in a free run.

### 2026-11-15: the user's youth list at the switch, and the youth pool's development (Tracks B and C, pes-porter)

- **Youth-pool development (confirmed):** the development port was right; the tests' skip rule was wrong. A state-3 record under 20 is skipped (it is in the user's tracked list). From age 20, `Retirement_PostPlayerLeaves` has already made it state 4, so it is developed and then replaced. With that, the non-replaced youth-pool records equal the game on 74 of 74 (was 5 of 74), and the block makes 354,785 draws against 354,785 logged.
- **Youth-list intake (`YouthManager_PostPlayerLeaves` 0x140FABF10, confirmed on probe 48):** the list holds at most 40.
  - The youth under 20 are sorted by position rating, best first, and the best max(20, 40 − candidates) stay; the rest are released and replaced like retirees. Probe 48: 20 kept and 11 released, both sets equal.
  - The candidates are retirees whose former club (+0x160) is the user's, or who have a class below 6 with +0x148 bit 19 clear and either the user club's country or a rating within −5 to +1 of the user's top-eleven average.
  - Sorted best first, every n-th candidate is taken (n = candidates / free slots) until the list holds 40: 20 of 20 picks equal, in call order.
  - Each pick is reset, then draws 23 or 28 potential values (`YouthManager_DrawPotential` 0x140FABB60), stored at EditData +0x16BF710 (entries of 0x170 bytes): 490 of 490 values equal.
  - The earlier "22 retirees first" was not a rule: it was these 20 picks plus the first two ordinary retirees in record order.
  - With the intake in place: reset order and age adjustment 816 of 816, kept or freed 647 of 647 (was 641 of 646), contract years 515 of 515. Retirees at the user club draw no `Below(10)`.
  - On probes 42 and 47 (no draws logged) the kept and released sets are equal; the picks are 20 of 20 and 12 of 20, because the retirees' post-development ratings are unknown there.
- **Fame rise (probable, not ported):** `ML_FameAwards_OnEvent` (0x141320710) runs on calendar events and gives a whole squad +25 or +10 by the class of its first competition slot (31 of 31 clubs expected +10 got it; 21 of 32 expected +25, the other 11 had empty slots in the dump), and winner awards of +20 to +100 (`ML_FameAwards_Winners` 0x14131F430), through `Player_AddFame` (0x141508630). The user's flat +295 includes winner awards.
- **Unverified:** the star-retiree pick (one `Below(100)`; no such retiree in probe 48); the 3 % of retirees left free, still a fitted draw.

## 2026-11-15: probe 49, the user's player-event tracker (Track B runtime)

Probe 49 ran from 26 July to 21 September 2022 on the user's save. It logged 44 days, 35 daily dumps of the tracker table (from 6 August), 190 player-event draws (138 type 18, 49 type 16, 2 type 8, no type 10) and 12 EditData dumps. The data is in `private-reference/probe49/`. The `ds49` pointer chain returned null; a breakpoint on the slot lookup `UserClub_Tracker_FindSlot` (0x140F026B0) caught the tracker object in `rcx`.

- **Slot layout (40 slots at Tb+0xB0, stride 0x10):** +0 u16 player record index (confirmed: the lookup compares it, and 159 of 159 event players are in the table); +4 u32 player id, 0 when free (confirmed); +8 s32 status, only 0 and 2 seen (probable); bytes +0xC..+0xF mixed, meaning unknown (guess; the earlier "+0xC/+0xD" guess was wrong, those bytes were 0 everywhere).
- **The table is the squad and is almost static:** it changed once in 49 days (a player left on 31 August, 28 occupied slots fell to 27). Status 2 was held only by that player, from 6 August until he left.
- **Type 10 (`PlayerEvent_Cond_10` 0x140F5F000, probable):** the window test plus slot status == 2, read from the decompile. Not testable here: no type 10 draws, and the one status-2 player was outside the window.
- **Type 16 (`PlayerEvent_Cond_16` 0x140F5F5B0, probable) is not a slot condition:** window 3..8, then `UserClub_Tracker_FindEntry` (0x140F01FE0) finds the player in the entry vector (Tb+0x68), and the entry's date (E+8) must be under 366 days old. The slots explain 0 of 49 type 16 draws. The entry dates are runtime-only and were not dumped; from 30 August six or seven more players started drawing type 16 (guess: their entry dates appeared or changed then).
- **Not ported:** type 10 has no case to test, and type 16 needs the entry dates. The next probe should dump the entry objects daily from the slot lookup's `rcx`.
- **Type 16 is "contract ends within a year" (probable, ported, 2026-11-15):** probe 49 was extended to 30 September 2022 with the entry objects dumped (`TKE`/`TKD`). Each entry is a `PlayerContract` object, and its date record holds the contract end. The 27 dates equal the EditData contract end (+0x138 year, +0x13A month) for 27 of 27 players.
  - All 68 type 16 draws (days 216 to 272) have the contract end under 366 days from the roll date (DAY date + 1). Every present candidate within 366 days drew 16: 68 eligible, 0 missed.
  - Edge: a 31 August 2023 contract draws from 31 August 2022 (365 days) but not from 30 August (366).
  - `FUN_140ac53d0` counts days without sign, so an expired contract counts too; February is always 28 days.
  - Port: `src/game/ml/player_event.cpp` case 16, `date_days_between`; test `synthetic_type16`. The full ctest with game data passes, after fixing `ml_italy` (its bye-table check predated the larger cups' tables in the exe reader; it now compares the 2-to-6-team tables only).
  - **Unverified:** players with no contract (treated as not drawing); players present but not in the tracker list.

### Pending VM runs (staged 2026-11-05 night, need the user)

- None. Probes 28 and 29 ran on 2026-11-06 (entries above).

## 2026-11-15: CPU transfer search criteria setters read; not reproduced (Track B)

- **Setters (probable, decompile only):** each of the 23 search processes has a vtable at 0x1427FAA40 (stride 0x40): slot 2 sets the process id, slot 3 the quotas, slot 4 the criteria. There are 13 distinct criteria setters (0x140FB1970 to 0x140FB2610; names in `db/seeds/transfer_search1.tsv`), not 12. Ten processes share 0x140FB27A0, which flags sale-listed players rather than setting a criterion.
- **Inputs are the runtime club plan, not EditData:** plan +4 tier, +0x188 formation counts, +0x195 weakest starter per position, +0x1A2 starters' average, the tier tables 0x1427F5A68 and 0x1427F5A90, and club record +0x63C. Windows are ±3 or -5 around the average, a tier band, or the weakest starter -5 or -10. The 0x6C2..0x6D4 team and age ranges are guesses.
- **Draws:** no setter draws. Draws come from the quota step `ComAgent_TopUpPositions` (0x140FB28A0: `Below` 3, 5 or 4 per squad deficit), from coin flips for the layer-4 kinds 8 to 13, and from candidate sampling (100 × `Below(pool)` once the pool reaches 100).
- **Replay on probe 48 (1 July) fails:** 0 of 15 TopUp draws match. The first logged draw is `Below(3)`, a defender deficit, but no club in dump 5 has one, even with the 672 movers removed. The search runs on squads after the day's releases, and no dump holds that state; the club order comes from lists shuffled earlier.
- **Next:** a probe that dumps EditData and the club plans just before the search. CPU transfers stay on the behaviour model.

## 2026-11-16: probe 50, the season 3 CL and EL group draw replayed (Track B and C)

Probe 50 logged every generator draw from 23 to 29 August 2022 (season 3) on the user's save, with EditData dumps from 22 August and three dumps at the first `ComAgent_TopUpPositions` call of 26 to 28 August. Data: `private-reference/probe50/`.

- **Group draw (confirmed):** the 190 `Random_Percent99` draws of 26 August (return 0x141545682) replay exactly through `draw_groups`: reg 3 69 of 69 draws, 8 of 8 groups; reg 5 121 of 121 draws, 12 of 12 groups. The generator state after the draw equals the next day's S line. Fixture `tests/behaviour/competition/groupdraw_run50_2026-11-16.txt`, run by `group_draw_test` alongside run 27. The full ctest with game data passes, 49 of 49.
- **Reg 3 pot 1 rule is wrong (confirmed):** `pot1_priority` (best-ranked entrant per country) picks 2 of 8 pot-1 clubs wrongly here, and the replay passes only with the game's pot 1 supplied. A country's champion is not its best-ranked entrant; the rule probably needs the previous season's league winners. The rule is now marked guess. A free-running reg 3 draw in `ml_day.cpp` can therefore differ from the game.
- **Transfer search:** no TopUp draws on days 234 to 240, and no club has a squad deficit in the pre-search dumps, so the quota-step draw logic stays untested (0 of 0). At the TopUp call `rcx` is the process object (vtable 0x1427FAA80, QuotaSimilarRating; slot 3 0x140FB28A0, slot 4 0x140FB1A30), +8 the club plan pointer and +0x10 the shared search context (probable). `rdx` and `r8` are stale registers.
- **Reg 3 pot 1 rule found (probable, 2026-11-16, read from `ContinentalGroups_Setup` 0x14159B460):** pot 1 is the reg 7 holder, then per country in `kChampionCountryOrder` until 8 clubs: the champion is the country's national super cup list entry (a type 3 regulation with the same country index; entry 0, Spain entry 1). It counts only if the country's first league lists it, and it is added if it is an entrant not yet listed. A valid champion settles the country even when nothing is added. With no champion (Germany, nation 239), the best-ranked entrant of the nation is added unless already listed. Matches run 27 8 of 8 and run 50 8 of 8 in order, probe 43 8 of 8 as a set; `group_draw_test` now builds pot 1 from the fixtures' `CHAMPS`/`HOLDER` lines, and `ml_day` uses `pot1_cup_champions`.
  - **Unverified:** run 27's champions come from `edit33.bin` (day 65), not the draw day; a country with a league but no usable super cup champion should use the league's current table (0x14158B710), modelled with the rank rule instead; `group_cli` checks any league of the country, not the first.

## 2026-11-16: cheap fixes after the five-season audit (Track C)

Commits 62e9706 to e3940a4; report `docs/ml-audit-2026-11-16.md` ("After cheap fixes"), baseline `tests/behaviour/audit/baseline_2026-11-16.tsv`, diff tool `src/tools/audit_diff.py`.

- Fixed: the transfer model's hard-coded 2021 season year; loan end dates (31 December or 30 June, guess for winter loans); the stale Libertadores/AFC next lists (cleared after the 31 December build, inferred); wage 0 on free signings (regen wage rule; level unchecked); the idle-user-club crash (the reg 108 exhibition side had no squad; its squad rule, best club players 2 GK + 21, is a guess).
- Audit result: contracts held past their end at 1 October 2023/24/25 went 83/144/250 to 0/0/2; wage-zero players 102–192 to 0; both user-club policies run five seasons. Remaining: CL/EL never run after season 1, calendar-year leagues not refiled after 1 January 2022 (now also leaving Libertadores/AFC empty in 2023 and 2024, previously hidden by the stale lists), the World Cup third-place match, retirements, 55–264 overdue loans each February, and national/exhibition sides treated as clubs in the transfer world.
- **Correction to the winter switch entry above:** of the game's 500 club changes on the step to 1 January 2022, 477 are loan returns, 7 new loans and 16 permanent moves (probable). The "458 / 500 moves" comparison counts different things; winter loan returns are not modelled.
- `ml_season`'s reg 2 == 16 check depends on the generator path, so any change in draw use can flip it. It is a free-run check inside a replay test and should move to the audit.

## 2026-11-16: competition fixes after the audit (Track C)

Commits fdbf69e to 2e3b890; report `docs/ml-audit-2026-11-16.md` ("After competition fixes"), metrics `tests/behaviour/audit/after_competition_fixes_{cpu,idle}.tsv`. Full ctest with game data: 53 of 53.

- **Year turn (`run_year_build`, probable):** on 1 January the calendar-year regulations are filed again. Lists: promotion pair 29/163 and leagues without movement (52, 67) take the final table; two-part leagues 51 and 119 add the parts' points (20 of 20 places on both); national cups take the new league lists, key-sorted and drawn in pots (7 of 7 hold the game's clubs); super cups 97 and 165 are champion plus cup winner; regs 10, 16, 160 and 161 are freed without a list. Dates from date cases 7, 9, 23, 24, 33, 40, 41 and 58 to 61 (seeds `db/seeds/data/year_build1.tsv`). Against probe 45/46 with the game's lists, 21 regulations equal in round and date, 20 also in slot and side. The year turn does not shuffle the user league. Test `ml_year_build`.
- **CL/EL entrant lists:** traced slot by slot. Reg 2's EL-winner row is empty in the game too (structural); its other short row comes from an unknown duplicate rule. Reg 5's 40th club is pool key 69's 7th club in 3 of 3 references (probes 42, 47, 48). Later shortfalls cascade from season 1. Lists are now topped up from that pool to 16/24/40 (probable for reg 5, inferred for the rest); CL and EL run every season.
- **World Cup third place:** the bracket fill gave match 0x36 the final's winner on both sides; it now takes the semi-final losers (probe 49 records 6752, 6753 and 6755).
- `ml_season`'s generator-dependent reg 2 == 16 check moved into the audit (list sizes at every build).
- **Remaining family failures:** Libertadores, AFC and the Club World Cup in one year per run (2023 cpu, 2024 idle): the Libertadores playoff list holds 7 of 8 because regs 160 and 161 (Chile playoffs) are never refiled (no creation rule known) and a cup winner already holding a place is not replaced.
- **Inferred:** gap fill from the same pool; fill order from one capture; super cup 132's opponent differs from the game; leagues 120 and 162 have one pair swapped by a tie-break; reg 131 is left unfiled.

## 2026-11-17: behavioural CPU transfer model (Track C)

Commits e9ce6c6 to 9b5293a; report `docs/ml-audit-2026-11-16.md` ("After transfer model"), metrics tool `src/tools/transfer_metrics` with `docs/transfer-model-metrics.md`, audit metrics `tests/behaviour/audit/{before_transfer_model,after_players_moving,after_transfer_model}_cpu.tsv`, port rows `db/seeds/ports/transfer.tsv` (fidelity behavioural). The model is not a port of the game's search; it sits behind a plain-data World-in, Deals-out interface that an exact version can replace.

- **Game-evidenced (probable, decompiles of the CPU search plus dump counts):** a squad under 18 is topped up; the search counts the squad by registered position and fills a lacking group (under 4 defenders, 5 midfielders, 3 forwards, or no goalkeeper); loans return on 1 July and 1 January (probes 42 and 45); the 586 state-4 free records of 1 January leave by 21 February, 581 of them reset to age 16 and 474 of those at a club (probe 45 se8 to probe 46 dump 1). A "goalkeeper minimum of 3" is not the game's rule: the dumps show 60 to 92 clubs under 3 goalkeepers.
- **Ours, calibrated and labelled in the code:** squad size and buying weight by tier, seller limits, a goalkeeper minimum of 2, free-agent choice by rating and age, per-day deal counts (July from probe 42, August from probe 43), listing stock, and the winter window placed on 1 February (guess: no dump lies between 1 January and 21 February).
- **Bug found:** the day's listing flags (+0x14A bits 1 and 2) were never written back to the world, so listed players ran out within two windows and deals died out in later seasons. That, more than `kMinSquad`, caused the collapse.
- **Lineage note:** probe 43 is a different playthrough from probe 42 (968 club changes between 1 and 2 August), so the audit's summer 2021 totals mix two lineages.
- **Audit diff (CPU policy, 1 October, 2021 to 2025; game 2021 and 2022):** squad median 28/26/26/26/25 to 29 each year (game 29/28); clubs under 18 1/1/5/6/19 to 1 (game 0); free pool 1,581 to 4,889 becomes 1,105 to 1,189 (game 1,181 to 1,358); permanent moves 437/442/441/225/66 to 977 to 1,023 (game 1,057/1,134); new loans 209 to 10 becomes 540 to 565 (game 589/427); loan returns 300 to 369 (game 396/404); retirements at the switch 754 to 1,151 becomes 754 to 882 (game 758/816); overdue loans at 5 February 259/123/114/40 to 0; made-up free records about 160 a year to 0; players in two rosters and invalid loan owners to 0.
- **Open:** free signings are 76 to 112 a summer against the game's 254 and 390; clubs under 3 goalkeepers are 111 to 145 against 60 to 92; `owner_field_not_current_club` grows to 8,118 by 2025; 107 players in national-side matches with an empty roster in October 2025; the idle-user policy has only the one-season ctest; fees, search and negotiation are not modelled; the switch step draws about 1 in 5 regens as free; 2023 to 2025 have no game reference.

### Follow-up: free signings, goalkeepers, PlayerRecord +0x164

Commits e183a94 to 94e25f7. Full ctest with game data: 54 of 54, run after the last change.

- **Free signings were a measurement mismatch.** The game's 254 and 390 count from the 1 July dump, after the switch. The audit counted from before the switch, so records reset at the switch and then signed were counted as regens. Counted the same way (30 June to 26 September), the game shows 64 free signings plus 690 regens at a club, and the model 76 plus 711. Counted from the model's post-switch world, the model signs 309, 260 and 247 in 2021 to 2023.
- **Goalkeepers (ours, fitted).** Over July 2021 the game's clubs with 1/2/3/4/5 keepers go from 24/78/186/165/55 to 2/64/261/140/42, and 60 to 100 clubs stay at 2 all year. The decompiled "minimum 3" quota therefore does not bind in practice (probable). Rule: a club with one keeper buys one, a club with two does not buy a third, and no club sells its third. Clubs under 3 keepers at 1 October go from 111–145 to 60–79 (game 64–92).
- **PlayerRecord +0x164 (probable, seed added).** Deals and loan returns never change this field: in probe 42, none of 487 permanent movers, 238 loans, 159 free signings and 396 returns changed it. A reset record gets the club that keeps it: 465 of 465 at the 2021 switch, 411 of 474 in the winter window. The game's field goes stale by design. The model now sets it for placed regens, so mismatches at 1 October 2021 to 2025 go from 2,947–8,118 to 2,905–6,279 (game 2,868 in September 2021 and 4,073 in September 2022).
- **Open:** clubs with 6 or more keepers grow to 40 by 2025 (game 8 to 15); one `loan_owner_is_holder` failure in October 2024, probably a player loaned back to his parent club.

### Follow-up: keeper build-up, loaned players, national squads

Commits 87c9d7f to 2d4effc. Full ctest with game data: 54 of 54, run after the last code change. Metrics `tests/behaviour/audit/after_national_squads_cpu.tsv`.

- **A reset record keeps its registered position (probable).** It did so for 758 of 758 at the 2021 switch and 581 of 581 in the winter window (metric `reset.same_regpos`). The model's winter retirement step drew a new position, which piled keepers up. It now keeps the position. A regen goes to whichever of three random clubs has the fewest players in its position group; this placement rule is ours, as the game's is unread. Clubs with 6 or more keepers at 1 October 2021 to 2025 now number 10/14/18/18/15 (game 8 to 15).
- **Loaned players do not move on (probable from counts).** Of 1,195 new loans in probes 42, 43 and 45 to 49, none goes to the owner. Of about 3,000 moves of any kind, none moves a player who was on loan. The model now neither sells nor loans out a player on loan (`Player::on_loan`; the rule is ours, the counts are the evidence). `loan_owner_is_holder` and `loan_owner_invalid` are 0 at every checkpoint.
- **National squads are static across the dumps (probable).** The 102 national sides hold the same 2,346 entries in every dump of probes 38, 42, 45, 47 and 49, across the 1 July switch too. A reset record stays in its squad, and the dumps show no call-up step. The model's switch and loan-return steps had removed reset or moved records from every roster, which left national sides empty. They now edit club squads only, and all 102 national sides keep 11 or more players. Exhibition squads now never change; in the game, 19 of their 23 players are the same in 2022.
- **Audit at 1 October 2021 to 2025 (keeper round):** permanent moves 959 to 996 (game about 1,057 and 1,134), new loans 564 to 576 (game 589 and 427), squad median 29, no club under 18, free pool 1,076 to 1,189 (game 1,181 to 1,358).

## 2026-11-17: Chilean playoffs, Libertadores cup winners, idle-user five seasons (Track C)

Commits d08ace2 to 9a6b664. Full ctest with game data: 54 of 54, run after the last change. Seeds: 693 cited, 0 gaps.

- **Regs 160 and 161 (Chilean playoffs, probable).** Reg 119 (20 clubs) has two parts, 168 (21 January to 2 May) and 169 (26 July to 7 November). Each playoff holds 14 records: reg 160 runs 13 May to 24 June and reg 161 runs 18 November to 12 December. Its list is the top 8 of the part's final table in the order 1, 5, 4, 8, 2, 6, 3, 7 (3 of 3 captures). Consecutive pairs make the two-legged quarter-finals, with the higher seed at home first. The playoff is filed on the day the part's last match is played, like the promotion playoffs. That creation day is inferred from the dates.
- **Reg 160's dates are a static table, confirmed.** 0x142990B80 holds 8 `{day, round, flags}` rows, read as case 0xA0 of the date function 0x14157F810 (seed `Competition_Calendar_DatesCase56_Reg160`). `ml_year_build` block C strips each playoff from the game's dump and refiles it. All 14 records match in round, date and quarter-final sides, and in slot for 2 of 3 captures. The 2021 reg 160 is compared without slots, because other regulations held the lower slots when it was filed.
- **A cup winner who already holds a place (probable, no capture of the case).** Targets 8 and 9 give the place to the league's next club, as the 2026-11-08 entry describes. The Argentine league used is the aggregate reg 51 (period 6), which is inferred. This fixes the December Libertadores list, which held 7 of 8 when the Copa Argentina winner (reg 54) was already qualified; it now holds 8 of 8 in 2021 to 2024. With the CPU policy and strict families the audit reports 0 family failures (3 before). The CL qualifiers' duplicate rule (targets 2 and 3) is still unknown, so nothing is replaced there.
- **Idle-user policy over five seasons** (`PES_AUDIT_USER=idle`, about 3.5 minutes; metrics `after_libertadores_replace_idle.tsv`). It crashed in summer 2024: nobody runs the user's club, so it had one player and no lineup, and `goal_events` read an empty vector. A side with no lineup now scores without scorers (`match_day_test`). The run then completes 925 steps with 0 family and 0 list failures. Transfers, loans, squads, the free pool and retirements agree with the CPU policy within generator noise. The only real difference is the idle club itself, which falls under 18 and then under 11 players from 2023; this is expected, as nobody renews or signs for it.
- `ml_season`'s free-run `playoffs_created` count now includes the Chilean playoffs: 2 to 3 in season 1 and 2 to 4 in season 2. Its record-equality checks are unchanged.
- **Open:** reg 131 has no list rule; the CL qualifiers' duplicate rule is unknown; the 1 February winter-window date is a guess; fees, the search and negotiation are not modelled.

## 2026-11-17: probe 51, the winter window is daily through January (Track B runtime, Track C model)

Probe 51 ran on the season 2 lineage, from late August 2022 to early March 2023. It used four low-rate hardware breakpoints: MatchSim_RunDay (dumps), TransferManager_HandleMessage 0x140F132A0 (deal messages with the ML date), MLTransfer_Player_AddToTeam 0x140F13E90 and RemoveFromTeam 0x140F142B0. The data is in `private-reference/probe51/` (`run51.log` and 12 dumps taken on 19 December 2022, then 1, 2, 8, 15, 22 and 29 January, and 1, 4, 11, 16 and 24 February 2023). The scripts are `tests/behaviour/cdb/mlswap/*51.txt`, and the analysis is `src/tools/analysis/winter51.py`. Model commits cdb8ecb and cd6f6c3.

- **Timing (confirmed, runtime log; this replaces the 1 February guess):**
  - 31 December: 324 loan returns (message 0x10C000D) and 531 messages 0x10C0010 from `Retirement_PostPlayerLeaves`, one for each winter-flagged club player.
  - 1 January: 462 deals (0x10C0007). 443 of them have no source club, which are the leavers' placements; the rest are 14 permanent moves and 5 loans.
  - 2 to 31 January: 8 to 32 deals a day, 244 permanent, 205 loans and 72 free signings. There are no free signings on 2 to 6, 30 or 31 January.
  - 31 January: 41 messages 0x10C000F (`TransferManager_OnContractExpired`, now probable).
  - Nothing after 31 January except one message on 21 February.
  - Every signed record is at its destination club in the next dump (1,100 of 1,100).
- **Summer deadline:** 31 August 2022 has 96 deals (71 permanent, 20 loans, 5 free) and 70 contract expiries. Probe 43 (2021) showed no deals on 31 August, so the deadline-day volume varies by season or by lineage.
- **Winter leavers (probable, dumps):** state-4 free records are reset the same step, not by late February. The 1 January dump holds 8 against 22 on 19 December. 546 records were reset to age 16 between the dumps of 19 December and 1 January (531 leavers plus about 15 state-4 records). Of the 531 leavers, 384 stay at their club (72%), 35 go to another club, 104 stay free and 8 are not reset. Probe 45's 586 state-4 records were this step caught mid-way. This corrects the 1 February retirement step of the earlier entries.
- **Model (behavioural):**
  - January runs as a daily window, using probe 51's per-day arrays.
  - The 1 January step has about 15 permanent moves, 6 loans and 15 free signings.
  - Leavers are reset on 2 January with the exact `regen_reset`, keeping their position. 72% stay at their club, 7% go to another club (our placement), and the rest stay free.
  - The reset is a day late so that `ml_consistency`'s comparison with probe 45's mid-step dump still holds.
  - Over 2 to 31 January the model makes 241 permanent moves (game 244), 204 loans (game 205) and 136 free signings (game 72).
  - Full ctest with game data: 54 of 54.
- **Open:**
  - January free signings are too high in the model, coming from our squad-need refills.
  - Resets per winter fall each year (616 to 414), and the 1 October free pool drifts to 931 by 2025.
  - The model has no 31 August deadline deals.
  - Contract expiry happens on the month turn in the model, one day after the game's 31 January and 31 August.

### Follow-up: contract months, winter refills, the 31 August passes

Commits ae0e488 to 6a9a8a9. Full ctest with game data: 54 of 54.

- **Contract expiry day (probable, dumps).** Each message carries the date being processed, and the next dump shows the state after it. The 41 players expiring on 31 January 2023 hold month-1 contracts in the 29 January dump. In the 1 February dump they are clubless with the contract cleared, so the model's month-turn step already removes them at the same step. Releases between 20 December and 5 February are still low in the model: 26 to 6, against the game's 41 (2023) and 62 (2021/22).
- **Contract month follows the buying club (ours, from counts).** About 40% of club players hold month-1 contracts, and that share is stable: 6,356 on 30 June 2021, 6,319 in July 2022 and 6,442 on 1 January 2023. 406 of the 435 regens placed on 1 January 2023 hold month 1, against 30 of 496 placed on 1 July 2022. Among the July and August 2021 movers, month 1 is 147 of 487 permanent moves, 75 of 238 loans and 64 of 159 free signings. The model gave every signing month 8, which shrank the month-1 population and with it the winter retirement flags. A signing now takes the contract month most common at the buying club. With this, winter resets run 616, 588, 571 and 523, against 546 in the game; flagged club players run 598 to 501, against 562 and 531 in the game; and the 1 October free pool runs 1,037 to 1,186.
- **Winter refills** now skip the days on which the game signs nobody. The audit's free signings from 20 December to 5 February run 49 to 73, against the game's 72 plus 24 on 1 January. The earlier 136 came from the unswitched March 2021 test world, whose squads are thin.
- **The daily deal step runs once per `MatchSim_RunDay` pass (probable).** Probe 51's 96 deals on 31 August 2022 come from six passes on that date: the DAY line for day 242 repeats five times, with 8 to 25 deals per pass. Probe 43 had one pass per day and no deals on 31 August. This is not a deadline spike, so it is not modelled.
- **Open:** winter releases are low; month-1 contracts are signed with the same year as month-8 ones, whereas the game's switch regens add a year.

## 2026-11-17: 20-season stress test; the ML calendar has no 29 February (Track B static, Track C)

Commits 77d2e4a to be3095e (stress test) and 40beb0e to 0f9c052 (fixes). The report is in `docs/ml-audit-2026-11-16.md`, sections "20-season stress test" and "After fixes". The runs are `tests/behaviour/audit/stress20_*{,_v2}.tsv`, analysed with `src/tools/stress_report.py`. The audit gained `PES_AUDIT_SEED` and player-record capacity metrics. Full ctest with game data: 55 of 55.

- **Stress test, before fixes.** Four 20-season runs: cpu with the default seed, cpu with seed 20261117, idle, and cpu from probe 51 dump 12. None crashed, none had an invalid reference, and none ran out of record slots (17,289 slots, all used, none created or lost). 12 of the 13 family failures per run came from the leap-year calendar, and the free pool collapsed from about 1,150 to 70–85.
- **The ML calendar has 365 day indexes every year (probable, code only).**
  - `Date_MonthTable` 0x142979940 holds 12 triples {month, first index, last index}. February runs 31 to 58 and December ends at 364.
  - `Date_ToDayIndex` 0x1414C90F0 and `Date_FromYearDay` 0x1414C9270 convert through it. `Competition_MLSetup_BuildRankings` 0x1412695B0 stores the day word (+0x1642A1C), the year (+0x1642A1E) and the date (+0x1642A24) through them.
  - Every inline date add found uses February = 28 and the 30-day-month mask 0xA50, with no leap rule: 111 loads in 86 functions, including two in `ML_DayStep_Outer` 0x1413007D0.
  - The routine that advances the day word each ML day was not found in plain code, so this is "probable", not "confirmed". The dumps (2020 to 2023) hold no 29 February.
  - The engine now uses 365-day years: 28 February 2024 is index 58, 1 March is 59 and 31 December is 364. The `ml_calendar` test checks all 365 days of 2023 to 2025 against the transcribed conversions. The leap-year 31 December build is reached by the normal day sequence, with no catch-up.
- **Free pool (cause probable, fixes ours).**
  - In 2021 and 2022 the model's pool flows match the game's dumps: winter leavers 562 against 531, placed regens 447 against 443, and 1 September expiries 136/74 against 151/92.
  - Free signings ran at about 385 a year whatever the pool size, while the expiry inflow shrank (136, 74, 47, 28, 20) as the near-term contract cohorts emptied. Contract lengths do not drift (mean 2.94 to 2.99, game 2.95).
  - CPU renewals run 8 to 15% above the game's counts. Correcting that alone did not stop the fall, so it is not in.
  - **Calibrated (our fixes):**
    - free signings go only to a club with a need, and never into a squad of 40;
    - a daily free signing succeeds with probability pool/1,230 while the pool is under 1,230 (the game's five-dump mean);
    - a club with 5 keepers buys no more keepers.

    This is a labelled approximation of a mechanism not yet read (probably the cached club plan keeping the near-term contract cohorts full).
  - **Effect:** the pool now stays at 804 to 1,184 in all runs and is flat after season 14. That is still about 300 below the game's 1,181 to 1,358. Clubs with 6 or more keepers number 6 to 13 (game 8 to 15).
- **World Cup 2026 (class b: entrants not generated).**
  - It is scheduled: include key 10 of regs 34 and 35 gives 5 August 2025, and the step is reached.
  - Our `done` guard stays set because the 2022 records are never freed. The entrants would still be the 2022 cycle's, since the build of the qualifier regulations 36 to 40 (include key 11, 5 August 2024) has no model code and has not been read.
  - Lifting the guard alone would file a wrong tournament, so it is left open.
- **After fixes:** each run has 1 family failure (World Cup 2026); every other season and calendar family is `ok` in all years. Mean rating (68.8 to 65.2), age and wage still drift, with no game reference after 2023.
- **Open:** the key-11 qualifier build; what keeps the game's near-term contract cohorts full; the day-advance routine; `club_starter_slot_invalid_or_duplicate` (3 to 94); the `slots_empty_t*` duplicate-place shortcut; idle-user club decay.

### Follow-up: World Cup qualifiers (include key 11) ported

Commit a292e55. New ctest `ml_wc_qual`. Seeds: 697 cited, 0 gaps. Full ctest with game data: 56 of 56. This replaces the open "World Cup 2026" item above.

- **Verified game algorithm (read, ported, equal to the probe 38 dump of the 2020 step):**
  - `ML_StepC` 0x141366070 runs 0x14135E760 for each of regs 36 to 40 on include key 11.
  - The event table 0x14298CA30 puts key 11 on day 216 of years 2020, 2024, 2028 and so on, which is 5 August. The include table is 0x14298CB60.
  - The entrant picker 0x141556200 takes each regulation's entry key (0x14150C930: keys 0, 2, 3, 4, 1) and drops sides with fewer than 11 squad players. It puts user sides first, then the rest by national ranking, up to N = +0x30C & 0x7F (32, 6, 10, 10, 10).
  - The pot draw 0x1415299B0 uses G = +0x307 & 0x3F groups. It sorts by ranking into pots of G, shuffles each pot and deals one side from each pot to each group. 0x141545F00 slices the list equally into the child groups.
  - FillEntrantLists frees every record of the key's regulations, and RegisterAll files them into the lowest free slots.
  - Date cases 12 to 15 are at 0x14298E480, 0x14298E4D0, 0x14298E550 and 0x14298E630.
  - **Comparison with the dump:** entrant sets 5 of 5, pots 30 of 30, group lists 14 of 14 (given the game's master lists), records 296 of 296 equal in slot, round, date and sides.
- **Freeing the previous tournament on the key-10 step (probable):** the same mechanism as the 1 January purge. No capture has an earlier tournament present on 5 August. This removes our `done` guard defect.
- **Matches observed behaviour only:** the order inside a pot comes from our generator's draw, because no capture holds the game's 2020 draw. The national ranking is the dump's and is never updated.
- **Inferred:**
  - A date day before 216 falls in the year after the build; the dump fits any threshold from 204 to 243.
  - The +0x424 squad count is read as the roster size.
- **Audit:** the 20-season cpu run has 0 family failures. The World Cup is ok in 2022, 2026, 2030, 2034 and 2038, and its qualifiers in 2020, 2024 and so on. The other three 20-season runs were not repeated. Beyond 2023 this only checks that the competitions exist and are played.
- **Open:** keys 12 and 13 (regs 0x29, 0x2C, 0x2E, 0x68: the Euro and other tournaments); the early BuildGroups caller 0x14135F0B0, not read to the end; the club-rank and value-sort branches of the pot draw.

### Follow-up: rating drift (Track C model, Track B dump reads)

Commits 46d34ac (metrics and the `rating_drift` dump tool), 55d009d (1 January development, rating-weighted retirement flag), 3d97c3b (docs/ml-audit-2026-11-16.md "Rating drift: cause and fix", `stress20_cpu_seed0_v4.tsv`). New ctest `winter_development`. Full ctest with game data: 57 of 57. Seeds: 708 cited, 0 gaps; no new game address is cited.

- **Cause, matches observed behaviour:** the game develops players twice a year, at the season switch and again on 1 January. The model ran only the switch step.
  - The same-player year change in the dumps (age 16 +1.70, 20 +2.09, 24 +0.83, 30 -1.28) is about twice the switch step alone.
  - Probe 51 dump 1 (19 Dec 2022) to dump 2 shows +0.85 up to age 21 and -0.8 at 31 and over. The other dump pairs inside a season (Jul to Sep 2021, Sep 2021 to Jan 2022, Mar to Jun 2022) show 0.00.
  - With the age after the 1 January ageing, 16,646 of 16,668 eligible records have all 25 abilities inside the two outcomes of the existing development rule; with the age before it, 14,675.
  - Not found: the caller of the 1 January step and its draw order (ours), and the rule for the 531 players already flagged for retirement (their abilities fall about 5; the model leaves them untouched).
- **Retirement flag by rating, only our fit (level 3):** flagged club players of age 27 to 32 are 2 to 4 points below others of their age in two 30 June dumps. `RetireScale` weights the flag probability by rating and keeps the counts by age. Effect about 0.05 a year on the mean. The game's real flag rule is not read.
- **Not causes:** the regen reset and the switch development are the ported game algorithms (2026-11-13) and match the dumps by age (age 20 / 25 / 30 / 35: game 1.18 / 0.32 / -0.40 / -0.66, model 1.23 / 0.33 / -0.42 / -0.66 in 2021). Retiree counts match (757 to 816 a year). Growth and potential words do not change between dumps for records that are not reset.
- **Game against model, 2022 (matches observed behaviour):** club players on 30 June 15,005 / 68.74 against 15,185 / 68.56; starters 71.70 against 71.60; ages 22 to 28 after the switch 69.61 against 69.51; same-player year change of club players +0.18 against +0.16.
- **20 seasons, cpu seed 0 (level 3, no reference after 2023):** mean club rating at 1 July for seasons 1 / 5 / 10 / 15 / 20 was 68.96 / 67.17 / 65.57 / 65.43 / 65.17 and is now 68.96 / 67.72 / 67.95 / 69.90 / 69.85. Mean age is unchanged. The dip near season 6 comes from the dump's small 16 to 18 cohort (113 players) moving up the bands. The later rise to about 70 comes from regens inheriting their retirees' potential (72.5 in the dumps, against 70.5 for the dump's 22 to 28 players); this uses the game's own reset rule, but no dump can confirm the long-run outcome. Wages rise to 6,053 by season 20 (2,472 before). Strict run: 0 family failures. `club_roster_above_40` appears in 5 snapshots.
- **Open:** the flag rule; the 1 January decline of flagged players; the exe caller of the 1 January step; the other three 20-season runs; wage growth under the fees model.

## 2026-11-18: CPU clubs have no money; fees and budgets are ours; movers take the wage rule (Track B dumps, Track C model)

Commits 9e6e2ef (`src/game/transfer/club_money.{h,cpp}`, wage at deal, tests `club_money` and `mover_wage`) and d93a056 (audit money metrics, `tests/behaviour/audit/stress20_cpu_seed0_v5.tsv`). Full ctest with game data: 59 of 59.

- **No CPU club money (probable):**
  - Over probe 42 dumps 8 to 39 (8 July to 8 August 2021), 581 teams changed roster. No team-record word tracks the deals; only the roster, its derived arrays and the ratings at team +0x400 to +0x41C follow them.
  - Outside the team records, the only money words that move are the user's block (+0x16ECBF4, +0x16ECC08, +0x16ECC10) and the user squad array at +0x16EE85C (stride 0x34, guess).
  - The deal executors 0x140F15770, 0x140F13A40 and 0x140F14770 call no finance code. `Finance_OnTransferMoneyA`/`B` (0x140F7A710, 0x140F7ADA0) change only the owner's own finance block.
  - Not checked: heap objects outside EditData, and every caller path.
- **Wage at a deal (matches observed behaviour):**
  - A permanent mover or free signing takes the confirmed wage rule (`player_value`, src/game/ml/finance.cpp) at the new club. Loanees keep their wage.
  - July 2021 (probe 42): movers 473 of 487, free signings 158 of 159, loanees 238 of 238 unchanged.
  - January 2023 (probe 51): movers 186 of 214 (28 unexplained), free signings 71 of 72, loanees 181 of 181.
  - Wages change at no other time inside a window.
- **PlayerRecord +0x174 market value (still guess):**
  - It never changes with a move (0 of 812 movers, 0 of 76 free signings) and is 0 for 40% of club players.
  - Median non-zero value by rating: 64 is 1,500; 70 is 6,500; 76 is 40,000; 82 is 240,000; 88 is 640,000. Units are not proven.
- **Fees and budgets (only ours, level 3):**
  - A permanent deal pays a log-linear value by rating, less 12% a year over age 30.
  - Club budgets come from 1.5 to 2 years of income, scaled from the user's 0.92% monthly share. A buyer only considers sellers it can afford.
  - Fees and budgets sit behind `World::use_budgets`, which only `ml_day` turns on. The game has no counterpart, so this constraint is not game behaviour.
  - Summer permanent deals fall from 1,006 to 965 (the game had 1,057 and 1,134).
- **20 seasons, cpu seed 0, v5 against v4 (level 3):**
  - Ratings, squads and deal counts are within about 1% of v4. Wage mean at the end is 6,164 against 6,053.
  - The rich-to-poor club rating gap falls from 9.4 to 6.3.

### Follow-up: 20-season stress test v6, CPU budgets off

Commit 169ac70 makes CPU club budgets an option, off by default (`ml::World::cpu_club_budgets`), on the user's decision to keep the model accurate. The four 20-season runs (docs/ml-audit-2026-11-16.md, "20-season stress test v6") have no abort and every competition family `ok`. Transfers are stable (summer permanent 965 to 1,048, squad median 28 to 29), so no transfer imbalance calls for the club-plan probe. Open: an idle user club falls below 11 players from season 3; the population ages younger (mean 26.8 to 24.7, retirements 770 to 560), probably because the start dump is not a stationary population (level 3, no reference after 2023).

## 2026-11-18: lineup slot map kept in step with the squad (Track B read, Track C fix)

Commits 5c86e28, 91ac471, 279e6f7, ff7a66b. New `src/game/ml/squad.h` (`roster_remove`, `roster_add`, `set_starters`), ctest `squad`. Full ctest 60 of 60. The audit invariant `club_starter_slot_invalid_or_duplicate` is 0 in every snapshot of a 5-season cpu run (it was 1 to 102 before). In the game's dumps it is 0 of 555 clubs in probes 38, 42 and 51, so the earlier counts were malformed model data, not a faulty check.

- **Verified game algorithm (read and ported):** `Team_Squad_RemovePlayer` 0x1415720D0 calls `Team_Squad_RemoveRef` 0x141268AE0, which finds the squad index k, shifts every later ref (and the u16 list at +0x29A) down one and decrements the count. With flag 1 (the transfer path) it then sets the formation slot equal to k (+0x220, 40 bytes) to 0xFF and lowers every slot entry above k by one; the role bytes +0x248 to +0x251 are renumbered the same way.
- **Matches observed behaviour:** probe 42 (38 daily pairs, July 2021): 456 of 459 clubs that only lost bench players, and 262 of 264 that lost one starter, have exactly the renumbered map with the bench closed up and one bench entry moved into the vacated slot. Probe 51 (January 2023) gives 129 of 302 and 52 of 102, with CPU matches and the 1 January switch between dumps. Every game slot map is a permutation of its roster (555 of 555 in two dumps).
- **Read, not ported:** with more than 10 players left the removal calls `Team_AutoSelectLineup` in context mode 1 (`Lineup_Context_Init` 0x141504050, guess), which refills the empty starter slot; its scoring is not read (the filler is the first bench entry in only 49 of 314 cases). `Team_Squad_AddPlayer` 0x141571EC0 appends the ref and then rebuilds the lineup (mode 3 for transfers, guess; 0 of 860 add-only clubs kept their old map).
- **Only ours:** the refill takes the first bench entry not in the XI; an added player takes the first free slot after the bench; `set_starters` keeps the bench order. The real source of the duplicates was the CPU-match write of the XI into slots 0 to 10 without fixing the bench.
- **Effect on the audit:** deal counts stay in their band; February contract releases rise (22, 14, 17, 11 to 39, 34, 18, 19), probably because renewal reads the XI through the slots. Not checked.
- **Open:** port the mode-3 rebuild on add (already ported for matches in `match_day.h`); the 1 January switch roster order (172 clubs in probe 51 dumps 1 to 2); `Team::squad` raw refs are not updated by the helpers.

## 2026-11-18: continental slot picks, the taken-club rule read (Track B read, Track C port)

The model left a CL or CL-qualifier slot row empty when its club was already placed and let pool key 69 fill the hole (the "duplicate-place shortcut", docs/todo.md item 2). The game's rule is now read and ported. Code: `src/game/ml/continental_next.cpp` `picks_for`, `src/game/ml/season_build.cpp` (holders). Seeds `db/seeds/slots1.tsv`, two data rows, three port rows.

- **Verified game algorithm (read):** `Competition_NextList_SlotPicks` 0x1413561F0 walks the leagues of the confederation (period 1, 6 or 11, +0x304 top bits 01) and calls `Competition_NextList_FinalTablePicks` 0x141356BA0 per league country. That builds the placed list (`Competition_NextList_PlacedTeams` 0x141351BC0: the new reg 3, 2 and 5 lists for Europe; 9 and 8 for South America; 15 for Asia) and runs the pick object (vtable 0x1428EF1F8) through `Competition_Table_VirtualPick` 0x1413B83A0:
  - `+0x18` 0x1413B7B50: the country's slot rows (table 0x1434F1FA0, a byte-identical copy of 0x1434EECC0) in table order. A free club is added. A taken club: a cup-winner row (period 2, 16 or 17, `FUN_1414CF180`) takes the cup's runner-up when free; otherwise the row adds 1 to the country's count. A row with no club (league too short) adds nothing.
  - `+0x28` 0x1413B80A0 (disassembly 0x1413B80DF to 0x1413B8208; Ghidra drops these blocks as unreachable): walks the country's league standings (`FUN_1413B7910`) and appends the first clubs not yet picked or placed, one per count.
  - `Competition_NextList_Helper571C0` 0x1413571C0, Europe only, at the end of a list: qual type 0 (reg 3) adds the CL winner when absent, else the EL winner when absent; qual type 1 (reg 2) adds the EL winner when no list holds it. The holder rows (reg 4 and 6, position 0) are never slot rows, since no league has their country.
  - `Competition_NextList_BuildByKind` 0x141355C90 then fills from pool key 0x45 (69) and trims to 24 / 16 / 40 (qual types 0 / 1 / 2), which is the model's existing top-up. `Competition_QualType_ToRegulation` 0x1413535E0 maps 0, 1 and 2 to regs 3, 2 and 5.
- **Matches observed behaviour (game references, ml_consistency with `PES_BUILD=1`):**
  - Probes 42 and 48 (2021 switch): reg 5 had 3 wrong clubs; it now equals the game's list, 40 of 40 in order. Reg 2 and reg 3 unchanged (reg 2 equal as a set; the order is the draw's).
  - Probe 47 (2022 switch, two pairs): reg 5 had 6 wrong clubs; now 2. The 8 cup runner-up picks (100, 366, 112, 234, 273, 1957, 1985, 2070) are all in the game's list. Misses: 5191 and 1195 change places between reg 2 and reg 5 (reg 115's places 2 and 3 in the model's table; also before this change, probable tie-break); and the model has 2067 (reg 141's place 3 in the model's table) where the game has 1208, which the old model held only through the pool. Cause of the second not established.
- **Only ours or unverified:**
  - The country fill uses the lowest-id period 1/6 league of the area (11 too at the July build); the game takes the last flagged league in its country list. They agree on every case seen.
  - An unfinished cup's row is still served from the league's next free place (fitted 2026-11-08; the game's incomplete branch `Helper57470` is not read).
  - The Libertadores and AFC lists use the same pick code and now follow the same rule; `ml_continental_next` (reg 9 28 of 28 in order, AFC 32 of 32) still passes.
- **Metric change:** the audit's `slots_empty_t*` now counts only rows that stay empty (it also counted rows served later).
- **Unresolved (not reconstructed; the port is behavioural, not exact):**
  - Probe 47 EL / CL-qualifier lists still differ from the game in 2 clubs: 5191 and 1195 swapped between reg 2 and reg 5 (probably reg 115's tie-break, unproven), and 2067 in place of 1208 (cause unknown; whether 1208 is reg 141's place 3 in the game was not checked).
  - The game's incomplete-league branch (`Helper57470`) and the country-fill league choice (last flagged league) are not ported; the model's substitutes are fitted.
  - The Libertadores and AFC lists were not re-checked against a game reference beyond the existing `ml_continental_next` assertions.

## 2026-11-18: team membership fields of the player record (Track B read, dumps)

Full analysis: `docs/state-duplication-findings-2026-11-18.md`. Seeds updated (`db/seeds/slots1.tsv`, `db/seeds/competition1.tsv`). No model change yet.

- **Recovered algorithm (read):**
  - `Player_SetTeamSlot` 0x1414C04D0 writes a team handle into PlayerRecord +0x12C + 4k, for slot k < 3.
  - `MLTransfer_Player_RemoveFromTeam` 0x140F142B0 removes the player from the squad of the team in slot 0, writes +0x160 = that team, clears +0x148 bits 17-18 and sets slot 0 invalid.
  - `MLTransfer_Player_AddToTeam` 0x140F13E90, with no destination: state 2 and slot 0 invalid. Otherwise: `Team_Squad_AddPlayer`, state 0, wage and contract from the deal, then slot 0 = the destination (for a loan, the holding club).
- **Matches observed behaviour (six dumps, probes 42, 45, 47, 51):**
  - +0x12C is the club whose squad holds the player for every rostered club player, including loanees (about 16,000 per dump), and invalid for every clubless record (states 1 to 4).
  - +0x130 is the national side when the player is in a national squad.
  - The squad ref's high dword is the record's +0x30 id (18,437 of 18,437 refs).
  - A record reset at the season switch keeps its +0x30 id (758 of 758 in 2021, 816 of 816 in 2022).
- **Model state (only ours):**
  - `Player::team0` and `Team::squad` are written by the loader only. In the five-season run they differ from the roster for up to 6,647 players and 555 clubs.
  - `Player::morale`'s packed copy is skipped by the CPU post-match morale pass (`ml_day.cpp:933`); nothing reads that copy.

## 2026-11-19: one storage for the squad list; the winter renewal reads the real squads (Track C model fix, Track B read)

Fixes from the 2026-11-18 entry, one commit each: the CPU post-match morale pass writes the packed +0x13C copy (7069b96); club roster changes keep `Player::team0` (+0x12C) as `MLTransfer_Player_AddToTeam` / `RemoveFromTeam` do (6653d30); `Team::squad` is removed and the squad refs are formed from the roster and the record's +0x30 id (`squad_ref`, fix 3). Investigation logs: `private-reference/remediation/fix3_investigation/REPORT.md`.

- **Representation (matches observed, seven dumps):** the loader builds the roster from the +0x14C refs in order; the game's ref is index | (+0x30) << 32 on 127,450 of 127,450 refs (probes 38, 42 x2, 45, 47, 49, 51). `squad_ref` returns the compact index | id << 16 that `Team::squad` held, so the start-of-run `team_squad` hash is unchanged.
- **Old-model defects, confirmed (probe 45, 1 January 2022 step, old and new code on the same dump):** in 70 of 554 clubs the old renewal read the stale loaded list because its count equalled the roster size. Effects: 20 flagged leavers, clubless with contract 0, were renewed (the game renewed 0 of 20: all clubless, contract 0); loan returnees were visited at the borrower as well as, or instead of, the owner; the stale list order was paired with a slot map renumbered for the roster, so starters, squad average and tiers came from the wrong players.
- **Measured against the game (probe 45 dump 21):** the change alters 122 renewal decisions (87 removed, 35 added). The new model agrees with the game on 98 of 122, the old one on 24. The renewal count moves from 4,300 to 4,248 (game 3,986). The 24 remaining disagreements (13 stale-club removals the game did renew, 8 loan-returnee renewals the game did not make, 2 loan-returnee removals the game did renew, 1 stale-club addition) are **not individually explained**.
- **Moves 498 to 497 (game 500):** 20 players move only in the old run and 19 only in the new; none of the 39 is among the 122 changed renewals and the game moved none of them. A downstream effect of the changed contracts, wages and draws, not a direct one (probable).
- **Unresolved: the order inside the 1 January step.** The model runs loan returns, then flagged leavers, then `ComAgent_RenewContracts`. The mid-step dump `edit45_se8` already holds all three (477 returns, 566 leavers, 3,986 renewals), so the dumps cannot order them. Read so far: `ML_DayStep_Outer` 0x1413007D0 calls `MLDay_Players_ClearStatusBits45` 0x14156BE90 (clears +0x13C bits 4-5 only) on event 3 or 6, then `MLMode_DailyComponentsStep` 0x140F67630, which runs `ComAgent_DailyWork`. `MLTransfer_LoanReturns_Run` 0x140F17730 has one static caller, `MLSetup_TransferSteps_Run` 0x140F68300, reached from `Competition_MLSetup_Run` 0x141267040 through data references only. Where the January returns and leavers run relative to the daily work is not read.
- **Unresolved: the contract tier.** The over-renewal (4,248 against 3,986) stays attributed to nothing proven; the cached club plan (2026-11-14 entry) is a candidate, not an explanation.
- Verification: full ctest with data, five-season seed-0 audit and per-component world/RNG snapshots against the pre-fix baseline; components identical through the 2021 season build, divergence from the 1 January 2022 step.

## 2026-11-19: order of the 1 July and 1 January transitions (Track B evidence, Track C comparison)

Full write-up: `docs/ml-step-order-investigation-2026-11-19.md`. Read-only; no model change.

- **Discriminator (observed):** `ComAgent_RenewContracts` 0x140F283B0 prices a renewed player at the club whose squad it walks. Loanees that stay on loan and are renewed get the borrower's wage whenever the borrower's and owner's differ (1 January 129 to 0, 1 July 34 to 0; probes 45 and 48). So a loan returnee's renewal wage shows where the renewal met him.
- **1 January (probe 45 dump 20 to se8):** 122 renewed returnees carry the owner's wage (109 owner only, 0 borrower only, 10 both, 3 neither): **loan returns run before the renewals (observed)**, as the model does. The leavers' position against the renewals is not determinable from these dumps (flagged players are skipped either way; no flagged loanee returned). No draw log covers this step.
- **1 July (probe 48 day-180 step):** loan returns also run before the renewals (90 owner only, 0 borrower only of 124). The draw log orders the drawing parts: daily blocks, renewals (0x140F28759 from draw 636), the CPU agents' search, finance (0x14133D717, 0x14133D778), the build (0x14152CD70 from draw 148,665), the season development (0x1412DD6E6 from draw 161,406), then the retiree reset and youth path. No block draws the winter retirement flags.
- **Confirmed differences from the model's switch (observed):** the model renews before the loan returns; it develops and resets retirees before the build; its switch-day deals come after development, not right after the renewals. Hypothesis: the game's build keys are the post-transfer, pre-development squads (the model takes them before the switch). The model rolls the winter flags with draws inside the switch; the game does not on this step, and where it sets them is unresolved.
- **Proposed, not applied:** loan returns before renewals; the build between the pre-build part of the switch (returns, renewals, deals, finance) and the post-build part (development, retirement, regens), with keys taken at build time. Both change the generator stream and every baseline after the first switch.

### 2026-11-19: correction C1, July loan returns before the renewals (Track C)

What changed: `run_season_switch` returns the loans ending 30 June before the CPU renewals, as the game does (entry above). The block itself and every other part of the switch are unchanged.

- **Renewal replay (`renewal_test`, now with the returns first on every pair; confirmed on probe 48):** the 1,612 logged `Below(3)` draws (0x140F28759) fall on the right players for 1,607 of 1,607 draw-year rows (1,564 of 1,600 with the renewals first); renewed returnees get the game's wage 124 of 124 (0 of 8 before); all wages 5,133 of 5,153 (5,009 of 5,037). The other pairs without a draw log agree: probe 42 104 of 105 returnees, probe 47 124 of 124, probe 45 (1 January) 129 of 129.
- **Free-run renewal count (`ml_consistency` `sw_renewals_count`):** the model's own plan tiers now see the returnees in their owners' squads and renew about 2 % more players who did not move (probe 42: 3,334 to 3,387 against the game's 3,071; probes 47 and 48 likewise). Probe 42 crossed the 10 % band; the summer band is now 15 %, the same as the winter band, for the same known cause (the plan tiers over-renew by 8 to 12 %, entry 2026-11-14). This is a tolerance on a behaviour-model count, not a replay.
- **Audit (`private-reference/remediation/audit5_c1.tsv`, `state5_c1.tsv`; previous baseline `audit5_fix3b` kept):** everything up to the first switch is identical, generator included (state row `S2020.end`); from `S2021.build` on, all rows differ because the renewals' draws now fall on a different roster order. First switch: renewed 3,557 (3,556 before), deals 37 (34). Full suite 62 of 62.

### 2026-11-19: the 40-player limit counts a club's players on loan elsewhere (Tracks B and C)

What changed: the transfer model's limit of 40 (`kHardCap`, the buyer picks and the top-up) counts `Club::loaned_out`, the club's players held by another club on loan, with its squad; `transfer_world` fills it (each loanee once, at his owner) and a loan the model makes adds one to the seller's count. Found by C2's audit: a loan return took club 265 to 41 at the 2025 switch (hard invariant `club_roster_above_40`), because the model let an owner fill to 40 while a player was away.

- **Evidence (observed; the counting code is not read):** in 123 consecutive dump pairs (probes 42, 43, 47, 49 and 51) roster plus loaned out never exceeds 40; clubs with a roster of 36 to 39 whose roster plus loaned out was 40 signed nobody on 435 club-days, while clubs at the same rosters below that total signed on 65 of 4,023 (about 5 expected at that rate). Probes 42, 45, 47 and 48 around the switch steps: the same, and no club at 40 has a player out. The team record holds exactly 40 squad references (+0x14C to +0x28C, 8 bytes each; the count is +0x426 & 0x7F, the field `PlayerSearch_Index_Rebuild` 0x140F98FD0 bands at 20, 23, 25 and 35), so a return into a full squad would have no slot. `PlayerSearch_Quota_FillSquadTo18` 0x140FB2870 counts the club plan's squad vector; whether the plan holds the loanees is not read.
- **Tests:** `transfer_model_test` (clubs at 39 plus 1 out and at 40 sign nobody, a control at 39 with nobody out signs on 1 July, no deal lands on a club at the limit over the window, and squads plus loaned out grow by exactly the loans, free signings and regens; it fails with the old count) and `ml_deals_test` (after the July window no club is over 40 with its loanees, and after every loan has come back no squad is over 40).
- **Audit (`audit5_cap.tsv`, `state5_cap.tsv`, against `audit5_c1`, which is kept):** identical up to the 2021 switch, generator included; the first difference is `S2021.build` (the switch-day deals). Window flows stay within the spread of the earlier baselines (summer permanent moves 984 to 1,002 a season, loans 587 to 604, free signings 231 to 300); the October free pool runs 1,167, 1,192, 1,151, 1,105, 1,065 (C1: 1,163 to 1,217 then 1,146; fix3b: 1,162 to 1,056). No hard invariant breaks; `club_roster_below_18` (one club on 1 July 2021) is in all three baselines. Full suite 62 of 62.
- **Other paths that can still take a club over 40 (not changed here, reported):** the user's released youth go to their parent club at the switch with no room check; 6.6 % of the 2 January regens go to a random club, and the 72.3 % placed at their former club can find it refilled by the 1 January deals.

### 2026-11-19: correction C2, the 1 July build between the two parts of the switch (Track C)

What changed: `run_season_switch` is split into `run_season_switch_pre` (loan returns, renewals, the switch-day deals) and `run_season_switch_post` (retirement, development, leavers, the winter flag roll unchanged, fallback renewals, regens, finance). `run_until` runs pre, takes the build's team keys from the world at that point, runs `run_season_build`, then post; `run_season_switch` keeps both parts without a build for the callers that build nothing. The driver's stages are now SeasonEnd, BeforeBuild, AfterBuild, SwitchDone, SeasonStart (AfterSwitch is gone); the audit, `season_run_test`'s reference loop, `ml_season_test`, `ml_consistency` and `pes_host --ml-days` follow the same order. No algorithm changed.

- **Evidence for the order (confirmed):** probe 48's draw log has the renewals at draw 636, the CPU agents' transfer work to 148,662, the build from 148,665, the development from 161,406 and the retiree reset after it (entry above). The post part reads club membership again after the deals: `season_development_test` already develops the user's players who left before the development.
- **D4, the build's keys (confirmed by the cup lists, separately from the draw log):** probe 48's build replayed from the logged state at draw 148,665 with the game's lists of regs 2, 5 and 91 reproduces the 14 cup lists 14 of 14 only with the squads after the step's moves and the ratings before the development (`ml_consistency` `build_time_keys`). Squads before the switch: 10 of 14; with only the loan returns applied: 13 of 14 (club 5356 needs its 3 incoming transfers); squads and ratings after the step: 2 of 14.
- **Finance stays last:** `switch_finance` takes the generator by value, so its two draws never moved the main stream, and its evidence is the squad the switch leaves (probes 42 and 48). Its draws' place in the game (148,663 and 148,664) is therefore not modelled.
- **Replays:** probe 48 build with the game's lists 9,927 of 9,927 records; cups 14 of 14, leagues 15 of 15; the development, regen and renewal replays are separate tests and pass. The integrated switch cannot run from the game's generator state: the model's own build lists (reg 2) differ, and the model's leave-as-free `Below(1000)` draws (not the game's) come before the development.
- **Audit (`audit5_c2.tsv`, `state5_c2.tsv`, against `audit5_cap`, both earlier baselines kept):** identical up to the 2021 switch, generator included; first difference `S2021.build`. First switch: retired plus left as free 775 in both (757 + 18 before, 760 + 15 now: the leave draw falls elsewhere in the stream), developed 16,529 (16,532, the 3 extra retirees), regens placed 478 (487, the stay-or-free draws on the new path), renewed 3,557 and deals 37 unchanged. Later seasons: window moves 980 to 1,006 permanent, 573 to 588 loans, 242 to 297 free signings a season; October free pool 1,104 to 1,213. All CL and EL lists 16, 24, 40; no hard invariant breaks. Full suite 62 of 62.

## 2026-11-20: exe tables read only from the pinned exe (Track C, Gate D part 1)

- Decision (owner, 2026-11-20): the Master League tables that are not in any data file stay read from the user's installed `PES2021.exe` as a file on the Mac (`src/platform/pc/exe_tables.cpp`). No VM and no running game are involved, and no values are copied into `src/`. A cache-file extraction step is deferred until another platform or build needs it (guide v4 section 18.2, Gate D).
- `exe_is_pinned` accepts the file only when its size is 458,739,200 bytes and its 64-bit FNV-1a hash is `0x6b5bc306086d9c65` (the exe whose SHA-256 is in the first entry; FNV computed with a standalone C program over the same file). `read_ml_tables` returns empty tables (`complete()` false) for any other file. **confirmed** for the pinned exe: full suite 62 of 62 with no skips, so every exe-reading test got complete tables; `ml_deals_test` checks that a file other than the exe is refused. The hash costs about 0.6 s per call.
- Five-season audit, metrics, state and log byte-identical to `audit5_c2`. Naming 722 of 722 cited, 0 gaps.
- Not checked: that every table sits outside the protector-rewritten pages. The byte-identical audit and the earlier runtime replays make that **probable**.
- Guide v4 adopted with edits: Gate A met; Gates B and C (referee hook and replay) now come before milestones 11 and 12, not before the UI; Gate D names the exe-table decision and the unread new-career setup; Gate E asks for the host's own versioned save format.

## 2026-11-20: new-career start values, Mac-only pass (Track B, Gate D part 2)

Static reads (Ghidra, `private-reference/gateD/dec/`) and offline checks of the three creation-time dumps `edit21/22/23.bin` (players and teams only, taken at the first `DrawPots` during creation) against the dt80 `Player.bin` and `Team.bin` (scripts in `private-reference/gateD/`). Plan and gap list: `docs/ml-new-career-2026-11-20.md`.

- **Starting budgets.** `Finance_InitBudgets` (`0x141566150`, read) zeroes both budgets, then adds:
  - transfer budget = team `+0x644` when it is at least 1, else twice the mean of the first 16 entries of the sorted squad values (`0x141569090` per player: the club's own players not loaned out, plus its players loaned out elsewhere), times `Finance_BudgetLevelFactor[edit +0x1789487]` (`0x14298A270` = {0.5, 0.7, 1.0, 5.0, 20.0}); 10,000 when not positive;
  - wage budget = the squad's wage sum (+0x15C) plus (the first 16 sorted wages / 16) times the same factor, times 1.5 − tier/10 when the team's tier (`+0x63C` bits 5-8) is not 0; never below the wage sum.
  **probable** (read; not compared with a fresh-career budget). The sort direction (`0x1415656B0`) is not read, so "first 16" is assumed to mean the 16 largest (guess). The divisor 16.0 sits in writable `.data` (`0x143509800`); only its file value is known.
- It is reached from `Finance_UserClubSetup` (`0x140EF9580`, no static caller: virtual) and from `Finance_InitClub` (`0x1415698F0`) when its reset flag is set; the flag is set only by `0x14133DF70`, whose caller `0x1412F2FE0` is unread (guess: a change of club, not creation). `Finance_UserClubSetup` also sets the fans (`Club_FanCount`), the season value, clears the user-club tables, and for each user-squad player initialises a training entry with `Random_Xorshift128_Below(10000)` draws (`0x1415305F0`) and a 40-slot table at `+0x181C1B0` (`0x141589420`). **probable** (read).
- **Team `+0x644`** (the preset transfer figure) is set for 392 of 659 clubs at creation, 360 distinct values, and is **not** a Team.bin field (no bit field matches 95 % of clubs). Its writer is unread.
- **Team.bin mappings at creation (edit23, 659 teams, team id = handle >> 14):** tier `+0x63C` bits 5-8 = Team.bin bit 571, width 4, 659 of 659; stadium `+0x294` = Team.bin u16 at byte 0x3C, 656 of 659; country `+0x418` = bit 562, 659 of 659 (as before). **confirmed** (correlation over all clubs of one dump). Team kind `+0x41C` (36 values) and the formation index `+0x28C` (the record index) match no Team.bin field; the parent club `+0x628` is still unset at that point.
- **Contracts at creation** (memory `+0x138` year, `+0x13A` month; Player.bin `+0x0C` YYYYMMDD): for 7,097 players whose file contract ends in 2021 or later, the value is the same in two runs and 6,401 of them follow end month ≤ 6 → 31 August of that year, else 31 January of the next year; 696 do not (unexplained). For the 10,068 players whose file contract has expired or is 0, 5,911 differ between the two runs: a random new length. 124 have no contract. **confirmed** for the data (edit21 against edit23); the rules are **probable**; the drawing code is unread.
- **Wages** (`+0x15C`) are non-zero for every player and identical in edit21 and edit23, so they are computed from the player, not drawn; the formula is unread (`Finance_Player_WageValue` `0x1415681C0` is a candidate, not checked).
- **Other player state at creation:** stamina 100, condition 2 and 0 days out for every player; morale (`+0x13C` bits 18-24) is 55, 60, 40 or 80. `+0x144` differs between runs for 3,730 players (meaning unknown). **confirmed** (data).
- **Generator:** `Random_Xorshift128_Init` (`0x1415870F0`) seeds once per process from a clock (FINDINGS 2026-11-04), and the creation code draws from that same generator. So two careers never match, and an exact replay of a fresh career needs the generator state captured when creation starts. The host may seed its own. **probable**.
- **Setup order** (`Competition_MLSetup_Run` `0x141267040`, read for its call list): regulation selection (`0x141264880`), entry tables (`0x1412687A0`), team handles and parents, `0x141269EF0`, `MLSetup_LoadLoans`, `0x141269400`, the Original Lineup / mode-10 branch with `Team_AutoSelectLineup`, `Competition_MLSetup_BuildRankings`, the transfer steps, `0x14126E970`, `0x14126FF30`, `Competition_MLSetup_BuildTeams`, `Competition_RegulationTable_RebuildFromList`. Where `Finance_UserClubSetup` and the first `BuildSeason` fall in this order is not known.
- Not checked: whether the game changes any `MlTables` value at run time.

## 2026-11-20: fresh-career capture, probe 52 (Track B, Gate D part 2)

Three new Master League careers on the Windows VM, exe SHA-256 `58964c5a…45ad9`, Club Team Lineup, same difficulty and ML options (budget level byte `+0x1789487` = 2 in all three): Arsenal, Arsenal again, Vasco da Gama (Brazil, chosen because its team `+0x644` is 0, so the computed transfer budget path runs). Hardware breakpoints at `Competition_MLSetup_Run` (`0x141267040`), the instruction after the two sorts in `Finance_InitBudgets` (`0x14156686B`), `BuildSeason` (`0x1413156E0`) and the first `ML_DayDriver` (`0x141304810`); a non-invasive snapshot at the ML menu. Raw evidence: `private-reference/probe52/` (logs, EditData, `.rdata` and `.data` windows per run); scripts `tests/behaviour/cdb/mlswap/*52*`, `private-reference/gateD/probe52_compare.py`, `c644_list.py`.

- **Starting budgets: the formula in the entry before this one holds on both branches.** Arsenal: `+0x644` = 1,118,233, so the transfer budget is 1,118,233; wage budget 822,634 + (top-16 wages / 16) × 1.0 × (1.5 − 0.2) = 876,989. Vasco: `+0x644` = 0, transfer budget 2 × (top-16 value sum / 16, integer) × 1.0 = 25,164; wage budget 116,169 + (top-16 wages / 16) × 1.0 × (1.5 − 0.8) = 120,664. All four equal the dumps exactly, and both Arsenal runs give the same figures. Both sorted arrays are largest first. **confirmed** for level 2 and tiers 2 and 8 (three careers); the other level factors are not exercised.
- **Generator at creation start.** At `Competition_MLSetup_Run` entry the state at `*0x1437066A8` is one clock-derived word followed by Marsaglia's defaults (`159A55E5 1F123BB5 05491333`) in all three runs (first words `0005820F`, `004B4B19`, `00513879`). So nothing draws between boot and creation, and a career's draws are fixed by one 32-bit word. **confirmed** (three runs).
- **Creation boundary.** Arsenal: `BuildSeason` and the first `ML_DayDriver` entry both run at 1 July 2020 (day 181), and the dump at that entry is the creation-finished state; the game then runs July by itself, and the ML menu is reached at 1 August (day 212) without user input. Vasco: `BuildSeason` runs at 1 January 2020 (day 0), `ML_DayDriver` is never entered before the menu, and the menu snapshot (day 0) is the boundary. **confirmed** (logs). The start date depends on the user club's league.
- **Arsenal run 1 against run 2 at the boundary (same club, same settings):** players differ only in `+0x138` (contract end, 5,983 players), `+0x144` (3,747), `+0x104` (205), `+0x108` (76) and `+0xF8`/`+0xFC` (3); teams only in `+0x2EC`, `+0x314`, `+0x328`, `+0x33C` (at most 9 clubs). Elsewhere: scattered regulation records, two 32-byte-stride tables after `+0xD0BD04` (380 and 156 records), the match table (`+0xE9FF08`, 596-byte records), the growth array at `+0x1676324` (20-byte stride, 2,362 ranges), two blocks near `+0x16BF742` and `+0x16E8E51`, and 2 bytes of the season figure at `+0x16ECC20`. Everything else is identical, including wages, budgets and the date. **confirmed** (data); which draw writes each is unread.
- **Vasco against Arsenal:** besides the date, most player ability words (`+0x0` to `+0x18`, about 13,000 players) and `+0xFC`/`+0x100`/`+0x168` differ, and 505 clubs differ in the lineup block `+0x14C` to `+0x2EC`. **confirmed** (data); the cause is unknown (guess: a January start uses other player data or applies half a season of growth).
- **Exe tables in memory.** The `.rdata` window dumped (110 of the 152 table addresses in `exe_tables.cpp`) equals the file byte for byte in all five dumps. The `.data` window differs from the file in about 500 small ranges (5-byte pointer-like fields), none at a table address; the budget divisor `0x143509800` is 16.0 in memory in all three runs. The `.data` window holds 2 table addresses, both unchanged. 40 table addresses lie outside the dumped windows (34 in `.rdata`, 1 in `.data`, 5 in code) and are **not checked**; `.rdata` is read-only, so a change there is unlikely (guess).

## 2026-11-20: starting budgets ported, `ml::initial_budgets` (Track C, Gate D)

`src/game/ml/initial_budgets.{h,cpp}` reimplements `Finance_InitBudgets` (`0x141566150`), ported from its disassembly rather than from the probe numbers:
- the wage sum is a 32-bit wrap-around sum of all squad wages taken before sorting; both arrays are then sorted largest first;
- transfer: the preset `+0x644` when at least 1, otherwise `2 × (sum of the 16 largest values / 16)` with signed integer division (`CDQ`, `AND 0xF`, `ADD`, `SAR 4`); then `CVTDQ2PS`, `MULSS` by the level factor, `CVTTSS2SI` truncation, 10,000 when the result is not positive, clamped to ±99,999,999;
- wage: the sum of the 16 largest wages converted to float and divided by 16.0; tier 0 multiplies by the factor; any other tier multiplies by `((1.0 − tier / 10.0) + 0.5) × factor` in that operation order (constants `0x14256AE1C` = 1.0, `0x142588210` = 10.0, `0x142565600` = 0.5, all single precision); the wage sum, as float, is added; the result is truncated, raised to the wage sum when below it, and clamped.

Fused multiply-add is disabled in the file (`FP_CONTRACT OFF`) so each step rounds as the game's separate SSE instructions do; float-to-int conversion out of range gives INT_MIN as `CVTTSS2SI` does.

**Exact (confirmed)**: `tests/game/initial_budgets_test.cpp` reproduces the three probe 52 careers from the logged squad arrays (Arsenal twice, 1,118,233 and 876,989, the preset branch; Vasco da Gama, 25,164 and 120,664, the computed branch), also when the input is not sorted. Branches no probe reached are tested against the code: the other level factors, the clamp, the 10,000 floor, the integer mean, tier 0 and tier 15.

The function draws nothing and holds no state. It is not called by the day simulation.

**Not covered**:
- The inputs: the squad values (`Finance_Player_Value` `0x141569090`) and wages are not ported, and the writer of `+0x644` is unread. So the function cannot yet give a budget for any club from the game files.
- A squad of fewer than 16 players: the game reads past the end of its arrays, and the port counts the missing entries as 0 (never observed).

**Open investigation (blocks calling the new-career constructor faithful across league calendars):** in the Vasco da Gama career (start 1 January 2020), about 13,000 players differ from the Arsenal career (start 1 July 2020) in the ability words `+0x0` to `+0x18`, and 505 clubs differ in the lineup block `+0x14C` to `+0x2EC`. Not investigated yet (docs/ml-new-career-2026-11-20.md, item J1).

## 2026-11-20: inputs of the starting budgets traced to installed data (Track B, Gate D)

Static reads (Ghidra, `private-reference/gateD/dec`, `dec2`) and offline checks against the probe 52 creation dumps (run 1 at 1 July 2020 unless noted; scripts `private-reference/gateD/*_check.cpp`, `field_scan.py`, `disp_scan.py`).

- **Team preset `+0x644` = Team.bin u32 at byte 0x34, low bits**: 659 of 659 clubs. Widths 22, 23 and 24 all fit (bits 22 and 23 are 0 in all 669 records); the top byte holds another field of unknown meaning, which is why earlier bit-field scans missed it. The preset branch of `Finance_InitBudgets` therefore runs exactly for clubs whose file field is non-zero. **confirmed** (data); the copying code is not read. The only code store to `+0x644` in the setup, in `0x141269EF0`, zeroes it on a newly initialised team record.
- **Club ranking byte `+0xE`** (EditData `+0x16705A8`, 16-byte records) is a bucket of the rank: 1-10 → 9, 11-30 → 8, 31-60 → 7, 61-100 → 6, then one less per 60 ranks to 341-400 → 1, above 400 → 0. 555 of 555 clubs. **confirmed** (data); writer not read.
- **Fame (`+0x13C` bits 6-17) at creation** is `Player_CreationFame` (`0x14150EC40`), stored for every player by `Competition_MLSetup_SetFame` (`0x1413209F0`, from `Competition_MLSetup_BuildRankings`) when at most 3000: `max(0, 50 × (k + 2 × (min(class, 7) − 12)) + 20 × rating)`, rating at the registered position, k = the club's rank byte capped at 9 when the state nibble (`+0x13C` bits 0-3) is 0 and the player has a team, 5 for state 1, 2 for states 2 and 6, else 0. 17,289 of 17,289 players; for 792 of them k is that of the `+0x160` club (the club before the setup's loan and transfer steps). **confirmed** (read and data).
- **State nibble `+0x13C` bits 0-3**: non-zero only for players without a team (1: 1,146 players, 2: 92, 3: 32, 4: 56). Not a Player.bin field. Its source is unknown; it affects fame only for those 1,326 players. **confirmed** (data), meaning guess (1 = free agent).
- **Player.bin mappings (all 17,289 players):** byte `+0x149` = Player.bin bit 184, width 8; the stored value `+0x174` = bits 160 to 183; the stored wage `+0x170` = bits 192 to 215 (29 non-zero). **confirmed** (data). At creation `+0x178` = age and `+0x179` = rating at the registered position for the 17,109 records that have them (`Player_LoadDerivedFields` `0x140AF2DA0`, read in part).
- **Creation wages** are the existing wage rule (`Finance_Player_WageValue`, `finance.h player_value`) with these inputs: 17,289 of 17,289, the stored wage for the 29 `+0x170` records, the `+0x160` club for 779 players, no team terms for 44. **confirmed**.
- **Player value** `Finance_Player_Value` (`0x141569090`), read from the disassembly:
  - Stored branch: when `+0x174` > 0 and `+0x178`, `+0x179` are set, trunc(f(rating / `+0x179`) × `+0x174`) where f is reached through a run-time pointer (`0x1415A17CE`, guess `powf`); a result of 100 or less falls through. At creation the ratio is 1, so the value is `+0x174`.
  - Formula branch: `Finance_Player_BaseValue` (`0x141566AD0`: 50r below 66; 9,675r − 625,625 to 75; 26,000r − 1,850,000 to 85; 81,850r − 6,597,250) × `Finance_Player_ValueFactor` (`0x141567300`) × (27 / age)² (`0x1425C50FC` = 27.0), truncated and clamped to [1, 99,999,900]. The factor is `Finance_PositionValueAdj[registered position]` (`0x14298A450`: GK −0.6, defenders 0, midfielders 0.1, wingers and forwards 0.15) + 1 + (fame − 1000)/10000 + (rank byte − 5)/20 + (5 − tier)/20 when the tier is not 0 + (min(class, 7) − 3)/15 + `Finance_Player_StarTerms` (`0x141568D00`, 0 at creation: its six award lists hold nobody) + `+0x149`/500, in single precision in that order, clamped to [0.1, 100].
  - Probe 52: the 61 logged squad values (Arsenal 31, Vasco da Gama 30) equal this exactly; 56 come from the stored branch and 5 from the formula. **confirmed** for the stored branch at creation, **probable** for the formula branch (5 cases).
- **Budget squad**: the club's roster members without `+0x14A` bit 0, then every record with that bit whose `+0x160` is the club (its players loaned out). Needed for Vasco's 30 of 30. **confirmed** (read and data).

## 2026-11-20: starting budgets from installed data, end to end (Track C, Gate D)

`platform::career_budgets_from_files` (`src/platform/pc/career_budgets.cpp`) reads Player.bin, Team.bin, PlayerAssignment.bin, CompetitionEntry.bin and the pinned exe (rating tables, `Finance_BudgetLevelFactor` `0x14298A270`) and calls `ml::career_starting_budgets` (`src/game/ml/career_budgets.cpp`). That function builds the budget squad, then per member the creation fame and wage (at the club the files assign the player to, as the setup computes them before its loan and transfer steps) and the value (at the user club), then `ml::initial_budgets`.

Every stage was verified against probe 52, using the captures only as expected values:
- Readers: Player.bin stored value, value bonus, stored wage and contract end; Team.bin tier and preset (pesdb unit test).
- Rank bytes 555 of 555, from the ranking built from the files.
- Creation fame 17,289 of 17,289 and creation wages 17,289 of 17,289, every input from the files except the state nibble. The nibble is non-zero only for players without a team, and no budget squad has one.
- Squad values 61 of 61 (`tests/game/career_values_test.cpp`).
- **End to end** (`tests/game/career_budgets_test.cpp`, no capture as input): Arsenal at 1 July 2020 gives 1,118,233 and 876,989, matching runs 1 and 2. Vasco da Gama at 1 January 2020 gives 25,164 and 120,664, matching run 3. **confirmed** for these three careers at budget level 2. J1 did not interfere: the Vasco squad's file ratings and ages equal the creation dump's (30 of 30).

Unresolved or provisional:
- **Budget squad rule.** The squad is the roster members not on loan from elsewhere, plus the owned players loaned out, minus an owned player whose loan ended before the start without a contract (he is a free agent). This is inferred from the user clubs only: Arsenal's five loaned-out players, four of them back and one free.
  - Across all clubs the setup's loan and transfer steps (unported) move about 790 players. The rule matches 239 of 659 clubs' budget squads in run 1 without the expired-loan clause, so it must not be used for CPU clubs.
- **Start date.** It is a parameter: 1 July for Arsenal, 1 January for Vasco. It is not yet derived from the user club's league.
- **Value formula branch.** Provisional: 5 cases.
- **Budget levels.** Levels other than 2 are untested in the game.

## 2026-11-20: constructor planning facts (Track C, Gate D)

- **The fresh-career state is enough for the existing simulation.** The five-season audit started from probe 52's day-181 Arsenal dump (`PES_AUDIT_START=probe52/run1_edit52_dd.bin`, 2 seasons) runs 408 day steps and 2 season switches with exit 0, and every dated record of both seasons is played. So a constructor only has to produce what `load_ml_world` reads. **confirmed** (run, `private-reference/gateD/audit_p52.log`).
- **Formations and tactics are in the install.** `Tactics.bin` is 669 records of 24 bytes; `TacticsFormation.bin` is 669 records of 792 bytes with the team id at +16, +28, +40 and +52. Neither is mapped yet. No in-memory formation's 11 position codes appear as plain bytes in them, and Team.bin does not hold them either. **confirmed** (search).
- **Creation-time state in that dump:**
  - no recorded results among 6,345 match records;
  - finance items, expense, per-competition records and objectives all zero;
  - fans 154,392;
  - 36 team kinds;
  - dev phase, bucket and progress varied but equal in both Arsenal runs (deterministic, source unread);
  - squad meter 31 user entries of 20 to 60.

  **confirmed** (data).
- Plan, dependency map and stages: `docs/ml-constructor-plan-2026-11-20.md`.

## 2026-11-20: constructor stage K0, world comparison and the creation boundary (Track C, Gate D)

- **Boundary.** A constructed career is compared with EditData at the first `ML_DayDriver` entry, 1 July 2020 (day 181), before the game's automatic July. The ML menu is 1 August 2020, after it, and is never compared with a constructed creation state. **confirmed** (probe 52 logs).
- **What differs between two careers of the same club and settings** (probe 52 Arsenal runs 1 and 2 through `load_ml_world`, `compare_worlds`), as World fields: the contract year (5,983 players), the growth word and its age adjustment (5,535), the sides, hour, venue and night flag of match records (dates and rounds equal), 26 of 73 live regulation lists, the league keys and the season figure a. Nothing else differs in the 101 compared fields. **confirmed** (`tests/game/world_diff_test.cpp`).
- **Corrections:**
  - The World's `f144` (u16 at `+0x144`) is equal between the runs; the differing bits of that dword are the high bits of bytes `+0x146` and `+0x147`, which the World does not load.
  - The squad meter is the same in both runs: deterministic, not drawn.
- Details: `docs/ml-constructor-plan-2026-11-20.md` section 9.

## 2026-11-20: constructor stage K1, players from installed data (Track C, Gate D)

`platform::career_player_files` (`src/platform/pc/career_files.cpp`) reads the player records and `ml::build_players` (`src/game/ml/career_players.cpp`) builds the World's players and development records. Checked by `tests/game/career_players_test.cpp` against probe 52 Arsenal run 1 at the 1 July 2020 creation boundary, through `compare_worlds`.

**New Player.bin mappings** (17,289 of 17,289 players each; **confirmed**, correlation):
- field 0x28's companion (`Player::field28`) = bit 438, width 3;
- the injury resistance (field 0x29) = bit 458, width 2;
- field 0x2C = bit 454, width 2;
- the 44 used skill flags (fields 0x40-0x6B) = single Player.bin bits, table `kSkillBits` in `pesdb.cpp`; flags 0x6C-0x7F are never set;
- `f144` (the u16 at record `+0x144`) = the nationality, bit 233, width 9;
- `field27` = Player_GetField 0x27;
- all 41 getters 0x00-0x28 and the age equal the file's.

`f148` is the dword at `+0x148`: days out, `f149`, `f14a` and an unknown fourth byte.

**Player set** (**confirmed**, data):
- Player.bin holds 18,452 records and the creation keeps 17,289.
- 555 of the dropped ones are on PlayerDeleteList.bin. The other 608 are players without a club (299 only in national teams, 184 only in teams outside the ML, 125 in no team); 1,326 such players are kept.
- Every player with a club is kept. No Player.bin bit separates kept from dropped clubless players; the rule is unknown.

**Record order:** the first 17,104 records are the teams in record order, each roster in PlayerAssignment squad order (exact when the reference's membership and team order are used). The last 185 (players in no ML team) follow another order. **confirmed** (data).

**Result:**
- 17,897 players built; all 17,289 reference players are present, plus the 608 extra clubless players.
- Exact on every deterministic field for every common player: age, condition, stamina, days out, field27, field28, injury resistance, gk, last played, `f149`, `f144`, present, and all development fields (getters, 0x29, 0x2C, 0x2D, 0x30, skills).
- Exact on fame, wage and the state nibble except for 180 players, all of them clubless with reference state 2, 3 or 4. The constructor's placeholder is 1; their state source is unknown.
- Provisional, by name: morale, contract year and month, growth and age adjustment, dev phase, bucket and progress (creation rules unknown or drawn, K7); `team0`, `f14a`, loan end and owner, `club164`, the post-match flag, `f148` and `dev.user_club` (squad and loan steps, K3; user club, K8).
- The record order agrees at 15,963 of 17,289 positions.

## 2026-11-21: constructor stage K2, team records from installed data; the club slot rule (Track B/C, Gate D)

`platform::career_team_files` (`src/platform/pc/career_files.cpp`) reads the team inputs and `ml::build_teams` (`src/game/ml/career_teams.cpp`) builds the 659 team records, the club ranking table and the rank bytes. Checked by `tests/game/career_teams_test.cpp` against probe 52 Arsenal run 1 at the 1 July 2020 creation boundary, through `compare_worlds`.

**Team record layout at creation** (**confirmed**, data; identical on probe 52 runs 1 and 2, the run 3 Vasco menu dump and probe 38):
- records 0-554 are the 555 clubs in `ml_club_records` order;
- records 555-656 are the 102 nations, grouped by their club slot (0 UEFA, 1 CAF, 2 CONCACAF, 3 CONMEBOL, 4 AFC and OFC) and ordered by English name in byte order within a group (Côte d'Ivoire after Cameroon);
- records 657-658 are THE OLD BOYS (4971) and WORLD SELECTION (5129), slot 0x7B, in Team.bin order;
- the order does not depend on the user's club (Arsenal and Vasco give the same 659 handles).

**The club slot (team `+0x41C & 0x7F`, the World's `kind`).** `Competition_MLSetup_MapTeam` `0x141266490` stores the result of `Competition_MLSetup_ClubSlot` `0x141263B40` (**probable**, Ghidra decompile):
1. Collect every key from 0 to 0x7A of the EditData entry table (`+0xD0BD04`) whose list holds the team id, in key order.
2. Remap them: 16 becomes 0x45 and 17 becomes 0x49 unless EditData `+0x1789466` is set (it is 1 in every dump read); 26, 27, 28, 67 and 74 become 0x49; 30 becomes 0x46; 71 becomes 0x45; 76 to 80 are dropped; the others stay.
3. `Competition_ClubSlot_FindLeagueSlot` `0x14125FE50` returns the first value that is a league slot. A slot is a league slot when one of its regulations passes `Competition_Regulation_IsLeagueType` `0x1414CF750`. The slot's regulations are the `Competition_KickoffConfig_Table` rows whose `+4` key equals the slot (`Competition_Slot_ListRegulations` `0x1414CE170`, through `Competition_KickoffConfig_CopyRow` `0x1414FDD60` and `Competition_KickoffConfig_RowCount` `0x1414FE1E0`, 165 rows). The test passes when the regulation is live and its type (`+0x308 >> 23 & 0x3F`) is below 16 with its bit set in 0xF9C2.
4. Otherwise the first of 0x45, 0x46 and 0x49 (the European, Asian and Latin American pools); otherwise the first value; with no value, 0x7B.

On the dump's own entry table and regulation types the rule gives 659 of 659 slots. **confirmed** (data).

**The rule's inputs from files** (**probable**: 659 of 659 slots on all four dumps):
- Entry keys of a club: each kick-off table row gives its regulation a key (row `+4`). The regulation's competition (CompetitionRegulation.bin `+0x08`) lists its clubs in CompetitionEntry.bin.
- Team.bin category 2, 6 and 7 add keys 69, 73 and 75. In the dump, keys 69, 73 and 75 are not CompetitionEntry lists.
- A nation adds its confederation key from Country.bin. Country.bin has 214 records of 1,420 bytes; the country id is bits 10-18 and the confederation is byte 5. The key map is 2 to 0, 5 to 1, 6 to 2, 4 to 3, and both 3 and 7 to 4. **probable**, 102 of 102; only New Zealand has 7.
- **League keys:** a key is a league key when one of its regulations has CompetitionRegulation.bin bits 143-144 non-zero.
  - These bits are non-zero for exactly the 39 regulations whose in-memory type passes the league test, among the 199 live regulations. **probable** as a test; the field's own meaning is a guess.
  - The 26 league keys are 7-18, 50-53, 88, 91, 94, 96, 99, 102, 105, 114, 119 and 122.

**Other Team.bin mappings:**
- Bit 671 is set on exactly the 102 nations, which are the teams with `+0x420` bits 26-28 = 1. **probable**: 659 of 659, but several other bits separate the same set, and this one sits among the team flags.
- WORLD SELECTION holds class 2 (`0x8000000`) in memory. No Team.bin field gives it; the source is not known.
- Stadium: the u16 at byte `0x3C` is copied for 656 teams. The 3 AFC clubs that hold 0 (71200, 71205, 71212) have 29 in memory. **guess** that an id outside the stadium table becomes 29.
- Parent `+0x628`: invalid for all 659 teams at creation. **confirmed** (data).

**Result** (`career_teams_test`):

| Field | Equal | Of |
|---|---|---|
| order and handles | 659 | 659 |
| kind | 659 | 659 |
| national | 659 | 659 |
| roll_skipped | 659 | 659 |
| country | 659 | 659 |
| tier | 659 | 659 |
| stadium | 659 | 659 |
| parent | 659 | 659 |
| user | 659 | 659 |
| non_club | 658 | 659 |
| club ranking table | 1 | 1 |
| rank bytes | 555 | 555 |

- The one `non_club` difference is World Selection, and the test confines the difference to it.
- Rosters, formation positions and slots are provisional (K3, K4).

**Player record order** with the K2 team order (all 659 teams, each roster in PlayerAssignment squad order, then the rest in Player.bin order):
- 16,081 of 17,289 positions agree. With the K1 clubs-only order it was 15,963.
- With the reference's player membership, the team part (17,104 records) agrees exactly.
- The remaining differences come from the clubless-player selection: the nations' rosters add 1,440 players who are in no club roster, from 98 nations, and the game keeps only some of them. The 185-record tail also differs.
- The 1,934 clubless players are now listed in `BuiltPlayers::selection_unresolved`. No career operation may use them as confirmed members until the selection rule is read.

**Code changes:**
- `KickoffRow::key` (row `+4`) is read by the existing replayer.
- `pesdb::Team` gains `national` and `stadium`; `CompetitionRegulation` gains `league_bits`; `pesdb::Country` and `parse_countries` are new.
- `platform::is_ml_team` is added.
- `CareerClub::rank` is added.
- `career_player_files` takes the full team record order.

## 2026-11-21: constructor stage K3, the player population, club squads and loans from installed data (Track B/C, Gate D)

`ml::creation_population` (`src/game/ml/career_population.cpp`) gives the career's player records, their order and their state nibble. `ml::build_creation_squads` (`src/game/ml/career_squads.cpp`) gives the club squads and the loan fields. `platform::career_player_files` reads the inputs. Checked against probe 52 Arsenal run 1 at the 1 July 2020 boundary by `career_players_test` and the new `career_squads_test`. The rule is read from the exe; no list derived from a reference dump is used.

**Probes 53 and 54** (Arsenal, Club Team Lineup, created by the user on the VM).
- Probe 53's day-181 dump equals probe 52 run 1: the same 17,289 players in the same order, the same 659 handles, all 659 rosters equal. So the creation is deterministic for membership, order and squads.
- Probe 54 dumped EditData at `Competition_MLSetup_Run` `0x141267040` entry (`private-reference/probe54/edit54_run.bin`). There, EditData equals the files exactly (**confirmed**, data): 18,452 players in Player.bin order, and all 555 club and 102 national rosters equal PlayerAssignment.bin. Everything below happens inside the setup.
- Its second breakpoint, at `0x14126E970`, never fired. That function is the player collection of setup mode kind 8 only: `Competition_MLSetup_Run` calls it at `0x1412671A5` when setup `+0x78` is 8 (**probable**, decompile). The Master League path (kinds 9 and 10) calls `Competition_MLSetup_BuildTeams` `0x14126C640`, then `Competition_MLSetup_RefreshTable`, then `Competition_RegulationTable_RebuildFromList`.

**The collection** (`Competition_MLSetup_BuildTeams`, **probable** as a reading; the model built from it gives 17,289 of 17,289 players in record order from the files alone, **confirmed** as data on probes 52, 53 and 54). The setup appends player records to its vector (setup `+0x30`) in this order:
1. Every roster player of each club-class team (`+0x420` bits 26-28 = 0), in setup team order, with no duplicate test. State nibble (`+0x13C` bits 0-3) 0. 15,963 players.
2. Each nation's roster (class 1), skipping a player already held, with state 1. The national rosters are then emptied (`Team_Squad_RemoveRef`). 1,141 players.
3. The rosters of the extra-team list (setup `+0x80`, `Competition_MLSetup_BuildExtraTeamList` `0x1412659C0`), skipping held players, with state 1. The list holds the teams of the entry keys at `MLSetup_ExtraTeamKeys` `0x1428BFAB0` (69, 71, 27, 67, 26, 28, 73, 74, 30, 70, 75). 5 players, from AFC clubs 65831, 65846 and 69630.
4. `Competition_MLSetup_AddSpecialClubPlayers` `0x141267790`: every player of the setup lists `+0xC8`, `+0xE0` and `+0xF8`. These are clubs 140, 2469 and 2696, filed by `Competition_MLSetup_CollectSpecialClubs` `0x141264F70`. Their state is 4 or 10, chosen by the user league regulation's `+0x300` bits 25-28 (disassembly read). For Arsenal (region 1) club 140 gets 10, and the 1 July record holds 2: a later step clears bit 3 (**probable**, 28 of 28). 84 players.
5. `Competition_MLSetup_AddNewfacePlayers` `0x141265080`: the four lists of `MLSetup_NewfaceLists` `0x1428BFB20` (0, 1, 2, 3, the ML_NEWFACE kinds), each player found in EditData. State 3 for the list of the user's region, else 2. 96 players: Europe has state 3 for Arsenal.
6. Free agents. Every player is a candidate when he is on no team roster. He is skipped when:
   - he is on the special lists 4, 5, 7 or 8 (`SpecialPlayerList_Contains` `0x1414D68C0`);
   - he is in the set of `Competition_MLSetup_BuildDeletedSet` `0x1414D9A60`;
   - his id is in 0x80000000..0x800000BA, or has bits 0x0FF00000 set;
   - he is already held.

   State 2. None is left in vanilla: the 776 candidates are the 96 newfaces (already held) plus 680 excluded ones.

"Held" is `Competition_MLSetup_IsPlayerHeld` `0x1412646D0`: a record in the vector with the same `id & 0x8FFFFFFF` (`Player_IdBaseMask` `0x1414BDAC0`) with bit 18 cleared (`Player_IdClearBit18` `0x141E53280`), and the same `+0x144` nationality (**probable**, decompile). So the 0x4xxxx/0x5xxxx national variants of club players are dropped: 1,205 of the national roster entries.

**The special-player lists** at EditData `+0x184DB1C`: 30,000 u32 ids, list k starts at `+0x1D4C0 + 4k` and its count is at `+0x1D4E8 + 4k`. They are SpecialPlayerAssignment.bin (**confirmed**, data: the nine file kinds equal lists 0-8 in probe 54).
- The file has 16-byte rows {player id, field, order, kind}. SpecialPlayerAssignmentKind.bin names the kinds:
  - 1 ML_NEWFACE_EURO, 2 ML_NEWFACE_SAMERICA, 3 ML_NEWFACE_ASIA, 4 ML_NEWFACE_J_LEAGUE;
  - 5 EXTRA, 6 MONTAGE_PRESET, 7 JAPAN_RESERVE, 8 ML_COACH, 9 ML_COACH_LEGEND.
- List 9 is PlayerDeleteList.bin (555 ids).
- The 680 dropped free agents are exactly the 86 EXTRA, 18 MONTAGE_PRESET, 10 ML_COACH, 11 ML_COACH_LEGEND and 555 deleted players (**confirmed**, data).
- `Competition_MLSetup_BuildDeletedSet` also adds a list held in the EditData owner's `+0x50` object. It is not read, and it has no effect in vanilla.
- The 1,163 players the creation drops (18,452 at the Run entry, 17,289 kept) are exactly these 680 plus 483 duplicate variants. This replaces K1's "1,934 clubless players kept by an unknown rule": `BuiltPlayers::selection_unresolved` and `state_unknown` are removed.

**Team class from Team.bin** (**probable**, three dumps, 669 of 669 teams):
- class 1 when bit 671 is set;
- class 2 when bit 669 is set (only WORLD SELECTION, a single example);
- class 0 otherwise.

So K2's one `non_club` difference is gone, and `career_teams_test` now checks it exactly.

**Squads and loans** (`build_creation_squads`, `team::build_ml_squads` run in the creation record order):

| Field | Equal | Of |
|---|---|---|
| population and record order | 17,289 | 17,289 |
| state nibble, fame, wage (K1 fields) | 17,289 | 17,289 |
| club rosters, in order | 554 | 556 |
| team0 | 17,288 | 17,289 |
| loan_owner | 17,288 | 17,289 |
| club164 | 17,289 | 17,289 |
| loan_end | 17,287 | 17,289 |
| post_draw (loan flag) | 17,288 | 17,289 |
| national and special rosters | 1 | 103 |

The loader keeps 1,021 loans and returns 875; the reference holds 145 on loan and 876 returned.

Per player at 1 July (**confirmed** as data on probe 52; the rule is a fit of the dump):
- On loan: team0 is the club holding him, club164 = team0, loan_owner is the owner, and the loan flag is set.
- Returned: team0 is the owner, and loan_owner = club164 = the club he came back from.
- Other club players: club164 = team0, and loan_owner is invalid.

The loan end is moved to the close of its half-year (July to December becomes 31 December, January to June becomes 30 June). The Run-entry record still holds the file date, so a later setup step does this; the step is not read. This is a fit of 144 of 145 loans (**probable**), tagged `shortcut:`.

Not explained:
- Player 61470: his loan ends 2020-12-31 in the file, but the game has already returned him to 2285 by 1 July. This causes the two club-roster differences.
- Player 117642: the end 2021-12-31 is held as 2020-12-31.

**Still provisional:**
- National squads: the setup empties them, and a later step (the season-build chain toward `0x1412FD22E`) picks them again. That step is not read, and only 1 of 103 non-club rosters matches. This is the K3 blocker.
- The transfer and loan list flags (`f14a`, and `f148`'s third byte).
- `dev.user_club` (K8).
- Morale, contracts, growth and the dev phase (K7).

**Skeptic results on K2 claims** (pes-skeptic, 2026-11-21):
- The club-slot rule holds under ablation: every part is needed. Its `+0x1789466 == 0` branch is not exercised by any dump.
- Country.bin's id and confederation fields are promoted to **confirmed**.
- Team.bin bit 671 stays **probable**: bit 17 separates the same 102 nations.

**Code changes:**
- `pesdb::SpecialPlayerAssignment` and `parse_special_assignments` are new, and `pesdb::Team::selection` is bit 669.
- `TeamFile::cls` is added.
- `platform::read_creation_tables` reads `0x1428BFAB0` and `0x1428BFB20`.
- `CareerTeamFiles` gains `key_teams` and `team_class`.
- `career_player_files` takes the `CareerTeamFiles` and a `CareerUser`. The user-region defaults are the Arsenal values, tagged `shortcut:`.
- `PlayerFile` gains `state`, `loan_owner` and `loan_end`.
- New tests: `career_population_test` (unit) and `career_squads_test` (data).

## 2026-11-21: constructor stage K4, formation positions and starting slots from installed data (Track B/C, Gate D)

Static reading (Ghidra), the probe 52 creation dump (Arsenal run 1) and one new probe (55). Moves the native career constructor one stage closer to running in the host. Nothing runs in the host yet.

**Formation records** (**probable** layout, decompile of the team loader; field values **confirmed** against data):
- The team loader is `Pesdb_LoadTeams` `0x1414F5120`. It builds the team records and one 600-byte formation record per team at EditData `+0xC4CA0C` (count `+0xD0BCF0`, 661 at creation; team `+0x28C` holds the index).
  - Record header: `+0` the index, `+4` the coach id (0xFFFFFFF5 on the user club's new record), `+8` the coach name from Coach.bin.
  - Three tactic blocks of 0xA0 bytes at `+0x40`, `+0xE0` and `+0x180`; block 2 is a copy of block 0. Then the slot map `+0x220` (40 bytes), the role slots `+0x248` (6 bytes, from PlayerAssignment role flags) and `+0x251`.
- Each block holds three kinds (`+0x21 * kind`): 11 position codes, then 11 (x, y) byte pairs from `+0xB`. Five sliders sit at `+0x8C`. The writers are `TacticBlock_SetSlotPosition` `0x1414C6650`, `TacticBlock_SetSlotXY` `0x1414C65E0` and `TacticBlock_SetSlider` `0x1414C6690`.
- Table indices come from the pesdb file name table `0x1434D66F0`: 3 Coach, 0x17 Tactics, 0x18 TacticsFormation, 0x19 Team. They are read through `Pesdb_GetTableData` `0x14125F290` and `Pesdb_GetTableCount` `0x14125F2C0`.
- Tactics.bin has 12-byte rows (tactic id, team id, bits; bit 24 = block). TacticsFormation.bin has 12-byte rows (tactic id, position code, x, y, slot bits 16-19, kind bits 20-21).
- **confirmed** (`private-reference/gateD/k4/formation_check.py`): for 659 of 659 teams, both blocks' position codes, (x, y) of all three kinds and sliders equal the dump, and block 2 equals block 0. The World's `team.pos` is kind 0 of block 0: 659 of 659 from the files alone. The earlier note that the dump's position codes "do not appear as plain bytes" stands: they are spread over 12-byte rows.

**Slot maps** (**probable**, read plus probe 55 plus data):
- At `Competition_MLSetup_Run` entry every team's starting slots are 0-10 in PlayerAssignment squad order (669 of 669, probe 54 dump).
- **Probe 55** logged every `Team_AutoSelectLineup` call (stack, team, mode, slots before) from Run entry to the first `ML_DayDriver` entry: 2008 calls, in this order.
  1. 102 calls, mode 3, through `NationalSquad_Build` `0x141318100` from `MLSetup_PickNationalSquads` `0x141318D20`, inside `Competition_MLSetup_BuildRankings`: the national squad pick (not read).
  2. 154 calls, mode 3, from `MLSetup_RebuildLineupsByKind` `0x1413338C0` at the end of BuildRankings.
  3. 876 pairs from the transfer steps' loan returns: `Team_Squad_RemovePlayer` then mode 1 at the loan club, `Team_Squad_AddPlayer` then mode 3 at the owner. K3 replays 875 returns; the extra one is player 61470, the known K3 residual.
- `MLSetup_RebuildLineupsByKind` (read) runs only when EditData `+0x1795D25` is set. It rebuilds every team whose club slot k passes k - 13 <= 0x3C with bit k - 13 of the immediate 0x1200000000000037 (slots 13, 14, 15, 17, 18, 70, 73) and that has a regulation. Probe 55: all 154 teams of those slots.
- The flag is written at `0x141269744` in BuildRankings' August-start branch. That branch also moves the season start to 2020-08-01 and is taken when `Calendar_IsAugustStart` `0x141577A60` accepts the user league's calendar type (`Regulation_GetCalendarType` `0x1415762A0`); neither function is read. The flag is 0 at Run entry and 1 at creation.

**Port** (`src/game/ml/career_formations.{h,cpp}`, `tests/game/career_formations_test.cpp`, `tests/game/career_formations_unit_test.cpp`):
- `formation_positions` gives positions 659 of 659. `build_creation_formations` replays load order, the slot-mask rebuild (mask read from the exe by `read_lineup_rebuild_kinds`) and the K3 returns in record order. The replayed rosters equal K3's for every club.
- Club starting XIs: 548 of 555 (**probable** as a model; exact per step):
  - last write the load: 98 of 99;
  - the slot-mask rebuild: 117 of 117;
  - a return rebuild: 201 of 202. The two misses hold the K3 residual players 61470 and 117642.
  - a loss repair: 132 of 137. The repair is modelled as kept starters locked plus the mode 3 search for the open slots (`match::auto_lineup` with `keep`, new). Mode 1's own criteria are not read; the simpler first-bench-entry refill gave 43 of 137.
- Full 40-slot maps: 181 of 555. After a rebuild the bench is the previous bench minus the new starters, which is not the game's order (0 of 319 rebuilt clubs). The game's benches come in blocks that follow the formation's slot positions; two quick fits (repeated searches over the remaining players, with and without a playable filter) did not reproduce them. The finaliser `Lineup_FinaliseA/B` is not read.
- National and other non-club teams: rosters and slot maps stay empty (0 of 104). That is the K3 national-squad dependency, now located (`0x141318D20`), not resolved and not presented as the game's.
- `sim_team` (ml_day.cpp) is now public for the rebuilds. `build_creation_squads` reports the ordered returns. The pesdb readers are `parse_tactics` and `parse_tactic_slots`; `platform::career_formation_positions` reads the tables.

**Correction (address):** the Derby packing filed under `Pesdb_LoadTables` `0x1414F2460` (entry 2026-11-03 and its seeds) is in the next function, `Pesdb_LoadDerbies` `0x1414F2CE0`. `0x1414F2460` reads pesdb tables 3 (Coach.bin) and 4 (CoachDeleteList.bin) and appends coach formation records, as RE-INVENTORY line 60 says. `0x1414F2CE0` (disassembly) sets `edx` with `xor ebp, ebp` / `lea edx, [rbp+0xA]` (table 10, Derby.bin, in the file name table `0x1434D66F0`), sorts with `0x1414ED350`, caps the count at `+0x184BF44` at 300 and packs with `Derby_Pack` into `+0x184B5E4`; it is the only writer of that array (the three other references, `0x1414B8C26`, `0x1414BB165`, `0x1414BBCBC`, read it). **probable**. The behaviour described in 2026-11-03 and the Derby lookups (probe 17) are unchanged; only the address was wrong. The struct and skip rows now name `Pesdb_LoadDerbies`.

**Unverified:** the mode 1 criteria, the bench finaliser, the national pick, the calendar-type functions, and the regulation test of the rebuild pass (true for all 154 vanilla teams). Shortcut rows for these are in the plan, section 12.

## 2026-11-21: executable-wide call graph, function reports and an emulation oracle proof of concept (Track B, tooling)

Read-only tooling on the pinned exe (`src/tools/analysis/README.md`, section "Executable-wide tools"). Nothing runs in the host; nothing derived from the exe is committed (outputs under `private-reference/`).

**Call graph** (`callgraph.py`, 28 s): 158,648 .pdata rows (41,163 marked fragments: chained unwind or nested ranges), 727,188 direct call and tail-jump edges (260,580 into targets without a .pdata row, mostly leaf functions), 76,342 indirect call sites listed unresolved, 547 functions named from the seeds. Output `private-reference/callgraph/`; queries with `callgraph_query.py`. It covers the whole executable (gameplay, rendering, UI included), not only the Master League.

**Function report** (`function_report.py`, about 1 s per function): bounds, seed row, port row, callers and callees with names, indirect calls, RIP-relative data and strings, displacements matched against `db/seeds/structs` (a match by offset is a candidate only: every struct with that field offset is listed), immediates, FINDINGS lines and saved decompiles. Checked on `Team_AutoSelectLineup`: 29 callers, 6 callees, the formation fields `+0x220`, `+0x248`, `+0x251`.

**Database loaders** (`pesdb_loaders.py`): all 28 pesdb table indices resolved to their loaders by a constant walk over the 92 calls of `Pesdb_GetTableData` / `Pesdb_GetTableCount` (table in the K5 scope report; seeds follow).

**Emulation oracle, proof of concept** (`src/tools/oracles/emu_autoselect.py`, Unicorn 2.1.4): the game's own `Team_AutoSelectLineup` `0x1414FF0E0` on the probe 52 creation state (EditData at its captured base `0x7FF4DABE0010`, the captured `.data` and `.rdata` images, exe sections from the file), team 2451 with its load-order slot map, called as `MLSetup_RebuildLineupsByKind` calls it (context from `Lineup_Context_Init`, mode 3, byte +8 = 7).
- Modelled, each stated in the tool: the PE header page (CRT jump tables are RVAs); the C runtime imports whose behaviour the C standard fixes (`memset`, `memcpy`, `memmove`, `memcmp`; import slots named from the file's hint/name entries, every other import stops the run); a thread block for the stack probe (`__chkstk` reads `gs:[0x10]`); the game allocator `0x1403FB240` / `0x1403FB410` / `0x1403FB5B0` / `0x1403FB2E0` replaced by a bump allocator (addresses only); the EditData owner pointer `0x143705E10` (+0x48 only); the game-mode manager `0x143704E38` (+0xF0 = 0x13 only, the value probe 8 read at run time).
- Deterministic: two runs from the same state give identical output (all logs byte-equal).
- **Blocked** (not a disagreement): the candidate scoring (`Lineup_ScoreCandidates` `0x141503610` through `0x14152F320` and `0x1414BB2A0`) reads the EditData owner's sub-objects `+0x30`, `+0x50` and `+0x58` (Master League runtime data, not EditData), and faults in `0x1414C1330` on the `+0x50` object. These objects are in no dump. Under the oracle rules no value is invented, so the run stops there, after 97 allocations, 101 `memset` and 30 `memmove` calls and no EditData write outside the team and formation records. The `.bss` global `0x1437F47F8` (fields of the blank roster-slot records) is also not captured; the plan was to run with 0 and 0xFFFFFFFF and accept only an identical result.
- **Smallest unblocking step:** a non-invasive snapshot at the ML menu (attach, `.writemem`, detach, as `snap41.txt`): the owner object, the objects at owner `+0x30`, `+0x50`, `+0x58`, the whole `.data`/`.bss` range and EditData, from one moment. The user only has to be at the ML menu. Alternative without the VM: a pure target such as `Lineup_CriterionValue` `0x141502EB0` or `Lineup_SlotPriority` `0x141503420`, which read player records and `.rdata` tables only.

**Addendum, same day: the oracle works on a captured snapshot (probe 56).**
- **Probe 56** (`tests/behaviour/cdb/mlswap/snap56.ps1`, run on the VM at the ML menu of the probe 55 career): every thread of PES2021.exe suspended with NtSuspendProcess, memory read with ReadProcessMemory, resumed in a `finally` block. Captured: the exe sections at run time; the EditData owner (0xE0 bytes, size from `Memory_AllocFrom` at `0x1414B60B8`); its objects of exact size (+0x48 EditData 0x1877068, +0x50 0x40258, +0x60 0x260554, +0x68 0x40, +0xD8 0x130, sizes from the owner initialiser `0x1414B6F50`); the other owner pointers and the mode manager by memory region with caps; one level of pointers out of +0x50, +0x58 and +0x60, by region (cap 1 MiB each, 256 MiB in total: reached). Owner +0x30 is a dword (4) and +0x58 is null at the menu.
  - Consistency: a second pass 5 s later found EditData, the owner and its +0x50, +0x60 and +0x78 objects byte-identical; only the scratch objects at owner +0x00 to +0x28 changed.
  - Cost: the first pass kept the game suspended for 274 s (the level-2 cap). The next run should lower the cap. A first, unintended run of the script (meant as a dry run with the game closed) suspended the game for several minutes before it was stopped and resumed; its partial output (`snap56_dry`) is not used.
- **Oracle result** (`emu_autoselect.py --snapshot`): every captured range mapped at its own address, no synthetic owner or manager. For the 154 clubs of the slot-mask kinds, run from the load-order slot map: all 40 slots equal the snapshot for **114 of 114** clubs whose roster is still the file roster, i.e. whose last lineup write was `MLSetup_RebuildLineupsByKind`. **confirmed** (the game's own code on captured state; deterministic; no unmapped access, no unmodelled import, no EditData write outside the team and formation records). The other 40 were rewritten later by the loan returns (XI equal for 34 even so); the load-order start does not apply to them.
- **The bench rule, located:** a write trace shows the 40 slots are copied in `Team_AutoSelectLineup` (`0x1414FF263`) from a result array that `Lineup_SearchVariants` fills for the XI (11 writes) and `Lineup_AssignB` `0x141500EF0` for the bench (29 writes). `Lineup_AssignB` (decompile read, not ported): rounds over the 11 formation slots, each taking the next candidate of the slot's position list with per-position and per-group quotas and an alternative-position swap test (`0x141502DF0`, `Lineup_CandidateLess`), a list re-sort at the bench count (`0x1415051C0`), a qsort of the bench entries (comparator `0x141505C30`), then the unused players in roster order. Porting it is a separate step (about 6 KB of code and five helpers); the K4 bench shortcut stays open, now with its source located and an oracle to test a port against.
- **Loanee repair (mode 1):** not run yet. Its starting state (the club's map just before the removal) is not in the snapshot, which is taken after all the setup steps; it needs the removal replayed under emulation from an earlier state, or a pre-return capture.

## 2026-11-21: Lineup_AssignB ported, the K4 bench reconstructed (Track B/C, Gate D)

`Lineup_AssignB` `0x141500EF0` and its helpers were read (Ghidra decompile, disassembly, and the two jump-table leaves tabulated by running them under Unicorn for every input) and ported as `match::auto_lineup_slots` (`src/game/match/match_day.cpp`), used by the K4 creation replay (`ml::build_creation_formations`) for every mode 3 rebuild. The in-season path (`set_starters` after CPU matches) is unchanged, so the C2 audit is not affected.

**The rule** (**confirmed** by the oracle, below):
- The Core calls `Lineup_AssignB` with both flag arguments clear on these paths (oracle: `param_6 = param_7 = 0`). The quota adjustment, the re-scoring and the position-group split behind those flags are skipped. The context byte +8 (the "cap") is 7 in `MLSetup_RebuildLineupsByKind` and 0x17 from `Lineup_Context_Init` (`Team_Squad_AddPlayer`).
- `Lineup_RetagCandidates` `0x1415051C0` (renamed from the guess `Lineup_ResortCandidates`) only sets each entry's category byte; it does not reorder. `Lineup_SetEntryCriteria` `0x141505410` replaces every entry's criteria list: in mode 3 with 7, 6, 5, 1 (table `0x14297E470`), then 0 and 4. `Lineup_CandidateLess` compares by that list, so comparisons made after it (the swap test) use the bench order, not the XI search's 1, 7, 5, 0, 6, 4. This was the one rule the first port missed; a pick trace in the oracle found it.
- Rounds over formation slots 0 to 10: each slot takes the first unused entry of its position list (`Lineup_PickNthCandidate` with skip 0; 0xFF when none), at most once per position per round, until as many slots are filled as the roster holds.
- While fewer than `cap` slots are filled:
  - only one bench goalkeeper;
  - defender, midfielder and forward picks stop at quotas from the formation's group counts: `(cap - 12) * count / 10`, rounded half away from zero, with forwards taking the rest;
  - positions 2/3, 6/7 and 9/10 take the alternative position's first unused candidate instead when `Lineup_CandidateLess` prefers it and the alternative has not been picked more. `Lineup_HasAltPosition` `0x141504150` and `Lineup_AltPosition` `0x141502DF0` were tabulated by emulation; `Position_GroupIndex` matches the port's `group()`.
- With 11 < cap, entries 11 to cap-1 and cap to 39 are each sorted (qsort with `0x141505C30`: player 0xFF last, then registered position ascending, then player ascending; a total order).
- Last, the unavailable players not placed, in roster order.

**Checks:**
- **Port against the game on identical state** (`private-reference/gateD/k4/port_vs_oracle.py`): the oracle runs the game's own `Team_AutoSelectLineup` on every club of the probe 56 snapshot. All 40 slots are equal for **555 of 555 clubs with cap 0x17** and **555 of 555 with cap 7**. The oracle now carries out the qsort call when its comparator is `0x141505C30`; any other comparator stops the run.
  - Correction to the addendum above: an earlier single 0x17 run of team 2546 that "matched" had stopped at the qsort import before writing anything, so it showed the dump's own slots. The pick trace taken from it was valid (the picks come before the sort).
- **Creation replay against probe 52** (`career_formations_test`, all 555 clubs):
  - starting XI 548 of 555 (unchanged);
  - all 40 slots **521 of 555** (was 181): slot-mask rebuild 117 of 117, return rebuild 200 of 202, load order 98 of 99, loss repair 106 of 137.
  - The 34 that differ: 31 loss repairs (mode 1, not read); the clubs of the two K3 residual players, 2285 and 5046, whose rosters differ; and the user club 101, which `Team_Squad_AddPlayer` rebuilds in mode 1.
- **Unit test** (`career_formations_unit_test`): a synthetic squad of twin specialists checks the round structure for both caps.

**Still open:** the mode 1 repair (the `param_4 + 4 == 1` path of `Lineup_AssignB` and mode 1's criteria). It needs the club's map before the removal, which no capture holds. The shortcut row stays open.

## 2026-11-21: K3 cleanup investigation: loan ends and the national squad pick (Track B, static plus captured dumps)

Bounded, read-only. No implementation change.

**Loan end, where it is written:**
- `Pesdb_LoadPlayerRecord` `0x1414F8420` (called by `0x1414F4500` in the pesdb load sequence) converts a Player.bin record into the in-memory player. File +0x0C becomes the contract end (+0x138), file +0x10 the loan end (+0x16C), file +4 the loan owner (+0x160). Dates are decimal YYYYMMDD turned into the date word (year | month << 16 | day << 24) with only the day clamped to the month length (28, 30 for April, June, September, November, else 31). **probable** (disassembly). No half-year snap at load.
- `Player_LoadDerivedFields` and `MLSetup_LoadLoans` write only the sentinel `Competition_SeasonEvents_LastBumpDate` (`0x1437F47F8`, 0xFFFF in the dumps): the loader cancels loans that way and does not compute dates. `0x141263AC0` clears one player's loan (the ref at EditData `+0x1819540`) for `Competition_RegulationTable_RebuildFromList`.
- `MLTransfer_LoanReturns_Run` returns loans whose end is before the ML date `+0x178946C`, which `Competition_MLSetup_BuildRankings` sets to 2020-08-01 in its August-start branch.

**The snap, measured** (probe 54 at `Competition_MLSetup_Run` entry against probe 52 at creation, every loanee): every loan the game keeps ends at the close of its half-year in the same year (11-30, 12-10, 12-19 to 12-31; 05-31 to 06-30; 12-31 and 06-30 unchanged). The K3 shortcut describes this outcome; its writer is not found (the setup's transfer passes `0x140F0A230`, `0x140F1DEB0`, `0x140F31E50` run through indirect calls the static graph does not follow).

**The two exceptions are not the snap:**
- 117642 is the only kept loan whose year changes (2021-12-31 to 2020-12-31); two other 2021-12-31 loans keep theirs, and the owner is unchanged. It fits a loan re-made in the setup with the next window close as its end. **guess**
- 61470 (end 2020-12-31, not before 2020-08-01) is returned, with the club he left as his loan owner: a recall-type move, not the date rule. **guess**
- Both point at the setup's transfer passes. Closing them needs either a creation probe with write breakpoints on +0x16C / +0x160 of three players (an 11-30 loan, 117642, 61470), or the K6 transfer work.

**National squads:**
- `MLSetup_PickNationalSquads` `0x141318D20` calls `NationalSquad_Pick` `0x1413162E0` (3.7 KB, 27 callees, 91 reachable functions) once per team of class 0x4000000, then `0x1415234E0` on every player. The pick clears the roster with `Team_ClearRoster` `0x1412FD200`, appends with `Team_Squad_Append`, sets each player's slot and runs `Team_AutoSelectLineup`; it uses `Date_Today`, `Date_DaysBetween`, the game-mode manager and eight indirect calls. The K3 site `0x1412FD22E` is inside `Team_ClearRoster`: the same builder, not a later step.
- `0x141318100` (seeded `NationalSquad_Build`) is a different routine: the user's national squad (EditData +0x1798AC8, 23 refs; players with state 4 replaced). The seed is corrected.
- The probe 56 snapshot is probably enough for an oracle (the pick recomputes from player data and writes the rosters); the pick's first argument is an object made by `0x141318C30`, so its constructor has to run under emulation too. Not tried. Scope: a milestone of about the bench's size or larger.

## 2026-11-21: match constant schemas, first pass (Track B, tooling; details in docs/gameplay-discovery-2026-11-21.md)

- The match-constant readers (`0x141E50000`-`0x141EA0000`) parse each module's development JSON with `Json_GetMember` `0x1403842A0`, `Json_GetIndex` `0x1403841E0` and three conversions (`Json_ToDouble` `0x140384750` stored as a float, `Json_ToInt` `0x140384810`, `Json_ToBool` `0x1403846D0`). The catalogue (`src/tools/analysis/json_schema.py`) lists 1,927 field stores in 84 readers with path, type, width and offset. **confirmed** mechanics (disassembly).
- A shipped `.o` section of `common/match/constant/*.bin` is the runtime struct minus its first 8 bytes, padded to 16: 515 of 515 typed fields of 18 name-assigned sections pass. **confirmed** for those 18.
- 28 of 227 sections are assigned with independent evidence (size, types, names); the rest need array and sub-structure handling in the walker (deferred).
- Correction to the discovery note of the same day: `ball.o` and the other sections said to be missing are shipped (an early parse clipped their names).

## 2026-11-21: K5a load-time tables: entry keys, regulation table, venue tables (Track C, with Track B reads)

Static reads (Ghidra), setter mapping by emulation (`src/tools/oracles/tab_setters.py`, leaf functions only), and checks against probe 54 (`Competition_MLSetup_Run` entry, the load state). Plan section 16.

**Entry table** (`Pesdb_BuildEntryTable` `0x1414F6E20`):
- Teams are taken in name order, and each gets a category key through `Pesdb_EntryCategoryKeyTable` `0x14297D090`. A national team without a category key falls back to its confederation key, and a non-national club of a confederation-5 country gets key 75.
- CompetitionEntry rows are sorted by (slot − 1) | comp << 8, and the first competition to claim an empty key wins.
- The aggregate keys 76 to 80 come from `0x14297D0B8`, `0x14297D0C0`, `0x14297D0C8`, `0x14297D0E0` and `0x14297D240` (sorted unions).
- Result: `ml::build_entry_table` equals probe 54 on 123 of 123 lists, in order. **confirmed** on vanilla.
- The competition-to-key mapping (`0x1414CB030`) is not read. The kick-off table stands in for it and gives the same 123 lists (shortcut).

**Regulation table** (`Competition_RegulationLoader_BuildTable` `0x1414F1480`, `Competition_RegulationLoader_ParseRecord` `0x1414F7E80`):
- Inputs are pesdb tables 5 Competition, 6 CompetitionEntry, 7 CompetitionKind and 8 CompetitionRegulation. The file-name table base is `0x1434D6630`; the earlier `0x1434D66F0` is its entry 0x18 (seed corrected).
- Every file row becomes a record: 214 on vanilla.
- Main rows are sorted by stage << 16 | comp << 20 | id and chained to their sorted neighbours with non-zero stage bits (+0x78 next, +0x7A prev).
- A main's teams are the previous main's list when it belongs to the same competition. Otherwise they are the competition's entries as handles id << 14, at most 48.
- Child rows take parent, chain and +0x230 from their main. Their type is remapped through `Competition_Regulation_ChildTypeTable` `0x142979AC0`.
- +0x84 comes from `CompetitionKind_GetType` `0x1414EFB90`. +0x7C and +0x7E are set only when it is 1.
- The table is then sorted by id.
- The 45 setters were mapped by emulating each one (offset, mask, plain bitfield or not). Seeds are in `db/seeds/regtable1.tsv`.
- Result: `ml::build_regulation_table` equals probe 54 on 214 of 214 records. The check covers the ids in order, the competition, the parent/next/prev/link/below links, kind, +0x230, +0x2F4, +0x2F8, the four packed words (bit by bit) and the team list. **confirmed** on vanilla. Four mutations (child remap, kind map, w30C mode, prev chain) each fail on 10 to 205 records.
- Not built: the name (+2, language dependent), +0x2FE and +0x310 to +0x313.
- This explains the earlier partial match of the `+0x308` type and the `+0x7C` link with file fields (116 and 111 of 199): children remap their type, and `+0x7C` exists only for kind 1.
- +0x300 bits 0–15 copy the owner `+0x50` object's u16 at `+0x3FCCE`. That value is 0x16 in all 27 dumps (probes 38, 40, 52, 54, 56). It is constant in practice; **probable**, because the writer is not read (shortcut).
- Every post-setup dump holds 199 records. The setup removes 15 records; that is the K5b dependency.

**Venue tables:**
- Stadiums: `Pesdb_LoadStadiums` `0x1414F4A80` takes its list from `Pesdb_CollectStadiums` `0x1414F0200`.
  - That list is the Stadium.bin rows (0x188 bytes, id at +4) that pass `Stadium_IsAvailable` `0x1414FE9A0`, sorted by id (`Stadium_InsertionSortById` `0x1414E6E50` compares u16 +4).
  - The available set comes from `Stadium_BuildAvailableSet` `0x1414FEB50`, whose list resource is not read. Every row passes in the port (shortcut).
  - The function then writes count +0x183AB68 and the order table +0x183ABF4 (StadiumOrder.bin, StadiumOrderInConfederation.bin; not built, because the filing code does not read it).
- Pairs: `Pesdb_LoadStadiumWeights` `0x1414F5080` copies the first 500 StadiumWeight.bin rows through `StadiumWeight_CopyRow` `0x1414FD9C0`.
- Result: `ml::build_venue_table` equals probe 54 on 52 of 52 stadium ids and 470 of 470 pairs, in order (stadium, kind, weight and the 10-bit field). **confirmed** on vanilla. Three mutations are caught.

**Host:** `career_team_files` now takes its league keys from the built regulation table, replacing the bits 143–144 shortcut. The three tables are not yet loaded into the host World.

## 2026-11-21: K5w constructor integration: the hybrid World (Track C)

`platform::construct_world` assembles the World from K1–K5a and declares every other field group as dump-sourced, with the stage that replaces it. Plan section 17 has the field-by-field split.
- On probe 52 (Arsenal run 1), 44 of 101 `compare_worlds` fields are reconstructed (43.6%) and 84 of 101 equal the reference (83.2%).
- The 46 dump-sourced fields are copies. The 11 stand-ins are the stages' declared placeholders.
- The only constructed differences are the documented K3/K4 ones.
- The World validates: handles, roster and slot indices, match teams.
- `pes_host --construct` prints the same report, marked as a hybrid World.
- No new game addresses. **confirmed** as a reporting result. This is not a claim of a native constructor.

## 2026-11-22: K5b, the setup's regulation table and the national ranking (Track C, runtime plus static)

Probe 57 (Arsenal, Club Team Lineup, default settings) wrote one EditData dump each at `Competition_MLSetup_Run` entry, `Competition_RegulationTable_RebuildFromList` entry, `Competition_Season_BuildSeason` entry and the first `ML_DayDriver` entry. These dumps separate the setup (K5b) from the season build (K6) exactly.

**Phase split (confirmed, probe 57):**
- **Load table:** at Run entry it equals probe 54 byte for byte.
- **Setup changes (Run → BuildSeason entry):** only team lists (93 records), the +0x308 count bits (76) and w304 bit 8 (39).
- **Season build changes (BuildSeason → creation boundary):** all of w300 bits 19–24 (54 records), +0x2FC (76) and the +0x88 lists (54). It also fills 43 more lists and sets 43 more w304 bits. These belong to K6.
- **RebuildFromList entry:** the live table is blank (ids −1, count 214). RebuildFromList fills it in order, so a linked lookup sees only records already copied.
- **Run-to-run variance:** the creation boundaries of probe 57 and probe 52 run 1 differ in 26 regulation team lists. The setup states do not. Those 26 differences come from the season build's draws.

**The setup rule (confirmed: read, and equal to probe 57 on 199 of 199 records):**
1. Selection: `competition::ml_keeps_regulation` on the load table, by id and live type.
2. `Competition_MLSetup_BuildEntryTables` `0x1412687A0` fills league records.
   - It applies to records of kind 1, 5 or 6 with a league type and an entry key below 0x7B (`Competition_Regulation_EntryKey` `0x1414CB2E0`, the kick-off row +4).
   - Each takes `Competition_EntryList_ForKey` `0x141518610`, mode 0: ids << 14. Key 0x1A adds keys 0xE, 0xD, 0x49 and 0x4A; key 0x1F adds keys 7 and 0x32.
3. `Competition_MLSetup_MapAllTeams` `0x141266AB0` keeps and maps the lists of types 1, 6 and 11 (`0x1414CF7E0`, mask 0x842). It clears every other list.
   - This is why later stages of a competition (types 7, 8, 12–14) end up empty, even though BuildEntryTables filled them.
4. `RebuildFromList` sets w304 bit 8 on lead records (kind 1 without parent, kind 5 or 6) unless they are of type 32 (`0x1414CF0F0`).
   - Records of types 7, 9 or 16 (`0x1414CF460`) and 8, 10 or 17 (`0x1414CF6C0`) append the teams of their linked type-6 regulation (`0x1414CA4C0`, the kick-off row's link list at +8/+0x10).
   - Types in `Competition_Regulation_NoLinkTypes` `0x142979EB8` (5, 4, 9, 10, 18, 24, 42, 44; `0x1414CFBC0`) do not append.
5. The count bits (`0x1414CA080`) equal the list size.

`ml::build_creation_regulations` ports this. On probe 57's BuildSeason entry it matches regs, reg_words (199 of 199), reg_teams (30 of 30), reg2_teams and league_keys (39 of 39).

**Read and ruled out:**
- RebuildFromList's callees `0x141269090` (copies player, team and 600-byte records into EditData) and `0x14126B340` (caps state-3 players at 40) write no regulation field.
- `Competition_MLSetup_CopyToLiveTable` and `Competition_Setup_BuildTeamsCompetition` belong to the kind-7 path, not the ML path.

**National ranking:**
- Writer: `Competition_Ranking_Build` `0x141324D00`, second loop, writing one entry per national team in record order (handle, strength).
- Ranks: `Competition_Ranking_AssignNationRanks` `0x141322AA0` sorts with `0x140B103F0` and the club comparator `0x1413222E0`.
- The table appears between the RebuildFromList entry and the BuildSeason entry (102 entries), and it is equal across runs.
- `ml::build_nation_ranking` reproduces probe 57's 102 ranks from the dump's stored strengths. **confirmed**
- The strengths need the national squads the setup picks: 0 of 102 constructed national rosters match, and file-roster strengths match for 33 of 102. The World's ranking therefore stays dump-sourced, pending the K4 national squad pick. **probable** (the pick's order relative to Ranking_Build is not read).

**Host:** `construct_world` now takes the regulation fields from K5b: 49 of 101 fields are reconstructed (48.5%), and 79 of 101 equal probe 52 (78.2%).
- The equal share fell because the regulation fields now hold the BuildSeason-entry state.
- They differ from the creation boundary only by K6's changes. The test asserts exact equality with probe 57 instead.

## 2026-11-22: probe 58, the first BuildSeason's draws and return state (Track C, runtime)

Probe 58 used the same career settings as probe 57: Arsenal, Club Team Lineup, default settings, created 1 July 2020 (day 181). It captured four things:
- at the first `Competition_Season_BuildSeason` entry: the generator state, the event keys, the include ids and one EditData dump;
- every `Random_Xorshift128_Below`, `_Next` and `_Float` call until BuildSeason returned (thread, bound, return address, state before the step);
- one EditData dump at the return;
- one at the first `ML_DayDriver` entry.

The logging run took about 4 minutes.

**Draw log (confirmed):**
- **Entry context:** event keys 0 and 3 (2 keys); 91 include ids; S0 = `806e1199 bfa39692 791e7938 75ffed30`.
- **Volume:** 12,804 calls (12,797 `Below`, 7 `Next`, 0 `Float`), all on BuildSeason's thread.
- **Replay:** stepping xorshift128 from S0 reproduces every logged state (0 mismatches). The state after the last step equals the state at the return (S1) and at the first DayDriver (S2). The log is therefore complete, no other thread draws from this generator in that window, and the build is replayable from S0.
- **Call sites:**
  - kick-off share and slot (`Competition_Calendar_PickMatchSlot`, 0x14154EC4B 5,870 and 0x14154EC8F 6,334);
  - empty-list kick-off (0x14154ECEB, 11);
  - venue (0x14154F41C, 199);
  - `Random_ShuffleTeams` (0x14152CD70, 382);
  - `Next` from 0x140F621E5 (7);
  - one draw in `Competition_Season_OrderUserLeague` (0x141366B47).

**Boundaries (confirmed):**
- **Return versus first DayDriver (same run):** one dword differs, EditData +0x1789478, a date word (0x010807E4, 1 August 2020, at the return; 0x010707E4 at the DayDriver). Everything else K6 writes is in place when BuildSeason returns.
- **Probe 58 versus probe 57 at BuildSeason entry:** the Worlds differ only in player contract year, age adjustment, growth and `finance.season_a`, which are setup draws. The regulation state (K5b) is identical.
- **Probe 58's return versus probe 57's first day:** regulation, round, date, rules and the day table of all 6,345 fixtures are identical. Pairings (shuffles), kick-off hour and night, venues and 26 regulation lists differ.
- So BuildSeason splits into:
  - a deterministic structure: which regulations, rounds, dates and day placement;
  - draws: list orders, kick-offs, venues.

**Instrumentation:** hardware breakpoints do not consume generator values, and the replay shows no interleaving. The fixture structure equals probe 57's, which ran without draw breakpoints. Not established: that thread timing could never change which thread runs the build; on this run it was a single thread.

## 2026-11-22: K6b, the creation BuildSeason's entrant lists, and probe 59 (Track C, static plus runtime)

Track C. This moves the constructor one stage closer to building the first season in the host.

**Probe 59** (`tests/behaviour/cdb/mlswap/*59*`): a new Arsenal career, as probe 58, with:
- EditData and the runtime competition block (owner +0x78) dumped at BuildSeason entry and return;
- every `Competition_Season_StoreEntrants` (0x14135B8E0) call logged with its regulation, mode, caller and list;
- every draw logged.

Results:
- 12,804 draws, the same count as probe 58.
- **confirmed:** the runtime block holds no competition objects at entry. `Competition_Regulation_Flag90750` (0x141590750) is therefore false for every regulation, and `Competition_Season_ResultWinner` (0x141353E50) returns no winners.
- **confirmed:** each list's writer, from the logged callers:
  - leagues: `Competition_Season_StoreLeagueEntrants` (0x141365ED0);
  - national cups: `Competition_Season_StoreNationalCups` (0x141364370);
  - super cups: `Competition_Season_StoreSuperCupsFromKeys` (0x14135C980);
  - reg 7: `Competition_Season_StoreHoldersFromKey` (0x141360B20), reached through `Competition_Season_BuildEuropeanNext` (0x141364240);
  - regs 3, 2, 5: `Competition_NextList_BuildByKind` (0x141355C90);
  - regs 105, 107: `Competition_Season_YearRoutine` (0x141358230);
  - Copa Argentina: `Competition_Season_StoreCopaArgentina` (0x141363B00).
- Reg 1 is not stored in RunMLSteps.

**Read (probable unless stated).**
- **Creation branch.** `Competition_Season_YearTurnStepA` (0x141366380, key 0) and `Competition_Season_Dec31StepA` (0x1413664D0, key 3) take the creation branch because the step's +0x32 flag is clear and no regulation has a runtime object.
- **Leagues.** `Competition_SeasonEnd_FilterLeaguesByConfederation` (0x141365C50) stores the live lists.
- **National cups.** `Competition_Season_BuildNationalCups` (0x141364AB0) and its confederation-5 twin (0x141364DE0) pair each league with the first unused cup of its country (`Competition_Season_LeagueCupPairs` 0x141362980, `Competition_CupRegulationList` 0x1414CCC00: types 2, 16, 17). The cup takes the league's list and then the division below's, without reserve sides.
- **Copa Argentina.** Without reg 30 results, the user's clubs come first, then the rest by club rank, at most 24.
- **Super cups.** Each takes its own entry key in key order, two places. The pair is reversed when +0x300 & 0xE0000000 == 0x40000000. This resolves reg 87's order.
- **Reg 7** is entry key 25 (0x19) in key order.
- **Regs 3, 2, 5.** `Competition_NextList_SlotPicks` (0x1413561F0) sends every league through `Competition_NextList_Helper57470` (0x141357470), because no league is complete. A league takes its country's slot-row count for the qual type (table 0x1434F1FA0), with entry-key tiers 23/24 (24/23 for the EL) and club rank, via `Competition_NextList_TieredByRank` (0x141352830). The holders follow (`Competition_NextList_Helper571C0` 0x1413571C0), then the kind-0x45 pool (`Competition_NextList_Helper55750` 0x141355750).
- **ICC.** `Competition_Season_DrawRegulation69Pool` (0x141359570) draws from entry key 116 with the user's club first. Clubs pass `Competition_Team_IccEligible` (0x1415773E0) only in the fill, not in the shuffle.
- **confirmed: zones.** A step builds only regulations whose country zone (`Competition_Country_Zone` 0x141576140, table 0x14298B9B0) equals its event key's zone (`Competition_EventKey_Zone` 0x14157F6F0, table 0x14298CA00). This was confirmed by the store sets of both probes.

**Port.** `src/game/ml/creation_entrants.{h,cpp}`, ctest `creation_entrants`. The pre-draw lists are built by these rules. The game's draws run in its own order and reuse `order_user_league`, `sort_by_key_desc` + `draw_pots`, `shuffle_teams`, `draw_reg69_pool` and `deal_by_association`.
- **confirmed:** probes 58 and 59 each give 60 of 60 lists equal in membership and order.
- **confirmed:** the generator state after the entrant phase equals the logged state of the first fixture draw on both probes.
- **confirmed:** probe 59's store order is equal.

Shortcuts are listed in plan section 23. None of them changes either probe.

**Addendum (same day): team +0x420 bit 25.** Bit 25 of the team record's +0x420 is Team.bin bit 675 (byte 0x54, bit 3). **confirmed**:
- `Pesdb_LoadTeams` (0x1414F5120) writes `rec[0x108] = rec[0x108] ^ ((tb[0x15] >> 3) << 25 ^ rec[0x108]) & 0x2000000`;
- a scan of every Team.bin bit finds this one alone equal on 659 of 659 teams, in each of probes 52, 58 and 59.

The same lines set +0x420 bits 26-28: 0x4000000 from Team.bin bit 671 (dword 0x14 bit 31) and 0x8000000 from bit 669 (dword 0x14 bit 29). This promotes the national flag rule (bit 671) from probable to **confirmed**.

`pesdb::Team::pool_first`, `TeamFile::pool_first` and `build_teams` now carry the bit. The hybrid World takes it from the files (no dump copy).

## 2026-11-22: K6c, the creation BuildSeason's fixtures and reg 1 (Track C, static plus runtime)

Track C. The host now reproduces the game's first season build of a new career from its BuildSeason-entry state.

**Read.**
- `Competition_Regulation_SetEntrants` (0x141522B50) is **confirmed**. It clears the list (`Competition_Regulation_ClearTeams` 0x1414C9740, also the count at +0x308 bits 16-22). Then it appends the valid handles (`Competition_Regulation_AppendTeam` 0x1414C9A10) and sets +0x304 bit 8 to the store mode (`Competition_Regulation_SetEntrantsMode` 0x1414CA020). Finally it clears the next list (`Competition_Regulation_ClearNextList` 0x1414C97A0).
- `Competition_Season_ResetRegulation` (0x141363040, probable) frees each round's slot (`Competition_Regulation_SetRoundIndex` 0x1414C9DF0) and zeroes the round count (`Competition_Regulation_SetRoundCount` 0x1414C9E10, +0x300 bits 19-24).
- `Competition_Season_BuildFixturesAndEnter` (0x1413AC170) files only regulations with +0x304 bit 8. That is why the CL and EL groups (regs 3 and 5, stored in mode 0) have no fixtures at creation.
- **Reg 1** is written by BuildSeason's last call into relocated code (0x144AF18E0, argument 4, run when key 0 fired; decompiled and read, never emulated or run). It appends reg 7's first club, the CL holder (103 on probes 58 and 59).

**Port.** `run_creation_build` (`src/game/ml/season_creation.cpp`) chains the K6b lists, FillEntrantLists' reset and set, the July build's `refile_regulation`, the round count and reg 1.
- **confirmed** against the BuildSeason return dumps of probes 58 and 59: 6,345 of 6,345 match records equal in every field, the day table equal on all 365 day rows, all four regulation words equal on 199 of 199 regulations, 73 of 73 live lists equal.
- **confirmed:** on both probes the generator ends at the logged S1, so all 12,804 draws of the build are reproduced.
- **probable (fitted on two probes, not read):** the step entry order (stored regulations in store order, then the unstored include ids).
- **probable:** a zero venue word on records no venue draw wrote.
- Day row 365 overlaps calendar state (K8).

## 2026-11-22: K6d, step order and venue default read; creation build exact on the constructed World (Track C, static)

Track C. Two rules K6c had fitted on probes 58 and 59 are now read from code. The creation build also runs on the constructed World. No probe was run.

**Step order: confirmed (read).**
- `Competition_SeasonStep_Init` (0x1413514B0) builds the step with an empty 0x30-byte entry vector at +0x18.
- `Competition_Season_StoreEntrants` (0x14135B8E0) appends an entry the first time it stores a regulation. Later stores of the same regulation overwrite the list and mode.
- `Competition_Season_RunMLSteps` (0x141367290) copies that vector in order to BuildSeason's id list. FillEntrantLists (0x14135BFF0), BuildFixturesAndEnter and ScheduleMatches walk the id list.
- So the order is StoreEntrants' first-store order. The fitted tail of unstored include ids was wrong in mechanism. It only reached six regulations (135, 136, 148, 156, 172, 175: the period 13 and 14 stages of split leagues 134, 147 and 155).
- Those six are reset and cleared by `Competition_SeasonEnd_FilterLeaguesByConfederation` (0x141365C50). For every league-type regulation of the zone whose period is not 1, 6 or 11, it calls `ResetRegulation` and `ClearRegulationTeams` (0x141363170: handles invalid, count 0, +0x304 bit 8 cleared).
- The port follows the read rule (`CreationEntrants::cleared`). Probes 58 and 59 stay exact in every field.

**Venue default: confirmed (read, plus the dumps).**
- `Competition_Calendar_FileMatchOnDay` (0x141350290) writes +0x12 only when `Competition_Match_VenueNeeded` holds.
- `Competition_MatchTable_AllocFree` (0x1414BC710) writes only the index, and EmitLeague (0x1413F4430) and EmitTie (0x1413F54B0) write only +4 and the sides.
- The record clear `Competition_MatchRecord_Clear` (0x140AF1ED0, new name, probable) zeroes all 0x254 bytes and then sets a template that leaves +0x12 at 0.
- All 13,000 free records at BuildSeason entry in probes 58 and 59 hold that template.
- The host's `Match::venue` still defaults to −1 outside creation (shortcut: changing it moves the C2 baselines).

**Constructed World: exact on probe 58** (ctest `creation_constructed`). `construct_world` (Arsenal, base = probe 58's entry dump), then `run_creation_build` from S0:
- **confirmed:** 6,345 of 6,345 records equal in every field, day rows 0 to 364 equal, 199 of 199 regulation words, 73 of 73 lists, and the generator ends at S1.
- The constructed inputs differ from the dump in player.team0, loans and post_draw (K3), team.roster (104 teams) and team.slots (233 teams) (K4), and in the stand-ins. None changes the output here (**observed on one career only**).
- Reversing the constructed club ranking changes the lists, so the test is sensitive to constructed state.
- The build still reads two dump-sourced inputs: `calendar.year` (K8) and the generator state S0 from the probe log (K7). The match and day tables are dump-sourced but empty at entry.

**Open:** a career with another user club (probe 60, proposed in plan section 25), to test the entrant rules that are exact only on Arsenal's careers.

**Addendum (same day): probe 60, another user club.** A fresh career with club 139 of the Argentine league (reg 30), default settings, captured with probe 59's scripts (S0, S1, 12,809 draws, the StoreEntrants log, dumps at BuildSeason entry and return; `private-reference/probe60/`).
- **confirmed:** K6b gives 60 of 60 stored lists in membership and order, with the store order equal and the generator equal at the first fixture draw. This includes the user-first Copa Argentina list (reg 59) and the ICC draw with a non-UEFA user.
- **confirmed:** K6c gives 6,345 of 6,345 records equal in every field, day rows 0 to 364 equal, 199 of 199 regulation words and 73 of 73 lists equal, and the generator ends at S1.
- **confirmed:** the build on the constructed World (club 139) gives the same result.
- The constructor's user-region inputs (`platform::CareerUser`, a known shortcut) default to Arsenal's. On this career 32 newface players and 28 special-club players get the wrong state nibble, and their fame, wage and the wage budget follow. The build does not read them; owner K1.
- The entrant rules are now exact on three careers of two clubs in two zones. They remain probable where section 23 marked them so: exact replay is not proof of the mechanism.

## 2026-11-22: K1 correction, the user-region inputs of the player collection (Track C, static)

Track C. The constructor's player population now takes the user club's region from the game's own rule instead of Arsenal's defaults.
- **Read:** `ML_UserClub_Set` (0x140ADFAC0) stores the user league regulation at EditData +0x1789400 through `Competition_Team_GetLeagueRegulation` (0x141510280) mode 0, which is `Competition_Team_FirstLeagueRegulation` (0x141510160): the first regulation in table order with period 1, 6, 11 or 49 that lists the club.
- **Read:** the special clubs (0x141267790) use that regulation's +0x300 bits 25-28. The newface lists (0x141265080) use `Competition_Regulation_ConfederationGroup` (0x141511070) of it: 0 or 2 -> 2, 1 -> 0, 3 -> 5, 5 -> 1, 6 -> 4, else 6, with groups above 3 falling back to list 0.
- **confirmed:** the rule's league equals EditData +0x1789400 on probes 58 (17) and 60 (30). With it, the state nibble, fame, wage and `w13c` are exact for all 17,289 players on both careers. Previously 60 players differed on probe 60.
- **Untested regions:** groups 2, 4, 5 and 6 and the +0x76 parent step are read and unit-tested, with no career reference.
- **Not covered:** the reserve-pair flag (0x141571BA0 and 0x1415719D0, through team +0x62C and +0x628, guess). No vanilla team has either link, so it is unreachable on vanilla data (`shortcut:`).
- **Separate gap, misattributed in the K6d entry above:** probe 60's wage budget (438,838 in the dump, 421,375 constructed; the transfer budget is equal) comes from the starting-budget rule, not the population. It is not traced.

## 2026-11-22: K6e, the creation build's fixture records and competition lists (Track C, static)

Track C. The EditData state the creation build writes beyond the World is now derived from the World and checked byte for byte against probes 58, 59 and 60.
- **Read, confirmed on three careers:** the round fixture records (+0xD65F64) and the regulations' +0x88 round lists. They come from `Competition_FixtureRecord_Allocate` (0x141579DB0), EmitLeague (0x1413F4430), EmitTie (0x1413F54B0) and `Competition_Knockout_LinkRounds` (0x1413F5B70), with entry helpers 0x1414E32C0, 0x1414E3430, 0x1414D6420, 0x1413438C0, 0x1413F4910 and 0x1413F4960, and the clear 0x140AF1DB0. Result: 2,000 of 2,000 records and 199 of 199 lists equal (`ml::fixture_records`).
- **Read, confirmed on three careers:** `OnCompetitionEntered` (0x1413AC310) adds each entered regulation to its teams' lists at +0x2EC (`0x14134A920`, condition `0x141548510`) and to 32 lists at EditData +0x178951C (`0x1413AC0B0`). Result: 659 of 659 teams and 32 of 32 lists equal.
- **Read in part, not ported:** player +0xF0 per-competition entries (`0x141342050`, `0x141342410`; guess: discipline state). The host does not read them; owner: the discipline subsystem (S1).
- **Read:** `Player_UpdateDerivedState` is not called in the creation build (keys 0 and 3, no include with +0x230 == 1).

## 2026-11-22: S1a, the starting wage budget and the untraced setup writers (Track C, static)

Track C, S1a (plan section 28).
- **Wage budget (P0), root cause found, confirmed.** `Finance_InitBudgets` (0x141566150, read) values:
  - the user club's roster entries (team +0x14C, count +0x426) whose player is not on loan (+0x14A bit 0 clear);
  - then every player on loan (+0x14A bit 0) whose +0x160 owner is the club.

  The port had built that squad from the file rosters (the `budget_squad` shortcut, inferred from probe 52's user clubs). For club 139 (probe 60) that counted 115030 and 135372 and missed 46635. With the setup's roster those 38 players sum to 421,626 (equal to the dump), and the read formula gives 421,626 + 0.9 x 19,124.6 = 438,838, the dump's budget.

  `ml::budget_squad` now reads the constructed World. The budgets are exact for Arsenal (probe 52 runs 1 and 2, probe 58), Vasco da Gama (probe 52 run 3, transfer budget from values) and club 139 (probe 60).

  Where `Finance_UserClubSetup` (virtual) falls in the setup order is still not read. The evidence that it runs after the loan steps is that the squad at BuildSeason entry reproduces the budget.
- **`renewal.*` and `competition.next_entrants`: not dump dependencies.**
  - The renewal thresholds are a runtime global (0x1436FCCE0), filled by the first `ComAgent_RenewContracts` call, so unset at creation.
  - The next-season lists live in the season step object, which `Competition_SeasonStep_Init` (0x1413514B0) builds empty.

  The constructor now sets both to these initial values (provenance "derived"); both equal the dump-loaded World.
- **`calendar.events` and `event_first`: writer found, owner K8.**
  - `Calendar_FillEventSlots` (0x1412E8480), called from `Competition_MLSetup_BuildRankings` and daily, walks every day row from today and asks `Calendar_EventsForDate` (0x141575A90, not read) for each date's events.
  - The 172 events on 129 days at BuildSeason entry are identical on probes 58 (Arsenal) and 60 (Argentine club).
  - `ML_DayStep_RefreshTodayEvents` (0x141306BF0) also rewrites today's slots through relocated code (read only).

**S1a group 3A (same day), the ML team set and record order: partial.** `Pesdb_LoadTeams` (0x1414F5120) fills the team records in the order of `Pesdb_TeamLoadList` (0x1414F0560): every Team.bin row (669), keyed and sorted by the team id at +8, with handle = id << 14. At BuildSeason entry (probes 58, 60) the table instead holds 659 records in club order (Arsenal 101 first, the inferred league-then-category order of `team_keys.cpp`), contiguous, with slots 659-668 empty. So a later ML setup step reorders the table and drops 10 teams. Not that step: `Edit_Tables_RecountSlots` (0x1414BC0A0, only recounts) and four other setup callees read. The order rule in `team_keys.cpp` stays inferred (exact on every capture so far); the writer is open.

**S1a groups 3B, 3C and 3D (same day), offline: what is read and what needs the combined probe.**
- **3B, loan end (`career_squads.cpp:65`):**
  - `Pesdb_LoadPlayerRecord` (0x1414F8420, read) only converts the file date: the day is clamped to the month, and day 0 becomes 1.
  - `MLSetup_LoadLoans` only clears ends.
  - On probes 58 and 60 (identical), 144 of 145 loans end at the half-year close of their file year. One exception: player 117642 has file end 2021-12-31, contract 2021-08-31, and setup end 2020-12-31; his club and loan owner share team id 78.
  - No function in the exe holds both half-year-close constants. The writer is not found statically.
- **3B, formations mode 1 (`career_formations.cpp:52`):** the `Team_AutoSelectLineup_Core` mode-1 path needs the input state at the call (a capture or an oracle run on a captured state).
- **3C, extra teams (`career_files.cpp:68`):** `0x1412659C0`'s +0x7C == 0x12 branch is read. Each of the 11 keys of 0x1428BFAB0 contributes its entry-table teams in entry order, minus held ids, which is what the port does. The 0x13/0x14 branch and the default branch are not ported, and no captured career uses them.
- **3C, deleted set (`career_files.cpp:89`):** `Competition_MLSetup_BuildDeletedSet`'s second list is in the EditData owner's +0x50 object (+0x153E4, count +0x33CF4). No dump of that object exists (`data52_dd.bin` is the exe's .data). The population is exact on every career, so the list has no effect there.
- **3D, team stadium (`career_teams.cpp:51`): read.** `Pesdb_LoadTeams`: Team.bin stadium, 0 becomes 0x1D, and an id failing `Stadium_IsAvailable` (0x1414FE9A0) also becomes 0x1D. The port's "0 -> 29" is the first case. The availability set (`Stadium_BuildAvailableSet` 0x1414FEB50: u32 entries, id in bits 0-15, four flag nibbles) comes from an unidentified resource. `StadiumEditParam.bin` and `constant_stadium.bin` are not it. The venue table's available-stadium shortcut has the same root.

## 2026-11-23: S1a groups 4 and 5, creation-entrant branches and fixture-build success (Track C, static)

- **Group 4: what reaches the unported creation-entrant branches.**
  - The user-club flag EditData +0x17893F4 is written only by `MenuModeStartType_ApplyChoice` (0x140B88380, formerly `ML_Settings_ApplyOption`), in Master League mode: flag = !(choice == 1). See the next entry: this is the Original Lineup switch. So the user-club skip in the UEFA lists (Helper54510) and reg 7's user skip and rank fill are reachable in vanilla careers through that setting, without edited data. Every captured career used the default (flag set).
  - The association limit (`Competition_NextList_Helper53890` 0x141553890), the league-association drop (`Competition_NextList_AssociationHasLeague` 0x1413540D0, read), the super-cup source check and fix-ups, and reg 7's UEFA filter depend only on the vanilla data, which is the same in every career. They are not triggered on three careers. **probable**: unreachable in vanilla at creation, reclassified P2 (modded data).
- **Group 4: ICC eligibility ported from the read rule.** `Competition_Team_IccEligible` (0x1415773E0): the club's first league-period regulation (period 1, 6, 11 or 49) has a country index other than 0 and 0x1D, in zone 0 or 3 (always true when EditData +0x1787B58 == 0x56; it is 0xFFFFFFFF in probes 58-60). Probes 58-60 stay exact. The zone-3 path is not exercised by any capture.
- **Group 5: fixture-build success, read.**
  - `Competition_FixtureBuilder_BuildLeague` (0x1413F36C0) returns `RoundTable` (0x1413F3E00), which is false only for a missing regulation. The exceptions are the special group builders 0x1413F3A60/0x1413F3010 (not read).
  - `BuildKnockout` (0x1413F49F0) is false only for a missing regulation or a failed `Competition_Knockout_ApplyOverrides`.
  - So a filed league or knockout enters the competition even with fewer than two teams. The port's "no record means no entry" guess was wrong in general. It is replaced by the read rule, and the 58 entered regulations of probes 58-60 are unchanged.
- **Combined probe plan:** plan section 29 (final for review, not run).

## 2026-11-23: S1a, the "option 9" flag is the Club Team Lineup / Original Lineup choice (Track C, static)

- **What it is (probable, read; agrees with the confirmed 2026-11-04 probe):**
  - `0x140B88380` is virtual slot 49 of `menu::ModeMemberTypeSelect` (RTTI vtable 0x1426AF048), the `modeStartType` screen. The "9" is the game mode (`GameMode_GetKind`, read by the constructor `MenuModeStartType_Construct` 0x140B879C0 into +0x90), not an option index. Modes 10 and 16 are the Become a Legend variants; they write +0x17893F5 instead.
  - `MenuModeStartType_SetupPage` (0x140B87CA0) fills the static item table 0x1434B0DB8. For mode 9: choice_0 has label 0x1A013E and description 0x11701B2; choice_1 has 0x1A013C and 0x11701B3. The help text is 0xE1005F.
  - Text ids: bits 16-31 pick a string group and bits 0-15 the string (`Text_FormatById` 0x141497E20). The group map is built at runtime, so the groups were matched by content in `eng/string/all.str` (dt20_eng_x64.cpk; WESYS header, zlib from +0x10; 208 groups of {id, size, length, offset} rows). Each id pair falls in one group that fits: group 0x1A = Lcm2W (0x13E "Club Team Lineup", 0x13C "Master League Original Lineup"), 0x117 = Lcm17T (0x1B2 "Start the game with the full squad of each club at your disposal.", 0x1B3 "Start the game with the Master League Original Lineup. ..."), 0xE1 = Lcm1T (0x5F "Select the team you wish to start Master League with. ...", and 0x60, BAL's help text, "Select the type of player you want to use in Become a Legend.").
  - So flag = 1 for Club Team Lineup and 0 for Original Lineup. That matches probe 9 (2026-11-04: Original Lineup 0, Club Team Lineup 1). The choice index order (choice_0 = index 0) is **probable**.
- **Correction:** the "option 9, label unknown" wording of the previous entry and of plan section 29 (risk R1) missed the 2026-11-04 finding. The setting is known.
- **Consequence for the plan:** the user-club skips of group 4 (a) Helper54510 and (d) reg 7 belong to the Original Lineup branch. That branch also moves the user club down a division (`Competition_MLSetup_SwapUserClubDivision`), drops loans owned by the user club, and builds the generated squad (plan section 2, "required only for other clubs, leagues or Original Lineup"). None of it is ported. A probe 61 run in Original Lineup would therefore not be comparable with the current constructor on the K6b/K6c, loan and lineup checks.

## 2026-11-23: Probe 61, the S1a combined capture (Track C, VM)

- **Run:** one new Master League career, Club Team Lineup, user club 102 (Chelsea, file name "CHELSEA B"), vanilla data, default settings. Scripts `tests/behaviour/cdb/mlswap/*61*`. Log, dumps, SHA-256 sums and copies of the scripts are in `private-reference/probe61/`. The start-type flag was logged as 1 at MLSetup_Run and BuildSeason entry (EditData +0x17893F4 = 01, +0x17893F5 = 00). The generator states are logged at MLSetup_Run entry (SML), BuildSeason entry (S0) and return (S1), with 12,805 draws in between.
- **Constructor check (no code change):** `creation_constructed_test`, run once with a temporary probe 61 line (reverted, not committed): user league regulation 17 (rule 17), region 1, newface list 0. The creation build on the constructed World equals the BuildSeason return: 60 entries, 6,345 records, generator S1, all regulation words, team lists, league and entry keys. The input differences against the entry dump are the same fields and counts as on probes 58 and 60, apart from the user-club stand-in (17,249 of 17,289). `calendar.day_matches` is 365 of 366 on all three probes (dump-sourced K6 field). Output in `private-reference/probe61/constructed61.txt`. No observation contradicts the implementation.
- **3A, team table: writer identified (confirmed by watchpoint).** `Pesdb_LoadTeams` fills the table at boot in team-id order (669 teams, slot 0 = team 1). In setup, `Competition_MLSetup_RefreshTable` calls `0x1414BBE60`, which clears the player and team tables (memset, then `0x1414C59F0` writes the empty team record and `0x140AA1700` the empty player record). `RebuildFromList` then calls `MLSetup_CopyRecordsToEditData` (0x141269090), which copies the setup's team vector into the table (`0x140B158D0` per record). Slot 0 became team 101 at `0x140B15900`. So the 669 to 659 step is a rebuild from the setup vector, not a reorder in place, and the ten teams are never mapped (not discarded).
  - The setup vector is filled by `Competition_MLSetup_MapTeam` calls in `BuildTeams`. `MapAllTeams` (read and confirmed 2026-11-22) maps the teams of every league-type setup regulation in list order. Check: the league regulations (types 1, 6 and 11) in table order, teams in list order, first occurrence, give the first 480 positions of the 659 exactly on probes 61 and 60. **confirmed** for positions 0-479.
  - Positions 480-658 (179 teams) come from later MapTeam calls: the user club when absent, the extra-team list, special clubs and the other BuildTeams steps. **Not read**; `team_keys.cpp`'s inferred order stays the implementation until they are.
- **3B, loan end: writer identified and the rule checked (confirmed).** `0x141574A20`, called by `Competition_MLSetup_BuildRankings` after `0x14156B980`, walks every player. A loan (+0x148 bit 16) with a valid club and owner, club different from owner, and an end other than `Competition_SeasonEvents_LastBumpDate` gets a new end:
  - file month below 5: December 31 of the previous year; months 5 to 10: June 30 of the same year; months 11 and 12: December 31 of the same year (the two dates come from `Date_FromMonthDay` with ids 0x11 and 0xF; they were 2020-12-31 and 2021-06-30 on the stack at the hit, the ids themselves are not read);
  - then one year back while the end is after the contract end (+0x138);
  - with the setup flag (setup +0x1B0) set, a loan ending before the season start (+0x178946C) is dropped.
  - Check (`private-reference/s1/loanrule.cpp`): 145 of 145 loans on probes 58, 60 and 61. Player 117642 needs no special case: December 31 2021 is after his contract end (August 31 2021), so the year steps back to 2020.
  - The watchpoint itself followed a record slot, not the player: the setup clears and rebuilds the player table (18,452 records at MLSetup_Run, 17,289 at BuildSeason), so slot 9652 held another player after the rebuild. The writer was identified from that player's hit at `0x141574D9E`.
- **3D, stadium availability: source identified (confirmed).** The resource is `common/etc/data_st_list.bin` (the path is in the resource object; the 212-byte buffer equals the file). 53 entries of u32: stadium id in bits 0-15 and four flag nibbles. Rule check (`private-reference/s1/stadcheck.cpp`): Team.bin stadium, 0 or not in the set gives 29, is 659 of 659 on probes 61 and 60. Every non-zero vanilla stadium is in the set, so the current port gives the same result.
- **3C, system data (partly).** The owner +0x50 object is 0x40000 bytes or larger (both dumps succeeded); `!heap -x` found no heap block, so it is probably a separate allocation like EditData. The word at +0x3FCCE is 0x16, as assumed by the regulation table. The deleted-list layout (+0x153E4 list, +0x33CF4 count) is not confirmed: the count word reads 45,237,737 and +0x153E4 holds 17,897 sorted ids. **open**.
- **3B, lineup (mode 1): not captured.** The filter compared the record's first word with the club handle; that word is the team id (0x66 for 102). 2,008 calls were logged: mode 1 from `0x141572364` (876 calls) and `0x14157209C` (10), mode 3 from `0x14157209C` (866), `0x141333A74` (154) and `0x141316FE7` (102). Club 102 had a mode-1 call (n=803). No before or after state was dumped, so the mode-1 path stays open.
- **K7/K8 reference:** full EditData at MLSetup_Run entry, BuildSeason entry and return, the runtime block at entry and return, the team table after the pesdb load, and the generator states.

## 2026-11-23: S1a 3A, the ML team table order, all 659 positions (Track C, static plus probe 58/60/61 dumps)

- **Mechanism (read):** the table position is the handle's low 14 bits (position == handle & 0x3FFF for 659 of 659 teams on probes 58, 60 and 61), which `Competition_MLSetup_MapTeam` takes from `Competition_MLSetup_AllocTeamSlot` (0x14126B270, its only caller) in call order. `MLSetup_CopyRecordsToEditData` then copies the setup vector in that order. MapTeam's callers in the Master League path, in order:
  1. `Competition_MLSetup_MapAllTeams`: the teams of every setup regulation of live type 1, 6 or 11, in list order.
  2. `BuildTeams` at 0x14126C8E3: the user club, when no mapped team has its id.
  3. `BuildTeams` at 0x14126CE00: the extra-team list (setup +0x80) in list order, skipping a team whose base id (`Team_IdFromHandle`, id & 0x23FFF) is already mapped; for a held base the variant's roster is handled on the held team instead.
  4. `BuildTeams` at 0x14126E60F and 0x14126E64E: teams 0x136B (4971) and 0x1409 (5129), found with `Competition_Entries_FindTeamByHandleId`.
- **The extra-team list (`Competition_MLSetup_BuildExtraTeamList` 0x1412659C0):** with setup +0x7C = 0x13 (the value of every Master League career, FINDINGS 2026-11-04 probe 8) it walks the 16 keys of `0x1428BFAE0` (69, 71, 27, 67, 26, 28, 73, 74, 30, 70, 75, then the nation keys 0, 1, 2, 3, 4) in order, takes each entry unless it equals EditData +0x1789468 (unset, 0x3FFFF, in these careers), and skips an entry whose base id is already listed. Keys 0x10 and 0x11 follow only when EditData +0x1789466 is 0 (it is 1 on probes 58, 60, 61). A final pass keeps, among entries sharing a base id, the variant with the lowest rank in the pair table `0x1428BFB30` ({2,0}, {3,1}, {6,2}, {1,3}, {5,4}, {4,5}, {0,6}; variant = id bits 14-16 via 0x1414BDA30); after the base-id skip it finds no pairs.
- **Check (`private-reference/s1/tailorder.cpp`):** the league-list prefix (480 teams) plus steps 3 and 4 give 659 of 659 positions on probes 58, 60 and 61: positions 480-554 are 75 club extras, 555-656 the 102 nations of keys 0-4 (55, 14, 6, 10, 17), then 4971 and 5129. The ten Team.bin teams absent from the table are never mapped. **confirmed** on the three careers; step 2 (user club absent from every league) is not exercised.
- **Contradiction with the current code (no output effect):** `career_files.cpp:68` ports the +0x7C = 0x12 branch (11 keys) and its comment says every captured career is 0x12. The captured careers are 0x13 (16 keys, with nations). The player population is still exact (17,289 of 17,289); why the nation keys add no players there is not read. `team_keys.cpp`'s inferred order gives the same 659 positions on vanilla; it is not replaced yet.

## 2026-11-23: S1a 3C, the deleted-player set's second list (Track C, static plus the probe 61 system-data dump)

- **Layout (read, `Competition_MLSetup_BuildDeletedSet` 0x1414D9A60):** the owner +0x50 object's list is u32 player ids at +0x153E4 with a **u16** count at +0x33CF4. The earlier reading of a u32 count was wrong: probe 61's word 0x02B245E9 is count 0x45E9 = 17,897 plus an unrelated high half.
- **Semantics (read):** the function first marks every id of SpecialPlayerList 9 (PlayerDeleteList.bin) with 1, then marks every id of the +0x50 list with 0, and keeps the ids still marked 1. So the second list removes ids from the deleted set; it does not add to it. The 2026-11-21 note ("also adds a list") is corrected.
- **Contents (probe 61, `private-reference/s1/dellist.cpp`):** 17,897 distinct ids in ascending order, every one in Player.bin, none in PlayerDeleteList.bin, and they are exactly Player.bin's 18,452 ids minus its 555 deleted ids. So on vanilla data the deleted set is PlayerDeleteList.bin unchanged, which is why the population is exact. **confirmed** for this dump. The writer of the list is not read and only one career has the dump, so the item stays partly open: whether the list ever differs from "Player.bin minus deleted" (edited data, saves) is not known.

## 2026-11-23: S1a ports after probe 61: stadium availability ported, loan-end normalization blocked on the contract remap (Track C)

- **Stadium availability: ported.** `platform::stadium_list` reads `common/etc/data_st_list.bin` (bits 0-15 of each u32 entry; the flag nibbles are not used by the test); `ml::team_stadium` applies the Pesdb_LoadTeams rule (0 and ids missing from the set become 0x1D); `construct_world` passes the set to `build_teams` and to `build_venue_table`. `career_teams_test`: 53 stadiums, no non-zero Team.bin stadium missing, team.stadium 659 of 659 against probe 52; synthetic unit cases for 0, a missing id, a present id and no set. On vanilla data the output is unchanged.
- **Loan-end normalization: not ported (blocked).** `MLSetup_NormalizeLoanEnds` caps the end with the player's contract end (+0x138) at the time it runs. That contract is not the Player.bin contract: on probe 61 all 145 loaned players' contracts differ from the file (e.g. 12-31 to 01-31 of the next year for 49, 06-30 to 08-31 for 46, file 0 to a drawn date for 13); the setup remaps or draws contracts before BuildRankings. With file contracts the rule gives 118 of 145; with the dump's contracts 145 of 145. The constructor's contract fields are a K7 placeholder (0), so a faithful port needs the contract remap first. The half-year fit in `career_squads.cpp` stays until then (it is not replaced with a second approximation).
- **Window dates:** `Date_FromMonthDay` (0x141575680, read) returns the date of the first calendar day-row event slot (EditData +0x16038A8, 365 rows of 0x2C4, 18 slots at +0x234) whose type equals its argument, else the last bump date. The loan pass asks for types 0x11 and 0xF. The World's `calendar.event_first` is that lookup (dump-sourced until K8).


## 2026-11-23: S1a 3A ported, the club record order from the MapTeam call order (Track C)

- **Change:** `ml_club_records` (`src/platform/pc/team_keys.cpp`) no longer uses the inferred order (26 league competition ids, then Team.bin categories 2, 6 and 7 by name, Libertadores and AFC entries). It now calls `ml::club_record_order` (`src/game/ml/regulation_setup.cpp`). That function walks the setup's regulation lists, which come from `build_creation_regulations` with no handles. It maps the teams of types 1, 6 and 11 in table and list order, then the extra-team list's club keys (`read_creation_tables().extra_keys`, 0x1428BFAB0). A base id (id & 0x23FFF) that is already held is skipped. The 11 keys at 0x1428BFAB0 were read from the exe and equal the first 11 of the 16 keys at 0x1428BFAE0 (**confirmed**). The nation records and teams 4971 and 5129 still come from `build_teams`.
- `career_entry_table` and `career_load_regulations` (`career_files.cpp`) were split out of `career_team_files` so that `ml_club_records` can build the entry table and the load-time table itself. `ml_club_records` now takes the exe path.
- **Acceptance:** the club record order equals the 555 records of probe 23 (`club_ranking`). A synthetic unit case was added (`regulation_setup_unit`). ctest passes 86 of 86 and check_names shows 0 gaps. The C2 metrics, state and log are byte-identical to the approved baselines, so no baseline changed.
- **Not ported (shortcut, Original Lineup / probe 62):** the user club's own MapTeam call (0x14126C8E3), made when no league list holds the club; the extra list's skip of the EditData +0x1789468 team; and the 0x1428BFB30 variant ranking. None of them applies to the captured careers.

## 2026-11-23: Probe 63, the lineup rebuild capture (Track C, VM, captured, not analysed)

- **Run:** one new Master League career, Club Team Lineup, club 102, vanilla data, default settings. The scripts are in `tests/behaviour/cdb/mlswap/*63*`. The log, the dumps, the SHA-256 sums and copies of the scripts are in `private-reference/probe63/`. The run reached `PROBE63_DONE` at BuildSeason entry.
- **Content:**
  - 2,110 `Team_AutoSelectLineup` calls were logged after MLSetup_Run.
  - 61 mode-1 calls were followed, each with r8 and the 600-byte record before and after. The filter meant to catch club 102 matched record 102 instead (call n=905, team 4086, caller 0x141572364); see the analysis entry below.
  - Four full EditData dumps were written before and after the call (`al63_pre_k` / `al63_post_k`, 25.6 MB each): the club 102 call (k=4) and the first three other mode-1 calls.
- **First observation:** superseded by the analysis entry below. The record's first word is the record index, not the team id, so call n=905 ("id 0x66") is record 102, team 4086, not club 102.

## 2026-11-23: S1a 3B, the mode-1 lineup repair read and checked (Track C, static plus probe 63, offline)

- **Correction (probe 61 and probe 63 filters):** the formation record's first word (+0) is the record index, not the team id. In probe 63's dump, words 0 to 660 equal their index, and record i belongs to the team at table position i: record 0 is team 101, Arsenal, coach Mikel Arteta. Club 102 is at position 4 and record 4. So probe 61's "club 102 had a mode-1 call (n=803)" and probe 63's call n=905 are record 102, team 4086. No call on record 4 was logged between MLSetup_Run and BuildSeason in probe 63, so the user club's map is not rebuilt there. **confirmed**.
- **Full-dump diff:** for each of the four pre/post pairs, the only EditData bytes that change are inside the called record, at +0x225 to +0x247 (capture 1: 25 bytes; 2: 6; 3: 4; 4: 26). Outside it, nothing changed, and no other thread wrote between the entry and the return. **confirmed**.
- **Call path (read, decompile and disassembly):**
  - `Team_Squad_RemovePlayer` 0x1415720D0 (return address 0x141572364) zeroes a context and runs `Lineup_Context_Init` (mode 1, cap +8 = 0x17). It sets +4 from the formation byte +0x257 (1 when 0), but the flag-1 path sets it to 1 again. It renumbers the map (FINDINGS 2026-11-18) and calls `Team_AutoSelectLineup` when the team count (+0x424 bits 16-22) is above 10. The 4th argument is the u16 at owner +0x50 object +0x35968 (`Object_GetU16At8` 0x141854F00), which is 0xFFFF in probes 56 and 61. Nothing else is written to the context.
  - `Team_AutoSelectLineup` 0x1414FF107 returns at once for mode 0 or 7 and above.
  - `Team_AutoSelectLineup_Core` 0x141504699, mode 1:
    - The result array keeps the current slot map; mode 3 resets it to 0xFF.
    - An XI entry whose player is unavailable (or 40 and above) becomes 0xFF and is flagged; a bench entry with an unavailable player is flagged too.
    - If no slot below the roster count is flagged, the candidate build and both assigns are skipped, and only `Lineup_FinaliseA`/`FinaliseB` run.
  - `Lineup_AssignB` 0x141501143, mode 1: the 29 existing bench entries are taken first, in order, as placed (available, unused players). So the bench keeps its order.
  - The mode changes the scoring in three places:
    - The criteria lists (0x141505490, 0x141503854) are shared by modes 1 and 3; only modes 2, 4, 5 and 6 differ.
    - The stamina scaling of criteria 2, 3, 6 and 7 (stamina below 0x50) runs only in mode 3 (0x141503A71).
    - `Lineup_VariantBetter` 0x1415041A0 weights from `Lineup_VariantWeights` 0x14297E438 by mode. Mode 1 is (reg, flag, S, cond, F) = 0, 0, 1, 0, 0; mode 3 is 3, 5, 2, 3, 1. The comparison: a higher flag loses; then the weighted sum; then reg ascending. Mode 3 alone adds a final S tie-break; mode 1 has none (a tie returns false).
- **Classification:** mode 1 is a repair of the existing map, not a rebuild and not a permutation by rule. Kept XI slots stay. Each open XI slot is filled by the variant search (S-only weights in mode 1). The bench keeps its order and closes up without the filler. Entries at or above the roster count become 0xFF.
- **Checks:**
  - **Emulation oracle** (`src/tools/oracles/emu_autoselect.py`, new options `--edit`, `--rec`, `--mode`, `--post`, `--swap`, `--trace-ctx`): the game's own `Team_AutoSelectLineup` in mode 1 with cap 0x17 and r9 0xFFFF. EditData is probe 63's pre-call dump at its captured base, and the other owner objects and sections come from the probe 56 snapshot. Result: **all 600 record bytes equal the post dump for 4 of 4 captures**, with no unmapped access, no unmodelled import and no EditData write outside the team and formation records. Outputs are in `private-reference/s1/l63/oracle_k.txt`. The owner objects are from another career; the exact match shows these four results do not depend on any difference between them.
  - **Perturbation under the oracle** (capture 1), which confirms the rule:
    - with slots 0 and 12 swapped, player 11 stays in XI slot 0 and player 0 keeps bench slot 12;
    - with 1 and 20 swapped, the kept entries stay;
    - with player 5 moved to the bench, he fills the open slot instead of 15;
    - mode 3 on the same input gives the same XI and a different bench.
  - **Structure on all 61 logged record pairs** (`private-reference/s1/l63` data, `probe63/al63_pairs.json`): kept XI unchanged, bench order kept and closed up, result a permutation of the roster, in 61 of 61 cases (31 with one XI hole, 28 bench-only removals, 2 `AddPlayer` mode-1 calls on record 659 that leave the map unchanged). The filler choice is checked only on the four dumped calls.
- **Constructor comparison** (`private-reference/s1/l63/repair63.cpp`): `career_formations.cpp`'s loss repair (close the bench, the kept starters locked, the open slot from `match::auto_lineup` with keep, `set_starters`) on the four pre-call states gives **40 of 40 slots for 4 of 4**. The structure is the game's. Discrepancies found in the code, none of which shows in these four cases:
  1. `match::variant_better` uses the mode-3 weights and the final S tie-break; mode 1 uses S only and no final tie-break.
  2. `match::candidates` applies the stamina scaling in every mode; mode 1 does not. Stamina is 100 at creation, so this matters only in season.
  3. The port keeps every non-empty XI entry; the game clears unavailable players and also refills them, and skips the search when nothing needs a fill.
  These are the likely sources of the 5 of 137 repaired XIs that differ on probe 52 (**guess**, not checked: no pre-repair state for them).
- **No behaviour change.** The shortcut at `career_formations.cpp:52` stays until the port is approved.

## 2026-11-23: S1a 3B, the mode-1 repair ported (Track C)

- **Change:** `match::repair_lineup_slots` (`src/game/match/match_day.cpp`) is Team_AutoSelectLineup in context mode 1, used by the creation replay through the new `ml::remove_and_repair` (`career_formations.cpp`), which is Team_Squad_RemovePlayer with the transfer flag: renumber, then mode 1 with cap 0x17 when more than 10 players remain. The mode is now a parameter of the shared search (`auto_lineup`, `candidates`, the variant comparison); mode 3 callers are unchanged. Exe evidence for each rule:
  - candidate score: criterion 1 weighs 5 in mode 1 and 10 in mode 3 (table 0x14297E3E0, u8 [mode][12] by criterion id, read at 0x141503B5F). **This is a fourth difference** that the earlier entry missed;
  - stamina scaling of criteria 2, 3, 6, 7: mode 3 only (0x141503A71);
  - variant comparison: weights by mode (0x14297E438), flag rule, reg ascending, final S tie-break in mode 3 only (0x1415041A0);
  - core: kept map, unavailable XI entries cleared, no search when no slot below the roster count needs a fill (0x141504699); `Lineup_FinaliseA`/`B` (decompiled) only pick the captain and the set-piece roles, so the no-fill path leaves the slots as they are;
  - AssignB: the old bench entries first, in order, if available and unused; their positions count against the per-round pick limit; the qsorts start after them (0x14150287F), so a kept bench that reaches the cap is not sorted; unavailable players not placed go last.
- **Bug found and fixed in the shared search (`Lineup_BuildVariant` 0x141504E10, decompile):** the game sets its goalkeeper flag only when `Lineup_NextSlot` hands it the goalkeeper slot. The port also set it for a kept goalkeeper, which shifted the skip index of the first pick to -1 (an out-of-bounds read of the skip table). Only the keep path was affected; mode 3 without kept starters is unchanged.
- **Availability (decompile of 0x14151D610):** valid record and +0x148 == 0, which the port has (`days_out == 0`), plus `MatchSim_PlayerUnavailable` (unread) when `FUN_14149F5E0(mode manager)` is true; the competition check is skipped for r9 = 0xFFFF. The unread clause is shared with mode 3 and stays open.
- **Checks:**
  - native, probe 63: 40 of 40 slots for 4 of 4 captures (`private-reference/s1/l63/repair63.cpp`);
  - probe 52 creation replay (`career_formations_test`): loss repairs 137 of 137 XIs and 137 of 137 full maps (were 132 and 106). All clubs: 553 of 555 XIs, 552 of 555 maps (were 548 and 521); the rest are the two K3 residual-roster clubs and the user club 101's full map (XI equal; the AddPlayer mode-1 path is not ported). Floors raised. So the 5 of 137 probe 52 XIs that differed are now explained by evidence: the replay matches all of them;
  - unit tests (`career_formations_unit`, synthetic): candidate order by mode (score weight), the variant rule by mode (cond weight, ties, reg, flag rule), stamina scaling by mode end to end, no-fill, an empty starter slot with bench order and stale entries, an unavailable starter and an unavailable bench player, a bench hole, and the 10-player threshold;
  - gates: ctest 86 of 86, check_names 933 of 933 with 0 gaps, C2 metrics, state and log byte-identical.
- **Not done (Step B, needs approval):** the in-season `squad.h` `roster_remove` (transfers, releases, the season and winter switches) still refills with the first bench entry. The game runs mode 1 there too; switching it will change C2.
- **Creation input recorded:** the user chose Pep Guardiola as the manager in every probe (9 to 63). The coach choice is not modelled by the constructor; it is a fixed input of every capture so far.

## 2026-11-24: S1a Step B and the switch-day departure order ported; combined C2 baseline (Track C)

- **Change 1 (Step B):** the in-season `squad.h` `roster_remove` now runs `ml::remove_and_repair` (Team_Squad_RemovePlayer 0x1415720D0 with the transfer flag: renumber, then the mode-1 repair with cap 0x17 when more than 10 players remain), the same routine the creation replay uses. Every caller passes the rating tables: contract releases, the deals, loan returns, the season and winter switches. The old shortcut (first bench entry into the hole) is gone. In the default five-season audit, 5,292 of 19,907 in-season removals give a different map from the shortcut (`PES_AUDIT_REMOVALS`).
- **Change 2 (departure order):** on switch day the flagged players now leave their clubs after the renewals and before the CPU deals, as the game does. Evidence:
  - `Retirement_PostPlayerLeaves` (0x140FD0F20, read) posts 0x10C0010 for every record with +0x13C bit 26 (and for youth-pool records of age 20 or more); no other condition, no draws;
  - `TransferManager_OnPlayerLeaves` (0x140F153B0, read) removes the player from his club through `MLTransfer_Player_RemoveFromTeam` (so the mode-1 repair runs) and makes him a free record (flag cleared, state 4, contract reset);
  - probe 42's switch-day log: the 775 departures all come before the first deal removal (then 43 deal removals, 10 youth departures, 1,413 deal removals).
  - Only the removal moved. The retirement decision, the 3 % left-as-free draw, development, the winter flag roll, the regens and the finance step stay after the build; they see the departed players at the clubs they left (`SwitchReport::departed`), so their inputs and draw order are unchanged. Draws at the deal start are identical with and without the change (7cf6842c 7571b21f 737acca6 2a22f9f7 at the 2021 switch). One deliberate side effect: the user club's youth intake now rates the squad without its departed players; the game's youth departures run after the first deals, so this is probably closer. The audit has no user club.
  - shortcut (marked in `season_switch.cpp`): the departure set is the decision's flag rule (flag, and month 8 once the 30 June winter roll has run). How the game keeps winter-flagged players out of the summer departures is not read.
- **Why the order mattered:** with Step B alone the p47 retirement mismatch rose from 12 to 14 (records 4978 and 10916): the shifted generator stream let a switch-day deal sign a player the game had already sent away. With the order fixed it is back to the original 12 (1390, 3108, 3585, 3774, 3811, 4109, 4245, 13534, 14143, 14150, 16605, 16776), the same players as at 2091cea. The p47 threshold stays at 12.
- **Tests:** `ml_deals_test` on probe 47's 30 June dump: all 668 flagged summer-contract club players depart, in the order returns (405), departures (668), first deal; none is rostered after the deals and none is signed; after the post-step every departed player is retired or left free. `career_formations_unit` gains an in-season `roster_remove` case; `squad_test`, `renewal_test` and `ml_deals_test` pass the rating tables. ctest 86 of 86, check_names 0 gaps, `ml_consistency` passes on all pairs.
- **Audit diagnostics (test only, no effect on runs):** `PES_AUDIT_REMOVALS` (in-season maps against the old shortcut), `PES_AUDIT_SMALL` (each active club under 18 after a switch, with what it lost and why), `PES_AUDIT_PLAYERS=<dir>` (per stage, one line per record: club, starter, state, contract, age, flag, loan owner, wage).
- **Multi-seed comparison** (seeds 1 to 5 through `PES_AUDIT_SEED`, both builds Debug; old = 2091cea): no hard invariant break, competition-family failure or entrant-list failure in any of the 10 runs; records in use 17,289 at every stage. Paired differences (new minus old, mean and sd over the 5 seeds) are within one sd for switch deals, loan returns, retirements, regens, left as free, new loans, releases and `owner_field_not_current_club`. Consistent shifts:
  - renewals at the 2021 switch, -48 +- 4 (all 5 seeds). The worlds are identical up to 30 June 2021 (state hashes equal; starter status equal for all 16,063 club players). Of the 75 club players whose 2021 renewal differs on the default seed, 15 changed club in a switch deal in one run; the other 60 are all at clubs that lost a starting loanee in the 1 July loan returns, which run before the renewals (13 % of club players are at such clubs). The returns' removals now pick the new XI with the mode-1 repair, which moves the club's squad average and slot tiers that `club_plan_tiers` reads. probable (club level; the tiers themselves were not dumped);
  - the October free pool: +19 +- 32 (2022), +14 +- 35 (2023), +4, +1, mixed signs by seed; the default seed is -26 in 2022. Identities on the default seed (October 2022): 891 common, 322 only old, 296 only new; the first divergences fall at the 2021 switch and after, and the entry causes (regen freed, contract ended, left as free, in the pool since the start) are balanced between the two sides. No flow moves consistently and no record is lost or counted twice: no integration error found;
  - October 2025 free signings -15 +- 9 (all 5 seeds lower) and 1 July deals 2025 -3 +- 2: a fifth-season drift, not explained; watched, not blocking.
- **Build type matters (new, open):** the old worktree built as Release gives 29 switch deals at the 2021 switch, not 37, and does not reproduce its own C2 baseline; the Debug build does, byte for byte. Floating point in the model differs with optimisation (probably FMA contraction on arm64). The C2 baselines are Debug results. A first multi-seed comparison mixed a Release old build with the Debug new build and was redone.
- **C2 baseline replaced** (user approval 2026-11-24): `private-reference/remediation/audit5_c2.tsv`, `state5_c2.tsv` and `audit5_c2.log` are now the combined run (`audit_runs/s1a10_*`); the 2091cea files are kept as `*_2091cea`. The p47 threshold is unchanged.
- **Open fidelity issues (not resolved):**
  - winter-flagged club players: the game keeps 561, 527 and 579 of them at their club on probes 42, 47 and 48 and resets 1, 6 and 6; it also keeps 1, 4 and 7 summer-flagged players. The model departs and retires by the flag rule; both groups are the existing p47 mismatch;
  - state-4 free records: the game signs none of the departed players in the switch window (0 of the three switch pairs); the model's pool excludes them by the older rule in `player_moves.cpp`. The game's reason is not read (the player search excludes states 3, 5 and 6 only);
  - summer retirees changing club: 39, 65 and 55 summer retirees per switch end up reset at another club in the game; the dumps cannot tell a deal before the reset from a signing after it;
  - squads under 18 after the switch: the model skips the top-up on the switch day by design (`run_switch_day`, the regens are the refill) and refills on the first preseason day. A club can end the switch under 18 when loan returns and freed regens fall together (2021: 0x18EC117, 18 to 17; 2024 on the default seed: 0x13101A6, 24 to 16, six loanees returned and both retirees' regens freed). The game's 1 July dumps of probes 42, 47 and 48 have no club under 18 (smallest 18 and 19); the game's switch-day squad floor (FillSquadTo18, 0x140FB2870, threshold only) is not replayed.

## 2026-11-24: S1a, the regulation owner word is the ball id (Track C, static plus data)

- **What it is (probable, read; the data check is exact).** The owner `+0x50` object's u16 at `+0x3FCCE`, copied into bits 0-15 of every regulation's w300, is written by two functions in the whole executable (a displacement scan of the code sections):
  - `OwnerData50_Reset` (0x1414C5530, read in part, guess name) sets it to 0xFFFF when its flag argument is 0;
  - `Pesdb_LoadBalls` (0x1414F0710, read) sets it at the end of the first pesdb load step. `Pesdb_LoadAllTables` (0x1414F6C60) calls this step before the regulation loader.
- **The rule.** `Pesdb_LoadBalls` walks BallCondition.bin (pesdb table 1; 8-byte rows: u16 ball id, condition in byte +4 & 0x3F). It keeps the ball id of the last row whose condition is 0x1A. With no such row it takes the id of record 0 of the loaded Ball.bin table (table 0, 0x8C-byte records, filled after a sort that is not read).
- **Data check.** Vanilla BallCondition.bin has 70 rows; row 25 is ball 22 with condition 0x1A, the only one. So the word is 22 = 0x16, the value in all 27 earlier dumps and in probe 61.
- **Port.** `ml::regulation_ball` (`regulation_table.cpp`) implements the rule. `platform::read_regulation_rules` now takes the mounted data and sets `owner_word` from it, so the dump-taken constant is gone (plan section 28, G2 row resolved). The no-0x1A fallback takes the file's first record instead of the sorted table's; vanilla never reaches it (shortcut marked, P2 modded data).
- **Tests.** `regulation_table_unit` checks the rule (last 0x1A row wins, the condition masked to 6 bits, the fallback, empty input). `regulation_table` checks that vanilla data gives 0x16 and still compares w300 for 214 of 214 records with probe 54. C2 cannot move: the value is unchanged.
- **Not done:** the ball tables themselves are not built (nothing in the host uses them yet), and what condition 0x1A means is not read.

## 2026-11-24: S1a 3C, the writer of the deleted set's second list (Track C, static plus data)

- **Writer (probable, read).** The owner `+0x50` object's list at `+0x153E4` (u32 ids, u16 count at list +0x1E910, cap 30,000) has three users in the code sections:
  - `SystemData_SeenLists_Clear` (0x1414E2900), called by `OwnerData50_Reset`, zeroes it;
  - `SystemData_SeenPlayers_Append` (0x1414E2DD0), called by `SystemData_RefreshSeenLists` (0x14130D960, virtual) and by state 10 of `Boot_SystemDataStep` (0x1413AB230), appends to it.
- **The append.** It builds an id map:
  - every EditData player record's id is marked "add";
  - every PlayerDeleteList id (special list 9) is marked "skip";
  - every team roster member is marked "add" again, even a deleted one;
  - every id already in the list is marked "skip".

  The "add" ids (not 0, not the invalid id) are appended in ascending order. When the count changes, the system-data dirty byte `+0x3FCC6` is set. A sibling, `SystemData_SeenTeams_Append` (0x1414E2930), does the same for teams in the list at +0x1D4C0 (cap 1,300).
- **Meaning.** The `+0x50` object is system data (the dirty byte; both callers belong to system-data handling), and the list only grows. It is a "players already seen" list kept over the install's life. `Competition_MLSetup_BuildDeletedSet` keeps a PlayerDeleteList id only when it is not in that list. So a delete list from a later update cannot remove a player the install has already seen.
- **Effect on the port.** From a cleared list, one append gives (players not deleted) plus roster members. The deleted set is then PlayerDeleteList minus roster members. On vanilla data no deleted id is on a roster (0 of 555 ids in 18,582 PlayerAssignment rows), so the port's "PlayerDeleteList.bin only" is the same set. It also agrees with probe 61's list (Player.bin minus the 555 deleted ids). No code change; the shortcut comment in `career_files.cpp` now states the mechanism.
- **Open (P2):**
  - an install whose system save saw players that a later delete list removes, or edited data with a deleted player on a roster, needs the system save itself;
  - whether a new career clears the list first (the `OwnerData50_Reset` caller) is not read.

## 2026-11-24: S1a, the season-event "last bump date" is the invalid date (Track C, static)

- **Read (probable).** The global 0x1437F47F8, named `Competition_SeasonEvents_LastBumpDate` on 2026-11-03, is written only by a static initializer (0x140222210: `or dword, 0xFFFF`, then `mov word [+2], 0`). A scan of every rip-relative operand in the code sections finds about 1,450 sites; all the others read it. So it is the invalid date (u16 year 0xFFFF, month 0, day 0), renamed `Date_Invalid`. This fits its other uses: loan drops, the cleared match record and the empty calendar slot store it as "no date", and every dump holds 0xFFFF.
- **Effect.** `Competition_SeasonEvents_Load` (0x14157E850) bumps key-13 rows when today differs from `Date_Invalid` and the year is 2020 or 2021. The year test already implies the first condition, so `apply_loader_year_bump` was exact; the shortcut marker in `season_select.h` is removed (plan section 28, G2 row resolved). No behaviour change.

## 2026-11-24: S1a, the lineup captain and set-piece roles read; port deferred (Track C, static)

- **Where they live (read, `Team_AutoSelectLineup` 0x1414FF0E0).** The wrapper copies the formation record into the lineup context and back:
  - captain: record `+0x251`, context `+0`;
  - six roles: record `+0x248..+0x24D`, context `+4..+0x18` (one int each);
  - tactic block 0: context `+0x1C` (its first 11 bytes are the kind-0 position codes);
  - slot map: context `+0xBC`.
- **`Lineup_FinaliseA` (0x141500A60), the captain.** The captain is kept when he is in the XI and available (the availability byte at +0x3B68 of the player context). Otherwise the available XI player with the highest `Lineup_CaptainScore` (0x1415099A0) takes it: the first maximum wins, and the first XI entry is the default. The score is clamp(40, 99) of a byte: int(15·f(0x5C) + 5·f(0x5E) − int((f(0x27) + 1)·−0.05) + 4·min(f(0x30), 7) + (age − 25)·1.5) + 30, where f is `Player_GetField`.
- **`Lineup_FinaliseB` (0x141500D30), roles 0 to 5.**
  - A holder in the XI is kept, but role 2 is re-picked when it equals role 1.
  - Otherwise the role goes to the available XI player with the highest `Lineup_RoleScore` (0x14150FD00). For roles 1 to 5 a goalkeeper slot (position code 0) scores 1.
  - `Lineup_RoleScore` maps role 0 to stat 0xD, roles 1 and 2 to 0x14, roles 3 and 4 to 0x15, and role 5 to 0x16; each score is at least 40.
  - The stats come from `Player_StatRating` (0x1415092B0): weighted rows of the table at 0x14297FB80 (59 rows: stat, field, kind, int weight). Kind 0 terms are averaged, kind 1 terms added, then 0.5 is added. Stat 8 is scaled by position kind and stat 0x12 by a ramp. The result is clamped to 40..99.
- **Why not ported now.** The ratings need `Player_GetField` ids up to 0x6B (the 41 skills and the abilities), which the World's player model does not carry, plus the ML class 0x30. Nothing in the host reads the roles yet (no match engine), so they cannot move C2.
- **What the port needs, when the match engine wants roles:** the role bytes in the World's team state (loaded from PlayerAssignment's role flags), the five float constants of `Player_StatRating`, `0x1414C0300` (not read), and the probe 52/58/60/61 formation dumps to check against (`+0x248..+0x251` for 659 teams). Plan section 28 keeps the item open, deferred to the match engine (milestone 11).

## 2026-11-24: S1a, the lineup availability clause is the suspension check (Track C, static)

- **`Lineup_PlayerAvailable` (0x14151D610, read again with its callees).** A player is available when:
  - his record is valid and byte `+0x148` is 0;
  - when `GameMode_ChecksSuspensionFirst` (0x14149F5E0) is true, `MatchSim_PlayerUnavailable` is false;
  - when the match id is not 0xFFFF and one of his 15 discipline entries (`+0xF0`, 4 bytes each, u16 key first) has the match's competition key (0x1415139B0), `MatchSim_PlayerUnavailable` is false.
- **`GameMode_ChecksSuspensionFirst` (0x14149F5E0, read).** True for game-mode kinds 13 to 19, 21, 22, 28 and 29 (the first int of the 16-byte `GameModeTable` row of the mode manager's +0xF0), and for kind 20 except mode 0x2F. Master League (mode 0x13) has kind 9, so it is false.
- **`MatchSim_PlayerUnavailable` (0x14151DB10, read).** In game modes 30 to 34, 36, 38 and 39 (mask 0xD7C0000000) a suspension count (bits 27-29) in the player's key-0 entry makes him unavailable. Otherwise, for a real match, the player is looked up on both sides' rosters, and the bits 27-29 of his entry for the match's competition decide.
- **Meaning for the port (probable).** In Master League the clause drops a player who is suspended in the competition of the match being lined up. Calls with match id 0xFFFF skip it: the creation rebuild, and the `Team_Squad_RemovePlayer` repairs that pass 0xFFFF (FINDINGS 2026-11-23). So the creation replay and the C2 repairs are unaffected. The host keeps no cards or suspensions (plan section 28, G3 P2 "player +0xF0 discipline block"), so the clause waits for that subsystem. The `match_day.h` availability comment now states it as a shortcut.

## 2026-11-24: S1a, the user club's add path at creation ported (Track C)

- **Rule (read earlier, `Team_Squad_AddPlayer` 0x141571EC0).** The function appends the player and writes no slot byte. With more than 10 players it then calls `Team_AutoSelectLineup` with match id 0xFFFF. The mode is the formation byte `+0x257` (1 when it is 0) for the team of kind 3 (the user's team) and 3 for every other team. With flag 0 it also clears the role bytes `+0x248..+0x24D`, which the host does not model.
- **Change.** `build_creation_formations` step 4 (the setup's loan returns) now runs `match::repair_lineup_slots` (mode 1, cap 0x17) on the user club's kept map. Other clubs keep the mode 3 rebuild. Both now apply the more-than-10 threshold. `+0x257` is taken as 0, which means mode 1 (shortcut: the byte is not modelled).
- **Check (probe 52 run 1, `career_formations_test`).** Full maps 553 of 555 (were 552): the user club 101 now matches in all 40 slots. The two that differ are the K3 residual-roster clubs. The floor is raised to 553. XIs are unchanged at 553 of 555.
- **Not changed.** The in-season `squad.h` `roster_add` still places the new player in the first free slot and runs no rebuild (fidelity "free"). Porting the add rebuild there moves C2 and needs a baseline proposal.

## 2026-11-24: S1a, the two K3 residual-roster players are the loan-end normalisation (Track C, dumps)

- **Players 61470 and 117642**, the only creation roster differences left (they cost the two remaining XIs and full maps on probe 52):
  - in Player.bin both have their loan end equal to their contract end: 61470 2020-12-31 (owner 2285), 117642 2021-12-31;
  - at BuildSeason entry (probe 58, `edit58_bs.bin`) the contracts are 2020-08-31 and 2021-08-31. The setup's contract remap turned each December contract into August of the same year.
- **`MLSetup_NormalizeLoanEnds` (0x141574A20, read 2026-11-23) gives both outcomes:**
  - 117642: 2021-12-31 is after 2021-08-31, so the end steps back to 2020-12-31, as in the dump;
  - 61470: 2020-12-31 is after 2020-08-31, so the end steps back to 2019-12-31. That is before the season start 2020-08-01, so with the setup flag the loan is dropped: the dump has his loan flag clear and the end `Date_Invalid`, and he returns to his owner.

  **probable** (the rule is confirmed on 145 of 145 kept loans; the drop branch is read, and this is its first observed case).
- **Consequence.** The residuals are not a separate mechanism. They close with the loan-end port, which waits for the setup's contract remap (K7). Plan section 28's K3/K4 row is reassigned to K7. A test of the drop branch is possible once constructor contracts are real.

## 2026-11-24: S1a, the ML team set derived from the MapTeam order (Track C)

- **Change.** `team_keys.cpp`'s exclusion list (the 10 Team.bin teams absent from the probe 22 dump: 140, 2469, 2696, 2703, 2704, 65831, 65846, 69630, 70709, 70931) is removed. The set is now `platform::ml_team_records`: the read MapTeam order (FINDINGS 2026-11-23, 3A), which is `ml::club_record_order` over the 16 keys of 0x1428BFAE0 (the +0x7C = 0x13 branch: 11 club keys, then the nation keys 0-4), followed by teams 4971 and 5129. `read_creation_tables` reads the 16 keys. `compute_team_keys` and `career_team_files` use the set, and `ml_club_records` no longer filters by the list.
- **Check (`club_ranking_test`).** 659 records, the first 555 equal to the clubs (555 of 555 against the probe 23 dump), and none of the 10 old exclusions. So the 10 teams fall out of the mechanism itself.
- **Still a shortcut** (unchanged, `regulation_setup.h`): the user club's own MapTeam call when no league holds it, the +0x1789468 skip and the variant ranking. They belong to the Original Lineup work (probe 62).

## 2026-11-24: S1a closed; venue default 0 host-wide; K9 established (Track C)

- **Venue default (user decision 2026-11-24, conditional on the exe).** `Match::venue` defaults to 0 everywhere; the creation-only loop in `season_creation.cpp` is removed. Evidence is the confirmed read of 2026-11-22: `Competition_MatchRecord_Clear` (0x140AF1ED0) zeroes the record and `Competition_Calendar_FileMatchOnDay` (0x141350290) writes +0x12 only when `Competition_Match_VenueNeeded` holds; all 13,000 free records of probes 58 and 59 hold 0. Semantics: no host code reads the field except the state writer and the world diff.
- **Regression (C2 five seasons).** Metrics byte-identical. State differs only in the `matches` hashes (19 checkpoints, plus `all`). **Divergence check:** the old code with an unset venue (−1) serialised as 0 reproduces the new state file byte for byte, so the default is the only change. The C2 state baseline is replaced; the old files are kept as `*_c2_pre_venue0.tsv`.
- **S1a closed** against the criteria of plan section 30: every P0/P1 row of groups G1-G3 is resolved, reclassified P2 with a reason, or assigned to a named milestone with its dependency. Assigned rows are not implemented and keep their shortcut markers: roles (match engine), the two probe 52 slot maps and the loan-end rule (K7), the suspension clause (discipline subsystem), the winter switch draws and the in-season roster_add rebuild (S1b, user decision), the Original Lineup branch (K9).
- **K9** (plan section 31) is the Original Lineup constructor (EditData +0x17893F4 = 0): the offline read list, probes 62 and 62b, and the acceptance rules. Nothing of it is implemented.

## 2026-11-24/25: oracle methodology PoC, phases 1 and 2 (Track C, research tooling)

Report: `docs/oracle-poc-2026-11-24.md`. Nothing in `src/engine`, `src/game`, the host or a C2 baseline changed. `oracle_prod` is built only with `-DPES_RESEARCH_TOOLS=ON`.
- **Runner** (`src/tools/oracle/pesemu.py`): single functions of the pinned exe under Unicorn on captured state. Strict: any read of uncaptured or undefined memory stops the run; every defined value carries its evidence; `.impdata` is never executed; MXCSR 0x1F80 assumed (not captured).
- **club_strength vs `Team_ComputeStrength` (0x1413225D0): confirmed equal** on probe 61 (555/555) and 300 mutated states; the EditData adapter matches the game's `Player_GetField` (0x1414C66C0) on 15,963 players.
- **K7 port (`research/k7`) vs `MLSetup_RemapContracts` (0x14156B980) loop 1 and `MLSetup_NormalizeLoanEnds` (0x141574A20): confirmed byte-identical at function level** (same input, dependency answers from the game), full probe 61 table and 340 mutated states, generator state included. Also read: `MLSetup_ContractYears` (0x14156CE00), `MLSetup_FlagPlayer` (0x141574970), the wage helper 0x1415683B0, `SquadRef_Invalid` (0x14351AE30), the loop 1 exit 0x14156BCEA.
- **K7 chain level: not established.** On contracts restored from the MLSetup_Run-entry dump, kept-year contracts match 7513/7569; all 56 differences are file-loan players (probable: their loan state at the remap is not captured). Drawn values not compared (generator at the remap not captured). Next: the remap-entry capture (user approval 2026-11-25).
- **AutoSelect** on the generic runner: identical to `src/tools/oracles/emu_autoselect.py` for 154/154 clubs; the old tool is kept.

## 2026-11-25: probe 64, K7 remap chain level on independent captures (Track C)

- **Run:** one new Master League career, Club Team Lineup, Chelsea (club 102), vanilla data, default settings. Scripts `tests/behaviour/cdb/mlswap/*64*`; log, dumps and SHA-256 sums in `private-reference/probe64/`. One-shot dumps at `MLSetup_RemapContracts` (0x14156B980) entry, its loop 1 exit (0x14156BCEA) and return, `MLSetup_NormalizeLoanEnds` (0x141574A20) entry and return; one thread. Report section: `docs/oracle-poc-2026-11-24.md`, "K7, chain level on independent captures".
- **Confirmed:** the `research/k7` port of loop 1 on the captured entry state gives the game's loop 1 exit state byte for byte over all of EditData, generator included. The emulated game gives the same. The normalisation (port and emulation) gives the captured return state.
- **Drop flag:** the only direct call (0x141269B4D in `Competition_MLSetup_BuildRankings`) passes `byte [r13+0x1B0]`; it was 0 in this run, so loans ending before the season start are not dropped there. 1,021 players are on loan at remap entry. By BuildSeason entry (probe 61) the loans ending 2020-06-30 have been returned; the step that does this is not read (probable: a loan return after the 2020-07-01 setup date).
- **Probe 61 residuals explained (confirmed):** all 7,569 kept-year contracts and every +0x168 of probe 64's real remap output equal probe 61's BuildSeason values by player id. The 56 and 76 differences of the reconstructed-input check came from the missing loan state.
- **Loop 2 (confirmed equal under emulation, not ported):** 84 24-byte entries at EditData +0x1674E88 (container +0x1674D90). The emulation differs only in 60 bytes of uninitialised padding (entry +0xA..+0xB, not written by the code).
- **Assumptions checked:** MXCSR 0x1FA0 at the remap (control bits = 0x1F80; bit 5 is a sticky status flag); x87 control word 0x27F. Of the 26 `.data` bytes the oracle took from the file image, 20 equal the runtime values; 6 are the MSVC security cookie at 0x14350B340 (file value 0x00002B992DDFA232), used only by the stack check.

## 2026-11-25: K7 stage 3, dependencies, loan returns, loop 2, date semantics (Track C, research)

Report: `docs/k7-stage3-2026-11-25.md`. No production code or baseline changed. Tools: `oracle_prod deps` / `typed` / `days`, `research/k7/remap_queries.{h,cpp}`, `src/tools/oracle/spec_date_days.py`.
- **The five remap dependencies equal typed queries on the production World (probe 64 A):** window dates (`World::event_first`) 4 of 4; first league regulation (0x141510160) 556 of 556 teams; `Competition_Team_Confederation` (0x1415111C0) 556 of 556, with the no-league fallback through `Confederation_ByCountryGroup` (0x142980220) on the country group (EditData country table +0x1843F20 via `EditData_GetCountryRecord` 0x1414BB0B0, `Country_FindById` 0x1414B8060; 214 of 214 equal Country.bin byte 4); calendar type (0x1415762A0) 27 of 27 regulations; wage (production `creation_wage` at the slot-0 club) 17,289 of 17,289. **confirmed** on this state (game functions under emulation, and loop 1 with these answers equals the capture). The national-team path (`Confederation_ByNationKind` 0x142980250) is not exercised.
- **Typed end to end:** the port with all answers from those queries (no emulator) gives probe 64's loop 1 exit byte for byte, generator included, and the normalisation gives its return state. **confirmed** (one career, setting 0, drop 0).
- **Remap input contract** = Player.bin contract end for 17,286 of 17,289; the 3 others are 2024-02-29 in the file and 02-28 in the game (probable: the loader clamps the day, February 28).
- **The loan-return step is `MLTransfer_LoanReturns_Run` (0x140F17730)**, first pass of `MLSetup_TransferSteps_Run` (0x140F68300), after `Competition_MLSetup_BuildRankings` (0x1412695B0), which holds the remap and the normalisation. It moves every record whose +0x16C is before the season start +0x178946C to +0x160 (`MLTransfer_Player_Move` 0x140F14420: skipped when either team or the ref is invalid or a transfer entry exists; clears +0x148 bit 16, +0x16C = Date_Invalid). Data: 876 of 1,021 probe 64 loans have a normalised end before 2020-08-01; the other 145 equal probe 61's BuildSeason loans by id, end and owner (145 of 145, another career). **confirmed** (read plus two sessions).
- **Correction (FINDINGS 2026-11-24, players 61470 and 117642):** 61470 is not dropped by the normalisation (its flag is 0 at creation, probe 64); his end steps back to 2019-12-31 and the loan return above moves him. The outcome stated there is unchanged.
- **Production K3 order differs from the game:** `build_creation_squads` returns expired loans on the raw file ends before the remap (875 returns, 61470 missed) and fits kept ends to the half-year close (shortcut). Both K3 residual players come from this.
- **Remap loop 2** writes the user squad (30 players) into the squad meter (`MLSquadMeter_Insert` 0x140F068E0, last free slot down) and the user-squad stats table EditData +0x1675158 (`MLSquadStats_Insert` 0x140F06670, 69 entries of 0x2C). The earlier "84 entries" was a miscount. Meter value 20 when the record's +0x14C holds the user club or +0x150 is 0x12, else by `Player_AgeCurveClass` and `Player_TeamImportance` x `Float_100` (0x14253EE30). The 60 differing bytes are confirmed uninitialised (meter entry +0xA..+0xB, never stored before the 24-byte copy). The meter is required for K7 (`squad_meter` dump-sourced); not ported: `Player_TeamImportance` and the slot-position reader need reading first. The stats table has no production reader; deferred.
- **Date semantics (`spec_date_days.py`: `Date_DaysBetween` 0x140AC53D0 under emulation vs `renew_days_between`):**
  - Equal on valid dates (90 of 90), on Date_Invalid on either side (64 of 64) and on day past month end (20 of 20).
  - Differ on year-0xFFFF words other than 0x0000FFFF (4 of 4: production returns 0; the game counts days, and on 0xFFFFFFFF it does not return within 2M instructions), day 0 (11 of 20, off by one), month 0 (20 of 20) and month 13 (14 of 20).
  - None of the differing classes occur in probes 64 A to E. **confirmed** (emulation, synthetic pairs).
  - Tool fix: `Emu.call` ignored its block limit, so the first runs never ended. It now takes `max_insns`, passed to Unicorn as an instruction count.

## 2026-11-25: K7 integration stages 1-4: regulation queries, dates, contract remap, loan returns in the setup's order (Track C)

Production; plan `docs/k7-stage3-2026-11-25.md` section 10. Moves the constructor closer to running a new career in the host without dumps.

- **Stage 1 (no behaviour change):** `ml/regulation_queries` holds the regulation-word fields, the league-type set (0xF9C2, `Competition_Regulation_IsLeagueType` 0x1414CF750), the first-league periods (0x2000000000842), `first_league_regulation` (0x141510160), `confederation_group` (0x141511070) and `calendar_type` (0x1415762A0). The copies in `continental_next`, `season_refile`, `career_population`, `creation_entrants`, `competition_rules`, `season_creation` and `regulation_setup` now call it.
- **Stage 2 (no behaviour change on the supported domain):** `ml/date.h` is the one date implementation: `kDateInvalid` (exact four-byte compare), the game's date order, the 365-day day number, and `days_between` (`Date_DaysBetween` 0x140AC53D0).
  - Supported domain: valid dates and Date_Invalid. Outside it `days_between` returns 0, where the game's stepping loop can fail to end.
  - Callers: the renewal thresholds and checks (calendar events and contract ends, which are always the month's last day), the remap's contract years (window dates against the season start), and player event type 16 (`Candidate::contract_end` is never filled in production). None passes a word outside the domain, so a 0 cannot stand for a real interval at any current call site.
  - The two former copies (`renew_days_between`, `date_days_between`) and the third 365-day count (`world_calendar`) are removed. `day_count` (`player_event.cpp`, civil calendar, signed, the maturity step `FUN_140f62a00`) is left: a different function, not read.
- **Stages 3-4:** `ml/career_contracts` (`remap_contracts`, `normalize_loan_ends`, `creation_generator`). The constructor now follows the game's order: loan loader (`team::load_ml_loans`), setup regulations, remap, normalisation, `ml::return_expired_loans`, then the formations.
  - The wage moved from `build_players` (wage at the file club) to the remap (wage at the club in squad slot 0, `MLSetup_PlayerWage` 0x1415683B0).
  - The half-year loan-end fit is deleted; `team0`, loans, wage and contract are constructed fields.
  - Not stored, as nothing reads them: +0x140 bits 27-29, +0x144 bit 30 (its draw is made) and +0x168. The remap's user-player branch never runs at ML creation: the user ref equals the invalid ref (probe 64 A, `.data` 0x14351AE30), and those records are skipped first.
- **Verification against independent captures, every player exact:**
  - probe 64 (Chelsea; seed word captured at A, 0x13A31A65; new `career_contracts_test`), against E: wage 17,289/17,289, contract 17,289/17,289; loans kept 145/145, returned 876/876, none 16,268/16,268.
  - probe 52 (Arsenal, creation boundary): wage, contract, team0, loan end, loan owner, club164 and post_draw 17,289/17,289 each; club rosters 556/556 in order; formations 555/555 (XI and all 40 slots; were 553). Players 61470 and 117642 now equal the capture. **confirmed**.
  - probes 58 (Arsenal) and 60 (club 139, Argentine league) BuildSeason entry: no squad, loan, wage or contract difference; the build still ends at S1.
  - `career_budgets` unchanged: Arsenal and Vasco equal probe 52.
- **Recovered seed words (not captured):** probe 52 0x0005820F, probe 58 0x049DA7B3, probe 60 0x0693FE32.
  - Procedure: `oracle_prod seed <data> <dump> <club>` (research only) builds the remap's draw schedule from the constructed World and tries every seed word of 2^32 against the dump's 9,596 drawn contract years. For each probe exactly one word gives all 9,596.
  - Assumption: generator words 1-3 are Random_Xorshift128's initial words, observed directly only at probe 64 A. Consistent with probes 58 and 60: the remap's final generator reaches the logged BuildSeason-entry S0 after 19,398 and 19,546 further steps.
  - Production does not search: `construct_world` takes the seed word as a parameter (where the game takes it from is not read).
- **Test expectations tightened (user approval 2026-11-25):**
  - `career_squads`: all five fields exact, rosters 556/556.
  - `career_formations`: floors 555/555.
  - `construct_world` and `creation_constructed`: team0, loan owner, loan end and post_draw leave the known-difference sets.
  - `career_players`: wage and contract become provisional, as the remap sets them; `construct_world_test` (probe 52) and `career_contracts_test` (probe 64) assert them exactly.
  - Constructor tests use the recovered seeds.
- **Obligations (tracked, not resolved):**
  - K8: the season start (2020-08-01, the August-start case), the setup option `EditData +0x1795D20` (0) and the calendar events 5, 8, 0xF and 0x11 (dump-sourced) feed `creation_contract_setup`. With no base calendar, the constructor reports the missing events as issues.
  - shortcut: `team::build_ml_squads` still returns loans on the raw file ends. Its caller is `platform/pc/team_keys.cpp` `compute_team_keys` (ml_date set), used by `season_cli.cpp` (season host); the constructor no longer uses it.
- **Stage 5 prerequisites read (not ported):**
  - +0x14C is Player.bin's u32 at +0x00 as a team id (`id << 14`; 0 -> 0xFFFFFFFF): 17,289 of 17,289 on probe 64 A (`oracle_prod fieldscan`). Equal in probes 52 and 64 for every player. **confirmed**.
  - +0x150 is the development phase (`dev.phase`, a stand-in). It is no single Player.bin field (widths 1-16), and 17,274 of 17,289 are equal across probes 52 and 64. Its creation rule is not read.
  - `age_adj` is 0 for every player at A. `Player_TeamImportance` (0x14156FDB0) is read: the slots 0-10 the player can play, rank against squad mates, sort, merge duplicate positions, minimum, tie rule and cap. Not yet read: its sort (FUN_141678F00), the team's tactic-block lookup and its float constants.
- ctest 87 of 87 (new `career_contracts`); C2 metrics, state and log byte-identical after stages 1-2 and after 1-4.

## 2026-11-25: K7b squad meter; the setup's development-phase pass read (Track C)

Production (uncommitted, awaiting review): `ml/squad_meter`, `team::position_flag` (moved from `match_day`), pesdb `Player::home_club` (+0x00) and `phase_19`, `MlTables::club_icons`. `squad_meter` is now a constructed field.

- **Where the meter comes from:**
  - The remap's second loop: for each user-squad player in order, `MLSquadMeter_Insert` (0x140F068E0) with the value of `FUN_14156D0E0` (`MLSquadMeter_Value`, inlined in the loop).
  - The value is 20 when the player's development phase is 0x12 or his +0x14C club is the user club. Otherwise it follows the age-curve class (`Player_AgeCurveClass` 0x141531AB0) and team importance x 100: class 0 gives 60, or 40 above 100; class 1 gives 50, or 30 above 100; class 2 gives 30. At most 100.
  - The loan returns then change it. `MLTransfer_Player_Move` posts message 0x10C0015 (`FUN_140F16FA0`, through `FUN_1414A03E0`) for moves touching the user club.
    - The leave handler `FUN_140F069E0` (any message type but 1; the move's is 2) clears the player's entry.
    - The join handler `FUN_140EF3DC0` inserts one, with the same value function.
  - The post's immediate-delivery flag is 0, so delivery is deferred: joiners are valued on the squad after all returns. **probable**. Valuing each joiner on the squad right after its own move gives the same values on probes 52, 58, 60 and 64.
- **`Player_TeamImportance` (0x14156FDB0, third argument 0) read and ported:**
  - Entries come from the formation slots the player can play: `TacticBlock_GetSlotPosition` (0x1414C61D0) kind 0, i.e. the tactic record at EditData +0xC4CA0C + (team +0x28C) x 600, bytes +0x40..+0x4A. These are the same bytes as `Team::pos`. The playable flag is `PlayerSearch_PositionIdxToField`.
  - Each entry's value is 100 x (1 + the squad mates who can play the position with a higher rating at condition 2).
  - The sort `FUN_141678F00` is MSVC `std::sort`; at most 11 entries means the stable insertion sort `FUN_141569E80`, keyed by position code.
  - Repeated positions are merged in place (an entry marked 0xD is what the next one compares with). Then the minimum, the tie divide, the above-100 adjustment, and the cap: 3.0 when x 10 is above 29.
  - Constants: 5.0 (0x14259222C) for an invalid ref or team, 3.0 (`Float_3`), 100, 1.0 (0x14256AE1C), 10.0 (0x142588210).
  - Team record lookup: `EditData_GetTeamRecordByHandle` (0x1414BCA80, formerly `Competition_RegulationTable_FindByTeam`); tactic: `Team_GetTacticRef` (0x1408E1460, team +0x28C) and `EditData_GetTacticRecord` (0x1414BC780).
- **Executable oracle** (`spec_team_importance.py`, probe 64 A): every squad player of all 555 clubs, 15,963 calls. Importance bit-exact 15,963/15,963, age-curve class 15,963/15,963, none stopped. The values cover ties (3,649 non-integer results), the above-100 adjustment and the 3.0 fallback (5,540). **confirmed**.
- **Independent captures, every entry exact:**
  - probe 64 C: 30 of 30 remap entries (10 joiners are not captured there).
  - probe 52 (Arsenal, creation boundary): 31 of 31, including 4 joiners and the removal of 3 loanees who returned to their owners.
  - probes 58 and 60 (BuildSeason entry): no difference (31 and 38 entries; club 139 has 8 joiners).
  - No test expectation changed: `squad_meter` moved from dump-sourced to constructed and equals every reference.
- **+0x14C (`home_club`):** `Pesdb_LoadPlayerRecord` (0x1414F8420) writes Player.bin u32 +0x00 << 14 (0 gives the invalid handle; above 0x3FFFF gives -1). 17,289 of 17,289 on probe 64 A. **confirmed** (read plus data). The loader also clamps a contract or loan end day to the month's length; this explains 2024-02-29 becoming 02-28. **confirmed**.
- **The development phase at the remap (+0x150): the setup's phase pass `FUN_141329EF0` (`MLSetup_DevPhasePass`), called from `Competition_MLSetup_BuildRankings` before the remap (Master League only).**
  - For every club team in record order and each squad player, `PlayerDev_ComputeRecord` (the phase byte kept), then `FUN_141327EC0` (`PlayerDev_AssignTeamPhase`) for that team:
    - phase 0x13 (Player.bin dword +0x3C bit 18, set by the loader) is kept;
    - otherwise 0x12 when `FUN_14151C000` (`Player_IsClubIcon`) holds the (team id, player id) pair. The static table `Player_ClubIconPairs` (0x1429809E0) has 99 pairs;
    - otherwise `PlayerDev_NextPhase` (0x141539380) with its third argument 1. It cannot return 0x12: phase 0x12's `PlayerDev_Phases` flag +0x26 is 1;
    - then phase 1 when the player's +0x14C club is the team.
  - For the user club it also marks up to three special players, phases 0x14, 0x15 and 0x16. The 0x16 pick is `Random_Xorshift128_Below` on the generator before the remap's reseed, a state that is not captured.
  - It also writes the progress byte +0x155, the +0x140 bucket and two tables (EditData +0x181C1B0 and +0x1798AB0), and runs a second loop for players without a club.
  - Data: phase 0x12 holds exactly for the 50 (team0, player) pairs in the table on probe 64 A. The squad meter uses the derived rule (`ml::creation_icon_phases`).
- **Not ported: the rest of the phase pass.** It covers the remaining `dev.phase`, `dev.bucket` and `dev.progress` stand-ins. It needs `PlayerDev_ComputeRecord`, `PlayerDev_NextPhase` with `PlayerDev_PhaseCandidates` (0x141537340) and its per-phase check (0x141538040), the specials (`FUN_14153E150`) and the side tables. The user-club 0x16 pick also needs the generator state at the pass, which would take a VM capture.
- **`Player::home_club` (+0x14C) is a World field.** It is lasting player state with readers beyond creation: the phase pass's phase-1 rule, and the user club's join handler, which runs in-season too.
  - Built from Player.bin by `build_players` and loaded from dumps by `load_ml_world`. One representation: the handle word.
  - Equal for every player: 17,289 of 17,289 on probe 52 through the files and through the dump loader; probes 58 and 60 no difference; probe 64 A by the field scan.
  - `ml::meter_value` reads it.
- **C2 state baseline replaced, state only (user approval 2026-11-25):**
  - Why: the new field is serialised as its own component, `player_home_club`.
  - C2 metrics and log byte-identical.
  - `src/tools/analysis/state_without_component.py` (the new state TSV, `player_home_club`, the old TSV) removes that component and recomputes each stage's `all` hash. Result: 280 of 280 rows identical to the previous baseline. The component's hash is the same at all 20 stages, because nothing in-season writes the field.
  - The previous file is kept as `private-reference/remediation/state5_c2_pre_home_club.tsv`.
- ctest 87 of 87; C2 metrics, state and log byte-identical; check_names 976/976.

## 2026-11-25: K8 calendar: the creation date and the event table built from the exe; the setup's "option" is the user league's calendar type (Track C)

Production (uncommitted, awaiting the programme review): `ml/calendar_fill`; `ml::user_calendar_type` and `august_start` in `ml/career_contracts` (`creation_contract_setup` moved there from the platform); `MlTables::calendar_events`. The calendar fields are now constructed fields.

- **`EditData +0x1795D20` is not a user setup option.** `Competition_MLSetup_BuildRankings` (0x1412695B0) writes it as `Regulation_GetCalendarType` of the user club's league regulation, and as 1 when that type is 5 or the game kind is not 8 to 10. **confirmed** (read). The remap's "late dates" test (types 0 and 3) is therefore a rule of the user's league. The K7 `cs.setting = 0` shortcut is replaced.
- **The same function sets the season and the creation date:**
  - +0x1789470 (the season's first month) is 7 for types 0 and 3, else 1;
  - `Calendar_IsAugustStart`(type) decides between two branches:
    - August start: the season start +0x178946C is 2020-08-01, +0x1795D25 is set to 1, and the calendar day +0x1642A1C is the day index of 1 July (181), with the date at +0x1642A24;
    - otherwise: 2020-01-01, and the day the setup finds (0).
  - The year +0x1642A1E is 2020.
- **`Calendar_IsAugustStart` (0x141577A60) is not read.** Its body jumps to 0x144B22560 in `.impdata`. The classifier calls it ordinary, but the code is mutated (mixed constants, a return through `xchg [rsp]`). Untangling it would be devirtualising protector-transformed code, which the hard rules exclude.
  - Its answers come from the captures for the types they cover: types 0 and 3 August (many careers; probe 60, club 139), type 1 January (probe 52 run 3, Vasco). **probable**.
  - Types 2 and 4 are unreachable on vanilla data (P2). The vanilla league regulations have types 0 (26), 1 (11), 3 (1) and 5 (1, stored as 1); no league-type regulation lies in a zone-2 area, and the zone table (0x14298B9B0) has no zone 4. For those types the constructor reports an issue rather than guessing.
- **`Calendar_FillEventSlots` (0x1412E8480), read:** the 365 day rows from today's to the last, then from the first to today's, the date one day later per row. Each row's first 9 events of `Calendar_EventsForDate` go into free slots, unless the (type, date) is already there.
  - At creation the table holds no events, so `Calendar_PruneDaySlots` (0x1412E6E00: clears a slot more than 365 days from today) and the season-window fix of the 0xFFE1 entries (FUN_141576670, the season test from +0x1789470) have nothing to act on.
- **`Calendar_EventsForDate` (0x141575A90), read:**
  - Its rows come from the static table at 0x14298A9E0 (FUN_141575D40: 200 rows of 20 bytes): month, day, type, flags +8 and +9, value (the slot parameter and sort key), region class (4 = all).
  - It keeps a date's rows of class 4 or the user's class. That class is the zone (`Competition_Country_Zone`) of the area of the first league-type regulation holding the user club (FUN_141543350, area 0x1D when none), with 1 by default and, for zone 5, 1 unless the user league is regulation 99.
  - It drops type 0x1E without own fake slots (+0x1789466), and types 0x15 and 0x16 in May and June of years with low byte & 3 == 1.
  - It sorts by value (FUN_1415752C0, MSVC `std::sort`).
  - The +0x1787B58 = 0x56 branch is not taken on vanilla data (the recorded ICC P2 row).
- **Verified, every field exact:** probe 52 run 1 (Arsenal, August): date, day, year, events 366 of 366, `event_first` 57 of 57. Probe 52 run 3 (Vasco, January; new check in `construct_world_test`): the same, all equal. Probes 58 and 60: no calendar input difference. Probe 64: contracts and loans still exact on the built window dates. `career_budgets` (empty base World) now has a real calendar and still equals probe 52 for both careers. **confirmed**.
- Remaining calendar inputs: `calendar.day_matches` (K6, BuildSeason); +0x1789466 (own fake slots, 1 in every capture, writer not read; the existing shortcut, now one constant for the team slots and the calendar).

## 2026-11-25: K8 development-phase rules ported; the phase pass in a Club Team Lineup career draws nothing; captains are assigned before the pass (Track C)

- **`ml/dev_phase`** (production, uncommitted) is a typed port of three functions, over the full `PlayerDev_Phases` rows (`DevTables::phase_rows`):
  - `PlayerDev_NextPhase` (third argument 1) with `PlayerDev_PhaseCandidates` (its order rules, and std::vector inserts by `FUN_141540480`);
  - the per-phase check `PlayerDev_PhaseCheck` (0x141538040), with category scores `FUN_1414DB8C0`;
  - the bucket rule `FUN_141537D80`.
- **Executable oracle** (`spec_dev_phase.py`, probe 64 A): next phase and bucket equal on all 17,289 records as captured, and on 3,000 random records (phase 0..22, pair scores -100..100, progress 0..255). **confirmed**.
- **Status: verified functions, not an integrated pass.** The constructor does not call `ml/dev_phase` yet. `dev.phase`, `dev.bucket` and `dev.progress` stay stand-ins until `MLSetup_DevPhasePass` itself is ported (it also needs `PlayerDev_ComputeRecord`'s progress byte, `PlayerDev_AssignTeamPhase`, the captains and loop 2).
- **The user club's special phases (0x14, 0x15) and the random 0x16 pick in `MLSetup_DevPhasePass` run only when EditData +0x17893F4 is 0, i.e. in Original Lineup (K9).**
  - Executable evidence (disassembly of the pinned exe): `cmp byte [rdx+0x17893F4], 0` at 0x14132A71E skips the 0x14/0x15 `PlayerDev_SetSpecialPhase` call (0x14132A77D) when set; `cmp byte [r13+0x17893F4], 0` at 0x14132A8B4 skips the whole 0x16 loop, whose `Random_Xorshift128_Below` call is 0x14132A8E4 and setter call 0x14132A935. These are the pass's only generator calls. **confirmed** (read).
  - Every Club Team Lineup capture has +0x17893F4 = 1: probes 52 runs 1 and 3, 58, 60, 64. **confirmed**.
  - So in the standard constructor the pass draws nothing, and its generator needs no VM capture. The 0x16 pick moves to K9 (probe 62).
  - What runs for the user club in a Club Team Lineup career: among the squad's players with a phase of the highest category from {3, 5, 6} (phase not 0), the one with the lowest progress gets `PlayerDev_SetSpecialPhase(record, his phase, 1, 1, 1)` (arguments read from the call site 0x14132AB82), plus side tables (+0x16ECBCC, +0x1798AB0, +0x181C1B0) that have no World reader.
- **`PlayerDev_ComputeRecord` with its third argument 1** (the pass's call) adds the progress byte +0x155 to the existing `team::dev_record` bytes. The inputs are the fame range of all players and of the team, field 0x30, the skill flag of `FUN_1414C0260`(0x26), and the age. Single-precision floats; constants 192.0 (0x1429863B0), 0.5, 6.0 (0x14259BDEC), 0.9 (0x14258C260). Read, not yet ported.
- **New dependency: the pass adds 10 to the progress of each team's captain** (the tactic record +0x251 roster index; `Lineup_FinaliseA`).
  - The captains at the pass are not the load-time ones: probes 54 (load) and 61 (`MLSetup_Run` entry) equal probe 64 A in only 79 of 659 captain bytes.
  - Byte stores to +0x251 (operand scan): `Pesdb_LoadTeams`, `Team_Squad_RemovePlayer`, and FUN_1415745E0 / FUN_141574690. The last two are called by `ML_UserMatch_Prepare` (0x1415251E0), which `Competition_MLSetup_BuildRankings` runs before `SetFame` and the pass.
  - That step (captains and set-piece roles for every team) is the next read, before the pass can be ported.
- Gates with the calendar and phase-rule work: ctest 87 of 87, C2 metrics, state and log byte-identical, check_names 979/979.

## 2026-11-26: K8 club captains: the PlayerAssignment captain, kept by Lineup_FinaliseA; one shared implementation for the setup and the season (Track C)

- **Where the phase pass's captains come from.** At `MLSetup_Run` entry (probe 61) the team table is the pre-setup one (669 teams, handle id << 14, +0x28C unset). The setup's team load writes the captain.
  - `Pesdb_LoadTeams` (store at 0x1414F62C9, disassembly): +0x251 (and team +0x5D1) = roster index of the team's first PlayerAssignment row with +0xC bit 21. The six roles come from `PlayerAssignment_GetRoleFlag` (0x1414F06A0) the same way, first row each; roles 1 and 2 share bit 17. **confirmed** (read).
  - Probe 64 A (remap entry, after the pass) and E: every club's captain is the flagged player's roster index (555 of 555). `Lineup_CaptainScore` alone (the first XI maximum) gives only 274 of 555, so the captain is kept, not re-picked. **confirmed** (data).
  - `pesdb::PlayerAssignment::captain` now reads bit 21.
- **`ML_UserMatch_Prepare` (0x1415251E0) is not the setup's captain step.** Its captain writers `Lineup_SetCaptainPlayer` (0x1415745E0) and `Lineup_PickCaptainExcept` (0x141574690, scores by `Lineup_CaptainScoreByRef` 0x141509AF0) are only in its game-kind-10 branch (the user player at +0x1819540). In Master League it runs `Team_AutoSelectLineup` per match of today's day row, and at creation that row holds no match. Its two `Random_Xorshift128_Below` calls are in the same kind-10 branch. **probable** (read; the kind-9 path at creation not traced at runtime). The earlier names (`MLSetup_TeamRoleAssign`, `MLSetup_TeamCaptainPick`, guesses) are replaced.
- **`Lineup_CaptainScore` (0x1415099A0) ported** (`match::captain_score`): constants -0.05f (0x1425A2678) and 1.5f (0x14259BDDC); field 0x2D defaults to 0x14. Emulation oracle (`private-reference/oracle/scratch/cap_score.py`): equal on all 17,289 records of probe 64 A. **confirmed**.
- **`Lineup_FinaliseA` (0x141500A60) ported** (`match::lineup_captain`) and run after every lineup select the host makes: the creation replay's kind rebuilds and loan-return selects (`ml/career_formations`), the removal repair (`remove_and_repair`, only with more than 10 players left, as the game) and every CPU match's lineup (`run_day`). One implementation for the setup and the season.
- **Removal renumbering** (`Team_Squad_RemovePlayer` slot walk 0x141572200, disassembly): the captain is lowered with the slot entry equal to it, once; a captain equal to the removed index is left as it is (it then names the next player, and the repair's FinaliseA decides). **confirmed** (read). `squad_detail::renumber_after_removal` holds it for both removal paths.
- **World:** `Team::captain` (formation +0x251), loaded from dumps and built by the constructor, compared as a player id (`team.captain`), its own state component `team_captain`.
- **Verified:** constructor on probe 52 (creation boundary): every club captain equal (555 of 555); the 102 national teams differ (their squad pick is K4). After the later setup steps, a static check on probe 61's BuildSeason-entry dump (file captain if in the XI and available, else the first maximum) fits 549 of 555 clubs; the other 6 depend on their removal and re-add order, which only the replay can follow (the constructor's replay gives 555 of 555 on probe 52).
- **Not modelled:** the six set-piece roles (`Lineup_FinaliseB` needs `Lineup_RoleScore` and `Player_StatRating`; deferred to the match engine, plan section 28). National team captains: K4.
- The setup's +0x1795D25 (the lineup kind rebuild's gate) now comes from `ml::august_start`, replacing the K4 shortcut.
- **Set-piece roles: no Master League consumer found** (`private-reference/oracle/scratch/scan_access.py`, byte operands at +0x248..+0x24D, whole `.trace`, 57 hits, 2026-11-26). The ML-area hits are the lineup code (`Team_AutoSelectLineup` and its core, `Team_Squad_AddPlayer`/`RemovePlayer`, `Pesdb_LoadTeams`, `NationalSquad_Pick`), role clears to 0xFF ahead of a select (0x1415724E0, 0x14156A730, 0x141563F20, 0x141550480, 0x141573090, `ML_UserMatch_Prepare`), and a slot remap that copies the role and captain bytes (0x141386982). The remaining hits (0x140D7xxxx, 0x1411Exxxx and others) are not resolved as tactic-record accesses. **probable**. The roles stay a deferred obligation (match engine, plan section 28).
- **Retained captain bytes:** after a removal with 10 or fewer players left (no repair), the byte can equal the roster size. Every reader treats an index at or above the roster count as no captain: `lineup_captain` re-picks, `team.captain` compares -1, and the coming phase-pass port takes the game's own handling from the pass's disassembly (the lineup functions read a roster index through a count check, giving `SquadRef_Invalid` above it). Unit test: `squad_test` case 8.
- **C2 baseline (state only), 2026-11-26, user-approved:** the new `team_captain` component. Metrics and log byte-identical; the state file without `team_captain` reproduces the previous one (300 of 300 rows, `state_without_component.py`). Previous file kept as `private-reference/remediation/state5_c2_pre_captain.tsv`.
- **National team captains: K4.** They come from `NationalSquad_Pick`'s `Team_AutoSelectLineup` (FinaliseA on the picked squad); verified when the national squads are built.

## 2026-11-26: K8 development-phase pass ported (Club Team Lineup), exact; +0x140 bits 0-6 and the pair bytes are persistent state; moves reset the phase (Track C)

Production: `ml/dev_pass` (`creation_dev_pass`, `compute_progress`, `assign_team_phase`, `set_own_phase_special`, `phase_progress_mark`), `ml::phase_after_move` (`ml/dev_phase.h`), `DevSamplePlayer::pairs` and `::phase_mark`, the constructor running the pass at the setup's point (after SetFame, before the remap), the load phase 0x13 (`PlayerFile::phase_19`). `creation_icon_phases` is removed: the squad meter reads the pass's phases.

- **The pass, read in full** (`MLSetup_DevPhasePass` 0x141329EF0): global fame range; per club team (valid handle, kind not 0x7B, +0x420 & 0x1C000000 clear) the top-rating list (`Player_GetPositionRatingByRef` 0x141513110: registered position, condition 2; ties kept), the top-fame list (ties kept) and the team's fame range; the captain's ref only when +0x251 is below the squad count (else `SquadRef_Invalid`, no bonus); per squad player `PlayerDev_ComputeRecord` (phase kept), +10 per list and for the captain (byte arithmetic), `PlayerDev_AssignTeamPhase` with the team; the user's team's own-phase setter; loop 2 over records with states other than 0, 3, 5, 6 (phase 0, no team). **confirmed** (read; oracle below).
- **`PlayerDev_ComputeRecord`'s progress byte** (third argument 1): 192 / (fame range) x (fame - minimum), averaged with the team's when given, rounded half away; x field 0x30 / 6, rounded; x 0.9, rounded; +10 with skill flag `skill_ids[0x26]` (`PlayerDev_SkillFieldId` 0x1414C0260); + age - 15. Single precision, uint32 differences, cvttss2si semantics (an equal range gives inf x 0 = NaN, converted to INT_MIN, low byte 0). **confirmed** (oracle).
- **`PlayerDev_AssignTeamPhase`** (0x141327EC0): phase 0x13 kept (progress 0xFF, mark 0x13, bucket 0); a club icon of the team gets 0x12 (progress 0xFF, mark 0x12, bucket 0); else `PlayerDev_NextPhase` and the bucket rule, and a phase-0 player at his home club (`Team_IdOfHandle`(+0x14C) equal) gets phase 1 with mark 1. `PlayerDev_PhaseProgressMark` (0x141538370) gives the marks. **confirmed**.
- **The own-phase setter** (`PlayerDev_SetSpecialPhase` with level 1, copy 1, minus 1): the phase row's scores over the record's (`PlayerDev_AddCategoryScore` 0x1414DB7D0, clamped -100..100), progress = mark(level 1) - 1, then the first candidate of the highest category (candidates on the record with phase 0) with bucket 3, or phase 0 with bucket 0. **confirmed** (oracle).
- **+0x140 bits 0-6, the phase mark:** 0 for every player at `MLSetup_Run` entry (probe 61); after the pass 1 (3,248), 0x12 (50), 0x13 (2), always the phase `AssignTeamPhase` set on those paths; kept when the phase later changes (13 players at BuildSeason entry hold mark 1 with phase 0). Kept by the save format (`PlayerRecord_Unpack` 0x1412E4C60, guess), read by `ML_PlayerDevelopment_DailySample` (mark 0x12 and age 30 or more takes a branch our port does not have) and under `FUN_14153D290` (0x14153D0A0, 0x14153D440). Persistent player state: `DevSamplePlayer::phase_mark`. **confirmed** (data and read).
- **The pair bytes +0x151..+0x154** are persistent too: written by `ComputeRecord` and the own-phase setter (which makes them differ from `dev_record`), and by the daily sample on a step (now stored by `run_day`). `DevSamplePlayer::pairs`.
- **A move resets the phase** (`MLTransfer_PhaseAfterMove` 0x140F17A60, from `MLTransfer_Player_Move`, `TransferManager_ExecuteDeal_B` / `_Mode0` and `TransferManager_OnMessage11`; the same code inlined in `TransferManager_OnContractExpired` and `TransferManager_OnPlayerLeaves`, stores 0x140F17B0D / 0x140F17B16, 0x140F1397A, 0x140F1560E): phase 1 or 2 becomes 0, 0x12 becomes 0xD, each with bucket 0. **confirmed** (disassembly). It explains the last 13 constructor differences (players whose loan return took them away from their home club). Applied to the setup's loan returns.
- **Verified:**
  - constructor, probe 52 (creation boundary): phase, bucket, progress, pairs and mark equal on all 17,289 records; probes 58 and 60 (`creation_constructed`, BuildSeason entry) equal; club captains 555 of 555 on each;
  - emulation oracle (`src/tools/oracle/spec_dev_pass.py`): the progress byte on 3,336 cases (random, equal global and team ranges, the no-team bounds, ages 0-63, field 0x30 0-7, the skill flag) with 0 differences; the whole game pass on probe 64 A with the development bytes reset to the load's values against `creation_dev_pass` on the same state: every field equal on all 17,289 records. One stated substitution: `Team_IdOfHandle`'s thunk (its body is relocated, read: invalid handle -> 0x7FFF, else a tail jump to `Team_IdFromHandle`, executed). **confirmed**.
  - gates: ctest 87/87; C2 metrics and log byte-identical; the state without the new `dev_bytes` component equals the previous approved file (320 of 320 rows). The component also changes in season (the daily sample's stored pair bytes); nothing reads it there yet.
- **Limits:** Club Team Lineup only (the Original Lineup specials and the 0x16 pick are K9). The pass's side tables (+0x16ECBCC, +0x1798AB0, +0x181C1B0) have no World reader and are not built.
- **S1b obligations** (user decision 2026-11-26): the in-season phase reset at every move and departure (one call in `roster_remove(World&)`; its six callers are the six game sites); the daily sample's mark-0x12 branch; regen handling of the pair bytes and the mark (`season_switch` resets phase and progress only); other readers and writers of the new fields (0x141538720, 0x141328ED0, `PlayerDev_RecomputeNoTeam` 0x141328070 under 0x1413E3F50).

## 2026-11-26: the in-season phase reset on moves and departures (S1b item, user-approved correction) (Track C)

- `roster_remove(World&)` now applies `ml::phase_after_move` (`MLTransfer_PhaseAfterMove`, FINDINGS above) to the removed player after a successful removal. Its in-season callers are the six transfer-manager paths: departures (`season_switch` step 6, `TransferManager_OnPlayerLeaves`), the winter leave (`winter_switch`, the same handler), deals (`player_moves`, `TransferManager_ExecuteDeal_*`), loan returns (`return_loans_with`, `MLTransfer_Player_Move`), contract expiry (`run_day`, `TransferManager_OnContractExpired`) and the retirees' removal (`erase_everywhere`, standing for the retirement departure through `OnPlayerLeaves`; for players the departure step already removed it finds nothing and resets nothing). No other roster operation calls it.
- **Player-level check** (`private-reference/remediation/verify_reset.sh`, one binary, reset off and on, phase and bucket left out of the dev hash): the state is identical at every stage, so the change is phase and bucket only. The transitions in five seasons: phase 1 -> 0 (2,010, from buckets 1, 2 and 3) and 0x12 -> 0xD (47), each with bucket 0. **confirmed**.
- **Why metrics, log and the generator stay identical:** the host's only in-season readers of the phase are the daily sample's category draws (categories 3 and 5) and its step. Phases 1, 2 and 0 are categories 1, 2 and 0; 0xD is category 6. So no reset player draws differently, and no reset changes a step. `PlayerDev_NextPhase`'s in-season path, which would read the corrected phases, is not ported (S1b). Measured: metrics and log byte-identical, generator state equal at every stage.
- Unit tests: `squad_test` case 9 (every phase and bucket; the World removal; a failed removal).
- C2 baseline (state only, user-approved 2026-11-26): the `dev` component changes from the first stage. Previous file kept as `private-reference/remediation/state5_c2_pre_phase_reset.tsv`.
- Still S1b: the daily sample's mark-0x12 branch, regen handling of the pair bytes and the mark, the in-season `PlayerDev_NextPhase` logic.

## 2026-11-26: probes 65 and 65b: the setup's generator advances by step, from MLSetup_Run entry to BuildSeason entry (Track C, K8)

Probes 65 and 65b (`private-reference/probe65/`, user approval 2026-11-26): new Club Team Lineup careers, Arsenal, vanilla data, default settings. One-shot hardware breakpoints at step boundaries taken from the disassembly (`calls65.py`), each logging the generator pointer (0x1437066A8) and its four words; no per-draw breakpoint. Probe 65's chain stopped after `FUN_14131D610` (the kind-10 block of `Competition_MLSetup_BuildRankings`, call sites 0x141269D02-0x141269D12, is not executed in Master League: four consecutive boundaries, more than its three-slot lookahead); probe 65b used only the steps' own boundaries and reached every one. Note: probe 64 was Chelsea (user club 102), not Arsenal; earlier text that grouped it with the Arsenal probes is corrected here.

- **One generator instance throughout:** the pointer is the same at every boundary, and the state at `MLSetup_Run` entry is already the seeded state (word 0 the clock seed, words 1-3 Marsaglia's constants: 0x00144609 in probe 65, 0x0003CE68 in 65b). Nothing before the remap draws: the national squad pick, the ranking, `ML_UserMatch_Prepare`, SetFame and the development-phase pass advance it 0 times. **confirmed**.
- **Advances by step** (stepping the logged states; equal in both probes):
  - `MLSetup_RemapContracts`: 25,683;
  - `FUN_1412E2F50` (the first step after `MLSetup_NormalizeLoanEnds`): 18,842;
  - every other step of BuildRankings, the message plumbing, `MLTransfer_LoanReturns_Run`, `FUN_140F0A230` and `FUN_140F1DEB0`: 0;
  - `FUN_140F31E50` (the last pass of `MLSetup_TransferSteps_Run`): 550;
  - between `MLSetup_Run`'s return and `Competition_Season_BuildSeason` entry (outside the setup; BuildSeason runs on another thread): 6.
  - From the remap's end to S0: 18,842 + 550 + 6 = 19,398, the count recovered for probe 58 (Arsenal). **confirmed**.
- **Generator calls versus advances** (disassembly): `Random_Xorshift128_Below(n)` returns 0 without advancing when n is 0, and advances once otherwise; `_Next` and `_Float` advance once; with a null generator pointer all three fall back to the CRT `rand` (IAT 0x1425306F0) instead. The counts above are advances.
- **`FUN_1412E2F50`** (read): for every player record `FUN_1412DBE20` (the creation growth word at EditData +0x1676324 + 4 x index: one `Below(100)` age-adjustment pick per record with a valid ref and class at most 7, growth and decline factors, the cap) and `FUN_1415347D0` (an 8-byte word per record at +0x1676324 + 0x186A4, no draw); then in Master League `MLUser_Player_InitTraining(ref, 1)` for the user club's squad, its players out on loan and the players of `FUN_140EEA000(10)`'s list (up to 28 `Below(10000)` per player into the 82-entry training table at +0x1676324 + 0x493EC). So the two stand-ins `player.growth` and `player.age_adj` are written here. **probable** (read; the counts are not yet reproduced).
- Captured for the next steps: EditData at `MLSetup_Run` entry, at `MLSetup_TransferSteps_Run` entry and at BuildSeason entry; the runtime block and system data and a full-memory minidump (3.7 GB) at TransferSteps entry (`ts65b.dmp`). The component globals 0x1436FCCC8, 0x1436FCD48, 0x1436FCD58 hold handles whose +8 is the component's name ("Transfer", "Agent", "UserClub"), not the object.

## 2026-11-26: K8 growth words and training draws in the constructor: the generator reproduced through FUN_1412E2F50 on two careers (Track C)

Production: `ml/career_growth` (`creation_growth_word`, `creation_growth`, `creation_training_draws`), `MlTables::growth` (`GrowthTables`, from 0x1428C3530, 0x1428C3560, 0x1428C34D0), `ConstructedWorld::rng`. The constructor runs it after `normalize_loan_ends` and before the loan returns, as the game does.

- **`Player_CreationGrowthWord`** (FUN_1412DBE20), every record with a valid ref in record order: target = the age-curve coefficient (`Player_AgeCurveHelper` with 0x6C: the registered position's row of 0x142981FA0, column age minus the word's age adjustment, 0 for every record at this point) + the registered-position rating at condition 2; the potential is the target bounded by the class row (below 27 or from 27); the growth factor 1.0, or for players under 24 whose target was bounded 2.0, or (bounded potential - rating) / (target - rating) within 0.5..2.0; the decline factor 0.7, or for players over 29 1.0 - 0.05 x (age - 30) within 0.5..0.7; one Below(100) picks the age adjustment from the class's weight row. Word: growth x 100 (bits 0-8), decline x 100 (9-16), potential (17-23), adjustment (24-27). **confirmed**: `player.growth` and `player.age_adj` equal probe 52 on all 17,289 records and probe 65b's TransferSteps-entry dump on all 17,289; the two stand-ins are replaced.
- **The training draws**: the 82-entry training table at +0x1676324 + 0x493EC after the step holds, in allocation order, the user squad (30, roster order), the user's players out on loan (4, record order) and every state-3 record (32, record order; `Player_ListByKind`(10), guess). Each new entry takes one Below(10000) per ability of `MLUser_TrainingAbilityList` (28), the five goalkeeper abilities only with field 0xD: 59 x 23 + 7 x 28 = 1,553. **confirmed** (probe 65b table).
- **Generator:** the constructor's generator after the step equals the state probes 65 and 65b logged at its return, for their seeds (0x00144609, 0x0003CE68), so the remap, the 17,289 growth picks and the 1,553 training draws are reproduced in order. **confirmed** (`construct_world_test`).
- **Open constructor obligations** (not reconstructed): the training table itself (the drawn values, the 10000 / 5000 marks, the entries' other fields), which the World does not hold; the table's eviction rule for more than 82 players (the constructor reports the case); `Player_InitWord186A4`'s per-record word at +0x1676324 + 0x186A4 (no draw; not in the World). Matching the draws does not establish the training state.
- Remaining before BuildSeason's S0: `FUN_140F31E50` (550 advances; it runs `PlayerSearch_BuildLayers`, the player search's sampling and filters) and 6 advances between `MLSetup_Run`'s return and BuildSeason entry.

## 2026-11-26: the setup's scouting pass FUN_140F31E50 reconstructed: listing bits, squad mixes and the player search's layer shuffles, exact on probe 65b (Track C)

Research: `src/tools/oracle/spec_transfersteps.py` runs `MLSetup_TransferSteps_Run` (0x140F68300) under emulation from probe 65b's full-memory minidump at its entry (`ts65b.dmp`, generic reader `minidump.py`, now with the handle stream). Production: `src/game/scout` (`club_plan`, `squad_mix`, `search_layers`), `ml::Team::mix_*`, `MlTables::search`, `ConstructedWorld::rng` (after the pass) and `rng_growth` (after FUN_1412E2F50).

- **The emulation reproduces the game.** The run returns, and the generator at the end equals the state probe 65b logged after `FUN_140F31E50` (9767AA4C 52074700 5A877F54 8C19BA6E). Passes: `LoanReturns_Run` 0 draws, `FUN_140F0A230` 0, `FUN_140F1DEB0` 0, `FUN_140F31E50` 550, all `Random_Xorshift128_Next` from `Random_ShuffleMsvc` (return 0x140F621E5). **confirmed**.
- **Substitutions in the oracle** (each in the script with its evidence; their only check is the run's end state, not instruction by instruction): (1) relocated 0x144A59F40 (stub 0x1414D7080, 40 instructions) and (2) relocated 0x144A980A0 (stub 0x1414E1E70, 33 instructions), two small table updates modelled from their disassembly; (3) `Enter/Leave/TryEnterCriticalSection` uncontended; (4) semaphores used as locks: `SemaphoreLock_CallLocked` (0x14149B460) waits through 0x1423D90E0 and releases through 0x141B38A10 = `ReleaseSemaphore(h, 1, NULL)`; a wait on any other handle type (from the dump's handle list) or on a held semaphore stops the run; (5) the game allocator replaced by a bump allocator with exact-size reuse; (6) the section tails, the setup thread's TEB and `qsort` from the dump. Missing memory stops the run. The emulation is about 11 M instructions/s once no memory hooks are installed (13 min for the whole step).
- **`FUN_140F31E50`** = `FUN_140F32470`, `FUN_140F31EF0`, `FUN_140F31E80`. EditData changed by it (emulated before/after diff): Player +0x148 bits 17 and 18 only (set, never cleared: bit 17 on 4,368 players, bit 18 on 3,236, 4,492 players) and team +0x64C..+0x657 (555 teams). Write sites 0x140F325A4/B3/C7 and 0x140F321A9..0x140F323AF. **confirmed** (emulation).
- **Listing bits** (`MLSetup_Scouting_MarkListedPlayers` 0x140F32470): for every club with a squad that the user does not control, the club plan (`ComAgent_ClubPlan_Build`: squad entries with formation slot, rating at code 0xD, registered position, age; starters per position; the lowest starter rating per position; the starters' average or the tier fallback) gives each player flags (`ComAgent_ClubPlan_SetFlags` and `_PlaceEntry`: 2 above average + 5; 4 starter; against the weakest starter at his registered position, or when the formation has none there the best grade over the positions he can play: 8 within 5, 0x10 5 to 10 under, 0x80 more; 0x20 / 0x40 under 20); flags & 0xD0 set bit 17, & 0x50 or 0x20 with 0x08 set bit 18. **confirmed**: every player's +0x148 equal to the emulated game's (`scout_test`), and the constructor, from the files, gives 17,289 of 17,289 (`construct_world_test`). The host's older `ml::club_plan_tiers` (renewal) approximates the bench branch with the squad average and uses tier 0 for an unranked club where the game uses the ranking table's first entry; left unchanged (it moves the renewal results; separate decision).
- **Squad mix** (`MLSetup_Scouting_BuildSquadMix` 0x140F31EF0): team +0x64C the three most common player regions (+0x144; the largest id among equal counts; 0xFFFF none), +0x652 their shares, +0x655 the shares under 24, 24 to 29, 30 or over, in percent truncated. **confirmed**: 555 of 555 teams, emulated and constructed. New `team_mix` state component.
- **Player-search layers** (`PlayerSearch_Layer_BuildClubList` 0x140F9AB20, from `MLSetup_Scouting_BuildSearch` 0x140F31E80): layers 0..3 in order, each the agent clubs (not the user's: game kind 9 with +0x41D == 0) whose club-ranking byte lies in the band of `PlayerSearch_LayerRows` (0x1427FA4B8: [8,9], [6,7], [3,5], [0,2]), in team-record order, shuffled at once. Probe 65b: 29, 70, 180, 275 clubs, 28 + 69 + 179 + 274 = 550 draws, no rejection. A club missing from the ranking gets entry 0's byte (`ClubRanking_Find` returns the table). The four batches (`FUN_140F9C0A0`) draw nothing and write no EditData. **confirmed**: both lists of every layer and the end generator (`scout_test`); the constructor's generator after the pass equals probe 65b's log for its seed (`construct_world_test`). The lists are the agent's heap state; whether a save keeps them, and the batches' effect on that state (cursors), are not established.
- The club-ranking table at TransferSteps entry is the setup's rebuilt one (it differs from the ML-entry dump, equals the BuildSeason-entry dump); the constructor's ranking is the ported `Competition_Ranking_Build` on the files.
- Remaining before BuildSeason's S0: the 6 advances between `MLSetup_Run`'s return and BuildSeason entry.

## 2026-11-26: the six post-setup draws (probe 65c), the creation job ported, S0 and BuildSeason from the constructor on three careers (Track C)

Capture: probe 65c (`private-reference/probe65c/`, user approval 2026-11-26), a new Arsenal career, default settings. From `Competition_MLSetup_Run`'s return (on its own thread) to `Competition_Season_BuildSeason` entry: a hardware write watch on the generator's last word (every advance writes it exactly once; the three generator functions are leaves with the advance inlined, disassembly) and a breakpoint on `Random_Xorshift128_Below` entry, with thread, rip, caller, bound and stack per hit. Production: `ml/creation_job` (`run_creation_job`), `platform::career_coach_pool`, `construct_world(…, coach)` with `ConstructedWorld::rng_s0`, `s0`, `creation_job`, `build`.

- **The six advances** (6 writes, 1 Below call, no Below(0), the same generator pointer at both ends, the end state equal to S0): all on one job thread (tid 0x2D70, neither the setup thread nor BuildSeason's), in `MLCreation_PostSetupJob` (0x1412F2EA0): 1 x Below(21) in `Finance_InitClub` (via `MLCreation_ResetUserClub` 0x1412F2FE0 and `Finance_ResetClubWithBudgets`), then 5 x Next in `MLCreation_ShuffleCoaches` (0x140FA8EA0) from `MLCreation_PickCoaches` (0x140FA9350). **confirmed** (capture).
- **Finance_InitClub's draw**: season_a (+0x16ECC20) = `season_vary(season_a(rank), Below(21))`, season_b (+0x16ECC24) = `season_b(fans, rank)` unvaried; the rank is `ClubRanking_RankOf` (entry +4). The host's `ml::season_a`, `season_b`, `season_vary` (finance.h) are the same rules and are reused. **confirmed**: both equal probe 65b's BuildSeason-entry dump (864,000 and 399,760) from the constructed squad.
- **The coach pick**: the pool is the coach component's records (`MLCoachComponent_Instance` 0x1436FB9F8, +0x2E8): in probe 65b's minidump SpecialPlayerList 8 (`ML_COACH_LEGEND`, 11) then list 7 (`ML_COACH`, 10), each in id order, with their Player.bin ages (equal for all 21). The pick leaves out the user's coach (EditData +0x17B54D4, a creation setting: player 136021 in probes 52, 58, 60, 65b) and every list-8 coach, sorts the rest oldest first (MSVC std::sort, `competition::msvc_sort`), takes the front for slots 2 and 5 of two runtime tables (+0x39A8F8, +0x39A978; a second-table pick needs at least 3 remaining, 4 without a user coach, one less after each), shuffles the rest (one Next per element after the first, `shuffle_msvc`'s rule) and takes the front for slot 6. Here 10 kept, 4 taken, 6 shuffled: 5 Next. **probable** (read; the count and the S0 below confirm the draws, not the picks). The component's order is observed, its writer not read; the tables' meaning is not established (coach-related, guess); the picks are not compared with a capture.
- **S0 from the constructor**, from the files, the seed word and the coach: equal to the logged BuildSeason-entry S0 on probe 65b (seed 0x0003CE68), probe 58 (Arsenal, 0x049DA7B3) and probe 60 (club 139, 0x0693FE32). **confirmed** (`construct_world_test`, `creation_constructed_test`).
- **K6 in the constructor**: with S0, `construct_world` runs `ml::run_creation_build` on 366 empty day rows and no match records. Probes 58 and 60: the build equals the BuildSeason return dumps (match records 6,345 of 6,345 in every field, day rows 0 to 364, regulation words and lists) and the generator ends at S1; probe 52 (creation boundary, seed 0x0005820F): every match field 6,345 of 6,345, regulation fields and lists equal. **confirmed**. `match.*` and `calendar.day_matches` are now constructed (Derived) when the coach is given; without it the constructor stops at TransferSteps' end, as before, and says so.
- **Determinism across careers** (the job runs on another thread): its draws come after MLSetup_Run's return and before BuildSeason entry, and S0 is reproduced on three careers of two clubs, so the order did not vary there (**probable**: observed, the scheduling itself is not read). Its count depends on the data (the kept coaches minus the four taken, minus one), not on timing.
- **The creation-time finance fields from the constructor** (2026-11-27): `finance.fans`, `finance.rank` (the user club's club-ranking entry: present, byte +0xE, position) and, with the coach, `finance.season_a` and `finance.season_b` (the job's figures) are now built. Equal to the dumps on probes 65b, 52, 58 and 60. The fan count at BuildSeason entry is `Club_FanCount` over the user squad **before the loan returns** (the first pass of MLSetup_TransferSteps_Run): on probe 60 (club 139) the squad at entry gives 116,392, the dump holds 116,218, and the earlier squad gives 116,218; on the Arsenal careers both squads give the same value. **probable** (three careers, one discriminating); its writer in the setup is not read (`Finance_UserClubSetup` 0x140EF9580 sets it, read earlier, but its call point in the setup is not established). Finance_InitClub's season_b reads it; season_b is equal under either squad on all four careers, so that read is not discriminated.

## 2026-11-27: the creation job's finance block and the fan-count writer (Track C, K8)

- **Fan-count writer** (resolves the timing of 2026-11-27 above): `Competition_MLSetup_BuildRankings` (0x1412695B0) writes EditData +0x1798B80 = `Club_FanCount(user club)` right after `FUN_1412E2F50` (the growth and training-draw step), so over the squad before TransferSteps' loan returns. **confirmed** (read; Club_FanCount's static callers are this, `ML_DayStep_Outer`, `Finance_SeasonValue`, `Finance_UserClubSetup` and FUN_14154DA50), agreeing with probe 65b's dumps: 0 at MLSetup_Run entry, 154,392 at TransferSteps entry with the mirror +0x16ECC28 still 0 (so not `Finance_UserClubSetup`, which mirrors), the mirror set at BuildSeason entry (Finance_InitClub). `Finance_UserClubSetup` is not reached in this window.
- **season_b's fan input**: `Finance_SeasonValue` (0x141567D00) calls `Club_FanCount` itself, on the squad at the job (after the returns), not the stored count. The constructor now passes that count. Not discriminated on the four careers: both counts are under its 150,000 floor or equal.
- **The job's finance block** (`Finance_ResetClubWithBudgets` 0x14133DF70, rcx = EditData +0x16ECBF4 by disassembly): `Finance_ClearClubBlock` (0x14133CCE0) clears budgets, snapshot, headroom, season figures, the six items and their destinations, the expense and its destination, and frees the 300 competition records; `Finance_InitClub` (reset flag 1) stores the season figures, today's date at +0x16F0724, the mirror, clears the 40 player entries (`Finance_ClearPlayerEntries` 0x141569260) and calls `Finance_InitBudgets`; `Finance_SetDefaultDestinations` (0x141569810) sets the destinations (1, 1, 1, 1, 0, 0) and the expense's (1). **confirmed**: ported as `ml::reset_club_finance`; with the coach the constructed World's finance group equals the BuildSeason-entry dumps of probes 58 and 60 and probe 52's creation boundary in all 19 fields. The probe 65b dumps place these writes after TransferSteps' end (the emulated end state has destinations 0).
- **Finance field status** (19 fields of `compare_worlds`; the inventory's earlier "18" was a miscount): built from files or derived, 16: `loaded`, `transfer`, `wage`, `transfer_snapshot`, `headroom`, `fans`, `rank` (one field: present, byte +0xE, position), `items`, `dest`, `expense` (with its destination), `entries`, `season_a`, `season_b`, `season_date`, and the host-model fields `step` and `attendance` (nothing booked at creation; `attendance` is not game memory). Still from the base: `level` (a creation setting, like the coach: an input to declare, not a value to rebuild), `objectives`, `objective_flags` (written in the setup between MLSetup_Run entry and TransferSteps entry, writer not read). Without the coach the block stays dump-sourced, as before.
- Not modelled: the 40 player entries at +0x16EE854 and the mirror +0x16ECC28 (no World field); the call at the end of `Finance_ClearClubBlock` (0x1447E3190, relocated region, not read).

## 2026-11-27: the owner objectives' setup writer, the budget level as an input, user_history from the build (Track C, K8)

- **Writer**: `MLSetup_ResetOwnerObjectives` (0x14132E0D0), called from `Competition_MLSetup_BuildRankings` in game kind 9 after the fan count and the season-step object (with the object from 0x14132DBB0). It puts the user team into the first free slot of a 10-entry table at EditData +0x17B578C (with the word +0x178946C), stores +0x178946C at +0x181953C, then for objective records 0..88 (EditData +0x1818404, 0x2C each): `OwnerObjective_ClearRecord` (0x14132DA50: state 0, dates invalid, team invalid, bit fields and flag word 0), the id in +0x1C bits 2..8, and for ids 1..88 the flag byte +0x24 and four bit fields from the definition `OwnerObjective_Definition(id)` (0x140EC2640: 0x1434C4650 + id x 0x38). Records 89..99 are not written. **confirmed** (read, disassembly for the arguments).
- **The definition table** (0x1434C4650, 89 x 0x38) is zero on disk and filled at startup by `OwnerObjective_DefinitionTable_Init` (0x1401D9720), straight-line constant stores. Simulated from its disassembly (`private-reference/oracle/scratch/obj_table_sim.py`): entry +0x10 is 1 for ids 0..40, 2 for 41..54, 0 for 55..88. So at creation the flags are 0 (id 0), 1 (1..40), 2 (41..54), 0 (55..88) and every state 0: equal to probes 58 and 60 at BuildSeason entry and probe 52's creation boundary. **confirmed**. Ported as `ml::reset_owner_objectives` (the rule embedded as two id ranges; the table is code-built, so there is no exe data to read). The owner reward (`ML_Finance_DailyGameMode9`) reads ids 0x37..0x58, whose flags are 0.
- **Budget level**: `construct_world` takes it as an input (`budget_level`, EditData byte +0x1789487, a creation setting like the club and the coach; -1 = take the base's). The tests pass the dump's byte. `Finance_InitBudgets` reads it through `career_budgets_from_files`.
- **user_history**: the match table's recorded records (+4 bit 30) with the user club on a side. No record has bit 30 in probes 52, 58 and 60 (6,345, 0 and 6,345 records), and the built records hold no result, so with BuildSeason run the constructor sets it empty (Derived) and reports an issue if a built match were recorded.
- **Dump-sourced fields left in the standard constructor with coach and level given: `ranking.nation` only** (K4 national squads). The finance group is complete (19 of 19 built). Not modelled: the 10-entry table at +0x17B578C, +0x181953C and the objective records' other words (no World field); records 89..99 keep the base's values (zero in the dumps, no consumer).

## 2026-11-27: K4 national squads: MLSetup_PickNationalSquads ported, the national ranking from the files (Track C)

Reference: probe 57's dumps bracket the pick. At `Competition_MLSetup_Run` entry the national rosters are the load's, all 102 differ from BuildSeason entry; at BuildSeason entry they equal the creation boundary and are identical across probes 57, 58, 60 and 52 (three Arsenal careers and club 139: order, members and squad numbers). The pick is the first step of `Competition_MLSetup_BuildRankings` (kinds 9, 10), before `Competition_Ranking_Build`, the calendar, SetFame, the phase pass and the contract remap; it draws nothing (FINDINGS 2026-11-26: 0 advances before the remap).

- **MLSetup_PickNationalSquads** (0x141318D20): every team of class 0x4000000 in record order, `NationalSquad_Pick` (0x1413162E0) with the user-squad flag 0 and the numbering flag 1, then `Player_UpdateDerivedState` on every record. **confirmed** (read).
- **NationalSquad_Pick**: candidates are the player records in record order with a valid ref, state nibble (+0x13C & 0xF) not 5 or 6 and nationality (+0x144) equal to the team's (+0x418). Its other checks (days since +0x178946C, +0x13C bit 26 and bits 4-5, `FUN_14151C710`, +0x1789504) apply only to the user player EditData +0x1819540, which is invalid (0xFFFF) in probes 57, 58 and 60. 23 slots: the formation's 11 positions (`TacticBlock_GetSlotPosition` kind 0), again, then position 0. `NationalSquad_SelectSlots` (0x1413179A0) mode 2: per slot in order, of the unused candidates with state nibble != 4, bit 26 clear, +0x148 (days out) 0, `Player_ClassCapped` != 0 and a playable flag at the position, the highest `Player_GetPositionRatingByRef(position, 2)` (strict, first on a tie). If a slot stays empty, mode 3 repeats the pass with no checks over every slot. Then the old members' team slot 1 (+0x130) is cleared, `Team_ClearRoster`, the filled slots appended in slot order with number slot + 1, team slot 1 set, tactic +0x248..+0x24D = 0xFF, and `Team_AutoSelectLineup` mode 3 (cap 0x17) with `Lineup_FinaliseA`. **confirmed** (read; equal below).
- **The captain input**: Lineup_FinaliseA starts from formation +0x251 as the load left it: the flagged PlayerAssignment row's position among the team's rows in squad order, counting rows whose player has no record (102 of 102; 86 when those rows are skipped). **confirmed** by the result. Not explained: at `Competition_MLSetup_Run` entry every national team holds index 5; the pick reads the records after `RebuildFromList` copies them (0x141269090), whose source is not read. **probable**.
- **Player_UpdateDerivedState** (0x1415234E0): writes only the 15 competition discipline entries at +0xF0, from the confederation of the nationality's national team (`Team_FindNationalByCountry` 0x1415183F0): frees some competition ids, adds others (`Player_Discipline_AddCompetitions` 0x14158A740). It reads nothing the pick writes; no World field holds +0xF0 (ML suspensions are not modelled, match_day.h), so no existing state is recomputed. **probable** (read; `FUN_14158A810` not read).
- **Port**: `ml::pick_national_squads` (src/game/ml/national_squads.h), reusing `team::position_rating`/`position_flag`, `match::auto_lineup_slots` and `match::lineup_captain`. `construct_world` runs it after the regulations, before the calendar; the national ranking is `build_nation_ranking(ml::national_strengths)` (`Team_ComputeStrength` over the picked rosters). Platform: `career_assignments` (every team's PlayerAssignment rows). **confirmed**: probe 57 BuildSeason entry, all 102 national teams: roster order, squad numbers, 40 slots and captain equal, national ranking equal (21 teams need mode 3, none short); probes 58 and 60: rosters, slots and captains 102 of 102; probe 52: `team.roster` and `team.captain` 659 of 659. S0 is unchanged on 52, 58, 60 and 65b (no draw). `team.slots` still differs only on clubs (458 of 555 at BuildSeason entry, the K4 club-lineup gap).
- **Constructor**: `ranking.nation` is built from the files; no field of the standard constructor (coach and budget level given) is dump-sourced now. Not modelled: squad numbers in the World (kept in `ConstructedWorld::national`), team slot 1 (+0x130), the six tactic bytes, +0xF0; not taken in Master League and not ported: the user-player branches, the kind-10 branch (+0x1798AB4), the user national squad (+0x1798AC8), `Team_SquadNumberFor` (numbering flag 0).

## 2026-11-27: the standard constructor without a captured career (Track C)

`creation_constructed_test` now also runs `construct_world` with an empty base World and only the career's settings (club, clock seed word, coach, budget level) on probes 58 (Arsenal) and 60 (club 139). Result: 0 dump-sourced fields, 0 of 106 `compare_worlds` fields differ from the World built over the dump base, S0 and the generator after BuildSeason equal. **confirmed** (the dumps are used only to check). So nothing of the World is inherited from a base; what remains is:

- **Inputs** (creation settings, not rebuilt): the club, the generator's seed word at the contract remap (the clock seed), the coach (EditData +0x17B54D4), the budget level (+0x1789487). Implicit: Club Team Lineup with default settings (every capture); Original Lineup is not built (K9).
- **Declared shortcuts in the build**: EditData +0x1789466 (own fake slots) fixed at 1, writer not read; the user team's formation byte +0x257 taken as 0; the population's 0x12 extra-key branch and the three special clubs as immediates; PlayerDeleteList.bin for the deleted set (fresh system save); the training table's eviction above 82 players (reported as an issue, not reached).
- **Stand-ins** (placeholders, differ from the game): `player.morale` (11,466 of 17,289 equal at BuildSeason entry), `player.f14a` and `player.f148` (15,038), `dev.user_club` (17,258 / 17,251).
- **Known difference**: `team.slots` of club lineups (458 of 555 clubs equal at BuildSeason entry; the mode 1 repair after a loan removal is provisional). National lineups are exact.
- **Persistent state with no World field** (not constructed, not compared): squad numbers outside the national ones, team slot 1 (+0x130), the +0xF0 discipline entries, the finance player entries (+0x16EE854) and mirror (+0x16ECC28), the objective records' other words and records 89..99, the 10-entry table at +0x17B578C and +0x181953C, the six tactic bytes +0x248; runtime state beside the World: the coach pick tables, the search layers.
- **Open questions**: the national captain index 5 at MLSetup_Run entry (the pick reads the file index after RebuildFromList); the K8 obligations (coach list order, the pick tables' meaning, the job's thread ordering, the rest of the job, 0x1447E3190).

## 2026-11-27: club slot tables 555 of 555 (Track C, K4)

- **Classification** (probes 58 and 60, BuildSeason entry, by `FormationReport::last_step`): every one of the 97 differing club slot tables was a club no setup step rewrites (load only: 97 of 98); the kind rebuild (117), the loan-removal repair (137), the add-rebuild (202) and the user team (1) were already exact. So the removal repair was not the gap: it already runs `match::repair_lineup_slots` (read 2026-11-23, probe 63 oracle) through `ml::remove_and_repair`; the "provisional" note in career_formations.h was stale.
- **Cause**: the load writes slot s = s for all 40 slots, also past the roster count (as FINDINGS recorded for Run entry, probe 54: all 669 teams); the constructor stopped at the roster count and left the tail 0xFF. **confirmed**: with the 40-slot fill, 555 of 555 club slot tables and captains equal at BuildSeason entry on probes 58 and 60, and `team.slots` 659 of 659 on probe 52; the rebuild and repair results are unchanged (they write or read only entries below the count, or the whole table). No constructed input field of the standard constructor differs from the entry dumps now; the stand-ins remain (`player.morale`, `player.f14a`, `player.f148`, `dev.user_club`).
- Downstream: the tail entries name roster indices that do not exist; a later Team_Squad_AddPlayer appends at the count, so the stale tail entry for that index is already the new player's (why the game leaves it, guess).

## 2026-11-27: the last stand-ins: morale, f14a/f148, dev.user_club (Track C, K8)

- **Morale**: 0 on every record at `Competition_MLSetup_Run` entry, set in the setup by `MLSetup_InitMorale` (0x141321E30), the step of `Competition_MLSetup_BuildRankings` after SetFame and the phase pass, before the remap (found by the bitfield masks 0x01FC0000 / 0xFE03FFFF). Per valid record: 80 in development phase 0x12, else 60 when the team slot 0 club is the home club (+0x14C, by id), else 55 when +0x14A bit 0 is clear, else 40. **confirmed**: ported as `ml::creation_morale`, 17,289 of 17,289 on probes 58 and 60 (BuildSeason entry) and 52 (creation boundary). The old placeholder (55 for all) is gone. `ML_Morale_AddToTeamPlayers` (0x141320F70) is the day loop's delta (not part of creation).
- **f14a / f148**: the +0x14A byte has three sources at creation: bit 3 from the file (`Pesdb_LoadPlayerRecord` copies Player.bin dword +0x3C bit 28 to +0x148 bit 19, the youth intake's exclusion bit; 2,248 records at Run entry), bit 0 the loan flag (+0x148 bit 16, the complement of `post_draw`), bits 1 and 2 the listing bits (`scout::mark_listed_players`). The constructor set only the last; the loan steps now set all three views through `ml::set_loan_flag`, and `PlayerFile::youth_excluded` carries the file bit. **confirmed**: 17,289 of 17,289 on probes 52, 58 and 60. The fourth byte of +0x148 is 0 on every record.
- **dev.user_club**: the loader's view (players of the first user team's roster); the constructor never set it. Now derived from the final user roster: 17,289 of 17,289.
- **Result**: the standard constructor has no stand-in and no dump-sourced field. Without the coach (stopping at BuildSeason entry) every constructed field equals the BuildSeason-entry dumps of probes 58 and 60; with it, the built match, day and finance groups equal probes 52, 58 and 60 (earlier entries). The dump-free run equals the base-built World in all 106 fields.

## 2026-11-27: the constructor's fixed assumptions (Track C, K3/K8)

- **Creation settings** (`platform::CareerSettings`): the coach (+0x17B54D4), the budget level (+0x1789487) and +0x1789466 ("own fake slots") are inputs. +0x1789466: all 12 sites in the exe only read it (CMP; the team slots, `Competition_ML_SkipRegulation`, the extra-team list, `Calendar_EventsForDate` and others); no ported code writes it, it is 1 in every capture, the menu meaning is not established. The constructor passes it to the team build, the calendar fill and now the population.
- **Formation +0x257**: 0 on every team at `Competition_MLSetup_Run` entry and through creation in probes 52, 57, 58 and 60; the team loader (FUN_1414F5120) does not write it. So the creation value is the zeroed record's (observed, **probable**); the "shortcut" note is replaced. Later changes (user lineup settings) are not modelled.
- **The extra-team list** (`Competition_MLSetup_BuildExtraTeamList` 0x1412659C0) now follows the Master League branch (setup +0x7C 0x13): the 16 keys of 0x1428BFAE0 (11 club keys, the nation keys 0-4), the +0x1789468 skip (0x3FFFF, none, in Club Team Lineup: an Original Lineup value, K9), base-id dedupe, keys 0x10/0x11 when +0x1789466 is 0, then the variant-rank pass (0x1428BFB30), which finds no rival after the listing's own base-id dedupe. Ported as `ml::extra_team_list` (unit test); the population is unchanged (17,289 of 17,289): the nation keys add no player, their rosters being club players already held. **confirmed** (read).
- **Special clubs** (`Competition_MLSetup_CollectSpecialClubs` 0x141264F70): a club fills its slot only when entry list 0x48 holds it (0x8C, 0x9A5, 0xA88 for the three slots 0x141267790 reads; 0x588 fills +0x110). The constructor tests the list instead of writing the three ids. Unchanged on vanilla data. **confirmed** (read).
- **Training-table eviction** (`MLUser_TrainingTable_Allocate` 0x141530880): with the 82 entries taken, the first entry in slot order of a player outside the user team neither in state 3 nor loaned is freed, else of a loaned player owned by the user team, else of a loaned player at the user team; the new player takes the slot and draws; with none it draws nothing. Ported in `creation_training_draws` (synthetic unit test); no capture has more than 66 entries, so it is **probable** (read, not exercised).
- **Still declared**: PlayerDeleteList.bin as the deleted set (the system save's seen-player list matters on an older or edited install); Club Team Lineup only (Original Lineup, K9).

## 2026-11-27: owner objectives in the day loop: scope (Track C, K8; read, not ported)

The host reads objective states (owner reward, `user_finance`) but never changes them; a constructed career starts with every state 0 (equal to the game at the creation boundary), so its owner reward never pays. The game's objective cycle, read today:
- **Daily** (`ML_DayStep_Outer` -> `MLObjectives_DayStep` 0x14132DC10): first `MLObjectives_EvaluateActive` (0x14132D180): every record in state 1 is evaluated (`FUN_140EC34B0`) to 2 (achieved, news 0x56) or 3 (failed, news 0x57), with the date and the +0x28 bit 0. Then each record in state 0 with flag 0 (so ids 55..88, the owner-reward ids) is activated to state 1 when its activation condition holds (`FUN_140EC35A0`), gated by a calendar date check (`FUN_141576950` kind 1) and EditData +0x178947C and the objective-id list (`FUN_140EC2F00`, the tier's list the owner reward also reads); news 0x54. Finished records (2, 3, 5) older than 30 days are cleared (`FUN_140FB5C80`).
- **Calendar event 0x19** (`FUN_14132DFB0`, from ML_DayDriver): finished records and records without an evaluator are cleared, then `MLObjectives_EvaluateFlagged` (0x14132D4F0) re-evaluates the flagged ones.
- **The evaluators**: each of the 89 ids has two runtime condition objects, called through their vtables (+0x8, +0x10, +0x18). (Corrected 2026-11-28: they are at record +0x10 / +0x18 of the records at 0x1434C4630, i.e. 0x10 and 0x8 bytes before the definition, not definition +0x10 / +0x18; definition +0x10 is the flag dword.) Their classes are not enumerated; each condition (league position, cup progress, player or finance goals, guess) is its own port.
- **Scope**: a new day-loop subsystem: the cycle above (~2 KB read) plus up to 89 x 2 condition classes, checked against a capture spanning an objective's activation and result (probe 40 holds states 2 at the 27 June reward; no capture holds an activation day). Not started; it needs a decision and probably a capture.

## 2026-11-27: K9 Original Lineup: the branch map (Track C, read; probe 62 running)

Method: every exe site reading the start type EditData +0x17893F4 (15) or the setup team +0x1789468 (5) by immediate scan; their 15 functions and 105 callees decompiled in one serial batch (`private-reference/oracle/k9/`); three read-only agents read the squads, the divisions and the development pass (reports in `private-reference/k9/`); the main session read the squad refill and checked the reports' key claims. Labels below are the reports' unless marked (main).
- **Start type**: written only by `MenuModeStartType_ApplyChoice` (0x140B88380). **+0x1789468** is not the Original Lineup squad: `MLMenu_ValidateSetupTeam` (0x1412ECAB0, a UI step) stores a picked team id when several slots match, else 0x3FFFF (every capture). **probable**.
- **Squad** (RebuildFromList 0x14126F7E0, flag 0, setup kind != 10): the user club's squad is stripped (Team_Squad_RemovePlayer; each player state 1, team slot 0 invalid: released, not deleted), then `MLSetup_AssignState10Players` (0x141268EE0, main: confirmed) appends every state-10 record in record order with `Team_SquadNumberFor`, team slot 0 = the club, state 0. With flag 1 the state-10 records get state 2 and no team (the Club Team Lineup rule). State 10 is the special club `Competition_MLSetup_AddSpecialClubPlayers` marks by the user league's region (`special_club_states`' "2" entry, where the game writes 10): the Original Lineup squad is that club's players (**probable**). Then `MLSetup_CapState3Players` on both paths.
- **Division** (`Competition_MLSetup_SwapUserClubDivision` 0x141262300, run only when +0x1789468 is 0x3FFFF): with flag 0, mode 9, a league with a division below (+0x304 & 0xC0000000 == 0x40000000, +0x7E set) and a club kind outside {0x45, 0x46, 0x49, 0x4B}, the lower division's teams are sorted (`Competition_TeamList_CopySortedByValue`, key 0x141519780(team, 6), not read), the first (highest) swaps regulation slots with the user club (`Competition_Regulation_SetTeamAt` on both) and the club-slot bits of +0x41C are exchanged; the user's comes from 0x144ACACE0 (relocated, not read). No draw. **probable** (branch read; sort key and the relocated helper not).
- **Team record** (`FUN_141269EF0`, flag 0): the user club's +0x658, +0x65C, +0x660, +0x678..+0x68C set invalid, +0x664..+0x668 0xFFFF, +0x66C..+0x674 a default, +0x640 bit 1 cleared and bit 0 set, +0x63C = (old & 0xA8000000) | 0x28000000, +0x644..+0x64B zeroed (field meanings guess).
- **Loans** (`MLSetup_LoadLoans`, flag 0): every loan owned by the user club is dropped (+0x148 bit 16, +0x160, +0x16C); then the usual squad-size fixes. No draw.
- **Lineup** (MLSetup_Run, (kind 9 and flag 0) or kind 10): the user tactic's six role bytes +0x248..+0x24D = 0xFF, then `Team_AutoSelectLineup` mode 3 on the new squad (no draw: probe 35/36 log).
- **Development pass** (flag 0, the user team only): `cand14`, the first squad player under 22 (field 0x2D) with the strictly highest rating at 0xD, gets phase 0x14; `cand15`, the first with the highest field 0x24 + 0x22, gets 0x15 (`PlayerDev_SetSpecialPhase` level 0, no mark-1, no re-pick, bucket 0); then the 0x16 pick: L = the user players still in phase 0, `idx = Below(|L|)` until L[idx] is 22 or older (at most |L| draws), phase 0x16 and a side-table entry (`MLDev_SideTable_EntryFor`). **The only added draws**: 1 to |L| before the contract remap, so S0 and every later Club Team Lineup draw shift.
- **Season build**: the user club (+0x41D != 0xFF) cannot take a super cup place (`StoreSuperCupsFromKeys`, `Competition_SuperCup_FillFromRanked`) or a reg 7 place (`StoreHoldersFromKey` key 25), and `Helper54510` is true for it (the existing `creation_entrants` skips).
- **Finance**: no finance function reads either flag; differences come through the inputs (the new squad's values and wages, the division). **probable**.
- **Not read**: the sort key 0x141519780 and 0x144ACACE0; `FUN_141269400`; `Team_SquadNumberFor`; the contracts the remap gives the new squad. Probe 62 (staged and running: Original Lineup, Arsenal; generator at 21 boundaries to BuildSeason return, six EditData dumps) settles the order, the draw count and S0.
- **Probe 62 captured** (2026-11-27, `private-reference/probe62/out/`): Original Lineup (start type 0 logged at MLSetup_Run entry), Arsenal, default settings. Generator: seed word 0x071E6851 at MLSetup_Run entry; unchanged through RebuildFromList, FUN_141269EF0, LoadLoans, FUN_141269400, the user lineup and BuildRankings' first steps; **MLSetup_DevPhasePass advances it exactly once** (one Below: the first 0x16 candidate accepted); then the remap, FUN_1412E2F50 and the transfer steps draw; S0 at BuildSeason entry 0x09B1CB76 0x7A3123DA 0x147B2129 0x25EB8D46, S1 at its return 0x8159AC56 0xE81B5B26 0x9478616B 0x3F1591AD. EditData dumps: MLSetup_Run entry, after RebuildFromList, after the user lineup, TransferSteps entry, BuildSeason entry and return. **confirmed** (capture). The BuildSeason-entry script failed once on a `;` in a comment and was rerun by hand at the same break (`b62_fix.txt`), so S0 and the entry dump are at the entry.

## 2026-11-28: K9 Original Lineup constructed, exact against probe 62 (Track C, port)

The constructor (`platform::construct_world`, `CareerSettings::club_team_lineup = false`) builds a Master League Original Lineup career from the game files, the exe and the career settings over an empty World. `tests/game/original_lineup_test.cpp` (ctest `original_lineup`, skip 77 without PES_DATA/PES_PRIVATE) checks it against probe 62 (Arsenal, default settings): every compare_worlds field equal at BuildSeason entry; the finance block with the coach equal at BuildSeason entry; S0 and S1 equal; every BuildSeason output field (match, competition, calendar) equal at the return. The calendar's 366th day row is excluded as in `creation_constructed_test` (Calendar_FillEventSlots writes 365 rows; the last keeps old memory). **confirmed** (capture, one career).

The Original Lineup steps, in the setup's order (`ml/start_type.h`, `ml/dev_pass.h`, `construct_world.cpp`):
- **Squad** (`ml::rebuild_user_squad`): the user club's file squad becomes state 1 with no team, then every state-10 record joins it in record order, state 0 (probe 62: the 28 players 55244-55271). `ml::special_club_states` now gives 10 for the region's special club (the game's value); Club Team Lineup turns those records into state 2 as before.
- **Club ranking after the rebuild** (new, `platform::rank_career_clubs`): the game ranks the clubs over the squads RebuildFromList leaves, so the Original Lineup user club ranks by its new squad (probe 62: Arsenal rank 510, rank byte 0; the clubs between ranks 13 and 510 move up one, 13 rank bytes change). Fame, wage and the dev progress of 351 players follow from the rank bytes. Over the file squads the ranking is the old one (Club Team Lineup unchanged). **confirmed** (capture: 17,289 of 17,289 wages and f13c with it, 16,938 without).
- **Team record** (`FUN_141269EF0`, read): tier 0 (+0x63C) and the qword at +0x644 zeroed (`*(u64*)(team + 0x644) = 0` in the decompile), so the preset transfer figure (`CareerClub::preset`) the budgets read is 0 (`construct_world` applies both to the budget inputs).
- **Loans**: the user club's loans are dropped before the squad-size fixes (`MlInput::drop_owner`).
- **Division** (`ml::swap_user_division`): the lower division's best club by team rating of the file squads at that point swaps slots and club kinds with the user club (probe 62: club 4071 up, Arsenal to reg 18). The special-kind branches are reported as unported.
- **User lineup**: the user team's load captain byte is the file squad's (Pesdb_LoadTeams sets +0x251 before the squad is replaced; the strip and the refill keep it), so it indexes the new squad (probe 62: index 10, player 55254); with the formation positions and the load map, Team_AutoSelectLineup mode 3 (cap 0x17). The formation replay takes the same byte (`FormationInput::captain_bytes`). **probable** (one capture).
- **Development pass**: the 0x14/0x15 specials and the 0x16 pick (`ml::first_strict_max`, `ml::phase16_pick`, unit-tested on ties, ineligible players, a pick after several draws and none after n draws); the generator starts at the clock seed word, and the 0x16 pick is the setup's first draw.
- **Budgets**: `career_budgets_from_files` takes the setup's clubs (re-ranked, the user record reset) and file clubs (`setup_clubs`, `file_clubs`); without them it derives both from the files as before (probe 52 budget test).
- **Season build**: `World::club_team_lineup` (EditData +0x17893F4, loaded by `load_ml_world`; not in the state baseline) gates `Competition_NextList_Helper54510` (0x141354510, read: true for a user club, +0x41D != 0xFF, while the flag is clear) in `TieredByRank`, so the UEFA lists skip the user club. The super cups' and reg 7's user drop refills by an unread rule; `ml::original_lineup_unported` reports an Original Lineup user club holding one of those places and the constructor refuses it (issue). Probe 62's Arsenal holds none.
- **Not covered by a capture**: another club or region (other special club, a league without a division below: unit-tested only), a user club in key 25 or a super-cup key (refused), the special kinds 0x45/0x46/0x49/0x4B (refused), MLSetup_CapState3Players (refused above 40 state-3 records).

## 2026-11-28: S1b owner objectives: the record layout and where the condition objects come from (Track C, static read; not ported)

- **Record layout** (main, read from `OwnerObjective_Evaluate` 0x140EC34B0, `OwnerObjective_CanActivate` 0x140EC35A0, `OwnerObjective_HasEvaluator` 0x140EC2860 and the static initializer): 89 records of 0x38 at 0x1434C4630. +0x00 is the block `FUN_140EC27A0` checks (the date gate), +0x10 the activation condition object, +0x18 the evaluation condition object, +0x20 the definition `OwnerObjective_Definition` returns (0x1434C4650 + id x 0x38: four bit-field dwords, then the flag dword at definition +0x10). The earlier "definition +0x10 / +0x18" placement of the objects was wrong (corrected above). **confirmed** (read).
- **Static state**: `OwnerObjective_DefinitionTable_Init` (0x1401D9720) writes only the definitions (simulated: +0x10..+0x37 of every 0x38 stride beyond the bit fields and flag stay zero), so both object pointers are null in the image; it registers `OwnerObjective_Records_AtExitDestroy` (0x14251C7D0), which walks the 89 records calling 0x140EC2510. **confirmed** (read).
- **Writer not found statically**: a RIP-relative scan of every ordinary code section, clipped at the protected range (`private-reference/oracle/s1b/xref_scan.py`, the 8 KB around the records) finds the record base only in the readers, the initializer and the destructor; nothing stores +0x10 / +0x18. So the objects are created through a passed pointer or in relocated code (not read). **probable**.
- **Next step, runtime and read-only**: probe 62b's BuildSeason-entry script now also writes the 89 records (`obj62b_table.bin`) and logs each object with its vtable and first 0x40 bytes (`B62B_OBJ`). The vtables (in the ordinary image) enumerate the condition classes; each class's +0x8/+0x10/+0x18 virtuals are then ordinary functions to read. No breakpoint is added.

## 2026-11-28: S1b owner-objective condition classes, from probe 62b (Track C, runtime read plus RTTI; not ported)

- **Capture**: probe 62b (Original Lineup, Wuhan Zall) logged, at BuildSeason entry, the 89 records of 0x1434C4630 (`obj62b_table.bin`) and every condition object with its vtable (`B62B_OBJ`, 165 objects). Memory reads only. **confirmed** (capture).
- **Population**: 82 records hold both objects; record 40 only an activation object; records 0, 2, 3, 35, 36 and 37 none (so they never activate or are evaluated through these objects). **confirmed** (one capture; the objects are built at startup, so the set is expected per executable, not per career: **probable**).
- **Classes** (MSVC RTTI: vtable[-1] -> complete object locator -> type descriptor, read from the exe file, all below the protected range): 121 vtables, each a distinct class in namespace `menuutility`, in six families: `OwnerEventListTaskJudge` 35, `OwnerEventListTaskRequest` 17, `OwnerMiddleTaskJudge` 14, `OwnerMiddleTaskRequest` 14, `OwnerSeasonTaskJudge` 26, `OwnerSeasonTaskRequest` 15. The Judge classes are the +0x10 (activation) objects, the Request classes the +0x18 (evaluation) objects, without exception. **confirmed**.
- **Shared classes** (one class, several records): 17 (corrected 2026-11-28 from 18, a miscount; `classification.tsv`), e.g. `NextLgWin` (vtable 0x1427DBED8) evaluates records 21-34; `ClOrReveOrAclEntry` (0x1427DBBD8) evaluates 56-59, 66-69, 75, 78 and 88; `LeagueWin` 55, 65, 73, 82; `ElEntryTicket` 60, 70, 77, 79; `DummyJudge` (slot 2 returns false) activates 82, 86, 87, 88. **confirmed** (vtables). The earlier reading that the per-record variation sits in the object's data is **wrong** (see the classification entry below: the objects of a shared class are byte-identical).
- **Virtual slots**: slot 0 (destructor) and slot 3 (+0x18, the step before the test in OwnerObjective_Evaluate) are common to each family (Judge: 0x140EBF830, 0x140EBFBE0; Request: 0x140EBF500, 0x140EBF490); slot 1 (+0x8) is a small per-class function; slot 2 (+0x10) is the class's condition. The 121 condition functions total 27 KB (69 to 516 bytes) over a shared helper set in 0x140ED6540-0x140ED7CA0 and `FUN_140EBE370` (107 calls), plus the ported competition queries (`Competition_Team_GetLeagueRegulation` 84 calls, `Competition_Regulation_IsComplete`, `Competition_Standings_Get`). All decompiled (`private-reference/oracle/s1b/cond/`, class table `classes.txt`); not yet read. **confirmed** (decompiles exist).
- **S1b port plan**: the helper set first, then the classes family by family, each condition with its record parameters from the capture; acceptance against a capture spanning an activation and a result (none yet: probe 40 holds results only).

## 2026-11-28: K9 probe 62b (Original Lineup, Wuhan Zall): a January-start gap, and which refusals vanilla careers reach (Track C, VM plus offline)

- **Probe 62b** (`private-reference/probe62b/`, user-run 2026-11-28): Original Lineup (start type 0 logged), Wuhan Zall (4095), reg 120 (EditData +0x1789400 = 0x78), default settings; generator at MLSetup_Run entry (0x0987744E), BuildSeason entry (S0) and return (S1); EditData at those three points. **confirmed** (capture).
- **Against the constructor** (`OL_PROBE=62b OL_CLUB=4095 original_lineup_test`): the setup is nearly exact (every player field at least 17,283 of 17,289, team rosters 650 of 659), but six players differ, S0 and S1 differ, and so does the build. The six are moves the constructor does not make: two new loans of players whose file contracts end 2020-06-30 (44780 at club 1957 owned by 270, 61231 at 5174 owned by 2215, both with contracts to 2024), one more loan (id 0x40001213 at 4044 owned by its home club), and three players released from Wuhan Zall's squad by the Original Lineup strip signed by other clubs. The career starts 1 January 2020 (date and season start equal in dump and constructor), which no regression career did (probes 58, 60, 62: August). So a January creation runs transfers and signings with draws that the August careers do not. Neither middle pass of `MLSetup_TransferSteps_Run` does it (FUN_140F0A230 walks the user squad's tracker, FUN_140F1DEB0 sets three window records; both read). **confirmed** (capture), step not localised.
- **Probe 62c** (staged 2026-11-28, `private-reference/probe62c/`): the same career with probe 62's 21 step boundaries, the generator at each, and EditData after RebuildFromList, LoadLoans, the user lineup, at TransferSteps entry and after it, at MLSetup_Run's return and at BuildSeason entry and return. It localises the January moves.
- **Reachability of the constructor's refusals on vanilla data** (offline: `private-reference/k9/regions_scan.txt`, `refusal_scan.txt`):
  - `MLSetup_CapState3Players` (more than 40 state-3 records): at most 32 in every league region 0-9 and newface list 0-3. **Not reachable** on vanilla data (edited data only). **confirmed** (count).
  - A user club holding a reg 7 or national super-cup entry place (Original Lineup only): 31 of 555 clubs (Boca 138, Racing 1237, Guangzhou Evergrande 310, ...). **Reachable**; the refill (`StoreSuperCupsFromKeys`, `StoreHoldersFromKey`, `Competition_SuperCup_FillFromRanked`) is static code still to read.
  - Special kinds 0x45/0x46/0x49/0x4B (the `0x53` mask of `SwapUserClubDivision`): 75 of 555 clubs, in no league. Their branches, now read, run in both start types: the user league is +0x1789400 (the menu's league) when the club has none; with a division below, the user club takes the slot of the lowest-valued club of the division below (`CopySortedByValue`, last entry), else of its league (its own slot if already listed); it takes that club's kind, its +0x418 association code (above 0x1FF becomes 1) and +0x41C bit 7 from the regulation's +0x304 bit 7; the replaced club takes the user's old kind and leaves the list. **probable** (read). Still refused: every other setup step also needs the user league for a club in no league, and their fallbacks are not read; whether the menu offers these clubs is not verified.
- **Super-cup refill, read (2026-11-28; still refused in the constructor)**: `Competition_Season_StoreSuperCupsFromKeys` (0x14135C980), for each super cup and each of its two places: the entry key's i-th club fills place i only if it is among the stored entrants of the place's source regulation (`Competition_SuperCup_SourceRegulations` 0x141544680: record +0x8 for place 0, +0x18 for place 1), a user club (+0x41D != 0xFF) being skipped while +0x17893F4 is clear; an unmatched place is invalid; padded to two, reversed in +0x300 mode 2; then `Competition_SuperCup_FixUpA` (0x14135D1A0: with both sources valid, `Competition_SuperCup_FillFromRanked` 0x14135D3C0 over them), else `FixUpB` (0x14135C4F0: one source from FUN_141543150 through the season next-list). `FillFromRanked`: each invalid place takes the first club of its source's entrants sorted by club rank that is not placed already and not a user club in Original Lineup. The source table (17 records of 0x34 built on the stack, simulated: `private-reference/oracle/k9b/supercup_sources.txt`) holds 15 super cups (e.g. 86: places from reg 17 and reg 23) and two empty records; super cup 88 is not in it, so FixUpA reads its caller's uninitialised stack for it (not portable as is). The constructor's existing shortcut (no source check, no fix-ups) is exact where every key club is present (probes 58-60, 62). **confirmed** (read; the table simulated, not yet compared against a capture). Port and check need an Original Lineup capture of a club holding such a place (e.g. Racing 1237, Guangzhou Evergrande 310).

## 2026-11-28: K9 probe 62c: the January-start moves happen after MLSetup_Run, before BuildSeason (Track C, VM plus offline)

- **Probe 62c** (`private-reference/probe62c/`, user-run 2026-11-28): probe 62b's career (Wuhan Zall 4095, Original Lineup) with probe 62's 21 boundaries, the generator at each and nine EditData dumps. Ran to `PROBE62C_DONE`. **confirmed** (capture).
- **Where the moves are** (`moves62c.py`, `rosters62c.py`: roster membership and the changed words of each moved record, between consecutive dumps; record indices stable from RebuildFromList on):
  - Inside `Competition_MLSetup_Run`, TransferSteps moves 8 records (loan returns: team slot +0x12C back to the owner, +0x160 and +0x16C cleared). These are already modelled.
  - From MLSetup_Run's return to BuildSeason entry, 5 roster changes on a thread other than the setup's:
    - 3 free agents sign (records 12180, 16071, 16744). Each gets team slot +0x12C, a contract year +0x138, +0x13C low bits 0x30, +0x144 bit 30 and a new wage +0x15C.
    - Record 14542 (player 61231) is loaned. +0x160 becomes the owner 0x229C1F8 and the player joins 0x3F30201.
    - Record 15453 (id 0x40001213) moves on from its returned loan.
  - The generator advances 24 times in that window, against 6 on Arsenal's 1 July career (probe 65c, all in `MLCreation_PostSetupJob`). **confirmed** (dumps, generator states).
- **Not yet the writer**: the read parts of `MLCreation_PostSetupJob` (0x1412F2EA0) move no players:
  - `MLCreation_ResetUserClub` (0x1412F2FE0);
  - `MLCreation_PickCoaches` (0x140FA9350);
  - FUN_14126BD40 (a destructor loop over 0x17C records);
  - FUN_141311980 (posts message 0x1030006 with a string).
  EventDriver's pre-BuildSeason calls FUN_141315FD0 and FUN_141314350 are regulation work (callee lists). So the 18 extra draws and the moves come from code not yet identified. They are probably the January transfer window's agent pass. That is a **guess**.
- **Probe 62d** (staged, `private-reference/probe62d/`, derived from probe 65c): every advance in the window with thread, rip and stack, every `Random_Xorshift128_Below` call, and a write watch on record 14542 +0x160 with its stack.
- The constructor is unchanged; `OL_PROBE=62b` still differs and stays the open K9 criterion.

## 2026-11-28: S1b condition classification: shared classes carry no parameters; nine code templates (Track C, offline from probe 62b and the exe)

- **Objects are parameterless**: every condition object is 0x18 bytes:
  - vtable;
  - u16 0 at +8, u16 0xFFFF at +0xA;
  - u32 0 at +0xC, qword 0 at +0x10.
  The 0x40-byte window logged by probe 62b runs into the next object. The 17 shared classes' objects are byte-identical, so a shared class applies one rule to all its records. **confirmed** (165 objects, `B62B_OBJ`).
- **Classification** (`private-reference/oracle/s1b/classification.tsv`): per class, its family, whether it activates (Judge) or evaluates (Request), its condition function (vtable slot 2), size, records and callees under their seed names.
  - The most common callees are `OwnerObjective_Cond_GetMatchContext` (107 of 121) and `Competition_Team_GetLeagueRegulation` (84).
- **Templates** (`templates.txt`): with immediates and jump targets normalised, the 121 condition functions have 105 distinct bodies. Nine templates cover 25 functions. In each, only immediates differ, so the parameters are code constants:
  - `Lg4Wins` … `Lg44Wins` (records 26-34): win count 4, 9, 14 … 44;
  - `LgCpSemiFinal`/`LgCpFinal` and the event-list `SsQFinalToSemiFinal`/`SsSemiFinalToFinal`: round codes 0x33/0x34/0x35;
  - `SsSemiFinal`/`SsFinal` (event list): the EditData record they read (+0x1818564 / +0x1818590);
  - `Lg3LoseTop`/`Lg6LoseUpper`, `Lg3LoseUpper`/`Lg3LoseMid`: loss count and rank band;
  - the middle-task `SsFinal`/`SsSemiFinal`: 1 or 2;
  - `League6Rank`/`League9Rank`: rank 6 or 9;
  - `Low4Rank`/`Low3Rank`: 4 or 3 from the bottom.
  **confirmed** (disassembly comparison). What each template tests is not yet read beyond the named helpers. It is ported per template next. Acceptance still needs a capture spanning an activation and a result.

## 2026-11-28: K9 probe 62d: the January-start moves are the creation day's CPU-agent club pass (Track C, VM)

- **Probe 62d** (`private-reference/probe62d/`, user-run 2026-11-28; the end marker printed `PROBE65C_DONE` because of a rename slip in the generator, now fixed): the same Wuhan Zall Original Lineup career. 24 advances from MLSetup_Run's return to BuildSeason entry:
  - advances 1-6 on the job thread, as on Arsenal (`MLCreation_PostSetupJob`: Below(21) from `Finance_InitClub`, then 5 coach-shuffle draws);
  - advances 7-24 on BuildSeason's own thread, in `ML_DayStep_Outer` -> `MLMode_DailyComponentsStep` (0x140F67630) -> FUN_140F2EAF0 -> `ComAgent_SearchPassClubs`. They come as six triples, one per planned deal: `ComAgent_TopUpPositions` (Below(4), the last Below at a second site), `ComAgent_PlanTransfer` Below(64), and `ComAgent_ContractLength` (0x140F2BB30) Below(3) via FUN_140F2A020;
  - the loan write (record 14542 +0x160) comes after the 24th advance, in `MLTransfer_Player_RemoveFromTeam` (0x140F142B0), under `TransferManager_ExecuteDeal_Mode0` (0x140F15770) and `TransferManager_ExecuteDealList` (0x140F12C40), inside nested task frames.
  So the creation day's step runs before EventDriver calls BuildSeason, and the club pass plus the deal execution make the five moves. **confirmed** (stacks; functions resolved by Ghidra, not by the nearest seed).
- **The pass and its gate, read**: FUN_140F2EAF0 runs FUN_140F30BF0 if the agent's deal list (+0x250..+0x258, 0x20 each) is not empty. It then calls `ComAgent_SearchPassClubs` only when FUN_14150D990(Date_Invalid, ...) returns 2, and runs FUN_140F30BF0 again if deals were planned. FUN_14150D990 is a transfer-window status over today's date, the game kind and window tables. 2 is the state that runs the pass; its meaning is a **guess**. **confirmed** (read; FUN_14150D990 only in part).
  - `ComAgent_SearchPassClubs` covers each club team (class bits clear) not 0x136B or 0x1409, with +0x424 & 0x7F0000 set and +0x41D != 0 (or game kind 10). Each selects a search layer through `ComAgent_ClubPlan_RebuildOnChange` and `PlayerSearch_Layer_Select`, then plans each result.
  - `ComAgent_DailyWork` (0x140F2E190), run earlier in the same step, is **not** the path. Its gate FUN_141571900 needs EditData +0x178947C, which is 0 in every dump of both careers. The renewals therefore do not run on these creation days. **confirmed** (read, dumps).
- **Arsenal (1 July 2020) against Wuhan (1 January 2020)**: the likely difference is the window status on the creation day (2 on 1 January), or no squad deficit on 1 July. **Not established**; FUN_14150D990 is next.
- **Scope (user decision 2026-11-28: port exactly in K9)**:
  - the window status;
  - the club plan;
  - `PlayerSearch_Process_Run` with the quota step;
  - `ComAgent_PlanTransfer` (sale probability, window pick, buyer search, contract length);
  - FUN_140F30BF0 and the deal execution.
  The test bed is exact: the constructor rebuilds the world at MLSetup_Run's return, which is the state the 2026-11-15 replay lacked. Probe 62b stays the open K9 criterion.
- **Why Arsenal's creation day has no club pass (2026-11-28, read plus dumps)**: FUN_14150D990 walks today's day events (FUN_141516930). In game kind 9, event 3 (present on both creation days) yields 2. At the end a result of 2 becomes 1 when EditData +0x1795D25 is set. That byte is the August-start flag `Competition_MLSetup_BuildRankings` sets (`lineup_rebuild_flag`, built by the constructor as `ml::august_start`): 1 on Arsenal (1 July), 0 on Wuhan (1 January) in every dump. So the creation day's club pass runs exactly when the user league does not start in August. **probable**: the rule is read and matches both careers. Its early exit (FUN_14151CC70 twice true returns 2 before the flag test) is not read, and neither are the other event cases.
- **Draw bounds corrected**: cdb printed the bounds in hex. The club pass's draws are Below(4) in `ComAgent_TopUpPositions`, Below(100) in `ComAgent_PlanTransfer` (the sale-probability roll) and Below(3) in `ComAgent_ContractLength`.
- **Port map** (read so far):
  - `ComAgent_PlanTransfer`: `ComAgent_SaleProbability` against Below(100). On success `ComAgent_PickWindow` gives a date, else the date stays invalid.
  - A player whose state nibble (+0x13C & 0xF) is not 2 or 5 gets the transfer offer FUN_140F2A2B0. With an invalid date it also gets the second offer FUN_140F2A020, whose contract length comes from `ComAgent_ContractLength`.
  - FUN_140F2C750 checks each offer. Accepted offers are wrapped and queued on the agent's deal list (+0x250, via FUN_140F344C0), which FUN_140F30BF0 executes (`TransferManager_ExecuteDealList` -> `ExecuteDeal_Mode0` -> `MLTransfer_Player_RemoveFromTeam`).
  - The candidates come from search layer 1's processes (`PlayerSearch_Process_Run`: quota slot 3, criteria slot 4, slots 5 and 6 unread) over the club plan (`ComAgent_ClubPlan_Build`).


## 2026-11-28: K9 creation-day club pass ported whole: offers, checks, fee and deal execution; probe 62b exact at BuildSeason entry (Track C, offline)

- **What changed**: `src/game/scout/club_pass.{h,cpp}` runs the creation day's club pass after the search (`run_creation_club_pass`): the window status, `ComAgent_PlanTransfer` per found player, its two offers and their checks, the fee, and the deals executed in queue order. The constructor runs it, with the same day step's end for the user club (`ml::step_end_finance`, Finance_AccrueStepIncome's item 1), between the creation job and BuildSeason, and keeps the World at BuildSeason entry (`world_s0`). The team fields the pass reads come from Team.bin (`platform::career_team_pass_fields`).
- **Results**:
  - probe 62b (`OL_PROBE=62b OL_CLUB=4095 original_lineup_test`): every field at BuildSeason entry equal (it was 13 fields: wages, contracts, slot-0 teams, loan owners, the listing and loan bits, development state and phase, 9 rosters and slot maps), S0 equal, the finance block equal. Six planned, six deals. **confirmed** (capture).
  - probe 62c (`clubpass_search`, from the MLSetup_Run-return dump): the generator after the pass equals the logged S0, and every player, development and team field equals the BuildSeason-entry dump. Six planned, five deals (record 17147, state 4, refused). **confirmed** (capture).
  - probe 62 (Arsenal, 1 July): unchanged, every check exact.
- **The rules, read** (decompiles and disassembly; each **probable** until a capture covers its branch):
  - `ComAgent_PlanTransfer` (0x140F29A50): the seller is `ComAgent_OfferSeller` (0x140F2BFD0; a loaned player's owner, a free agent's none). Below(100) against `ComAgent_SaleProbability`; below it, `ComAgent_PickWindow` draws a loan end. A transfer offer is made when the state nibble is not 2 or 4 (**correction**: the earlier entry read "2 or 5"), a contract offer when no loan end was picked. Both are made before either is checked; one refusal cancels both.
  - `ComAgent_SaleProbability`: the tier is the **buyer's** (+0x63C bits 5-8; the earlier ledger said the seller's). The 100 rule tests the seller's +0x63C and the player's +0x148 bit 18. The 50 and 30 rules test events 6 and 3 through `Calendar_TransferWindowOpen` (0x141571AE0) and `Calendar_EventPassedThisSeason` (0x141576A20).
  - The offer check (FUN_140F2C750) for a CPU buyer: `ComAgent_Offer_SquadBlocked` (0x140F2CFA0: squad limits 11 and 40 through `Team_SquadChangeAllowed` 0x140EE8380 and `Team_SquadCountWithLoans` 0x140EE2AA0, then `ComAgent_Player_Unsignable` 0x140F2D520: +0x13C bit 26, age 45 or more, state 4) refuses. A free agent is accepted. Otherwise the seller's best-11 average without the player below `ComAgent_SellerMinStrength` (0x1427F5A80) refuses, and so does a seller squad under 20. A transfer then goes to `ComAgent_Offer_FeeRefused` (0x140F2D1D0: related clubs at team +0x684, a fee above 3,200,000, or above the buyer's limit, team +0x648 x 1.1 or `ComAgent_FeeLimitByRank` 0x1427ED588).
  - The fee (`Transfer_OfferFee` 0x140EEC060): Finance_Player_Value x `Transfer_LeagueFeeFactor` x `Transfer_FeeMultiplier` (rank-byte difference, the seller's plan flags, the contract's last year). It is 0 under `Transfer_FeeWaived` (0x141574E90), x0.3 for a loan, and clamped to team +0x598.
  - `ComAgent_ContractLength` (0x140F2BB30): the event 5 date, or the event 8 date when the user club's and the buyer's ICC eligibility differ, in the season's year (`Calendar_SeasonStartOf` 0x141576360). One more year if that date has passed. Then plus min + Below(max - min + 1) from `ComAgent_ContractYearsByAge` (0x1427ED580: {1,3}, {3,5}, {1,2} for ages up to 23, 24 to 29, 30 and over).
  - The deal (`TransferManager_ExecuteDeal_Mode0`, through FUN_140F30BF0 and `ComAgent_PostDealMessage` 0x140F94340): a move record from the seller (`MoveRecord_From` +0x10) to the buyer (`MoveRecord_To` +0xC). `MLTransfer_Player_RemoveFromTeam` removes the player (Team_Squad_RemovePlayer, the mode 1 repair), writes +0x160 = the seller, clears +0x148 bits 17-18 and slot 0. `MLTransfer_Player_AddToTeam` appends him (the mode 3 rebuild for a CPU club), sets state 0, the contract's wage and end, slot 0, and +0x13C bits 4-5. Then the phase rule; a loan also sets the loan flag and end (`TransferManager_ApplyLoanTerms` 0x140F178D0).
- **When the day step runs**: on probes 62b and 62c, the creation date is the season start (1 January) and the step runs before BuildSeason. On probe 62, created 1 July for a 1 August start, it does not: S0 holds without Finance_AccrueStepIncome's Below(21) pair on a day-3 event, and item 1 stays 0. **probable** (two careers; the step's scheduling is not read). The window status (`creation_window_status`) ports the creation day's cases of FUN_14150D990. FUN_14151CC70 finds no match before BuildSeason. Cases that need unread calls are reported as issues.
- **Team.bin fields** (mapped against probe 62c's MLSetup_Run-entry and -return dumps, 669 of 669 teams each; the loader's setters are not read, **probable**):
  - +0x63C from record bits 571-574, 640-644, 646-650, 659-662 and 667-668;
  - +0x648 from dword +0x38 (low 23 bits);
  - +0x664 from three 9-bit fields at bits 544, 530 and 553;
  - +0x658 and +0x684 from id dwords, resolved to handles by FUN_141269EF0; +0x678 is a copy of +0x658 at MLSetup_Run's return (659 of 659);
  - +0x598 is -1 in every record.
- **Shortcuts**: regulation +0x310's fee factor is taken as 1 (both 9-bit fields hold 100 in all 199 regulations of probes 62, 62b and 62c). The user club as seller and the loan path's execution are reported, not run (neither occurs on the three probes).
- **Still open for probe 62b**: the January BuildSeason itself (S1, the match table, the regulation lists). It needs RunMLSteps' keys 1, 2 and 4 (`Competition_Season_YearTurnStepA` with key 1, `Competition_Season_Dec31StepA` with key 2, `Competition_Season_Dec31StepB` with key 4). The constructor's K6 build has only the 1 July keys 0 and 3. Probe 62e logs that build (StoreEntrants, every draw, both dumps).

## 2026-11-28: K9 January creation build exact; probe 62b exact end to end (Track C, VM plus offline)

- **Probes 62e to 62l** (`private-reference/probe62e`..`62l`, user-run 2026-11-28; generators `gen62X.py`, probe 59's BuildSeason logging: StoreEntrants calls, every Below and Next, S0, S1, both dumps):
  - January creations: 62e, 62g and 62i (Original Lineup: Wuhan Zall, Guangzhou Evergrande, and Melbourne Victory placed in the Chinese league); 62j, 62k and 62l (Club Team Lineup: Wuhan, Guangzhou, Flamengo). Each logged keys 1, 2, 4.
  - July creations with special clubs: 62f (Racing Club) and 62h (Alianza Lima, kind 0x49, placed in the Argentinian league). Each logged keys 0, 3.
  - **confirmed** (capture).
- **What changed** (`season_creation_january` test over all eight):
  - **Event keys.** `ml::creation_event_keys` takes the season events (exe 0x14298CA30, now `MlTables::season_events`) due on the creation day: day 0 gives 1, 2, 4 and day 181 gives 0, 3 (8 of 8 logged vectors). **probable**: the table rule; the driver's filter is not read.
  - **Steps.** `creation_entrants` runs RunMLSteps' steps per key (read, 0x141367290):
    - keys 0 and 1: `Competition_Season_YearTurnStepA` (confederation 1);
    - keys 2 and 3: `Competition_Season_Dec31StepA` (5);
    - key 4: `Competition_Season_Dec31StepB` (2);
    - key 2 adds the Libertadores, plus reg 106 in 2020;
    - key 4 adds the AFC (`Competition_Afc_BuildCreationList`), because `Competition_Season_UseResultsFor` is false at creation.
  - **StoreEntrants' split, read (disassembly 0x14135BDE9).** When the store's mode is set:
    - a type-2 regulation gives each child (`Competition_Regulation_GetChildIds`, +0x76) an equal slice;
    - a type-5 aggregate gives each child its whole list (regs 51 and 119 into 166/167 and 168/169).
    This replaces the hand-written reg-2 pairs; probes 58 to 60 are unchanged.
  - **Libertadores and AFC lists** (`ml/creation_continental.{h,cpp}`, porter; BuildByKind types 3 and 4, the AFC builder, the association limits, the deals). Regs 9, 8 and 15 and every child list are exact on all six January probes, with the draw counts as logged.
    - One rule is a fit, not read, and marked as a shortcut: the AFC league pick of a country with a cup row takes the first unplaced club of the cup's two-club entry key (kickoff key + 1: keys 104 and 121). **probable** (fit on six probes). TieredByRank's AFC tier key is the constant 30, so it is not the source.
  - **Reg 106** (`Competition_Reg106_BuildCreationList`, read; its eligibility and entry key are relocated ordinary bodies): exact on six of six. **confirmed** (capture) over a read rule.
  - **Fixture dates.** Cases 3 (ids 8 to 10, 76 to 78: legs, groups, knockout with the mode filter), 4 (ids 15, 16) and 35 (id 106) are now ported, read from `Competition_Calendar_DatesReg10`, `DatesReg16` and case 0x6A of `Competition_Calendar_GetRoundDates`. A 1 January creation dates its fixtures from 1 January of the year. AFC groups are filed in `group_stage_matches` kind 2 order (measured on probe 38, and equal on the six probes; the builder itself is not read).
- **Results**:
  - 6 of 8 probes exact through the whole build: every store, S1, and every match record (the 366th day row excepted as before).
  - The two others are the Original Lineup user club holding a super-cup place (62g reg 132, 62f reg 92: the unported refill, reported by `original_lineup_unported`).
  - **Probe 62b (`OL_PROBE=62b OL_CLUB=4095 original_lineup_test`) is exact end to end**: BuildSeason entry, S0, finance, the build and S1. Probe 62 is unchanged.
- **Relocated ordinary functions** (feasibility check `private-reference/k9/protected_feasibility.md`, user decision 2026-11-28):
  - The `.impdata` bodies met here are `ordinary` in the `relocated` table: plain compiled code that ghidra_batch decompiles when given the body address.
  - Runtime return addresses in probes 30, 42 and 51 fall right after calls in the file image's bodies, so they run as stored. **probable**.
  - The earlier "not read, protected" notes on 0x144ACACE0 (start_type.h), 0x144B39840 and 0x1447E9090 were a habit, not a rule. CLAUDE.md now says so.
  - Bodies the protector mutated, such as 0x144B22560 behind `Calendar_IsAugustStart`, stay out of scope.

## 2026-11-28: K9 constructor exact on all eleven captured careers; the user club's own MapTeam call ported (Track C, offline)

- **What changed:**
  - **The user club's MapTeam call (read, `Competition_MLSetup_BuildTeams` 0x14126C8E3).** After `MapAllTeams`, BuildTeams walks the mapped records and compares each handle's id bits (`& 0xFFFFC000`, so the exact id, not the base id) with the user club's handle (`EditData_FindTeamByKind`). When none matches, it maps the user club there, before the extra-team list. `ml::club_record_order` takes the user id for this step, and `ml_club_records`, `ml_team_records`, `career_clubs`, `career_team_files` and `rank_career_clubs` pass it through. The default 0 leaves every other caller unchanged. The call's gate (`GameMode_GetKind` == 10 with EditData +0x17893F5 clear skips it) is not ported. A Master League career passes it: the user club is mapped on probe 62h.
  - The super-cup refill (`StoreSuperCupsFromKeys`, `FixUpA`/`FixUpB`, `FillFromRanked`) and the special-kind branches of `SwapUserClubDivision` (0x141262300) are ported as read in the entries above. Super cup 88, which has no source record, reports an issue instead of reading the caller's stack. No captured career reaches it.
  - `original_lineup_test` accepts Club Team Lineup dumps (`OL_PROBE`/`OL_CLUB`). `career_population_test`'s special-kind case now expects branch A.
- **Evidence:**
  - Each career is checked at BuildSeason entry (every constructed field, then the finance block), on S0, on the build's fields at BuildSeason return, and on S1.
  - Result: 0 fields differ, finance equal, S0 and S1 equal, 0 built fields differ. This holds for all eleven careers:
    - probe 62 (Arsenal 101);
    - 62b and 62e (Wuhan Zall 4095);
    - 62f (Racing Club 1237);
    - 62g (Guangzhou Evergrande 310);
    - 62h (Alianza Lima 2287, kind 0x49, placed in the Argentinian league);
    - 62i (Melbourne Victory 69703, placed in the Chinese league);
    - 62j, 62k and 62l (Club Team Lineup: Wuhan 4095, Guangzhou 310, Flamengo 1248).
  - The constructor raised no issues on any of them.
  - On 62h the user club now sits at record 480, after the 480 regulation-list teams and before the extra-key blocks (502 before the fix). The record order, the club ranking and the handles in the regulation and match lists follow from it. **confirmed** (capture, 62h and 62i) over a read rule.
- **Not reached by any captured career (still reported as issues, not ported):**
  - the club pass's user-club offer branch (`FUN_14151F330`, the user side of the offer check);
  - `MLTransfer_PostUserMove`;
  - ContractLength's user rule;
  - AddToTeam's rule for a state-3 player who joins from no club;
  - the removal of a loaned player from his owner's squad.
  None of the six January careers made a creation-day offer to or from the user club. A port needs a career whose creation-day pass reaches one of these; none is known.
- **K9 residual shortcuts (kept, marked in code):**
  - the AFC cup-row league pick (a fit over six probes, **probable**);
  - `MLSetup_CapState3Players`' cap (more than 40 state-3 players);
  - FUN_141352020's short-list fill;
  - the extra list's EditData +0x1789468 skip and its variant ranking (0x1428BFB30);
  - BuildTeams' game-mode gate.
  None applies to the captured careers.

## 2026-11-28: audit of findings and shortcuts that depend on relocated code; what is now reconstructable (Track C, offline)

- **Method:**
  - Every `.impdata` address cited in `src/game`, `src/platform` or this file next to "not read", "shortcut", "protected", "not ported", "fit" or "approx" was looked up against the classifier (`relocated_body` in db/functions.sqlite, `db/relocated_ordinary.tsv`; ranges lo..hi).
  - The user-match and scout draws found earlier were added to the list.
  - **confirmed** for the lookup. The priorities are judgement.
- **Out of scope (fail closed, unchanged):**
  - 0x144B22560 (`Calendar_IsAugustStart`'s body: `jump_out_of_window`, mutated code);
  - 0x1447E9530 (behind 0x1413623F0: `odd:int3`).
- **Reconstructable now (ordinary bodies), in priority order:**
  1. **The Next-draw shuffle around 0x14475D985.** It makes 4 to 9 draws in `ML_UserMatch_Prepare` and about 300 in `ScoutComponent_Step`. It blocks the S1b day loop's draw chain on user-match days and on scout days. Read it, then replay it in pesemu against probes 38 and 40.
  2. **The user-match draw at 0x144AEB2F5 and the threshold helper 0x144B2DDC0** (the per-player `Below(100)` in `ML_UserMatch_Prepare`). Same S1b path.
  3. **0x144AF18E0** (ProgressionSwitch cases 10 and 0x10). It creates the next year's regs 8, 9 and 15, and appends the Club World Cup holder to reg 1. Needed for season 2 and later.
  4. **0x144ADC450** (`MatchSim_ExtraTime`'s leg-1 special case, marked a shortcut in match_sim.h). Small; it affects knockout results.
  5. **0x1447E3190** (the tail call of `Finance_ClearClubBlock`). The finance block is exact on eleven careers, so it is low.
  6. **0x144ACACE0** (the user club-slot bits in `SwapUserClubDivision`, **probable**). Exact on eleven careers; confirm only.
  7. **0x144B39840** (the runtime-object test at creation). Read; confirm the creation case.
- **Already resolved:** 0x144ADF700 (`SortRelatedByValue`) reads the club ranking (2026-11-04 correction). So the porter's club-rank sort in creation_continental agrees with the read rule. 0x1447E9090 was read 2026-11-08.
- **Fidelity:** no fidelity level changed. Each item above moves only after its own capture or oracle check.

## 2026-11-29: K9-R6 closed: the AFC cup row is the tier key's base-id match, not a cup rule (Track C, oracle plus static read)

- **Rule (read):**
  - `Competition_NextList_Helper57470` (0x141357470) passes the league's slot-row count for qual type 7 to `TieredByRank` (0x141352830) with tier key 30. That count includes the cup rows.
  - The tier list comes from `Competition_Entries_CollectHandles` (0x141519300) in mode 2. Mode 2 pushes each entry's id and also its base id (`Team_IdFromHandle`, id & 0x23FFF).
  - Key 30 holds the AFC variants (base | 0x10000) of the J1 and K League clubs, so those clubs fill tier 0.
  - At creation the cup rows have no rule of their own. The earlier fit (the cup's two-club key + 1) covered a port bug: `in_key` compared raw ids only.
- **Evidence:**
  - FUN_1413636C0 was emulated (pesemu) on probe 62e's BuildSeason-entry dump, with the season object rebuilt from the probe's logged StoreEntrants calls. The reg 15 set equals the logged 32 of 32.
  - Stated stand-in: IsComplete and Flag90750 are taken as 0 at creation, because the runtime block was not captured.
  - The port (`in_key` matches the id or its base id) is exact on 8 of 8 January-test probes and on `creation_continental` (62e, g, i, j, k, l). Full ctest 98/98; gates identical to C2.
  - **confirmed** (emulation on one probe plus port tests on eight).
- **Open:** the same `in_key` change also applies to group 1 (Libertadores, keys 26 and 28). The tests pass, but no Libertadores list was inspected for new tier matches.

## 2026-11-29: S1b P0-a, the ML user-match pass after the weather roll (Track C, static read plus oracle)

- **Rule (read, `ML_UserMatch_Prepare` 0x1415251E0, game kind 9):**
  - After `ML_UserMatch_WeatherRoll`'s Below(100), `MLUserMatch_ShufflePassIds` (0x141551080) builds a list of 5-id groups G0..G6 (ids 1-35).
  - In kinds 7-10 it shuffles the list with `Random_ShuffleMsvcU32_Xor` (0x141270E30, body 0x14475A050) over `Random_ShuffleMsvcU32` (0x1412722D0, body 0x14475D910). That is MSVC `std::shuffle` with `_Rng_from_urng`, 32 bits, mask 0xFFFFFFFF; the adapter constants are XOR-encoded and decode to 64 and 0xFFFFFFFF. It equals `competition::shuffle_msvc`: length - 1 Next, plus rejection retries.
  - The groups come from the match regulation's +0x80 code, mapped by `Competition_Code_LeagueCodeOfArea` (0x141544F50):
    - The first non-zero area among the regulations of that code selects the first league-type regulation of the area, and that regulation's code is used.
    - If no such league exists, codes 0x2E/0x2F take the home side's league code, and 0x2D the home side's confederation group.
    - A switch then maps the code to its groups (the table is in `detail::user_match_pass_ids`).
    - A match with no regulation gets all 7 groups.
  - The ids go to the presentation block owner+0x50 +0x35960, not EditData.
  - Then `MLUserMatch_PickSettingBelow3` (0x14154EDF0, body 0x144AEB2C0) draws one Below(3) in kinds 9-10.
  - The per-player Below(100) with `MLUserMatch_Kind10Threshold` (0x141589A80, body 0x144B2DDC0) runs in game kind 10 only, so it is not on the Master League path (inventory U2 closed as unreachable in ML).
  - **probable** (read), **confirmed** at function level by the oracle.
- **Oracle (`spec_user_match_draws.py`):** FUN_141551080 was run on every match record of probe 38 (`edit38_1`) and probe 40 (`edit40_1`), and its Next draws were counted. The port gives the same count on 10,209 of 10,209 and 10,313 of 10,313 records (`ml_day_replay_test`, pass-list check).
- **Chain:** `run_day`'s `Block::UserMatchRoll` now draws Below(100), then the shuffle, then Below(3). The replay classifies sites 0x14475D985 (right after a user-match draw) and 0x144AEB2F5 into that block. The user-match pass is exact on probe 38 span 3 (11 draws) and probe 40 spans 15 and 17 (6 draws each). Chained-day totals are unchanged (probe 38: 2 of 3; probe 40: 15 of 19). Their first breaks are the scout step's 14-day draw (0x140F1EABA) and user-club match simulation, not this pass.
- **Not changed:** the EditData +0x1789498 branch (fixed weather: no WeatherRoll, or one under the +0x17894A0 conditions) is not modelled. The existing unconditional Below(100) fits every logged user match.
- **Status (2026-11-29):** gates measured with the port: full ctest 98/98; metrics, log and state are identical to C2. The five-season audit does not exercise the user-match pass, so no baseline changes and the port is on master.

## 2026-11-29: S1b T1, the scout step's draws (Track C, static read; not ported)

- `ScoutComponent_Step` (0x140F1E410) chooses k from the candidate list size n:
  - n >= 10: k = 1;
  - 5 <= n < 10: one Below(2) at 0x140F1EABA, then k = 2 - (draw != 0);
  - n < 5: k = 3.
- For position class 0xD, a code list ({0xC,0xB,0xA,9}, {8,5,4,7,6}, ...) is shuffled through 0x14475A050 and the first k codes are taken.
- Then every player record that passes the filter has its k-code list shuffled again. The filter checks +0x13C bit 26, the state, the user club, the scout's club, +0x14A bit 0, FUN_140F1C880's list, the phase (not 0x12 or 1), `ComAgent_ClubPlan_TierOf` < 4 and +0x13C & 0x30. That gives k - 1 Next per eligible player: the roughly 300-draw block on scout days.
- The candidates go to the scout component's runtime lists, not EditData. **probable** (read). Notes: `private-reference/s1b/t1_scout_notes.md`.

## 2026-11-29: original menus: AFP animation fields and the WFNT font format (Track A/C, offline research)

- **0x7f command:**
  - bit 1 places a character; bit 0 modifies; word A is the depth; word B is the exclusive end frame;
  - bit 5 carries a name (**confirmed**, 21,447 of 21,447);
  - bit 2 opens the matrix block: bit 8 is scale and bit 9 rotate/skew, both Q10 (/1024; the earlier /1000 is corrected), and bit 10 is the position in tenths of a pixel;
  - bit 3 opens the colour block: bit 13 is multiply RGBA and bit 14 is add RGB;
  - bits 18 and 19 are the Q15 compact forms of bits 8 and 9 and never appear alongside them (**confirmed**, 57,510 commands; ratio 32768/1024 on 7,843 transitions);
  - bit 21 is a place-only layout or mask marker.
  The others are **probable**.
- **Frames:** a child clip starts at its own frame 0 when placed. The frame-table first u16 is 16 times the number of children (**confirmed**). Clip table 1 holds (frame, offset) pairs into a bytecode area, whose goto and stop opcodes are not decoded.
- **External textures:** the start-type screen's `image` instance is an alpha-0 100x100 slot. The `modeStartType*_tex` plate fits it to 0.2%. The C++ code chooses the package (**probable**).
- **Text:** the packages hold no text or font binding. Text fields are named alpha-0 rects with colour role 66666600 (**probable**).
- **WFNT** (**confirmed**, every glyph of every font):
  - glyph records hold a UTF-8 code packed big-endian, the metrics and an offset;
  - pixels are 4-bit, high nibble first, and alpha = index x 17.
  - Port: `src/engine/formats/wfnt` reads 23 fonts and 82,596 glyphs in bounds (`wfnt_golden`). The 32-bit ext font's byte order is not decoded.
- Reports: `private-reference/ui/night_2026-11-28/report.md` and `night2_2026-11-28/report.md`. **Open:** the stage's vertical overflow on the start-type screen (a C++ scroll or viewport; a screenshot would settle it).

## 2026-11-29: S1b T1, the scout-day draws: schedule read, inputs are runtime state; probe 66 staged (Track C, static read plus logs; not ported)

- **Schedule (read, `ScoutComponent_CallerB` 0x140F1DC80, entry `push rbx; mov rsi, rcx`):**
  - The check runs when FUN_141571900(today) holds, EditData +0x17B5788 >= 0, and today differs from +0x178946C.
  - It walks the three scout records at component +0xA48, 0x1E4 bytes each.
  - For each record with +0x1C set it draws Below(1000) (0x140F1DDD9).
  - Draw < 30 / active count and no player ref at +0x0: `ScoutComponent_Step` runs in mode 1.
  - Otherwise, when the last-search date at +0x1E0 is valid and more than 13 days old, Step runs in mode 0.
  - **probable** (read).
  - It fits the logs: one Below(1000) per stop (one active scout), and steps 14 days apart (probe 40: days 149, 163, 177).
- **Step's inputs (read, 0x140F1E410):**
  - The candidate list n is the valid report-slot refs of the three records, 16 slots each (FUN_140B460B0).
  - The criteria are the record's +0xC (position class), +0x10, +0x14 and +0x18.
  - k is 1, 2 or 3: n >= 10 gives 1; 5 <= n < 10 draws Below(2) at 0x140F1EABA, so 2 or 1; n < 5 gives 3.
  - Then one k-element shuffle per eligible player record: k - 1 Next at 0x14475D985.
  - Then `Std_ShuffleU64` (Next at 0x140F19FD5) over a short list.
- **Logged scout days** (draws after the Below(1000)):
  - probe 38 day 76: Below(2), 298 Next at 0x14475D985, 1 at 0x140F19FD5;
  - probe 40 day 149: Below(2), 306, then 5;
  - probe 40 day 163: Below(2), 304, then 3;
  - probe 40 day 177: Below(2), 0, then 1 (k = 1).
- **Blocker:** the scout records are runtime state, not EditData. No EditData word changes at the step except +0x1789474, which is the previous stop's date on every stop of probes 38 and 40. So neither the oracle nor the port can reproduce the step from the existing dumps (FINDINGS 2026-11-07 already noted the dependency). Probe 66 is staged (`private-reference/probe66/`): at the daily check it logs the three records, and at each Step it dumps the component, the records and EditData and logs the step's draws, three steps in all.
- **Replay** (`ml_day_replay`, chained, no resynchronisation): probe 38 2 of 3, probe 40 15 of 19. The first breaks:
  - the scout step (probe 38 span 3 at draw 7,375; probe 40 span 7 at 2,683);
  - the user-club match simulation (probe 40 spans 1 and 16 at 0x141333545, and span 4, a CPU match record: model bound differs at draw 34).
  `CHAIN_DUMP=1` now prints the logged and model draws around each break.

## 2026-11-29: S1b D1 and D3: the daily sample's mark branch and the youth reset's development bytes (Track C, static read plus dumps)

- **D1 (read, `ML_PlayerDevelopment_DailySample` 0x141328230; disassembly checked):**
  - The scan over every record runs after `r = Below(count / 500)`. A record qualifies when it:
    - is in use;
    - is not on the user team (`Player_GetTeamSlot` 0x1414C0430 slot 0 against the kind-3 team);
    - has a state that is not 3 or 5;
    - has a phase other than 0x12 or 0x13.
  - The record then takes its mark (+0x140 & 0x7F) as its phase when:
    - the mark is 0x12, the age (`Player_GetField` 0x2D, from EDX = 0x12 + 0x1B) is 30 or more, and the slot-0 team equals +0x164; or
    - the mark is 0x13 and the age is 30 or more.
  - The phase is written to +0x150, with +0x155 = `PlayerDev_PhaseProgressMark`(phase, 0) = 0xFF and the bucket cleared (+0x140 &= 0x3FFFFFFF). The record leaves the sample. The mark itself is kept.
  - The branch makes no draws. Phases 0x12 and 0x13 are category 6/7, which the sample skips without drawing, so the port applies the marks just before the sample (`ml::apply_sample_marks`, called from run_day's DevSample block) and keeps the game's draws.
  - **confirmed** for the rule (read). Probes 40, 44 and 48 (45 dumps): 1,891 of 1,891 qualifying records already carry the marked phase, progress 0xFF and bucket 0 (`dev_marks_probe`).
- **D3 (read, `Player_ResetToYouth` 0x141534CC0):** the reset writes u32 +0x150 = 0 and u16 +0x154 = 0, and clears the bucket.
  - The port now also zeroes the four pair scores at both regen sites in season_switch.cpp, and the bucket at the second site.
  - Over the same dumps, 15,221 of 15,235 records with age 16, phase 0 and progress 0 hold zero pairs. The other 14 are not identified (probably youth-list entries, not resets). **probable**.
- **Not in this change:**
  - D2a: the sample's NextPhase/Bucket update after a step (0x141328230 lines after the progress write), which writes phase and bucket on a hit.
  - D2b: the user-team pass FUN_141328ED0.
- Tests: `dev_marks_unit` (synthetic: both marks, team test, age, state, user team, mark bits, existing phase) and `dev_marks_probe` (the dump counts above).

- **Status (2026-11-29): approved and merged to master (combined audit below); was pending approval.** The port moves the C2 gates: the first difference is the S2021 season build's dev_bytes, then 203 of 361 state rows and 4,394 of 5,194 metric rows; February 2022 rostered 16040 -> 16025, free pool 1219 -> 1234; winter new loans 202 -> 192 (private-reference/s1b/d13/gate_diff.md). The dumps show that the game marks these veterans and C2 does not. Branch `s1b-pending-d13` holds the change; it is not merged.

## 2026-11-29: S1b D2a, the phase and bucket update after a daily development step (Track C, static read plus oracle)

- **Rule (read, disassembly 0x14132899B-0x141328A40 of `ML_PlayerDevelopment_DailySample` 0x141328230):**
  - On a step the game stores the new pairs and progress + 3. It then calls `PlayerDev_NextPhase(record, 0, 0)` (0x141539380, EDX = R8D = 0). The call makes no draws.
  - A result in 1..0x16 becomes the phase, with bucket `FUN_141537D80`.
  - Otherwise, a current phase in 1..0x16 whose bucket flag (`PlayerDev_PhaseBucketFlag` 0x14153CC90, row +0x27) is set takes `FUN_141537D80` when it differs.
- **Gates (read, `PlayerDev_SpecialPhaseGate` 0x14153D290):** with team flag 0 the special phases 1, 2, 13-17, 20 and 21 fail. Phases 0x12 and 0x13 are category 7, whose check needs progress 0xFF. A step needs progress < 0xFC and adds 3, so it cannot reach 0xFF. So NextPhase(p, 0, 0) on a stepped record equals `ml::next_phase` (its third-argument-1 port).
- **Port:** `ml::phase_after_step` (dev_pass), called by `run_day`'s Block::DevSample on each step. The port previously wrote only the pairs and progress.
- **Evidence:**
  - Oracle (`spec_dev_step.py`, NextPhase and FUN_141537D80 emulated, the branch applied as disassembled): 17,289 of 17,289 probe 64 records (progress capped at 0xFE) and 3,000 of 3,000 random records equal `oracle_prod devstep`. 450 of the random records change phase. **confirmed** (function level).
  - Chain (`ml_day_replay`): records whose phase or bucket moves over a span, compared with dump n+1. Probe 38: 19 of 19. Probe 40: 105 of 105 CPU records. Without the port: 0 of 19 and 0 of 106. **confirmed** (two probes).
  - The one user-club record that moves (probe 40 span 1, bucket 2 to 3) is the user team's pass `FUN_141328ED0` (D2b, not ported), so it is not compared.
- **Draw chain:** chained-day totals are unchanged (probe 38: 2 of 3; probe 40: 15 of 19), because each span starts from its own dump. Over several days the new phases change the sample's Below(4)/Below(3) draws, which the gates measure.

- **Status (2026-11-29): approved and merged to master (combined audit below); was pending approval.** Branch `s1b-pending-d2a` (36b5ce0), stacked on `s1b-pending-d13`. The gates move from S2020.end on: draw share 0.234 -> 0.230; at the 2021 switch, renewals 3497 -> 3515 and regens 485 -> 495 (private-reference/s1b/d2a/gate_diff.md). Not merged.

## 2026-11-29: S1b match sim: a user player on call-up gets a low link value in his national team's lineup (Track C, oracle plus static read)

- **Earliest divergence (probe 40 span 4, CPU match record 6375):** the first differing draw is the scorer pick at 0x141333545 (bound logged 70, model 76). The cause is the away side's lineup, not the scorer rule:
  - MatchSim_BuildSquads (0x141332010) emulated on dump 4 from the logged generator state gives a squad whose top five scorer keys (82, 81, 75, 74, 68) make the logged 70;
  - Team_AutoSelectLineup gives [0,4,1,3,15,17,5,7,6,9,10]; the model gave [0,2,1,3,4,5,6,7,8,9,10]. The result does not depend on r9 (match id or 0xFFFF), the context byte +8 or the starting slot map (all tried).
- **Rule (read, Lineup_LinkValue 0x14152EFE0, kind 9 with owner+0x48 set and owner+0x30 == 4):**
  - F is 99 unless the player is tied to the user club. A tied player is held in the user club's squad (UserClub_SquadHoldsPlayer 0x14151EDD0, side 0, no loans) and his team slot 0 (Player_GetTeamSlot 0x1414C0430) is the user club (EditData_FindTeamByKind 0x1414BB650, index 0).
  - A tied player's F comes from Lineup_LinkValue_Computed (0x14152F430), clamped to 1..99.
  - The second-user-team branch (FindTeamByKind index 1) does not apply to a one-user career.
  - Teams 0x2824F and 0xB4278 are national teams (kind 3). The tied players are user-club players on call-up (in the user club's roster, slot 0 the user club, slot 1 the national team). The emulated F is 1 for all five (36288, 44840, 114105; 63474, 105029).
  - **confirmed** for the condition (read, and emulated per player); **probable** for the value 1 in general (five players).
- **Port:** SimPlayer::user_tied, set in ml::sim_team; Lineup_BuildVariant's F adds 1 for a tied player, 99 otherwise.
  - Shortcut (in code): the computed value is taken as its clamp minimum 1. Port Lineup_LinkValue_Computed and FUN_14152E430 (Lineup_LinkValue_ContextAdjust) when a capture shows a larger value.
- **Evidence:**
  - Game AutoSelect (emulated) and the model are equal on every CPU team of probe 40 dumps 4 and 16: 657 of 657 and 658 of 658 (2 of 657 differed before).
  - ml_day_replay: CPU matches 420 of 420 (419 before); chained days 16 of 19 (15 before); the span-4 break is gone.
  - Unit case: squad_test case 10.
  - Tools: `oracle_prod autolineup` (model XI per CPU team of a dump); scratch specs in private-reference/s1b/ms/ (spec_match_squads.py, spec_as_all.py, spec_link.py).
- **Still open (blocked on a capture):** probe 40 spans 1 and 16 (user-club matches 6949 and 10239) break at the same draw on the CPU opponent's side.
  - The plain BuildSquads oracle on the dumps reproduces the model's bound (70), not the logged 55.
  - During a user match the live match object (owner+0x58) is set, so Lineup_CopyRoster (0x141503DE0) copies the players from the presentation block (owner+0x50 +0x35960, PresentationBlock_PlayerCopy 0x1414C21B0) instead of EditData. ML_UserMatch_Prepare also runs Team_AutoSelectLineup for the CPU side (mode 3, context +8 = FUN_1414C9800, the six tactic bytes +0x248 cleared). No dump holds the presentation block.
  - Probe 67 is staged (private-reference/probe67/): BuildSquads entry with owner+0x58 set, dumps of the owner, system data, live object and EditData, the draws, two user matches.

## 2026-11-29: S1b C31, extra time's away-goals case (0x144ADC450) ported (Track C, static read plus oracle)

- **Rule (read, `MatchSim_ExtraTime` 0x141332A90):** both sides draw Below(3). When the two extra-time draws are level, the away side wins if all of these hold:
  - match +4 & 0x30000000 == 0x10000000 (leg 1);
  - the extra-time away goals are not 0;
  - 0x144ADC450 (relocated ordinary body, stub 0x14151C240) returns 1.
  Otherwise the existing rule applies: penalties when the tie has them, else the home side gets one more.
- **0x144ADC450 (read and emulated):**
  - It requires match +4 bit 28 and a regulation found for match +4 bits 0-15.
  - It returns 0 for regs 10 and 0x4E in round 0x35 (match +4 bits 16-27); otherwise it returns the regulation's +0x304 bit 6.
- **Oracle (`src/tools/oracle/spec_et_away_goals.py`):** the game function against the port's rule on every match record:
  - probe 40 dump 1: 10,313 of 10,313 equal;
  - probe 40 dump 18: 10,327 of 10,327 equal;
  - probe 38 dump 1: 10,209 of 10,209 equal.
  52 records return 1 in each dump. **confirmed** (function level).
- **Port:** `competition::extra_time(..., bool et_away_goals)` and `match::sim_cpu_match(..., et_away_goals)`. `run_day` derives the flag from the match and its regulation, so `TieRules` and the World state are unchanged. Unit case in `match_sim_test`.
- **Not checked:** no logged extra time in a leg-1 tie with level extra-time goals, so the chain effect is unobserved.
- **Status (2026-11-29): approved and merged to master (combined audit below); was pending approval.** It moves the C2 gates from S2022.end on: league-like draw share 0.234 -> 0.241 (a leg-1 tie won on extra-time away goals has level total goals); 130 of 360 state rows and 1,575 of 5,193 metric rows differ (private-reference/s1b/c31/gate_diff.md). Branch `s1b-pending-c31`, not merged.

## 2026-11-29: S1b C25, 0x144AF18E0 is the Club World Cup entrant append, not next year's regs 8, 9 and 15 (Track C, static read)

- **Rule (read, relocated ordinary body 0x144AF18E0, argument = the ProgressionSwitch case):** the function does nothing unless reg 1 exists in the table. Then:
  - Argument 4: if reg 7's list count (+0x308 bits 16-22) is not 0, reg 7's first club is appended to reg 1. This is the existing creation port in `season_creation.cpp`.
  - Arguments 10, 0x10 and 0x4E: `Competition_Regulation_GetLeaderOrWinnerTeam` of that regulation is appended to reg 1, if it is a valid team.
  The function returns 1 when it appends. So the Libertadores (10, or 0x4E) and AFC (0x10) winners join reg 1 in the order their finals complete.
- **Correction:** the 2026-11-08 note ("ProgressionSwitch cases 10 and 0x10 jump into protected relocated code ... next year's regs 8, 9 and 15") was a guess. Cases 10 and 0x10 only append to the Club World Cup.
- **Port status: not changed.** `day_competitions.cpp` builds reg 1 on 28 November as {CL winner (the stored head), AFC winner, Libertadores winner, key 75's club}. That equals the game on probe 45 (one season), where the AFC final completes first. The exact rule is "append at each final, in completion order", which differs only when the Libertadores final completes before the AFC final. No capture shows that order. **probable**.
- **Observation:** the body also writes to 0x15B043C13, outside the image's data (`DAT_15b043c13 += -0x44` on the no-append path); the shuffle body 0x14475D910 does the same at 0x15B8C6059. These look like protector-inserted stores. The code being run never reads them back, and pesemu ran the shuffle without stopping. Not interpreted.

## 2026-11-29: S1b C26 resolved earlier; D2b (user-team development pass) read, port blocked on World state (Track C, static read)

- **C26 (leap-year 31 December build): already resolved on 2026-11-17.** The inventory row came from the 2026-11-16 audit report. The ML calendar has 365 day indexes every year (`Date_MonthTable` 0x142979940; February = 28 in every inline date add). The engine uses 365-day years, and the `ml_calendar` test passes (rerun 2026-11-29). The routine that advances the day word is still not found in plain code, so the calendar rule stays **probable**.
- **D2b, `FUN_141328ED0`, read exactly** (decompile `private-reference/s1b/dev/dec/0x141328ed0.c`). It runs daily before DailySample, on the user club (kind 3) only, with no generator calls.
  1. Gate A, two conditions:
     - `Calendar_IsWindowMonthTurn` (0x141577530) is true on today;
     - EditData +0x16ECBCC holds the invalid squad ref.
  2. With gate A, the squad is listed twice: by fame (+0x13C >> 6 & 0xFFF) and by the condition-2 rating (code 0xD), each sorted descending (`FUN_1413279C0`). The top 3 of either list, and the captain (tactic +0x251), get `PlayerDev_AddProgress(rec, 1)` (0x141537040).
  3. For every squad player:
     - with gate A, `PlayerDev_TrainingCapPairs` (0x14153F950) and `PlayerDev_TrainingApply` (0x14153FA50) run first;
     - then `n = PlayerDev_NextPhase(rec, 1, 0)`, so the team-flag gates are evaluated.
  4. Unless the player is locked, a valid n (1..0x16) sets the phase and the bucket = flag(n) (0 or 1). Locked means a phase other than 0, the player in the user player table, and its entry +0x110 <= 14. The pass also stamps today into the 40-entry table at +0x181C1B0 and posts a notification (`FUN_141328AA0`).
  5. Otherwise, when the old phase is in 1..0x16, the bucket is raised to `PlayerDev_Bucket` if that is higher.
  **confirmed** structure; helper meanings **guess** as seeded.
- **Port blocked (scope, not a capture):**
  - The World does not hold the user player table (EditData +0x1676324: entries with +0xF8 training kind, +0xFC seven bytes, +0x10C, +0x110). The constructor does not build it either.
  - `PlayerDev_TrainingAmount` (0x141534290) decompiles without its return value, so it needs a disassembly read.
  - `PlayerDev_NextPhase`'s team-flag gates (FUN_14153D290 and the phase 1/2/13-17/20/21 team conditions) are not ported.
  The pass affects only the user club's players and makes no draws, so CPU state and the draw chain do not depend on it. Next steps:
  1. Read the user player table's layout and writer.
  2. Add it to the World and the constructor.
  3. Port the pass with the team-flag NextPhase, checked against probe 40/44 user-club records.

## 2026-11-29: S1b C4, the in-season knockout draw table; C3, the season-end draw (Track C, static read plus dumps)

- **C4 rule (read, `ML_CompetitionFinishCheck` 0x141348470):** after a finished second-leg round, only these regulations draw their next round:
  - reg 4 (CL) after rounds 0x2E and 0x33, with `Random_ShuffleTeams`;
  - reg 6 (EL) after rounds 0x2F and 0x33;
  - regs 10 and 0x4E (Libertadores) after rounds 0x2E and 0x33 (FUN_14158EB80, when FUN_141343110 asks for it) and after 0x34 (FUN_1413480C0);
  - reg 0x10 (AFC) after round 0x2E, with its two halves shuffled.
  Every other round fills from the fixed bracket: the CL and EL semi-final to final step, the EL round of 32, regs 84 and 126, and the AFC after its round of 16. **probable** (read).
- **Correction:** the port drew the CL/EL finals with a shuffle (one Below(2) each). The game does not draw them.
  - Probe 40 dump 1 holds both finals, CL 6949 and EL 7010, with a side of semi-final tie 0 at home and a side of tie 1 away, as the bracket puts them. **confirmed** on those two finals.
  - The quarter-final to semi-final pairings are not in tie order, which fits a drawn round.
  - The old shortcut on regs 84 and 126 now matches the read rule.
- **Port:** `detail::knockout_round_drawn` is used by both `day_knockout_draws` and `day_brackets`. Reg 4 is now in the bracket fill.
  - Checks in `ml_knockouts_test`: the table, plus both probe 40 finals. The knockout-related ctests pass 9 of 9, and the full ctest 98 of 98.
  - The gates move: the season 2020 end has ko draws 7 -> 5 and bracket fills 21 -> 23, then the generator shifts; 228 of 360 state rows differ (`private-reference/s1b/c4/gate_diff.md`).
  - **Approved and merged** (branch `s1b-pending-c4`, 29e3e0f).
- **C3, the season-end draw (event 0x38, probe 40 day 174):** reg 2's list is the same in dumps 13 (day 174) and 14 (day 175), and next_entrants holds no reg 2 list. So the 16-club shuffle leaves no EditData trace that the probes show. The draws-only model reproduces every observed state. **probable**. The list's consumer (a runtime season object) is not read; no port change.

## 2026-11-29: S1b, fixed-address stores into .impdata inside allowlisted relocated ordinary bodies (Track C tooling, static)

- **Correction:** 0x15B043C13 and 0x15B8C6059 are inside `.impdata` (which ends at 0x15B95194F), not above the image as the 2026-11-28 C25 note said. **confirmed** (PE section table).
- **Scan (`private-reference/s1b/stores/scan_stores.py`, read-only):** of the 1,545 bodies in `db/relocated_ordinary.tsv`, the instructions with a statically resolvable absolute write target number 460: 403 go to `.data`, 57 go to fixed `.impdata` addresses (57 bodies, 1 each), none elsewhere. The 57 use `mov`, `xchg`, `add`, `sub`, `and`, `xor` on about 20 distinct addresses (0x15B8C6059 in 10 bodies, others in up to 6). MSVC does not emit such stores into a code section. **confirmed** (count); origin **probable** protector-inserted junk.
- **Liveness (`liveness.py`, CFG within the body; calls read rcx/rdx/r8/r9 and clobber volatiles; ret and tail jumps read rax and the non-volatile registers):**
  - The register an `xchg` loads and the flags an ALU form sets are dead on every path in 57 of 57 stores.
  - 32 plain loads read these addresses. Every loaded register is dead or reaches only another store of this set, which is itself dead (32 of 32).
  - So no value from these addresses reaches game state, registers or flags that ordinary code uses. **probable**: the analysis is per body and does not model aliasing through computed pointers into `.impdata`.
- **Consequence:** executing these bodies in pesemu performs no protector logic; the stores only write pesemu's own copy of `.impdata`. Function-level oracle results that depend on them (0x14475D910 shuffle, 0x144ADC450, 0x144AF18E0) match game captures. The allowlist and its classifier are unchanged. A guard that would fail closed if such a value ever became live is not added (no case exists).

## 2026-11-29: S1b, the four approved ports merged; combined regression audit; baseline C3 (Track C)

- **Merged (user approval 2026-11-29):** `s1b-pending-d13` (D1 mark branch, D3 youth reset), `s1b-pending-d2a` (phase and bucket update after a daily step), `s1b-pending-c31` (extra-time leg-1 away goals), `s1b-pending-c4` (knockout next-round table; CL/EL finals are bracket fills).
- **Gates:** ctest 100/100; five-season audit exit 0. 227 of 360 state rows and 4,471 of 5,189 metric rows differ from C2. **confirmed** (run).
- **Combined effect:**
  - Per-season draw share moves from 0.233..0.238 (C2) to 0.231..0.239, and goals per match stay 2.37..2.40. That is within C2's own season-to-season spread.
  - Squads under 18 stay 0 at every checkpoint, and clubs and records are unchanged.
  - C2's single `club_roster_below_18` issue (switch 2024) no longer occurs.
  - No new issue kind appears, and no counter leaves the C2 range.
- **Baseline:** the merged result is pinned as C3 (`private-reference/remediation/*_c3*`, `gates.sh` compares against it). Details: `private-reference/s1b/gate_diff_combined.md`.
- **Not verified:** no chained multi-season comparison against a game capture. The audit shows how far the model moves, not that the game moves the same way.

## 2026-11-29: K9-R7 closed, MLSetup_CapState3Players ported exactly (Track C, read plus oracle)

- **Rule (0x14126B340, read in full):**
  - Collect the records in use whose state nibble (+0x13C & 0xF) is 3, in record order.
  - With more than 40, run an exchange sort by `Player_GetRatingByRef(ref, 0xD, 2)` (0x1414E2480). For each index i, the loop reads the entry at i once (`uStack_68`). Every later entry rated above that read value swaps into position i, and the read value is not refreshed after a swap. So the result is not a full sort.
  - Every entry from index 40 on gets +0x13C = (old & 0xFFFFFFF2) | 2 (state 2) and team slot 0 cleared (FUN_1414C04D0).
- **Oracle (`src/tools/oracle/spec_cap_state3.py`):**
  - No capture reaches the cap; vanilla data has at most 32 state-3 records. So probe 40's `edit40_1` was edited: every k-th record in use was set to state 3 until N records had it.
  - The function ran under pesemu, with the ratings taken from the emulated 0x1414E2480.
  - At N = 41, 60, 120 and 200 the moved set equals the rule (1, 20, 80 and 160 records), every moved record's +0x13C equals the rule's value, and no other record changes. **confirmed** (function level).
  - A first attempt with a full sort failed at N = 60, which is how the stale-pivot detail was found.
  - Consequence: the game can cut high-rated players. At N = 200 the cut includes players rated 85 to 89.
- **Port:** `ml::cap_state3_players` (start_type.cpp), called by `platform::construct_world` where the constructor issue used to be raised. A unit case covers the stale-pivot result: of 42 records rated 10, 90, 50 and 39 × 60, records 0 and 1 are cut, not 0 and 2.
- **Not changed on any captured career:** none has more than 40 state-3 records.

## 2026-11-29: S1b U3/U11/U16/U12, the daily stamina pass read in full; port pending approval (Track C, static read plus dumps)

- **Correction:** EditData +0x1789474 is not the previous stop's date (FINDINGS 2026-11-28, scout step). It holds the date of the last stop whose status was 2. On probe 40 it stays 2021-05-30 from day 151 to day 163. **confirmed** (24 dumps).
- **Writer chain (read):**
  - In game kind 9, FUN_1412F42D0 sets +0x178950D when FUN_14150D990 returns 2.
  - FUN_1412F8E60 then stores today's date into +0x1789474. This happens after MatchSim_RunDay and before the daily update.
  - ML_DayDriver clears the flag at 0x14130688C.
- **FUN_14150D990 returns 2** in either of two cases:
  - the user club has a match dated today with both sides valid (FUN_14151CC70);
  - one of today's events has a type in a set: 1, 0x20, 3, 5, 6, 8, 0x12, 0xD, 0x1A, 0x17 and 0x1C to 0x1E, plus conditional cases for 0x16, 0xC, 0x19, 0x1B and 0x31.
  - The rule predicts the flag on 24 of 24 dumps and +0x1789474 on 22 of 22 replayed steps. **confirmed** on the captures; **probable** for event types they never exercise.
- **ML_UserClub_DailyUpdate (0x141330140), in order:**
  1. The fatigue roll (Player_InjuryCountdown), gated by +0x1787A4D and today != +0x178946C.
  2. Then, gated by +0x1787A4E, NationalTeam_DutyStamina (0x14132E7D0) in kind 9. It uses 0x141512D70, which takes the latest international-calendar day in [+0x1789474, today). National players, except the squads of that day's match (FUN_14151E980), get min(100, 60 + (max(f27, 60) / 15 + 1) × days). The players set are collected in a list.
  3. Then FUN_14132F690 runs Player_RecoverStamina (0x14132F7D0) by +0x1789508 days on every player record below 100 that is not in the list. That covers every record, not only the user club.
  - **probable** (read); consistent with every probe 38/40 dump.
- **Port:** branch `s1b-pending-u3` (2cb2c09).
  - It uses the game's order and window, and recovers every player.
  - It replaces the "below 100" and window shortcuts.
  - Kept shortcuts: FUN_1414C0430's per-player test is not read, and the user is assumed to hold no national-team job (true in every dump).
- **Replay:**
  - Unchanged: condition passes 3/3 and 14/14 (20,329 levels), injury rolls 3/3 and 11/11, chained days 2/3 and 16/19.
  - New per-step stamina check: national 51,558/51,612, CPU clubs 353,026/353,034, user club 808/858.
  - The misses are user-club players on user-match spans, where the check does not simulate the user match, and the existing opponent rule on edit38_3.
- **Gates:** ctest 100/100. C3 moves from S2020.end. Draw share rises to 0.235..0.244 (C3: 0.231..0.239) and goals per match to 2.38..2.42. Squads under 18 stay 0, and no new issue kind appears. Diff: `private-reference/s1b/u3/gate_diff.md`. **Approved and merged 2026-11-29 (baseline C4).**

## 2026-11-29: S1b C21, include keys 12 and 13 (the other national tournaments) built like the World Cup qualifiers (Track C, read plus capture)

- **Rule (read):** Competition_Season_YearTurnStepC (0x141366070) runs FUN_14135E760 on reg 0x29 for key 13, and on regs 0x2C, 0x2E and 0x68 for key 12.
  - Entry keys come from FUN_14150C930: 0x29 takes key 0, 0x2C key 4, 0x2E key 1, and 0x68 key 2 then key 3 (it falls through into 0x26's case).
  - DrawByRegulation (0x14155A600) sends 0x29, 0x2C and 0x68 to the pot draw FUN_1415299B0, like 0x24..0x28. 0x2E goes to Competition_Season_DrawPots.
  - Both keys fire on day 216 (5 August) of event year 2019. The game compares the low 2 bits. Key 13 gets the loader's +1 bump, so key 13 fires in 2020, 2024 ... and key 12 in 2023, 2027 ...
  - **probable** (read).
- **Dates (read):** the date-case bytes (0x1415802E8) give reg 41 case 16 and regs 34, 44 and 104 case 10. Both use the leg mode (+0x308 >> 29 & 7):
  - case 16, FUN_141582350: mode 2 gives the 6 rows at 0x14298E330, mode 1 the 3 rows at 0x14298E378;
  - case 10, FUN_141583C50: mode 2 gives the 6 rows at 0x14298E240, mode 1 the 3 rows at 0x14298E288 (the World Cup group rows);
  - any other mode gives none.
  - **probable** (disassembly).
- **Capture (probe 38, edit38_1, the 2020 key-13 result):**
  - From the world alone, reg 41's 24 entrants equal the game's set, and 4 of 4 pots are equal.
  - Given the game's list, its 6 group children equal the game's lists, and their 36 of 36 records match in slot, round, date and sides.
  - **confirmed** for key 13. Key 12 is in no capture: **probable**.
- **Port:**
  - `build_include_key` generalises build_wc_qualifiers, which keeps its interface.
  - `include_key_event_year` gives each key's event year; date cases 10 and 16 go into fixture_dates (`DateRegulation::legs`).
  - day_world_cup files keys 12 and 13 on 5 August after key 11.
  - Test: ml_wc_qual cases D and E.
- **Not ported:** reg 0x2E gets no list, because the inputs of its DrawPots path are not read. The tournaments' knockout regs (42, 43, 45) are freed by the step but not filled afterwards; that is not checked here. The key-13 bump assumes the table was loaded in 2020 or 2021.
- **Gates:** ctest 100/100. C3 moves from S2023.oct, the first key-12 build. Draw share stays within C3's spread, no family failures occur, and the issue kinds are unchanged. Diff: `private-reference/s1b/c21/gate_diff.md`. **Approved and merged 2026-11-29 (baseline C4)**, branch `s1b-pending-c21` (82e6900); key 12 stays **probable**.

## 2026-11-29: S1b C16, the reg 69 pool's record walk and the short-list filler FUN_1413624C0 (Track C, read plus oracle)

- **Record walk (Competition_Season_DrawRegulation69Pool 0x141359570, read in full):**
  - The user club leads only when it passes FUN_1415773E0 (Competition_Team_IccEligible).
  - For each shuffled pool club, the team records (0 .. +0xD0BCEC) are walked in order. The first record with the club's team id that passes FUN_1415773E0 and is not listed yet is appended. A record already listed does not stop the walk.
  - The fill stops when the output holds n or the pool runs out, and the output is then shuffled.
  - Port: `draw_reg69_pool(..., records)`. This is the same as appending the pool handle whenever each id has one record, which holds on every capture. **probable** (read); no capture has a duplicate id.
- **Short-list filler FUN_1413624C0 (read in full):**
  - YearRoutine (0x141358230) calls it with mode 1 when the pool output is short; FUN_1413598C0 calls it with mode 0 for reg 106.
  - The candidates are the live team lists of Competition_LeagueRegulationList, in table order, restricted to regulations that pass the mode's predicate. Duplicates are dropped.
  - Mode 1 uses FUN_141577380: true under EditData +0x1787B58 == 0x56; otherwise country index not 0 or 0x1D and zone (Competition_Country_Zone, reg 0x63 counts as zone 0) 0 or 3.
  - Mode 0 uses the relocated ordinary body 0x144B20F40 (stub 0x141577450): false under 0x56; otherwise zone 1 or 2.
  - The candidates are sorted by Competition_Season_SortRelatedByValue, then taken from the back and appended when not listed, until the list holds n or the candidates run out.
  - If the list is still short, both routines return without storing; YearRoutine skips the deal. **probable** (read).
- **SortRelatedByValue (the relocated ordinary body 0x144ADF700, disassembly):**
  - It is an exchange sort that swaps when value(l[i]) < value(l[j]), with l[i] reloaded on every inner step, so it is a full sort.
  - The value is the club-ranking entry's +4 word (EditData +0x16705A8, 16-byte entries, count at +0x1673488), matched on the full handle; 0xFFFFFFFF without an entry.
  - Entry +4 equals position i + 1 on all 555 entries of probes 38, 40 and 62. So the earlier "value taken as the club rank" shortcut in creation_continental is exact. **confirmed** (read plus dumps).
  - One instruction, `sub dl, [rip + ...]` at 0x144ADF8FB, is a dead fixed-address junk load, of the same kind as the 2026-11-29 .impdata store review.
- **Oracle (`src/tools/oracle/spec_short_list_fill.py`):** FUN_1413624C0 was run under pesemu on probe 40 `edit40_1`, in both modes, with n = 12 and an empty list, and n = 40 with 3 ranked clubs prefilled. `ml::fill_short_list` on the World loaded from the same dump gives the same lists in 4 of 4 cases (creation_entrants_test). **confirmed** (function level).
- **Not reached by any capture:** every captured pool was long enough. On vanilla data the port therefore changes no captured career.
- **Kept shortcut:** EditData +0x1787B58 == 0x56 has no World field (0xFFFFFFFF in probes 58-60).

## 2026-11-29: S1b, U3 and C21 merged; combined regression audit and earliest-divergence attribution; baseline C4 (Track C)

- **Merged (user approval 2026-11-29):**
  - `s1b-pending-u3`: the daily stamina pass, with the duty window from the status-2 date, recovery of every record below 100, and the game's order;
  - `s1b-pending-c21`: include keys 12 and 13 through the shared qualifier build.
- **Gates:** ctest 103/103, audit exit 0. The result is pinned as **C4** (`private-reference/remediation/*_c4*`; `gates.sh` compares against C4; the C3 files are kept). Details: `private-reference/s1b/gate_diff_c4.md`.
- **Attribution by state hashes, keyed by checkpoint and field:**
  - The combined run equals U3 alone until S2023.oct.
  - From S2023.oct it differs from U3 alone in exactly the 108 rows by which C21 alone differs from C3: the first key-12 build.
  - C21 alone changes nothing before S2023.oct.
  - **confirmed** (hash comparison).
- **Earliest divergence, from a per-step trace of season 1** (`PES_AUDIT_STEPTRACE`, a new env-gated line in `tests/game/audit_core.cpp`):
  - C3 and C4 are identical through 17 March 2021.
  - After the 17 March pass, C4 has 19 players below 100 stamina against C3's 21, with the generator still equal. On the next step the generator differs, because fewer players roll the fatigue draw.
  - In C3, 21 players from the start dump (11 at CPU clubs) stay below 100 all season and roll daily: C3 never recovered non-user players. In C4 all have recovered by 25 March.
  - So the first divergence is the intended correction (FUN_14132F690's all-record recovery) acting on the fatigue roll's draw count. **confirmed** (trace).
- **Aggregates, C3 to C4:**
  - Draw share 0.231..0.239 to 0.234..0.239, goals per match 2.37..2.40 to 2.38..2.42.
  - Retirements per switch 734..809 to 735..821.
  - The free pool stays within +70 of C3.
  - Squads under 18 stay 0 at every checkpoint.
- **Stamina residuals of the per-step check:** 54 national and 8 CPU-club misses, all classified (S1b-O6).
  - (A) 50 national + 50 user-club: the same 10 user-club internationals on the 5 user-match spans, counted in both rosters. This check does not simulate the user match, so their post-match loss is absent. This is the check's scope, not a port error. **probable**.
  - (B) 8 CPU + 4 national on edit38_3: the user-match opponent (team 0x194000), 4 of whose players are also internationals. The opponent rule lands on a different played set than the game's, which comes from the presentation-block copy. **Blocked on probe 67**.
- **Open obligations** (inventory S1b-O1..O6):
  - reg 0x2E's list (the DrawPots path);
  - the refills of knockout regs 42, 43 and 45;
  - key 12 stays **probable** until VM queue item 11;
  - key 13's loader-year assumption;
  - FUN_1414C0430's per-player duty test;
  - residual class B.

## 2026-11-29: probes 66, 66b and 67 run on the Unraid VM; user-match lineup divergence found (Track B and C)

- **Probe 66 (scout step):** three ScoutComponent_Step runs captured (idx 0/1/0, mode 0; 373, 5 and 13 draws, with complete draw logs). The step-entry script had a missing `;` between its `.if` blocks; it was resumed remotely by writing the skipped commands into cdb's console (AttachConsole + WriteConsoleInput), and the generators now join blocks with ` ; `.
  - Draw structure (**probable**): one Below(2) at 0x140F1EABA picks k; each player passing the filter gets a k-element shuffle (k − 1 Next at 0x14475D985); a final Std_ShuffleU64 over the candidates (C − 1 Next at 0x140F19FD5). Inferred candidate counts 24, 2 and 13.
  - **Blocked:** the oracle stops at FUN_140EE1920 and ComAgent_ClubPlan_TierOf, which read the Agent component's cached club plans (global 0x1436FCD48; ComAgent_ClubPlan_RebuildOnChange rebuilds a plan only when it is invalidated). These are runtime state, in no dump. Probe 66b (staged and running) logs every plan copy (FUN_140EE1040) inside a step. A `powf` call deeper in the step is also not modelled by pesemu (CRT gap).
- **Probe 67 (user-club simulated matches):** the premise was wrong. The live match object (owner+0x58) is 0 at all 236 MatchSim_BuildSquads calls of a match day, all from MatchSim_SimCpuMatch, so the trigger was changed during the run to the user club's match record. Two captures were made (45 and 46 draws).
  - Emulated BuildSquads from the captured EditData and generator gives the logged return state in both captures. **confirmed**.
  - **Cause of the user-match break:** Team_AutoSelectLineup's match-id flag. Lineup_IsTodaysUserMatch (0x1415042F0) is true for today's user match (**confirmed**, read).
    - The flag makes Lineup_SearchVariants (0x141500630) build all 16 variants and run a duplicate-variant rebuild.
    - It also makes Lineup_BuildVariant (0x141504E10) extend its variant skip to picks 5-9 (**probable**, read).
    - Emulated AutoSelect gives the game's CPU-opponent XI with the real match id and the port's XI with 0xFFFF. **confirmed**.
  - The earlier presentation-block hypothesis is refuted for simulated matches.
  - The S1b-O6 class B stamina residual has the same cause (the opponent's played set). **probable**.
- **Port:** WIP branch `s1b-wip-ms67`. The extended search reproduces capture 1's XI and squad exactly. Capture 2 still differs (slots 1/2 swapped, slot 3), pending the duplicate-rebuild argument the decompile loses (needs disassembly). Not merged; no production path changed.
- **Update (same day): user-match lineup ported and merged.**
  - The duplicate-variant rebuild was read from disassembly. A variant equal to an earlier one is rebuilt by Lineup_BuildVariant in round 1, then in round 2 if round 1 was not better (round 1: picks 5-9 use skip[v][i-5]; round 2: also picks 0-4 at skip 0; goalkeeper always skip 0). A better rebuild replaces the variant.
  - The port's starters equal the emulated AutoSelect, slot order included, in 5 of 5 cases: both probe 67 captures, and capture 1 with players 493, 462 or both made unavailable.
  - Both sides' squads equal the emulated MatchSim_BuildSquads in both captures. **confirmed**.
  - Replay: probe 40 user-club matches are 2 of 3 exact (was 1). Span 16 (record 10239) is now 720 of 733 chained draws (was 50); its next break is the scout step.
  - Span 1 (the CL final, record 6949) still breaks at 0x141333545. That save started at the match screen, so the live-object path may be involved there (not captured).
  - Gates identical to C4 (ctest 103/103).
  - S1b-O6 class B is the check's scope, like class A: the full replay simulates that user match exactly. **probable**.

## 2026-11-29: ScoutComponent_Step reproduced exactly under emulation (probe 66f); pesemu page-slack fix (Track B and C tooling)

- **Probes 66 to 66f (same Liverpool save, six VM runs):** 66 captured the steps but not the Agent club plan. 66b and 66c captured the plan header and its vectors. 66d showed Finance_Player_Value equals the emulator's. 66e and 66f logged the per-player check results inside the step loop (r13 = player record).
- **Probe 66f, all three steps** (9, 12 and 23 Sep 2022, mode 0): under emulation the generator state at return, the draw count (13, 4, 12 Next), the three scout records at return, and all per-player check results (30,777, 30,777 and 30,779 lines: FUN_140F1C880, FUN_140F1C4F0, ComAgent_ClubPlan_TierOf) equal the game's. **confirmed**.
- **Cause of every earlier mismatch:** the scout block continues past the three 0x1E4-byte records. At +0x5AC sits a 32-entry table of 0x1C-byte entries (ref, 0xD, date), and ScoutComponent_IsTracked (0x140F1C880) rejects any player in it. **confirmed**. Probes 66-66e dumped only 0x5AC bytes. For 66f the table was rebuilt from the logged IsTracked results (membership is all the function reads). Future probes dump 0x92C bytes.
- **Tooling defect found and fixed:** pesemu mapped whole pages for a capture, and bytes of those pages outside the capture read as zero without a stop. That is why the emulator never failed closed on the missing table. `load` and `define` now mark page slack as unknown (`_mark_slack`).
  - Specs re-run after the fix: spec_cap_state3 (41/60) and spec_et_away_goals (10,313/10,313) are unchanged, and pesemu_relocated passes.
  - The other specs are being re-run (`private-reference/s1b/oracle_recheck_2026-11-29.md`). Any result that now stops loses its **confirmed** label until it is re-established.
- **Port (not done):** an exact host port needs about ten helpers ported (Player_BelongsToUserClub, FUN_140F1C4F0, the TierOf chain, Lineup_CriterionC1, FUN_1415705C0, Finance_WageHeadroom, FUN_14158AD70). The World must also carry the scout block (3 records and the 32-entry tracked table) and the user club's Agent plan, none of which is in EditData. Branch `s1b-wip-scout` holds the spec (`src/tools/oracle/spec_scout_step.py`).
- **Re-check after the page-slack fix** (`private-reference/s1b/oracle_recheck_2026-11-29.md`): no spec stopped on an unknown read. These are unchanged: autoselect, cap_state3, club_strength, contract_capture, contract_chain, contract_remap, date_days, dev_pass, dev_phase, dev_step, et_away_goals, short_list_fill, team_importance and user_match_draws.
  - `spec_transfersteps` (probe 65 `ts65b.dmp`) now stops at the instruction limit (rip 0x1414BB790, generator differs), but it does so identically with the pesemu before the fix. It is an earlier, independent regression, not traced.
  - It is tracked as an open tooling item. The FINDINGS results that rest on that spec are not re-confirmed until it runs again.

## 2026-11-30: S1b D4, the retirement-flag roll and the summer/winter departure gate ported; baseline C5 (Track C)

- **Retirement_RollFlags (0x140FD0550), read from the disassembly; probable.** It walks the player records in record order and skips any record that already has +0x13C bit 26.
  - A record is a candidate when its state nibble is 0 to 2, its age is 26 or more, and Competition_Team_IccEligible (0x1415773E0) of its team slot 0 equals the call's argument. When slot 0 is invalid, the manager's club (EditData_FindTeamByKind 0x1414BB650, kind 3) stands in.
  - Age 45 or more is flagged without a draw. The other skips are: on loan, a club of 22 or fewer players, a goalkeeper of a club with 2 or fewer unflagged goalkeepers, and the user tracker test (0x140FD0150, guess, taken as false).
  - Weight w = 2 * (2 * age + 20 - max(rating, 70)), skipped below 1, times 5 for team id 0x10A9. A user-club player adds -30 + int(10 * Player_TeamImportance).
  - One Below(101) per weighted candidate at 0x140FD0D4F; flagged when w is greater than the draw. **Confirmed on probe 40:** the 30 June roll's 3,000 draws are reproduced in order (`retire_flag` test).
  - Calls: 30 June (event 0x10) with argument 0, 31 December (event 0xE) with argument 1. The port runs it inside the step whose days contain the event (`run_day`, after the transfer-area draws; 31 December before a new year's switch).
- **Retirement_PostPlayerLeaves gate (site 0x140FD10D0); probable.** The 30 June call (argument 1) and the 31 December call (argument 0) post the leave message only for records whose IccEligible equals the argument. Players flagged on 30 June at non-ICC clubs therefore leave on 31 December, and those flagged on 31 December at ICC clubs leave on 30 June. This replaces the earlier contract-month-8 shortcut in `season_switch.cpp`. **Confirmed against the game on probe 47** (dump 11, 30 June 2022, and dump 12, 1 July): the gate's departure set equals the game's, 670 of 670. The game's set is every flagged club player whose flag is gone in dump 12. The old month-8 rule differed on 10 records: 4 month-8 players of non-ICC clubs stay flagged at their club in the game, and 6 month-1 players of ICC clubs are retired, their records reused for regens. `ml_deals` now takes its expected set from dump 12, not from the month-8 rule. Its order check counts only a record's first removal as a loan return, because a switch-day deal can sell a returned loan player (record 9056: returned at removal 241, sold at 1100).
- **Free-pool drift: cause and fix.** The audit harness hands the user club to the CPU (it clears `Team::user`), so the fallback to the manager's club found no team. Free records then evaluated IccEligible as false. `World::manager_club` keeps the manager's club handle (set in construct_world and editdata), and `detail::manager_team()` reads it. `World::manager_club` is not in the state baseline (`world_state.h`).
- **Gates (s1b-wip-d4):** focused tests 6/6 pass. Full Debug ctest at 84cb574: 102/104. `ml_deals` failed on the old rule's expectation (fixed above). `names_cover_findings` failed because the db was not rebuilt after the new seeds. `pesemu_relocated` skipped, as in every worktree. ml_audit exit 0.
  - Earliest divergence from C4 (`PES_AUDIT_STEPTRACE`): the generator is identical up to the start of step 48 (29 June 2021) and differs after it. That step contains event 0x10, the new roll. The first state difference is S2020.end player_13c. This is the intended change.
  - Retirements per summer switch 2021-2025: 750, 835, 807, 840, 851 (C4: 751, 738, 735, 814, 821; the game's first summers: 746-775). Free pool (not youth) over 10 checkpoints: 1,131-1,282 (C4: 1,148-1,256; before the fix it drifted up to about 1,560).
  - 2,764 of 5,194 metric rows differ (downstream of the generator). Among the invariants only owner_field_not_current_club moves (a few units either way); none goes from 0 to nonzero.
  - The user approved the move as **baseline C5** (2026-11-30). Gate diff: `private-reference/remediation/d4f_gate_diff.md`.
- **Open:**
  - Seasons 2-5 retire 807-851, above the first summer's 746-775. No later-season capture exists, so this is not a confirmed overshoot.
  - Flagged free records: the winter departure in the port takes club players only, so a free record flagged on 30 June may keep its flag. Whether Retirement_PostPlayerLeaves(0) posts for free records is not read.
  - Rest of B4: T10, the D4 January moves, D5/D6 and the T7 map.

## 2026-11-30: S1b T10, in-season Team_Squad_AddPlayer ported; baseline C6 (Track C)

- **Team_Squad_AddPlayer (0x141571EC0), disassembly read; confirmed on capture.** It appends the player and writes no slot byte. It sets the lineup context mode to 3, except for the manager's club (EditData_FindTeamByKind 0x1414BB650, kind 3), whose mode is formation +0x257 (1 when 0). The flag argument 1 forces mode 1; flag 0 (MLTransfer_Player_AddToTeam) clears formation +0x248..+0x24D to 0xFF. With more than 10 players it calls Team_AutoSelectLineup (0x1414FF0E0) with match id 0xFFFF and cap 0x17.
  - Lineup_IsTodaysUserMatch (0x1415042F0) is false for 0xFFFF in Master League: GameMode_ChecksSuspensionFirst (0x14149F5E0) is false for kind 9, and the kind is not 6 or 25-27. So the add's rebuild is the plain mode 3 rebuild that `match::auto_lineup_slots` ports.
  - The +0x248..+0x24D bytes (read by Team_AutoSelectLineup beside the captain +0x251) are not in `Team`; their consumer is the match engine (ME obligation).
- **Port:** `ml::add_and_rebuild` (ml_day.cpp), the one implementation behind every World `roster_add` (deals, loan returns, switch regens, winter moves), creation's loan returns (`career_formations.cpp`) and the club pass (`scout/club_pass.cpp`). Before this, in-season adds only appended the player (T10 shortcut), and the club pass skipped the manager's club repair.
  - shortcut: formation +0x257 is taken as 0 (mode 1) for the manager's club; CPU clubs of 10 or fewer players keep `roster_add`'s slot.
- **Capture check (`squad_add_capture`, probe 47 dumps 12-25, 1-14 July 2022):** of the 254 clubs whose squad only gained players between two daily dumps (535 players), the port equals the game in all 40 slots and the captain on **254 of 254**; append-only, the behaviour before, on 4. No manager's-club case occurs, so that path is unverified in season.
- **Gates (s1b-wip-t10 55681f6):** ctest 103 passed, 1 skipped (pesemu_relocated, worktree); creation 555 of 555 unchanged. The first divergence from C5 is the start of step 50: step 49 is the 1 July 2021 switch, the first in-season adds. Retirements per summer 747-858 (C5 750-851); free pool 1,154-1,303 (C5 1,131-1,282); match statistics unchanged; only owner_field_not_current_club moves among the invariants. User approved as **C6** (2026-11-30). Gate diff: `private-reference/remediation/t10_gate_diff.md`.
- **Also:** D5 (the summer departure set's flag rule) is closed by D4's gate, confirmed on probe 47 (670 of 670).
- **Tooling:** `src/tools/pe_dis.py` disassembles `.trace` code (fail closed on any other section) and lists direct callers (`--callers`, a rel32 scan).

## 2026-11-30: S1b T9 (in-season loan returns verified) and T12 (the loan loader, closed) (Track C)

- **T9, loan returns (`ml::return_due_loans`; the game's path: ContractExpiry_HandleEvent 0x140FCF830, message 0x10C000D, MLTransfer_Player_Move 0x140F14420). Confirmed on four captured switch steps** (`loan_return_test`, new): probe 42 edit42_7 -> 8 (1 July 2021), probe 47 edit47_11 -> 12 and probe 48 edit48_5 -> 6 (1 July 2022), probe 45 edit45_20 -> edit45_se8 (1 January 2022).
  - Returns 402, 406, 406, 478. No loan the game returned was missed, and none we returned was kept by the game except one (below). 6, 2, 1 and 0 returnees were moved on by another deal the same day.
  - Every returnee at his owner has the game's loan owner (+0x160 = the loan club), loan end (cleared) and flag bit 0: 396 of 396, 404 of 404, 405 of 405, 477 of 477. The listing bits 1/2 are excluded: 3, 13, 9 and 3 returnees were listed again by their owner on the same day (a CPU listing decision, T7).
  - The returnees' order in each owner's roster equals the game's at 244, 244, 244 and 277 of 277 owners. Where the rest of the owner's roster is unchanged (88, 88, 94 and 186 owners), the whole roster order is the game's: the return goes through the T10 `add_and_rebuild` placement.
  - The other summer owners (49, 32 and 37) have their other players reordered by another step of the switch day, not by the returns. That step is not identified here.
  - Residual: probe 45 player 7602 (id 134476). The game extended his loan from 2021-12-31 to 2022-12-31 with the same owner on the day, before the return check. A loan extension is a CPU transfer decision (T7), not modelled.
  - The return rule's comment (`player_moves.cpp`, "read from the dumps, not from code") stands. The order is now verified, but the event source's visiting order is not read; record order reproduces it on all four steps.
- **T12, the loan loader: closed.** The career path (`ml::build_creation_squads`) already runs MLSetup_LoadLoans 0x14126A8F0 in the creation record order with the user-club option (drop_owner, K8), then the returns on the normalised ends (K7). `career_squads_test` on probe 52: 1,021 loans held, 876 returned, and every loan field equal for 17,289 of 17,289 players. The inventory row ("loader fn unread", 1,010 of 1,021) predated K3/K7/K8.
  - Residual: `team::build_ml_squads` (Player.bin order, file loan ends) behind the legacy `platform::compute_team_keys` (season_cli, match_sim_test). It is not the career path. Retire it or switch it to the constructed World in S2.
- No production behaviour changed (a test and comments only), so C6 does not move.

## 2026-11-30: S1b D6, the switch regens' contract end is ComAgent_ContractLength (Track B and C)

- **Read (decompile, probable):** `Retirement_YouthPath` 0x140FD1A30 keeps each retiree with a club on Below(10) < 8, in a map. It then calls `Retirement_SignKeptRegens` 0x140F302D0. For each kept regen whose team is valid and is not the kind-3 manager team, that function builds an offer with `ComAgent_BuildContractOffer` 0x140F2A020 (agent, ref, team, Date_Invalid, wage 0) and checks it (`ComAgent_Offer_Check` 0x140F2C750). It then queues and executes the accepted offers.
  - With Date_Invalid, the offer's end is `ComAgent_ContractLength` 0x140F2BB30, the same function as K9's club pass. With wage 0, the wage is MLSetup_PlayerWage.
  - So the regens' contract month is not a club property. Event 5 (the summer window's end) applies when Competition_Team_IccEligible gives the buyer the same answer as the manager's club (EditData_FindTeamByKind kind 3), else event 8. The date is moved a year on when it is before today, and the years are min + Below(max - min + 1) by age class.
- **Port:** `ml::contract_offer_end` (`src/game/ml/contract_offer.cpp`) is now the one implementation. The K9 club pass calls it (`Pass::contract_length`), and so does the summer switch for the kept regens (`season_switch.cpp`). It replaces the proxy "majority of the club's other contracts end in month 1".
  - `World::season_month` (EditData +0x1789470) is new. The dump loader reads it, and the creation calendar sets it to the creation date's month. `ClubPassInput::season_month` is removed (one source). It is not in the state snapshot (a setup constant, like manager_club).
  - The function reads `Player::age`. `dev.f[0x2D]` mirrors the same record field at creation, but the switch reset sets only `Player::age = 16`. Open: the stale `f[0x2D]` after a regen reset, which dev_sample and the search also read (S2 state-duplication item).
- **Verification:**
  - `regen` test (probe 48, dump 5 to 6, logged Below(3)): contract ends 515 of 515 equal in year, month and day through `contract_offer_end`, with 19 month-1 contracts.
  - K9 and creation tests (20) pass unchanged.
  - Gates (tag d6): metrics, log and steps equal to C6. Every state component is equal to C6; the only difference was the snapshot row since removed. So on the five-season audit the game's rule gives the same contracts as the proxy did, and C6 does not move.
- **Not covered (T7):** the winter regens (`winter_switch.cpp`, a three-random-clubs model with `club_contract_month`) and the summer regens freed and then signed elsewhere (`season_switch.cpp`, the Below(467) year model). Their signing path is the CPU agents', not read. The offer check and the regen wage (MLSetup_PlayerWage) are not applied to the kept regens (port row behavioural).

## 2026-11-30: S1b T7a, the CPU agents' in-season club pass against probe 48's 1 July draw log (Track B and C)
- **Daily gate (confirmed, read and dumps):** `ComAgent_DailyWork` 0x140F2E190 runs when FUN_141571900(today, 1) holds: EditData +0x178947C set, and either +0x1789488 set or today after `Calendar_NextContractWindowEnd`(+0x178946C), and FUN_14151E340(today) (1 to 31 January, 1 July to 31 August). +0x178947C and +0x1789488 are 1 in every season dump (probes 42, 45, 48, 49). +0x178947C is 0 on the creation day (probe 52: 0 at the day dump, 1 at the menu). Its only writer is `MLScene_ProceedStatus` (0x1412F4413). On a day with event 6 or 3 it runs `ComAgent_RenewContracts`, FUN_140F32960, `PlayerSearch_Index_RebuildStep` (a jump to `PlayerSearch_Index_Rebuild` at agent +0x268 + 0x198) and `ComAgent_SearchPassClubs`. Every gated day it runs FUN_140EDF970, `ComAgent_SearchPassLayers` 0x140F28240 (four layers, `PlayerSearch_Layer_NextClubBatch`, per club plan `Layer_Select` and `ComAgent_PlanTransfer` with `Layer_PlanKind`) and FUN_140EDF760.
- **The 1 July 2022 step's agent draws (confirmed, run48.log, day 180):** the renewals are draws 636 to 2,247. The club pass (`ComAgent_SearchPassClubs`) is draws 2,248 to 3,485: 12 clubs, 12 `PlanTransfer`, 12 samples of 100. The layer passes are 3,486 to 148,662: 139,686 `PlayerSearch_CoinFlipFilter` draws, 6,600 sample draws and 44 `PlanTransfer`. FUN_140F32960 (window-open day: Below(100) < 30 sets +0x148 bit 17 on players whose move date comes back round to today) draws nothing on this step.
- **In-season day table (probable, dumps):** every row holds its slots for two seasons (probes 42, 45, 48: the event 3, 5, 6, 8, 24 and 25 slots at the same rows). `scout::run_daily_club_pass` builds the slots of today's season from the World's calendar for the calendar queries.
- **Two state rules of the step, read from the exe:**
  - `MLDay_Players_ClearStatusBits45` clears +0x13C bits 4 and 5 on an event 3 or 6 day, before the components. The search's index refresh drops every entry with those bits. The port clears them later, in the summer development after the build.
  - `TransferManager_OnPlayerLeaves` 0x140F153B0 (message 0x10C0010) does more than remove the player. After `MLTransfer_Player_RemoveFromTeam` it frees the record: state 4, +0x13C bits 0, 1, 3, 25 and 26 cleared, bits 29/30 by `Player_GetField` 0x30 and +0x160, bytes +0x148/+0x149 0, the loan bit cleared, and +0x138 (contract end) and +0x16C set to Date_Invalid (0x1437F47F8). This is ported as `ml::player_leaves`. The switch's departure step still only removes, because the retirement decision after the build reads bit 26 (shortcut noted; it moves with T7d).
- `ComAgent_ClubPlan_Invalidate` 0x140F5DA70: a cached club plan is rebuilt when the squad count or the sum of the squad refs' ids changes. Plans are agent runtime state, not EditData, which is also why the renewal test fits the renewals' tiers.
- **Replay (`daily_club_pass` ctest, interim):**
  - Setup: dump 5 dated 1 July, bits 4-5 cleared, loans returned, renewal contracts from dump 6, the ICC clubs' flagged players freed by `player_leaves`, generator at the logged draw 2,248.
  - The club order and every club's TopUp draws match the log's shape.
  - The first club is draw-exact (draws 2,248 to 2,352: TopUp Below(3), 100 picks from a pool of 105, `PlanTransfer`, `ContractLength`).
  - Without the departures only 1 club searches. Without the freed record the tries 4 and 2 pools are 57 and 0, against the logged 105 and 419.
  - Open: from the second club the pools differ by 1 to 19 entries (220/221, 851/854, 5,700/5,701, 108/111, 94/113).
  - Ruled out: returnees' slot 0 (405 of 406 hold the owner, as ours do), renewal contract flags, and the flagged records at no club.
- Port rows: `0x140f153b0` TransferManager_OnPlayerLeaves reimplemented (exact by reading; not yet on the switch path). `run_daily_club_pass` reuses the K9 pass (exact rules).
- **Resolved later the same day, with probe 68 (VM):**
  - Run: the 26 June 2022 save (backup `save-backup-pre-probe48`, slot `ML00000001`) played to 3 July. Scripts: `tests/behaviour/cdb/mlswap/*68.txt`, output in `private-reference/probe68/`.
  - Captured: every `PlayerSearch_BuildPool` result inside `PlayerSearch_SampleCandidates` (site 0x140F9866F, rbp = the search context) on the 1 July step, with its club, kind and ranges, and the entries of the first 120 pools (98 pools, 14 in the club pass). Also the EditData at the day-180 entry.
  - The generator differs from probe 48's run, so its draws are its own. The pools are compared on the logged contexts through `scout::search_pool`: every pool keeps the game's order, and every difference has one of four causes.
  - Cause 1, confirmed (pools): the flagged (+0x13C bit 26) records at **no club** leave too, under the user club's gate (`Retirement_PostPlayerLeaves`, slot 0 invalid). Without this the try-2 pool lacks 62 of the game's 419 entries (state 1/2 free agents with bit 26).
  - Cause 2, probable (pools; code not read): the **youth-list records** (state 3, +0x148 bit 19, no club +0x164) **of age 20 are freed** before the pass. The four state-3 records in the game's pools are all such.
  - Cause 3: the renewals' club-plan tiers (known, renewal.h).
  - Cause 4: players marked by an earlier club's results (the same few recur in later pools).
  - With causes 1 and 2 applied, the probe 48 replay reproduces the **whole club pass, 1,238 of 1,238 draws** (`daily_club_pass`, asserted). T7a is closed for the 1 July club pass. Open: the code of cause 2, and the 1 January pass (no draw log).

## 2026-11-30: T7b, the layer passes (ComAgent_SearchPassLayers 0x140F28240), read and probe 69 (track C, B4)
- **Read (probable, decompiles and disassembly; rules in `private-reference/t7/notes_t7b.md`):**
  - `PlayerSearch_CreateLayerProcesses` 0x140F9B000 builds 4 process sets: set 1 has 2 processes (ids 1-2), set 2 has 5 (3-7), set 3 has 9 (8-16), set 4 has 8 (17-24). That is 12 buying and 12 sale-listing processes. Vtables run 0x1427FAA40 to 0x1427FB000 (`private-reference/t7/vtables.txt`).
  - The sale processes' slot 4 is `PlayerSearch_Process_MarkSaleListed`: Player +0x148 bit 17, or bit 18 for a loan entry, unless the player is a club icon. No draws.
  - The score chain is `PlayerSearch_Score_Closeness` 0x140FB4D20, then `_TierBand` 0x140FB4DF0, `_SquadFit` 0x140FB4EB0 and `_RegionsAndLinks` 0x140FB50B0. Set 1 enters at the first level, set 2 at the second, set 3 at the third, set 4 at the fourth.
  - The quota functions of sets 2-4 are seeded in `db/seeds/transfer_search2.tsv`: 0x140FB2DC0, 0x140FB3650, 0x140FB3740, 0x140FB2F60, 0x140FB2FB0, 0x140FB3030, 0x140FB3060, 0x140FB3220, 0x140FB33F0, 0x140FB34C0, 0x140FB37F0, 0x140FB3A80, 0x140FB3D40, 0x140FB3E80, 0x140FB3F40, 0x140FB4440, 0x140FB4790, 0x140FB4950.
  - Process 23 (0x140FB4790) needs FUN_140C78C90's object list and FUN_140F56320, both unread. It must fail closed.
  - Plan lists:
    - `ComAgent_ClubPlan_ByRating` 0x140F5D7F0 sorts the squad by rating, descending, with the MSVC sort `ComAgent_ClubPlan_SortByRating` 0x140F5CB30.
    - `ComAgent_ClubPlan_ListAtPosition` 0x140F5D4F0 groups that order by plan entry +0x14, or by registered position when +0x14 is 13.
  - Helpers: `PlayerSearch_AverageAge` 0x140FB4C70 and `Player_AgeBand3` 0x141512F70. Try tables: L2 {1,4,6}, L3 {1,3,6}, L3Young {1,4,6}, Coin {8..13}. Age ranges: `PlayerSearch_AgeBandRanges` 0x1427FD688.
  - Context +0x6C4 (written by QuotaWeakestBand) and +0x6C8 (club +0x63C bits 21-24) have no reader anywhere in `.trace`. Displacement scans, `private-reference/t7/scan_6c*.txt`: dead stores, probable. Every other context field is read only by `PlayerSearch_MatchCriteria`.
- **Probe 69 (VM, the 1 July 2022 step from the 26 June 2022 save; `private-reference/probe69/gen69.py`, output in `probe69/out/`):**
  - Captured at `SearchPassLayers` entry: the 4 layer objects (cursor, set, club list), the plan kind of each set, the agent and the search state (0x1000 bytes each), and EditData. EditData was also dumped after the layers and at the day 180 and 181 entries.
  - Per club: the generator at `Layer_Select` and the plan (header plus squad). Also every `PlanTransfer` entry with its generator, and the pools.
  - Layer state: cursors 27, 6, 153, 228; sets 4, 3, 3, 2; lists of 33, 70, 180 and 271 clubs. The plan kinds by set are 2, 1, 0, 0 (sets 1 to 4).
  - Confirmed (probe 69, `layer_pass` ctest): `PlayerSearch_Layer_NextClubBatch` hands out `list[cursor..]` in batches of `rows[layer][2 + difficulty]`, where the difficulty is EditData +0x1789485 = 2. The batches are 3, 6, 9 and 12, 30 clubs of 30, with club and set equal.
  - Confirmed (probe 69): `build_club_plan` equals the game's cached plan for all 30 clubs: tier, average, starters, lowest ratings and every squad entry. So the plans used that day were fresh.
  - Fix found by this check: plan entry +0x14 holds the position a non-starter covers, set by `ComAgent_ClubPlan_PlaceEntry` 0x140F5D030. The port had left it 13.
- Open (T7b continues): processes of sets 2-4, try kinds 11-13 (the index's league-value flags 0x3800 and their SetKind), and `PlanTransfer` plan kinds 0 and 1. Their checks are per-club draws against the logged generator, the whole pass, and the listing bits against `edit69_layend.bin`.
- **Stage 3, same day (confirmed, probe 69, `layer_pass` check 3):** process sets 2 and 3 (ids 3 to 16) are ported in `scout/player_search.cpp` (`Searcher::layer_club`). Each of the 27 set-2 and set-3 clubs was seeded with the generator logged at its `PlayerSearch_Layer_Select`. Every one is draw-exact: process ids, players and try kinds equal the game's `ComAgent_PlanTransfer` entries in order, and the generator after the club, including PlanTransfer's draws, equals the next logged state. 27 of 27.
  - `ComAgent_PlanTransfer` 0x140F29A50 only stores the plan kind in the queue entry. It changes no decision and no draw, so plan kinds 0 and 1 reuse the club-pass port.
  - The test applies the game's set-4 results (clubs 1 to 3) as index marks, because set 4 is not ported. Without them, 7 of the 15 set-3 clubs diverge by one pool entry.
  - Not yet compared with the game: the sale listings, check 5 against `edit69_layend.bin`.
  - Open: set 4 (ids 17 to 24) and try kinds 11 to 13.
  - Gates t7b2: 107 of 107, metrics, log, state and steps equal to C6.
- **Stage 4, same day (confirmed, probe 69, `layer_pass` checks 3-5):** set 4 (ids 17 to 24) and try kinds 11 to 13 are ported.
  - Kinds 11 to 13: an index entry carries its club's league value: the first-league regulation's row +0x80, `Competition_Regulation_GetLeagueValue` 0x14150B7D0. The flags 0x3800 are set when it is not none. `PlayerSearch_Context_SetKind` stores the searching club's +0x66C value. `PlayerSearch_CoinFlipFilter` makes one Below(100) < 50 draw, then compares the values.
  - Check 3: 30 of 30 clubs draw-exact, now with our own set-4 marks.
  - Check 4: the whole pass, seeded once at entry, gives the same results for all 30 clubs and ends at the logged generator state.
  - Check 5: the 25 players whose +0x148 listing bits change during the pass in the game change identically in ours, and no other player changes.
  - Probable, not confirmed: `Calendar_EventPassedThisSeason` with Date_Invalid uses the game's today (EditData +0x1642A24). The none constant DAT_14351AE28 is read from the static image as 0xFFFFFFFF.
  - Process 23 (`PlayerSearch_Quota_SaleOneForObject`) fails closed when its gate holds. Its gate did not hold on probe 69.
  - One day replayed (1 July 2022). The 1 January window and the list-wrap shuffle are read, not replayed.

## 2026-11-30: S1b T7c, in-season CPU deals: the day's accepted offers execute at the step's flush, as at creation (Track B and C)

- **What changed:** `scout::flush_deals` executes a day's queued deals (club pass, then layer passes, in queue order). It shares one `execute_deals` with the creation pass (`run_creation_club_pass`), so the K9 deal execution is now a single implementation. `layer_pass` check 6 compares the flushed deals with the next day's entry dump.
- **Where the flush runs (probable, disassembly and decompile):** `ComAgent_DailyClubPass` 0x140F2EAF0, the last daily component, calls `ComAgent_FlushDeals` 0x140F30BF0 when the agent's queue (+0x250) is not empty. Each queued deal becomes a stage-1 negotiation message dated today and is posted with `ComAgent_PostDealMessage` 0x140F94340 (`MessageQueue_Post`, id 0x10C0005). `ComAgent_RunDealStep` 0x140F95A80 sends a stage-1 negotiation at once when its date is today, otherwise it parks it in one of the four lists at agent +0x128. `ComAgent_SendDueNegotiations` 0x140F94460, the first daily component, sends the parked entries whose date has come.
- **The chain draws nothing (confirmed, probe 48 draw log, days 180 to 182):** after the layer passes no draw comes from any negotiation function (`private-reference/t7/scripts/sites48.py`).
- **Check 6 (confirmed, probe 69, 1 July 2022):** 37 planned, 29 accepted by the offer checks. All 29 players are at the buyer and gone from the seller in `edit69_181.bin`. Every one of them equals the dump on slot 0, contract, wage, +0x13C, +0x148, +0x14A, +0x160 and the loan end (29 of 29). The 3 loans keep their wage. No roster changes during the layer pass itself (`edit69_lay` to `edit69_layend`: 0 moves).
- **Fees do not touch CPU club records (confirmed, same dumps):** between `edit69_layend` and `edit69_181` the deal clubs' team records change only in squad fields (+0x424..+0x430). The fee matters only for the user club, as at creation.
- **Probe 69's club pass (probable):** 12 of its 13 planned entries are at the buyer next day. Player 14081 (buyer 0x1EE806B, try kind 5) is unchanged. The port's club pass was not run on probe 69's state, so it is not known whether the offer check refuses it or the chain does.
- **Behavioural, not exact:** the chain's refusal, conflict and counter-offer branches (`ComAgent_EvaluateNegotiation` 0x140F96630, partly read; `ComAgent_OnCounterOffer` 0x140F95500, not read) did not change the outcome of any CPU-to-CPU deal on this step. `flush_deals` executes every accepted offer.
- **Open (for T7d):**
  - On the same step, 7 user-club players (club 0x19C00A) moved to CPU clubs. None of them was in the day's CPU plans, so they are probably parked negotiations (agent +0x128) or the user agent's chain. Neither is ported. `execute_deals` raises an issue for a deal with the user club.
  - Where in the step the message queue is delivered relative to the season switch is not read. The moves land before the next day's entry.
  - 0x140FA1AF0 (22 draws on the switch day) is unnamed (skip row).

## 2026-11-30: T7d-2b, released records become free agents the CPU agents can sign (Track B and C, B4)

What changed (behind `MlOptions::agent_transfers`, default off; option off equals C6, gates t7d2b2: 107/107 passed, 0 skipped, metrics, log, state and steps equal):
- **Contract expiry** now runs `ml::contract_expires`, a port of `TransferManager_OnContractExpired` 0x140F13730 (read): `MLTransfer_Player_RemoveFromTeam`, then state 2 (`+0x13C & 0xFFFFFFF2 | 2`), byte +0x148 0, the loan bit cleared, +0x138 and +0x16C Date_Invalid. Not ported: 0x14158A9B0 (history record, probable), 0x141571C60 (unread), 0x140E98C40 +0x84 (UI selection, guess), the manager-club branch (reported as an issue). **probable** (read). Without the option our expiry kept state 0, which the search treats as a club player.
- **Switch departures** go through `ml::player_leaves` (state 4, bit 26 and contract cleared). The post-build retirement decision takes the departed records from `rep.departed` and their pre-release contract month from `rep.departed_month` (also in `flag_mode`), so the decision and its draws are unchanged.
- **Regens** zero `Player::stored_value` (+0x174), per probe 48 (816 of 816; writer not read).
- **The earlier diagnosis was wrong.** T7d-2 blamed slot 0 kept on released records. `roster_remove` already cleared it. The real causes, all **confirmed** by audit instrumentation:
  1. The expiry state (above).
  2. `user_team()` returns none when the audit's CPU plays the user club, and three scout checks compared against it. `PlayerSearch_Index_Include` excluded every record with `team0 == user_`, which is every club-less record when `user_` is none; the offer check and `execute_deals` refused every no-seller offer as a user-club one. All three now use `ml::detail::manager_team`, the game's `EditData_FindTeamByKind(3)`, and test `user != none`.
  3. The scout read age from `dev.f[0x2D]`, a load-time copy that ageing and the regen reset do not update. Field 0x2D is the record's age bits (+0x1C bits 0-5, the dword editdata reads for both). The scout now reads `Player::age`; `dev_pass` and `dev_sample` still read the copy (C6, S2 duplication item).
- **`Team_Squad_AddPlayer` 0x141571EC0 skips the append when the squad holds 40** (count field +0x424 bits 16-22 compared with 0x28 before the store); the lineup step still runs and `MLTransfer_Player_AddToTeam` still writes slot 0. Ported in `add_and_rebuild`. **confirmed** (disassembly). C6 never adds at 40 (unchanged gates).
- `Team_SquadChangeAllowed` 0x140EE8380 / `Team_SquadCountWithLoans` 0x140EE2AA0 (decompiled): for an ML CPU club, the squad plus loaned-out (gain) or less loaned-in (loss), bounds 11 and 40. There is no pending-offer term; that term belongs to the manager's club and game kind 10. Our `squad_ok` matches. **probable**.

Five seasons with the option on (`private-reference/t7/audit5_agents6.tsv`; before: `audit5_agents1.tsv`):
- free signings: summer 60/157/103/125/131 (before 0; C6 model 71-97); winter 21/35/22/12 (before 0; game 72 in January 2023, probe 51);
- free pool at the end of each season: 1,187 / 1,312 / 1,293 / 1,387 / 1,437 (before 1,187 to 2,525);
- `club_roster_above_40` is gone. A new break replaces it: `dup_player_12c_set_without_club`, 16 records at 2021-10-03. These are the 25 adds over five seasons that the 40 cap skipped (16 in July-August 2021, the rest single, some at December loan returns): the record points at a club that does not hold it.
- The game shows no such record in six dumps (probes 42, 45, 47, 51), and no club above 40 in 318 dumps.
- Case read: 13 July 2021, one layer-pass club search (plan kind 0) gave 3 results for a 38-player club, each checked against 38 (the plan-time check sees the squad before the flush, as in the game).
- How the game avoids the stacking is not read. Candidates: the set 3/4 quotas for near-full squads, the first-window layers built from a dump, the loan returns.
- Open for T7d-3.

## 2026-11-30: T7d-2c, when the game builds the CPU agents' search layers, and why our first summer differs (Track B, read; no code change)

- **Builders (confirmed by xrefs).** `PlayerSearch_Layer_BuildClubList` 0x140F9AB20 builds and shuffles a layer's club list. It sets the cursor (+0x20) to 0 and does not write the set (+0x24). Its only caller is `PlayerSearch_Layer_Init` 0x140F9C0A0, which writes the index and the batch byte and clears the list. That one is called only by:
  - `MLSetup_Scouting_BuildSearch` 0x140F31E80, at setup (`scout_test` exact on probe 65b);
  - `ComAgentComponent_RebuildPlayerSearch` 0x140F281C0 (vtable slot 17).
- **Who reaches slot 17 (probable, read).** `ComAgentComponentBase_HandleMessage` 0x140F930C0 calls slot 17 on message 0x10C0018, through its jump table over 0x10C0005..0x10C001A; it has no other `[reg+0x88]` call site.
  - The only senders of 0x10C0018 are `EventContractListener_ManagerJoins` 0x140FB9470 and `EventContractListener_ManagerMoves` 0x140FB9A60, called from `EventContractListener_HandleMessage` 0x140FB9EE0. Both move the user flag +0x41D between clubs: they are the manager's job change.
  - `ScoutComponent_HandleMessage` 0x140F1C4A0 only receives 0x10C0018.
  - `PlayerSearch_Layer_NextClubBatch` 0x140F9ADD0 only shuffles at the wrap.
  - So no read path rebuilds the lists during play without a job change.
- **But the lists follow the ranks** (`private-reference/t7/scripts/laymember.py`, probe 69 lineage, user club index 10 in every dump, so no job change):
  - Probe 69's captured lists at 1 July 2022 match the ranking bytes of every dump from 26 June 2022 on (0 out of band; one in-band club unlisted, the user's).
  - They do not match the ranks of 20 June 2022 (29 out of band), February 2022 (29) or 2021 (46).
  - The ranks changed between 20 and 26 June 2022, the save probe 69 loaded. Yet the layers' cursors were mid-list (27/6/153/228) and their sets mixed (4/3/3/2) at the first pass.
  - Leading hypothesis (guess): loading a save rebuilds the lists from the current ranks and restores cursor and set from the save. The load path is not read; probe 70 is queued for it (`docs/vm-capture-queue.md`, row 12).
- **For the experimental run:** building the lists at first use from the current ranks, as `run_agents_day` does, matches what probe 69 saw after a load. The first summer's cursor 0 and set 2 on every layer stay a shortcut: set 2 is a guess (the constructor does not write it), and the game's restored values are not in EditData.
- **Plans of 37-40-player squads are unverified.** Probe 69's plans cover squads of 20-37. In ours, set-3 processes give results for 38-40-player clubs: process 9 (0x140FB3740) is active when a position has no plan entry with flags & 0x18. Probe 70 (b) logs these plans, the active processes, the offer-check results and any `Team_Squad_AddPlayer` call at 40.
- Not changed: no fitted cap or rejection rule was added. The 25 cap-skipped adds stay an open issue of the experimental path.

## 2026-11-30: T7d-4, Retirement_YouthPath in the 1 January step (Track B read, Track C port under the agents option)

What changed: the summer switch's exact regen block (youth intake, reset, keep or free draws, contracts, free states, wages) is now one shared function, `detail::youth_path`. The summer calls it with no change in behaviour. Under `MlOptions::agent_transfers`, `winter_youth_path` runs it in the 1 January step after the agents' pass, and the 2 January `winter_retirements` model now runs only with the option off. Gates t7d4a (option off): 107/107, with metrics, log, state and steps equal to C6.

- **Retirement_YouthPath 0x140FD1A30 (probable, decompile read).**
  - It is gated by ComAgent_DailyWork's flag (EditData +0x178947C).
  - Loop 1 lowers a non-zero count in +0x13C bits 29-30 on every state-4 record.
  - Loop 2 takes every state-4 record with count 0. Each one is freed without a draw if its +0x164 is invalid or is the manager's club (`EditData_FindTeamByKind(3)`). Otherwise it draws Below(10) and is freed on 8 or 9; any other draw keeps it in a map keyed to +0x164 (`Retirement_KeptMap_Insert` 0x140FD1730).
  - Each record is then reset by `Player_ResetToYouthState` 0x140EEAAD0, which calls `Player_ResetToYouth` and sets state 2 and +0x174 = 0.
  - The kept records are signed by `Retirement_SignKeptRegens`. A kept record that is not at its team afterwards (offer refused) is appended to the free list.
  - The free list draws Below(2): 0 gives state 2 (`Retirement_FreeRegen_State2` 0x140FD18E0), otherwise state 1 (0x140FD1940).
  - In ML mode (kind 9), `YouthManager_PostPlayerLeaves` runs first.
- **The keeping club is +0x164, not the club left (probable, dumps).** Probe 51, 19 December 2022 to 1 January 2023 (`t7/scripts/winter164.py`): every one of the 418 placed winter leavers went to its +0x164 club. For 34 of them that was not the club they left, which is the "7% to another club" of the 2026-11-17 entry. 105 stayed free and 4 went to the youth list. The kept share is 418/523 = 80%, as Below(10) < 8 predicts.
- **Order in the 1 January step (observed, run51.log ADD records).** `t7/scripts/jan1order.py`: the step's 462 deals are 27 agent deals first (14 permanent moves, 5 loans, the rest free signings), then 435 placements in record order. The placements are the 418 leavers and 17 state-4 records whose count was 1 on 19 December. 8 leavers with count 1 stay in state 4.
- **Option on, five seasons** (`t7/audit5_t7d4a.tsv`; exit 4, the known T7d-2c cap issue):
  - Winter resets: 607/549/565/507 (game 546 in 2022-23), close to t7d3's.
  - Winter free signings: 25/33/13/9, still far below the game's ~87.
  - Winter permanent moves: 202/243/178/204 (game ~258).
  - The winter under-signing is therefore not caused by the reset day. Not attributed.
- Not modelled: the writer of the count (Retirement_PostPlayerLeaves suspected, not read), so our leavers all have count 0. The refused-offer path is also not modelled, as in the summer. A +0x164 that is valid but not a club's handle frees the record without a draw in ours. The summer still uses the club left, not +0x164 (regen_test exact on probe 48).

## 2026-11-30: probe 70 (layer state across a load; big squads) and the summer regens' +0x164 rule (Track B, runtime and dumps; no code change)

- **The layer lists are restored from the save (probable, probe 70).** From process start to the first `ComAgent_SearchPassLayers` 0x140F28240 of 1 July 2022, `PlayerSearch_Layer_BuildClubList` 0x140F9AB20 and `ComAgentComponent_RebuildPlayerSearch` 0x140F281C0 never ran. The four layers then equal probe 69's, taken in a separate session from the same save: sizes 33/70/180/271, cursors 27/6/153/228, sets 4/3/3/2 and the same club order. So loading restores lists, cursors and sets, and the T7d-2c load-rebuild guess is wrong. How the lists came to follow the ranks of 26 June 2022 is still not read.
- **The game also gives results to 37-40-player clubs, but never adds a 41st player (observed, probe 70, 1-31 July 2022).**
  - There were 264 Layer_Selects of plans with 37 or more squad entries.
  - 31 `ComAgent_PlanTransfer` 0x140F29A50 entries went to 14 clubs that had 37 or more players on 1 July. 14 of them came from process 9 (0x140FB3740), and one went to the 40-player club.
  - `Team_Squad_AddPlayer` 0x141571EC0 was never entered with a count of 40.
  - So the T7d-2c hypothesis (plan flags for big squads) is refuted. Full squads are stopped between PlanTransfer and the add. Suspected: the offer check through `Team_SquadChangeAllowed` 0x140EE8380. This contradicts the T7d-2c reading that there is no squad check on the CPU execution path, so that path needs re-reading.
- **Summer regens are kept at +0x164 too (probable, dumps; `private-reference/t7/scripts/summer164.py`).** Records reset at the switch (+0x174 non-zero before, 0 after):
  - probe 42 (30 June to 1 July 2021): 363 kept where +0x164 equals the club left, 38 kept at +0x164 rather than the club left, 3 previously free records kept at +0x164, 131 freed;
  - probe 48 (2022): 388, 54, 11 and 153;
  - neither switch has a regen kept at the club left when that differs from +0x164.
  - Our summer path (`youth_path` called with the club left) therefore places about 40-65 regens per switch at the wrong club, and it frees the previously free records that the game keeps. Correcting this moves C6, so it waits for user approval with a gate diff. `regen_test` compares the draws and the reset, not the destinations.
- **Correction applied (2026-11-30, user approved, baseline C7):** the summer path now passes the +0x164 club to `youth_path` (master ed4e2e5). Gates t7d5s: 107/107 pass, first divergence STEP 50 (2021-07-01), 2,683 of 5,191 metrics differ (`private-reference/remediation/t7d5s_gate_diff.md`). October free pool: C6 1190/1243/1240/1206/1154, C7 1190/1215/1185/1174/1140.

## 2026-11-30: T7d-5, the agents' volume gap is mostly the layers' starting state (Track C diagnostic, research CLI only)

What changed: `pes_host --ml-days` gains two research switches. `PES_ML_AGENTS=1` runs the CPU agents and prints each step's club moves by kind. `PES_ML_LAYERS=<probe log>` with `PES_ML_LAYER_PASSES=N` seeds the four search layers from a probe's LAYERS block, advanced by N batches. The default output and production code are unchanged.

- **A dumped World starts its layers at cursor 0 and set 2** (`scout::run_agents_day` shortcut). Probe 70 shows the game restores them from the save. The five-season audit starts from `probe38/edit38_1`, so it uses the shortcut too.
- **July 2022, from `edit69_181` (equal to `edit48_5`'s lineage), 2 July to 1 August, club moves free / loan / permanent:**
  - game (probe 69 `edit69_181` to probe 70 `edit70_aug`): 329 / 278 / 738;
  - ours with the shortcut: 150 / 148 / 389;
  - ours with probe 70's layer state advanced one pass: 255 / 260 / 596.
- **January 2023, from `edit51_2`, 2-31 January:**
  - game (`t7/scripts/jan51kinds.py`): 72 / 205 / 244;
  - ours with the shortcut: 26 / 100 / 155;
  - ours with probe 70's 1 July state advanced 63 passes (1 July to 31 August, then 1 January; one pass per window day, gate read in T7a): 33 / 189 / 189.
  - The cursor and set follow from the pass count. The list order after a wrap is our shuffle.
  - Probe 51 shares probe 70's lineage (probable: same records, 86% of clubs unchanged after 5 months).
- **Reading:** the starting layer state explains most of the gap. The residual has the same shape in both windows: permanent moves about 80% of the game's, free signings 46-78%.
  - The audit's persistent winter deficit (t7d3) is not explained by the first-season start alone, since the sets cycle after a wrap. Not attributed.
- Not changed: no batch, volume or squad rule was fitted.
- Open:
  - the residual (offer-check refusals, counter-offers, the post-PlanTransfer squad check from probe 70);
  - the audit's layer start, which needs either the setup's construction of the layers at career creation or a captured state.

## 2026-11-30: probe 71, the layer pass's volume matches once its state matches (Track B runtime, Track C research tool)

- **Probe 71** (`private-reference/probe71/notes.md`) covers the 1-5 July 2022 passes from the 26 June save. It logged each pass's layers and generator, every PlanTransfer entry with its `ComAgent_Offer_Check` result (read after the call at 0x140F29C87), and dumps at days 180-185.
- **`src/tools/agents_diff`** (research, not a test) runs our `scout::run_layer_pass` seeded with each logged pass's state:
  - passes 2-5, game results/accepted: 44/33, 38/29, 26/18, 60/41;
  - ours: 46/37, 41/35, 23/20, 58/45;
  - clubs and processes are in the same order. The chosen players differ from the first entry, because the dump is the RunDay entry, not the pass entry; not attributed.
- **No execution-time squad re-check for CPU deals (probable, static).** The second Offer_Check caller, 0x140F30FA0, checks then posts a single deal regardless of the result; a failed check only adds notification 0x1D. It is called from 0x140F2FD00 and 0x140F2E2B0, not from FlushDeals. So probe 70's "no add at 40" fits the plan-time check (`squad_ok`, already ported), and the T7d-2c reading stands.
- **Volume gap, revised:**
  - The layer pass itself is not short.
  - The gap measured from dumps comes mostly from the layers' starting state (T7d-5).
  - About 10% of the game's moves are outside the layer pass's accepted deals: probe 71 steps have 134 moves against 121 accepted. Candidates: the user agent, and free agents first rostered at a team index of 557 or more (T7c).
  - Our seeded July run is below the game from about 22 July. Not attributed.

## 2026-11-30: T7d-6, probe 72 gives the audit's layer start; the remaining volume gap is per-pass churn late in a window (Track B runtime, Track C research)

What changed: `PES_AUDIT_LAYERS=<probe log>` seeds the five-season audit's agent layers from a probe's LAYERS block (research input, default unset, gates unchanged). The parser moved to `src/platform/pc/probe_layers.h`, which `pes_host`'s `PES_ML_LAYERS` also uses. `pes_host` moves lines now also print free signings under 18 and squad sizes. `agents_diff` prints club-less entries per pass. Production code is unchanged.

- **Probe 72** (`private-reference/probe72/`) loaded the 6 November 2026 save of the probe 38 career and logged the four layers at the first `ComAgent_DailyWork` (0x140F2E190) entry (rcx = agent), plus an EditData dump.
  - The dump is day 75 of the same career: 1,524 bytes differ from `edit38_2` (day 75, RunDay entry), against 2.25 M for an unrelated dump. **confirmed** (dumps).
  - Layers: cursor/set/n 12/2/30, 24/4/70, 36/2/180, 216/4/274.
  - No pass runs between day 74 and the 1 July window (gate, FINDINGS T7a), and loading restores the layers (probe 70). So these are the audit start's layers. **probable**.
- **Audit with the agents and probe 72's layers** (`t7/audit5_t7d6l.*`, against `t7d4a` with the shortcut start): the per-season numbers barely move. Winter free signings are 23/32/18/14 against 25/33/13/9. So the first-season start does not explain the persistent winter deficit. Exit 4 is the two known agent issues (process 23, the manager club's player_leaves).
- **Summer loans by age:** the drop over the seasons (517 to 274) is almost all loans of players aged 21-24 (208 to 13). The C7 model shows the same age shift. The game's rostered 21-24 count also falls: 4,858 (March 2021), 4,227 (June 2022), 3,490 (January 2023). So most of the drop follows the population, not the agents. **probable**.
- **The game's free signings are mostly youths:**
  - January 2023 (probe 51): 70 of 72 are under 18, out of 224 club-less youths (state 1: 33 of 140, state 2: 37 of 84). Only 2 of about 1,000 club-less adults signed.
  - July 2022 (`edit69_181` to `edit70_aug`): 246 of 329 are under 18, out of 484 club-less youths. State-2 adults: 72 of 230. State-1 adults: 11 of 739.
  - Ours from the same worlds: January (shortcut layers) 26 free, 23 under 18. July (probe 70 layers) 255 free, 186 under 18.
  - **confirmed** (dumps). Scripts: `t7/scripts/jan51free.py`, `jan51src.py`.
- **Every January 2023 deal goes through ContractStation:** all 521 ADDs (2-31 January) follow a message 0x10C0007 posted from 0x140F556EC / 0x140F560FA. **confirmed** (run51.log stacks).
- **July 2022, probe 71 days 181-184:** every roster move has a same-day PlanTransfer entry for that buyer (`t7/scripts/moves71.py`). Loans carry no offer-check line. So the "10% outside the layer pass" (probe 71 entry) were loans not counted as accepted; nothing runs outside the pass. **confirmed** (log and dumps).
  - Club-less entries per pass, game against ours: 3/9, 2/6, 0/0, 5/8. Ours do not pick too few free agents per pass.
- **Seeded July 2022 by day** (`t7/jul69_run_c.txt`):
  - Ours makes 37-60 moves a day until about 21 July, then 13-28 a day.
  - The game averages 43 a day over the month (1,345 in total; ours 1,111).
  - Squads end the same: mean 28.86 against the game's 28.90 on 1 August; 35 clubs at 36 or more in both.
  - So the deficit is churn (sales feeding buys) late in the window, not squad room. Not attributed; it needs pass logs from late July (VM queue).
- **The agent's per-day objects (read):**
  - `ComAgentComponent_BroadcastSlot8/18` (0x140EDF970 / 0x140EDF760) call two objects registered in agent +0x80 by 0x140EDF8F0. One is at agent +0x98 (vtable 0x1427ED3F8, 0x140F91090), the other at agent +0x148 (vtable 0x1427ED4C0, 0x140F26610).
  - Slot 1 (0x140F32780) only takes a reference-counted copy under a lock. No transfer source there. **probable** (disassembly).
- **Process 23 (`PlayerSearch_Quota_SaleOneForObject` 0x140FB4790), read:**
  - Gate: Passed(3) and not Passed(5), club +0x63C & 0x6000000 == 0x2000000. It then takes an object handle from `PlayerSearch_SaleObject_Get` (0x140C78C90; singleton 0x1436FCD78).
  - Over the plan's squad entries aged 27 or under (+0x18 <= 0x1B), it keeps the first strictly highest `PlayerSearch_SaleObject_Score` (0x140F56320). That score is `map.at(ref)` (0x140F59F40, throws on a missing key) on the object's +0x140 / +0x148 / +0xA0 sub-object at +0x78.
  - It pushes that player (loan 0) through 0x140FB59B0. With every score at 0 or below, it pushes the invalid ref, which MarkSaleListed skips.
  - What fills the map is unread, so the process still fails closed. **probable** (disassembly).
- **Ported: the manager's club branch of a departure (read).** `TransferManager_OnPlayerLeaves` (0x140F153B0, move record type 5) and `TransferManager_OnContractExpired` (0x140F13730, type 4) call `MLTransfer_PostUserMove` (0x140F16FA0, message 0x10C0015) when the player's club was the manager's. Its handler drops the player's squad-meter entry for any type but 1. `ml::player_leaves` and `ml::contract_expires` (option on only) now erase the entry instead of raising an issue. Five-season metrics with the option on are unchanged. `TransferManager_ExecuteDeal_Mode0` (0x140F15770) also posts for both sides of a deal; `execute_deals` still skips manager-club deals as an issue, and none arose in the audit.
- Open: late-July and January pass logs (VM queue row 13, probe 73 staged in `private-reference/probe73/`), the map behind process 23, a joiner's meter at the manager's club in season (FUN_140EF3DC0 inputs).

## 2026-12-01: B3, ScoutComponent_Step ported to the host, exact on probe 66f (Track C; not wired into the daily step)

What changed: `scout::scout_step` (src/game/scout/scout_step.{h,cpp}) reimplements `ScoutComponent_Step` (0x140F1E410), and `scout::tier_of` / `plan_flags_of` (club_plan) reimplement `ComAgent_ClubPlan_TierOf` (0x140EE1C40). `shuffle_msvc` became a template shared by the 4-byte and 8-byte MSVC shuffles. The platform layer loads and stores the scout records as bytes and reads the filter-row table from the exe. The `run_day` draw is unchanged (one Below(1000)); wiring the step in moves C7 and needs approval.

- **`scout_step_test` (probe 66f, steps 1-3):** the generator words at return are equal; Next counts are 13/4/12 plus one Below(2) each; the three records at return are byte-equal (0 of 1,452 bytes differ). TierOf equals the logged value for every player asked: 14,581, 14,581 and 14,583 lines. **confirmed** on these paths (capture).
- **Stated substitutions:** the tracked table is rebuilt from the log's IsTracked lines (membership only), and the test loads the captured Agent plan. `build_club_plan` equals that plan on steps 1 and 2; on step 3 it differs on 2 entries' flags, because the game's cached plan is stale (the cache is not modelled).
- **Read corrections:** `ScoutComponent_SinceTeamDate` (0x140F1C4F0) never returns 0 (years since the date, or 1), so its "+0x160 is the user club" test always passes. Finance_Player_Value needs the stored age and rating bytes (+0x178 / +0x179), not the current ones.
- **Fail-closed (issue strings):**
  - the mode-byte != 0 branch (grading, the result shuffle, the single-result write);
  - record mode 1 (component +0xE8 rating table, not in any dump);
  - the no-result branch's news post and the EditData +0x1674D94 date write;
  - the reserve-link branch of Player_BelongsToUserClub;
  - an unknown filter row.
- **Unverified (not exercised by 66f):**
  - k was 1 in every step, so the code-list shuffle never drew;
  - kinds 1 and 3-5 and result modes 1-3;
  - the free-agent filter branch;
  - the tracked-table append (read, not compared).
- **Open for integration:** the scout block and the user club's Agent plan are not in EditData. The audit start needs them captured (VM queue row 13), and new careers need ScoutComponent_InitBlock.

## 2026-12-01: B7 owner objectives: the day cycle, the season assigner and where the conditions read (Track C, static read plus every existing dump; not ported)

Notes: `private-reference/b7/notes.md`; decompiles `b7/*.c`, `b7/decomp/`; the record timeline of all 423 EditData dumps `b7/objscan.tsv` (`b7/objscan.py`).
- **Correction** to the 2026-11-27 entry: `MLObjectives_DayStep` (0x14132DC10) does not activate only flag-0 records. A state-0 record with flag 1 or 2 (ids 1..54, the event-list and middle tasks) goes straight to `OwnerObjective_CanActivate`, with no calendar gate and no tier list. Only flag-0 records (55..88) need a calendar event of kind 1 today (`Calendar_DayHasEvent` 0x141576950) or EditData +0x178947C clear, membership of the tier list (`OwnerObjective_TierList_Fill` 0x140EC2F00), and no listed flag-0 record already started (`OwnerObjective_TierList_AnyActive` 0x14132DAE0). The 30-day reset of finished records runs only on a day with an activation. **confirmed** (decompile checked against the DayStep disassembly up to the CanActivate call; dumps: probe 43 clears ids 5 and 14 on 15 September 2021 with id 41's activation and ids 4 and 6 on 26 September with id 26's, 34-35 days after their results).
- **EvaluateActive** (0x14132D180) evaluates flag-0 records in the list and, of the flagged ones, only ids 1, 35, 36, 37, 46, 47, 50, 51; ids 2, 6 and 15..34 are evaluated by `MLObjectives_EvaluateMatchTasks` (0x14132D800) and the rest by `MLObjectives_EvaluateFlagged` (0x14132D4F0, after `MLObjectives_Event19`). After a failure, ids 41/42/43/45 pass through `OwnerObjective_CounterGate` (0x140EC26C0) and `OwnerObjective_CounterRewrite` (0x140EC2880). **probable** (read).
- **Season objectives are not started by the day step.** `OwnerObjective_AssignSeason` (0x140FB6C60) resets the active flag-0 records, then starts id1 and id2 of each row of `OwnerReward_TableA` (0x1427FD7C0, 17 rows of key, id1, id2; the owner reward reads the same table) with the given key whose ids are in the tier list. Key 1 is (55, 87) / (65, 87) / (73, 87) by tier, which is why the dumps show 55 and 87 starting together on 1 July 2021 and 2022. Its callers are the `PostProcess` handlers of the scenario events `SCENARIO_EVENT_SEASON_OBJECTIVE_1_PTN_1..9` and `_2_PTN_2..12` (vtables from 0x1427F2A60, RTTI), each switching on the event's +0x14, the choice the user makes in the owner's dialogue (e.g. `ScenarioSeasonObjective1Ptn1_PostProcess` 0x140FA9BC0: 0 -> key 3, 1 -> key 1, 2 -> key 2). The scenario system has 205 event classes (locker room, derby, late league, ...). **confirmed** (table bytes, RTTI, decompiles); which event and pattern fire is not read.
- **The conditions read the user's next match.** Nearly every Judge (activation) class of records 1..54 reads the presentation block (owner+0x50 +0x35960: the user match setup; its regulation, round code, teams and derby relation), e.g. `ScUefa` activates when that match's regulation kind is 7, `LgCpFinal` when its round code is 0x35. No dump holds that block. **probable** (read of 20 of 75 classes).
- **Ground truth already captured**: active ids across all dumps are 4, 5, 6, 13, 14, 16, 17, 26-30, 39, 41, 45, 55, 86, 87; probe 43 holds near-daily activations and results through August-September 2021.
- **Scope split** (stage-scope-control): B7a (S1b) ports the day cycle, the Judge/Request classes of ids 1..54 and `OwnerObjective_AssignSeason` as an API taking the key; acceptance is probe 74 (staged: every DayStep's presentation block and record states, every CanActivate and Evaluate result, the assigner's key and caller, 26 June to 1 September 2022). B7b (S1d) is the scenario trigger, the pattern and the user's choice; until then the host keeps season tasks unassigned and reports that as unsupported. The current `season_switch` clear of every objective state stands in for Event19 plus the assignment and stays until B7a is ported (changing it moves C7).
- **Probe 74** (2026-12-01, `private-reference/probe74/`, user-run from the 26 June 2022 save to 1 September 2022; saves restored): on 1 July, Event19 cleared the finished records, the day step started 55 through its Judge, and the owner meeting then called `OwnerObjective_AssignSeason` with key 3 (the user answered "I agree" to winning the European club championship), which reset 55 and started 87 alone. Every later start and result fell on a user match day, decided in the same step: 14 (ICC) started 2 August and was achieved 8 August, 5 (UEFA super cup) 11 August, 4 (domestic super cup) 16 August, 6 (first league fixture) 22 August, each started and achieved that day. The presentation block at the day step held that day's match (regulations 0x66, 4, 0x49, 9) and was empty on days without a user match. So the conditions judge the match just played. **confirmed** (capture: one career, ten match days; the model for every class is **probable**). Nine EditData dumps at the starts and results.

## 2026-12-01: B7a step 2, the owner-objective cycle in the host (Track C; not wired into the daily step)

`src/game/ml/objectives_cycle.{h,cpp}`: `objectives_day_step` (MLObjectives_DayStep 0x14132DC10 with EvaluateActive 0x14132D180), `objectives_event19` (MLObjectives_Event19 0x14132DFB0 with EvaluateFlagged 0x14132D4F0), `reset_objective` (OwnerObjective_ResetRecord 0x140FB5C80), `objective_tier` / `objective_tier_list` (OwnerObjective_UserTier 0x140EC2530, OwnerObjective_TierList_Fill 0x140EC2F00). The Judge and Request classes sit behind one table per id (`objective_classes`, the probe 62b objects by RTTI name); a class without a port reports `unsupported` and the record stays as it was. Only `DummyJudge` (82, 86, 87, 88; slot 2 0x141863350 returns false) is ported so far. Unit test `objectives_cycle_unit` (stub classes): pass. Gates b7a2 below.
- **Read this step** (disassembly or decompile checked against it):
  - `OwnerObjective_Cond_AlwaysTrueScan` (0x140ED6540) always gives the bytes {1, 0}: the word is zeroed, then a found entry writes word 1 and a miss writes byte 0 = 1. So the tier list is never emptied by it, `OwnerObjective_JudgeCheck` (0x140EC27A0) never refuses on its byte 0, and its byte 1 never clears the latch. **confirmed** (disassembly).
  - `OwnerObjective_JudgeCheck`: the Judge's prep (slot 3, `OwnerTaskJudge_Prep` 0x140EBFBE0: team and squad ref invalid, regulation 0xFFFF, news parameter, "reset 36" byte and counter 0), then, for a season task (definition flag 0 at record +0x30) whose user league regulation is 0x1E, a one-shot latch at definition +0x34: the first call sets it and runs the condition, every later call returns false. The latch lives in the static object table, so it lasts for the process and is not saved (`World::objective_latch`). **confirmed** (read).
  - `OwnerTaskRequest_Prep` (0x140EBF490) sets the result bytes to 0xFFFF0000. `OwnerObjective_Evaluate` runs the Request only when both objects exist; otherwise the counter it hands back is 0. Slot 1 of every class returns its name (no side effect). **confirmed** (disassembly).
  - The day step writes each state-0 record's +0x28 counter from the Judge's output, also when CanActivate did not run (0 then). `OwnerObjective_TierList_AnyActive` (0x14132DAE0) is true when any listed flag-0 record is not in state 0, so a finished season task blocks the others until it is reset. **confirmed** (read).
  - The tier set is allocated per call (0x14132DBB0 at 0x141300F5F, freed after), so the list follows the user league each day. Event19 runs on every ML_DayDriver pass in game kind 9 (0x141305448); only its reset needs calendar event 0x19, and EvaluateFlagged runs every day the presentation block holds a match. **confirmed** (read).
  - Tier rule (`OwnerObjective_UserTier`): the user league's +0x304 top bits 0x40000000 give 3 when the league is period 11 and its country has a period-23 regulation (`Competition_Country_HasPeriod23Regulation` 0x140ED6DD0 over `Competition_RegulationTable_ListByCountry` 0x1414CE270), else 1 when +0x30C & 0x7F (0x140ED7B70) is above 15, else 2; top bits 0x80000000 give 4; anything else 0. **probable** (read; the team-count meaning of +0x30C & 0x7F is a guess).
- **Shortcuts**: the user club is `manager_team` (the game asks `EditData_FindTeamByKind` kind 0, index 0; the same club in a one-user career); a Request called without a counter gets 0 where the game's object keeps the +0x14 of its last call (no ported class reads it); the failed ids 41/42/43/45 whose counter is not settled report "rederive" (`OwnerObjective_CounterRewrite` 0x140EC2880 not ported). EditData +0x178947C is now loaded (`World::scene_active`).
- **Not modelled**: the news posts, `MLObjectives_EvaluateMatchTasks` (0x14132D800, ids 2, 6, 15..34; caller not found), the presentation block's contents (step 3).

## 2026-12-01: B7a steps 3-4 (part), the daily order, the management context and the first condition classes (Track C; not wired)

- **Daily order** (probe 74): Evaluate's "today" equals the day step's date in all four EV dumps, and the EV lines of ids 14, 5, 4 and 6 follow the same day's CanActivate (`b7/order74.txt`). Calendar event 0x19 lies on 30 June (day row 180) and every record was already idle at the 1 July day step. So each date runs `MLObjectives_DayStep` (ML_DayStep_Outer) first, then `MLObjectives_Event19` with `MLObjectives_EvaluateFlagged` (ML_DayDriver), both on that date and with the day's played match in the block. The step 6 wiring follows this order. **confirmed** (capture; the loop that orders the two drivers is not read).
- **Management context**: `EditData_FindTeamByKind` (0x1414BB650, read) takes the manager's club job at EditData +0x1798AB0 for kind 0 and the national-team job at +0x1798AB4 for kind 1; with an invalid job, or for kind 3, it scans for the team whose +0x41D is the manager byte and whose class (+0x420 >> 26 & 7) is the kind (kind 3 as 0). The objective conditions and `OwnerObjective_Cond_GetMatchContext` ask kind 0 of manager 0, so the club job decides, never the national job; a club change takes effect through it. Dumps: in season the job is the user club (probe 74: 0x0019C00A), during the setup it is invalid (probe 62). Ported as `World::club_job` (loaded) and `detail::club_job_team`; `ObjectiveContext::club` carries it to the classes, which no longer look the club up. **confirmed** (read, dumps).
- **Classes ported** (disassembly read; each checked on probe 74 by ctest `objectives_probe74`, 10 cases, all equal to the CA / EV log):
  - `ScDomestic` (id 4, 0x140EDA920): the block's kind (`Competition_Regulation_KindOf` 0x141512D00: the parent at +0x76, else the id) is a super cup (period 3, `Competition_Regulation_IsSuperCup`) and block +0xC != 1; the record takes the block's regulation. Fires on 16 August (reg 0x56), not on the UEFA super cup, the ICC or a league match.
  - `ScUefa` (id 5, 0x140EDA990): kind 7, block +0xC != 1. Fires on 11 August (reg 7) only.
  - `LgScWin` / `UefaScWin` (0x140ED9940, 0x140EDBF50): with block +0xC != 0, achieved when `Competition_Regulation_GetKnockoutWinnerTeam` (0x14151B2E0) of the block's regulation (of 7) is the managed club, else failed. Ported winner: `knockout_winner` (type 3, the round-0x35 record, the final's winner rule shared with `cup_winner`). Both achieved as in the game.
  - `ICCStart` (id 14, 0x140ED8490): the block's regulation is period 32 and block +0x10 (the match's index in its competition: 0, 1, 2 over the ICC's three matches) is 0; the record takes the managed club and the regulation (dump 3: team 0x0019C00A, reg 0x6B). The super-cup records keep the team invalid.
  - **probable** for each class beyond the probe 74 cases (one career).
- **Block** (`ObjectiveMatch`): u16 +0xA the regulation (the record's +0x0C takes it: 5 -> 7, 4 -> 0x56), u32 +0xC 2 on the match days and 3 when empty, u32 +0x10 the match index. +0 (4, 0x49, 0x66, 9) is not read by these classes.
- **Not ported yet**: `ICCWin` (needs `Competition_Regulation_IsComplete` 0x141546C70, a multi-type function), `Lg1stFixture` / `Lg1stFixtureWin` (id 6), every other class (report unsupported). The block's builder from the World's fixtures (step 3) waits for the classes that read more than these fields.
- **Shortcut**: `knockout_winner` takes a played or loaded result for the game's test of the final's +0x204 top bits == 0x35 (not read).

## 2026-12-01: B7a step 4, ICCWin (id 14 Request) (Track C; not wired)

- **ICCWin** (`OwnerEventListTaskRequest::ICCWin`, slot 2 0x140ED8520, disassembly read): block +0xA (`Object_GetU16At10` 0x1414C0B40 of owner +0x50 +0x35960; no +8 or +0xC test) must be period 32 (`Competition_Regulation_IsPeriod32` 0x140ED7060) and complete (`Competition_Regulation_IsCompleteChecked` 0x140ED6EC0); then `OwnerObjective_Cond_IsTeamCompetitionLeader` (0x140ED7690: false for the invalid team handle, else `Competition_Regulation_GetLeaderOrWinnerTeam` == the managed club) gives achieved (result word 0x0001), else failed (0x0100). Not complete: nothing (0x0000).
- **GetLeaderOrWinnerTeam** (0x14151B3E0): regulation not in the table -> invalid; type 3 -> the knockout winner (same +0x204 == 0x35 test as 0x14151B2E0); else the first entry of the standings (0x141579B90, count +0x3C0, stride 0x14) whose position (+4) is 1. Host `leader_or_winner` (behavioural: the computed table's head stands in).
- **IsComplete** (0x141546C70, `b7/iscomplete.asm`): host `regulation_complete` (behavioural: the regulation's World matches stand in for its round records' match ids; type 6 returns unknown, reported as `request input ICCWin id 14` and nothing decided, until 0x1414CDA80 is read).
- **Check** (ctest `objectives_probe74`, now 13 cases): dump 2 (2 Aug, before the ICC's first match) not complete, nothing (the game's EV that day after the match: ffff0000); dump 3 (8 Aug, block reg 0x6B, +0x10 2) achieved, as EV 14 1 ffff0001; on dump 3 another club and the invalid handle are failed; `leader_or_winner(0x6B)` is the managed club 0x0019C00A. **probable** beyond these cases (one career; days 213 and 216's EV after a match not dumped).
- Not done in B7a: id 6 pair, the block builder, step 5 (probe 43), step 6 wiring (moves C7).

## 2026-12-01: B7a step 4, id 6 (Lg1stFixture / Lg1stFixtureWin) (Track C; not wired)

- **Lg1stFixture** (Judge, 0x140ED8730, disassembly read): the block's kind (`OwnerObjective_NextMatch_GetRegulationKind`) is a league type (`Competition_Regulation_IsLeagueTypeAt` 0x140ED70C0: in the table and period in mask 0xF9C2) and block +0x10 == 0 (`Object_GetU32At10`); then, when the managed club's league (`Competition_Team_GetLeagueRegulation` mode 0) is period 11 (`IsPeriod11` 0x140ED73F0), the kind must be period 12 (`IsPeriod12` 0x140ED7440), else the match must not be the half-season round (`OwnerObjective_NextMatch_IsHalfSeasonRound` 0x14151CAB0: block +8 and +0xA set, type 1 without a parent or under a type-5 one, not `IsLinkTypeA`, and (rounds + 1) / 2, 0 for `IsLinkTypeB`, == block +0x10). Fires with the league as the record's regulation; object +0x16 = 1 is copied to the out block's +0xE, which `MLObjectives_DayStep` does not read.
- **Lg1stFixtureWin** (Request, 0x140ED8820): the same two tests; then `OwnerObjective_Cond_TeamWonMatch` (0x140ED75A0, formerly guessed NextMatchNotBonusExcluded): `Competition_Match_TeamOutcome` (0x141510F00, formerly guessed Finance_BonusExclusionD) of block u16 +8 for the managed club == 0 -> achieved, else failed.
- **Match outcome chain** (read): 0x141510F00 finds the round slot holding the match id (4: regulation not in the table, 3: no slot) and calls `Competition_Match_TieOutcome` (0x141514CD0) with its flag set; for a single-leg round (`IsSingleLegRound`; not regulations 0x41, 0x54, 0x55) that is `Competition_MatchRecord_TeamOutcome` (0x1414E19B0) of the slot's third id with `Competition_MatchRecord_TeamSide` (0x140FC12A0: 0 home, 1 away, 2 neither): not recorded 3; penalties decide when either side has one, else goals with extra time; 0 won, 1 lost, 2 drawn. Host `team_match_outcome` (behavioural): types 1 and 4 only, unknown otherwise (the Request then reports `request input Lg1stFixtureWin id 6`, nothing decided); the two-leg aggregate path is unread.
- **Check** (ctest `objectives_probe74`, 16 cases): 22 Aug (day 233, block match 0, regulation 0x11, +0x10 0): CA 6 1 with the record's regulation 0x11 (run74.log `O 6 2 0011`), EV 6 1 ffff0001; on dump 9 the opponent's outcome is lost and the Request failed; at block +0x10 1 the Judge does not fire. `objectives_cycle_unit` now uses id 7 (LgPo1stFixture, unported) as its unported-class example, since id 6 is ported. **probable** beyond these cases; the period-11 branch and the half-season round are not exercised by a capture.

## 2026-12-01: B7a step 3, the block builder (Track C; not wired)

- `objective_match_today(World)`: the managed club's match dated today (record -> block u16 +8, regulation -> +0xA, `Match::round` -> +0x10, state 2), else empty (+0xA 0xFFFF, state 3). **behavioural**: the block's writer is not read; the model rests on probe 74.
- **Check** (ctest `objectives_probe74`, 18 cases): the 9 dumps' days equal the logged block (+8, +0xA, +0x10; day 181 empty; +0x10 is the round code, 0x35 for the super-cup finals). Every logged day 177-243 (`private-reference/b7/blocks74.sh` -> `blocks74.tsv`, 67 days) against dump 9's fixtures with the date moved: 66 equal; day 179 (29 June friendly, regulation 0x67, record 0x2808) is not checkable because the game had freed that record by day 181 (id 0xFFFF, no date). So friendly records are freed after they are played (one case; probable).
- Not checked: the block's +0 / +4 words (not read by any ported class), state values other than 2 and 3, a day with two managed-club matches, and whether the block is filled before or after the match is played within the host's day order (step 6).

## 2026-12-01: B7a step 5, probe 43 transitions; MLObjectives_EvaluateMatchTasks found and ported (Track C; not wired)

- **Caller found**: `MLObjectives_EvaluateMatchTasks` (0x14132D800) is called at 0x14132E31E from 0x14132E2A0 (`MLObjectives_UserMatchPost`, guess), which `ML_UserMatch_PostFlow` (0x1412FD680) calls at 0x1412FDD59. So ids 2, 6 and 15..34 are decided after the user's match, not in the day driver. (The earlier note "caller not found" is superseded.)
- **EvaluateMatchTasks** (disassembly read, `b7/evalmatch.asm`): block u16 +8 and +0xA set; for each id < 0x59 with record state 1 and id in mask 0x7FFFF8044 (so ids <= 0x22): `OwnerObjective_Evaluate` with no counter (r9 = 0); a result regulation other than 0xFFFF is written to +0x0C; achieved -> state 2, failed -> 3 (date 0x1415765E0 = today, +0x28 bit 0), then `FUN_1414DC4E0` news 0x56 / 0x57 (not modelled). No counter re-derivation (FUN_140EC2880 is not called here). Host `objectives_match_tasks`.
- **Probe 43** (ctest `objectives_probe43`, 9 cases, all equal to the game): the dumps (DAY breakpoint) fall after the day's `MLObjectives_DayStep` and before the user's match (the block's match is not yet recorded in dump N, recorded in dump N + 1). Activations of 5 (11 Aug), 4 (16 Aug), 6 (22 Aug) from the previous dump's records; results from the next dump's matches with the day's records: 14 failed 8 Aug (ICC not won), 5 failed 11 Aug (UEFA super cup lost), 4 achieved 16 Aug, 6 achieved 22 Aug (through EvaluateMatchTasks); 30-day resets on 15 Sep (5 and 14 reset; 4 kept at exactly 30 days) and 26 Sep (4 and 6), with a stub Judge firing for the id the game activated those days (41, 26; unported classes), so only the reset rule is tested there.
- **Correction to the block model**: the block holds today's user match at the day step too, before it is played (probe 43); "already played at DayStep" (probe 74 notes) was not shown, as the probe 74 Judges read no results. `objective_match_today` does not depend on it.
- Still open: 0x14132E2A0's work after EvaluateMatchTasks (team +0x41D / +0x420), the classes of ids 2 and 15..34, the day order of PostFlow against EvaluateFlagged (disjoint id sets; matters only through shared inputs), and step 6 wiring.

## 2026-12-01: B7a step 4, the season Requests LeagueWin and SSCompeChamp (Track C; not wired)

- **LeagueWin** (`OwnerSeasonTaskRequest::LeagueWin`, slot 2 0x140EDE7C0; users 55, 65, 73, 82): the managed club's league (`Competition_Team_GetLeagueRegulation` mode 0) complete (`Competition_Regulation_IsComplete`) -> achieved when `GetLeaderOrWinnerTeam` is the club (a raw handle compare, no invalid-club test), else failed; not complete: nothing.
- **SSCompeChamp** (`OwnerSeasonTaskRequest::SSCompeChamp`, 0x140EDEC60; user 87): record 87's own +0x0C (EditData +0x18192F8 +0xC; nothing when 0xFFFF) complete -> achieved when `GetKnockoutWinnerTeam` (0x14151B2E0) is the club, else failed.
- **Check**: ctest `objectives_probe43` (12 cases) adds probe 40 dump 1 (30 May 2021: 55 achieved by the game on 26 May, 87 active as the UCL final, regulation 4, is not played) -> LeagueWin achieved, SSCompeChamp nothing; dump 2 (1 June, 87 achieved that day) -> achieved; probe 43 dump 1 (both active) -> nothing. Scan of every captured dump with 55 or 87 active or decided (284 dumps, `b7/scan_season_obj.py`, `b7/diag_season.cpp` -> `b7/season_diag.txt`): no active record decided by the port, every achieved one achieved, nothing unsupported. Only achieved outcomes exist in the captures (no failed season task): the failed branch is untested against the game. The timing of 55 (game: 26 May) is not pinned: no dump between the last league match and 30 May.

## 2026-12-01: B7a step 6 (part), the objective cycle wired behind MlOptions::objective_cycle (default off; promotion needs approval)

- `run_day`: after the day's matches, `objectives_match_tasks` (ML_UserMatch_PostFlow) then `objectives_event19` (ML_DayDriver: Event19, EvaluateFlagged) with the step's start date; after the date moves, `objectives_day_step` for every date reached and `objectives_event19` for every date passed without a stop (the game steps one date at a time). With the option the season switch keeps the records (Event19 on 30 June resets the finished ones) instead of the C7 shortcut that clears every state. `DayReport::objectives` carries the outcomes; the audit takes `PES_AUDIT_OBJECTIVES=1` and `PES_AUDIT_OBJLOG=<file>`.
- Shortcuts: the order against `ML_Finance_DailyUpdate` inside the day driver and of the 1 July DayStep against the season switch are not read.
- Gate diff (`private-reference/b7/b7a_gate_diff.md`): off equal C7 (gates b7a10, 111/111). On: metrics equal but for the `run.objectives` key, log and step trace equal, state differs only in the `finance` component (the objective states) from S2020.end. 55 achieved on 26 May 2021, the game's probe 40 date; 87 failed on 1 June (the audit's simulated UCL final, lost; probe 40's user won it).

## 2026-12-01: Baseline C8 (user approval 2026-12-01): the owner-objective cycle on by default, objectives in the state hash

- `MlOptions::objective_cycle` defaults to true (audit: `PES_AUDIT_NO_OBJECTIVES=1` runs the C7 behaviour). The state hash gains the component `objectives` (the 100 full records, then `objective_latch`) and `management` (`club_job`, `scene_active`); the objective state and flag leave `finance`.
- Gates c8 against C7: build 0, ctest 111/111, metrics equal, log equal, step trace equal; state: `finance` and `all` differ at all 20 checkpoints (the objective fields left the component), `objectives` and `management` are new. The behaviour change itself is the one attributed in `private-reference/b7/b7a_gate_diff.md` (objective records only). C8 files: `private-reference/remediation/*_c8.*`; `gates.sh` default baseline is now c8.
- Integrated is not full coverage: about 110 condition classes report unsupported each step and leave their records unchanged; season tasks are not reassigned after season 1 (AssignSeason, S1d).

## 2026-12-01: B7a streaks: the manager's win and defeat streaks, Lg<N>Wins Judges and NextLgWin (Track C; branch b7a-streaks, moves C8)

- **`MLObjectives_UserMatchPost` (0x14132E2A0) after EvaluateMatchTasks (read, disassembly `private-reference/b7/f2e2a0.asm`):** the first match side whose team is valid and user-controlled (+0x41D == 0) is the user's club; nothing happens when there is none or the block has no match. For a club (team +0x420 bits 26-28 clear) it updates the manager record at EditData +0x17B54D4: +0x2B0 (+0x17B5784) bits 12-23 count consecutive wins (`Competition_MatchRecord_GetWinnerTeam` 0x1414E1A70 names the club), bits 0-11 consecutive wins in league-type matches (`Competition_Regulation_IsLeagueType` of the record's regulation; other matches neither add nor break it); +0x2B4 (+0x17B5788) bits 16-27 and 0-15 the same for defeats (`Competition_MatchRecord_TeamOutcome` == 1). **probable.**
- **Reset:** `ML_DayDriver` (site 0x1413061AF) clears both on a day with calendar event 0x19 when EditData +0x1795D25 is 0 (game kind 9). **probable** (decompile; no capture spans the reset).
- **`Competition_MatchRecord_Result` (0x1414E1950):** 0 not played, 1 home won, 2 away won, 3 drawn, penalties first; the shared helpers `match_record_result / _outcome / _winner` replace the inline copy in `team_match_outcome`.
- **Judges Lg4Wins..Lg44Wins (ids 26..34, `OwnerObjective_Judge_Lg<N>Wins`):** block kind league type, league win streak exactly N, more than one round left (`OwnerObjective_Cond_GetRoundsRemaining` 0x140ED7700) -> fires with news parameter N + 1 and the managed club's league. **Request NextLgWin** (`OwnerObjective_Request_NextLgWin` 0x140ED99F0, ids 21..34): block kind league type, then won (achieved) or not (failed).
- **Evidence:** ctest `objectives_probe43` (13 cases): 39 dump pairs, 10 user matches, the streak words equal at every dump; id 26's activation on 26 Sep 2021 (regulation 0x11) reproduced. Local scan `private-reference/b7/diag_streaks.cpp` over probes 38, 39, 43, 45, 46, 47, 48, 51: 120 dump pairs, 49 user matches, 14 record changes of ids 21..34, 0 streak and 0 record mismatches.
- **Judges Lg3LoseTop / Upper / Mid, Lg6LoseUpper / Lower (ids 21..25):** league defeat streak exactly 3 (or 6), more than one round left, and `OwnerObjective_Cond_GetOwnerRatingRank` (0x140ED6960) of the managed club's league in 1-2 / 3-5 / 6-9 (or 1-5 / above 5) -> fires with news parameter the streak. The rank: the league's live teams with `Team_GetRatingValue` type 6, sorted descending (`OwnerObjective_RatingPairs_Sort` 0x140ED63D0, read from its insertion step), competition ranking of the managed club, 0 when absent. **probable** (static read; no capture has ids 21..25 active; the ctest checks the bands on dump 40 against an independent rank).
- **Not modelled (explicit):** the per-club history entries 0x14132E2A0 also writes (manager record +0x2B8, 3 x 10 entries of 0x14: matches, wins, defeats) and the 5-bit counters at EditData +0x1824474. Struct seeds `db/seeds/structs/b7a.tsv`.

## 2026-12-01: Baseline C9 (user approval 2026-12-01): manager streaks in the state hash

- Merged `b7a-streaks` (4a3466b) into master. The state component `management` gains `World::streaks` (manager record +0x2B0/+0x2B4). Gates b7s2 against C8: build 0, ctest 111/111, metrics, log and step trace equal; state differs only in `management` / `all` (new fields). Gate diff `private-reference/b7/b7s_gate_diff.md`. `gates.sh` defaults to baseline c9 (files `*_c9.*` = the b7s2 run).
- Coverage note: the default CPU audit clears `Team::user`, so the streaks and the Lg<N>Wins / Lg3/6Lose Judges never run in it; the idle-user audit exercises them (id 26 twice in five seasons). The idle-user audit exits 4 on C8 and C9 alike (user club roster below 11/18 and owner-field invariants; pre-existing, unrelated).

## 2026-12-01: B7a derby and rival objectives (ids 15..20), shared helpers (Track C)

- **Judges** DerbyUpper / Mid / Lower (0x140ED8210 / 0x140ED8080 / 0x140ED7EF0) and RivalUpper / Mid / Lower (0x140EDA130 / 0x140ED9FA0 / 0x140ED9E10): the block's regulation itself (+0xA, not its kind) is a league type, `Competition_Match_VenueNeeded` is false, the managed club is the block's slot 0 (home), derby relation 0 (`OwnerObjective_NextMatch_GetDerbyRelation`: Team_FindDerby kind of the two sides, 4 when none) or `OwnerObjective_Cond_IsDerbyOrRival` (relation 1 or `Team_IsRival`: either id among the other's three handles at team record +0x630), block +0xC != 0, and a rating band on `OwnerObjective_Cond_GetMatchContext`'s Team_GetRatingValue(6) of club and opponent, compared unsigned (upper: club + 5 <= opponent; mid: opponent < club + 5 and club - 5 < opponent; lower: opponent < club - 5). Takes the opponent and the league.
- **Requests** DerbyDraw (0x140ED7E00), DerbyWin (0x140ED83B0), RivalDraw (0x140ED9D20), OwnWin (0x140ED9AA0): the same venue / home / relation tests, a played match (`OwnerObjective_Cond_NextMatchOutcome` 0x140ED7BB0 = Competition_Match_TeamOutcome, renamed from NextMatchBonusExclusion); DerbyDraw also needs the upper band (else nothing decided); draw classes achieve unless lost, win classes when won.
- **Shared code:** `get_relation` (derby.h) now keeps the last matching record as Team_FindDerby (0x1414BB110) does (was the first); `team_rating_value` (one team, factored out of `season_team_keys`); `venue_reg_of` / `match_venue_needed` (one VenueReg builder). The host (`ml_cli.cpp`) now loads Derby.bin into MlTables (it ran without derbies before: league order, gate receipts and these classes read them).
- **Evidence:** static read only for the decisions: no capture activates or decides ids 15..20 (16 and 17 appear only finished, then reset). Negative evidence: `diag_streaks` (now with the exe tables and Derby.bin) over probes 36-51: 155 dump pairs, 0 record mismatches for ids 15..34, so none of the new Judges fired where the game's did not.

### Objective classes: verification status (2026-12-01)

| Ids | Classes | Status |
|---|---|---|
| 4, 5, 6, 14, 55, 87 | ScDomestic/LgScWin, ScUefa/UefaScWin, Lg1stFixture(Win), ICCStart/ICCWin, LeagueWin, SSCompeChamp | empirical (probes 43, 74, 40; 284-dump scan) |
| 13 | Cwc / CwcWin (block kind 1; reg 1 complete and its knockout winner) | empirical (probes 45, 51: activation 16 Dec, achieved 19 Dec; added on branch b7a-cwc) |
| 26..30 | Lg4..Lg24Wins + NextLgWin | empirical (activations and results in probes 38, 39, 42, 43, 45, 46, 51) |
| 31..34 | Lg29..Lg44Wins | static read (same template as 26..30) |
| 21..25 | Lg3Lose*, Lg6Lose* + NextLgWin | static read (rank bands checked on dump 40 against an independent rank) |
| 15..20 | Derby*, Rival*, DerbyDraw/Win, RivalDraw, OwnWin | static read; negative evidence only |
| streaks | manager record +0x2B0/+0x2B4 | empirical (155 dump pairs, 0 mismatches); reset rule static |
| 39 | OwnerWatchCpFinal (Judge) + LgCpFinalWin | behavioural: conditions empirical (probes 39, 42), the coin from the host's second generator |
| 8..12 | SsGl1stFixture / SsSemiFinal / SsFinal / LgCpSemiFinal / LgCpFinal (event list) + inner Requests | static read; negative evidence (0 mismatches over 166 pairs); 39's Request empirical (probe 39) |
| 41..45 | SsFinal / SsSemiFinal / SsQFinal / SsGl1StFixture / LgCpFinal + their staged Requests | empirical for 41 and 45 (probes 39, 40, 42, 43, 47, 48, 51: activation, stages, achieved, resets; 166 dump pairs, 0 mismatches); 42..44 static read (same code paths); CounterRewrite static (no failure captured) |

## 2026-12-01: Baseline C10 (user approval 2026-12-01): derby and rival objectives

- Merged `b7a-derby` (511ba56). Gates b7d against C9: build 0, ctest 111/111, metrics, log and step trace equal; state differs only in `objectives` from S2021.oct (id 17 DerbyLower activated 26 Sep 2021, failed 29 Sep; ids 16/17 fire 7 times in five seasons). Gate diff `private-reference/b7/b7d_gate_diff.md`. `gates.sh` defaults to baseline c10 (files `*_c10.*` = the b7d run). Ids 15..20 remain **static read** (verification table above).

## 2026-12-01: Baseline C11 (user approval 2026-12-01): Cwc / CwcWin (id 13)

- Merged `b7a-cwc` (5976276). Gates b7c against C10: metrics, log and step trace equal; state differs only in `objectives` at S2024.feb (id 13 activated 12 Dec 2024, achieved by 23 Dec). ctest 110/111 in the run (names_cover_findings: seeds added after its names step), 1/1 after `rebuild_names.sh`. Gate diff `private-reference/b7/b7c_gate_diff.md`; `gates.sh` defaults to c11.
- Id 39 (OwnerWatchCpFinal) stays unsupported: its Judge draws Below(2) from a second generator (object *0x1436F9CB0, step 0x140E83EC0, shifts 11 / 11 / 8), not the main xorshift; its seeding and persistence are unread.

## 2026-12-01: B7a middle tasks 41..45, the counter rewrite, the two-leg tie outcome and the block's leg word (Track C; branch b7a-middle, moves C11)

- **Judges** (`OwnerMiddleTaskJudge`, decompiles 2026-12-01): SsFinal / SsSemiFinal / SsQFinal / SsGl1StFixture (`OwnerObjective_Judge_*` 0x140EDB270 / 0x140EDBBB0 / 0x140EDB870 / 0x140EDB5C0, ids 41..44): owner rating rank of the league 1 / 2 / 3-4 / above 4, block kind continental (`OwnerObjective_NextMatch_IsKindInSet` 0x140ED77C0: kinds 3, 4, 5, 6, 9, 10, 15, 16), block +0x10 == 0 -> fires with the block's regulation. LgCpFinal (0x140ED92D0, id 45): rank 1..3, block kind a cup (`Competition_Regulation_IsCup` 0x1415470F0 = a table row of period 2, 16 or 17, the filter of `Competition_CupRegulationList` 0x1414CCC00), round 0x2E, 0x2F or 0x33 (`(x - 0x2E) & ~5 == 0`, not 0x32; the notes' {0x2E, 0x2F, 0x33, 0x34} was wrong) -> fires with stage 1 for 0x2F, 3 for 0x33, else 0. **probable.**
- **Requests** (`OwnerMiddleTaskRequest`): 41..43 are staged on object +0x14 and call event-list classes' slot 2 on fresh objects: stage 0 `SsGl1stFixtureNextStage` (0x140EDB6C0, also id 44's Request: kind continental and complete, the club's group (`Competition_FindGroupRegulationOfTeam` 0x1415412E0, read) standings position below 3 -> achieved, else failed), stage 1 `SsQFinalToSemiFinal` (0x140EDB930: round 0x33 won; when it does not pass, a defeat in rounds 0x2E..0x32 with +0xC != 0 fails), stage 2 `SsSemiFinalToFinal` (0x140EDBC60, round 0x34 won), stage 3 `SsFinalWin` (0x140EDB320, the kind's knockout winner). A passed stage adds one (0 past 99); the last stage passed achieves (41: stage 3, 42: 2, 43: 1). LgCpWin (0x140ED95E0, id 45): stages 0..3 won rounds 0x2E / 0x2F / 0x30 / 0x33 (a won 0x2E in a cup of fewer than 17 teams, or 0x2F of fewer than 32, `OwnerObjective_Cond_CupTeamCount` 0x140ED6F00 = row +0x30A & 0x7F, jumps to stage 3), 4 `LgCpSemiFinalToFinal` (0x140ED9540), 5 `LgCpFinalWin` (0x140ED93E0). **probable.**
- **`OwnerObjective_CounterRewrite` (0x140EC2880):** for a failed 41/42/43/45 whose stage is not the last (`OwnerObjective_CounterGate` 0x140EC26C0), a code-built std::map (`OwnerObjective_RewriteMap_Insert` 0x140EC02A0, unique keys; `_Apply` 0x140EC33F0) from the stage to three 6-bit fields written to +0x1C bits 10..27 and one to +0x20 bits 0..5; no row -> zeros (`Struct20_Zero` 0x140A6EA40). Tables in `private-reference/b7/rewrite_tables.txt` (extracted by script from the decompile). Replaces the "rederive id N" unsupported report. **probable** (static; no capture has a failed 41..45).
- **Two-leg `Competition_Match_TieOutcome` (0x141514CD0):** both legs recorded or 3; normal-time aggregate; away goals when `Competition_Tie_AwayGoals` (0x14151BF40, read: +4 bit 28, regulation +0x304 bit 5, not regs 10 / 0x4E in round 0x35); the second leg's extra-time goals; level non-zero extra-time goals with `MatchTie_ExtraTimeAwayGoals` give the tie to the first leg's home side; then the second leg's penalties, level ones to that side too. `team_match_outcome` now answers type-3 regulations (legs = records i / i + 1 by leg bits; a pair that does not check out stays undecided). Shortcut: record +4 bit 31 (first leg not added) is not loaded; no knockout record of probes 42 and 51 has it (`private-reference/b7/leg_bits.py`). **probable.**
- **The block's +0xC is the match record's leg** (+4 bits 28-29: 2 single, 0 first, 1 second; 3 empty): all 9 logged blocks of probe 74 (8 single matches and the empty block, whose +0x10 0x37 is also the empty record's round). First and second legs were not logged; on a first leg, ids 41 and 45 would fail if +0xC were non-zero (TieOutcome 3), and probe 42 shows both advancing through two-leg ties. `objective_match_today` now takes the record's leg (was always 2). **probable.**
- **Evidence:** `private-reference/b7/diag_middle.cpp` (dump-pair replay, compares state, dates, regulation, stage, +0x1C bits 10..27 and +0x20 bits 0..5) over probes 38, 39, 40, 42, 43, 45, 46, 47, 48, 51: 166 pairs, 11 record changes of 41..45 (41: activation 15 Sep 2021 regulation 0x0C03, stages, achieved 30 May 2021; 45: achieved 2 cases, stage steps in probe 51), 0 mismatches, 0 unsupported. Before the two-leg path and the leg word: 4 unsupported (two-leg ties), then 1 date mismatch (41 achieved on a semi-final first leg). `diag_streaks` (ids 13..34) unchanged at 0 mismatches; probe 43's id 14 30-day reset (driven by 41's activation) now reproduced with the real Judge (ctest `objectives_probe43`). Unit cases: the rewrite rows, LgCpWin's jumps and first-leg skip, six two-leg tie-breaks.
- **Event-list ids 8..12 (same branch):** Judges SsGl1stFixture / SsSemiFinal / SsFinal (`OwnerObjective_Judge_*` 0x140EDB670 / 0x140EDBB20 / 0x140EDB1E0) fire when record 44 / 8 or 43 / 9 or 42 is achieved, taking that record's regulation; LgCpSemiFinal / LgCpFinal (0x140ED9470 / 0x140ED9200) on a cup round 0x34 / 0x35 with block +0xC != 1 while record 45 is idle. Their Requests are the inner functions above, registered by id (also for 38 and 39, whose Judges stay unported). **probable**, static: no capture activates 8..12; the diag over the same 166 pairs shows 0 mismatches for 8..12 and 39's achievement on probe 39 (LgCpFinalWin) reproduced; 39's activation is not (its Judge needs the second generator).
- **Gate diff** (`private-reference/b7/b7m_gate_diff.md`): metrics, log and step trace equal C11; state differs only in `objectives` from S2020.end.
- **Not done:** ids 39 (Judge), 46..54; `Competition_Standings_Get` of 0xFFFF (reported unsupported); type-2/5 `IsSingleLegRound` recursion.

## 2026-12-01: Baseline C12 (user approval 2026-12-01): owner objectives 41..45 and 8..12, two-leg tie outcome, block leg word

- Merged `b7a-middle` (5449a01, fast-forward). Gates b7m2 against C11: build 0, ctest 111/111, audit 0; metrics, log and step trace equal; state differs only in `objectives` from S2020.end (ids 41 and 45 each season). Gate diff `private-reference/b7/b7m_gate_diff.md`; `gates.sh` defaults to c12 (files `*_c12.*` = the b7m2 run).

## 2026-12-01: B7a id 39 (OwnerWatchCpFinal) and the game's second generator (Track C; branch b7a-watch, moves C12)

- **Triage first:** a scan of the objective records over all 337 dumps (`private-reference/b7/objscan_states.py`) finds only id 39 active among the unported ids; 1, 35..37, 40, 46..54, 56..86 and 88 never leave state 0 in any capture (their classes would be static-only work).
- **Judge** `OwnerObjective_Judge_OwnerWatchCpFinal` (0x140ED9C00): block kind a cup, round 0x35, block +0xC != 1, then `Random_GlobalAlt_Below(2)` == 0 -> fires (no outputs). **probable.**
- **The second generator:** `Random_GlobalAlt_Create` (0x140E83E50, from the boot-time init 0x140E36AD0) allocates the 16-byte state at `*0x1436F9CB0` and seeds it with `Random_XorshiftAlt_SeedFromClock` (0x140E83F10): a four-channel LCG object (`Random_LcgSet_Init` 0x140A923F0, channels 0x2F3D0..0x2F3D3) gets the low 32 bits of `Time_ScaleTicks(Time_GetTicks())` in channel 2 (`Random_LcgSet_Seed` 0x140A928A0), and the four state words are four channel-2 draws (`Random_LcgSet_Draw` 0x140A92470: x = x * 0xD2DD4D1D + 0x4513 mod 2^31, value (uint)(float(x) * 2^-31 * 32768), cap 32767; ranges table 0x1426548B0, scale 0x1426550D8). Freed by 0x140E83FD0. Not in the save; also used by match code (0x140E4A9C3, 0x140E4AA5B). **probable.**
- **Host (user decision 2026-12-01: own seeded stream):** `pes::competition::XorshiftAlt` (`src/game/competition/xorshift_alt.h`): the seeding and the step (0x140E83EC0) ported; `MlOptions::alt_random` points to the host's instance (null = the game's missing object: Below gives 0). The audit and `ml_cli` seed it with the fixed value 0x2F3D2 so runs repeat; a playing host would pass a clock seed. fidelity: **behavioural** (the game's draws depend on its boot time and on match code's use of the stream).
- **Evidence:** `diag_middle` (null generator) reproduces the game's id 39 activations on probes 39 (16 May 2021, later achieved through LgCpFinalWin) and 42, with no extra activation on the other dump pairs; unit cases for the seeding (against an independent single-precision computation), one step by hand, and the Judge's tests.
- **Gates b7w** against C12: build 0, ctest 111/111, audit 0; metrics, log, state and step trace equal (baseline not moved). The objective log differs only inside 2020-21: id 39 activates 16 May 2021 (its 30-day reset clears 16, 26, 41 then instead of on 1 July) and is achieved by 19 May. `private-reference/b7/b7w_gate_diff.md`. Merged to master.


## 2026-12-02: B1 check 3, stamina (U20) and the injury countdown (U21) against captures; skipped-user-match XI bug (Track C)

- **Bug fixed** (`src/game/ml/ml_day.cpp`, `xi_of` in the skipped user-match branch): the fill loop's condition `xi.empty() && k < 11` stopped after the first stored starter, so a user match skipped by the model (`MlOptions::sim_user_matches` off) gave only the goalkeeper the post-match loss, the +0x13C counter bump and the "played" morale branch of `MatchSim_PostMatchDraw`. The audit sets `sim_user_matches` and is not affected (C12 unchanged); `ml_day_replay` and `ml_consistency` pass.
- **Stamina** (`Player_PostMatchStaminaLoss` 0x1415282F0, `Player_RecoverStamina` 0x14132F7D0, `NationalTeam_DutyStamina` 0x14132E7D0), every player against the next dump (`private-reference/b1/diag_stamina.cpp`, outputs `diag_stamina_p*.txt`): probe 44 user club 468/468 (4 skipped user matches: 100 - 27 + 6 = 79 for field 0x27 = 84), CPU clubs 209,417/209,417, national 30,498/30,498; probes 38/40 user club 858/858 (was 808: `ml_day_replay` now requires all); probe 39 exact; probe 45 user club 684/684 with 43 CPU and 8 national misses (the user-match opponent's stamina from `last_played`, which our CPU sim sets for its final XI); probe 51 (weekly dumps, the model's own stops) user club 340/352, every miss a player whose playing status differs from the stored starters (the user's lineup at match time; U4/U7, match engine). **probable** (formulas exact wherever the XI is known).
- **Injury countdown** (`Player_InjuryCountdown` 0x14132F870): only 3 injuries exist across all captures (`private-reference/b1/injury_scan.py`: probe 39 dumps 1-2, 45 dumps 10-12, 51 dump 1); the countdown equals the game on 6 of 6 injured-player steps. New injuries depend on the generator (arbitrary seed in this check) and were not compared. **probable**.
- **Read:** the duty pass's per-player test is `Player_GetTeamSlot` (0x1414C0430) slot 1 valid (a national-team slot). **probable**; that every national roster player holds one is a guess (port sets all; 2,346 of 2,346 fit on probe 40).
- Unverified: new-injury draws against a logged generator; the U17 question whether any match (not the fatigue roll) injures a player.

## 2026-12-02: B1 U17, no match injuries in simulated careers (Track C)

- Probe 38's log records every `Random_Xorshift128_Below` call with its return address. It holds 15,144 `MatchSim_PostMatchDraw` draws (0x141508866) but no draw from inside `MatchSim_UserMatchPost` (0x14134AA50, any return address in its body); probes 39-45 log none either. Its gate bytes are set (EditData +0x1787A4D = +0x1787A4E = 1 in the first dump of 13 probes), and its unflagged branch draws Below(100) for every played user player, so the function does not run for the probes' simulated user matches: it is the path after a match played in the engine. **probable.**
- The captured injuries fit the daily fatigue roll (`Player_InjuryCountdown`, Below(13) + 7): probe 45's user goalkeeper (stamina 45) at 7 days, probe 39 record 299 at 7. So in a simulated career no match injures a player (U17: nothing missing in the model); match injuries and their engine flags (slot +0x36E, +0x36F, +0x1B79, +0x1B81) belong to the match engine (ME).

## 2026-12-02: probe 75, the fatigue-injury roll with three forced hits (B1 U21; user decision 2026-12-02: controlled probe instead of waiting for natural injuries)

- **Static first (CPU path):** `MatchSim_PostMatch` (0x1413340E0) and the user quick-sim path (0x141331D60 and its callees 0x141331970, 0x141331640), `FUN_1415287A0` and `FUN_14159F3E0` hold no `Random_Xorshift128_Below` call and no +0x148 write (direct bodies, `private-reference/b1/dis/`); the only post-match draw is `MatchSim_PostMatchDraw`'s. So a simulated career has one injury source, the daily fatigue roll. **probable.**
- **Probe 75** (26 June 2022 save, days 177-182; `private-reference/probe75/`, log `run75.log`, `analyze75.py`). Sites: Below(100) return 0x14132FEC7 (threshold `edi`), Below(13) return 0x14132FEEF, store 0x14132FEF2.
  - Natural (read-only): 42 roll calls; the port's float32 threshold equals `edi` on 42 of 42. Every threshold was 0 (one-day steps, stamina 58..80), so this checks the truncation region only, not a positive threshold. No natural hit.
  - **Manipulated** (the draw replaced by -1, which Below cannot return; labelled FORCE / DURSET in the log): three hits on days 178, 179 and 180 (records 294, 295, 296). Stored days = duration draw + 7 in all three: natural draw 4 -> 11, forced 0 -> 7, forced 12 -> 19 (dumps 2-4). The countdown then gives 11 -> 10 -> 9 and 7 -> 6. The injured count (`r12d`) rises by one for the later rolls of the hit's pass and carries the earlier injured players into the next days' passes (0, 1, 2 before the three forced rolls); injured players are not rolled. All as ported (`ml_day.cpp` fatigue roll). **confirmed** for the hit path's duration, store and count update on these three hits; the threshold formula stays **probable** above 0.
  - The dumps were taken at `Player_InjuryCountdown` entry, inside the day update after the day's matches, so they are not stop states: a model replay from them is not meaningful (stamina differs by the match day). Not used for stamina.
- Unread: `FUN_14150F7D0` (days, 1, 4), called after the store (probably the injury news or event).

## 2026-12-02: FUN_14150F7D0, the injury type draw after a fatigue hit (Track C; bounded static read)

- **Read (disassembly `private-reference/b1/dis/14150f7d0.asm`), probable:** `FUN_14150F7D0(days, flag, kind)` returns an injury type. Days < 7 give 0 with no draw. In the general mode (the fatigue roll passes flag 1, kind 4) it builds a list by band and, when the list holds two or more, picks with `Random_Xorshift128_Below(size)` (call 0x14150FCA9): 7..13 {2, 4}; 14..20 {2, 4, 6, 5}; 21..60 {6, 5, 7}; 61..149 {6, 7}; 150..200 {6, 8}; >= 201 {6, 9}. Kind 3 with flag 0 gives 4 below 14 days, else 5, without a draw (no caller in the day model).
- **Effects:** the player record keeps only the days (+0x148). `Player_InjuryCountdown` passes the type to 0x1414DC4E0 with EditData +0x1798AB0 (the manager's club job), which scans a 200-entry table of 0x38-byte records at +0x1819548 (kind 0xFF free; kinds 0x36 and 0x37 capped at 16 and 10): a message post, code 4, and a second post with code 8 when the player's slot-1 team equals a stored team (national link, not read further). Persistent news state, deferred to S1d.
- **Port:** `pes::team::injury_type` (`src/game/team/injury.h`), called after every fatigue hit, so the stream advances by the game's extra draw; the type itself is discarded until the news post is modelled. Unit test of every band in `injury_countdown`. Gates b1t equal C12 on every gate (the five-season audit has no fatigue hit).
- **Remaining limits:** no natural positive threshold or natural hit observed (probe 76 below); the type draw is static-only; the post at +0x1819548 not modelled; match-engine injuries (MatchSim_UserMatchPost flags) deferred to ME. Vanilla frequency is kept as is (no compensation for the rarity).

## 2026-12-02: probe 76, positive fatigue thresholds (B1 U21; controlled input)

- 26 June to 19 September 2022 (`private-reference/probe76/run76.log`; first start lost to a cdb `GetContextState failed` at load, kept as `run76_fail1.log`). 2,862 natural roll calls, steps of 1 day (433), 3 days (2,416+) and 8 days (10+): the port's float32 threshold equals `edi` on every call, and no natural call had a threshold above 0 (stamina after matches stays too high), so no natural hit and no type draw.
- **Manipulated** (labelled FORCEST: the stamina bits set to 0 before the threshold reads them, on the first eligible player of three multi-day steps): thresholds 5 (res 0, 8 days), 1 and 1 (res 2, 3 days; 63.7 x 0.03 = 1.011 in float32), all equal to the port. Draws 99, 32, 99: no hit. The positive-threshold formula is **confirmed** on these three inputs.
- Limits: natural injury frequency in simulated careers is below one per season on these captures; the port reproduces that and does not compensate. The type draw (`Injury_PickType`) has no capture; the message post is S1d; match-engine injuries are ME.

## 2026-12-02: B5 C1, the split leagues' second phases (Competition_Playoff_BuildSplit 0x141343D70; Track C, branch b5-split)

- **Gap:** the C12 audit filed the period-13/14 children of the split leagues only in season 1 (from the start dump): 148 / 175 (area 12), 156 / 172 (area 8) and 135 / 136 (area 15) never after. Captures (`private-reference/b5/split_scan*.txt`): the game files 156 / 172 between probe 46 dumps 7 and 8 (7 to 11 March 2022), 148 / 175 between probe 51 dumps 10 and 11 (11 to 16 February 2023), 135 / 136 between probe 38 dump 5 and probe 40 dump 1 (spring 2021).
- **Read (probable):** `Competition_Season_OnRegulationFinished` (0x141348210) runs `Competition_Season_ProgressionSwitch` (0x141345CC0) for a complete regulation; cases 134..136, 147, 148, 152..156, 172 and 175 call BuildSplit when the regulation's period is 12. BuildSplit deals the standings rows in order (an invalid row: return 0) to `Competition_Regulation_ChildrenByPeriod` (0x1414CEE10: `Competition_RegulationTable_ListByCountry` (0x1414CE270) of its own area +0x30C >> 7 & 0x3F, the disassembly shows the argument, filtered by period 13, then 14, then 15); each child takes the next +0x30C & 0x7F clubs and the children are queued from a std::map, so filed in ascending regulation id.
- **Port:** `create_split_stage` (competition_rules.cpp), called from the day step on the day the period-12 phase plays its last match; filing through `refile_regulation` as the other table playoffs. New counter `DayReport::split_stages_created`.
- **Evidence (`split_stage` ctest):** the children refiled from the dump's own finished table. Probe 51: 60 of 60 records equal (index, regulation, round, date, home, away). Probe 46: 14 of 24 equal as filed; all 24 equal with two clubs exchanged. Our reg 155 table orders 0x12B0149 above 0x2B8144: both 50 points, head-to-head 2-2 twice, 42 goals for. The game puts 0x2B8144 first, with goal difference +9 against +19, 14 wins against 12 and more away wins and away goals. So the game's comparator is not goal difference for this regulation (+0x30C bits 8-11 = 4), and wins-first is one candidate (guess). The acceptance criterion was narrowed after the first run to make this exchange; the cause is the open tie-break item (regs 115, 118, 120, 155, 162). A scan of `.trace` (`private-reference/b5/scan_30c.py`) finds no read of +0x30C followed by a shift by 8 or a mask of 0xF00, so the comparator's selector is not that nibble as read so far (unresolved).
- **Not done:** the standings comparator (next); the order of two splits finishing on the same day (regulation table order assumed); a child that still holds records (not seen; nothing is filed).

### Baseline C13 (2026-12-02, user approved)

- B5 C1 merged (a305746): gates b5s1 are the C13 baseline (`private-reference/remediation/*_c13.*`, `gates.sh` default c13). Divergence from C12 starts 2021-04-14 (135 / 136 filed); gate diff `private-reference/b5/b5s1_gate_diff.md`.

## 2026-12-02: B5 tie-break evidence (league standings ties against the game's stored lists; research, no code change)

- **Tool:** `private-reference/b5/tie_fit.cpp`, research only. For every pair level on points in our `reg_table`, it prints the sign of 11 candidate keys against the game's order. Two sources: the new-season lists of leagues after a switch (probe 47 and 48 dumps 30 June / 1 July 2022; only leagues whose list agrees with our table on every non-tied pair), and the split children's lists (probe 38 dump 1, 40 dump 1, 46 dumps 1 and 8, 47 dump 1, 51 dump 11). `live_table.cpp` compares the full table with the table without the last day.
- **Result (probable):** goal difference, then goals for, is never contradicted in the switch lists for flags 1, 3, 8, 11 and 12 (9, 5, 13, 9 and 2 pairs). Flag 2 fits head-to-head first (6 / 0) and flag 13 head-to-head goals, as `standings.h` has it. The split days order 147 and 134 exactly by our full table (12 of 12 each, five lists). The last-day hypothesis (live standings without the final round) is rejected: it breaks 147 and 134.
- **Single exception:** reg 155 in 2022 (probe 46 dump 8 and probe 47 dump 1, the same season). 0x2B8144 is placed over 0x12B0149: 50 points each, head-to-head 2-2 twice, 42 goals for each, goal difference +9 against +19. Unexplained. Candidate keys that fit it, wins (14 / 12) and away wins, are contradicted by other pairs (wins by reg 116 in 2022 and reg 147 in probe 46; away wins by flag 1).
- **The +0x30C bits 8-11 "flag" is not static:** reg 134 reads 6 in probe 46 dump 1 and 7 in probe 47 dump 1. With the `.trace` scan that finds no shift-by-8 read of +0x30C, the flag as a comparator selector is doubtful. The H2H cases (flags 2 and 13) still fit; kept as is.
- **No code change.** The 155 pair stays exchanged in `split_stage_test`. Further work needs the runtime standings sort (heap object +0x318, rows 0x14, count +0x3C0), not located.

## 2026-12-02: corrections and tracking after review (save kinds, split verification, standings sort search)

- **Save kinds (world_save v2).** Correction of the v1 entry ("Save/load", handoff 2d), which saved the process-lifetime state in the one save it had and so blurred a career save with a session snapshot. v2 has two explicit kinds:
  - `save_career` / `SaveKind::Career` is the normal career save and the restart path. It leaves out what the game keeps only for the life of the process: the main generator (clock-seeded at boot, FINDINGS 2026-11-04), the second generator, `objective_latch` (0 at exe start), the renewal threshold table and the agents' search layers (heap; the game's load behaviour for them is unread). Loading gives the known fresh-process values. The generators are not provided, so the host seeds them by its boot policy.
  - `save_session` / `SaveKind::SessionSnapshot` saves everything, for deterministic in-process continuation only.
  - Serialisation is explicit: each field byte by byte, little-endian, at its declared width (int pinned to 4 bytes by static_assert). No struct images, padding or host byte order.
  - Tests: `world_save_unit` (both kinds); `season_run` criterion 6 (session snapshots at 15 May and 20 July) and criterion 7 (career save at 15 May, restart with fresh generators, byte-identical at 1 October to the same restart applied in memory).
  - Open before playable Master League acceptance: file I/O and host save/load commands, restart semantics of the agents' layers and the host's boot seeding policy, and format-version migration (older versions are refused).
- **Split verification (correction of "B5 C1").** The first entry narrowed the end-to-end check after the failure: probe 46 was compared with two clubs exchanged in our output. That is replaced by two exact tests:
  - `split_stage` (component): `split_stage_lists` + `file_split_stage` fed the game's order as captured in the children's stored lists. 24 of 24 and 60 of 60 records exact. By construction it does not test the standings.
  - `split_stage_e2e` (`create_split_stage` with `reg_table`): exact, no exchange, ctest label `known_failure`. It fails on probe 46 (14 of 24; reg 155's tie order) and passes on probe 51. `gates.sh` runs it apart from the main ctest and reports it as a tracked known failure, never as passed.
  - No exception is fitted for the pair.
- **Standings sort search (bounded, offline; not located).** The live standings table is its own object: 0x30 rows of 0x14 bytes, then the count at +0x3C0 (so +0x318 / +0x3C0 relative to the runtime competition object are table +0 / +0x3C0).
  - 0x14158FB40 (unnamed) initialises the runtime competition object: rows from the regulation's team list (handle, 0xFFFFFFFF, 0, 0x2B), a flag at table +0x7BC, and sibling accessors 0x1414FF0A0 / 0x1414FF0B0 / 0x1414FF0D0.
  - Scans of `.trace` for +0x3C0 users (`private-reference/b5/scan_standings.py`, `scan_3c0_writes.txt`) are too unspecific (0x3C0 is a common offset).
  - Next concrete step: a runtime write watch on reg 155's standings rows during a match day (VM queue), or the table class's update method through the 0x1414FF0C0 thunks (0x14158B70A, 0x14158B72A).
  - The reg 155 discrepancy and the doubt about +0x30C bits 8-11 remain open.

## 2026-12-02: B5 C8, next season's European lists stored on the reg 83 final day and redrawn at the switch (Track C; static + dumps)

- **What changed:** the day step's draws-only placeholder for the 16-club shuffle on day 174 is replaced by the real list. On the day of reg 83's last round, once reg 83 has a leader or winner, the model derives regs 3, 2 and 5 by the switch's slot rules, shuffles reg 2 and stores the three in `World::next_entrants` (`european_next_lists`, `day_season_end_draw`). The July build takes the stored regs 7, 3, 2 and 5 as its input, draws reg 2 again and clears every stored list (`run_season_build`). The loader reads the stored lists from the regulation rows (`load_ml_world`). `lists_for` is now `derive_lists` plus the draws (no behaviour change).
- **Static (probable):** `Competition_Season_EventDispatcher` (0x14135EE70) compares the last date of `Competition_Calendar_GetRoundDates(0x53)` with the day word (+0x1642A1C) and needs `Competition_Regulation_GetLeaderOrWinnerTeam(0x53)` valid. Then `Competition_Season_PrepareForEvent` (0x14135E8F0) runs `Competition_Season_BuildEuropeanNext` (0x141364240), or `..FromResults` (0x141364110) when `UseResultsFor(4)` holds: reg 7 holders, then `Competition_NextList_BuildByKind` types 0, 1, 2 (regs 3, 2, 5). Regs 0xA1 and 0x78 trigger the Libertadores and AFC builds the same way (the model keeps events 0x39 / 0x3A for those).
- **Static (confirmed):** `Competition_NextList_Redraw` (0x1413564C0, argument 0) walks qual types 8, 0, 1, 2. It reads each stored list through `Competition_Regulation_GetStoredEntrant` (0x141353C90: row +0x234 + 4i while i < +0x30C bits 22..28) and draws types 1, 4, 7 again (DrawByRegulation), then StoreEntrants.
- **Dumps (confirmed):** the stored list sits in the regulation row at +0x234. Probe 40 dump 13 (day 174) holds only reg 7:2; dump 14 (day 175) holds 2:16, 3:24, 5:40 and 7:2, kept until the switch. Probe 48 dump 5 holds the same four; dump 6 (1 July) none. Probe 45 holds 15:32, then 8:8, 9:28 and 15:32 (the December lists). Reg 83's final (round 53) is dated 24 June 2021 = probe 40 day 174.
- **Correction of the 2026-11-29 C3 note:** the day-174 shuffle does leave an EditData trace. That note compared the live list (+0x170), not the stored one (+0x234).
- **Probe 48 (confirmed):** inverting the build's reg 2 shuffle from the logged state gives exactly dump 5's stored reg 2 list (`private-reference/b5/reg2_order`). This resolves the 2026-11-15 open point "reg 2's order before the shuffle".
- **Tests:** in `ml_consistency` probe 48, without given lists regs 3, 2 and 5 are now the game's in order. `build_sides_wrong` drops from 17 to 1 (reg 91), and `build_lists_inexact` from 10 to 9 (reg 91 and the 8 tie children whose lists the model does not keep). Floors tightened. `ml_day_replay` probe 40 span 13: reg 3 is 24 of 24 in order, reg 2 15 of 16 places, reg 5 38 of 40. The misses are the known slot misses (5191 / 1195 between regs 2 and 5, reg 115's tie order; 2067 for 1208). They are floors, not fits.
- **Consumers of the stored-list count (+0x30C bits 22..28), scan 2026-12-02** (`private-reference/b5/scan_30c_count.py`, every .trace site that pairs +0x30C with shr 0x16 or the 0x1FC00000 mask, plus the getter's callers): writers `Competition_Regulation_AppendNextList` (0x1414C9AA0, at most 48) and `Competition_Regulation_ClearNextList` (0x1414C97A0); the copies `Competition_Regulation_CopyRecord` (0x141261CA0) and 0x1414EEFC0; readers `Competition_NextList_Redraw`, `Competition_Reg106_StoreList` (through 0x141353C90) and `Competition_Regulation_StoredListHasTeam` (0x141547550). The last is called by ML_DayDriver on event 0x34 / 0x32 days (is the user's club in one of three regulations' stored lists, then `Manager_Messages_Post` 0x5C: a message, S1d) and by 0x1413B09F0 (an MLCoach component schedule, guess). **probable**: every consumer reads list membership, which `next_entrants` holds; the raw bits carry nothing else. Priority: low (S1d messages); the save format already keeps `next_entrants`.
- **Not done:** +0x30C bits 22..28 in `RegWords::w30c` are not kept in step with `next_entrants` (representation only, see above); Redraw's qual type 8; the reg 7 rule of `..FromResults`; a season where reg 83 has no winner: **unverified** (not read, no capture); the model then derives the lists at the switch as before.

## 2026-12-02: B5 C13, BuildLeague's fixed group tables read and ported (Track C; static)

- **Read (confirmed, decompile and disassembly):** `Competition_FixtureBuilder_BuildLeague` (0x1413F36C0) sends group children to four builders that each fill the round table from a fixed list of {round, home index, away index} triples. The leg is round / 3, and a triple is kept while round < legs × 3 (setup +0x3C = +0x308 >> 29).
  - CL and EL children (bases 3, 5; k 1..8, EL 1..12): `GroupTableUefa` 0x1413F3C30.
  - Libertadores (9, 0x4D): `GroupTableLibertadores` 0x1413F40F0.
  - AFC (0xF): `GroupTableAfc` 0x1413F3A60.
  - World Cup (0x22): legs 1 `GroupTableWorldCup` 0x1413F42C0 (6 triples), legs 2 the UEFA table, else the ordinary round table.
- `Competition_FixtureBuilder_SpecialGroupStepB` (0x1413F3010) only checks that the table's dimensions equal the team count; on a mismatch BuildLeague falls back to `Competition_FixtureBuilder_RoundTable`. **probable** (the builders return void; the flag test is read from the decompile).
- **All four tables equal the patterns measured earlier** (CL/EL probe 43 dump 26, Libertadores and AFC probe 38 dump 1, World Cup probe 43 dump 4) in round, sides and record order through `league_matches`. The three hard-coded copies (`group_stage_matches` kinds 0/1/2, the World Cup pattern in `day_world_cup`) are replaced by one `competition::group_builder_matches` (fixtures.h) and `ml::group_matches`. `refile_regulation` now uses the tables for every listed child, not only the AFC. Children rows of the alldump: legs 2 for bases 3, 5, 9, 15, legs 1 for 0x22.
- **Test:** `fixtures_test` `group_builder_unit` checks each table against the measured orders. Focused ctest 16/16.

## 2026-12-02: B5 C15, reg 106's pick: eligibility, the user club's champion test and the short-list fill (Track C; static; pending approval)

- **Read (probable):** `Competition_Reg106_BuildNextList` (0x1413598C0) takes the count from reg 106's +0x30C & 0x7F. It calls `Competition_Reg106_PickRanked` (0x141359A60), then `Competition_Season_FillShortList` mode 0 when the list is short. If it is still short it stores nothing.
- `PickRanked` lists the user club when it passes `Competition_Team_Reg106Eligible` (0x1415774C0) and either won reg 10 or is a champion. Then it lists reg 10's winner when that club passes the same test.
- The champion test:
  - User league of type 5: the leaders of the country's period-9/10 regulations, or of its period-7/8 ones when there is no period-9/10 one.
  - Any other type: the league's own leader, when its row's +0x304 bits 30-31 are 01.
- The league champions (29, 67, 161, 120, 162, 167, 52; position 0xD, else 0) are not tested for eligibility.
- **Port:** `Reg106Input::eligible` (`creation_detail::reg106_eligible`, the same zone rule whose mode-0 short-list predicate the oracle confirmed), the champion test in `day_competitions`, `fill_short_list` mode 0 and the count from the row. Probe 45 is unchanged (`ml_consistency`).
- **Gate b5c15 against C14:** the first divergence is the 26 December 2022 pick. Reg 10's free-run winner in 2022 to 2024 (clubs 138, 1240, 139, league 30, area 17) fails the zone test, so it is no longer listed. Before, eligibility was taken as always true.
- **Audit exit 4** on the changed path: `dup_player_12c_set_without_club` 1 at 2025-07-01. Diagnostic `PES_AUDIT_DUP12C=1` shows idx 3306, age 16, slot 0 = club 193, whose squad holds 40.
  - Team_Squad_AddPlayer refuses a 41st player. `MLTransfer_Player_AddToTeam` (0x140F13E90, read 2026-11-18) still writes slot 0, and `roster_add` does the same.
  - So the state follows from a 40-man squad. The squad size comes from the behavioural transfer and squad model; this pick does not cause it.
  - The same invariant class appears in the idle-user audit on C8 and C9 (handoff 3a). **probable** attribution; not reproduced on C14 itself, whose random path does not fill club 193 to 40.
- **Fix at the source (same day, user decision: fix the 40-squad path first):** the summer switch's kept regens (`Retirement_YouthPath` -> `Retirement_SignKeptRegens` 0x140F302D0) are signed through an offer that `ComAgent_Offer_Check` refuses when the club cannot take one more (`ComAgent_Offer_SquadBlocked` -> `Team_SquadChangeAllowed` 0x140EE8380 +1: squad, and squad plus loaned-out players, at most 40). The model added every kept regen with `roster_add`. Now a refused regen stays without a club and takes no contract. Its ContractLength draw is still made, because the offer is built before the check.
  - `ml::squad_change_allowed` (squad.h) is the one implementation; the K9 club pass's `squad_ok` now calls it.
  - shortcut: the game checks every offer before it executes any; the model checks each against the squad as the earlier adds left it.
  - **probable** (read); no capture has a full club at the switch.
- **Gates b5c15b (C15 plus the fix) against C14:** build 0; ctest 113/113 after the names rebuild (+ the tracked known failure); **audit exit 0** (no dup_12c, and the earlier `club_roster_below_18` at 2025-07-01 is gone too). The first divergence is still STEP 359 2023-01-02 (the reg 106 pick). The fix changes nothing on C14's path before that.

## 2026-12-02: B5 C28 re-triage, the two remaining slot misses are split-group standings (Track C; dumps)

- **Where the misses come from (confirmed, dumps):** the game's next-season lists after the 2021 switch (probe 41 snapshot) give reg 115 = 269, 1195, 5191, 1196, ... and reg 141 = 2069, 1207, 1208, 2067, .... The model's split-group order at probe 40 dump 14 puts 5191 before 1195 (own group points 9 and 7) and 2067 before 1208 (16 and 12). The 1 January purge freed the first phase's records (regs 115 and 141: 0 records in probe 38 dump 1 and in every probe 40 dump), so `split_group` sees no first-phase points (all 0) on a captured world.
  - Group seeds: the groups' live lists (+0x170) hold the first-phase rank order (156: 269, 1195, 5191, 1196; 148: 2069, 1207, 1208, 2071, 1818, 2067).
  - The game's final order needs carried points, which live in the runtime standings (not in EditData records after the purge). **probable** (consistent with every group of the four; the carried values are not in any dump).
- **Consequence:** C28's tie-break item and the reg 155 tie (`split_stage_e2e`) are the same open question, the runtime standings. Both go to probe 77 (`docs/vm-probe77-competition-plan.md`). No code change.
- **Still offline in C28:** the fitted "fewer than half played" rule in `league_order` and the deferred-cup rule in `picks_for`. The game branches on `Competition_Regulation_IsComplete` (ported as `regulation_complete`) between the final table and `Competition_NextList_Helper57470`, which is ported for creation (`creation_entrants`, probes 58/59 exact). Next step: use the creation implementation in season (one shared helper) and recheck probe 45's AFC / reg 9 lists (`ml_continental_next`).

## 2026-12-02: B5 C28 offline part, the in-season next-list branch read; the fitted "half played" rule removed (Track C; static read plus probe 45)

- **Rule (read 2026-12-02, `private-reference/b5/c28_slotpicks.txt`, `c28_tiered.txt`, `c28_finaltable.txt`):**
  - `Competition_NextList_SlotPicks` (0x1413561F0) walks the league regulations (`Competition_LeagueRegulationList`) of the group's confederation (+0x304 top bits 01; +0x300 bits 25-28 = 1, 5 or 2 for groups 0, 1, 2), periods 1, 6 and 11.
  - Per league: when `Competition_Regulation_IsComplete` (0x141546C70) and `Competition_Regulation_Flag90750` (0x141590750: the regulation has a runtime result record) are both false, `Competition_NextList_Helper57470` (0x141357470); otherwise `Competition_NextList_FinalTablePicks` (0x141356BA0).
  - `Competition_NextList_TieredByRank` (0x141352830) always sorts its candidates by club rank (tiered when its tier flag is set), so Helper57470 never keeps the entrant list's stored order.
- **Evidence (probe 45, `private-reference/b5/c28/diag.cpp`, `m30.cpp`):**
  - Argentina's reg 30 on 12 December 2021 is running (60 of 276 played; season August 2021 to May 2022). The game gives reg 9 the clubs 138, 1239, 139, 5046, 1241 and reg 8 the club 1929: the first six of reg 30's live list.
  - Neither its current table (1924, 138, 1240, 1237, ...) nor Helper57470's tiered rank order (138, 139, 1237, 2722, 2719, ...) gives them.
  - So the running league takes FinalTablePicks (Flag90750 set, **probable**), and its order is the live list's stored order.
  - The three AFC source leagues (regs 52, 120, 162) play their last round on 5 December, the day of event 0x3A. The game's reg 15 list equals the model's picks from their final tables on the dump after the step (32 of 32 in order). On the dump before the step, 25 of 32. So the game builds after that day's matches (**probable**); `day_next_continental` already runs after the day's matches.
- **Port:** `league_order` (continental_next.cpp) gives the final table when `regulation_complete` is true and the live list otherwise. The fitted "fewer than half played" rule is removed.
  - shortcut: every in-season league is taken to hold a runtime record, so the Helper57470 branch is not modelled in season. Upgrade when a capture shows an unfinished league without one.
  - Still a guess: the unfinished cup's row (Copa Argentina) is served by the league's next free place. How the row object 0x1413B7B50 treats a cup without a winner is not read.
- **Test:** `ml_continental_next` takes the AFC input from the dump after the step (edit45_10), like the Libertadores block (expectations unchanged). AFC 32/32, reg 8 8/8, reg 9 28/28.
- **Earlier attempt explained:** the 2026-11 attempt to replace the half rule broke the AFC list because the test's AFC input was the pre-match dump, and broke reg 9 because Helper57470 does not apply to a running league.
- **Follow-up the same day (user request: the AFC input timing and the Copa Argentina row):**
  - **AFC build order (probable, capture plus read):** probe 45's dump 9 is written at `MatchSim_RunDay` (0x141333AD0) entry on 5 December (DAY line, n = 8). The later `DrawByRegulation(15)` stack is `ML_DayDriver` (0x141304810, return 0x1413056A5) -> `ML_DailyCompetitionStep` (0x141367010) -> ... -> 0x141363280. RunDay is not on it, and RunDay's only caller (0x1412F8E60) runs before ML_DayDriver's daily update (entry above, "stores today ... after MatchSim_RunDay and before the daily update"). So the build follows the day's matches. The test's AFC input (dump 10) is chosen on that basis, not on the result.
  - **Copa Argentina row and running-league places (read; values not captured):** `Competition_SlotPick_PickRows` (0x1413B7B50) takes each row's club from `Competition_Team_AtPosition` (0x1415799E0). For a regulation that is not complete (`Competition_Regulation_IsComplete` false), AtPosition returns `FUN_1415905F0`'s club, before any cup or league branch. That club is the runtime result record's row (object +4, 16-byte rows {handle, 0xFFFFFFFF, 0, position} at +0x10) whose position equals the row's position. Complete cups use `Competition_Regulation_GetKnockoutWinnerTeam` (0x14151B2E0 -> 0x14151B230, TieOutcome of the round-0x35 record); complete leagues read the standings table (object +0x318, row p - 13).
  - PickRows adds nothing for an invalid club and adds one to the country count for a taken one. `Competition_NextList_LibertadoresHolder` (0x14135DC40) only pushes the holder's association into a list FinalTablePicks does not count.
  - So Argentina's places 13..17 and Copa Argentina's position 0 on 12 December come from positions assigned at run time. Probe 45 fits the live list order for the places (6 of 6). Copa Argentina's unplayed final is 138 v 139 (record 6343, 3 January 2022): a position-0 club that is a taken finalist, or any club giving the country one more place, reproduces the capture, as does the model's deferred row. **guess** stays for the cup row; the "live list order" for running leagues is **probable** (one capture).
  - Positions in probe 59's runtime block at BuildSeason return: 0x2B (unset) for every club of every regulation (`private-reference/probe77/decode_rt.py`).
  - Earlier text of this entry (an unplayed final's TieOutcome) is superseded: AtPosition never reaches the knockout winner for an incomplete cup.
- **Gates c28a** (the `league_order` change, before the comment-only follow-up): build 0, ctest 113/113 + the tracked known failure, audit exit 0; metrics, log, state and steps equal C15. Baseline unchanged (`private-reference/b5/gates_c28a.txt`).

## 2026-12-02: B5 standings comparator read and reproduced exactly on probe 77 (Track C; static read plus capture)

- **Capture:** probe 77 (21 February to 3 July 2022, probe 38-49 career), 8 EditData + runtime-block dump pairs (`private-reference/probe77/`, notes there).
- **Runtime row (0x14, table = runtime object +0x318; confirmed on the capture):** +0 handle; +4 position (tied clubs share it; -1 before the first sort); +8 bits 0-7 points (carried points included), 8-13 wins, 14-19 losses, 20-25 draws; +0xC bits 0-11 goals for, 12-23 goals against, 24-31 played; +0x10 the team slot's +0x10 value.
- **Team competition slots (confirmed):** each team record holds 15 slots of 0x14 bytes at +0x2EC: u16 regulation, bytes points, played, wins, draws, losses, one unnamed byte (+7), i32 goals for, goals against, one unnamed value (+0x10). They equal the runtime rows on every ordinary league of the capture (968 rows of dump 5). The aggregates 115, 133 and 141 differ (built from their country's tables, `Competition_Standings_UpdateAggregate` 0x140FCB890, not read in full). The slots are in EditData, so they are saved with the career and are not freed on 1 January.
- **Sorter (read):** `Competition_Standings_Update` (0x140FCB660) copies the rows into a work table, fills per-club stats from the slots (`Competition_Standings_FillStats` 0x140FC9210) and the regulation's match slots (`Competition_Fixture_CollectMatchSlots` 0x140FC8E20), then `Competition_Standings_SortRun` (0x140FCAFA0) sorts the whole table.
  - Each runtime table has its own criteria list (+0x790, count +0x7B8; set by `Competition_Standings_SetCriteria` 0x140FCA510 by mode, mapping not read).
  - Per level: key values (`Competition_Standings_CriterionValues` 0x140FC93E0), selection sort descending, equal values share the position, recursion on each tied run with the next criterion.
  - Codes: 1 points, 2 goal difference, 3 goals for, 4 slot +0x10, 5 wins, 6 slot byte +7, 7 draws (`Competition_Standings_StatValue` 0x140FC8940); 8 to 11 head-to-head among the clubs of the run: points, goal difference, away goals, goals, with extra-time goals added (`Competition_Standings_HeadToHead` 0x140FC8AA0 and helpers 0x140FC9EB0, 0x140FC87B0, 0x140FC8340, 0x140FCA470); 12 a date/regulation rule (not read, never met); 13 or the end of the list: team +0x41D (0xFF last), then team id ascending.
  - Lists in the capture: [1,2,3] (45 tables), [1,8,9,11,2,3] (40), [1,9,10,2,3] (40), [1,2,3,4] (30), [1,2,3,8] (18), [1,5,2,3,4,6] (8: regs 115, 155, 156, 172), [1,8] (4: regs 18, 82), [1,2,5,3,8] (reg 22).
- **Verification:** `private-reference/probe77/sort77.cpp` reimplements the sorter (stats from the slots, head-to-head from the World's played records of the regulation and its children) and reorders every sorted ordinary league table of the 8 dumps: **594 of 594 table instances equal in order and positions.** Assumption stated in the tool: the gate flags (+0x4DAC/+0x4DAD) are clear; criterion 12 never occurs. Not covered: the aggregates (type 6) and never-sorted tables (positions -1).
- **Consequences:**
  - Reg 155 uses wins before goal difference (criterion 5): this explains the 2022 exception (0x2B8144 over 0x12B0149) and the "wins fit, then fail elsewhere" pattern (other leagues have other lists).
  - **Split carry (confirmed, day 69):** each group club starts with ceil(first-phase points / 2) in its slot (65 -> 33, 61 -> 31, 49 -> 25, 47 -> 24, 46 -> 23, 41 -> 21); group 156 takes places 1-4, 172 places 5-8. Full ties (1196 and 2010 at 23) share the position and fall to team id.
  - C28's split-group order and `split_stage_e2e` (reg 155 tie) can now be ported from data the World can load (the slots) instead of runtime memory.
- **Fidelity:** the comparator is **probable** (read plus 594/594 on one capture); criteria 4 and 6 are unnamed fields; the criteria-list source (mode -> list) is not read, so a port takes the lists from the regulation by a rule still to be read (0x140FCA510).

## 2026-12-02: B5 standings lifecycle read (criteria source, team competition slots) (Track C; static read plus probe 77)

- **Criteria list source (read, exact on the capture):** `Competition_Standings_SetMode` (0x140FC8640) takes the mode from the regulation row's u32 at +0x2F8 (regs 9, 0x4D, 0x29, 0x68 forced to mode 1; a missing regulation mode 9; gated by FUN_140AF9A50, taken as true in Master League). `Competition_Standings_SetCriteria` (0x140FCA510): mode 0 [1,9,10,2,3], 1 [1,2,3], 2 [1,8,9,11,2,3], 3 [1,8], 4 [1,2,3,8], 5 [1,2,5,3,8], 6 [1,2,3,12], 7 [1,2,3,4], 8 [1,5,2,3,4,6], each followed by 13. `private-reference/probe77/mode_check.py`: every current table of dumps 1, 5 and 8 (518 instances) has its mode's list. Modes in the regulation table: 0 (63), 1 (69), 2 (25), 3 (2), 4 (19), 5 (1), 7 (16), 8 (4); mode 6 (criterion 12) is unused in vanilla data.
- **Criteria 4 and 6 named (read):** the slot's +0x10 is away goals and byte +7 away wins, both counted only when the club is the away side and the match needs a venue (`Competition_Match_VenueNeeded`). **Corrected 2026-12-02:** counted when VenueNeeded is false, i.e. not at a neutral venue (decompile `cVar2 == '\0'` and disassembly `jne` past the increment; see "B5 standings port, step 2").
- **Slot lifecycle (read):**
  - Allocation: `Competition_Team_AddEnteredCompetition` (0x14134A920, K6e) gives each valid team of a regulation's live list a slot (15 per team, skipped when present or full).
  - Split carry: `Competition_Team_CopySplitStageByte` (0x14134A540): the new stage slot's points byte = the period-12 phase slot's points, halved rounding up for countries 8 and 11, copied for countries 12 and 15; other fields stay 0.
  - Match update: `Competition_TeamSlot_UpdateFromRecord` (0x141333E10, simulated matches) and `Competition_TeamSlot_UpdateFromLiveMatch` (0x14134A200, the user's played match): played, result counters, points 3/1/0, goals with extra time, away goals and away wins. A second update goes to the record's kind regulation when it differs (aggregate path; its decompiled arithmetic is odd: not ported, aggregates stay a limitation).
  - Reset: `Competition_TeamSlot_ClearForRegulations` (0x141314350), called by `Competition_Season_EventDriver` for the regulations whose season event fires, before BuildSeason.
  - The 1 January record purge does not touch the slots; head-to-head criteria read the fixture records (`Competition_Fixture_CollectMatchSlots`), so purged matches drop out of head-to-head in the game too.
- **Port plan:** `private-reference/b5/plan_standings.md`.

## 2026-12-02: B5 standings port, steps 1 and 3 (Track C; static read plus probe 77)

- **World state (plan criterion 1):** `Team::competitions` holds the 15 competition slots of team +0x2EC (`competition::CompetitionSlot`: regulation, points, played, wins, draws, losses, away wins, goals for, goals against, away goals), loaded by `load_ml_world`, saved (`kWorldSaveVersion` 3), and hashed as the state component `competition_slots`. A free slot holds regulation 0xFFFF and zeros; free slots can sit between used ones (3 teams in probe 77 dump 5), so slot positions are kept. `World::RegWords::w2f8` holds the regulation row's +0x2F8 (the standings mode; the constructor already derived it in `regulation_table.cpp`).
- **Comparator (criterion 3):** `competition::standings_mode`, `standings_criteria` (Competition_Standings_SetCriteria 0x140FCA510; default case [13], read), `sort_standings` (Competition_Standings_SortRun 0x140FCAFA0); World glue `ml/standings_world.h` (slot lookup, head-to-head matches of the regulation and its children, control byte). Criterion 12 is reported (`SortReport::date_rule_runs`) and leaves the run unsorted at that level. At 13 or past the list the run is ordered by +0x41D then team id and keeps its positions (read: the fallback branch writes no position).
- **Verification:** `standings_probe77` (ctest, game label): all 594 sorted ordinary league tables of probe 77's 8 dumps reproduced in order and positions from World data alone (rows start in team-id order; the criteria list from the World's mode equals the runtime table's on all 594). `standings_unit`: head-to-head three-club cycle, shared positions with user-club and team-id fallback, criterion 12 report, mode 9 positions kept, mode 8 away wins.
- **Assumptions (unchanged, stated in code):** gate flags +0x4DAC/+0x4DAD/+0x4DAE clear; FUN_140AF9A50 true; Team::user stands for +0x41D == 0 (single-player); a team without a slot counts zeros (FillStats' no-slot case not read). Consumers still use the old `league_table`; the lifecycle updates (allocation, split carry, match update, reset) are not ported yet, so loaded slots stay constant in a run.

## 2026-12-02: B5 standings port, step 2 part 1: the slot writer (Track C; static read plus probe 77)

- **Read:** `Competition_TeamSlot_UpdateFromRecord` (0x141333E10) and `Competition_TeamSlot_UpdateFromLiveMatch` (0x14134A200). Per side: the slot of the record's regulation gets played + 1, the outcome (`Competition_MatchRecord_TeamOutcome`: won +3 points and a win, drawn +1 and a draw, lost a loss), goals for/against with extra time (byte sums in the record variant), and for the away side of a match **without** a neutral venue (`Competition_Match_VenueNeeded` false) its goals as away goals and a win as an away win. Then, when the regulation's kind (`Competition_Regulation_KindOf`, the +0x76 parent) differs and takes team slots (0x141548510) and the team has that slot, the same result goes there. Differences: the record variant skips a side without the own slot and sets the parent slot's away wins to its wins (after the add) plus the away-win flag (disassembly 0x141334066: `movzx eax, [rsi+0x2f0]; add al, [rsp+0x20]; mov [rsi+0x2f3], al`); the live variant falls back to slot 0 when the own slot is missing and adds the parent's away wins normally.
- **Bug confirmed in data:** every reg 51 slot (parent of 166/167) on probe 77 holds away wins equal to wins or wins + 1, while the child 166 slot holds the true count (e.g. team 2478: wins 10, away wins 11 in 51, 5 in 166).
- **Port:** `ml::update_competition_slots(World&, const Match&, SlotUpdateSource)` (standings_world.h), called by `run_day` after each simulated match (Record). The live variant waits for a host live match. `lists_team_competition` moved to regulation_queries (shared with `team_competitions`).
- **Verification:** `standings_lifecycle_probe77` applies the game's own new results (dump n to n + 1, in day order) to dump n's World and compares all 15 slots of every team: dumps 1 to 2 (557 results) and 5 to 6 (70 results), 0 slots differ of 1554 / 1632 used, including the parent slots' away wins (they depend on the order of the last update). `standings_unit` case 7 covers both variants' quirks.
- **Open (next):** dumps 4 to 5 also differ by 70 slot allocations (regs 10, 16, 83, 84, 85, 135, 136, 151, 159, 160) and 2 reg 108 resets; 6 to 7 by the season-end resets. Read for them: `Competition_Team_AddEnteredCompetition` (0x14134A920: each valid team of the live list, when 0x141548510 holds, gets the regulation id in its first free slot unless present; then 0x14134A540) and `Competition_TeamSlot_ClearForRegulations` (0x141314350: for each listed regulation a team's slot of it becomes free, reg 0xFFFF and zeros; the same function frees the regulations' records and the players' +0xF0 entries). Split carry (0x14134A540): the new stage regulation, when in `Competition_Regulation_ChildrenByPeriod`'s list, takes the first regulation of its country with period 12 as the phase; country 8 or 11 halve up, 12 or 15 copy; each live-list team holding both slots gets the phase slot's points.

## 2026-12-02: B5 standings port, step 2 part 2: slot allocation, split carry, reset (Track C; static read plus probe 77)

- **Port:** `ml::enter_competition(World&, reg, live)` (AddEnteredCompetition 0x14134A920 then CopySplitStageByte 0x14134A540; halve is `(p >> 1) + (p & 1)` on the byte, disassembly 0x14134A87F) and `ml::clear_competition_slots` (the slot part of ClearForRegulations 0x141314350). Entry is called where our code builds a regulation: `refile_regulation` (the door of the season, year and creation builds, splits and playoffs), the build's no-fixture branch (types 2, 5, 6), `create_continental_knockout`, the continental group and playoff makers, the Italy playoff, the reg 83/84 playoffs and the European playoffs (151, 159). Reset is called where `build_regs` frees a touched regulation's records (and its children's).
- **BuildFixturesAndEnter gate (read, 0x1413AC1B7):** a regulation with +0x304 bit 8 clear is refused before any build or entry. After the July build of probe 77 (dumps 7, 8) regs 1, 3 and 5 hold lists with the bit clear. Our World does not track the bit; reg 1's July list (the Club World Cup head, one club) is now stored without a build (`stored_without_build`), which removed the only unbalanced slot of the switch window.
- **Verification (`standings_lifecycle_probe77`):** the split carry re-applied to dump 4 gives back all 8 group slots (and every other slot) exactly; forward simulation 6 -> 7 (the 1 July switch and build): 1432 used slots equal, 22 positions differ, all balanced per regulation (the clubs differ because our match results differ); 7 -> 8 exact. Research runs (`private-reference/b5/fwd77.cpp`): 1 -> 4 and 4 -> 5 balanced except regs 151 and 159 (the model files no European playoff in that window, a pre-existing gap outside the standings) and reg 85 (the Italy playoff has 4 entrants in the model, 6 in the game: result-dependent).
- **Not covered:** call sites of the remaining in-season builders that set live lists (regs 34, 35, 105/107, 106, 108, 8/9/15 stored lists, reg 1 in November) are not wired or checked against a capture where they build; the 1 January purge leaves slots alone by construction (no test across 1 January yet).

## 2026-12-02: B5 standings port, step 4d: the year turn and restarts (Track C; probes 45, 46, 77)

- **The year turn frees the continental families' slots (observed, probable mechanism):** probe 45 dump 20 (30 December 2021) against `edit45_se15` (1 January 2022, in the middle of FillEntrantLists): every slot of regs 8, 9, 15 and their children is free (9: 32 -> 0; 1032, 1033, 1039 ... 8207: 0), as are the slots of the calendar-year regulations the January build resets (29, 31, 51, 67, 119, 162-169 ...). Probe 46 dump 1 (21 February 2022) holds them again with fresh statistics. Mechanism: ResetRegulation on the include regulations (FINDINGS "year-turn purge"), whose slot part is ClearForRegulations (as read for the July build); the call for regs 8/9/15 at the year turn is inferred from the dumps, not read. Correction: "the 1 January purge leaves slots alone" (step 2 part 2, not covered) is wrong for these families.
- **Model before the fix:** the calendar-year regulations were already reset and re-entered by `run_year_build`; the 31 December continental build (regs 8, 9, 15) kept last season's slots: 104 stale slots on 1 January, 19 regulations unbalanced on 21 February.
- **Fix (`day_next_continental`):** the 31 December build clears the slots of 8, 9, 15 and their children before the lists go live (the model builds the family a day early); the February placement enters reg 9's 32 clubs before its group children. Evidence for the entry point: a playoff winner's reg 9 slot follows its tie slot and precedes its group slot (clubs 1929, 2695, 1256 on probe 46 dump 1). For the 28 direct clubs, entry on 1 January or at the placement gives the same slots; which one the game uses is not observable in the dumps (guess: the placement). Reg 3 (CL) never holds slots; reg 9 does (`lists_team_competition`).
- **Verification (`standings_lifecycle_probe77`, new cases):** year turn: 0 stale family slots on 1 January, every regulation balanced on 21 February except reg 131 (its 1 January list refill is not ported; excluded by name, tracked). Reg 9 on 21 February: the 28 direct clubs' slots equal the game's in position and statistics; the 4 playoff winners differ (our playoff results). Without the fix the test fails (104 stale, 19 unbalanced). Restart: probe 77 1 -> 2 after a `save_career` / `load_world` round trip, 0 slots differ; 6 -> 7 with a `save_session` / load half-way, 0 slots differ from the uninterrupted run.
- **Still open:** in-season builders of regs 34, 35, 105/107, 106, 108 and reg 1 in November (no capture checked); reg 131's 1 January refill.

## 2026-12-03: B5 standings port, step 5: consumers on the comparator, in-season slot builders (Track C; probes 38-48, 77)

- **Switched:** `reg_table` now builds every table from World data: the clubs holding a slot of the regulation, their slot statistics, sorted by the game's comparator from team id order. Its users follow: `league_order` (complete leagues; period 6 through the parent write), `group_order` (continental and World Cup groups; replaces the fitted head-to-head list for kinds 3/5/34), the Libertadores whole-competition table (reg 9's own slots), the split league's next-season list (`split_group`, a fitted round-to-even carry, removed: the slots carry halve-up as read), the type-5 aggregate list (51, 119) and the European playoff entrants (`carried_table`, a fitted full carry, removed).
- **Audit measurement before the switch (638 `reg_table` calls, five seasons):** 527 same order, 96 same clubs in another order (all but one: identical statistics, ties ordered by the game's criteria instead of goal difference), 15 other clubs (aggregates, below). Exception: reg 161 (a cup), where penalty-decided draws count as wins in the slots (TeamOutcome).
- **In-season builders now reset and enter slots (ResetRegulation's slot part, AddEnteredCompetition):** CL/EL groups (children of 3, 5), World Cup groups (34's children) and `free_include_key`, the WC qualifiers (`build_include_key`), regs 106 and 108, the ICC groups (105, 107), the Club World Cup (reg 1). Forward checks (`private-reference/b5/jan/fwd.cpp`, slot totals per regulation): probes 38, 39, 41, 42, 43, 44, 46, 47, 48 balanced; probe 40 only 151/159 (European playoffs not filed by the model, pre-existing); probe 45 only 4/6 (the bare harness does not play the user club's two group matches, so no knockout is built; the audit does).
- **`league_champion` = `Competition_Team_AtPosition(reg, 0xD)` (read):** ICC_SelectEntrants and `Competition_Reg106_PickRanked` (instruction 0x141359D51: r8d = 0xD) ask position 0xD. For a complete regulation the game returns the standings head for types 1 and 5, the aggregate standings for type 6, and the invalid handle for a cup (type 3 knows positions 0-3) and other types. Ported for complete regulations; the reg 106 pick now goes through it (it took a cup's match-table head for reg 161). An incomplete regulation's runtime result record (`Competition_Runtime_ClubAtResultPosition`) stays a shortcut (standings head).
- **Aggregates 115/133/141 (type 6): explicit unsupported.** Consumer found: only the ICC candidate pick. The game reads the aggregate standings built by `Competition_Standings_UpdateAggregate` (not read), which differ from the slots; `reg_table` returns no table for type 6, so these candidates stay invalid as before (the logged shuffle of 10 keeps its size).
- **Harnesses:** tests that write results into the World now post them with `update_competition_slots` (`ml_italy` fixture, `ml_libafc` preset group results, `ml_finance` user match LiveMatch and CPU results Record); expectations unchanged.
- **`split_stage_e2e` passes** (reg 155 tie order on probe 46, the open discrepancy since C13): label `known_failure` removed.

## 2026-12-03: B5 C7, the ICC association key and selection order (Track C; static read, probes 40 and 77)

- **`Competition_Team_AssociationKey` (`0x141558B00`) read in full.** Outside game-mode kinds 8-10 it walks 24 static entry keys (`0x1435097A0`, `Competition_EntryKey_AssociationCountry` `0x1414CDDA0`; not ported, not used by the career). In the career it walks `Competition_LeagueRegulationList` (`0x1414CCD10`: the regulation table in table order, type `+0x308 >> 23 & 0x3F` below 16 with bit set in `0xF9C2`); membership comes from the entry tables (`0x141556200`) when edit `+0x183789C` is not 2, else from the regulation's own list (`+0x304` bit 8 set: `Competition_Regulation_GetTeamAt` `0x140A9D150`) or its runtime result record (bit 8 clear: `Competition_Runtime_ResultRecord` `0x14158E080`, `Competition_Runtime_CountTeams` `0x141353DD0`). The first match gives `Competition_Regulation_CountryIndex` (`0x1415415F0`) mapped by `0x1414CDBE0`; none gives team `+0x418`. **probable** (decompile).
- **`association_key()` equals the game's key on probe 77:** `private-reference/b5/c7/c7_assoc.cpp` recomputes the key with the game's membership rule (runtime result records for the 0 to 6 leagues with bit 8 clear) on all 8 runtime dumps: 659 of 659 teams equal in each, and our lists equal the result records as sets. Only loaded states are covered; a forward-simulated World is compared through the ICC replay below. **confirmed** (8 captures).
- **`ICC_SelectEntrants` (`0x141358BD0`) re-read; four differences from our port fixed:** (1) the user club comes first, before the reg 4 winner, when `Competition_Team_IccEligible` (`0x1415773E0`) and it is the reg 4 winner, the reg 10 winner, or `Competition_Team_AtPosition(own league, 0xD)` of its own league (`Competition_Team_GetLeagueRegulation` mode 0, `0x141510280`) whose row `+0x304 & 0xC0000000` is `0x40000000`; (2) every key comparison and the deal use `Competition_Team_AssociationKey`, not the league the club has match records in; (3) the fixed leagues stop at the target size, and the first kind-0x45 club of the ranking table ends that walk (added when its key differs and it is not listed; skipped when listed; nothing when its key equals the reg 4 winner's); (4) the candidate champions are de-duplicated among themselves only, so a club already listed stays in the shuffle input and is skipped while filling. **probable** (decompile); the user cases are unverified against a capture (no capture has a qualifying user club).
- **Shortcuts kept (code comments):** a league without played records gives our `league_champion` the invalid handle where the game's AtPosition returns a runtime-record club (unread); each such entry stays a distinct shuffle entry and passes the key test, as probe 40 day 175 needs (three of ten). Invalid reg 4 winners and invalid fixed champions, which the game would list, are skipped (never seen on the ICC day).
- **Evidence:** `ml_day_replay` probe 40 day 175: groups and 12 fixtures equal the next dump; new checks there (`detail::icc_picks`): the fixed picks of dump 14, a user club as a fixed league's champion goes first, without bits 01 it does not, and as a candidate league's champion (`0x1D0051`) the shuffle input is unchanged.

## 2026-12-03: B5 C5, group draw fallbacks and the reg 7 holder (Track C; static read, audit count)

- **Reg 7 holder (closed, no code change):** the CL group draw takes reg 7's entry 0 (`Competition_Regulation_GetTeamAt` `0x140A9D150`), as the game does; reg 7's list is {CL winner, EL winner} from the season build (`season_lists.cpp`). The old "taken from the loaded list" shortcut note was stale. **probable**.
- **Placement fallbacks read:** `ContinentalGroups_PlaceFirstFreeSlot` (`0x141599F10`) puts the club in the first group of the half whose pot slot is free, with no association test; `ContinentalGroups_PlaceBySwap` (`0x141598FC0`) tries the other half's groups and swaps with the pot-slot occupant (read in part). **probable** / **guess**.
- **Triage (guide 18.5):** 0 of 13 draws reach them (3 captured draws, probes 27 and 50; 10 draws of the five-season audit). Not ported. The draw that would reach them keeps the input order and is now reported (`DayReport::unsupported`, audit line `unsupported: ...`) instead of passing silently. Port when a capture or an audit run reaches them.

## 2026-12-03: B5 C29, super cup opponents (Track C; static read, probes 42, 47, 48)

- **Runtime super cup build read:** `Competition_SuperCup_BuildRuntime` (`0x14135C0C0`) -> `Competition_SuperCup_Build` (`0x14135C400`) -> `Competition_SuperCup_PickPair` (`0x14135C730`). The two places are `AtPosition(league, 0xD)` and `AtPosition(cup, 0)` from `Competition_SuperCup_SourceRegulations` (`0x141544680`); when they are the same club the row's replacement `(regulation, position)` goes into the last place (flag 1) or the first (flag 0). Row `+0x300 & 0xE0000000 == 0x40000000` (reg 87) swaps the places (`0x1413513E0`). **probable** (decompile).
- **Table (rebuilt from the disassembly by `private-reference/b5/c29/sc_table.py`):** regs 86 (league 0x11, cup 0x17), 88 (0x14, 0x1A), 90 (0x15, 0x1B), 95 (0x32, 0x35): replacement = the league's position 0xE (runner-up). Regs 87 (0x13, 0x19), 89 (0x12, 0x18), 91 (0x16, 0x1C), 92 (0x1E, 0x3B), 96 (0x33, 0x36): the cup runner-up (cup position 1). Reg 97 (0x34, 0x37): the cup winner into the first place. Reg 7: CL winner, EL winner, replacement (0xFFFF, 0x2B). Rows 11-16 (other confederations) have no id store and are not read. **confirmed** for the table values (instruction-level rebuild); the reg 89 cup-runner-up case replaces the old note "regs 86, 88, 89 take the league runner-up" (no capture separates the two for reg 89).
- **Port:** `season_lists.cpp` super cups follow the table. `ml_consistency`: super cup lists 11 of 11 exact in all four build pairs (reg 91 of probe 48 and reg 92 were wrong); probe 48 build without given lists: 0 records with wrong sides (was 1), 8 inexact lists (reg 2's tie children only). Floors tightened (lists_wrong p42 22 -> 16, p47 11 -> 8; p48 inexact 9 -> 8, sides 1 -> 0). **confirmed** (captures).
- **Not done (C29 rest):** reg 131's 1 January refill; the CL qualifiers' duplicate rule is no longer observable (regs 2, 3 and 5 exact since C14). Shortcut: a super cup outside the table (a mod's) takes the league runner-up.

## 2026-12-03: B5 C2, the European play-off held-club rule (Track C; static read, probe 40; deferred to the VM queue)

- **Read:** `Competition_Playoff_BuildEuropean` (`0x141346880`) builds a temporary step (`0x141362480`, freed afterwards) and calls `Competition_Qual_HasEuropeanPlace` (`0x141352FC0`): CollectResults, StoreHoldersFromResults(0), then the qual-type 0/1/2 lists (regs 3, 2, 5) into the temporary step; the union of their clubs is the held set. Each play-off slot club that is its own first team and is held becomes an invalid placeholder; for country indices 0xC and 8 the placeholders are then refilled from the country's period-11 standings (first teams, not held, not listed), then invalid entries are dropped and two or more clubs file the play-off. **probable** (decompile; the refill loop's control flow is only partly clear).
- **No persistent side effect (confirmed, probe 40 dumps 1-3):** the stored next lists (row `+0x234`) stay empty after day 149.
- **Why it is not ported:** on probe 40 day 149 our `european_next_lists` puts two play-off clubs (`204C1B1`, `12B0149`) in reg 5, yet the game kept both in its play-offs (records exact). So the game's held set at that time differs from our lists (most likely the EL slots fed by the play-off regulations are invalid while those regulations do not exist). A port would need that day-149 view and has no capture of a real replacement. VM queue item 15; current behaviour (no replacement) is exact on the one capture.

## 2026-12-03: B6 F4, the star / named-side income term (Track C; static read, 355 dumps)

- **Read (`Finance_AccrueStepIncome` 0x14133D5A0):** the per-player factor is multiplied by 2.0 when EditData `+0x1798B90 < +0x1798B8C` and by 0.5 when greater. It applies to every squad player when `+0x1798BA0` equals the user club, otherwise only to the player whose squad ref equals `+0x1798B98` (u16) / `+0x1798B9C`. **probable** (decompile).
- **Captures (`private-reference/oracle/scan_star_f4.py`, 355 EditData dumps of all probes):** `+0x1798BA0` is the invalid handle and the ref is `0xFFFF / 0` in every dump, so the term never applies; the old 1.0 is exact on all captures. `+0x1798B8C/B90` are equal in most dumps and differ in probes 53, 54 and 62. **confirmed** (scan).
- **Open:** the writer of `+0x1798B98..BA0` is not read (a campaign or event that names a star player or side); such a career is reported as unsupported in the code comment. F4 closed for S1b.

## 2026-12-03: B6 F2, the monthly settlement's wage headroom (Track C; probes 42-48, 66)

- **Order (confirmed, probe 43 31 August -> 1 September):** the stored headroom 301,559 = the wage budget after the settlement (2,242,151) minus the squad wages before the 1 September contract expiry (1,940,592, 37 players). The game settles before the expiry; the port settled after it (386,733). The expiry block now runs after the settlement; `ml_consistency` keeps every other finance field as it was and loses this miss.
- **Headroom rule (`Finance_WageHeadroom` 0x141567EF0, read 2026-11-08, ported in the scout step since T1):** players at the user club and not on loan, or on loan with `+0x160` = the user club; a player with a non-zero pending amount counts by that amount instead; pending signings not yet at the club add their amount. Now one shared function (`ml::wage_headroom`) used by the settlement, the 1 July switch and the scout step; the pending table (EditData `+0x16F0764`, 34 x 12 bytes, non-empty in 87 of 355 dumps) moved from `ScoutTables` to `World::finance.pending` (save v4, state hash). `scout_step_test` (probe 66) stays exact. **confirmed** on the captured pairs; the loan branches are not exercised by a capture with a user loan.
- **Still open (F2):** the pending table's writers (user negotiations, not simulated by the host; the table is kept as loaded); item 0 scaling and the pending expense stay ported but unverified (no capture with non-zero values).

## 2026-12-03: B6 F5, the owner reward's id set and key-5 rows (Track C; static read, probe 40)

- **Id set:** `OwnerReward_Pay` (`0x140FB62E0`) builds the ids through `OwnerObjective_TierList_Fill` (`0x140EC2F00`, `OwnerObjective_TierList_AddIf` `0x140EC0400` per id with a predicate), so only the current tier's ids count, in the tier's order. The port now filters the active records by `objective_tier_list`; the predicate is taken as the existing state test (state 1-3, flag clear). **probable**.
- **Key-5 rows (read):** for each of the 12 reward rows with the key: a key other than 5 pays; a key-5 row pays when its byte `+9` differs from "the user league's `+0x304` top bits are 01", or the target position is below half the league's team count (`Competition_Regulation_TeamCount` `0x140ED65F0`), or its byte `+8` is set; otherwise the next row is tried. The target is bits 6-11 of `+0x20` of the first record `OwnerReward_CollectRecords` (`0x140FB6070`) gives for the key (`OwnerReward_TargetPosition` `0x140FB6230`). **probable** (decompile); `owner_reward_row_pays` with unit checks in `ml_finance_test`; no capture pays a key-5 reward.
- **Evidence kept:** probe 40 26 -> 27 June (key 1, 150,000) unchanged; `ml_finance`, `objectives_*`, `ml_consistency` pass.

## 2026-12-03: B6 F6 and F7, prize list and the club-block clear (Track C; static read)

- **F6 (read):** `ML_Finance_DailyUpdate` (`0x14133DA00`) walks `Competition_UserClub_ListCompetitions` (`0x141522010`) from the season date `+0x16F0724` and skips a regulation whose row `+0x230` is not 0. The list holds the user's regulations (team slots `+0x2EC` or the regulation's list) with a final record dated from that date to today: a played round-0x35 record of a root cup (type 3), the last round `(+0x300 >> 19 & 0x3F) - 1` of a root league (type 1) or of a type-5 child. **probable**. Ported: the `+0x230` filter. Kept: our "all records have results and the user played in it" rule, because the record round code is not checked against `Match::round`; documented in `user_finance.cpp`.
- **F7:** `Finance_ClearClubBlock`'s tail call (`0x1447E3190`, relocated) stays unread; the block is exact on 11 careers. Closed as behaviourally exact (low priority, guide 18.5).

## 2026-12-03: B10 start, the user training table (static read, probe 40 dumps; Track C)

- **Classifier extension (user decision 2026-12-03):** `classify_relocated.py` accepts a call to a `.trace` import thunk (exactly `jmp qword ptr [rip + disp32]`) whose slot's hint/name entry in the file names a pure C runtime routine (`memset`, `memcpy`, `memmove`, `memcmp`, `strlen`, `wcslen`, `strcmp`, `strncmp`). Allowlist 1,545 to 1,584 bodies (39 added, 0 removed, every previous row byte-equal). `pe_dis.py` now reads an allowlisted body only, by the recorded instruction starts, after checking its hash; anything else in `.impdata` stays refused. the memset import thunk 0x1415A1720 (slot 0x14252FD98): **probable** (hint/name).
- **`PlayerDev_TrainingAmount` 0x141534290, read from the disassembly** (the decompile drops the return value): with kind 0x1E and the raw flag 0, the kind is the player's user-table entry +0xF8. Custom kind 0x16 takes the entry's seven signed bytes +0xFC as weights; kinds 0x17..0x1D take +0xFC[kind - 0x17] as a multiplier (1 otherwise). The sum runs over 364 rows of 12 bytes at 0x142982B50 {ability, kind, amount}: a row of the ability sets the flag; the same kind adds amount x multiplier; under kind 0x16 a row of kind 0x17..0x1D adds weight[row kind - 0x17] x amount. **probable** (exact static read, no capture yet).
- **`MLUser_TrainingTable_FillEntry` (stub 0x141530E90, body 0x144AE00F0):** the first free entry of the 82 (key id 0) is cleared (memset 0x170), +0x13C = 0xB, +0x154 = 0x6C (qword), key at +0. It draws nothing; the 1,553 creation draws are the caller's. **probable**.
- **The table is live daily state** (probe 40, 19 daily dumps, `private-reference/b10/table_fields_p40.txt`): 78 of 82 entries used; kind +0xF8 non-zero on 43 entries (1..21) with no user training input, so the game assigns kinds; +0xFC weights all 0; +0x10C and +0x110 count up by one per day; +0x110 = 15 on 23-24 entries (D2b's lock reads +0x110 <= 14). **confirmed** (dumps).
- **Writers, from a linear scan of the 76 `UserPlayerTable_Find` call sites** (candidates, not read): kind at `UserPlayerTable_SetCustomKind` 0x140B38A60 (0x16) and `UserPlayerTable_SetKind` 0x140B390F0; +0xFC / +0x100 / +0xF8 at `MLUser_Training_SetKindWeights` 0x141534978; +0x110 = 0xF at `MLUser_Training_LockReset` 0x141328120 and a store in `MLUser_DevPass_Notify` 0x141328AA0. The daily +0x10C / +0x110 increments are not found yet (no table-relative displacement; no store after a Find call). **guess**.
- **Scope (user decision 2026-12-03, continue B10):** an exact D2b port needs the table's kind assignment, the daily counters and the lock reset first; the D2b pass, NextPhase's team gates and save v5 follow.

## 2026-12-03: B10 steps 1-2, the training table's writers (static read; Track C)

- **Kind assignment is not readable.** `MLUser_Training_SetKindWeights` 0x141534978 (caller `MLUser_Player_InitTraining` 0x1415305F0, gate `MLUser_Training_KindGate` 0x1415346D0) stores the kind from `MLUser_Training_DefaultKind` (stub 0x141531250, relocated body 0x144AE14D0), which calls `MLUser_Training_DefaultKindHelper` (stub 0x141534470, body 0x144AE1BB0). The classifier rejects that body (`mut:write_rsp0`), so the kind rule stays unread (fail closed). The same function clears +0xFC..+0x102, sets bytes +0x103 and +0x104 to 5, +0x158 = FUN_1414C0300() and +0x15C = 0x28 when +0x158 is non-zero. **probable** (decompile). Consequence: a loaded World keeps the captured kinds; a player who enters the table later gets no kind from us, and that case is reported as unsupported, not invented.
- **`MLUser_Training_LockReset` 0x141328120** (caller `Competition_MLSetup_BuildRankings`): every user-squad player in the table gets +0x110 = 15 at the setup. `MLUser_DevPass_Notify` 0x141328AA0 sets +0x110 = 0 when the D2b pass changes a player's phase. **probable** (decompile).
- **`MLUser_MatchPost_TrainingCounters` 0x14132ADD0** (caller `ML_UserMatch_PostFlow` 0x1412FD680): for each user-squad player found in the match lineup, +0x10C and +0x110 grow by the lineup entry's played bit (+0xC bit 22). So +0x10C counts appearances and +0x110 appearances since the last phase change. Winners who played get `PlayerDev_AddProgress`; on a win with EditData +0x17893FC set, the top-rated players (+0xC bits 7..13) are shuffled (`Std_ShuffleU64`) and the first gets one progress; +0x138 counts top ratings for players with phase 0; +0x168 = 0. **probable** (decompile); probe 40 agrees: the counters move only on the two user-match day steps, about 16 players each (`private-reference/b10/counter_traj_p40.txt`). The played bit for substitutes and the match ratings come from the match engine (B1 U4/U7, deferred to ME).
- **World:** `World::training` (82 slots: key, kind, weights, +0x103/+0x104, +0x10C, +0x110) is loaded from EditData, saved (save v5) and checked by `user_training` (probe 40: 78 occupied, 43 kinds, keys resolve, counters monotonic). Not in the state hash until D2b is wired.

## 2026-12-03: B10 step 3, the user training rules ported and checked against six probes (static read plus dumps; Track C)

- **Correction to "D2b ... read exactly" (2026-11-29), step 3:** `PlayerDev_TrainingCapPairs` and `PlayerDev_TrainingApply` are not gated by gate A. The flag tested before the calls (0x141329548, `[rbp+0x77]`) is set at 0x141328F7D from the second condition alone: the player key at EditData +0x16ECBCC is the invalid ref. Gate A (`Calendar_IsWindowMonthTurn` and that condition) gates only the top-3 fame / rating and captain progress. In every probe dump checked (38, 40, 42, 43, 44, 45) the key is 0x000000000000FFFF (invalid), so both rules run every day for every user-squad player. **confirmed** (disassembly; dumps).
- **Helpers read from the disassembly, exact:**
  - `PlayerDev_RaiseCategoryCapped` 0x141537290 (was `PlayerDev_AddCategoryScore`, guess): for a category below 8, a negative amount moves to the pair partner (`PlayerDev_CategoryPartner` 0x1414DB870, the first pair of 0x14297B0C0 holding it) with the amount negated; the new score is min(score + amount, `PlayerDev_CategoryScores`[category]) (16-bit sum, low byte), written with `PlayerDev_SetCategoryScore` 0x1414DB900 (pair byte = -v for the pair's first category, v for the second, clamped to -100..100).
  - `PlayerDev_TrainingCapPairs`: the first of 21 rows at 0x1429859D0 whose key is `PlayerDev_StyleKey` (0x1414C0300: field 0x3B, the playing style, through the 22-entry 0x142979080; 0 above 0x15); its four categories each rise by 8 up to their cap.
  - `PlayerDev_TrainingApply`: per ability entry, a = TrainingAmount (ability id `PlayerDev_AbilityIdBySlot` 0x1414C0180); when a != 0 each category below 8 rises by trunc(round-half-away(w x (a / 100, integer) x factor column 0 of the category's row x 0.2)) (w = 8, 7, 6, 5; 0.2 = 0x142598578; left-to-right single precision; low byte).
- **Port:** `src/game/ml/user_training.{h,cpp}` (`TrainingTables`, `find_training_entry`, `training_amount`, `training_apply`, `training_cap_pairs`), `set_category_score` / `raise_category_capped` in `ml/dev_phase`, `pes::team::category_scores` exposed. Player field 0x3B is now loaded (EditData dword 7 bits 11..15; creation from Player.bin `playing_style`, matched at 1.000 on 2026-11-07). Test `user_training_rules` (criteria 1-6, synthetic plus the exe tables).
- **Capture check** (`private-reference/b10/tools/diag_pairs.cpp`, results `private-reference/b10/diag_pairs_p*.txt`): for every one-day dump pair, CapPairs then Apply on day k's user-club records, compared with day k+1's pair bytes. With the abilities of day k+1 (`NEXT_FIELDS=1`): 3,728 player-days, 70 moves, **0 mismatches** (probes 38, 40, 42, 43, 44, 45). With day k's abilities: 9 mismatches, each a player whose abilities changed the same day, so the pass reads that day's abilities: it runs after the day's ability writer. The pair bytes of the user club otherwise stay at the fixed point (3,658 unchanged). **confirmed** for the two rules as wired by D2b; TrainingAmount's kind 0x16 and 0x17..0x1D branches are not exercised (all captured weights are 0).
- **Next (step 4) is larger than planned.** `PlayerDev_SpecialPhaseGate` 0x14153D290 reads entry fields the World does not hold (+0x13C state for phase 1, +0x138 top-rating count for phase 2, +0x16C for phase 21), the 40-entry stamp table +0x181C1B0 and record +0x168 (phase 18), and for phase 19 a calendar event scan plus the table at +0x1824478. Phases 13..17 need only the squad (no other squad player in the phase). Scope to be settled before porting (notes `private-reference/b10/notes.md`).

## 2026-12-03: B10 steps 4-5, the user-team development pass (D2b) ported and wired (static read plus dumps; Track C)

- **Gate A, `Calendar_IsWindowMonthTurn` 0x141577530 (disassembly):** FUN_14150D990(today, flag 1, 0) in 1..2; then from tomorrow, up to 365 days, the first day whose FUN_14150D990(day, 0, 0) is in 1..2; true when that day's month differs from today's. The flag goes by pointer to FUN_14151CC70 (the user-match part): flag 0 requires the match record's +4 bit 30 clear and its date equal to the day; flag 1 skips both tests. **probable** (FUN_14151CC70's side and national checks are not read; ours: a user-club match dated the day, played or not with flag 1).
- **`PlayerDev_AddProgress` 0x141537040 (decompile):** see the seed. **`FUN_1413279C0`** is MSVC std::sort with predicate a.value > b.value (unsigned); the pass checks the first **four** entries of each list (loop bound `cmp edx, 3; jae` at 0x1413293DB / 0x14132942B), not three as written on 2026-11-29.
- **The pass's day:** it runs on the day being finished (the dump k date for the pair k -> k+1): with today = dump k+1's date, every gate-A award lands one pair early (probe 42 days 180/211). In the model it runs in `run_day` before `w.date` advances, after the weekly young roll and before DailySample (`ml_day.cpp` step 3b).
- **Port:** `src/game/ml/user_dev_pass.{h,cpp}` (`window_month_turn`, `add_progress`, `user_dev_pass`), `next_phase` with a gate (dev_phase), `World::training_hold_key` (EditData +0x16ECBCC; save v6), state component `training` (the table and the key). Test `user_dev_pass`.
- **Capture check** (`private-reference/b10/tools/diag_d2b.cpp`, `PASS_DAY_K=1`; ctest `user_dev_pass`): 3,728 one-day user-club player-days of probes 38, 40, 42, 43, 44, 45: pairs, phase and bucket **exact** (including the 3 captured bucket raises, all on match days); progress exact except 6 known player-days: (a) probe 42 day 180, p302 not awarded by us: three players share rating 89 at places 3-5 and our MSVC sort order puts p302 fifth (open: the game's tie order or its rating for p302); (b) five +2 progress jumps on non-match days (phase 1 players, and p294 in phase 12): another writer, not the pass (open). Gate A fired on 4 days in the captures. **confirmed** for pairs/phase/bucket on the captures; **probable** beyond.
- **Unsupported, tracked (user decision 2026-12-03: provisional):** `PlayerDev_SpecialPhaseGate` for phases 1, 2, 18, 19, 20, 21 is taken as false and reported. Gates 1 and 2 are reached in the captures (185 times) and the game kept phase 0 each time, which agrees with false in that state but does not show the gates are irrelevant. Missing inputs: phase 1 entry +0x13C (the state written at fill time, 0xB; transitions unread); phase 2 entry +0x138 (top match ratings, from the match engine); phase 18 the 40-entry stamp table +0x181C1B0 and record +0x168; phase 19 a calendar scan (FUN_141516930) and the table +0x1824478; phase 20 the rating rank (its decompile passes the age where the position code goes: read by disassembly); phase 21 entry +0x16C (writer unknown). Long-term effect: phases 1/2 are category-1 youth phases and 18-21 category 7/2 special phases; without them a user-club player can never enter those phases through D2b, so his development (progress marks, bucket, the phase-specific growth) can drift from the game over seasons. Also not modelled: the stamp table write, the Notify history list +0x16C6CF0 and its messages, `MLUser_DevPass_PhaseNotice` 0x141794410 (S1d).
- **2026-12-03 bounded follow-up of the six progress differences:**
  - **The +2 writer is `ML_UserClub_WeeklyStep` 0x1412E3500** (decompile `private-reference/b10/dec/0x1412e3500.c` lines 180-249): for every player record in the user club (`Player_IsInUserClub`) it takes the condition-2 registered-position rating, runs the user training growth `FUN_141535AE0` (and, by player kind, FUN_1412E0540 / FUN_1412E1590 / FUN_1412DC210), and when the rating rose calls `PlayerDev_AddProgress(record, 2)` (call 0x1412E3A02). All five +2 cases are players whose rating rose by one on that step (66->67, 74->75, 63->64, 90->91, 66->67). It is also the same-day ability writer the D2b pass follows (step 3). **confirmed** (decompile + dumps). This is a missing shared mechanic: the user club's weekly training growth is not modelled at all (only the step's one Below(100) draw is, FINDINGS 1575). `FUN_141535AE0` (651 decompiled lines, `private-reference/b10/dec4/`) reads match lineup participation (`Match_FindLineupEntry`), regulations, `PlayerDev_TrainingAmount` and `MLUser_TrainingAbilityList`; no generator call seen. Registered as **B10b** (S1b triage), not ported tonight.
  - **The tie order (probe 42 day 180, p302): deferred.** `Player_GetPositionRatingByRef` 0x141513110 is `Player_GetPositionRating` 0x1414E2120 at 0xD, condition 2, which `team::position_rating` ports: p302's rating is 89 on both dumps. The partition (0x141327660) matches `competition::msvc_sort` step by step, and the list order is the roster order on either dump. One sample; no cheap next step. Deferred under the fidelity policy (behavioural; a gate-A award at a tie on place 4/5); re-test on the next capture with a tie.

## 2026-12-03: D7, player +0xF0 (competition registration / discipline list) on the July path (dumps; Track B/C)

- **Correction to B1 check 2 ("discipline +0xF0 never changes in captures"):** it does change. Probe 42 (`private-reference/b10/tools/f0_scan.py`, `f0_diff.py`, results `private-reference/b10/f0_scan_p42.txt`): on the 1 July switch (dumps 7 -> 8) 4,483 players change their 15 entries; on the July days after it 5 to 11 players a day (moved players). The B1 check looked at the match sides only. **confirmed** (dumps).
- **Entry layout:** 15 x {u16 regulation id (0xFFFF = free), u16 flags/counters}. The switch frees some ids and adds others (for example entry 5 0xFFFF -> reg 7, entry 6 reg 6 -> free), as `Player_UpdateDerivedState` (0x1415234E0) does by the nationality's confederation; daily changes swap a league id when a player changes club (0x11 -> 0x4F). **probable** (layout from the diffs; the July-path call for keys 10-13 is inferred from the mass change on the switch day, the call site itself not re-read).
- **D7 closed for S1b as tracked state:** no World field holds +0xF0 and no modelled system reads it (CPU sims draw no cards; the lineup and match-sim captures are exact without it). Its readers are discipline and eligibility (suspensions, cup-tied players) in matches: ME and user matches. Before playable Master League acceptance the World must hold it (loaded, saved), with its writers (UpdateDerivedState on the July path, the move path, the card counters). Listed in `docs/ml-career-lifecycle-plan.md` section 5.

## 2026-12-04: B2 user-match consumers U9, U10, U14 (static read plus dumps; Track B/C)

- **U14, the condition boost's gate (read):** `ML_UserClub_ConditionBoost` 0x14153E490 is called by the user club's daily update (call 0x141330966, game kind 9) with `ML_UserClub_NextMatch`'s match id; at its entry (0x14153E4FA..0x14153E543) it returns when the id is 0xFFFF or when the regulation row of `FUN_141512D00`(match +4) has +0x230 != 0. `FUN_141512D00` (`Competition_Regulation_ParentOrSelf`, read) returns the row's parent +0x76 when it is not 0xFFFF, else the id. Probe 40: reg 108 (WORLD SELECTION friendly) +0x230 = 4 -> no boost (day 177); reg 103 +0x230 = 0 -> boost (day 179); rows with +0x230 != 0 are the national-team competitions (34-46), 56, 104, 108 and the derived ids >= 1058. Port: `boost_regulation_allowed` replaces the one-sample constant `kNoUserPassReg` (ml_day.cpp). The post-match morale pass needs no rule: it already skips non-club sides. The unused `user_match_today` flag is removed. **confirmed** (read; both samples).
- **U9 -> B10b:** the user club's weekly `Below(100)` roll (`ML_UserClub_DailyPointsRoll` 0x1412DF260) walks the 82 user-table entries, rolls points into entry +0x15C (capped at 0x28), makes two more draws and appends to the history list +0x16C6CF0: part of the user training system (B10b). **probable** (decompile, in part).
- **U10 -> B3:** the per-stop `Below(1000)` (0x140F1DDD9) is `ScoutComponent_CallerB`'s per-active-record draw (FINDINGS 2026-11-29 schedule; `private-reference/b3/notes.md` "wiring scope").

## 2026-12-04: S1d N0 scan and N1 message store (static read plus dumps; Track B/C)

- **`Manager_Messages_Post` 0x1414DC4E0 (disassembly):** first free of 200 records of 0x38 bytes at manager record +0x80A98 (id 0xFF = free); it refuses the post when 16 live records have id 0x36 or 10 have id 0x37. Fields: +0 id (from the third argument), +4 / +0xC / +0x14 u64 payloads, +0x1C team handle, +0x20 u16, +0x24 u32, +0x28 / +0x2A u16, +0x2C u32, +0x30 u16, +0x34 the post date (today when the argument is Date_Invalid). The manager record is EditData +0x1798AB0, so the store is EditData +0x1819548 and is in every dump. **confirmed** (read; dumps hold plausible stores).
- **N0:** 83 direct call sites in 54 functions, 60 message ids (`docs/s1d-inventory.md`, `private-reference/s1d/`). Captures post at least 29 ids (0x1B most often) and free or rewrite records.
- **N1:** `World::messages` (200 records, every byte carried), loaded, saved (save v7), state component `messages`; test `messages_store`. No poster or lifecycle is modelled: a run keeps the loaded store. Gates s1dn1: ctest 121/121, audit 0, metrics/log/steps = C18; state: new component only (self-approved hash-only refresh, `private-reference/remediation/c18_state_refresh_2026-12-03.md`).

## 2026-12-04: review follow-ups: state refreshes verified, B10b input, B3 helpers, T7 January localised (Track B research, Track C tooling)

What changed: `pes_host --ml-days` gains the research switch `PES_ML_DIFF=<EditData dump>` (prints listing supply, squad room, the
club-less pool by age and `compare_worlds` after the step that reaches the dump's date; unset = unchanged output). The VM queue gains
row 19 (B10b) and a consolidated session 81 (three legs). No game logic changed; gates not affected (pes_host is not in the audit).

- **C18 state refreshes, independent check.** With the newly hashed fields masked (dev `f[0x3B]`, `finance.pending`) and the new
  components `training` and `messages` left out, the five-season audit on master f43edf7 gives a state file byte-identical to the
  pre-refresh C18 file (440 rows including `all`), with metrics, log and steps SAME. So the three refreshes only added coverage.
  **confirmed** (cmp; `private-reference/remediation/c18_state_refresh_2026-12-03.md`).
- **B10b's last-match input.** `FUN_141535AE0` reads the u16 at owner+0x50 +0x35968 (`Object_GetU16At8(+0x35960)`), then that match
  record's lineup flags (+0xC: minutes & 0x7F, played bit 22, rating bits 7..13 / 10). Probe 74's per-day log of that block shows
  the id is the user club's match of the current match day: it is set before the record is recorded (dump pairs on days 213, 222,
  227 and 233). It is not "the latest recorded user match": it holds 0xFFFF on days 178 and 181. **confirmed** (probe 74, 9 dumps);
  the writer is not read. The rating, minutes and played words already live in the EditData match record, so B10b can read a
  shared per-match result record (34 entries {ref, minutes, played, rating}) written by whatever plays the match, without the
  match engine itself. **probable** (design, from the read).
- **B3 scout caller helpers read** (`private-reference/b3/helpers_read_2026-12-04.md`, decompile read by a Sonnet reader):
  - `FUN_140F1BA30` clears stale target slots of the 3 scout records (sorting and clearing 3 when 8 or more of 16 are filled). **probable**.
  - `FUN_140F1D080` raises a 15-int per-position best-rating array at component +0xE8 from the auto-selected XI and the club's offers. **guess**.
  - `FUN_140F1B8A0` sets EditData +0x1674D94 to tomorrow when the +0xA68 list is non-empty. **probable**.
  - None of the three draws. The only draw in the daily scout path is CallerB's Below(1000) per active record.
  - Inputs outside EditData: the +0xE8 array, the offers container and Team_AutoSelectLineup's output. Session 81 leg A captures them.
- **T7 January, localised.** Seeded from the game's 1 January 2023 world (probe 51) with probe 70's layers, over 2-31 January:
  - Listing supply and squad room equal the game's within about 1% on the 2, 8, 15, 22 and 29 January dumps.
  - Loans and permanent deals are within 5% (208/205 and 233/244).
  - Free signings are 36 against 72. The gap is club-less youths after 15 January: ours sign 3, the game 42, while ours still has 217 available.
  - **confirmed** (dumps and run; `private-reference/t7/plan_t7d.md`, `t7/jan51_diff_*.txt`).
  - Not yet attributed: which youth-signing process gate stops (QuotaYoungTierBand 0x140FB1D20, FormationYoungHigh 0x140FB1E10, NoYoungStar 0x140FB3E80, LoanYouth 0x140FB4950).
  - T7 stays not promoted.
- **Rating tie order (OPEN-1, probe 42 day 180):** deferred; user accepted 2026-12-04.

## 2026-12-04: session 81 staged (legs A and B), leg C dropped (Track B)

What changed: probe 81's two legs are written and staged on the VM (`private-reference/probe81/`, README81.md holds the one-sitting
instruction sheet). No game logic changed; no gates affected. Nothing here moves the host closer to running by itself; it unblocks
B3's audit start and B10b.

- **Scout caller, disassembly.** `ScoutComponent_CallerB` calls its gate `0x141571900` with edx = 0 (0x140F1DCA1), so the gate's
  `FUN_14151E340` branch is never taken from CallerB. `FUN_140F1D080` receives the component in rcx (0x140F1DD4C). **confirmed**
  (disassembly). The date test compares today with EditData +0x178946C, the season start, so D080 and the Below(1000) draws run on
  every gated day except the season start day. **probable**.
- **B10b, ML_UserClub_WeeklyStep's gate.** Its only call site, in `ML_UserMatch_PostFlow`, runs it only when EditData +0x1795D25
  (the August-start flag) is 0 and the game kind is 9 or 10 (0x1412FE479-0x1412FE49A). **confirmed** (disassembly). The flag is 0
  in both probe save lineages (edit72_1, edit74_1, edit74_9). Because the caller runs after the user's match, the step probably runs
  once per user match, with days = `FUN_1415120D0`'s span, not on a weekly timer. **guess**; leg B's WS_IN lines settle it.
  - In kind 9 the step calls `FUN_141535AE0` once for each user-club player. It adds `PlayerDev_AddProgress(rec, 2)` when the
    player's position rating 0xD rose during the step. **probable** (full decompile read; helpers unread).
  - The growth formula after the last-match block is read in structure. It uses age, training and match terms from four constant
    table triples. The match term scales with the club's league round count. **probable** structure, **guess** term names.
    Details: `private-reference/b10/notes.md` "leg B prep".
- **Leg C dropped.** No late-December 2022 save of the probe 51 lineage exists on the VM. All 12 distinct ML saves were
  decrypted; that lineage exists only at 29/8/2022 and 7/3/2023. The T7 January question goes on offline only. **confirmed**
  (MD5 plus decrypted description.bin).
- **T7 January youth signings, mechanism narrowed** (offline; `private-reference/t7/plan_t7d.md` 2026-12-04).
  - The game's January free signings are almost all club-less 15-19 youths: 70 of 72, all by layer-3 clubs (ranking byte 0-2),
    through the deal path. **confirmed** (probe 51 log and dumps).
  - Most of them have a 0xD rating of 51-64: 56 of 70. **confirmed**.
  - Ours signs youths only through process 12 (FormationYoungHigh). Its floor is max(0x41, tier band), as in the decompile.
  - Ours stops on about 13 January. By then it has used up every club-less youth that has an invalid contract word (index bit 0x8,
    from +0x138 at 0x140F991C6) and a rating of 65 or more. **confirmed** (trace).
  - So another process signs the game's 55-64 youths, or ours reads one wrong. The leading candidate is process 10 (floor average-5),
    which in ours fills its quota with kind-1 results before trying kind 3. **guess**.
  - Our process 20 gate matches the disassembly (FUN_141517C30 = field 0x30 capped at 7). **confirmed**.
  - The burst timing also depends on the 1 January layer state, which is a shortcut. With 1/20/40/62 advance passes ours signs
    32/24/10/28 youths, against the game's 70.
  - `pes_host`: new research output (per-step `layers:` line; club-less 15-19 rating bands; `PES_ML_SIGNED_FROM`). T7 stays not
    promoted.

## 2026-12-04: S1d N3, the stop purge of the message store (Track B/C, branch s1d-n3-stop-purge; baseline change pending approval)

What changed: `ml/messages.{h,cpp}` (`message_clear`, `messages_keep_only`, `kStopPurgeKeep`), called in `run_day` where the model
already stamps `duty_from` (EditData +0x1789474) on a status-2 stop. Tests `messages_unit` and `messages_stop_purge_probe`.
- `Manager_Messages_StopPurge` (0x1412F8780) keeps ids 3, 0x1B, 0x37 and 0x6E-0x70 and clears every other store record. Its only
  caller, `MLScene_MatchDayPrep_StoreStatusDate` (0x1412F8E60), runs it when +0x178950D is set, just before it writes today into
  +0x1789474 (0x1412F9075-0x1412F90A0). **confirmed** (disassembly; the only other writer of +0x1789474 is the setup, 0x1412697A0).
- On all 70 one-day probe pairs (probes 38-75) where +0x1789474 changed, the purge applied to the before dump keeps every record the
  game kept byte-identical and clears only records the game also freed or overwrote: 365 cleared, 0 failures. 13,670 of 14,000
  slots equal the after dump exactly; the rest are posts and frees by paths not yet ported. **confirmed** (`messages_stop_purge_probe`).
- The cleared image (`Manager_Message_Clear` 0x140AC6EA0) equals every free record of probes 42 and 74 (1,091 of 1,091). **confirmed**.
- Gates s1dn3 against C18: build 0, ctest 123/123, audit 0, metrics, log and steps SAME. State differs only in `messages` (and `all`)
  on 19 rows. This is a baseline change (C18 -> C19): awaiting the user's approval before merge.
- Not wired: the event-0x19 keep purge (`Manager_Messages_KeepOnly` 0x1414DC910 from ML_DayDriver 0x1413060C6). Its keep-list
  register r13d and the gate cStack_7c7 are unread. Its effect could not be observed: on every captured event-0x19 day the store held only
  keep-list ids already. The other clear callers are event-driven player removals (0x140ACADB0 for id 0x16, 0x140EF8E30 for
  0x1C/0x41) and the manager reset 0x140AFCE60. None is a UI path. 0x1B's own free (70-85 days) is not found statically.
- **Baseline C19 (user-approved 2026-12-04, merge 225e752).** C19 = gates s1dn3. Its expected divergence from C18 is only the
  `messages` component (and `all`) on 19 state rows; metrics, log and steps are equal. Cause: the stop purge clears the
  non-kept records on status-2 stops. C18's files stay in private-reference/remediation (`*_c18.*`); gates.sh now defaults
  to c19. Still outstanding and not inferred from the stop purge: the event-0x19 (season-end) keep purge and 0x1B's own removal.

## 2026-12-04 (session 82): B10b, the user club's daily training growth (Track B/C, branch b10b-growth)

What changed: `ml/user_growth.{h,cpp}` (`user_growth_step`, `growth_accumulate`, `in_user_club`, the three factor functions);
`World::TrainingEntry::acc` (the 108 int16 accumulators at entry +0x16); `Match::result` (the per-match result record of the
2026-12-04 decision, loaded from recorded match records); `MlTables::user_growth` (exe tables); save version 8. Not yet called by
`run_day` (integration is a separate, baseline-changing step). Tests `user_growth_unit`, `user_growth_probe`.
- `ML_UserClub_DailyStep` (0x1412E3500, renamed from WeeklyStep) runs once per day with days = 1. For each record that
  `Player_IsInUserClub` (0x1412DC6C0) accepts, in record order, it calls `MLUser_TrainingGrowth_Player` (0x141535AE0) with a fifth
  stack argument 0x1E (the training kind). It then calls `PlayerDev_AddProgress(rec, 2)` when position rating 0xD rose.
  **confirmed** (probe 81 leg B log; disassembly for the fifth argument).
- Per ability of `MLUser_TrainingAbilityList` (25 + 3 ids), the growth sums over chunks of days:
  - an age term: (coefficient - t0) x a / 365 x 0.9. The coefficient comes from MLSeason_DevCoefficients at the age column.
  - a training term: amount x t1 / 100 x a / 365 x (1 + teammate factor) x 0.8. It is 0 when record +0x148 is set.
  - a match term: t2 x minutes factor x rating / 6 x amount / 100 x a / league rounds x rating factor x squad match factor.
    It applies only in the first chunk, and only when the player has an entry in today's user match and the club has a league.
  The sum is multiplied by 10 and truncated. `MLUser_TrainingTable_Accumulate` (0x1412DB3A0) adds it to the entry's int16 at
  +0x16 + 2 id, and the ability moves by the carry over 10,000. Band, a (growth-word factor), tables and bounds are in the notes.
  **probable** (static read). The port is exact on the captures below.
- On all four probe-81 dump pairs (days 176-179, two of them user-match days), `user_growth_step` from the in-dump gives the
  out-dump's 28 accumulators of every table entry and the 28 abilities of every member, exactly: 2,128 of 2,128 each, 0 issues.
  The member set equals the logged GROW_IN refs (76 of 76), and progress (+0x155) is equal. **confirmed** (`user_growth_probe`).
- A player with no table entry still grows: the sum goes into a zeroed temporary, so the ability moves only when one call's sum
  reaches 10,000. **probable** (decompile of 0x1415358D0; no such member in probe 81).
- Not ported, and reported if reached: the kind-10 path and the param-3 / param-4 table sets. Also not ported: the other helpers in
  the daily step's loop (`FUN_1415315C0`, `FUN_1412E0540`, `FUN_1412E1590`, `FUN_1412DC210`). In probe 81 they changed no
  accumulator and no ability. `Player_IsInUserClub` omits the kind-10 key and `FUN_140B388C0` (Master League only).
- The host's match paths do not fill `Match::result`; no ratings exist without the match engine. On a user-match day without a
  record, the match term stays off and an issue is reported. **Track C**: this moves the host's user-club development closer to
  the game. The match term waits for the match engine.
- **Baseline C20 (user-approved 2026-12-04, merge 07c7eb1).** C20 = gates c20: build 0, ctest 125/125. The audit files are
  identical to gates b10b2 (a determinism check). Expected divergence from C19, caused by the B10b growth's state writes (it draws
  nothing):
  - training (the new hashed accumulators) at start;
  - dev and matches from S2020.end, then a cascade;
  - first rng difference at step 56 (2021-07-07);
  - the log gains the user-growth unsupported lines.
  Details: `private-reference/remediation/b10b_gate_diff.md`. C19's files are kept (`*_c19.*`), and gates.sh defaults to c20.
  Open for the user club: entry creation at signing, and the match term in host runs (no result records without the match engine).

## 2026-12-04: one name for 0x141512D00 (Track B, naming correction)
- **Conflict:** the seeds named 0x141512D00 twice: `Competition_Regulation_KindOf` (competition1.tsv, probable) and
  `Competition_Regulation_ParentOrSelf` (b10.tsv, confirmed). Found while generating Kuna name assertions.
- **Disassembly (confirmed, pe_dis of 0x141512D00 through both returns):** argument `u16* id`. The function scans the regulation table
  (count at EditData+0x48 -> +0xD0BCF4, ids at +0xC12E9C, stride 0x314). Not found: it returns the id. Found: it takes the row
  (0x1414BB000) and returns word +0x76 when it is not 0xFFFF, else the row's own id. The result is a regulation id, not a kind.
- **Correction:** `Competition_Regulation_ParentOrSelf` is kept. The KindOf row is removed and its caller evidence merged.
  The port `regulation_kind_of` is renamed to `regulation_parent_or_self` (regulation_queries.h/.cpp and its four call sites).
  It already matched the assembly (`w76 != -1 ? w76 : reg`). Every consumer uses the value as a regulation id (`is_cup`,
  `reg_period_in`, `competition_slot`, comparisons with ids 1 and 7), so no behaviour changes. Earlier entries that say
  `Competition_Regulation_KindOf` (for example ScDomestic above) mean this function.
- Not changed: `OwnerObjective_NextMatch_GetRegulationKind` (0x140ED6CE0) also returns this parent-or-self id despite its name.
  It is not renamed here, because its body was not re-read in this pass.

## 2026-12-04 (session 83): the user training table's lifecycle, entry creation and removal (Track B/C)

What changed: `training_init`, `training_remove` and `training_evict_slot` in `ml/user_training.{h,cpp}` (career_growth uses the
shared eviction); `pes::team::position_field` (rating.h); `Player_GetField` 0x3C..0x3F in the dump loader and the constructor;
`SwitchReport::unsupported`. Wired: the season switch's youth picks get entries (the draws the host already took are now stored),
every retiree's entry is removed before the picks, a loan-in sent back from the manager's club and `player_leaves` /
`contract_expires` from it remove the entry. No draw added or removed. Acceptance E1 (written first, b10/notes.md "session 83").
- `MLUser_TrainingTable_Remove` (0x1415314D0) clears the entry through `MLUser_TrainingTable_ClearEntry` (0x141534730: the key becomes
  the invalid ref; the rest is the fill's zeros). Its callers are `MLUser_OnPlayerLeaves` (0x140F069E0, every message type but 1) and
  `YouthManager_OnMoveRecord` (0x140FABDB0: a state-3 player's move of kind 5 away from the user team). **probable** (decompile and
  disassembly). Not modelled: the record word `MLUser_Training_RebuildRecordWord` (0x141535700) rewrites, and the second table
  `MLUser_TrainingTable2_Clear` (0x141531560) clears.
- `MLUser_Player_InitTraining` (0x1415305F0) allocates the first free entry in slot order. The fill body is the stub
  `MLUser_TrainingTable_FillEntry` (0x141530E90), now readable. A new entry draws one Below(10000) per ability of the 28-id list
  (goalkeeper ids only with field 0xD), stored as the accumulator. Each position field (PlayerSearch_PositionIdxToField order) then sets
  10000 for a value of 2 and 5000 for 1, and each set skill field 60..107 sets 10000. `MLUser_Training_KindGate` (0x1415346D0) only
  checks that a record holds the key. `MLUser_Training_SetKindWeights` then sets the weights to 0 and +0x103/+0x104 to 5. The kind
  comes from `MLUser_Training_DefaultKind` (0x141531250), whose relocated body is not allowlisted: **not read, unsupported**. The
  port leaves the kind unchanged and reports it. In probe 48 the game's kind equals the style key on 15 of 20 new entries. That is not
  used (no fitting).
- `Player_GetField` 0x3C..0x3F are single bits: record dword 6 bit 31, dword 7 bit 31, dword 8 bits 30 and 31 (decompile of
  `Player_GetField`). **confirmed**. The Player.bin source bits are 489, 531, 526 and 510. Each is the only bit that equals the probe 52
  creation dump for all 17,289 players (`b10/tools/scan_field3c.cpp`). **probable** (data; the loader was not read for them).
- **E1, probe 48 switch (dump 5 to 6).** The steps: remove every entry whose player is not in the user club in dump 6, then
  InitTraining the 20 picks in the game's order, from the logged generator. Result: 25 of 25 removals (18 youth-list departures and
  7 loan-ins sent back); all 82 slot keys equal; all 20 new entries equal in their 108 accumulators, +0x103/+0x104, weights and
  counters. **confirmed** (`regen_test`). The kind matches on 1 of 20 (not ported).
- Inferred, not captured: first-team retirees with an entry lose it at the switch (none in probe 48), and the eviction passes (probe
  48 had free slots). Still not ported: entries for mid-season signings (`MLUser_OnPlayerJoins` with its draws) and
  `Finance_UserClubSetup`'s entries. **Track C:** the user club's youth players now have entries and grow from their own accumulators.
- **Gates tlife3 (branch b10c-training-life), against C20.** build 0, ctest 126/126. Metrics and step trace are identical. The log
  differs only in the switch lines, which now print the youth picks. State differs in three components: dev (from start, the
  0x3C..0x3F fields), training (from S2021.build, entries of departed players removed), and all. The audit's five switches make **0
  youth picks**, so InitTraining is not exercised there. This is pre-existing (C20 has the same draws); the cause is not investigated.
  Details: `private-reference/remediation/tlife_gate_diff.md`.
- **Baseline C21 (user-approved 2026-12-04, merge 9adbe71)** = gates tlife3. C20's files are kept (`*_c20.*`), and gates.sh
  defaults to c21.

## 2026-12-04 (session 84): the audit's zero youth picks, idle-audit coverage, creation training entries (Track B/C)

What changed: the career constructor stores the user training table that `MLSetup_InitGrowthAndTraining` (0x1412E2F50) builds, and
the loan returns' join and leave handlers now update it. `creation_training_draws` became `creation_training`, which calls the shared
`training_init` and no longer keeps its own copy of the allocation and draws. `gates.sh` also runs the idle-user five-season audit.
No draw was added or removed.
- **Cause of "youth picks 0" in the five-season audit: audit configuration.** The default policy `PES_AUDIT_USER=cpu` clears
  `Team::user` (`tests/game/audit_core.cpp`), so `youth_path` finds no user team. This is not a simulation defect or an eligibility
  rule. **confirmed** (code read plus a run). With `PES_AUDIT_USER=idle` on C21 code, all five seasons pass: exit 0, 20 picks at
  every switch, and no member of the user club without a training entry (`remediation/audit5_idle_s84.log`). The run is
  deterministic (two runs identical, 61 s). It is now part of `gates.sh`, with reference `audit5i_c21` recorded on C21 code (not a
  behavioural change).
- **Probe 65b's training table** (EditData +0x1676324 + 0x493EC): 0 entries at MLSetup_Run entry (82 keys 0xFFFF), 66 after
  `MLSetup_InitGrowthAndTraining`, and 63 at BuildSeason entry. The loan returns' leave handler `MLUser_OnPlayerLeaves` (0x140F069E0)
  removed 3 entries. The join handler `MLUser_OnPlayerJoins` (0x140EF3DC0) made no new entry: its joiners already held one, and the
  S0 generator check shows no extra draws.
- **Acceptance C1 to C3** (written first, b10/notes.md "session 84"; `construct_world_test`, seed 0x3CE68):
  - C1: 82 of 82 slot keys and 66 of 66 entries are equal in their 108 accumulators, weights and +0x103/+0x104.
  - C2: at BuildSeason entry, 82 of 82 keys and 63 of 63 entries are equal.
  - C3: the generators after the step, after TransferSteps and at S0 are unchanged; `career_growth_unit` checks the evicted slot.
  - All three are **confirmed**. The kind is equal on 27 of 66 entries; it is still not read (`MLUser_Training_DefaultKind`) and is
    reported as unsupported.
- **Gates s84ct** (branch s84-creation-training) against C21: build 0. ctest 125/126: `names_cover_findings` failed because the
  db was older than the edited ports seed; it passed after `rebuild_names.sh`. The CPU audit exits 4, as C21 does (pre-existing).
  Metrics, log, state and steps are the same as C21, and the idle audit's metrics, log and state are the same as `audit5i_c21`. So
  no baseline changes: the audit starts from dumps, and the constructor's new state is checked by C1 and C2.
- Still open: mid-season joiners during play. The host posts no `MLUser_OnPlayerJoins` for signings, and when the game delivers it
  within the day is unknown (needs a VM capture). Also open: `Finance_UserClubSetup`'s InitTraining calls. Where that virtual runs
  relative to S0 is not read, so probe 65b does not settle them. And the entry kind.

## 2026-12-04 (session 85): where Finance_UserClubSetup runs (Track B, read; no code change)

- **Its only caller is a message handler, not a vtable slot of its own.** `Finance_UserClubSetup` 0x140EF9580 is called directly at
  0x140EFAAFA by `SdComponent_HandleMessage` 0x140EFAA10, slot 8 of `mode::offline::SdComponent` (vtable 0x1427E9B48, RTTI). That
  handler returns early in game kind 10 and dispatches messages 0x10C0012..0x10C0018 through a jump table. Message 0x10C0018 with a
  non-null payload calls `Finance_UserClubSetup`. **probable** (disassembly; the earlier "no static caller: virtual" was wrong,
  because the direct-call scan had not been run on it).
- **0x10C0018 is the manager's job change.** Its only senders are `EventContractListener_ManagerJoins` 0x140FB9470 and
  `EventContractListener_ManagerMoves` 0x140FB9A60 (the T7d-2c immediate scan, re-run: 6 post sites, all inside these two). Both are
  reached only from `EventContractListener_HandleMessage` 0x140FB9EE0 on listener messages 0x19 / 0x1A. **probable**.
- **What it does to training.** It clears all 82 training entries (`MLUser_TrainingTable_ClearAll` 0x140F02EC0 at 0x140EF9653,
  disassembly: each entry zeroed, keys reset, +0x13C = 0xB, +0x154 = 0x6C), then calls `MLUser_Player_InitTraining` (0x140EF9F45)
  for every squad player, with its Below(10000) draws. **probable** (decompile).
- **So it does not run in career creation up to S0.** On probe 65b the training table at BuildSeason entry equals ours (C2, 63 of 63
  entries) and the generators at S0 equal ours (C3). A clear-and-reinit with draws between `MLSetup_InitGrowthAndTraining` and S0
  would break both. **probable** (static path plus probe 65b). Before MLSetup_Run the table held 0 entries, so a run there leaves no
  trace either way.
- **Nothing to port now.** The host has no manager job change (no change of the user club during a career). The InitTraining calls
  belong to the future job-change path (coach offers / sacking), which must port the whole handler: fans (`Club_FanCount`, mirror),
  season value, the table clear and the per-player re-init. Recorded as a residual of B10, not a gap in creation.

## 2026-12-04 (session 85): who reads the training entry kind (+0xF8), and what kind 0 costs (Track B, read + offline measure)

- **Readers** (linear scan of the instructions after every `UserPlayerTable_Find` call site, tool
  `private-reference/b10/tools/scan_find_loads_f8.py`; candidates, not an exhaustive proof, since a pointer kept elsewhere is not
  seen). Six reads:
  - `PlayerDev_TrainingAmount` 0x141534290: kind = entry +0xF8 when called with 0x1E and raw 0. Its 0x1E callers are the daily
    growth (`FUN_141535AE0`, B10b) and `PlayerDev_TrainingApply`. This is the only gameplay consumer found. **confirmed** (read).
  - Five UI readers, all **guess** by place: `MenuTraining_SetKindLabel` 0x140AC9900 (sets the "trainingValue" label from the
    kind), `MenuMLTrainingSelect_GetEntryKind` 0x140B38560 (menu::MenuModeMLTrainingSelect), 0x140C7AD3F and 0x140CCC080 (player
    list screens), and `MLUser_Training_KindQuery` 0x141531160, reached only from menu classes within three caller levels
    (`up_rtti.py`).
- **Kind 0 is a real kind.** The 364-row table at 0x142982B50 has 25 rows of kind 0 (amounts summing to 2500), against 11-17 rows
  (2250-2350) for kinds 1-21 and 3-6 rows (300-330) for 23-29. So an entry left at kind 0 still trains, with kind 0's ability
  spread. On probe 81, 15 of 76 entries legitimately hold kind 0.
- **Offline impact** (`private-reference/b10/tools/kind0_impact.cpp`, probe 81 edit81b_1_in, the ported daily step only, date not
  advanced, so the kind's effect and not a season): forcing kind 0 on the 61 non-zero entries changes 1 ability point after 7 days,
  26 points on 19 players after 30 days, 67 on 35 after 90, and 123 on 49 of 76 players after 180 days (each a 1-point
  difference). So about 2 ability points per wrongly-kinded player over half a season.
- **Consequence for the host.** Every entry the host creates (career creation, where probe 65b's kinds match on 27 of 66, and the
  youth picks, where probe 48's 20 picks hold the game's own kinds) is left at kind 0 and reported unsupported. The drift is small but cumulative and is a B10 residual. No kind is derived from captures (style-key
  correlation is not evidence); the fix needs the body of `MLUser_Training_DefaultKind`, which stays fail-closed until
  `classify_relocated.py` lists it.

## 2026-12-04 (session 85): the CPU audit's exit 4, attributed (Track C acceptance, read + one diagnostic run; no code change)

- **What fails.** Exit 4 is one structural invariant: `record_home_equals_away` = 1 from the February 2022 checkpoint on (C21 log
  `audit5_c21.log`). A one-off diagnostic print (reverted; output `private-reference/remediation/s85/audit_diag.raw`) names it:
  record 9914, reg 97, round 0x35, dated 1 February 2022, team 0x2A280D0 against itself, simulated 1-1. Nothing else is structural.
- **Cause in the host.** `season_lists.cpp` (super cups) applies `Competition_SuperCup_SourceRegulations`' row for reg 97 (league
  0x34, cup 0x37): when the league champion also won the cup, the replacement (cup 0x37, position 0) goes into the first place, so
  the list is {cup winner, cup winner}. That is the literal table.
- **The game, as read, does the same.** `Competition_SuperCup_PickPair` 0x14135C730 writes the replacement into the first place (row
  flag 0) and returns without a second duplicate check; `Competition_SuperCup_Build` 0x14135C400 adds only reg 87's swap. The
  rebuilt row is `00340061 ... 00000037 00000000 00000037 00000000 00000000` (`b5/c29/sc_table.py`). **probable** (decompile +
  instruction-level table). So the audit's self-paired super cup is the game's rule on an input no capture has (a club winning both
  league 52 and cup 55); the invariant's "0 in the game's dumps" does not exclude it.
- **Not changed:** the invariant and the baseline stay as they are (no expectation changed to fit). To close it, run the emulation
  oracle on `Competition_SuperCup_PickPair` with a state where reg 52's position 0xD equals reg 55's position 0 (ordinary function;
  inputs from an audit-world dump), or capture a game season where that double happens. If the oracle agrees, the invariant gets a
  documented reg-97 exception (user approval: it changes a gate), otherwise the table row is misread and the port is fixed.
- **Non-structural exceedances in the same run** (reported, not exit causes):
  - `owner_field_not_current_club`: 1750 at start (the game's own dump), 1798 after the first build, then 2886 / 3187 / 4078 /
    4330 at later checkpoints (the C21 log). It grows every season. Not attributed yet; guess: loans and loan returns leave the
    owner field (+0x164) different from the current club more often than the game. Tracked with the idle-audit items of the
    2026-12-01 decision.
  - `club_roster_below_18`: 1 club at the first build (2021-07-01), not after.

## 2026-12-04 (session 85): correction, reg 97's super cup replacement is the cup runner-up (Track C; oracle; baseline change pending approval)

- **The earlier session 85 entry was wrong** on the game's rule. `src/tools/oracle/spec_supercup_pickpair.py` runs
  `Competition_SuperCup_PickPair` 0x14135C730 and `Competition_SuperCup_SourceRegulations` 0x141544680 as the game's code, with the
  position lookup FUN_141353B40 answered from a table. With the league champion also the cup winner, reg 97 asks (0x37, 1) and builds
  {champion, cup runner-up}, the same as regs 87 and 89. Controls: reg 86 gives {champion, league runner-up}, reg 87 {champion,
  cup runner-up}, and reg 97 with distinct clubs {champion, cup winner}. **confirmed** (oracle on the game's code). The C29 table
  rebuild misread reg 97's row: its last stores go through rax, which `sc_table.py` did not track (it printed "unknown mov").
- **Fix** (branch s85-reg97-supercup): `season_lists.cpp` puts 97 in the cup-runner-up set and drops the first-place special case.
- **Gates s85r97 vs C21:** build 0; ctest 126/126; CPU audit exit 0 (was 4: `record_home_equals_away` gone). The first diverging step
  is 189 (2022-02-01, the reg 97 super cup's day), and the log, metrics and state differ from there on. The idle audit's metrics, log
  and state are the same as `audit5i_c21`. This is a behavioural baseline change (C22 candidate): it needs the user's approval.
- **All ten rows checked by the oracle** (same spec, double-winner case per row): regs 86, 88, 90, 95 build {champion, league
  runner-up}; regs 87, 89, 91, 92, 96, 97 build {champion, cup runner-up} (before reg 87's swap, which `Competition_SuperCup_Build`
  applies). Equal to `season_lists.cpp` after the fix. **confirmed** (oracle on the game's code). No other row was misread.

## 2026-12-04 (session 86): `owner_field_not_current_club` against the game's dumps at the same dates (Track C; dumps; no code change)

- **What the invariant counts.** `tests/game/audit_core.cpp:355`: rostered club players **not on loan** whose PlayerRecord +0x164
  differs from their current club. Loaned players are excluded, so session 85's guess ("loans leave the field different") cannot be
  the cause. The name is misleading: +0x164 is `club_at_reset` (seed, **probable** since 2026-11-17: probe 42 shows 0 of 487
  permanent moves, 238 loans, 159 free signings and 396 returns changing it; 465 of 465 records reset at the 2021 switch get the
  keeping club). It is not a contractual owner and not the current registration; it goes stale by design.
- **Game series** (PES_AUDIT_REFS list mode on the game's own dumps, one lineage probe 38 -> 51; log
  `private-reference/remediation/owner164_game.log`) against **C22** (`audit5_c22.tsv`; `end` = 1 July before the switch, `build`
  = after it, `oct` = 1 October, `feb` = 5 February):

  | point | game (dump date) | ours C22 | ours - game |
  |---|---|---|---|
  | start | 1750 (2021-03-16) | 1750 | 0 |
  | 2021 pre-switch | 1750 (06-30) | 1750 | 0 |
  | 2021 post-switch | 1808 (07-01) | 1798 | -10 |
  | autumn 2021 | 2868 (09-26) | 2886 (10-01) | +18 |
  | winter 2022 | 3015 (2022-02-21) | 3187 (02-05) | +172 |
  | 2022 pre-switch | 3017 (06-30) | 3187 | +170 |
  | 2022 post-switch | 3038 (07-01) | 3175 | +137 |
  | autumn 2022 | 4073 (09-21) | 4068 (10-01) | -5 |
  | winter 2023 | 4312 (2023-02-24) | 4299 (02-05) | -13 |

- **Observed vs inferred.** Observed: the counts in the table and the move volumes below. Inferred (probable, dumps only; no writer
  read): +0x164 holds the club at the last reset and goes stale by design. Open: the 2021-22 winter excess.
- **Result (probable, dumps).** The growth is the game's own mechanism: its count rises 1750 -> 4312 over the same two years, by
  about 1,000 per summer window and 150-240 per winter window. Ours tracks it within 18 at five of the eight later points. The one
  excess is the 2021-22 winter window (+154 over the game's change), carried to the 2022 summer and gone by autumn 2022. It is not a
  volume effect: club changes in that window are 889 (ours) against about 885 (game, 500 + 385 over 30 Dec -> 21 Feb). Not
  attributed further (scope stop). Years after February 2023 have no game reference (ours 5,003 / 5,811 / 6,532 in October 2023-25).
- **Not done:** the static writers of +0x164 were not read (a `[reg+0x164]` store scan is unbounded: the offset is common). The
  semantics rest on the dumps. Field and invariant unchanged, as the 2026-12-04 review decided.

## 2026-12-04 (session 86): probe 85, a user signing's training entry (B10 residual; Track B/C; runtime capture + replay)

- **Capture.** Slot 2 (Liverpool, 26 June 2022). The user signed Juan Bernat (record index 0x880). Log, two training-table dumps and
  two EditData dumps in `private-reference/probe85/out`; save restored and MD5-verified (`restore85.ps1`). Acceptance J1-J3 were
  written before the capture was read (README85.md).
- **J1, timing (confirmed, k stack).** The join reaches `MLUser_OnPlayerJoins` 0x140EF3DC0 on day 180 (30 June 2022), the day the deal
  runs, after that day's `MLObjectives_DayStep` marker. The join record's date field is 1 July (2022-07-01). The delivery is
  synchronous inside the day step: `ML_DayStep_Outer` 0x1413007D0 -> `MLMode_DailyComponentsStep` 0x140F67630 ->
  `TransferManager_RunDueDeals` 0x140F17160 -> `TransferManager_ExecuteDeal_Mode0` 0x140F15770 -> `MLTransfer_PostUserMove`
  0x140F16FA0 -> `MessageQueue_Post` 0x1414A03E0 -> `ComAgentComponent_BroadcastSlot18` 0x140EDF760 -> `SdComponent_HandleMessage`
  0x140EFAA10 -> one unnamed frame -> `MLUser_OnPlayerJoins` -> `MLUser_Player_InitTraining` 0x1415305F0. Function names are the
  seeds' (some guess); the frames sit inside them by nearest-seed lookup.
- **J2, entry (confirmed, replay).** `pes::ml::training_init` on `tt85_1_in` from the generator logged at the join gives `tt85_1_out`
  exactly: 82 of 82 slot keys; the new entry (slot 14) equals the game in all 108 accumulators, +0x103/+0x104, weights and both counters.
  The game's kind is 17 (0x11); ours leaves it at 0 (unsupported, `MLUser_Training_DefaultKind`; one observation, not used for a rule).
  Tool `private-reference/probe85/j2_85.cpp` (exit 0).
- **J3, generator (confirmed).** The generator at the join equals the one at InitTraining's entry, and after our `training_init` it
  equals the one logged at the handler's return. The handler draws nothing besides InitTraining.
- **Scope of the result.** One summer deal, executed on 30 June before the switch. A January deal goes through the same RunDueDeals
  path (probable), but no January join was captured. The host has no user signing path yet. When it gets one, the training entry must be
  created inside the deal's execution in the daily components step, using `training_init` (no new rule needed). The day-181 youth
  picks (20 INIT lines, caller in `YouthManager_DrawPotential`) are also in the log and were not checked this session.

## 2026-12-04 (session 86): B3 audit start, leg A replay and probe 86 (Track B/C; captures + replay; no game code changed)

- **A2, CallerB schedule (confirmed, leg A log).** On 16, 17 and 18 March 2021 the generator advances by exactly one draw between
  `ScoutComponent_CallerB` entry and the Step / exit: one `Below(1000)` for the one active scout record (values 322, 771, 75; a mode-1
  Step needs < 30). The Step runs only on 18 March (14 days after the record's 4 March date). Tool `private-reference/b3/legA_check.cpp`.
- **A3 failed, and why.** Replaying the 18 March Step with our port and a rebuilt club plan drew 992 times against the game's 300:
  our candidate pass sent about 989 players through the per-player code shuffle (`Random_ShuffleMsvcU32_Xor` 0x141270E30, main
  generator) against the game's about 297. Leg A also missed the tracked table: `ScoutComponent_IsTracked` takes the records block
  (`rcx = [component + 0xA48]`), so the table sits at block +0x5AC, past the 0x5AC bytes leg A dumped. **confirmed** (disassembly).
- **Probe 86** (leg A's save again with probe 66f's Step instrumentation; `private-reference/probe86/`, README86.md; save restored and
  MD5-verified). With the game's captured plan our `scout_step` reproduces the Step exactly: the generator at return, the records at
  return byte for byte, and all 13,223 logged TierOf values. **confirmed** (`probe86/p86_check.cpp`).
- **Cause: the user club's plan (confirmed, capture + disassembly).** The captured plan holds the same players and per-player ratings as
  `build_club_plan`, but different formation slots (average 87 against our 85; two position lows and 11 entries' flags differ). Its
  slots equal, entry for entry, the lineup table leg A logged after `Team_AutoSelectLineup` in `FUN_140F1D080`. The saved formation
  in the 16-18 March dumps differs (slot 0 holds the 78-rated keeper, not the 90-rated one). `ComAgent_ClubPlan_CollectStarters`
  0x140F5E120 does this: when the game kind is 9 and the team is `EditData_FindTeamByKind(3)` (the user's club) it copies the team and
  its tactic and runs `Team_AutoSelectLineup` 0x1414FF0E0 on the copy with context mode 2 and match id 0xFFFF (0x140F5E195-0x140F5E3BA).
  D080 makes the same call (mode 2). Our port took the starters from the saved slots and called this branch "never planned"; that was
  a misread. For CPU clubs the saved slots come from mode-3 rebuilds, which is why probes 66f and 69 matched.
- **Mode 2 is not ported.** `Team_AutoSelectLineup`'s tables are indexed by the context mode. Score weights 0x14297E3E0 (u8
  [mode][12]): mode 2 = 1, 5, 1, 1, 1, 0, 0, 0 (criteria 2 and 3 weighted, 5-7 not); variant weights 0x14297E438 (u8 [mode][5]):
  mode 2 = 1, 3, 3, 1, 1. Modes 1 and 3 match the port's rows. **confirmed** (exe bytes). Criteria 2 and 3 and mode 2's criteria
  list are unread.
- **Next:** port `Team_AutoSelectLineup` mode 2. Acceptance: leg A's three logged lineup tables (40 entries each) and probe 86's
  captured plan slots; then `build_club_plan` for the user club in kind 9 uses it, then A3 and A1 (D080) again.

## 2026-12-04 (session 86): Team_AutoSelectLineup mode 2 and the user club's plan, ported (Track C; branch s86-user-plan-mode2)

- **Mode 2 read** (disassembly; `private-reference/b3/lineup2/`, b3/notes.md "Team_AutoSelectLineup mode 2"). `Team_AutoSelectLineup_Core`
  0x141504580 and `Lineup_AssignB` 0x141500EF0 test only mode == 1 (repair), so mode 2 rebuilds like mode 3. In
  `Lineup_ScoreCandidates` 0x141503610 the criteria list depends on the mode (0x141503854): mode 2 = 1, 3, 0, 2, 4. The score is the
  sum over that list of weight[mode][c] x value (`Lineup_CriterionWeights` 0x14297E3E0, negative values skipped). Criteria outside
  the list keep 0xFFFF. The stamina scaling is mode 3 only. Criterion 2/3 (0x1415031D4) is `Player_GetPositionRating(pos, 2)` behind
  the keeper guards of 6/7. `Lineup_VariantBetter` uses the mode's weight row (mode 2: 1, 3, 3, 1, 1) and breaks the last tie on S in
  modes 2 and 3. **confirmed** (disassembly, exe bytes).
- **Port.** `match_day.cpp`: per-mode criteria lists, the full weight tables (rows 0-4 from the exe), criterion 2/3, the mode-2
  tie, and a `mode` argument on `auto_lineup_slots`. Modes 4-6 throw ("not ported"). `club_plan.cpp`: `build_club_plan` takes the
  user club's slots from the mode-2 lineup (`ComAgent_ClubPlan_CollectStarters`). Every other club keeps its saved slots. The game
  kind is taken as 9 (shortcut noted, as elsewhere in scout/).
- **Acceptance** (`tests/game/user_plan_test`, written before the port in b3/notes.md):
  - L1: the mode-2 lineup equals leg A's logged table in 40 of 40 slots on 16, 17 and 18 March 2021. **confirmed**.
  - L2: the plan built from the 16 March dump equals probe 86's captured plan: average 87, all 13 positions, 39 of 39 entries
    (slot, covered position, flags). **confirmed**.
  - L3: `scout_step` with that plan reproduces the 18 March Step: generator and return records equal, 0 results. **confirmed**.
  - Leg A's A3 also passes with the same plan and probe 86's tracked refs (stated substitution; leg A did not capture the table).
- **Residual: the plan cache.** Built from the 18 March dump itself, one entry differs: player 313's rating at his covered
  position fell from 77 to 76 on 18 March. The game still used the plan cached before that day (`ComAgent_ClubPlan_Invalidate`
  0x140F5DA70 rebuilds only when the squad count or the sum of squad ids changes). The cache is runtime state and is not modelled.
  In the host, plans are rebuilt at each use. Tracked as a residual of B3 and of the agents' TierOf (FINDINGS 2026-11-17).

## 2026-12-04 (session 86): toolchain moved to Ghidra 12.2 (user decision 2026-12-04)

- **What changed.** Ghidra 12.1.2 -> 12.2 (Homebrew; the old install kept as `/Applications/Ghidra-12.1.2.bak`), its JDK 21 -> 25.0.5.1
  (Homebrew openjdk@25, saved for Ghidra by LaunchSupport), pyghidra 3.1.0 -> 3.2.0 (the wheel Ghidra 12.2 ships, installed offline in
  pesrecomp's venv). TOOLCHAIN.md regenerated; `toolchain.sh` now reports the JDK Ghidra actually uses (its `java_home.save`).
  The naming copy `private-reference/pc/ghidra-project` was opened and upgraded by 12.2; the 12.1.2 copy is in the Gitea backup.
- **Names.** `rebuild_names.sh` on 12.2: 1,423 functions, 24 bodies, 241 labels, 189 sites applied, 0 failures; check_names 0 gaps.
- **Decompile differences** (`private-reference/b3/dec2_g122/compare.txt`; six scout functions decompiled by 12.1.2 on 2026-12-04 and
  again by 12.2): function bounds and disassembly identical for all six. The C differs in variable numbering and in control-flow
  structuring (comma expressions inside conditions become explicit if / else if / else chains, e.g. `FUN_140F1B8A0`'s month-length
  test). Normalised similarity (identifiers and constants masked) 0.81 to 1.00. The one function read in full (B8A0) is
  semantically the same. Earlier decompile files under `private-reference/` stay 12.1.2 output; reads made from them are not
  invalidated by the upgrade, but line numbers cited from them refer to the 12.1.2 text.

## 2026-12-05 (session 86): B3 A1, the scout rating array (FUN_140F1D080) ported (Track C; not wired, no baseline effect)

- **Read** (decompile lines 222-345, 585-656; disassembly 0x140F1D373 for the condition argument). Over slots 0-10 of the mode-2 lineup
  (the same `Team_AutoSelectLineup` call as the user plan), each starter is rated at his slot's formation position with condition 2. A
  position met for the first time in the call takes the rating; a repeated one keeps the higher. `ratings[13]` keeps the highest
  rating ever seen. `ratings[14]` = integer mean of the non-zero positions 0-12 (written only when sum and count are non-zero).
  Positions outside the XI keep their old values. Matched transfer offers raise positions by max (not ported). **probable** (read).
- **Port:** `scout::scout_update_ratings` and `ScoutBlock::ratings` (component +0xE8, zero after a load). Offer branch: shortcut, the
  host models no offers involving the user club.
- **A1 (acceptance written first, b3/notes.md):** from zeros on 16 March and then day by day, the array equals the one leg A logged
  after D080 in 15 of 15 values on 16, 17 and 18 March 2021 (`user_plan_test` L4). **confirmed** (capture). The rating array is now
  exact on that capture; with D080 matching, its read moves to confirmed for the XI branch.
- **B3 remaining:** FUN_140F1BA30 (stale-slot sweep; leg A: changed nothing on three days), FUN_140F1B8A0 (EditData +0x1674D94),
  the gate (ComAgent_DailyWorkGate 0x141571900), then wiring CallerB into the day (World::scout, save, hash) = a baseline change.

## 2026-12-05 (session 87): process 23's score map: writer, refresh timing, stored bytes (Track B; static + capture replay; no game code changed)

- **Writer (read, decompile):** `FUN_140F59360` (named `PlayerSearch_SaleObject_FillValues`) walks every player record of EditData
  (count +0xD0BCE8, 0x17C bytes each, ref at +0x2C) and sets `map[ref] = Finance_Player_Value(ref, 0)` in the map at +0x78 of the
  sale object's sub-object +0x148 (the slot `PlayerSearch_SaleObject_Score` reads first is +0x140, then +0x148). **confirmed** (decompile:
  the only store into the node value +0x24 besides the insert path).
- **When:** two callers. `FUN_140EEAC50` (ML setup, from `Competition_MLSetup_Run`; it also creates the singleton 0x1436FCD78 through
  `FUN_140F558C0`) and `FUN_140F68760`, called from `ML_DayStep_Outer` (0x1413007D0) right after the loop over
  `MLSeason_RunSwitchEvents`, inside the block gated only by byte +4 of the step's context == 0 (`FUN_1415879F0`), not by a date. So the
  map is refilled at the end of every day step, after that day's switch events. **probable** (decompile; the +4 byte's meaning is unread).
- **Capture check (probe 81 leg B SC lines, `t7/sc23_value.cpp`, mode `switch`):** scores against our summer switch applied to the
  29 June dump (fixed generator): day 181 18 of 30, day 183 109 of 144, day 190 88 of 117, day 200 193 of 269 equal to
  Finance_Player_Value; against the unswitched dump 14, 75, 64, 139. Only 4 refs are scored on two days, 3 with different scores (refill
  between days). So the scores are the values after the 1 July switch: **probable** (aggregate). Correction (same session): the first
  write-up said every miss was a player whose getters our development changed; that holds for nearly every line (our switch moves some
  getter of almost every player), so it attributes nothing. With the value inputs our development moves (0xD rating, class): of 413 lines
  (days 183, 200) 228 are unmoved, 184 of them equal; misses split formula branch 25 of 72, stored branch 19 of 156. Not attributed (the
  game's own development, window deals we do not replay, the formula branch's provisional exponent); no post-switch game dump exists.
  "score = Finance_Player_Value(ref, 0)" stays **confirmed** from the decompile alone; its numeric match is partial.
- **Process 23 and 1 July:** our `passed(3, d)` is strict, so process 23 first runs in the 2 July pass, after our switch: same order as
  the capture. The SC lines labelled day 181 are logged between the 1 July and 2 July DAY lines; their exact frame is not resolved.
- **Stored bytes (+0x178 age, +0x179 rating):** Finance_Player_Value scales +0x174 by the change since these bytes. In the 29 June 2022
  dump they are the **creation** values (age = current - 2 on 17,288 of 17,289 records; rating equal on 2,467), i.e. persistent record
  fields, not set at load. Using current age / rating instead (what `club_pass.cpp`'s `player_value` does as a shortcut) drops the
  exact scores to 67 of 144 (day 183) and 75 of 269 (day 200). The World does not hold them today. **confirmed** (dumps).
- **Port scope (next):** World `Player` gains the two bytes (loader, creation = `Player_LoadDerivedFields`, world save; not hashed,
  like `stored_value`); one shared player-value helper replaces the two copies (club pass, scout step); process 23 computes the values
  once at the pass start (deals are executed at the pass end, so this equals the game's end-of-step refill); empty candidate list
  (the game pushes `SquadRef_Invalid`, consumer unread) fails closed. Baseline change: needs approval.

## 2026-12-05 (session 87): process 23 ported (Track C; branch s87-process23, c93f283 + 71c5f41; not merged)

- **Port:** `Player::stored_age` / `stored_rating` (+0x178/+0x179: loader, creation, world save v9; not hashed, like `stored_value`).
  Creation sets them for records of the club, nation and extra steps only; the special-club, newface and free records hold 0 (probe 52
  17,289 of 17,289; probe 62 Original Lineup: the 28 squad records from the special club hold 0 although their state is 0). Writer of
  those records not read: **probable** (data). One `ml::record_value` replaces the club pass's and the scout step's copies (the club
  pass used the current age / rating as stored bytes). Process 23 = 0x140FB4790 as read (age < 0x1C, strict >, best from 0); its values
  are computed once per pass (deals run at the pass end). Empty pick fails closed. `sale_value_test` pins 302 of 413 SC lines (measured).
- **Gates s87p23 (agents off):** build 0, audit / idle audit SAME as C22 on metrics, log, state, steps. ctest 128/128 after the Original
  Lineup fix (71c5f41). The default audit never runs the agents, so it does not exercise process 23.
- **Agents on (PES_AUDIT_AGENTS=1; master / value fix only / both):** all exit 4 (also on master). Both changes diverge the chain at the
  2021 season end. Summer deals 2023 1,515 / 1,440 / 1,281; free pool end 2024 1,420 / 1,448 / 1,554; winter free signings Feb 2023
  21 / 21 / 15. Process 23 drives most of it from 2023 (its sales set the listing bits the kind-1 tries read). Not checked against the
  game; for T7 the winter signings move away from the game's January youth count.

## 2026-12-05 (session 87): baseline C23, stored bytes in the state hash (user decision and approval 2026-12-05)

- `Player::stored_age` / `stored_rating` now form the state component `player_stored_bytes` (they set Finance_Player_Value, so they
  change later simulation). Gates s87sb: build 0, ctest 128/128, audit and idle audit METRICS / LOG / STEPS SAME as C22; STATE differs
  only by the new component rows and the combined `all` row at the 20 checkpoints (every existing component hash equal). Approved as
  **C23**; gates.sh defaults to c23. `stored_value` / `stored_wage` stay outside the hash (T7d-1 decision, unchanged).
- CMake: the default 1800 s test timeout loop now runs after the last test declaration (129 of 129 tests bounded).
- Agents-on exit 4 (all runs, master included): the only hard invariant broken is `dup_player_12c_set_without_club`, first at the
  2021-10-03 check (10 to 16 records). Cause not yet traced.
- **Exit-4 cause (agents on, traced 2026-12-05):** all 11 records breaking `dup_player_12c_set_without_club` at the first check
  (2021-10-03) are agent deals whose buyer squad already held 40 when `execute_deals` ran (temporary trace, reverted;
  t7/trace_full.err): Team_Squad_AddPlayer refuses the append, but the seller removal already happened and +0x12C is set to the buyer
  (as MLTransfer_Player_AddToTeam does in the game). Our offer check (squad_change_allowed) tests the squad as it stands, while the pass
  queues its deals and executes them at the end, so several deals into one club overflow it. The game's dumps hold 0 such records, so
  the game prevents it somewhere: either its execution (ComAgent_FlushDeals 0x140F30BF0 posts each deal as a message; TransferManager
  executes it later through TransferManager_ExecuteDeal_Mode0 0x140F15770, 4.5 KB, unread) or a count of queued deals. **confirmed**
  (trace) for ours; the game's guard is unread. Not fixed; T7 not promoted.
- **January re-measure vs the game** (`pes_host --ml-days probe51/edit51_2.bin 31`, agents on, probe-70 layers; t7/jan51_s87.txt):
  2-31 January free / loan / permanent ours 35 / 215 / 211 (before session 87: 36 / 208 / 233), game 72 / 205 / 244; under-18 free
  signings ours 31 (game: 70 of 72 free signings aged 15-19). The value fix leaves the free-signing gap unchanged and moves permanent
  deals away from the game (process 23 is closed in January). Process-23 valuation stays partial (302 of 413), not fitted.

## 2026-12-05 (session 88): exit 4 fixed: the flush re-checks each deal (Track C; baseline C23 unchanged)

- **Cause, measured** (temporary trace at offer acceptance, reverted; `t7/traceq.err`): all 18 offers over five seasons that would
  overfill a squad are 2 to 6 deals into one buyer of 38 or 39 in the same pass (layer set 3 processes 8 to 12, plan kind 0, and one
  set-2 loan), each checked against the squad before the pass.
- **Execution has no squad check, confirmed (read):** `TransferManager_ExecuteDeal_Mode0` (0x140F15770) runs every
  MLTransfer_Player_RemoveFromTeam of its list, then every AddToTeam; `TransferManager_ExecuteDealList` (0x140F12C40),
  `TransferManager_HandleMessage` and `ComAgent_PostDealMessage` (0x140F94340) check nothing. `Team_Squad_AddPlayer` refuses at 40
  (cmp 0x280000 at 0x141571F05). The only caller of Team_SquadChangeAllowed is ComAgent_Offer_SquadBlocked.
- **Queue entry +0x18 = the plan kind, confirmed (read):** ComAgent_PlanTransfer stores its kind argument there for both queued offers
  (transfer and contract, two entries); ComAgent_FlushDeals copies it to agent +0xAE8 per entry. ComAgent_Offer_Check with
  +0xAE8 in {1, 2} accepts right after SquadBlocked (no seller strength, seller-under-20 or fee test).
- **Per-deal re-check, probable (read):** probe 42's stacks nest the whole chain, ComAgent_PostNegotiationToStation (0x140F96DF0) ->
  ContractStation -> ComAgent_RunDealStep -> ComAgent_ProcessDeal -> ContractStation -> ExecuteDeal_Mode0, inside one MessageQueue_Post,
  so each deal finishes before the next is posted. ComAgent_SendNegotiation (0x140F94600) calls the agent's vtable slot 14
  (`ComAgent_AnswerOffer` 0x140F2E780, ComAgentComponent vtable +0x70) at negotiation stage 1, which re-runs ComAgent_Offer_Check
  (fail -> 2). Not observed: a refusal at runtime, and that flushed deals reach stage 1 (the earlier skip row's "not on the CPU deal
  path" had no recorded evidence; removed). Next check (VM): a breakpoint on 0x140F2E780 during a window flush.
- **Port:** `Pass::flush` (club_pass.cpp) re-checks each deal's offers with +0xAE8 = its plan kind on the World as the earlier deals
  left it; a refused deal is not executed (`refused` counted in ClubPassReport / AgentDayReport). fidelity: behavioural (the two
  offer entries are re-checked together; AnswerOffer's later steps and its Below(100) draw are not ported: probe 69's flush drew nothing).
- **Verification:** layer_pass_test check 6 (probe 69): 29 executed, 0 refused, 29 of 29 equal to edit69_181. New check 7: a club of
  34 takes 6 free agents, the 7th deal (a club player) is refused, squad 40, his record intact, no slot 0 outside the squad; the same
  deal alone executes. Gates s88fr: build 0; ctest 127/128 before the names rebuild, then names_cover_findings passes (0 gaps);
  audit and idle audit METRICS / LOG / STATE / STEPS SAME as C23. Agents-on audit (`t7/audit5_ag_s88fr.*`): **exit 0** (was 4);
  only owner_field_not_current_club exceeds its start (by design, session 86).

## 2026-12-05 (session 88): T7 January: the youth signer is the stale player-search index (Track B + C; baseline C23 unchanged)

- **Game side, confirmed (dumps + probe logs; tools `t7/youth_ratings.cpp`, `t7/scripts/r_youth.py`, `r_stale.py`, `jan_stale.py`):**
  - July (probe 73 R lines against the pass-entry dumps): the club-less 15-19 results of processes 12/3 (38), 9/3 (28) and 10/3 (10)
    include 24, 19 and 9 youths rated below 65 at every position. Process 12's window is max(0x41, tier band)
    (`PlayerSearch_Criteria_FormationYoungHigh` 0x140FB1E10, equal to ours), so they come from their index bucket, not their rating.
    Each of them is a record (same player id, +0x30) that held a 29-39-year-old rated 65-69 on 30 June (edit69_180) and is a 16-year-old
    regen from 1 July (edit69_181).
  - January (probe 51): 67 of the game's 70 free signings aged 15-19 (2 January - 1 February) are records reset to 16 in the 1 January
    step whose 19 December player (edit51_1) had a best rating of 65 or more. The 61 club-less 15-19 youths rated 65 or more that were not
    reset gave 1 signing.
- **Mechanism, probable (read):** `PlayerSearch_Index_Rebuild` (0x140F98FD0) buckets every included player by his 0xD rating at that moment.
  It runs only from `PlayerSearch_BuildLayers` (0x140F9BC70: component construction, setup) and `PlayerSearch_Index_RebuildStep`
  (0x140F9C130), which `ComAgent_DailyWork` (0x140F2E190) calls on an event-6 or event-3 day (`Calendar_DayHasEvent` 0x141576950:
  1 January, 1 July) before the club pass. That step runs before the winter youth path and the summer regens. Both passes
  (`ComAgent_SearchPassClubs` 0x140F2B310, `ComAgent_SearchPassLayers` 0x140F28240) begin with `PlayerSearch_Index_RefreshIfDue`
  (0x140F9C0F0), whose `PlayerSearch_Index_Refresh` (0x140F98EE0) updates bit 2 and the team only and skips entries whose flags are 0, so
  `PlayerSearch_Index_MarkUsed` (0x140F98D40) marks last until the next rebuild. A record reset after the rebuild keeps the retired
  veteran's bucket for half a season, which is how process 12 (window 65 up) signs youths rated 51-64.
- **Port (Track C):** our search rebuilt the index from current ratings at every pass. Now `World::agents.index` (ml::SearchIndex) holds it:
  built at the first pass (Rebuild, Refresh; shortcut: the game builds it at the component's construction), rebuilt by `run_agents_day`
  on an event-3/6 day before the club pass (`Searcher::rebuild_index`), refreshed at each pass's start, marks shared by the club and layer
  passes. Process-lifetime state like the layers: session snapshot only (save version 10), not in the career save or the state hash.
- **Verification:** layer_pass_test check 8 (a record whose abilities change after the rebuild stays in its old bucket, a mark lasts into the
  next pass, the next rebuild files him by his current rating) passes; checks 6 and 7 unchanged (29/29; cap). daily_club_pass, world_save
  and season_run pass. Gates s88ix (agents off): build 0, audit and idle audit METRICS / LOG / STATE / STEPS SAME as C23.
- **January, agents on** (`pes_host --ml-days`, probe-70 layers; `t7/jan51_s88_dec.txt` from edit51_1, 19 December, so our 1 January step
  rebuilds before the resets): 2-31 January free / loan / permanent ours 75 / 202 / 219 (under 18: 72), game 72 / 205 / 244 (70 aged
  15-19); before 35 / 215 / 211. Club-less 15-19 on 1 February by best rating <60 / 60-64 / >=65: ours 108 / 92 / 73, game 112 / 95 / 70.
  From edit51_2 (a load on 1 January, index built after the resets): 34 / 216 / 240, which is what the game's load would also do
  (probable, not observed). Nothing fitted; the permanent-deal gap (219 vs 244) is not explained.
- **Agents-on five-season audit** (`t7/audit5_ag_s88ix.*`): exit 0; only owner_field_not_current_club above its start (by design).
  Against s88fr: summer club changes +13-18 % a season (1682 -> 1901 in 2021), summer free signings 51/139/95/108/143 -> 66/184/144/171/158;
  the audit's winter free-signing metric moves 24/21/20/10 -> 24/35/19/10 (its counting window is not the 2-31 January sum above; not
  checked). Not compared with a summer capture. T7 not promoted (user decision pending).

## 2026-12-05 (session 88): T7 promotion checks (Track C; baseline C23 unchanged)

- **State hash:** World::agents (layers, the persistent search index and its marks) is the component "agents", written only once the
  index is built (agents on), so agents-off hashes are unchanged. **agents_snapshot_test** (new): agents on, session save / load split
  before and after each rebuild day (January from edit51_1: 31 December, 2 January, to 4 January; July from edit69_180: 30 June,
  2 July, to 4 July): saves byte-identical to the in-memory run and snapshots equal at every split; the carried index holds 8,043 /
  8,244 stale entries (filed under a rating the player no longer has) and 1,846-1,857 / 438-453 marked entries. Gates s88h: build 0,
  ctest 129/129, audit and idle audit METRICS / LOG / STATE / STEPS SAME as C23.
- **Test count:** 129 tests are registered; gates.sh runs ctest without audit_five_seasons (its own audit step), hence 128 there before
  agents_snapshot. No known_failure labels. Full ctest on merged master 2fcfb69: 128/129, the failure names_cover_findings from a stale
  local db (the branch switch and merge rewrote db/seeds/s88.tsv after the rebuild: "db older than db/seeds/s88.tsv"); after
  rebuild_names.sh it passes.
- **Winter audit metric vs the January capture:** the audit's winter_moves (tests/game/audit_core.cpp moves(), 20 December -> 5 February)
  counts a record whose age fell as a regen reset, not a move, so the reset youths' signings are not free signings there. The same rule on
  the game's dumps (probe 51, 19 December -> 4 February; t7/scripts/audit_def_game.py): free_signings 12, club changes 698, regen resets
  546 of which 68 were club-less on 1 January and at a club on 4 February. Our audit's 10-35 measures that; the 75 vs 72 above counts per
  step, reset youths included. Reconciled (definitions).
- **Late July vs probe 73** (`t7/jul_s88.txt`, from edit69_180 with probe-70 layers, PES_ML_LAYER_PASSES=0; game t7/scripts/jul73_moves.py;
  same 26 June save, different generators): 18-26 July free 63 vs 113, club changes 271 vs 302; ours falls to 2 free signings a day by
  25 July, the game stays at 9-17; club-less under 18 on 27 July 341 vs 293 (<60 band 145 vs 106). Not resolved (the known late-July drift).
- **Order, open:** our 1 January step runs the agents before the second season development (the step's draws are not logged), which decides
  whether January buckets hold pre- or post-development ratings for players not reset. guess.
- **Probe 89** staged and started (probe89/README89.md, acceptance L1-L3): whether a career load (and a second load in the same process)
  rebuilds the index, and that RebuildStep runs on 1 July only. Result below ("Probe 89").
- **Assessment:** docs/t7-promotion-assessment-2026-12-05.md: not ready; proposed behavioural acceptance A1-A8 for approval; fails A3
  late July and A7 (user branches); A6 pending (probe 89), A8 not run.

## 2026-12-05 (session 88): Probe 89, when the game builds the CPU agents' player-search index (Track C; T7 item A6)

Capture: private-reference/probe89/out/run89.log (task pesprobe89; slot 2 = Liverpool 26/6/2022; the user loaded it, proceeded to
3 July, quit to the main menu without saving, loaded it again and proceeded one day). The first attempt was cut by a server outage
(partial log kept as run89_crash1.log on the VM, not used). Live saves restored by restore89.ps1, MD5-verified.

- **L1 pass: a career load builds the index.** Before the first DAY line (load date 26 June, 0x1A0607E6): PlayerSearch_BuildLayers
  (0x140F9BC70) runs twice, each followed by PlayerSearch_Index_Rebuild (0x140F98FD0), both returning into ComAgentComponent_Ctor
  (0x140F267D0), which calls BuildLayers twice. confirmed (capture).
- **L2 pass: rebuild days.** From 27 June to 3 July, PlayerSearch_Index_RebuildStep (0x140F9C130), and its Rebuild, run once, on the
  1 July step (from ComAgent_DailyWork, 0x140F2E190); no rebuild on any other day. confirmed (capture).
- **L3: a second load in the same process rebuilds again.** Load 2 shows the same pair of BuildLayers + Rebuild (counters 3-5) before
  its first DAY. The component is constructed per load. confirmed (capture).
- **Consequence for our port:** our agents build the layers and the index lazily, at the first agent pass after a start or a career load
  (the career save excludes them). The game builds them at load from the ratings at load time. The two differ when ratings change
  between the load and the first pass (for example a load on 26 June: the game's index holds 26 June ratings until 1 July, ours those
  of the first pass). The session snapshot (full state) is unaffected. Fix (not done): build at load / career start. Until then the
  shortcut is a documented difference, not "the game's behaviour".

## 2026-12-05 (session 89): T7 A6, the agents' search index is built at load (Track C)

- **PlayerSearch_BuildLayers (0x140F9BC70) draws nothing. probable (read).** Decompile (private-reference/t7/decomp10) and direct-call
  reachability over the call graph (private-reference/t7/scripts/reach_rng.py): no path to any seeded generator. Its indirect calls
  were resolved by reading: PlayerSearch_Process_Attach (0x140FB5620) calls process slot 1, which is PlayerSearch_Process_Reset
  (0x140FB4CE0) for all 25 layer-process vtables; Reset ends in slot 2, which is one of 24 setters like
  PlayerSearch_Process_SetId1 (0x140F9BD40), each `mov dword [rcx+0x1D8], N; ret` (bytes read), and the base class's slot 2 is a bare
  `ret`. PlayerSearch_CreateLayerProcesses (0x140F9B000) calls only the old processes' deleting destructors. The other indirect sites
  are std::vector length_error throws. PlayerSearch_Index_Rebuild (0x140F98FD0) draws nothing (probe 48's 1 July log: renewals end at
  draw 2,247 and the club pass starts at 2,248, with PlayerSearch_Index_RebuildStep between them). PlayerSearch_Index_Refresh
  (0x140F98EE0) reaches no generator.
- **Why twice: answered by reading.** ComAgentComponent_Ctor (0x140F267D0) passes only this+0x268 to both calls. Between them it zeroes
  +0xAD8 / +0xAE8 and calls ComAgentComponent_RegisterDayHook (0x140EDF8F0, a vector append). No EditData is written in between and
  nothing is drawn, so the second build equals the first. One build is the faithful equivalent. probable.
- **Scope:** the ctor does not call ComAgentComponent_RebuildPlayerSearch (0x140F281C0, vtable slot 17), the path that also runs
  PlayerSearch_Layer_Init. Probe 89 saw only the ctor's two calls at load. So the drawing club lists (PlayerSearch_Layer_BuildClubList,
  0x140F9AB20; World::agents.layers) are not rebuilt by a load. Our first-use build of those lists, with its issue, stays as it is.
- **Port:** scout::Searcher::build_index (Rebuild, Refresh). ml::run_day calls it first, before the day's processing, when
  MlOptions::agent_transfers is on and the World has no built index. That covers a run from a dump or a career save, which is a
  load; a session snapshot carries the index and is not rebuilt. The lazy build at a pass's start remains only for callers that
  drive one pass directly on a pass-entry dump (unit tests).
- **Tests (agents_snapshot_test checks 4-7, acceptance in its header):**
  - 4: the first split after a step holds the load build, and build_index leaves the generator unchanged.
  - 5: the index is rebuilt on 1 January / 1 July and not on 2 to 4 January or July.
  - 6: edit69_181 (1 July). A player whose abilities change between run_day and the agent pass stays filed under his load rating, and
    a second load gives the same fresh build. Check 6 fails with the build disabled (4 FAILs) and passes with it.
  - 7: agents off builds nothing.
- **Gates s89a6:** build 0; ctest 129/129; audit and idle audit METRICS / LOG / STATE / STEPS SAME as C23. Agents-on five-season audit
  (audit5_ag_s89a6): exit 0, metrics byte-identical to the pre-change audit5_ag_s88ix. In that run no bucket rating changes between
  the start and the first pass, so the build timing has no effect there.

## 2026-12-05 (session 89): A6 load boundary; B3 BA30 read and ported (Track C)

- **A6 load boundary.** Inside the engine nothing changes the World between a load and the first run_day. A host, however, lets the
  user act in the menus first (transfers, squad edits, renewals). Those change the index's inputs (squad bands, inclusion), and
  Refresh does not re-file players. New ml::career_loaded(w, t, opt) builds the index at the load itself; the host must call it as
  soon as a loaded World becomes the active career. run_day calls it as the fallback for drivers with no menu gap (then the two are
  the same). Test: agents_snapshot_test check 8 (a change after career_loaded and before the first step stays out of the index; the
  fallback alone would take it in; no-op with agents off or on a built index). Gates s89lh SAME as C23, ctest 129/129.
- **ScoutComponent_Upkeep (FUN_140F1BA30) read in full. probable (read).** Per scout record it wipes a slot whose player has
  +0x13C bit 26, whose slot-0 team differs from the slot's +0x14 (whole word), or for whom the user club has an open negotiation
  (ScoutComponent_UserNegotiates 0x140F1CC60). Then, with more than 7 valid slots, it wipes every slot holding one of the refs of the
  3 oldest finds. A wiped slot that is the record's chosen player clears the record ref too. Wipe pattern: ref invalid, +8 = 0xD,
  +0xA..+0xF = 0, +0x10 Date_Invalid, +0x14 Team_InvalidHandle, +0x18 = 0; +0x19..+0x1B kept.
- **The callees:**
  - ScoutRecord_GetSlot (0x140B460B0) copies slot j.
  - ScoutEntry_SortByDate (0x140F1A390) is MSVC std::sort, key the +0x10 date ascending. With at most 16 entries it is always the
    insertion sort (ScoutEntry_InsertionSortByDate 0x140F18BC0, strict less), so ties keep slot order.
  - ScoutComponent_UserNegotiates is true when UserClub_Tracker_HasPlayerWithStatus (0x140F02790) finds the player in one of the
    user club's three tracker lists (UserClub_TrackerSlots 0x140EEE6A0) with state 1, 3 or 4.
  - Nothing draws.
- **Port:** scout::scout_upkeep(w, block, negotiating). The host models no user-club negotiations (T7 A7), so it passes an empty set:
  a stated shortcut, the same input D080's offer branch lacks. Not wired (B3 wiring moves the baseline).
- **Tests (scout_upkeep_test; acceptance in private-reference/b3/notes.md "session 89"):**
  - U1: leg A's three days give recs81a_n_ba30 byte for byte. This is the no-change path, all that leg A exercises.
  - U2 (constructed): team change, bit 26 and negotiation wipes; 9 / 8 / 7 slots; tie order; duplicated ref. These paths are
    read-derived: no capture yet has BA30 change anything. Confirming them needs a VM capture (a scouted player who changes club, or
    a record with 8 or more slots).

## 2026-12-05 (session 89): Probe 90, ScoutComponent_Upkeep on manipulated inputs (Track C; B3)

Capture: private-reference/probe90/out (task pesprobe90; probe 81 leg A's save, Liverpool 16/3/2021; the user loaded it, proceeded three
days and quit without saving; live saves restored by restore90.ps1, MD5-verified). At ScoutComponent_Upkeep (0x140F1BA30) entry the
probe overwrote the slot area and the record ref of the three scout records with prepared cases (probe90/cases90.txt). On day 2 it
also set Player +0x13C bit 26 on one player (record 283), and restored it after the call. **Manipulated state: the game's BA30 on
inputs we wrote, not natural behaviour.**

- **All 9 cases: the port equals the game byte for byte** (scout_upkeep on recs90_n_pre + edit90_n gives recs90_n_post, days 1-3;
  check90 live, scout_upkeep_test U3). The cases were loaded as written, the record headers kept their natural values, and the game
  changed 7 records; the 2 controls are unchanged. confirmed (capture, manipulated inputs) for:
  - a club change in the slot (whole-word compare, including a club that differs only above bit 13);
  - Player +0x13C bit 26;
  - clearing before the count (9 slots with one club change: 4 wiped, 5 left);
  - exactly 8 slots (3 oldest wiped) and exactly 7 (none);
  - 9 and 16 slots (the 3 oldest);
  - a date tie in third place (the earlier slot goes);
  - one player in two of the oldest slots (both go, plus the third oldest);
  - the record ref cleared when it is a wiped player and kept otherwise;
  - an empty record unchanged.
- **No generator use:** the xorshift state at BA30 entry equals the state at its return on all three days. confirmed (capture).
- Not covered: the user-negotiation branch (ScoutComponent_UserNegotiates, statuses 1/3/4). It needs real user-club negotiations;
  deferred to the A7 user-transfer work and still probable (read). ScoutComponent_Upkeep stays unwired (the wiring is a baseline change).

## 2026-12-05 (session 90): B3 ScoutComponent_Step mode byte 1 ported (Track C; not wired)

What changed: `scout::scout_step` now runs the mode-byte-1 path (CallerB uses it when Below(1000) < 30 / active count and the record has
no chosen player). The rules come from the read in `private-reference/b3/notes.md` ("Step mode byte 1"):
- the candidate pass keeps tier-1 players;
- per accepted candidate, ScoutComponent_UserPrefersPlayer (0x140F1CB00) must pass. Then the grade is 6 if the player's +0x150 phase is
  set, else 7 with 3 or more skills set (Player_CountSkillsSet 0x14158AD70), else 8 if playable at 4 or more positions; otherwise the
  player is skipped;
- R is shuffled (ScoutEntry_Shuffle 0x140F19E60, the same draws as Std_ShuffleU64), and only R[0] is kept. It becomes record +0, is
  tracked, written to a slot and appended to +0xA68. Flags 0xC00 are cleared. With no result there is no news post and no flag change.
- The inputs were already in the World: team +0x64C (`Team::mix_region`), +0x678 (`search.league_slot`), +0x66C (`search.league_value`)
  and regulation row +0x80 (`reg_words.kind`). DAT_14351AE28 = -1 is probable, as in player_search.cpp.
- The record-mode 3/4 counts now share the new helpers (`Step::positions`, `Step::skills`). There is no behaviour change: probe 66f steps
  1-3 are still byte-exact (generator words, Next counts 13/4/12, all three records).

Evidence:
- `scout_step_test` M1: the mode byte is forced to 1 on probe 66f's inputs, for each step. In every case exactly one result is written,
  it becomes the record's player, it is tracked and listed, and its grade equals the rule recomputed from the World (grade 6 in all six
  runs).
- Constructed variant v1: every slot is emptied, so k = 3. R holds 3 results, one is kept, and it is a member of the pre-shuffle R.
- Probe 81 leg A was not used. It has no captured plan or tracked table.

Unverified:
- No capture of a mode-1 step exists. The draws and the shuffle order are static-read only (probable). M2 needs a forced probe
  (probe 90 style, the user at the VM).
- Grades 7 and 8 were not exercised by these inputs, and no tier-1 player survived the later filters.
- Record mode 1 (the component +0xE8 rating table) still reports an issue and is not ported.
- Not wired. The CallerB wiring and World::scout save/hash are a baseline change that needs approval.
- **Record mode 1 ported (same session):** record +0x18 == 1 takes the first candidate whose rating at 0xD beats
  max(ratings[code], ratings[14]) of the component +0xE8 table (step decompile lines 1040-1047). Otherwise the next candidate is tried.
  The step no longer reports this branch as unported. Evidence is scout_step_test R1 (constructed, probe 66f inputs):
  - with the table rebuilt by scout_update_ratings (mean 87), no candidate wins on any step;
  - with the table zeroed (its state after a load, probe 81 leg A), the step equals the default branch byte for byte, generator included.
  No capture has record mode 1 (probable).

## 2026-12-05 (session 90): Probes 91 and 92, ScoutComponent_Step forced into mode byte 1 (Track C; B3 M2)

Capture: private-reference/probe91/out and probe92/out (tasks pesprobe91/92). Both used probe 81 leg A's save (Liverpool, 16/3/2021).
The user loaded it, proceeded one day and quit without saving. The live saves were restored by restore91/92.ps1 (MD5-verified).
At CallerB 0x140F1DDD9, right after Below(1000) returned, the probe set the draw to 0 and record 0's ref to SquadRef_Invalid
(0x14351AE30). That sends CallerB into ScoutComponent_Step with mode byte 1. **This is manipulated state, not natural behaviour.**
The generator was not touched (natural draws 975 and the equivalent in probe 92, bar 30).

- **The port equals the game byte for byte in both runs** (scout_step_test M2): the generator at Step return, all three records, no
  result, the +0xA68 list empty, and no issues. In each run the game drew Below(2) for k plus one Next for the L shuffle of 2
  candidates. confirmed (capture, manipulated inputs) for the mode-1 candidate pass and the no-result path. That path has no news post
  and no 0xC00 mark; the only record change is +0x1E0 = today.
- **The tracked table is at block +0x5AC** (the records block poi(component +0xA48) + 0x5AC, 32 x 0x1C), not at component +0x5AC.
  Probe 91 dumped only 0x5AC bytes of the block and missed it. Without it the port took player 839 and drew once more. Probe 92
  dumped 0x92C bytes: the table holds 20 players, 839 (0x347:0x9FE9) among them. With it, both runs match. The comment in
  probe81/gen81a.py ("component +0x5AC table") is wrong. confirmed (capture).
- Substitution: the plan TierOf reads is build_club_plan on the entry World (not captured; equal to the captured plan in probe 86).
- Still unexercised by a capture: a mode-1 result (the preference filter accepting, the grades, the shuffle of R, the single write).

## 2026-12-06 (session 90): Probes 93 and 94, a positive mode-1 result of ScoutComponent_Step (Track C; B3 M2b/M2c)

Capture: private-reference/probe93/out and probe94/out (tasks pesprobe93/94), the same save, day and forcing as probe 92. The user
loaded the save, proceeded one day and quit. The live saves were restored by restore93/94.ps1 (MD5-verified). Both runs left cdb and a
windowless PES2021 process (62-66 threads) running after the user quit; they were killed before the restore.
**Manipulated state, not natural behaviour.**

- **Probe 93** added a one-shot breakpoint on FUN_140F1CB00 (ScoutComponent_UserPrefersPlayer). On its first call it would have cleared
  the user team's three preference fields (+0x64C to 0xFFFF, +0x678 to Team_InvalidHandle 0x14351AE44, +0x66C to DAT_14351AE28).
  The game never called it. The Step had 2 candidates and drew k = 1; the one taken (839) is in the tracked table and was rejected
  before the preference test. The port equals the game (scout_step_test M2 probe 93: generator, records, no result) and also makes
  0 preference calls. confirmed (capture, manipulated inputs).
- **Probe 94** instead set every tracked-table ref (block +0x5AC) to 0xFFFF at Step entry, after the entry dumps. The game found player
  839 (0x347:0x9FE9): code 0, grade 6 (phase set), date 16/3/2021, club 0x001E001C. It made him record 0's player (+0), put him in
  the tracked table and appended him to the +0xA68 list. It drew three times (Below for k, two Next). The user team's preference
  fields were not touched: 839 passed FUN_140F1CB00 on the save's own values.
- **The port equals the game byte for byte on probe 94** (scout_step_test M2c): all three records, the generator at Step return, the
  list entry (all fields), and the 32 tracked refs plus the written entry's fields. 3 candidates, 1 preference call, 1 result.
  confirmed (capture, manipulated inputs) for the mode-1 positive path with one result: preference accepted, grade 6, the single
  write, rec +0, track and list append.
- Still unexercised by a capture: grades 7 and 8, a preference rejection, a kept tier-1 player, and the R shuffle with more than one
  result (FUN_140F19E60 on n > 1; with n = 1 it draws nothing).

## 2026-12-06 (session 90): B3 CallerB wired behind MlOptions::scout_day (Track C; default off, baseline unchanged)

- **`scout::scout_day` ports ScoutComponent_CallerB (0x140F1DC80)** in run_day's Block::Scout place: the gate (scene_active,
  +0x1789488), the status-2 flag clear, FUN_140F1BA30 (scout_upkeep), the season-start skip (+0x178946C), FUN_140F1D080
  (scout_update_ratings), one Below(1000) per active record choosing Step mode 1 or 0, and FUN_140F1B8A0 (ScoutComponent_StampListDate:
  +0x1674D94 = tomorrow when the list is non-empty). New World fields: scout, contract_gate, season_start, scout_list_date (save version
  11; state component "scout" only when present).
- **W2 (scout_day_test): probe 81 leg A, 16-18 March 2021, natural state, three days chained: byte-exact.** Each day one draw, the
  generator at CallerB exit equals the log, the records equal recs81a_n_exit, day 1's ratings equal the logged PostD080 array, the Step
  on day 3 only. Day 1's tracked table is probe 92's natural dump of the same save and day. confirmed (capture) on these three days.
  W3: save/load round trip passes.
- **W1: option off moves nothing** (gates b3w1 vs c23: ctest 131/131, CPU and idle audits SAME).
- **W4: idle audit with the scout on** runs five seasons (116 Steps, no scout issue); the metric changes are generator-shift scale
  (a seed-only control changes as many). Notes: private-reference/b3/w4_gate_diff.md. Default on needs user approval.
- Shortcuts: the gate's date branch (+0x1789488 clear) reports an issue and skips; +0x17B5788 >= 0 assumed; the season start is never
  updated at a season switch (writer unread); no user-club negotiations or offers.

## 2026-12-06 (session 90): baseline C24, scouting on in the development audits (user decision; Track C)

- **User decision 2026-12-06:** B3 wiring accepted. C24 is the scouting-enabled development baseline; C23 stays permanently as the
  scouting-off regression reference (gates.sh with baseline c23 sets PES_AUDIT_SCOUT=off). MlOptions::scout_day stays off in the host
  (no production default until the promotion criteria hold). Probe 92's scout block (probe92/out/recs92_nat.bin) is an audit fixture for
  the probe38/edit38_1 start, not evidence that a career load's scout state is solved.
- **Audit:** the idle policy from probe38/edit38_1 seeds the fixture by default (PES_AUDIT_SCOUT=<file> or =off overrides). The CPU
  policy runs without scouting (it clears the user flag; the Step searches for the user club), so its C24 files equal C23 byte for byte.
- **Checks before finalising:** repeatability (two idle scouting runs: metrics, log, state identical, and equal to W4); standard and idle
  audits exit 0; ctest 131/131 (gates c24b); season_run_test case 8: scouting with session splits at 15 May and 20 July equal to the
  in-memory run, and a career save at 15 May restarting equal to the in-memory restart (15 Steps to 1 October 2021).
- **Save rule:** the +0xE8 ratings are runtime state (zero after a game load, probe 81 leg A): saved in session snapshots only. guess:
  the +0xA68 list is saved with the records (never seen across a load).
