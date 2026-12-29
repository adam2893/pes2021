# PES 2021 Personal Reverse-Engineering, Modding and Porting Workflow (v4)

**Version:** 4 — 20 November 2026  
**Active product target:** macOS only.  
**Long-term platforms:** Windows, Linux, iOS/iPadOS, Android.  
**Historical record:** v3 technical findings and dated observations retained below; v4 supersedes earlier cross-platform acceptance gates.

**Precedence (owner decision, 2026-11-29).**
1. The latest owner decisions and `CLAUDE.md` govern permanent rules: the protector rule, repository and publication policy, engineering standards, verification discipline, efficiency and delegation, and hardware limits.
2. This guide governs architecture, tracks, milestones and gates.
3. `docs/session-handoff.md` and the S1b inventory and triage (`docs/s1b-inventory-2026-11-28.md`, `docs/s1b-triage-2026-11-29.md`) govern the current execution state: branches, baseline, open work and next actions.
4. `docs/ml-constructor-plan-2026-11-20.md` (sections 35-39) records the stage sequence S1b, S1c, S1d, S2, UI, ME.

Where an older instruction in this guide conflicts with these, it is historical. Conflicting passages are marked **[superseded]** in place and keep their provenance.

### What changed from v3

1. **Mac-first development:** Only macOS builds and runtime tests gate current development. Windows VM is a reference/oracle for original PES 2021, not a product platform. Other platforms are deferred until the Mac game is playable.
2. **Portability by architecture:** C++20/CMake, SDL3, platform-independent `src/game/` and `src/engine/`, isolated platform adapters, headless deterministic simulation.
3. **Milestones 6 and 7 come back, but before on-pitch play, not before the UI:** first a live referee replacement hook inside the original PC game, then an independent recorded-case replay on Mac. They gate milestones 11 and 12, where the referee runs inside matches. The Master League UI does not depend on them (owner decision, 2026-11-20).
4. **Finish milestone 8 before the UI:** Start a new career from the user's installed PES data into host-owned types, not a captured career snapshot.
5. **Add milestone 9a:** A playable *Master League management interface* on Mac before 3D match gameplay. It is not a substitute for milestone 11 (first on-pitch kick-about).
6. **Keep original match goals:** Models, animation, 60 Hz simulation and integrated match logic remain mandatory later milestones.
7. **Separate evidence levels:** Byte-identical audit output proves stability against a baseline, not fidelity to every original-game state.

---

**Audience:** an AI assistant working with me on a private, local project.
**Owner:** me. I own the PC and PS4 copies of the game legally. Nothing from this project will be distributed. No Konami code, assets, decompiler output or derived tooling leaves my machine. **[superseded in part]** The repository is pushed to its private backup remote only (`github.com/adam2893/pes2021`, never public, no other remote; owner decision 2026-11-03). `private-reference/`, game files and the sqlite db are never committed. Publishing anything derived is the owner's decision alone (2026-11-21). The public dashboard publishes only `docs/summary.json` / `data.json` counts. See `CLAUDE.md` hard rules.

**Historical v3 changes from v2 (retained):**

1. **The goal is now explicit: a platform-agnostic game.** I want native builds for macOS, iOS, iPadOS, Android and Linux, as well as Windows. v2 could not reach that: every v2 step runs inside the Windows exe, and v2 left the renderer, audio, file and OS layers until "much later". v3 adds **Track C, a portable engine host**, which starts now and grows alongside the PC work.
2. **The PC hook work (Track B) becomes the oracle for the portable engine.** Each subsystem is written once, in portable C++, checked against the real game on PC through hooks, and then compiled unchanged into the portable host.
3. **The boot-from-entry recomp (pesrecomp) is stopped, not paused.** It spent three weeks and 142 GB mostly running the protector (section 13). Its useful parts are kept.
4. **Findings from 2026-11-02 are recorded:** the pinned exe hash, the section 12 checks, how Sider works, what FootballLife has already mapped, and the state of pesrecomp.

---

## 1. Goal

Build my own **portable, readable, moddable engine** that plays PES 2021 from my installed game data on every platform I use. The original game stays the reference for behaviour.

Concretely:

1. a native build for macOS, iOS/iPadOS, Android, Linux and Windows,
2. that loads my own installed PES 2021 data (CPKs, database, textures, models, animation, audio) at run time and never ships it,
3. whose game logic I wrote myself as readable source, checked against the original where fidelity matters,
4. and that I can extend with leagues, competitions, teams, kits, stadiums and new features.

Success is **incremental on macOS**: the native Mac host gains functionality at each milestone; the original PC game remains a separate verification oracle when needed. No mobile or other desktop build is a current acceptance gate.

**Scale, stated honestly.** `.trace` holds about 39 MB of game code. At v2's rule of thumb of one function per 480 bytes that is about 80,000 functions, and `.pdata` has room for about 150,000 unwind entries. Library code (CRT, STL, zlib, CRI middleware) gets replaced, not rebuilt, but the order of magnitude stands. This is a multi-year project of the size of OpenRCT2 or OpenMW. The plan is arranged so that each month still leaves something that runs.

## 2. Ground rules for the AI

1. **Do not attempt to remove, defeat, bypass, emulate or devirtualize Denuvo or the startup protector.** This includes running protector code inside a recompiler, emulator or interpreter to get the game to start. The protector lives in the startup path (`.impdata` and the CRT seam) and is out of scope. Work on the running original game and on the readable gameplay code. Reading XOR-obfuscated constants is fine (section 7.4). Reading ordinary functions that were relocated into `.impdata` is fine (section 6).
2. **Evidence before names.** Every name, type and claim carries a confidence level and the evidence it rests on.
3. **Reading is not verification.** Past bugs in this project passed visual inspection (adc/sbb carry, RCR overflow flag, `pop rsp`, LEA segment base). Anything that matters must be checked against behaviour in the running game.
4. **Counts and values beat traces.** Hit counts at an address and values at an address are order-independent. Positional diffs across huge captures are not reliable.
5. **State acceptance criteria before changing anything**, so "we moved the crash" cannot be reported as "we fixed it".
6. **Community research is a map, not a specification.** Aoba's wiki, Sider's patterns, FootballLife's research and my own cross-check notes all start as `probable`. Promote only after checking against my exe and against behaviour.
7. **Keep three kinds of code apart** (section 4): code I wrote, material derived from Konami binaries, and third-party projects.
8. **Offline only.** Do not touch online or account features.
9. **Report uncertainty plainly.** Do not call a mechanism "pinned down" until a falsifiable check passes.
10. **Portable code has no platform in it.** Anything under `src/engine/` and `src/game/` uses no Windows types, no game memory layouts and no raw game addresses (section 10.2).
11. **One thing at a time on this Mac.** It has 16 GB of RAM. Parallel builds of big generated code panicked it twice. Default to `-j2` and one long run at a time. **[superseded]** Current limits are in `CLAUDE.md`:
   - at most two heavy jobs, the second only with at least 40% memory free, stopped below 25%; never two Ghidra runs; builds `-j2`;
   - one primary AI session working sequentially, with no forked agents (efficiency rules, 2026-11-29).

