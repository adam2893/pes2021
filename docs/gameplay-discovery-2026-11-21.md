# Match engine discovery pass (2026-11-21)

A bounded, read-only pass (about 1.5 hours) to find where PES 2021's match behaviour is data-driven and where it is compiled in, as a roadmap for the gameplay reconstruction after the Master League constructor. Nothing extracted is committed: copies are under `private-reference/gameplay/`. Each item is labelled **confirmed** (seen in the files or the exe), **probable** (strong evidence, not read) or **guess**.

## Method

- VFS: the tables of contents of every installed CPK (`Data/*.cpk`, `download/dt80_100E_x64.cpk`), 88,388 entries (`private-reference/gameplay/cpk_index.txt`), with `src/tools/analysis/cpk_ls.py`.
- Exe: string search and RIP-relative cross-references in the main code section, the call graph (`private-reference/callgraph/`) and `function_report.py`.
- Community evidence: `pes-gameplay-editor-master` (GPL-3.0, read only), the Handball mod's `handball.lua` (Sider module with engine addresses), the Ec26 gameplay mod.

## Version note

Every function address in the Handball mod's 1.07.01 list (about 20) is an exact .pdata function start in the pinned exe, and the mod's foul-candidate setter `0x50EE40` is our `FoulEventWriter` `0x14050EE40`. So the pinned exe has the 1.07.01 code layout although its version resource says 1.1.0.0. **probable** (address agreement); every community address still needs its own check.

## Ranked findings

