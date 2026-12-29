# PES 2021 Personal Reverse-Engineering, Modding and Porting Workflow (v5)

**Version:** 5 (approved by the owner 2026-12-08). Replaces v4 for active use; v4 and v3 stay unchanged as history.
**Active product target:** macOS only.
**Platforms of the finished game (user, 2026-12-26):** Windows, macOS, Linux, Steam Deck, Android and iOS/iPadOS; others may follow (work on them deferred, section 18.3).
**Section numbers:** kept from v4 wherever the content survived, because `CLAUDE.md`, the plans and the seeds cite them (2, 7.5, 9.3, 10.4, 10.5, 17, 18.2a, 18.5). New material is added at the end of a section (7.6, 5.1, 10.7, 10.8, 18.6 to 18.11).

**Precedence (owner decision 2026-11-29, unchanged).**
1. The latest owner decisions and `CLAUDE.md` govern permanent rules: the protector rule, repository and publication policy, engineering standards, verification discipline, efficiency and delegation, operational limits, decompiler policy.
2. This guide governs architecture, tracks, milestones, gates and acceptance method.
3. `docs/session-handoff.md` governs the current execution state: branch, baseline, queue, open residuals, next actions. This guide never carries them.
4. Subsystem documents govern their own detail: `docs/ml-constructor-plan-2026-11-20.md` (stage definitions, sections 35-39), `docs/s1b-inventory-2026-11-28.md` and `docs/s1b-triage-2026-11-29.md` (S1b rows and batches), `docs/ml-career-lifecycle-plan.md` (S1d and S1e), `docs/t7-promotion-assessment-2026-12-05.md` (T7 status), `docs/fl27-acceptance-criteria-2026-12-07.md` (A8), `docs/ida-ghidra-assessment.md` (decompiler setup), `docs/vm-capture-queue.md` (captures).

Status words used in this guide: **done** (evidence cited in a named document), **active** (work in progress), **deferred** (decided to wait), **not started**, **hypothesis** (unverified). Where this guide says "done" it means done for the scope stated, never "exact in general".

### What changed from v4

1. **Decompiler policy.** IDA Pro 9.5 (Hex-Rays, native import) is the default interactive reader; corrected Ghidra stays for automation and independent second readings; a corroboration rule applies (7.6).
2. **Two active static research targets:** the pinned Windows exe and the PS4 eboot, chosen per question (18.13); PS4 evidence rules in 8.1.
3. **Versions and reference provenance** are explicit: pinned 1.01.00 exe; the 1.07.02 update exe and the PS4 eboot are other versions (5, 5.1).
4. **Protector rule restated** with the relocated-ordinary-body allowlist (2, 6); the old address-based restriction is gone.
5. **Verification method and baseline promotion** are specified (18.6, 18.7). Fidelity terms are standardised (10.4).
6. **Persistent state ownership and versioned save/load** are specified (10.7, 10.8).
7. **Roadmap** S1a to S1e, S2, UI, ME with current status (18.2a); S1e added; T7 acceptance A1-A8 summarised (18.8); modded-database compatibility fixture (11, 18.9).
8. Milestone table updated with statuses (15). Historical status blocks, completed-phase narratives and per-commit detail moved out (see `docs/guide-v5-change-summary.md`).

---

**Audience:** an AI assistant working with the owner on a private, local project.
**Owner:** the user. They own the PC and PS4 copies legally. Nothing from this project is distributed. No Konami code, assets, decompiler output or derived tooling leaves the owner's machines except as section 4 allows. Publishing anything derived is the owner's decision alone (decision 2026-11-21: no categorical ban on derived or lifted code; its treatment depends on jurisdiction, licence and the material, so ask first).

## 1. Goal

Build an own **portable, readable, moddable engine** that plays PES 2021 from the owner's installed game data. The original game stays the reference for behaviour.

1. A native build, macOS first, later Windows, Linux, iOS/iPadOS and Android.
2. It loads the owner's installed PES 2021 data (CPKs, database, textures, models, animation, audio) at run time and never ships it.
3. Its game logic is own readable source, checked against the original where fidelity matters.
4. It can be extended with leagues, competitions, teams, kits, stadiums, UI and features without recompiling the game.

Success is **incremental on macOS**: the native host gains functionality at each milestone. The original PC game remains a separate verification oracle. No other platform is a current acceptance gate.

**Scale, stated honestly.** `.trace` holds about 39 MB of game code, on the order of 80,000 functions. Library code (CRT, STL, zlib, CRI) is replaced, not rebuilt. This is a multi-year project of the size of OpenRCT2 or OpenMW; each month should still leave something that runs.

## 2. Ground rules

1. **Denuvo and the startup protector.** Never remove, defeat, bypass, emulate or devirtualize Denuvo or the startup protector (the `.impdata` startup path and the CRT seam). This includes running protector code inside a recompiler, emulator or interpreter. Work on the running original game and on readable gameplay code. Decoding XOR-obfuscated constants is fine (7.4). Reading ordinary functions relocated into `.impdata` is fine, under the allowlist rule in section 6.
2. **Evidence before names.** Every name, type and claim carries `confirmed | probable | guess` and the evidence it rests on. Community research starts as `probable`.
3. **Reading is not verification.** Past bugs passed visual inspection. Anything that matters is checked against behaviour (captures, oracle, replay).
4. **Counts and values beat traces.** Hit counts and values at an address are order-independent; positional diffs across huge captures are not reliable.
5. **State acceptance criteria before changing anything**, so "we moved the crash" cannot be reported as "we fixed it".
6. **Community research is a map, not a specification.** Aoba's wiki, Sider's patterns, FootballLife research and own cross-check notes start as `probable`.
7. **Keep three kinds of material apart** (section 4): own code, material derived from Konami binaries, third-party projects.
8. **Offline only.** No online or account features.
9. **Report uncertainty plainly.** Nothing is "pinned down" until a falsifiable check passes. Never upgrade `probable` to `confirmed` without that check.
10. **Portable code has no platform in it.** `src/engine/` and `src/game/` use no platform headers or Windows types, no game memory layouts, and production code never depends on raw original-executable addresses (no address used as data, key or lookup). Addresses stay allowed as provenance in comments and research documents, and in dedicated reverse-engineering tools and probe scripts (decision 2026-12-01). See 10.2.
11. **Operational limits** (hardware, concurrent jobs, build parallelism): `CLAUDE.md` is the governing source; this guide does not repeat them.
12. **Efficiency and delegation (principle).** One primary session; at most one subagent at a time, only for self-contained tasks, never forked from the main context; bulk data goes through local scripts that write results to `private-reference/` and bring a short summary into context; no recurring wake-ups; start fresh sessions from `docs/session-handoff.md` at phase boundaries. `CLAUDE.md` holds the operational rules and the routing table.

## 3. Strategy

| Option | Verdict |
|---|---|
| Static recomp of the PC exe booting from its entry point (pesrecomp) | **Stopped** (section 13). It means executing the protector first (rule 1). |
| Run the original under CrossOver, Wine or Proton | A reference environment, not a route. |
| Decompile the PC exe's gameplay code (`.trace` plus allowlisted relocated bodies) | **Primary analysis.** IDA default, Ghidra second (7.6). |
| Hook-and-replace in the PC exe (Track B) | **The oracle** for each subsystem written in portable C++. |
| **Portable engine host that loads the owner's data (Track C)** | **The route to every platform.** |
| Decompile the PS4 eboot | **Active static research target** alongside the PC exe, chosen per question (18.13), under its own evidence rules (8.1). |
| PES 2020, PES 2015 builds | Oracles for constants and RTTI names. Not available on this machine now. |
| FL_2026.exe (Football Life 2026) | A related build with a large existing map. Not available now; milestone 3 is blocked on it. |
| SP Football Life 2027 **database** (FL27) | A modded-database compatibility fixture (11, 18.9), not an address source and not a fidelity reference. |

Three tracks, worked one batch at a time in the primary session (`CLAUDE.md` efficiency rules):
- **Track A, data:** formats, databases, leagues, teams, kits, stadiums, mod resource conventions.
- **Track B, oracle:** decompile, name, reimplement, verify against the original (static reading, oracle runs, VM captures, optional live hook).
- **Track C, portable host:** own engine on Mac first, reading Track A formats and running Track B subsystems.

## 4. Repository layout, material classes and backup

```
pes2021/
  private-reference/        # derived from Konami binaries; own nested git repo; never in the main repo
    pc/ ps4/ ida-bench/ remediation/ probeNN/ pesdb-*/ aoba/ ...   # databases, probes, baselines, notes
  db/
    functions.sqlite        # naming database, rebuilt from seeds; never committed
    seeds/                  # name rows with source + confidence (7.2, 7.7)
    sigs.tsv                # byte signatures for finding names in other builds
    relocated_ordinary.tsv  # classifier output: relocated bodies allowed for analysis (6)
  src/                      # own code only
    engine/                 # platform-free core: vfs/, formats/
    game/                   # portable game logic shared by Track B and C: referee/ competition/ match/ ml/ team/ transfer/ scout/
    platform/               # the only place OS APIs and game addresses appear: sdl/, pc/ (readers of the installed PC game)
    hooks/                  # Track B Windows adapters (planned)
    tools/                  # scripts and analysis tools
  tests/                    # engine/, game/, behaviour/ (recorded cases), golden/ (hashes only)
  docs/                     # dated notes, plans, handoff, dashboard
  FINDINGS.md  RE-INVENTORY.md
  <third-party folders>     # untracked, read-only reference; licence per folder
```

Rules:
- Anything derived from a Konami binary lives under `private-reference/` or `db/` (never committed: db file, game files, archives, `private-reference/`).
- Anything written by the owner or assistant lives under `src/`.
- Third-party code is read, not copied, unless its licence allows it; no licence is invented by own interpretation (9.3).
- Game data is never copied into the repo. The host is pointed at the owner's install directory.