## 3. Strategy

| Option | Verdict |
|---|---|
| Static recomp of the PC exe, booting from its entry point (pesrecomp) | **Stopped.** Booting from entry means executing the protector first (rule 1). Even past that, the output still calls Win32 and Direct3D 11 everywhere, so a port would still need the whole platform layer, under code nobody can read. Keep its tools and records (section 13). |
| Run the original under CrossOver, Wine or Proton | **A reference environment, not a route.** It already reaches the main menu on this Mac. It gives Mac and Linux only, never iOS, and no source. Useful for running the oracle on the Mac. |
| Decompile the PC exe's gameplay code (`.trace` and relocated `.impdata` functions) | **Primary analysis.** The section 12 checks pass on my exe. |
| Hook-and-replace in the PC exe (Track B) | **The oracle.** It proves each subsystem I write behaves like the original, inside the real game. |
| **New portable engine host that loads my game data (Track C)** | **The route to every platform.** The OpenRCT2 and OpenMW model. Starts now. |
| Decompile the PS4 eboot | **Cross-check, already dumped and matched once** (section 8). Use it when a PC function stays unclear, and for the platform comparison of file formats. |
| PES 2020 and PES 2015 builds | **Oracles.** PES 2020 for plaintext constants and logic. PES 2015 for RTTI class names. |
| FL_2026.exe (Football Life 2026) | **A related build with a large existing map.** Match it against my exe to carry FootballLife's addresses over (section 8). |

Three tracks run in parallel:

- **Track A, data:** formats, databases, leagues, teams, kits, stadiums.
- **Track B, oracle:** decompile, name, reimplement, hook into the PC game, verify.
- **Track C, portable host:** my own engine on Mac first, then other platforms after the Mac version is playable, reading the formats from Track A and running the subsystems from Track B.

## 4. Repository layout

The layout as it is on 2026-11-20. Folders marked *planned* do not exist yet; create them when the first file needs them.

```
pes2021/
  private-reference/        # derived from Konami binaries; never committed (gitignored)
    pc/                     # exe hashes, version notes, Ghidra databases
    probeNN/                # VM runtime probes: cdb logs and EditData dumps
    pesdb-*/                # decoded pesdb tables
    aoba/  keys/  ext/      # community text, decoded keys, external reference
    remediation/            # audit baselines (audit5_c2.*) and refactor verification
  db/
    functions.sqlite        # the naming database (section 7), rebuilt from seeds; never committed
    seeds/                  # name rows with source + confidence: functions, data/, structs/, skip/, ports/
    sigs.tsv                # byte signatures for finding names in other builds
  src/                      # my code only
    engine/                 # platform-free engine core (no OS, no game addresses)
      vfs/                  # virtual file system over my installed data
      formats/              # readers: cpk, ftex, pesdb ...
    game/                   # portable game logic, shared by Track B and Track C
      referee/  competition/  match/  ml/  team/  transfer/
    platform/               # the only place OS APIs and game addresses appear
      sdl/                  # host window, input, GPU device
      pc/                   # readers of the installed PC game: exe tables, EditData, PE reads
      *_cli.cpp             # headless command-line front ends
    tools/                  # my scripts and analysis tools
    hooks/                  # planned: Track B Windows DLL and game-struct adapters
  tests/
    engine/  game/          # Mac-side tests (ctest)
    behaviour/              # recorded real inputs and outputs from the PC game, cdb scripts
    golden/                 # format golden files (hashes of decoded output, not the data)
  docs/                     # dated investigation and audit notes, todo.md, the dashboard
  logs/                     # captures, with exe hash + date + command in the header; never committed
  FINDINGS.md               # running notebook (keep corrections and retractions)
  RE-INVENTORY.md           # community addresses
  <third-party folders>     # sider7-master, pes-file-tools-master, pes-gani-master and others sit
                            # untracked at the top level: read-only reference, licence per folder
```

Rules:

- Anything derived from a Konami binary lives under `private-reference/` or `db/`.
- Anything I wrote lives under `src/`.
- Other people's code stays in its own untracked top-level folder and is read, not copied, unless its licence allows it.
- Game data is never copied into the repo. The host is pointed at my install directory.

## 5. Phase 0: pinned versions (done 2026-11-02)

| Item | Value |
|---|---|
| Exe | `PES2021.exe`, 458,739,200 bytes |
| SHA-256 (clean) | `58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9` |
| PE timestamp | `0x5F5ED4BF` (2020-09-14) |
| Version | 1.01. Matches all 42 "old" bytes of Sider's `pes2021.1.01.00.cmp`, none of the "new" ones, so it is **unpatched** |
| Sections | `.trace` at `0x140001000`, 0x252D800 bytes. `.data` file-backed to `0x1436CF800`, uninitialised after. `.impdata` at `0x143D14000`, 0x17C3D94F bytes (398 MB) |
| IDA database | already exists beside the exe (`PES2021.exe.id0` and related). Move to `private-reference/pc/` |

To do:

1. When Sider's patcher is run, record the **patched hash** too. One database per hash, and say which one each capture used.
2. Keep a PES 2020 image (constants oracle) and, if possible, a PES 2015 build (RTTI).
3. Get FL_2026.exe onto this machine and record its hash (section 8).
4. Confirm CrossOver runs the original with Sider loaded, so the oracle runs on the Mac. The Windows VM stays the reference for debugger and hardware-breakpoint work.

## 6. Section layout notes (carried from v2, confirmed)

- `.trace` holds the game code.
- `.impdata` is mostly protector material and **is not analysed wholesale**. It also holds ordinary functions that the protector moved out of `.trace` byte for byte, reached through 5-byte `jmp` stubs. Both Aoba's research (referee scoring) and FootballLife (a regulation search loop) found these independently. On my exe, `ScoreToSeverity` `0x1405B6800` and `GetFoulThresholds` `0x1405B82E0` are such stubs.
- **Every tool that walks code must follow those stubs into `.impdata`.** FootballLife had a crash because its tools walked only `.trace` and missed an `.impdata` copy of a search loop.
- A hit for a constant inside `.impdata` counts only if a straight decode forward from a stub target reaches it. A four-byte value turns up by chance in 398 MB.
- `.data` has an uninitialised tail. Addresses there (such as `gMatchContext` `0x1436F3DC8`) read zero statically. Use live memory.

## 7. Track B, part 1: discovery, seed names and the naming database

### 7.1 Function discovery

`.pdata` is not a function list. MSVC omits leaf functions. In my cross-check, 37.3% of direct call targets in a 3,000-function `.trace` sample had no `.pdata` entry.

1. Run the call-target sweep (`tools/extra_funcs.py`) over `.trace`, **then follow every `jmp` stub into `.impdata` and sweep from those targets too**.
2. Import the recovered starts into the decompiler.
3. Treat `jmp` targets inside `.trace` as tail calls, not new entries, unless they are stubs into `.impdata`.
4. Re-run after any change to the function set.

### 7.2 Seed names (all `probable`)