| # | Item | Where | Subsystem | Evidence | Parse now? | Value for match behaviour |
|---|---|---|---|---|---|---|
| 1 | Match constant files `constant_match`, `_player`, `_team`, `_stadium`, `_shootAging`, `_positionCK`, `_positionPK`, `_tutorial`, `_tutorialConsole` | `dt18_all.cpk: common/match/constant/*.bin` (dt80 does not override) | AI, set pieces, cameras, CPU level, team tactics | **confirmed**: WESYS (zlib) containers; header (section count, 8, data start), then (length, name offset, data offset) per section; sections named after engine modules (`gk.o`, `shoot.o`, `tackle.o`, `press.o`, `trap.o`, `throughpass.o`, `cpuLevel.o`, `teamEmotion.o`, `basePosition.o`, `defenceMark.o`, `lineBreak.o`, …) | containers yes; values need the schema (#2) | very high: the tunable parameters of player AI, team AI and match rules |
| 2 | Compiled JSON readers for every constant module (the schema) | `.trace` around `0x141E62000`-`0x141E90000`, e.g. `0x141E63980`; 289 field-name references from `0x141E638EF` | all constant modules | **confirmed** (disassembly): `get_member(json, "name")` `0x1403842A0`, `get_double` `0x140384750`, `cvtsd2ss`, store at `[struct + offset]`; nested paths (`gage.addBackSpin` at +0xC) | an extractor over these functions gives name, path, type and offset per field | very high: decodes #1 (see the schema results below) |
| 3 | Module table (development JSON path, handler) | `0x142B48CA0` (match modules) … `0x142B49810` (team modules); paths `DevelopData/common/match/constant/<group>/<module>.json` | all | **confirmed** table; the handler pointers (e.g. `0x141E736E0` for `ball`) jump into `.impdata` (protected stubs: not followed) | list yes | high: the complete module list (correction, same day: `ball.o`, the `animeAging*`, `rating`, `diagonalRun`, `pullAway` and `pairAnime` sections are shipped; an early name parse clipped them) |
| 4 | Ball constants field names | `.rdata 0x142B4F9C0`… (`addBackSpin`, `topSpinRot`, `backSpin`, `sideSpin`, `topSpin`, `kickPowerParameter`, `paraRate`), `0x142B56EF8`… (`boundCheckFrictionAddRate`, `dragSpeedMin/Max`, `frictionRollRateMax`) | ball physics | **confirmed** strings, read by #2 | via #2 | high: ball spin, kick power and friction parameters |
| 5 | Animation selection tables `Animetable`, `Freemove`, `Freemoveoption`, `Movetable`, `Idletable`, `Kickinfo`, `Parametricblendtable`, `Slidedribble` | `dt13_all.cpk: common/anime/AnimeTable/bin/` | motion choice, movement, kicks | **confirmed** files; format not read | no | very high: PES movement and ball play are animation-driven |
| 6 | Motion info `BallData`, `HitData`, `SubHitData`, `CancelData`, `FootType`, `JumpData`, `RotData`, `PivotInfo`, `PivothitInfo`, `JointPosInfo`, `NoballFrameInfo`, `NoballMotionInfo`, `NoballFootprintInfo`, `HoldData`, `DangerData`, … | `dt13_all.cpk: common/anime/Mbinfo/bin/` | ball contact timing, collision, cancel windows | **confirmed** files | no | very high: when and where each motion touches the ball |
| 7 | `anim_infos.json` (15.7 MB, plain JSON) | `dt13_all.cpk: common/anime/Mbinfo/json/` | animation metadata | **confirmed**: begins with `lists` (`democonnect_state`, `skeleton` bone names `sk_hip`, `sk_thigh_l`, …) | yes (JSON) | high: names and enums for #5/#6, likely the source of the binary tables |
| 8 | Handball mod engine map: touch record (`ObserverBallTouch` hook `0x140A17DBF`), ball info (+0x2910 contact player, +0x2954 contact position), `match::Player*` table `0x1436F3FC0`, collision capsules (Player +0x7E8 → AnimeCollision → 11 capsules) | `Handball Mod …/handball.lua` header | runtime ball and player structures | **probable** (community, 1.07.01 offsets that agree with our exe) | n/a | high for probes and the oracle |
| 9 | Foul candidate (0x44 bytes at Judge +0x14: offender, fouled, type, restart 5 FK / 6 penalty, kind 1 offside / 2 foul / 3 no-victim, judgement 1 / 3 yellow / 4 red, position, frame) and the whistle delay of 42 frames | same | refereeing | **probable** (community); the setter `0x14050EE40` is our `FoulEventWriter` | n/a | high: ties our referee port (`Referee_Judge_PackageFoulEvent` `0x1405B8000`, severity `0x1405B6800`, thresholds `0x1405B82E0`, zone `0x140A72E70`) to the call path |
| 10 | Offside candidate builder `0x5B6660`, indirect-kick builder `0x5B83B0`, advantage check `0x50DD10`, pending-offside cancel `0x50DF20` | same (RVAs; +0x140000000 in our exe) | refereeing | **probable** (community) | n/a | high: offside and advantage, next to our referee functions |
| 11 | Body motion archives `body_anime_file0-9.mtar` (about 30 MB), skeletons `body_anim_skel.ask`, `body_high_skel.ask`, `body_render_skel.ask`, rig `body_skel.frig` | `dt13_all.cpk: common/anime/FoxAnim/Body/` | animation clips | **confirmed** files (Fox engine formats, not read) | no | medium-high (motion curves; needed for timing) |
| 12 | Face and hand sequences, `Hitframes`, `Sequenceinfo` | `dt13_all.cpk: common/anime/FHSequence/bin/` | animation | **confirmed** files | no | medium |
| 13 | `playerID` tables `Definedatatable`, `Derivationdatatable`; `MatchAnimeDefinedatatable` | `dt13_all.cpk: common/anime/playerID/bin/`, `Mbinfo/bin/` | per-player motion assignment | **confirmed** files | no | medium |
| 14 | Engine physics field names `friction`, `restitution`, `defaultFriction`, `defaultRestitution`, `SetFriction`, `SetRestitution`, `isNoGravity` | `.rdata 0x142A50E00`-`0x142A51F50` | generic physics engine (Havok-like objects) | **confirmed** strings; use not traced | no | low-medium (probably not the ball model, which #4 covers) |
| 15 | Stadium collision `hit_stand.hkx` (Havok), 6 stadiums | `dt15_x64.cpk: common/render/model/bg/hit/stadium/st0xx/` | stands collision | **confirmed** files | no | low |
| 16 | Gameplay editor mappings (PES 2018 layout) for 30 modules, incl. all team modules | `pes-gameplay-editor-master/pes_ai/mappings/18/` | field names | **confirmed** files (GPL-3.0); version 2018 | read-only reference | medium: cross-check for #2 |
| 17 | `cpuLevel` (1,104 bytes in `constant_match`), referenced in code at `0x141CAF9C6`, `0x141D03D82`, `0x141D7DCBC` | exe plus #1 | AI difficulty | **confirmed** references | via #2 | high for difficulty levels |
| 18 | `Kickinfo.bin` (2,416 bytes) | #5 | kick parameters per kick type | **confirmed** file | no | high (small, a good first decode target) |
| 19 | Ec26 mod parameters (foul threshold, card probabilities, friction, inertia, …) | `PES 2021 Ec26 Gameplay mod/…/ec26.lua` | refereeing, physics | **guess**: they are set as fields of Sider's `set_match_settings` table, most of which are not standard Sider fields as far as known, so they may have no effect | n/a | low (names only) |
| 20 | Fox material parameters `material_params.fmtt` | `dt00_x64.cpk: Fox/Asset/#Win/` | rendering | **confirmed** file | no | low for gameplay |

## Answer to "data files or compiled constants?"

Both, with data first: the match engine reads its AI, team-tactics, set-piece, camera and difficulty parameters from `common/match/constant/*.bin`, compiled from per-module development JSON whose readers are in the exe (#1-#3). Movement and ball contact are animation-driven through the `common/anime` tables (#5-#7). Refereeing decisions are code (our referee port and the Handball mod's map), with thresholds partly in code tables.

## Suggested next steps (after the constructor milestones)

1. A schema extractor over the readers of #2 (static, from the disassembly pattern above): field path, type and offset per module; decode the shipped `.o` sections and dump the compiled defaults of the missing modules. Small and high value.
2. Decode `Kickinfo.bin` and `BallData.bin` against `anim_infos.json` names.
3. Check the Handball mod's structures on our exe with one capture during a match (ball info, touch record, foul candidate); then run the referee path in the emulation oracle.
4. Inventory only for rendering and animation formats (`.mtar`, `.ask`, `.frig`, `.fmdl`, `.ftex`): formats are Fox engine ones with community tools.

## Schema extractor results (2026-11-21, same day)

Tools: `src/tools/analysis/json_schema.py` (reader catalogue) and `json_schema_assign.py` (module assignment hypotheses). Output stays in `private-reference/gameplay/schema/` (derived from the exe).

**Reader catalogue** (**confirmed** mechanics, disassembly): the readers in `0x141E50000`-`0x141EA0000` use four accessors on a JSON value whose type byte is at +8: `Json_GetMember` `0x1403842A0` (key string), `Json_GetIndex` `0x1403841E0` (element), `Json_ToDouble` `0x140384750` (stored with `cvtsd2ss` as a 4-byte float, 1,368 fields), `Json_ToInt` `0x140384810` (4-byte integer, 294 fields) and `Json_ToBool` `0x1403846D0` (1 byte, 265 fields). 1,927 field stores in 84 reader functions (of 991 functions in the range), each with its JSON path, conversion, store width, destination offset and instruction address. 177 fields sit under an array path (`[?]`): the walk is linear, so only the first element's offset is recorded; no sub-reader calls were detected.

**The 289 field-name references** belong to these readers; the field names are keys passed to `Json_GetMember`. No shared parser or serialiser uses them (every reference is followed by a member lookup in the same function).

**Binary representation** (**confirmed** for the sections tested): a shipped `.o` section is the runtime struct without its first 8 bytes (the readers store from +8), padded to 16 bytes. For 18 sections assigned by names, every field's bytes at (offset - 8) pass the type check (515 of 515: bools 0 or 1, floats finite and in range, integers moderate) and the aligned span equals the section length.

**Module assignment** (hypotheses, independent signals: exact aligned size, all field types pass, field-name overlap with the GPL editor's 2018 maps): of 227 shipped sections, 22 strong (size, types and names), 6 unique on size and types, 11 ambiguous (mostly 16-byte one-field sections that many one-field readers fit), 188 without a reader of that size. The unmatched ones are the large or repeated modules (`ball.o` 1,040, `ballplayer.o` 75,120, `trap.o`, `cpuLevel.o`, `rating.o`, `feintCommand.o`, the 84 stadium sections of 432 bytes, the 15 position sections of 368, the tutorials): their readers have arrays or sub-structures the linear walk does not follow, or are outside the scanned range.

**Not done (deferred):** array strides and loop bodies; nested sub-structures; readers outside the range; decoding values. The next step is loop and sub-reader handling in `json_schema.py`, then the assignment run again.