**Private backup (decision 2026-12-03).** Two repositories with separate purposes; never mix them.
- **The main repo** (`origin` = GitHub, private; push by the post-commit hook): source, docs, seeds. It never contains `private-reference/` or anything derived from Konami binaries. Never made public; no other remote.
- **`private-reference/`** is a nested repo whose only remote is the owner's Gitea on Unraid, reached over Tailscale (not through the Cloudflare-proxied name). Binary and large files use Gitea's LFS. A separate "local extras" repo backs up untracked repo files.
- Backups run through `src/tools/privref_backup.sh` (daily job); it verifies remotes and fails closed. Never add a remote, never push to a third party, never force-push or rewrite history. Excluding non-regenerable material needs approval. Restore and test procedure: `CLAUDE.md`.
- Derived material may also sit on the owner's own Unraid server and its VMs (decisions 2026-11-30): both are personal, single-user machines, used for headless verification offload. The Mac stays the acceptance environment.
- **Public dashboard (approved owner exception to the offline rule; decisions 2026-12-04 and 2026-12-08, kept and documented exactly).** `.github/workflows/deploy-pages.yml` runs on every push to master and on manual dispatch and pushes `summary.json`, `data.json`, `ps4-eboot.json` and `index.html` to the public repo `adam2893/pes2021-dashboard`.
  - `summary.json` (`docs/build_data.py`): counts plus hand-written text; a self-check refuses addresses, file names and home paths.
  - `data.json` (`docs/build_research.py`): every row of `db/seeds/*.tsv` (address, name, confidence, reviewed, evidence), `db/seeds/data/*.tsv` and `db/seeds/ports/*.tsv`, and the full text of FINDINGS.md's dated sections (home paths redacted). The only content check is a credential grep.
  - Not published: `db/seeds/structs`, `skip` and `ps4` seeds, `private-reference/`, the sqlite db, `sigs.tsv`, executables, assets.
  - `ps4-eboot.json` (`src/tools/enrich/dashboard_export.py`, generated locally from `private-reference/enrichment/` and committed; owner approval 2026-12-14): PS4 reference statistics, addresses, class names, accepted pairs, layouts as offsets and widths, curated findings; no pseudocode or binary content. The exporter and the public validator reject path and pseudocode markers.
  - `summary.json` sources since 2026-12-14: the registry `docs/public-progress.json` (schema 3 since session 139: implemented, statically supported, runtime-confirmed and outstanding uncertainties as separate subsystem fields), the gate record `docs/verification-log.tsv` (`src/tools/gate_record.py`), generated counts and `ps4-eboot.json`. Progress is reported by milestone, not by percentage. Freshness is reported separately for publication, editorial review and verification. Maintenance duties: `CLAUDE.md` "Public progress records".
  - Expanding the scope or changing the workflow needs owner approval.

## 5. Pinned versions

| Item | Value |
|---|---|
| Pinned exe | `PES2021.exe` **1.01.00**, 458,739,200 bytes, SHA-256 `58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9`, PE timestamp `0x5F5ED4BF` (2020-09-14). **confirmed** (FINDINGS "Pinned exe"). Unpatched: matches all 42 "old" bytes of Sider's `pes2021.1.01.00.cmp` |
| Sections | `.trace` at `0x140001000`, 0x252D800 bytes; `.data` file-backed to `0x1436CF800`, uninitialised tail after; `.impdata` from `0x143D14000` (398 MB, protector material plus relocated bodies) |
| 1.07.02 update exe | SHA-256 `02afa1b8601087c4163688fb015150b26568bd1031ee6752b16b902805db2fc7`, build `PATCH10700`. **Another version.** Parked secondary reference, not analysed; no address, reading or behaviour carries over without a check |
| PS4 eboot | ELF SHA-256 `d71d00c17b0dc63bae7df18f949c03052e4c5da847e3fc955eb5d1d4488dc0ed`; package version **unresolved** (owner reports v1.08 or v1.03; the in-binary version string reads `1.00.00`). The eboot hash is authoritative for research identity; the application update version is never inferred from the internal version string. **Another version and platform** |
| Unavailable | FL_2026.exe, PES2020.exe, PES 2015 build: not on this machine |

Rules:
- Every address in this guide's research belongs to the pinned exe unless labelled. All tools that read the exe check the hash and fail closed on any other build (decision 2026-11-20, 18.2).
- **Never assume behavioural equivalence between patches or platforms.** The Windows 1.01.00, Windows 1.07.02 and PS4 builds are different builds.
- One database and one set of captures per hash; every capture and reference states the hash it used.

### 5.1 Reference provenance

Every regression reference (baseline outputs, state references, capture-derived fixtures) has a provenance record in `private-reference/remediation/REFERENCE_PROVENANCE.md`: what code and options produced it, the approval and date, the earlier reference it replaces, the first divergence from that one, and the reproduction run. Historical references are kept, labelled historical, and are not gate targets for current code. A reference is never overwritten silently; a pure representation change (new state-hash component, new save version) may refresh only the representation files, only with owner approval and a provenance record, and only when every behavioural output is unchanged (18.7).

## 6. Section layout and relocated code

- `.trace` holds the game code.
- `.impdata` is mostly protector material and is **not analysed wholesale**. It also holds ordinary functions the protector moved out of `.trace` byte for byte, reached through 5-byte `jmp` stubs.
- **Allowlist rule (decision 2026-11-28, fail closed).** There is no address-based restriction as such: code at or above `0x144000000` is not unreadable merely by position. A relocated body is analysed, decompiled, named, ported and (in the emulation oracle) executed **only if** the classifier (`src/tools/classify_relocated.py`, output `db/relocated_ordinary.tsv`) positively identifies it as ordinary: function boundary decoded, no unusual instruction, identity hash recorded. Unusual, unclassified and protector bodies stay out of analysis and execution. The tools refuse them (the IDA import deletes the rest of the protected span; `ida_query.py` refuses ineligible bodies and the entry point).
- **Every code-walking tool follows stubs into `.impdata`** and then applies the allowlist. A hit for a constant inside `.impdata` counts only if a straight decode forward from a stub target reaches it.
- `.data` has an uninitialised tail; addresses there read zero statically. Use live memory.
- Never lift or analyse relocated pages from the file image when the question is about run time; the protector rewrites them.
- An ineligible relocated body is a documented gap, not a hurdle to route around. Its callers are read, and the behaviour is taken from captures or other evidence, never from a bypass.

## 7. Track B, part 1: discovery, naming and decompilers

### 7.1 Function discovery
`.pdata` is not a function list (MSVC omits leaf functions; about a third of direct call targets in a sample had no entry). Combine: call-target sweep over `.trace` and allowlisted stub targets, `.pdata`, and the decompiler's own discovery. Treat `jmp` targets inside `.trace` as tail calls unless they are stubs into `.impdata`. Re-run after any change to the function set. The native IDA import arbitrates boundaries by `.pdata` (7.6).

### 7.2 Seed names
Seeds are rows with `source` and `confidence`; community and other-build rows start `probable` or `guess`.
- Community: Aoba's named functions and tables; FootballLife research and `RE-INVENTORY.md` (addresses in FL_2026.exe, **not** the pinned exe, until section 8 carries them over); debug strings in `.rdata` (resolve the referencing instruction's operand to the literal); PES 2015 RTTI names only where structure and strings justify the match.
- Library code (CRT, STL, zlib, CRI): mark `library` and skip. IDA FLIRT library names are `guess` (short functions and code folding make them misleading).
- Own names from reading: `Subsystem_Area_Action`, confidence by evidence.
- Names live in seeds only (7.7). The decompiler databases are views of `db/`.

### 7.3 The naming database
One row per function: ids and addresses per build (PC, FL_2026, PS4, PES 2020, PES 2015), name, summary, signature, subsystem, callers and callees, `confidence`, `evidence` (JSON), `source`, `verified_by`, `port_status` (`not started | named | reimplemented | verified | in host`), `fidelity`, `updated`. Rules: `guess` and `probable` names are never ground truth for callers; promote to `confirmed` only with a behaviour check or a hard anchor; never overwrite `confirmed` without a note; apply names to the decompilers by script; record failed community addresses.

### 7.4 Constants: decode, do not guess
Some globals are XOR-obfuscated (raw value XOR a constant). Record raw and decoded values, cross-check against another build where available, verify at run time when the value matters. Before trusting a folded float literal in a decompile, check that its source is in read-only memory.

### 7.5 AI naming procedure
Bottom-up order; give evidence, not just code; required output per function (name, summary, inputs and outputs, side effects, confidence, evidence); review 10 to 20 percent of each batch with an independent reader; unknowns stay `sub_<addr>`. A player exists in three different representations, kept apart: the runtime data block (296 bytes), the `Player.bin` record on disk (312 bytes), the edit-block entry (stride 0x17C, FL_2026). Subagents return results; they do not edit `FINDINGS.md` or promote anything to `confirmed`.

### 7.6 Decompilers and corroboration (decision 2026-12-06; detail in `docs/ida-ghidra-assessment.md` sections 19-21)

Both are first-class research tools; the choice follows measured results, not habit.

| Role | Tool |
|---|---|
| **Default interactive reader of a function** | **IDA Pro 9.5 (Hex-Rays, idalib)** on the native database: boundaries match `.pdata` far more often than Ghidra's, SIMD prints one intrinsic per instruction, pseudocode about 6 percent smaller with equal call coverage |
| Established automation, independent second reading, classes where it measures better | **Ghidra** (corrected v2 project) |
| Cross-platform static source | Native PS4 IDA database (8.1) |