- **Aoba's named functions** and tables (as in v2: `CheckStyleBitmask` `0x1408CB0B0`, `CheckStyleAtPosition` `0x140A64030`, `CardDecisionEngine` `0x1405B7470`, `IsDOGSO` `0x1405B7390`, `ScoreToSeverity` `0x1405B6800`, `GetFoulThresholds` `0x1405B82E0`, `StatModifierPipeline` `0x14092AF10`, `EvaluateFatigueThreshold` `0x140512CD0`, `GetPlayerData` `0x140A48A10`, `GetTeamData` `0x140A48A30`, the AI action table `off_1434A4D50`, action properties `dword_1426484F0`, position compatibility `0x142613D20`, `gMatchContext` `0x1436F3DC8`).
- **FootballLife's research and my `RE-INVENTORY.md`.** These cover competition registration, the season builder, the fixture generator, the regulation parser, the edit-block layout, promotion and relegation, and club slots. **They are addresses in FL_2026.exe, not my exe.** Import them into `db/seeds/` tagged `source=footballlife, build=fl2026`. Do not apply them to my exe until section 8 carries them over.
- Debug strings in `.rdata`. The wiki's string addresses are the operand address of the referencing instruction. Resolve to the literal.
- Library code (CRT, STL, zlib, CRI): mark `library` and skip.
- PES 2015 RTTI names, only where structure and strings justify the match.

### 7.3 The naming database

As in v2. One row per function:

```
id, pc_addr, fl2026_addr, ps4_addr, pes2020_addr, pes2015_addr, name, summary, signature,
subsystem, callers, callees,
confidence   -- confirmed | probable | guess
evidence     -- JSON: strings, constants, class names, behaviour log refs
source       -- aoba | footballlife | rtti | string | cross-build | ai | manual
verified_by  -- behaviour test id or null
port_status  -- not started | named | reimplemented | verified | in host
fidelity     -- exact | behavioural | free   (section 10.4)
updated
```

Rules as in v2: `guess` and `probable` names are never ground truth for callers; promote to `confirmed` only with a behaviour check or a hard anchor; never overwrite `confirmed` without a note; apply names to the decompiler by script; record failed wiki addresses.

### 7.4 Constants: decode, do not guess

Some globals are XOR-obfuscated. On my exe the raw dword at `0x1482B3DC4` is `0xC749DAD1`, and `0xC749DAD1 ^ 0xC749DAD4 = 5` (the WAIT_TIMER minimum). Record raw and decoded values, cross-check against PES 2020, and verify at run time when the value matters.

### 7.5 AI naming procedure

As in v2: bottom-up order; give evidence, not just code; required output per function (name, summary, inputs and outputs, side effects, confidence, evidence); review 10 to 20 percent of each batch; `Subsystem_Class_Method` names; unknowns stay `sub_<addr>`.

Known layouts to start from, kept apart because they are **three different representations of a player**:

- the runtime player data block, 296 bytes, playing-style bitmask at `+0x48` (Aoba),
- the `Player.bin` record on disk, 312 bytes (FootballLife `player-record.md`),
- the edit-block player entry, stride 380 (`0x17C`) (FootballLife, FL_2026.exe).

## 8. Track B, part 2: cross-build matching

1. **My exe to FL_2026.exe first.** It is the cheapest high-value check in the project. Diff the two `.trace` sections. If they are identical apart from FootballLife's byte patches, every FootballLife address carries over at once. If not, match by function bytes and call graph, and carry over only what matches.
2. **My exe to PES 2020** for constants and logic. Aoba lists anchors (for example `CardDecisionEngine` is `sub_146002AD0` there).
3. **My exe to PES 2015** for class names (RTTI).
4. **PS4: already done once in pesrecomp.** `data/ps4/eboot.bin` is dumped, and `tools/engine_match.py` matched 185,555 Windows functions against 118,530 PS4 ones: 9,206 matched, 4,260 ambiguous (`analysis/PS4_MATCH_RESULTS.md`). The scorer needs a shared string, so it only reaches the 11% of functions that reference one. Treat every pair as `guess` until checked; use the 204 pairs scoring 0.85 or more first.
5. Store every match with its method in `matches.sqlite`. Fuzzy matches are `guess`. Reject matches that conflict with a `confirmed` name.

## 9. Track B, part 3: hooks and behaviour checks on the PC game

### 9.1 Loading my code into the game

Settled by reading Sider's source and FootballLife:

- Sider's patcher changes 42 bytes of the exe file (six in `.trace` at `0x1415CFCF1`, plus a small stub) so the game loads `sider.dll` after its window is created. Running the patcher again removes the change.
- Sider's Lua runs on LuaJIT with `ffi`, so a Lua module can call `VirtualProtect` and `LoadLibraryA`.
- **My hook DLL is loaded from a small Sider Lua module**, the way FootballLife loads `fl26join.dll` (`sider/fl26joindll.lua`). I do not write my own injector.

### 9.2 Hook rules

1. A function table keyed by my names: byte pattern, resolved address, signature, replacement or wrapper.
2. **Patterns must match exactly once, or the DLL fails loudly.** Sider accepts the first match and does not check for a second. Do not copy that.
3. **Stay off Sider's bytes.** Sider looks up about 48 hook points and, at most of them, overwrites 12 or more bytes inside a function (`mov rax, imm64` then `call rax` or `jmp rax`). After Sider starts, read its log for each hook address and record them in `db/` as off-limits.
4. My hooks are trampolines at function entry (MinHook or my own), not mid-function patches.
5. Anything not replaced falls back to the original.
6. **The DLL contains adapters, not logic.** An adapter converts the game's structs to my portable types, calls `src/game/`, and converts the result back (section 10.2).

### 9.3 Sider as reference

`sider7-master/` (top-level, untracked) ships no source licence file; its `doc/license.txt` covers redistributing the program unmodified. User decision 2026-12-01: the author told the user privately that it should be treated as MIT and may be used freely. Until a written grant (a LICENSE file upstream, or the author's message saved under `private-reference/licences/`) exists, copied code carries an attribution comment naming sider and the author's MIT intent, and anything published that contains it waits for that written grant. Its documented Lua API is the reference for the Lua compatibility tier (18.5).

### 9.4 Behaviour verification

As in v2: hook at entry and exit and log arguments, return values and memory touched; build `tests/behaviour/` cases from recorded inputs and outputs; `confirmed` only after matching behaviour; prefer hit-count probes; repeat important captures; log exe hash, date, command and filter.

**New:** every recorded case is replayed against the portable C++ in `src/game/` on the Mac, without the game. That is how a subsystem moves from "verified on PC" to "verified in host" (section 10.5).

### 9.5 Pilot: referee and card system

Unchanged from v2 except that the C++ goes in `src/game/referee/` and must build on macOS as well as Windows.

Chain (all `probable`): `LiveJudge` `0x14050E4A0` → `CardDecisionEngine` `0x1405B7470`, which uses `IsDOGSO` `0x1405B7390`, the foul scorers (`0x1405B6970`, `0x1405B7200`, `0x1405B6D40`), `ScoreToSeverity` `0x1405B6800` and `GetFoulThresholds` `0x1405B82E0`, then `CardEventPackager` `0x1405B8000`. Thresholds reported: T1=40, T2=80, T3=110 outside the penalty area.

Steps: name every function with evidence; check the constants against PES 2020; write portable C++; hook the entry point and run both side by side on identical foul inputs; replace and play full matches; replay the recorded cases on the Mac; only then promote to `confirmed`.

### 9.6 Second pilot: competition registration

Start this once section 8 has carried FootballLife's addresses over. It is closer to my league goals, and FootballLife has mapped it:

- the season builder and `register_all`,
- the fixture generator and its branches by competition kind,
- the regulation record parser,
- promotion and relegation at season end.

FootballLife shows why data alone cannot add competitions: the list of competition ids that register during a season is a table compiled into the exe. In the portable engine that table becomes data I own.

## 10. Track C: the portable engine host

### 10.1 Platform choices

| Need | Choice |
|---|---|
| Language and build | C++20, CMake. One source tree for every target |
| Windows, input, audio device, GPU | **SDL3**, including its GPU API (Metal on Apple, Vulkan on Android and Linux, Direct3D 12 on Windows). One render backend to write, not three |
| Shaders | Written once, cross-compiled per backend (SDL_shadercross or SPIRV-Cross) |
| Scripting for mods | Plain Lua 5.4 interpreter. iOS forbids JIT, so no LuaJIT in portable code |
| Platform order | **macOS now**; Windows, Linux, iOS/iPadOS and Android after playable Mac release |
| Builds | **macOS only is mandatory now**; optional inexpensive cross-platform compile checks do not block Mac milestones |

### 10.2 Layering

```
host            the executable for each platform
  ui            the original PES 2021 menu runtime, reconstructed (AFP resources, flow interpreter, menu behaviour); mandatory, see 10.6
  modes         league, cup, Master League, exhibition
  match         the 60 Hz match simulation, deterministic and headless-capable
  game/*        referee, competition, stats, AI ... (shared with Track B)
  anim render audio input
  formats       cpk ftex fmdl gani uniparam pesdb ...
  vfs core
platform        SDL3 plus tiny per-OS shims
```

Rules:

1. **`src/game/` and `src/engine/` never include a platform header**, never use a Windows type, and never hold a raw game address.
2. **My own types, not the game's memory layout.** Game structs exist only inside `src/hooks/` adapters. The portable code defines its own `Player`, `Team`, `Foul`, `Regulation` and so on.
3. **The match simulation runs at a fixed 60 Hz and is deterministic**, separate from rendering. FootballLife notes the original simulation is tied to 60 fps. A deterministic simulation can run headless, which is what makes replaying PC recordings on the Mac possible.
4. **No game data in the repo.** The host takes my install path, mounts the CPKs through the VFS, and reads everything from there. On iPad the data is copied onto the device by me, outside the app bundle.

### 10.3 Data formats (shared with Track A)

| Format | Starting point | Status |
|---|---|---|
| CPK (CRI archive) | `pes-file-tools` `cpk.py`, `crilayla.py` | Readable in Python. Port to C++ from my own understanding; no licence file found for that repo |
| FPK, fsop, zlib wrappers | `pes-file-tools` | Same |
| ftex textures | `pes-file-tools` `ftex.py` | Same. Check on PS4 whether textures are tiled |
| uniparam (kits) | `pes-file-tools` `uniparam.py` | Same |
| gani animation in `.mtar` | `pes-gani` (MIT) | Decodes 4,389 clips, 20-bone rig, Fox `StrCode32` names |
| pesdb tables (`Player.bin`, `Team.bin`, `Competition*.bin` ...) | FootballLife `pesdb.py` and research docs (MIT) | Player record documented. Others partly |
| fmdl models | pt-pc `docs/formats/` (P.T., same engine family), community notes | **New work.** Needed before anything shows on screen |
| Audio banks (CRI) | none yet | New work. Later |
| Stadium and scene data | none yet | New work. Later |

Every reader gets golden tests in `tests/golden/`: decode my file, hash the decoded output, commit the hash, never the data.

### 10.4 Fidelity tiers

Decide per subsystem before writing it, and record it in the database:

| Tier | Meaning | Examples | Check |
|---|---|---|---|
| **exact** | Same outputs as the original for the same inputs | referee thresholds and card decisions, competition rules, fixtures, promotion and relegation, stat modifiers | recorded PC cases replay with identical results |
| **behavioural** | Same distributions and feel, not identical frame by frame | player AI, positioning, match flow, physics feel | statistical comparison over many recorded matches |
| **approximate** | Calibrated against original-game observations because the rule is not yet read; never described as exact | the transfer model, the winter-switch tables before D4 | metric comparison against captures, flagged in code and in the inventory |
| **free** | My own design, matching only the data | the render backend, audio mixing, camera, platform services | none against the original |
| **unimplemented** | Not present; reached paths raise an explicit issue or are listed as obligations | owner objectives before B7, news (S1d) | tracked in the inventory, never silently substituted |

These five terms are the project vocabulary (port rows use `exact`, `behavioural`, `free`; `approximate` and `unimplemented` are recorded in the inventory and code comments until the port table gains them). Evidence levels are separate from tiers: static read, oracle equivalence, independent capture, chained replay, multi-season verification (`CLAUDE.md`, verification discipline).

The original menus are not in the free tier: their resources, layouts, flow and navigation are reproduced from the user's game files (10.6). Only the rasterisation backend underneath them is free.

Without this, the project tries to clone the renderer exactly and never ships.

### 10.5 How a subsystem moves through the tracks

```
named (Track B)  ->  portable C++ in src/game  ->  hooked into the PC game, verified
      ->  recorded cases replay on the Mac  ->  wired into the host  ->  in host
```

`port_status` in the database tracks this. "Percentage of the game in the host" is the number to watch.


### 10.6 The original UI runtime (mandatory deliverable; owner decision 2026-11-28)

Rendering the original PES 2021 menus is a required deliverable. It is not an optional reader, and the project does not replace the original menus with its own. Architecture:

- Reconstruct the original AFP UI runtime and its resource formats (`common/menu/**/*.bin` packages, `*_fnt.bin` fonts, `.usm` movies; inventory in `private-reference/ui/inventory-2026-11-27.md`).
- Load the original menu layouts, textures, fonts, animations and localisation from the user's own game files through the VFS. Nothing original is embedded in the repo or a distribution.
- Reconstruct the original JSON flow interpreter (`common/script/flow/`) and the C++ menu behaviour where the screens need it.
- Preserve the original resource paths, and investigate CPK patch priority and Sider LiveCPK compatibility. Resource compatibility is reported separately from executable-hook and scripting compatibility, and no compatibility is claimed until tested.
- Support custom AFP resources and flow definitions without recompilation, with documented extension APIs for modders, including teams such as SmokePatch.
- Keep the UI runtime portable (`src/engine` / `src/game` rules, no platform headers) and independent of the simulation core: the UI reads and drives game state through an interface, and the simulation runs headless without it.
- Vanilla fidelity by default: with no mods enabled, the screens, flow and navigation are the original's.
- **No assumed semantics.** AFP and flow-JSON meanings are recorded only once verified (`confirmed | probable | guess`, as everywhere else). Resemblance to Flash/SWF or another format is a lead, not a specification.

Milestones: 9b renders one complete original menu screen from the supplied resources; 9c adds its navigation and input (section 15). UI research may run in parallel with Master League work or later; it does not displace the constructor's priority. **[superseded in part, 2026-11-29]**
- UI research proceeds by sequential task switching in the primary session, not by parallel agents.
- The AS3 frame-script runtime (AVM2 bytecode; UI day 4 and day 5 reports) must be scoped early, before further screens: which opcodes, classes and natives the menus use, and an interpreter or a reimplementation. Status and next steps are in `docs/session-handoff.md`.

## 11. Track A: data mods and formats

1. Learn the existing pipeline: option files and edit data, CPK and DpFileList, Sider LiveCPK, ftex and fmdl tools, save decryption.
2. Document the database tables that define competitions, leagues, teams and fixtures in `db/structs/`, starting from FootballLife's research.
3. Prototype a new league as data on PC first. FootballLife's Mod Studio already does this for Football Life 2026; read how before building my own.
4. Every format I document feeds a reader in `src/engine/formats/` (section 10.3).
5. **Platform comparison (optional, needs the PS4 dump):** extract the same ftex, a shader and a CRI audio bank from PS4 and PC CPKs. Record tiling, keys and naming differences. Currently unverified.

## 12. Verification checklist for community research

Results on my exe (`58964c5a…`) on 2026-11-02, static only:

| Check | Result |
|---|---|
| Obfuscated constant at `0x1482B3DC4` | raw `0xC749DAD1`, decoded 5. **Pass** |
| Direct calls to `CheckStyleAtPosition` `0x140A64030` | 216. **Pass** (distinct caller count not checked) |
| Callers of `CheckPlayingStyle` `0x1405C0F00` | 13. **Pass** |
| Prologues of `IsDOGSO`, `CardDecisionEngine`, `LiveJudge`, `CheckStyleAtPosition` | ordinary. **Pass** |
| `ScoreToSeverity`, `GetFoulThresholds` | 5-byte `jmp` stubs into `.impdata`. Consistent with "relocated" |
| Position-compatibility bytes at `0x142613D20` | `0000180000d0000000000700003c0000`. **No reference to compare yet** |
| Surviving debug strings in `.rdata` | **Not checked** |
| Relocated functions start on `.pdata` entries with ordinary prologues | **Not checked** (stub targets not yet decoded) |

Finish the three open rows before trusting the referee chain. If any check fails, the build differs: stop and re-pin. Starting scripts: `tools/verify_aoba.py`, `verify_strings.py`, `verify_census.py`, `aoba_xref.py`, `aoba_symbols.py`.

## 13. pesrecomp: what happened and what to keep

**What happened (2026-10-13 to 2026-11-02).** 218 commits and 142 GB on disk, almost all aimed at booting the recompiled exe from its entry point. In the latest clean run, 18,997 of 22,518 blocks were in `.impdata`, and game code reached 438 distinct `.trace` blocks, fewer than an earlier baseline of 482. The setbacks follow from the route: stale lifts of pages the protector rewrites at run time, faults on writes to code pages, data lifted as code, retry loops inflating block counts, and two kernel panics from parallel builds. None of the commits touched gameplay, the referee chain or leagues.

**Decision.** The boot lane is stopped under rule 1. `analysis/TODO.md`'s "boot first" goal is superseded by this guide. The lift corpus, runner and build outputs are frozen in place: not deleted, not extended.

**Keep and carry over:**

- the working rules: a `Confidence:` line in every record, contract tests that are checked against deliberate failures, retractions kept with reasons, measured numbers in every commit;
- `src/recon/`: 21 small reconstructions with 51 comparison tests. They are startup and engine plumbing, not gameplay; use them as examples of the record format;
- static analysis tools for section 7 and section 12: `pe_model.py`, `extra_funcs.py`, `census_blocks.py`, `aoba_symbols.py`, `aoba_xref.py`, `verify_aoba.py`, `verify_strings.py`, `verify_census.py`, `verify_impdata_addr.py`;
- the Ghidra project and its export (`out/ghidra/`, 188,117 function rows) and `ghidra_import.py` / `ghidra_query.py`. Check which exe hash it was built from before relying on it;
- the cross-build matcher, its feature files (`out/features/`) and the PS4 eboot (section 8);
- the hardware-breakpoint probes (`tools/hw_*.py`, `count_probe.py`) for section 9.4 hit counts and value captures on the Windows VM;
- the reconstruction record format, `recon_ab.py`, `recon_golden.py` and `tests/recon_contract.py`, as the template for `tests/behaviour/`;
- `docs/AOBA-CROSSCHECK.md` and the text copy of Aoba's research;
- as reference only: the runtime's Windows API stubs (`runtime/src/hle_*.cpp`) show which OS services the game uses, which helps when writing `src/platform/`.

Not carried over: the lift corpus and runner (`build/`, most of `out/`, about 105 GB), the boot-state memory dumps in `local/` (32 GB), and the boot-lane analyses.

## 14. Tooling lessons

As in v2, plus:

- Compare on values and counts at an address, not positional visit numbers.
- A hardware dump at the exact instruction settles an argument that reading cannot.
- Every fixed tooling bug gets a regression test that fails on the old code and passes on the new.
- CDB counters: initialise them and use explicit decimal (`0n308`).
- Do not pipe a producer into `head`.
- Retractions stay in the notebook.
- Absence of an interior address from a block-start trace does not mean the instruction was skipped.
- **Distinct coverage of game code is a progress metric; total block counts are not.**
- **Tools that walk code must follow stubs into `.impdata`.**
- **Never lift or analyse relocated pages from the file image when the question is about run time.** The protector rewrites them.
- **Builds: `-j2` on this Mac.**
- **For Track C, a test that runs on the Mac without the game is worth more than one that needs the Windows VM.**

## 15. Milestones

| # | Track | Milestone | Done when |
|---|---|---|---|
| 1 | B | Setup | Exe pinned (done), section 12 fully passes, PES 2020 image available, game runs with Sider and logging |
| 2 | C | Host skeleton | SDL3 window, input and a cleared screen on macOS, from one CMake tree |
| 3 | B | FL_2026 match | `.trace` diff done, FootballLife addresses carried over or rejected with reasons |
| 4 | A/C | First data on screen | VFS mounts my CPKs; a C++ ftex reader shows a kit texture on Mac; golden tests pass |
| 5 | B | Seeds and discovery | Call-target sweep (including `.impdata` stubs) merged; Aoba and FootballLife names imported as `probable` |
| 6 | B | First hook | One referee function in portable C++, hooked into the PC game, behaviour test passes |
| 7 | C | First logic in host | The same referee code replays recorded PC cases on the Mac, headless, with identical decisions |
| 8 | A/C | Database in host | Players, teams and competitions load from my `pesdb` files into my own types |
| 9 | B/C | Competition engine | Season builder and fixture generator reimplemented, verified on PC, generating a full season headless on the Mac |
| 9a | C | Mac Master League UI (new in v4) | Through the original menus (10.6): start a new career from installed data, choose any supported club/league, manage squad, transfers and contracts, view fixtures and tables, advance seasons and save/load without a captured save or Windows VM |
| 9b | C | First original menu screen (2026-11-28) | One complete original menu screen rendered on Mac from the user's game resources (layout, textures, fonts, text) by the reconstructed AFP runtime |
| 9c | C | Original menu navigation (2026-11-28) | That screen's navigation and input working through the reconstructed flow, reaching the next screen |
| 10 | C | Models and animation | fmdl reader and gani playback: a player model running a clip on Mac |
| 11 | C | First kick-about | Pitch, ball and 22 players in the host with the 60 Hz simulation, my own simple AI (`free`/`behavioural` tier) |
| 12 | B/C | Match logic | Referee, stats and fatigue from verified subsystems running inside the host's matches |
| 13 | C | More platforms | **Deferred:** Windows, Linux, iOS/iPadOS and Android builds pass equivalent headless tests after Mac gameplay |
| 14 | all | Expand | Further subsystems move to "in host"; percentage tracked |

**v4 execution order:** Step 8 refactor (done 2026-11-20) → complete milestone 8 → milestones 9b and 9c (first original menu screen, then its navigation) → milestone 9a (Master League through the original menus) → milestone 10 → milestones 6 and 7 → milestones 11–12 (Mac on-pitch gameplay) → milestone 13 (ports). Milestones 6 and 7 may start earlier when convenient, but they gate milestones 11 and 12, not the UI. Finish other reference/discovery tasks as needed, without turning them into open-ended blockers.

### 15.1 Historical status on 2026-11-18 (see current v4 status in section 18)

Evidence is in the FINDINGS.md entries named in each row.

| # | Status |
|---|---|
| 1 | Mostly met. Section 12 has 7 of 8 rows passing and none failed (FINDINGS 2026-11-02). The PES 2020 exe is used as a read-only cross-reference (2026-11-03). |
| 2 | macOS half met: SDL3 window with a GPU clear. iPad half blocked at the iOS simulator build (2026-11-02). |
| 3 | Partial. FL_2026.exe is not available; the carry-over check ran without it (2026-11-02). |
| 4 | Met on macOS: a kit texture through our VFS and ftex reader (2026-11-03). iPad not done. |
| 5 | Met for the seeds. 708 cited addresses, 0 gaps (`names_cover_findings`). |
| 6 | Not met. The referee severity and thresholds are ported to C++ with a sweep test (2026-11-02), but nothing is hooked into the PC game. |
| 7 | Not met. |
| 8 | Format level only: pesdb tables load through the VFS (2026-11-03). The Master League model loads its world from EditData dumps instead. |
| 9 | Met and extended by the Master League phase (15.2). |
| 10 to 14 | Not started. |

### 15.2 The Master League phase (from 2026-11-04)

Since 4 November the work has been a headless Master League model in `src/game/ml/` and `src/game/transfer/` (Track C), checked against runtime probes on the Windows VM (Track B, cdb hardware breakpoints and EditData dumps; scripts in `tests/behaviour/cdb/`, data in `private-reference/probeNN/`). It covers the season build, fixtures, every competition the ML plays, development, retirement and regens, renewals, finances, player events and CPU transfers.

Decisions that change this guide:
- **Fidelity (2026-11-16).** Exact where the algorithm was read and ported, behaviourally faithful where exact reconstruction costs too much (CPU transfers first), and labelled approximations elsewhere. Draw-for-draw synchronisation of a whole season is no longer required; the exact replay tests stay. The `fidelity` column of `db/seeds/ports/` records the level.
- **Report levels (2026-11-17).** Every result states one of: verified game algorithm (read and ported), matches observed game behaviour (dumps or logs), or only passes our tests. A passing ctest is never evidence of game fidelity.
- **Accuracy first (2026-11-18).** The model does not add behaviour the game lacks. The game's CPU clubs have no money, so CPU fees and budgets are our own option, off by default (`ml::World::cpu_club_budgets`).
- **Remote (2026-11-03).** This repo is pushed to its private backup remote only (CLAUDE.md).

Audit and stress tools: `ml_audit_test` (`PES_AUDIT_*` variables), `src/tools/stress_report.py`, and `docs/ml-audit-2026-11-16.md`. The current work list is `docs/todo.md`.

## 16. Open questions

1. ~~How does Sider inject and find its hook points?~~ Answered (section 9.1).
2. ~~Does my exe match the community research build?~~ Mostly answered: three section 12 rows remain.
3. Is FL_2026.exe's `.trace` identical to mine apart from patches? (section 8)
4. Which pt-pc format documents apply to PES fmdl unchanged?
5. ~~Is the PS4 dump worth doing?~~ Already done (section 8). Open: how precise are the 9,206 matches?
6. Which other relocated functions sit in `.impdata`, and does the stub-following sweep find them all?
7. What licence, if any, covers `pes-file-tools`? Until known, reference only.
8. How faithful must the match AI be? Decide the tier before starting it.
9. **Deferred:** how data reaches iOS/iPadOS (Files import or desktop sync) when mobile porting begins.

## 17. How the AI should report progress

- Lead with what changed, then evidence, then what is still unverified.
- Separate **confirmed**, **probable** and **guess** in every summary.
- When a hypothesis is replaced, record both the old claim and why it fell.
- Propose the next smallest falsifiable check, not a large new investigation.
- **Say which track a piece of work belongs to, and whether it moved anything closer to running in the host.**


## 18. v4 status and immediate execution plan (2026-11-20)

**This section supersedes historical platform and priority requirements above.** Preserve the technical investigations and provenance from v3, but use these acceptance gates for new work.

| Milestone | v4 status | Remaining acceptance requirement |
|---|---|---|
| 1 — Setup | Mostly met | Finish outstanding reference verification if needed |
| 2 — Host skeleton | Mac demonstrated | Confirm clean Mac build and input; iPad no longer required |
| 3 — Football Life matching | Partial/blocked | Obtain FL_2026 executable if useful; do not block Mac UI on this alone |
| 4 — Texture on screen | Mac demonstrated | Keep golden tests; iPad no longer required |
| 5 — Naming | Substantial | 1,141/1,141 *cited* addresses covered, zero gaps (2026-11-29); not full executable coverage |
| 6 — First live referee hook | **Not met** | Original PC game runs portable C++ replacement with matching decisions; gates milestones 11–12 |
| 7 — Portable referee replay | **Partial** | Same C++ reproduces recorded original-game decisions on Mac, including edge cases; gates milestones 11–12 |
| 8 — Database in host | **Met for tested careers**: constructor K1–K9 done (K9 closed 2026-11-28: both start types, eleven reference careers exact; residuals K9-R1..R9 in docs/s1b-inventory-2026-11-28.md). S1b (daily and seasonal loop) in progress; baseline **C4** (2026-11-29) | Constructor complete for tested scope (K1-K9; the old "remaining constructor-completion programme" list is **[superseded]**: plan sections 35-37). Open: K9 residuals and S1b batches (`docs/s1b-triage-2026-11-29.md`); runtime World components and save/load (`docs/session-handoff.md` section 4) |
| 9 — Competition engine | **Substantially implemented** | Continue targeted original-game comparison; record unresolved discrepancies |
| 9a — Mac ML management UI | **Not started** | Playable career management loop on Mac through the original menus (10.6) |
| 9b — First original menu screen | **In progress** (2026-11-29: AFP placement, frame labels, WFNT text, compositor; main-menu background and first icon row render; reference screenshots taken) | One complete original screen rendered from supplied resources; AS3 runtime scoping first (10.6) |
| 9c — Original menu navigation | Not started | Navigation and input on that screen |
| 10 — Models/animation | Not started | Render animated player on Mac. Milestones 10-12 (stage ME) need detailed subsystem planning before implementation, deferred until that phase |
| 11 — First kick-about | Not started | Pitch, ball, 22 players, deterministic 60 Hz Mac simulation |
| 12 — Integrated match logic | Not started | Referee, stats, fatigue and related systems in host matches |
| 13 — Other platforms | **Deferred** | Windows, Linux, iOS/iPadOS, Android after Mac game works |
| 14 — Expand | In progress | ML contracts, transfers, loans, finance, development, retirement, regens and competitions |

### 18.1 Step 8 (done 2026-11-20)

Step 8 was architectural maintenance within milestones 9 and 14, not a numbered milestone. It finished at commit `094e81e`.

- `src/game/ml/ml_day.cpp` went from **3,192 lines** to **675**. `run_day()` is now orchestration; the work lives in `user_finance.cpp`, `world_calendar.cpp`, `season_switch.cpp`, `winter_switch.cpp`, `player_moves.cpp`, `competition_rules.cpp` (523 lines) and `day_competitions.cpp` (about 1,120 lines). Shared helpers and the reference-only `DayCtx` are in `ml_day_internal.h`.
- Final check: clean rebuild with **0 warnings**, **62/62 tests** with no skips, naming **722/722 cited addresses and 0 gaps**, and the five-season metrics TSV, state TSV and audit log byte-identical to the **C2** baseline. `ml_day.h` is unchanged.
- `docs/engineering-audit-2026-11-18.md` maps the code to its files. Dated docs before that keep their pre-split `ml_day.cpp` line numbers and say so.
- Left as found, by decision: three identical copies of `rating_of` (`ml_day.cpp`, `rating_metrics.cpp`, `transfer_metrics.cpp`) and two equivalent `set_rules` (`competition_rules.cpp`, `season_build.cpp`).
- Never modify an audit baseline to hide a regression. **[superseded: baseline]** C2 was followed by C3 and C4 (2026-11-29), each after owner approval with earliest-divergence attribution. The current baseline and how to compare against it are in `docs/session-handoff.md`. Five-season byte equivalence demonstrates refactor stability **against that baseline**, not exact universal PES fidelity.
- Known differences remain separate work: January leavers/renewals, winter retirement timing, unidentified July RNG draws and qualifier differences, renewal overcount and squad-cap edge paths.

### 18.2 Gates

Gates A, D and E come before and with the Master League UI. Gates B and C come before milestones 11 and 12 (on-pitch play), not before the UI (owner decision, 2026-11-20).

**Gate A — Step 8: met 2026-11-20** (18.1). Clean Mac build; full test suite with no unexpected skips; C2 audit metrics, state and log byte-identical; zero naming gaps; reviewed commits.

**Gate B — Milestone 6, live referee hook (before milestone 11):** Pin original PC executable hash. Use a safe non-overlapping function-entry hook in a local/offline session, via the documented Sider adapter. Capture real inputs and outputs, route through portable `src/game/referee/`, demonstrate replacement and compare behaviour. Document failure handling and rollback. Do not interact with protector startup. If blocked, report it explicitly; do not silently claim completion.

**Gate C — Milestone 7, portable referee replay (before milestone 11):** Capture a provenance-labelled corpus of real referee inputs/outputs; replay the same portable implementation headlessly on Mac; cover boundary conditions and report exactly which inputs were recorded versus supplied. Passing generic unit tests alone does not meet this gate.

**Gate D — Milestone 8, host data:** Construct host-owned players, teams, competitions and a new Master League world from supported installed PES data via VFS. Normal career creation must not depend on a captured Liverpool snapshot. Record unsupported data or leagues rather than inventing support. Two parts:

1. **Exe tables (decided 2026-11-20).** Some Master League rules are not in any data file: rating and development tables, renewal years, the draw-pot slot tables, the kick-off table, calendar and duty dates and others (`MlTables`). `src/platform/pc/exe_tables.cpp` reads them from the user's installed `PES2021.exe` as a file on the Mac; the game is never run. `read_ml_tables` first checks that the file is the pinned exe (size and a 64-bit FNV-1a hash of the whole file; SHA-256 in FINDINGS section 1) and returns incomplete tables for any other exe, because every address belongs to that build. The values are never copied into `src/`. Later, when another platform or build needs them, a one-time extraction step may write them to a cache file in the user's own data folder, and the host would read that file instead.
2. **New-career construction.** How the game sets up a new Master League (starting budgets, contract lengths, youth pool, the first season's regulations and events) has never been read or captured. Read the career-start code statically, then check it against one fresh new-career EditData capture on the VM.
   - **Progress (2026-11-22).** The constructor plan is `docs/ml-constructor-plan-2026-11-20.md`.
     - K1–K5b are done: players, teams, squads, formations, entry table, the setup regulation table. `construct_world` assembles a hybrid World and declares every dump-sourced field.
     - K6a is done: the season-build split and the creation include vector.
     - K6b is done: the first BuildSeason's 60 stored entrant lists. They are exact in membership and order on probes 58 and 59, with the entrant draws replayed from S0 (plan section 23).
     - K6c is done: the whole creation BuildSeason (6,345 records, every regulation word, generator ending at the logged S1) is exact on probes 58 and 59 (plan section 24).
     - K6d is done: the step order and the venue default are read from code. The creation build is exact on a second club's career (probe 60, Argentine league) and on the constructed World of both careers (plan section 25).
     - K1 correction is done: the user-region inputs of the player population are read (plan section 26).
     - K6e is done: the build's fixture records, round lists and competition lists are derived from the World and exact on probes 58-60; the player discipline block is documented for S1 (plan section 27).
     - The S1 shortcut inventory is written (plan section 28: 119 items, 6 P0, 63 P1, 50 P2) and awaits review.
     - Next: S1 in the approved order, then K7.
     - **[superseded, 2026-11-29]** This progress list is historical. K7-K9 and S1a are done, and S1b is in progress (plan sections 30-39; execution state in `docs/session-handoff.md`).

**Gate E — Milestone 9a, Mac management UI:** The original menus (10.6; milestones 9b and 9c first) running on macOS: club/league selection for **all actually supported** data; career creation, squad, fixtures/results/tables, transfers/contracts, advancing days/seasons, save/load and reproducible state. Until milestone 11, simulated results are clearly identified as headless, not playable matches. Save/load uses the host's own versioned save format of `ml::World` plus the RNG state, not the game's EditData; loading a save must reproduce the same following days as never having saved.
**Gate E management lifecycle (user decision 2026-12-01):** the manager's jobs are part of the acceptance, each verified end to end (UI action, World state, the systems that read it, save/load, multi-season run) against an original-game capture of the same action:
- changing club (the manager's club job, EditData +0x1798AB0, read by `EditData_FindTeamByKind` kind 0: owner objectives, finance, squads, transfers, scouting);
- accepting a national-team job (+0x1798AB4, kind 1), the national duty calendar and squad, and resigning from it;
- managing a club and a national team at the same time (every system keeps reading the right job).
Status 2026-12-01: only the club job is modelled (`World::club_job`, B7a); every capture so far has no national job and no club change, so none of the three is verified. A system that meets an unmodelled job state reports it as unsupported.

### 18.2a Stage sequence after the constructor (2026-11-29)

The order is S1b, S1c, S1d, S2, UI, ME (definitions in plan section 38; triage in plan section 39).

S2, the architecture and quality audit, must cover the open items of `docs/engineering-audit-2026-11-18.md` sections 10.2-10.4, and also:
- duplicated CMake compilation: audit the sources compiled repeatedly across build and test targets (e.g. `exe_tables.cpp`, `editdata.cpp` in most test targets); move genuinely shared code into suitably scoped static libraries;
- CMake structure: split the monolithic `CMakeLists.txt` into subsystem-level definitions where that helps, with clear dependency boundaries; audit target dependencies, compile definitions, build configurations and redundant compilation;
- machine-specific defaults: absolute paths and PES_DATA / PES_PRIVATE defaults; the pesrecomp venv path (`PESRECOMP_PY` and the scripts' defaults); use portable discovery with configurable overrides;
- headless build support: build and test without SDL, display or game data where possible, with game-data tests clearly marked skipped; the simulation and verification targets must not depend on graphical or platform components they do not use;
- the refactor keeps the optimised verification workflow (`build-opt` -O2 -g with assertions, ccache, `gates.sh` with saved-state and step-trace comparison, baseline provenance) and byte-identical results; the build stays simple for new contributors;
- five-season idle-user verification: the audit with `PES_AUDIT_USER=idle` as a tracked run beside the CPU run;
- machine-readable progress reporting: inventory and port status as data that the dashboard and reports read, not prose only;
- `run_audit()` process-wide state, and one owner and one writer per persistent World component.

ME (milestones 10-12, with referee milestones 6 and 7 gating 11-12) requires a detailed subsystem plan before any implementation. That planning is deferred until the ME phase.

Gate E's requirements stand unchanged: a versioned native save format of `ml::World` plus the RNG state, and deterministic continuation (loading a save reproduces the same following days).

### 18.3 Mac-first portability contract

- C++20 and CMake remain canonical; SDL3 provides presentation, input and device abstraction.
- `src/game/` and `src/engine/` cannot include Apple frameworks, Windows headers, raw executable addresses or original-game memory structs.
- Fixed-step deterministic simulation must remain headless-capable and separate from rendering/UI.
- Original-game hooks and adapters belong under `src/hooks/`. The Windows VM is used only when the original executable must be inspected or hooked.
- Keep file handling, paths, threading, data representation and endian conversions portable. Platform-specific storage, graphics and packaging live in adapters.
- **Do not spend current milestones on iPad provisioning, iOS simulator errors, Android packaging or Linux/Windows graphics.** Revisit at milestone 13.
- Game data comes from the user's own installation. No proprietary Konami code, assets, game dumps or decompiler output are bundled or published. Reassess licences and provenance before any public release.

### 18.5 Fidelity policy (user decision 2026-12-01)

Goal: an independent, portable engine in the OpenMW / OpenRCT2 / OpenTTD mould that keeps PES 2021's identity and its modding ecosystem. Fidelity is judged in four dimensions:
- **A. On-pitch gameplay (highest):** movement, ball physics, animation selection, input, passing/shooting/dribbling, physical play, goalkeepers, tactical AI, attributes/skills/styles, refereeing, camera. Executable-derived, verified against controlled original-game comparisons; never a generic substitute.
- **B. Mod compatibility (highest), tracked in three tiers:** (1) assets and data: CPK/livecpk loading and override order, database and EditData formats, IDs, field semantics, resource paths (near-term); (2) Lua-level behaviour: Sider's documented API, events and callbacks, reimplemented in our engine; (3) executable patches and DLL hooks: not portable; replaced by documented interfaces where a use case needs it. Claim only demonstrated compatibility (verified / partial / migration needed / unsupported).
- **C. Functional (mandatory):** every player-facing feature and rule (Master League, competitions, contracts, transfers, scouting, development, jobs, objectives, finances, modes). Aggregate statistics never stand in for a missing feature.
- **D. Internal behaviour (flexible):** background systems (CPU transfer and scouting decisions, background development, retirement/regens, CPU finances, simulated results, bookkeeping) may end at validated behavioural equivalence.

Amendments that bind D:
1. Baselines: the current approved baseline (now C8) and the approval procedure stand unchanged.
2. RNG and execution order: where draw order is already exact it stays exact (it is the replay oracle that attributes regressions). It may be relaxed only for new work in a subsystem that has its own behavioural acceptance test, and the relaxation is recorded.
3. Behavioural acceptance is written down before the implementation, per subsystem: the captures, distributions, individual decisions and edge cases it must meet, and its response to modded inputs. No fitted constants, no universal percentage tolerances.
4. Before expensive reverse engineering of a background discrepancy, ask: player-facing? play experience? mod-facing? long-term simulation? shared state with another subsystem? worth the cost? If all no: document it in the inventory as deferred research and move on. A known original algorithm is still ported rather than replaced.

Existing verified work, tests and research stay; this changes the threshold for new investigation, not the quality bar. Progress reports lead with playable functionality, gameplay fidelity, mod compatibility, simulation health, engineering quality and platform support; reconstructed-function counts are secondary. Next safe integration boundary: one bounded, read-only engineering audit (building on `docs/engineering-audit-2026-11-18.md` and the S2 list; findings classed critical / near-term / S2 / optional, with source locations) and a roadmap reassessment (remaining S1b-S1d items classed functional / gameplay / mod / simulation-integrity / behavioural improvement / deferrable; critical path to playable Master League; a small match-engine feasibility spike), then development continues.

### 18.4 Reporting and stopping rules

For every change, report milestone/track, implementation scope, clean Mac build, regression tests, *separate* original-game evidence, remaining unknowns, commit and next smallest falsifiable check. Do not equate `ctest` with game fidelity. Do not weaken thresholds or regenerate baselines to mask failures. Stop and diagnose regressions before advancing. After gates A and D, prioritise an actual usable Mac experience over unbounded further reverse-engineering.