- **Canonical databases** (regenerable, excluded from LFS backup): IDA `private-reference/pc/ida/` (fresh native import of the pinned exe; protected span removed, eligible relocated bodies kept as their own segments, assertion that no code exists outside them); Ghidra `private-reference/pc/ghidra-project` (corrected v2 import, original kept as `ghidra-project-v1-original`); PS4 `private-reference/ps4/ida-native/`. The earlier "Gemini" IDA database is historical, kept. Hashes are recorded beside the databases.
- **Interactive access:** `src/tools/ida_query.py --platform win|ps4` (refuses a database whose input hash is not that platform's binary; records platform, VA, RVA, image base and binary hash) and the `ida-pro` MCP server. The server runs through `src/tools/ida_mcp_guard.py`: isolated `IDAUSR`, `idb_open` only for `.i64` **copies** under `private-reference/ida-bench/db/` (never an executable, never a canonical file), auto-analysis forced off, save and patch refused. Work on copies, never on the canonical files.
- **Ghidra automation:** `rebuild_names.sh`, `ghidra_batch.py`, signature generation, probe scripts (concurrency limits: `CLAUDE.md`). "Removing unreachable block" warnings usually mean a missing callee prototype (Parameter ID); check with IDA or a prototype before believing a dropped call.
- **Corroboration rule.** A reading that is ambiguous, or that supports a `probable` or `confirmed` claim, is corroborated by another decompiler, by the assembly, or by runtime evidence. Do not repeat the same analysis in both tools where stronger evidence exists. Agreement supports a reading and never proves behaviour; neither decompiler substitutes for disassembly and captures.
- **Names, types and comments become authoritative only through seeds.** IDA library names and plugin or AI output enter as `guess`. Cloud-LLM plugins may be used and are judged on usefulness only.
- After upgrading any tool run `src/tools/toolchain.sh > TOOLCHAIN.md` and record decompile differences in `FINDINGS.md`. No further tool evaluations unless a concrete blocker appears (decision 2026-12-04).

### 7.7 Shared naming and research infrastructure
Every game address cited in `FINDINGS.md` gets a seed row or a skip reason in the same commit.

| Category | Location |
|---|---|
| Functions (`Subsystem_Area_Action`) | `db/seeds/*.tsv` |
| Globals, constants, tables, strings, instruction sites | `db/seeds/data/*.tsv` |
| Struct fields | `db/seeds/structs/*.tsv` |
| Deliberately unnamed | `db/seeds/skip/*.tsv` |
| Port progress (`port_status`, `fidelity`) | `db/seeds/ports/*.tsv` |
| PS4 findings (not loaded into the db) | `db/seeds/ps4/*.tsv` |

`src/tools/rebuild_names.sh` rebuilds the db and the byte signatures (`sigs.tsv`, searched with `sigs.py find`), names the Ghidra copy, and runs the coverage check. The `names_cover_findings` ctest fails on any uncovered cited address and on any probe without a signature. Run it after FINDINGS or seed changes and after a checkout or merge that touches seeds. Name only what was read; use `guess` when unsure. Raw addresses cited in comments are provenance; naming gaps are checked by the test, not by prose.

## 8. Track B, part 2: cross-build matching

1. **Pinned exe to FL_2026.exe** (cheapest high-value check): diff `.trace`; if identical apart from patches, all FootballLife addresses carry over. **Blocked:** FL_2026.exe is not available.
2. **To PES 2020** (constants and logic) and **PES 2015** (RTTI): blocked, builds unavailable.
3. **To PS4:** see 8.1. An earlier matcher run (string-anchored) matched a minority of functions; every pair is `guess` until checked.
4. Every match is stored with its method. Fuzzy matches are `guess`. Reject matches that conflict with a `confirmed` name.

### 8.1 PS4 rules (decision 2026-12-06)
- The PS4 eboot is a different build and platform (5). PS4 quotes always give platform, image base and RVA.
- PS4 findings go to `db/seeds/ps4/*.tsv` with **three separate confidences**: PS4 identity, Windows equivalence, behavioural equivalence. No PS4 address appears in the Windows seeds; Windows names are never applied to the PS4 database.
- **PS4-derived logic enters `src/game/` only after a Windows reading or an original-game capture corroborates it.** PS4 reading alone stays `guess`.
- The native PS4 IDA database was built with a third-party loader (GPL-3.0, installed only in an isolated `IDAUSR`, not copied into this repo). An independent parse of the eboot's dynamic tables found no Itanium RTTI (no typeinfo vtable, `_ZTI` symbol or typeinfo name string, no `__cxa_throw` or `__dynamic_cast` import); `docs/ida-ghidra-assessment.md` reads this as absence rather than stripping, but the finding is scoped to that parse, so class names are not expected from the PS4 build.
- PS4 may be the preferred static research source for match-engine (ME) subsystems; assess this per subsystem when ME reconstruction starts (18.13 step 7). Windows remains the authoritative behavioural reference unless the owner approves otherwise.
- PS4 is used as 18.13 describes (primary or second static source, chosen per question), including a readable twin where a Windows body is ineligible (the allowlist). It does not authorise bypassing the allowlist; a PS4 twin of an ineligible Windows body is still only a lead.

## 9. Track B, part 3: hooks, oracle and VM captures

### 9.1 Loading code into the original game (plan, Gate B)
Sider's patcher changes 42 bytes of the exe file so the game loads `sider.dll` after its window exists; Sider's Lua (LuaJIT with `ffi`) can load a DLL. A hook DLL would be loaded from a small Sider Lua module (as FootballLife does), not by an own injector. This stays a plan until Gate B is attempted (18.2).

### 9.2 Hook rules
1. A function table keyed by own names: byte pattern, resolved address, signature, replacement or wrapper.
2. **Patterns match exactly once or the DLL fails loudly.** Do not copy Sider's first-match behaviour.
3. Stay off Sider's own hook bytes (record them in `db/` as off-limits after reading its log).
4. Hooks are trampolines at function entry, not mid-function patches.
5. Anything not replaced falls back to the original.
6. The DLL contains adapters, not logic (10.2).

### 9.3 Sider as reference
`sider7-master/` ships no licence file for source use. Decision 2026-12-01: the author told the owner privately it should be treated as MIT. Use is allowed with an attribution comment naming sider and that intent. Anything published containing it waits for a written grant (an upstream LICENSE or the author's message saved under `private-reference/licences/`). Its documented Lua API is the reference for the Lua compatibility tier (18.5). `pes-file-tools-master` has no licence: reference only.

### 9.4 Behaviour verification
Capture evidence on the original game: hook or breakpoint at entry and exit, log arguments, returns and memory touched; prefer hit-count probes and values at an address; repeat important captures; log exe hash, date, command and filter. Recorded cases become `tests/behaviour/` and are replayed against the portable C++ on the Mac without the game; that is how a subsystem moves from "verified on PC" to "verified in host" (10.5).

**VM probes.** Capture probes run on the owner's Unraid Windows VM through `src/tools/vm.sh` (never Parallels). The assistant prepares, copies and launches staged probes and restores saves afterwards; the owner only plays. Staged probes start without asking when the owner is at the VM. Rules (details in the capture queue and memory notes): no hot breakpoints, guard dumps, the simulation closes before the probe stops, no fixed dump count, no file copy while a probe runs, run long jobs under `timeout`. The consolidated list of captures still needed is `docs/vm-capture-queue.md`; offline preparation is finished before the owner is asked for VM time.

### 9.5 Pilot: referee and card system
Chain (names in seeds, all `probable` until verified): live judge, card decision engine, DOGSO test, foul scorers, severity and threshold lookups, event packager. C++ goes in `src/game/referee/`. Steps: name with evidence; check constants against another build when available; port; hook and run side by side on identical inputs; replace and play; replay recorded cases on the Mac; only then promote.

### 9.6 Second pilot: competition registration
Closer to the league goals; FootballLife research is a lead only. The list of competition ids that register in a season is a table compiled into the exe; in the portable engine it becomes data the owner controls. Largely realised through the Master League work (15.2).

## 10. Track C: the portable engine host

### 10.1 Platform choices
C++20 and CMake, one tree. **SDL3** for window, input, audio device and platform services is in use in the host. **The renderer is the GPU API of SDL3** (user, 2026-12-29, after a comparison with bgfx: `docs/ui-renderer-comparison.md`), behind a narrow interface of our own that names no library (`src/tools/check_layers.py` checks it); Metal on macOS, Vulkan as the first choice on Windows; conditions in `docs/user-decisions.md`. Shaders written once and cross-compiled. Plain Lua 5.4 for mods (no LuaJIT in portable code; iOS forbids JIT). Platform order: **macOS now**; others after a playable Mac release. Only macOS builds are mandatory; optional cross-compile checks never block Mac milestones.

### 10.2 Layering and the portability contract
```
host            executable per platform
  ui            reconstructed original PES 2021 menu runtime (10.6), driving state through an interface
  modes         league, cup, Master League, exhibition
  match         60 Hz simulation, deterministic, headless-capable
  game/*        referee, competition, stats, AI, ml, transfer, scout ... (shared with Track B)
  anim render audio input
  formats       cpk ftex fmdl gani uniparam pesdb ...
  vfs core
platform        SDL3 plus tiny per-OS shims
```
Rules:
1. **`src/game/` and `src/engine/` never include platform headers**, use no Windows types, no Apple frameworks, no original-game memory structs, and production code never depends on raw executable addresses. Addresses are allowed as provenance in comments and research documentation, and in dedicated reverse-engineering tools and probe scripts (decision 2026-12-01).
2. **Own semantic types**, not the game's memory layout. Game structs exist only in `src/platform/` readers and `src/hooks/` adapters.
3. The match simulation runs at a fixed 60 Hz, deterministic and separate from rendering and UI; the UI reads and drives state through an interface and the simulation runs headless without it.
4. No game data in the repo; the host takes an install path and mounts it through the VFS. File handling, paths, threading, data representation and endian handling are portable; platform storage, graphics and packaging live in adapters.
5. Executable-derived tables are read from the owner's pinned exe as a file (never executed), only after the hash check; any other exe (including a patched one) yields incomplete tables and fails closed. Values are never copied into `src/`.
6. No platform work (iPad provisioning, simulator errors, Android packaging, Linux/Windows graphics) is spent before milestone 13.
7. **Room for another renderer (user, 2026-12-26 and 2026-12-29):** Master League and match engine know no rendering, window, input or audio library and run headless. They hand out plain data (state, events, positions, times), never handles, colours, shaders or draw calls. No type of a candidate library appears outside `src/platform/`, and nothing in S2 or in the match engine may assume one graphics interface, a desktop, a mouse, a screen size or a writable folder beside the program.

### 10.3 Data formats (shared with Track A)
| Format | Starting point | Status |
|---|---|---|
| CPK, FPK, fsop, ftex, uniparam | `pes-file-tools` (no licence: read, then own implementation) | Readers in `src/engine/formats`; golden tests |
| gani animation (`.mtar`) | `pes-gani` (MIT) | Reference decoder; host playback is milestone 10 |
| pesdb tables | FootballLife research (MIT), own readers | Loaded through the VFS; Master League loads the world from them |
| fmdl models | P.T. docs, community notes | **New work**, milestone 10 |
| AFP UI resources, `*_fnt.bin` fonts, `.usm`, flow JSON | own reverse engineering (10.6) | Research active; UI stage |
| Audio banks (CRI), stadium and scene data | none yet | Later |

Every reader gets golden tests (hash of decoded output, never the data).

### 10.4 Fidelity levels
Decide per subsystem before writing it; record it in the database and in code comments. Four levels:

| Level | Meaning | Check |
|---|---|---|
| **exact** | Same outputs as the original for the same inputs, including edge cases, ordering and RNG consumption | recorded original-game cases replay identically |
| **behavioural** | Same decisions or distributions, not identical frame by frame or draw by draw | written behavioural acceptance (18.5), statistical or per-decision comparison |
| **approximate** | Calibrated to observations because the rule is not read; never called exact | metric comparison, flagged in code and inventory |
| **free** | No original behaviour to match, e.g. host-only infrastructure (render backend, audio mixing, platform services) or new extension APIs; it never replaces an original rule that exists | none against the original |

Three separate axes, never merged: **implementation status** (`port_status`, 7.3; "unimplemented" is a status, not a fidelity level: reached paths raise an explicit issue or are listed as obligations, never silently substituted), **fidelity level** (above) and **evidence confidence** (`confirmed | probable | guess`, 2.2). Port rows use `exact`, `behavioural`, `approximate`, `free` (`approximate` added 2026-12-20, user approval, so known deviations stay visible in the port table, the dashboard and the acceptance matrix). Further port-table schema changes are planned for S2; no existing entry is reclassified without evidence. The original menus are not "free": their resources, layouts, flow and navigation are reproduced from the owner's files; only the rasteriser underneath is free. Evidence classes (18.6) are a further, separate classification.

### 10.5 How a subsystem moves through the tracks
```
named (B) -> portable C++ in src/game -> verified against the original (oracle, captures, hook)
   -> recorded cases replay on the Mac -> wired into the host -> in host
```
`port_status` (implementation status) tracks this, alongside the separate `fidelity` level (10.4); "share of the game in the host" is the number to watch, secondary to playable functionality (18.5).

### 10.6 The original UI runtime (mandatory deliverable; decision 2026-11-28)
Rendering the original PES 2021 menus is required; the project does not replace them with its own.
- Reconstruct the original AFP UI runtime and resource formats (`common/menu/**/*.bin`, `*_fnt.bin`, `.usm`), the JSON flow interpreter (`common/script/flow/`) and the menu behaviour the screens need. The AS3 frame-script layer (AVM2 bytecode) must be scoped early and bounded (which opcodes, classes and natives, interpreter or reimplementation) before further screens.
- Load layouts, textures, fonts, animation and localisation from the owner's files through the VFS; embed nothing proprietary.
- Preserve original resource paths; investigate CPK patch priority and Sider livecpk conventions. Support custom AFP resources and flow definitions without recompilation, with documented extension APIs.
- Layout, theme, animation and navigation data are data-driven; rendering, presentation, simulation and platform code stay separate; vanilla behaviour when no mods are enabled.
- **No assumed semantics:** AFP and flow-JSON meanings are recorded only once verified. Resemblance to Flash/SWF is a lead.
- UI research proceeds by sequential task switching in the primary session; it does not displace the Master League simulation priority.

### 10.7 Persistent state ownership
- **One authoritative representation per state item.** Each persistent field has one owner and one writer in `ml::World` (or the component that owns it). Packed copies, derived mirrors and parallel representations of the same fact are defects; they are removed deliberately (a baseline-visible representation change follows 18.7 even when behaviour is equal).
- **Deliberate transactional state of the original is not accidental duplication.** Where the original keeps versioned or transactional state (for example member lists, contract and status payloads), the port preserves its **observable transactional semantics**: the commit points, and what readers observe before and after them. Live snapshot copies are not mandated; whether snapshot behaviour must be modelled is decided by evidence (A7). The original's pointer or reference-count layout is not copied. Semantics are read from the executable and corroborated; where a mechanism is modelled it may be a reusable component, with tests for read-during-write, commit order and save inside a scope.
- Every persistent runtime component is identified: constructor, readers, writers, lifecycle, save/load needs. New state is added to `world_state` (hash, size guards), the loader and the save writer in the same change.
- Process-wide mutable state is not allowed in production paths (`run_audit()` state is an S2 item).
- Unmodelled persistent state is listed (the handoff holds the current list). A path that meets unmodelled state reports it as unsupported.

### 10.8 Save/load and deterministic continuation (Gate E requirement)
- The host has its own versioned native save of `ml::World` plus generator state, not the game's EditData. Two kinds: a career save (persistent state, fresh-process values for non-persistent layers) and a full session snapshot (everything).
- Each persistent-state change raises the save version. **Saves from version 38 on load in every later version** (S2 package A; the steps for a change of the format stand in `src/game/ml/world_save.h`, a stored sample of each version is a test); older ones are refused.
- State-hash coverage: every World field enters the state hash (or is explicitly declared non-persistent); size guards fail the build when a struct changes.
- Required tests: session-snapshot tests (save at day N, load, continue, compare the step trace and state with the uninterrupted run); career-restart tests; state-hash coverage tests; save inside a transactional scope once such scopes exist (10.7).
- In-process career load and load-after-restart are different cases; each needs its own verification. Physical save-file integration and host boot seeding are open obligations (18.2, handoff).

## 11. Track A: data mods, formats and mod compatibility

1. Learn the existing pipeline: option files and edit data, CPK and DpFileList, Sider livecpk, ftex and fmdl tools, save decryption.
2. Document the database tables for competitions, leagues, teams, fixtures in `db/seeds/structs/`.
3. Every documented format feeds a reader in `src/engine/formats/` with golden tests.
4. **Mod compatibility is tracked in three tiers and claimed only when demonstrated** (verified / partial / migration needed / unsupported):
   1. **Assets and data:** CPK and livecpk loading and override order, database and EditData formats, ids, field semantics, resource paths (near term);
   2. **Lua-level behaviour:** Sider's documented API, events and callbacks, reimplemented on the engine's own scripting;
   3. **Executable patches and DLL hooks:** direct execution of patched executables and binary-hook compatibility are unsupported by design (a patched exe fails closed in the exe-table reader, 10.2 rule 5). This does not preclude supporting their data, assets or equivalent gameplay functionality through portable interfaces; other officially released executable versions may be supported as separately verified reference or data sources.
5. Resource compatibility is reported separately from hook and scripting compatibility. Do not claim compatibility with an existing mod (including SmokePatch or Sider-based mods) until independently tested.
6. **Modded databases** (such as SP Football Life 2027) must run under reconstructed v1.01.00 rules. Hardcoded vanilla identifiers, counts and ordering are audited and kept only where they are properties of the original executable. This is acceptance item A8 (18.8, 18.9); the fixture never replaces the authoritative baseline.
7. Platform comparison of ftex, shaders and CRI banks between PS4 and PC is optional and currently unverified.
8. Layered overrides, deterministic mod load order, dependency management, conflict reporting and version compatibility, and a stable documented extension API (gameplay and UI) are requirements of the engine design; none is complete.

## 12. Verification checklist for community research

Static checks of the pinned exe against community claims (obfuscated constant, caller counts, prologues, stub shape, position-compatibility bytes, surviving debug strings, relocated functions start on `.pdata` entries) form a table of **eight rows** (v4 section 12). At v4 time four passed, one was consistent, one had no reference and two were unchecked. FINDINGS (2026-11-02, follow-up) then closed debug strings (4 of 4) and relocated stubs (2 of 2), giving 7 of 8 passing, none failed. One row stays **open**: the position-compatibility bytes (no reference to compare). If any check fails the build differs: stop and re-pin. Starting scripts: `verify_aoba.py`, `verify_strings.py`, `verify_census.py`, `aoba_xref.py`, `aoba_symbols.py`.

## 13. pesrecomp: what happened and what to keep

pesrecomp was a boot-from-entry static recompilation (2026-10-13 to 2026-11-02; 218 commits, 142 GB). It mostly ran the protector, and none of it touched gameplay. **Decision: stopped under rule 1**; its lift corpus and runner are frozen, not extended. Kept: its working rules (a confidence line in every record, contract tests checked against deliberate failures, retractions kept, measured numbers in every commit), the 21 small reconstructions as examples of the record format, its static analysis scripts (7.1, 12), the cross-build matcher and PS4 feature files, the hardware-breakpoint probe scripts, the reconstruction record format as the template for `tests/behaviour/`, and the Aoba cross-check. Its Windows API stubs are reference for `src/platform/` only. The corrected Ghidra project is a new import (7.6), not pesrecomp's. The kept part lives in `private-reference/pesrecomp` (`PROVENANCE.md` lists it); the lift corpus, runners and memory dumps were deleted on 2026-12-23 (user decision, disk space).

## 14. Tooling lessons
- Compare on values and counts at an address, not positional visit numbers. A hardware dump at the instruction settles what reading cannot.
- Every fixed tooling bug gets a regression test that fails on the old code. Retractions stay in the notebook.
- CDB counters: initialise them and use explicit decimal. Do not pipe a producer into `head`.
- Absence of an interior address from a block-start trace does not mean the instruction was skipped.
- **Distinct coverage of game code is a progress metric; total block counts are not.**
- Tools that walk code follow stubs into `.impdata` and apply the allowlist (6).
- A test that runs on the Mac without the game is worth more than one that needs the VM.
- A hung background run wastes a night: wrap long jobs in `timeout` and keep working. Never rely on a silent stall check; measure runtime from process start time.

## 15. Milestones

Status as of the 2026-12-08 sources. "Done" lines name where the evidence is; precise commit, baseline and queue detail is in `docs/session-handoff.md`.

| # | Track | Milestone | Done when | Status |
|---|---|---|---|---|
| 1 | B | Setup | Exe pinned, section 12 passes, reference builds available, game runs with Sider and logging | **Mostly met**; PES 2020 and PES 2015 unavailable (FINDINGS 2026-11-02, 2026-12-06) |
| 2 | C | Host skeleton | SDL3 window, input, cleared screen on macOS | **Met on macOS** (the v4 definition is macOS only); the earlier iPad build attempt (blocked at the iOS simulator build) belongs to milestone 13 |
| 3 | B | FL_2026 match | `.trace` diff done, addresses carried or rejected | **Blocked** (FL_2026.exe unavailable); FL27 fixture is separate (18.9) |
| 4 | A/C | First data on screen | VFS mounts the owner's CPKs; ftex reader shows a texture on Mac; golden tests pass | **Mac demonstrated** |
| 5 | B | Seeds and discovery | Call sweep merged; community names imported as `probable` | **Substantial**: every cited address covered, zero gaps (`names_cover_findings`); not full executable coverage |
| 6 | B | First hook | One referee function in portable C++ hooked into the PC game, behaviour test passes | **Not met** (Gate B, 18.2) |
| 7 | C | First logic in host | Same referee code replays recorded PC cases headless on the Mac | **Partial**: ported with a sweep test; recorded-corpus replay not done (Gate C) |
| 8 | A/C | Database in host | Players, teams and competitions load from the owner's files into host types; new careers constructed without a captured snapshot | **Met for tested scope**: constructor K1-K9 done, both start types, careers reproduced exactly from files and settings (plan sections 33-35); residuals tracked in the S1b inventory |
| 9 | B/C | Competition engine | Season builder and fixtures reimplemented, verified, full seasons headless | **Substantially implemented** and extended by the Master League phase (15.2); unresolved discrepancies recorded |
| 9a | C | Mac Master League UI | Through the original menus: new career from installed data, any supported club, squad, transfers, contracts, fixtures, tables, advance seasons, save/load | **Not started**; Gate E (18.2) |
| 9b | C | First original menu screen | One complete original screen rendered from the owner's resources | **Partially implemented, paused pending the UI stage** (rendering basics: AFP placement, labels, fonts, compositor; last recorded 2026-11-29); AS3 scoping first |
| 9c | C | Original menu navigation | Navigation and input through the reconstructed flow | **Not started** |
| 10 | C | Models and animation | fmdl reader and gani playback on Mac | **Not started** (ME) |
| 11 | C | First kick-about | Pitch, ball, 22 players, deterministic 60 Hz simulation, own simple AI | **Not started** (ME; gated by 6, 7) |
| 12 | B/C | Match logic | Referee, stats, fatigue from verified subsystems inside host matches | **Not started** (ME; gated by 6, 7) |
| 13 | C | More platforms | Windows, Linux, iOS/iPadOS, Android pass equivalent headless tests | **Deferred** until Mac gameplay works |
| 14 | all | Expand | Further subsystems move to "in host" | **Active**: Master League contracts, transfers, loans, finance, development, retirement, regens, competitions, scouting |

**Execution order (unchanged since v4):** complete milestone 8 scope (S1) -> UI (9b, 9c, then 9a) after S2 -> ME (10, then 6 and 7, then 11-12) -> 13. Milestones 6 and 7 may start earlier when convenient but gate 11-12, not the UI. Reference and discovery tasks never become open-ended blockers.

### 15.2 The Master League phase (from 2026-11-04)
A headless Master League model in `src/game/ml/`, `src/game/transfer/`, `src/game/scout/` (Track C), checked against VM runtime probes (Track B; scripts in `tests/behaviour/cdb/`, data in `private-reference/probeNN/`). Decisions that bind it:
- **Fidelity (2026-11-16, superseded in part by 18.5).** Exact where the algorithm was read and ported, behavioural where exact reconstruction costs too much, labelled approximations elsewhere.
- **Report levels (2026-11-17).** Every result states: verified game algorithm (read and ported), matches observed game behaviour (dumps or logs), or only passes own tests. A passing ctest is never evidence of game fidelity.
- **Accuracy first (2026-11-18).** The model adds no behaviour the game lacks. CPU-club budgets and fees are an own option, off by default.
- Audit and stress tools: `ml_audit_test` (`PES_AUDIT_*` variables), `src/tools/stress_report.py`.

## 16. Open questions
1. Is FL_2026.exe's `.trace` identical to the pinned exe's apart from patches? (blocked)
2. Which pt-pc format documents apply to PES fmdl unchanged?
3. How precise are cross-build (PS4) matches, and what is the PS4 package version?
4. Which other relocated functions sit in `.impdata`, and are they all classified?
5. What licence covers `pes-file-tools`? Until known: reference only.
6. How faithful must the match AI be? Decide the fidelity level (10.4) before starting it.
7. What is the protection density of the per-frame match update (ME feasibility, 18.2a)?
8. **Deferred:** how data reaches iOS/iPadOS when mobile porting begins.

## 17. How the AI should report progress
- Lead with what changed, then evidence, then what is unverified.
- Separate **confirmed**, **probable**, **guess** in every summary; report passed, failed and skipped tests separately; a required gate never silently skips.
- When a hypothesis is replaced, record both the old claim and why it fell.
- Propose the next smallest falsifiable check, not a large new investigation.
- Say which track the work belongs to and whether it moved anything closer to running in the host.
- Give short stage / done / next summaries regularly and keep working. Progress reports lead with playable functionality, gameplay fidelity, mod compatibility, simulation health, engineering quality and platform support; reconstructed-function counts are secondary.

## 18. Status, roadmap, gates and acceptance method

### 18.1 Architecture maintenance already done
The `ml_day` split (Step 8), the production season driver, audit exit codes and ctest labels are done (`docs/engineering-audit-2026-11-18.md`, `docs/engineering-audit-2026-12-01.md`). Five-season byte equivalence demonstrates stability **against a baseline**, not universal PES fidelity. Known differences stay as separate tracked work.

### 18.2 Gates
Gates A, D and E come before and with the Master League UI. Gates B and C come before milestones 11 and 12 (on-pitch play), not before the UI (decision 2026-11-20).

- **Gate A, refactor integrity: met.** Clean Mac build, full ctest with no unexpected skips, baseline-identical audit output, zero naming gaps, reviewed commits.
- **Gate B, milestone 6, live referee hook (before 11):** pinned hash; a safe non-overlapping function-entry hook in a local offline session via the documented Sider adapter; capture real inputs and outputs, route through `src/game/referee/`, demonstrate replacement and compare; document failure handling and rollback; no interaction with protector startup. If blocked, report it; never claim completion silently.
- **Gate C, milestone 7, portable referee replay (before 11):** a provenance-labelled corpus of real referee inputs and outputs; replay headless on Mac; cover boundary conditions; report exactly which inputs were recorded versus supplied. Generic unit tests alone do not meet it.
- **Gate D, milestone 8, host data: met for tested scope.** Host-owned players, teams, competitions and a new Master League world constructed from installed data via the VFS, with no captured snapshot; unsupported data or leagues recorded, not invented. Two parts:
  1. **Exe tables:** Master League rules that are in no data file (development tables, renewal years, draw-pot slots, kick-off table, calendar and duty dates) are read from the owner's pinned exe as a file; hash check first, fail closed (10.2 rule 5).
  2. **New-career construction:** how the game sets up a new career is read statically and checked against fresh captures; both start types (Club Team Lineup and Original Lineup) are constructed by one constructor. Paths that reach unported setup branches raise an explicit constructor issue (no silent default).
- **Gate E, milestone 9a, Mac management UI:** the original menus (10.6; 9b and 9c first) on macOS: club and league selection for all actually supported data; career creation, squad, fixtures, results, tables, transfers, contracts, advancing days and seasons, save/load, reproducible state. Until milestone 11, simulated user matches are labelled headless. Save/load uses the host save (10.8); loading reproduces the same following days as never having saved. Gate E includes the **management lifecycle** (decision 2026-12-01): club change, accepting and resigning a national-team job, and holding both jobs at once, each verified end to end (UI action, World state, the systems that read it, save/load, multi-season run) against an original-game capture of the same action. **Status (2026-12-26): all three are in the port since S1e and checked against captures and the original's own code (`docs/s1e-closure-report.md`); the UI action is still missing, and a dismissal has not been seen in the running game.** Further obligations are listed in the handoff (user lifecycle of offers and negotiations, physical save integration, save migration, idle-user invariants, unsupported gates).

### 18.2a Stage sequence
Order (user definitions, `docs/ml-constructor-plan-2026-11-20.md` section 38; S1e added 2026-12-03): **S1a, S1b, T7, S1c, S1d, S1e, S2, MD1, UI, ME** (T7 split from S1b by the user on 2026-12-23; MD1 added on 2026-12-26; the match engine's slices run beside the other stages). Independent S1c, S1d or S1e research may start when S1b is blocked on captures.

| Stage | Scope | Status |
|---|---|---|
| **S1a** | Standard constructor (Club Team Lineup) from installed files and the pinned exe, no dump-sourced field | **Done** (plan section 33); with K7 and K8 stages |
| **K9** | Original Lineup constructor, same constructor | **Done** (plan section 35); residuals K9-R1..R9 tracked, unreachable ones raise issues |
| **S1b** | Daily and seasonal simulation: every discrepancy of the running career, in batches B1-B10 plus a VM capture list (`docs/s1b-triage-2026-11-29.md`); batches cover post-match state, user-match consumers, scouting and search, squad maintenance and CPU transfers (T7), competition builders, finance, owner objectives, development leftovers | **Done: formally accepted by the user on 2026-12-23** within the scope and limits of `docs/s1b-closure-report.md`. Open items handed over: `docs/s1b-obligations.md`, first section |
| **T7** | The computer clubs' original transfer search as the default (guide 18.8 criteria A1-A8, unchanged); `ml::career_options` switches it on | **Done: approved by the user and closed on 2026-12-23** with three accepted limits. Result, limits and evidence: `docs/t7-checklist.md` |
| **S1c** | Remaining compatibility shortcuts and lower-priority rows (the S1b P2 rows and `shortcut:` markers S1b does not close); each is replaced by an executable-derived rule or kept with a stated reason (unreachable on vanilla data, policy, no reference). Also handed over: the S1b items of `docs/s1b-obligations.md` (first section), the club ranking rebuild and the Football Life 2027 competition faults | **Done: accepted and closed 2026-12-24** (packages A to E merged, chain on master green). State per criterion and accepted limits: `docs/s1c-plan.md` section 7 |
| **S1d** | News, messages and narrative: inventory, message store as World state, event generation, lifecycle, text, owner meetings (N0-N5, 18.10; the dismissal of N5 is part of S1e since the approved plan of 2026-12-24) | **Done: closed 2026-12-25** (packages A to G merged, chain on master green; closing approved by the user in advance on that condition). Criteria, limits and evidence: `docs/s1d-closure-report.md`; plan: `docs/s1d-plan.md` |
| **S1e** | Management lifecycle (L0-L5, 18.10), after S1d; also the dismissal, the coach market, the emergency signing and the rows S1D-1, S1D-6, S1D-9 (coach of the year) and S1D-12 of `docs/s1b-obligations.md` | **Done: closed 2026-12-26** (packages A to G merged, chain on master equal to the approved references). Criteria, limits and evidence: `docs/s1e-closure-report.md`; plan: `docs/s1e-plan.md`. A dismissal in the running game stays to be seen (S1E-6) |
| **S2** | Architecture and quality audit, list below; host integration handed over from S1b: career creation in the program itself, physical save files, restart, migration of old saves | **Closed** 2026-12-27 (`docs/s2-closure-report.md`); packages A to G, `docs/s1-assessment-2026-12-26.md` section 6 |
| **MD1** | First joint step, right after S2 (user, 2026-12-26; 18.15): a career reaches its match day, hands both teams to the match through `docs/ml-me-interface.md` and takes the result back into table, news, fitness, statistics and finances. The match in the middle is a placeholder at first: the reconstructed simulation of results gives the score and the events, a plain test view shows what the match engine can really do by then. Plan with hours and criteria: `docs/md1-plan.md` | **Closed** 2026-12-28 (`docs/md1-plan.md`, "Closing"): the interface and its integration are accepted, not the fidelity of a simulated match; the stand-in stays until slice E of ME |
| **UI** | Milestones 9b, 9c, 9a (10.6); study of the original's graphics: `docs/presentation-plan.md` | **Partly researched** (9b rendering basics); the stage follows S2, and further UI work is sequential task switching (10.6) |
| **ME** | Milestones 10-12 with referee milestones 6 and 7; detailed subsystem planning required first and deferred; its first step is the enrichment review and source decision of 18.13 step 7 | **In work** beside the other stages: slice A (ball and kicks) merged 2026-12-25, slice B (one steered player) merged 2026-12-28 with open points, slice C begun; plan of slices A to E: `docs/me/roadmap.md` |
| **AU** | Audio (user, 2026-12-29): the original's menu sounds, music, commentary, crowd and sounds of play, played from the user's own game files with the original's timing and behaviour. Starts with a study of the formats, of what triggers a sound and of the mixing, with hours and acceptance criteria for the user's approval. Menus need UI-6; commentary, crowd and play need the complete match (ME slice E3). The audio library stays behind a narrow layer, as with the renderer; career and match only report events | **Registered, not begun**; its place in the order is decided by the user at the review after UI-3 at the earliest |

**S2 scope:** open items of the 2026-11-18 audit (its sections 10.2-10.4) and the 2026-12-01 audit; duplicated CMake compilation (shared code in suitably scoped static libraries); CMake structure; machine-specific defaults (absolute paths, `PES_DATA` and `PES_PRIVATE` defaults, the pesrecomp venv path) replaced by portable discovery with overrides; headless build and test without SDL, display or game data (game-data tests clearly skipped, never silently); the optimised verification workflow and byte-identical results preserved; five-season idle-user audit as a tracked run; machine-readable progress reporting; `run_audit()` process state; one owner and one writer per persistent World component; `MlTables` split before ME; one read-only player view and one match-result type before ME; `shortcut:` debt that S1c left, with reasons. Also in S2 (decompiler tooling): the shared query wrapper, type propagation from seeds into both databases, RTTI-derived class candidates reviewed into seeds.

### 18.3 Mac-first portability
C++20 and CMake canonical; SDL3 for presentation, input, device. The rules of 10.2 apply. Original-game hooks and adapters live under `src/hooks/`. The Windows VM is used only when the original executable must be inspected, run or hooked. Reassess licences and provenance before any public release.

### 18.4 Reporting and stopping rules
For every change report: milestone and track, implementation scope, clean Mac build, regression tests, **separate** original-game evidence, remaining unknowns, commit, next smallest falsifiable check; for static research, the cross-platform coverage note (18.13). Do not equate ctest with game fidelity. Do not weaken thresholds or regenerate baselines to mask failures. Stop and diagnose regressions before advancing. Stop for blockers, required VM interaction, significant regressions and baseline-approval decisions; otherwise continue through the approved roadmap without routine approval requests (autonomous execution). After gates A and D, prioritise an actual usable Mac experience over unbounded reverse engineering.

### 18.5 Fidelity policy (decision 2026-12-01)
Goal: an independent, portable engine in the OpenMW / OpenRCT2 / OpenTTD mould that keeps PES 2021's identity and modding ecosystem. Four dimensions:
- **A. On-pitch gameplay (highest):** movement, ball physics, animation selection, input, passing, shooting, dribbling, physical play, goalkeepers, tactical AI, attributes, skills, styles, refereeing, camera. Executable-derived and verified against controlled original-game comparisons; never a generic substitute.
- **B. Mod compatibility (highest):** three tiers, claimed only when demonstrated (11).
- **C. Functional (mandatory):** every player-facing feature and rule (Master League, competitions, contracts, transfers, scouting, development, jobs, objectives, finances, modes). Aggregate statistics never stand in for a missing feature.
- **D. Internal behaviour (flexible):** background systems (CPU transfer and scouting decisions, background development, retirement and regens, CPU finances, simulated results, bookkeeping) may end at validated behavioural equivalence.

Amendments that bind D:
1. The approved baseline and the approval procedure (18.7) stand.
2. **RNG and execution order:** where draw order is already exact it stays exact (it is the replay oracle that attributes regressions). It may be relaxed only for new work in a subsystem that has its own behavioural acceptance test, and the relaxation is recorded.
3. **Behavioural acceptance is written down before implementation**, per subsystem: the captures, distributions, individual decisions and edge cases it must meet, and its response to modded inputs. No fitted constants; no universal percentage tolerances.
4. **Triage before expensive reverse engineering of a background discrepancy:** is it player-facing? does it change the play experience? mod-facing? does it matter to long-term simulation? does it share state with another subsystem? is it worth the cost? If all no, document as deferred research. A known original algorithm is still ported rather than replaced.

Fidelity terms are those of 10.4 (exact, behavioural, approximate, free); implementation status and evidence confidence are separate axes.

Existing verified work stays; this changes the threshold for new investigation, not the quality bar.

### 18.6 Evidence classes and verification methodology
**Evidence classes** (always named in claims; never mixed):
1. **Static analysis:** reading code, decompiles, tables. Supports `probable`.
2. **Oracle equivalence:** an allowlisted ordinary body (6) executed in the emulation oracle against the port, or against a stored result. Supports function-level exactness for the inputs run.
3. **Independent original-game captures:** values, hit counts, dumps and logs from the original game on the VM (9.4). Supports `confirmed` for the captured states only.
4. **Chained replay:** replaying a capture span through the port without per-block resynchronisation, to find the first unmatched draw or state.
5. **Multi-season verification:** the five-season audit and stress runs: invariants and stability, not fidelity.

A second axis separates **where evidence comes from**:
- **Reconstruction-only measurements** (own runs, own seed spreads, self-consistency);
- **Vanilla PES 2021 runtime evidence** (the pinned exe on the VM);
- **Modded-fixture evidence** (e.g. FL27). **FL27 never establishes vanilla fidelity.**
PS4 readings are a fourth source with their own confidence (8.1).

**Methodology**
- Focused tests while developing. **Gates once per integration (merge), not per edit:** full ctest (no unexpected skips), the five-season audit with step trace, the idle-user audit, naming coverage; compare metrics, log, state and steps against the approved baseline (`private-reference/remediation/gates.sh`, optimised build directory). Do not build in the gate build directory while gates run.
- **After every merge** (user, 2026-12-26): the light checks (`src/tools/light_checks.sh`: build, unit and naming tests, names, dashboard, handoff), and the full pass again unless `src/tools/same_inputs.py compare` proves by hashes that every input of the merged tree equals the inputs of a green pass (program, tests, captures, game files, scripts, compiler). `same_inputs.py record` runs before and after each full pass. Nobody decides this by judgement; anything the script does not know counts as different.
- Report passed, failed and skipped separately; tracked known failures are listed apart and never hidden; a required gate never silently skips.
- **Multi-seed spreads:** where a distribution is compared with the original, run 10 seeds from the same start and report each result, min, max, mean, median and standard deviation. The spread is the reconstruction's own variability and is **never presented as the game's variability**. Day-to-day variation inside one game run is not run-to-run variation. Independent original-game runs from the same state are consolidated into VM captures; without them acceptance is **provisional** and the limitation is stated. No invented confidence and no universal tolerance.
- **Multi-season audits** (standard and idle) check invariants: no new invariant category, no duplicate squad membership, no orphan records, no squad above the game's limits. Pre-existing exceptions are documented apart; unsupported-path reports are kept apart from failures.
- **Determinism:** state-hash coverage and session-snapshot tests (10.8) extend to every new state.
- A suspected pre-existing regression is reproduced on an earlier revision before it is called unrelated.
- No fitted constants, hardcoded reference outcomes or special cases to pass tests. Preserve confirmed original behaviour including bugs, edge cases, ordering, RNG consumption and numerical semantics. Unsupported functionality is explicit.
- Do not claim universal equivalence from a limited set of captures. Wording matters: "exact on the captured switch", not "exact".

### 18.7 Baseline promotion and historical references
- A change that moves the approved baseline is **proposed**, not merged: the evidence, the gate diff, and the **earliest-divergence attribution** (the first divergent step, separated from downstream differences). Individual attribution of every downstream change is not required when the owner approves; the confirmed first divergence stays separate from observed downstream differences.
- **Approval is the owner's** (user approval procedure). On approval: a **reproduction run** (gates run again on the same code; every comparison must match) before promotion; then merge, post-merge gates, new reference files, provenance record (5.1), documentation update.
- Historical references are kept, labelled historical, and are not gate targets for current code. Each baseline has a scouting-off companion reference where scouting is optional in the audit.
- **The next migration of the references has fixed content** (user, 2026-12-27): the two defects S1b-M2 and S1b-M3 of simulated careers and the check of what follows from them, by the list in `docs/s1b-obligations.md`, end of section 4. No proposal without them.
- A **representation-only refresh** (state-file or hash schema change, no behaviour change) requires all behavioural outputs (metrics, logs, step traces, decisions) to remain unchanged. Only the representation files are refreshed, with owner approval and a provenance record (5.1).
- **Never change a test expectation or reference to accommodate a failing implementation.** Baseline-changing corrections require original-game evidence or an executable reading, attribution, and approval.

### 18.8 Acceptance for promoting CPU transfer agents (T7; live record `docs/t7-promotion-assessment-2026-12-05.md`)
T7 is the port of the CPU agents' transfer system. Its current status is governed by the assessment document, not by this guide. Criteria approved by the owner (2026-12-07):

| ID | Criterion (summary) |
|---|---|
| A1 | Every implemented rule derives from executable evidence; unsupported paths reported, classified and tracked; no fitted constants or invented rules |
| A2 | Per-pass equivalence: exact replay where complete state and generator state exist; otherwise behavioural agreement reported apart; counts alone never support an exact claim |
| A3 | Window volumes like for like (daily and cumulative; free, loan, permanent; age and rating distributions; club-less pools; process activity; squad replenishment); 10-seed reconstruction spread (18.6); independent game runs approved in principle; no tuning of remaining gaps; provisional without them |
| A4 | Standard and idle five-season audits agents-on: no new invariant category |
| A5 | Determinism: session-snapshot tests and state-hash coverage extended to new agent or negotiation state |
| A6 | Load semantics: search-index lifecycle and club-list lifecycle (shortcut stays explicit until verified) |
| A7 | User club: pending offers, acceptance, rejection, expiry, negotiation state, completed deals and their finance and squad consequences are read and reconstructed; skipping them silently is not acceptable for playable ML (acceptable only temporarily in development, reported); requirements for background promotion and for playable ML stated separately |
| A8 | Modded database fixture for five seasons (FL27 database, taken from the owner's VM): transfer activity, replenishment, eligibility, persistence, database-driven selection, vanilla-assumption audit; secondary, tests database compatibility under v1.01.00 rules, never replaces the baseline |

Promotion needs: the final agents-on gate comparison, a recommendation and **owner approval**. The host default does not change without approval. **Approved on 2026-12-23** (`docs/user-decisions.md`): the search is the career default. Status per criterion and the accepted limits: `docs/t7-checklist.md` sections 1 and 2.

### 18.9 FL27 and modded-database compatibility
FL27 runs only on the owner's VM, so its database and dumps are taken there (the VM is the data source). The reconstructed simulation executes on the Mac host in offline runs (Unraid only for headless verification offload, 4). The fixture is the SP Football Life 2027 database (private copy under `private-reference/`, install never modified), run under reconstructed PES 2021 v1.01.00 rules. FL_2027.exe is not the pinned exe and is not analysed. The criteria (`docs/fl27-acceptance-criteria-2026-12-07.md`) are applied **per team class from the game's own team fields**, never by a universal rule: static audit of capacities and vanilla assumptions (start from `docs/ml-constructor-plan-2026-11-20.md` section 12), references on the constructed World, start state from a season switch, five-season runs with agents on and off. Capacity claims taken from offset arithmetic stay `probable`. Precedence between duplicate tables in two CPKs is a recorded **guess** until the game's rule is read. Stop for review before substantial loader changes.

### 18.10 S1d and S1e milestones (live plan `docs/ml-career-lifecycle-plan.md`; approved 2026-12-03)
S1e is a separate stage between S1d and S2. Playable Master League is not complete until every milestone passes its acceptance criteria. Binding design rules: simulation, event generation, persistent state and management actions are independent of the UI; a management transition (club change, national job accepted or resigned, sacking) is **one shared lifecycle operation** that updates every affected system coherently; events and messages are data with a lifecycle and no presentation; every behaviour is read from the executable first and then captured; new state lives in the World, the save, the hash and survives a career restart; a path that reaches unread behaviour reports it as unsupported.

| ID | S1d: news, messages, narrative |
|---|---|
| N0 | Inventory of every poster and message id (read only) |
| N1 | Message store as World state (layout, free-slot rule, caps, eviction), save/load round trip |
| N2 | Event generation by poster group, per-day capture comparison |
| N3 | Message lifecycle: read state, expiry, answers and timeouts |
| N4 | News text and parameters resolved from the owner's installed data |
| N5 | Owner meetings, season objective assignment, job security, sacking |

| ID | S1e: management lifecycle |
|---|---|
| L0 | Read the offer generators and the accept, decline and resign handlers |
| L1 | Club job offers and club change |
| L2 | National-team offers, accept and decline |
| L3 | Simultaneous club and national management |
| L4 | Resigning the national job |
| L5 | Lifecycle under save/load (pending offers, held jobs) |

Captures needed for these are in the VM capture queue.

S1e scope additions (user decision 2026-12-10): club changes, managerial employment, dismissals, resignations, national-team appointments,
international squad selection, simultaneous club and national management, and the persistence of the managerial career history,
wherever the original game supports them. When S1e begins, investigate reuse of CoachContract, CoachTeamContract and the contract
station (kinds 2 and 3 are coach contracts); do not assume club and international appointments share one mechanism. Use the Windows
executable and the PS4 EBOOT (18.13), particularly for protected, ambiguous or hard-to-reconstruct lifecycle functions. Detailed S1e
acceptance criteria are written when the phase begins.

### 18.11 Production engineering standards
- Maintainable, idiomatic, platform-agnostic C++: clear typed structures, explicit ownership, RAII, const correctness, narrow interfaces. Search for existing functionality before adding code; prefer shared implementations over duplicated rules.
- Focused modules and functions; no unnecessary abstractions, wrappers, speculative infrastructure or global mutable state.
- Production code never depends on captured dumps, oracle outputs, debugger snapshots or the original executable being executed (reading exe tables as a file is the allowed exception, 10.2).
- Represent original state semantically; raw offsets and reverse-engineering detail belong to research tools and documents.
- Maintain a written distinction between fidelity levels (exact, behavioural, approximate, free; 10.4) and, separately, implementation status (including unimplemented), and a current progress inventory that separates research, native implementation, verification, residual obligations and deferred work.
- Fail closed in research and emulation tools: never substitute missing memory or dependencies with invented values.
- Review implementation quality, not only functional correctness, before integration.
- Do not hardcode assumptions that restrict custom teams, leagues, competitions, players or UI layouts.
- **UI and modding architecture** (10.6, 11): original UI resources reused wherever technically possible; reverse engineer a format before introducing a replacement; all resource access through the VFS and a central resolver; layered overrides without modifying the owner's installation; compatibility with CPK patches and livecpk conventions investigated; documented, stable gameplay and UI extension APIs; Lua scripting investigated for custom screens, events and gameplay; no recompilation needed for community modifications; no proprietary assets embedded in anything distributed; vanilla behaviour when no mods are enabled.

### 18.12 Settings coverage audit (S1b closure requirement; user decision 2026-12-10)
Scheduled after A7 paths U, L and I and before S1b closes: one bounded, primarily static investigation. Simulation-affecting settings
must be implemented and adequately verified before S1b closure; unresolved exceptions are listed explicitly.
- **Detailed scope:** career-creation settings, Master League settings, and system-save settings the simulation reads. For each: original
  name, values and default; storage location, field type and persistence; effect class (career creation, simulation, presentation,
  match gameplay, application); readers and writers; port coverage; confidence and open research. Use the Windows exe and the PS4
  EBOOT where useful (configuration tables, settings-dependent branches, protected functions; 18.13).
- **Inventory only:** every other global setting (camera, sound, controls, display, ...) by name and class, for the phase that needs it.
- **Priority settings:** currency, transfer frequency, negotiation difficulty, development settings, starting budgets, transfer-window
  restrictions, and any other setting a simulation path reads. Known setting-like fields already in the port: the income-scaling byte
  EditData 0x1789487, the creation coach +0x17B54D4, Finance_InitBudgets' starting budgets.
- **Evidence:** each setting is marked static-only or captured. Runtime captures are targeted at the consequential simulation settings,
  not a full career per value.
- **Currency:** keep the internal integer representation (1 unit = EUR 100, FINDINGS 2026-11-07). Extract the original conversion and
  rounding rules and verify whether any simulation path reads the currency setting; compare Windows and PS4 where identifiable. No live
  exchange rates. Presentation-only: implementation deferred to the UI phase, data requirements documented first.
- **Architectural requirement:** distinguish original career settings, internal development switches (scout_day, user_renewals,
  agent_transfers and the other MlOptions flags) and presentation preferences. No configuration refactor during the A7 work.

### 18.13 Cross-platform research policy (user decisions 2026-12-10 and 2026-12-11; ongoing)
The pinned Windows exe and the decrypted PS4 eboot (native IDA database `private-reference/ps4/ida-native/eboot.i64`) are both active
static research targets. Windows is the behavioural authority for Master League and the target of runtime verification; it is not
automatically the preferred static source. PS4 is not a fallback reserved for Windows failures.

Procedure for every substantive static investigation (a mechanism, a function group, or one consequential ambiguous function):
1. **Select the source.** Before reading, note which binary should give the clearer evidence and why. PS4 is the natural first choice
   when the Windows body is protected or ineligible (allowlist, section 2), Hex-Rays drops arguments or mangles varargs, floating-point
   or SIMD code is hard to read, or the mechanism is large and unread. Windows is the natural first choice when names, seeds, sigs or
   runtime captures already anchor it. Either binary may be the primary static source when this is justified.
2. **Map early.** At the start of the investigation, query the enriched PS4 reference first (`src/tools/ps4ref.py`: accepted
   Windows-PS4 pairs, classes, field layouts, constructors, vtables, indirect calls; `docs/ps4-reference.md`), then map the remaining
   root functions of the closure to PS4 (shared callees, distinctive constants and tables, strings, call-graph shape, sigs; tools
   `ida_query.py --platform ps4`, immediate scans). Automatic pairs and layouts are candidates, not equivalence. Record each attempt,
   successful or not, with its method. Mapped pairs start as `guess` Windows equivalence until checked (8.1).
3. **Read the clearer body; check the other.** Read the primary source in full. Use the other binary to settle ambiguity: dropped
   arguments, operation order, float or double precision, constants, tables and branch boundaries. Do not re-read trivial functions
   in both binaries.
4. **Corroborate consequential findings.** A reading that supports a `probable` or `confirmed` claim, a fidelity class or ported
   logic is corroborated by the assembly, the other binary, the other decompiler or runtime evidence (7.6). PS4-derived logic enters
   `src/game/` only after a Windows reading or an original-game capture corroborates it (8.1); Master League behaviour is verified
   against the pinned Windows exe.
5. **Record differences.** Platform- or version-specific differences (layout offsets, inlining, constants, branches) go into
   FINDINGS with both addresses; structural similarity never establishes behavioural equivalence.
6. **Keep identities apart.** PS4 addresses (platform, image base, RVA) and the three confidences (PS4 identity, Windows equivalence,
   behavioural equivalence) go to `db/seeds/ps4/`; no PS4 address in Windows seeds; Windows names are never applied to the PS4
   database. IDA / Ghidra roles (7.6) and `db/` as the authoritative names database are unchanged.
7. **Match engine.** When ME reconstruction starts, assess per subsystem whether PS4 should be the preferred static source (8.1). Before
   any new exploratory ME investigation, review the enrichment findings (`docs/enrichment/README.md`: ME entry-point index, clusters,
   RTTI and class layouts) to list the regions already understood, the reliable anchors and the open regions; decide then whether to
   reactivate the enrichment workstream as a parallel targeted research session, and whether evidence other than a Windows reading
   (captures, behavioural tests against the original game) may admit PS4-derived logic for a subsystem (explicit user decision).
8. **Feed back.** New identities, PS4 mappings and confidences go to `db/seeds` / `db/seeds/ps4` (the only source of truth);
   `rebuild_names.sh` ends with the reference's incremental refresh (`src/tools/enrich/refresh.sh --no-export`), so they become
   searchable without a manual step. The public export `docs/ps4-eboot.json` stays a deliberate step of the enrichment branch.

Reporting: every static research report, session handoff and FINDINGS entry for a substantive investigation carries a short
cross-platform coverage note (Windows functions or groups read; PS4 mappings attempted, succeeded, failed; PS4 functions read; useful
findings or differences, including what the enriched reference settled; reason for Windows-only analysis where it applies). Acceptance criteria for a new substantive mechanism name
the intended static sources (Windows, PS4, both) and the verification approach. No quotas, no redundant analysis of trivial functions,
and no reopening of completed investigations only for PS4 corroboration.

### 18.14 Numerical fidelity policy (session 108, 2026-12-10; user-approved experiment, adoption pending review)
Evidence: probe 100 (record 0x1BAD's offer value 6,211 / cap 7,905 in the game, 6,155 / 7,849 in a port build that fused
`morale * 0.7f - 50.0f`); the original executable's game code contains no FMA instruction (scan of 194,152 functions: 120 packed FMA4
`vfmaddps` in three functions of one vectorised library kernel, 0x14237F570..0x142387C30, nothing in simulation code); experiment
s108fpc / s108fpcoff (`-ffp-contract=off`, same commit as the control s108b / s108boff) removed all 31 fused instructions of the
control `libpes_game.a` and left every gate output identical (FINDINGS "session 108 (continued)").
1. **Compiler:** no automatic contraction of multiply and add, on every compiler (`-ffp-contract=off` for clang and GCC; MSVC
   `/fp:precise` without `/fp:contract`). Set once in `CMakeLists.txt`; `tests/engine/fp_policy_test.cpp` fails if a build contracts.
   No `-ffast-math`, `-Ofast`, `-funsafe-math-optimizations` or reassociation flags.
2. **Explicit fused operations:** none in ported game code, unless a function of the original uses an FMA instruction (none found in
   game code); then `std::fma` at exactly that step, with the address in a comment.
3. **Operation order:** keep the original's instruction order for every float step (`(B + C)` then `A + that` stays as written);
   no algebraic rearrangement, no hoisting that changes evaluation order.
4. **Intermediate precision:** single-precision steps stay `float` (each `mulss` / `addss` rounds to float); double only where the
   original uses `sd` instructions; conversions as the original (`cvttss2si` = truncation toward zero, `cvtss2si` = current rounding).
5. **Rounding mode:** round to nearest even (the default); nothing changes MXCSR or the C rounding mode.
The per-file `#pragma STDC FP_CONTRACT OFF` lines stay as documentation of the steps they protect.

### 18.15 Progressive playable integration and human acceptance (user, 2026-12-26)
Aim: faults between the parts of the game and faults of play are found when a part is joined, not when the whole game is put together. Applies to every plan written after S2 and slice B of the match engine; neither of these is extended by it.

**Four dimensions of acceptance, reported apart:**

| Dimension | Question | Shown by |
|---|---|---|
| Automated correctness | does it do what its tests say, every time? | ctest, gates, replays |
| Fidelity | does it do what PES 2021 does? | static reading, oracle, captures (18.6) |
| Integration | do the parts work together over real transitions? | one run through all parts involved, without data made up between them |
| Play | can the user do what the milestone promises, and does it play like the original? | a human test with a recorded verdict |

None stands in for another. **Fidelity is the first standard:** an impression of the user ("too slow", "too easy") starts a comparison with the original. If the port equals it, it stays; if not, it is a fault. Nothing is tuned by feeling.

**Human tests.** A task list of 15 to 30 minutes, written before the test: what to do, what to look at, what is a placeholder. Verdict, date, version and findings go into `docs/playtests.md`. A milestone without anything visible (a build package, a change of structure) is tried by a short replay of the last playable state. The user's time is asked for in fixed appointments, not for errands a script can do.

**Problems found in play.** Where practical, a playable program can write down what is needed to repeat a problem: state at the start, seeds of all generators, the sequence of inputs, version of the program. A finding is repeated first, then compared with the original, then repaired; a confirmed fault becomes an automated regression test where practical, made from that record.

**Temporary presentation.** Only for the match and for test views; menus are recreated from the original at once. Light (plain shapes, numbers), reusable for every slice, and drawn from the engine's real state through a read-only view. It computes nothing that belongs to the game, and it does not decide the choice of a renderer (10.2 rule 7).

**Placeholders.** A part that stands in for something not yet reconstructed. It is called placeholder in its name, in the program's output and in documents; it lives apart from reconstructed code; it never counts as reconstructed, ported or verified. Its row in `docs/s1b-obligations.md` section 10 names what it replaces and which milestone removes it. A milestone does not close while a placeholder it should have replaced is still there; keeping one longer is the user's decision.
