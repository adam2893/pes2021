# Register of open obligations

The one list of what is open, by the milestone that owes it. Every row here is current; nothing else in the project counts as open work. Rebuilt on 2026-12-26 after S1e, by the user's order; everything finished or superseded is in `docs/s1b-obligations-archive.md` with a verdict per line (evidence only).

Older documents that cite "the first section", "section A" to "D" or a "session ... updates" part of this file mean the archive; ids (HOST-1, S1D-10 ...) are the same in both.

Rules: an item gets a row when it is found and leaves this file, into the archive, when it is done or accepted. A row names its effect on a career and the kind of evidence there is. Evidence kinds: **runtime** (seen in the running original or its captures), **emulator** (the original's own code run apart from the game), **static** (read, not run), **fit** (a rule of ours that fits captures; the original's code is not found).

## 1. In work

| Id | Item | Effect | Evidence | State |
|---|---|---|---|---|
| S2-B-1 | The second question of the first press conference (scenes 0 to 5): which answer the record keeps, and whether the other one changes anything | 30 points for the first of the three answers at most | static: texts and the effect table; the screen is not read | UI milestone; the program names the question and takes no answer |
| S2-B-2 | An offer made on 1 July 2020 in a career that starts in August lapses before anyone answers it, without a mail | an offer on the first day is lost | tests of the port; the original skips the whole transfer step while its August-start flag is set (static, S1b), a first day with an offer was never captured | runtime question, queue row 36 |
| S2-B-3 | Commands of the original without a function in the career code: releasing a player (1), and 8, 0xA, 0xE, 0x11; squad numbers (line-ups by hand: UI-L1); which skills the training menu leaves out; the sentences of the owner's objectives | not possible in the program, or shown by internal names | the dispatcher's list (static) | UI milestone, with the menus that hold them |

## 2. S2: architecture, quality, host integration

Closed on 27 December 2026 (`docs/s2-closure-report.md`); nothing is owed here. Its last two rows, S1E-3 and FL27-1, belong to section 3, the limits of package A are the rows S2-L1 to S2-L3 in section 6. Not tried yet: a build on Windows and Linux.

## 3. UI and modding stage

| Id | Item | Effect today |
|---|---|---|
| **S1E-9** | **Manual choice of the national squad:** the squad menu's command. The original's replacement of injured players (message 0x03) is in a branch the game never reaches and is reported if it ever is | the squad is always the automatic one |
| **S1E-10** | **Line-up setting of the user's club** (formation +0x257): the port knows 0, which every new career has. With 2 the original orders the reserves differently after a player joins, and on a match day makes a new line-up instead of repairing it (seen in captures of probes 45, 51, 75, 114); who writes the setting is not read | none until the menu exists |
| **S1D-10** | **Mails:** the career program writes a mail for each message of the day with the original's texts (`ml/career_texts.h`); it forgets them when it ends. Open: the pass that sends mails at a stop (0x14133B1B0), the mailbox of 128 (EditData +0x181ED6C) and its place in the save, mail 5, the 24 mails that tell a state and no message, **the three mails of the manager's career: offers of clubs, offers of nations, the dismissal with the last day for a new club**; the draws of scenes 180, 181 and 184 | mails of the day only, in the program |
| S1D-7 | Message 0x3A follows a mark the manager sets on a player in a menu (0x140AC7170, 80 entries at +0x1719B84) | message missing |
| S2-P3 | The finance screen's two latest notices (0x1415692B0, EditData +0x16F0ADC, also written at a change of club): the bonus of a match, and by how many percent star players raised the month's gate | not shown; the money itself is right |
| S1D-8 | The report of a stop (0x141275C80) and the followers its entries bring (0x1421847A0) | the shown total of followers grows by scenes only |
| S1D-9 | Mail 16 about the coach of the year, call 0x132 of 0x1412F7180 when the manager wins (not read), a winner's marks in squad history and development entries (0x140FCD3E0), two news lists of scenes 196 to 199 (0x144B264D0), a split season's last part | none in the simulation |
| S1D-11 | 18 story scenes without effect stay closed (`docs/s1d-scenes.tsv`); 16 need a capture with an open negotiation | optional |
| S1E-2 | Words the original writes at a change of club and no ported rule reads: +0x181C1A0, +0x181C1A8, +0x1872AA4, +0x1824474, +0x1798AC0 / +0x1798AC4, +0x181ED2C, the 40-row and 80-entry tables of the club set-up | none known |
| S131-3 | Setting for salary and currency display | display only |
| S131-5 | The settings screen must leave the current day's stop as decided before the change | none until the screen exists |
| UI-L1 | **Choosing the eleven by hand:** the exchange of two places is part of the original's match-plan screen (looked at for MD1 on 27 December 2026, not readable within the agreed hour). Put off by the user on 2026-12-27 until that screen is investigated in this stage; no rule of our own before | the game picks the manager's line-up |
| UI-T1 | How the menus edit the terms of an offer, and which clubs the request menu lists (`menu::TeamSelectRequestML`): the rules behind the commands are in the port, the menus' own limits are not read | scripted users give terms directly |
| UI-R1 | **Decided on 2026-12-29 (user): SDL3 GPU, behind a narrow layer of our own** (`docs/user-decisions.md`; evidence `docs/ui-renderer-comparison.md`; programs, versions and build `src/tools/ui_trial/README.md`). Looked at again only if a substantial limit appears | none |
| UI-R2 | **Study of the original's graphics (user, 2026-12-26):** rules, tools, verification and the first capture test in `docs/presentation-plan.md` | study done on 2026-12-28 (`docs/ui-study-2026-12-28.md`); its roadmap UI-1 to UI-7 is approved |
| **UI-R3** | **Differences of the original's shaders on the M1.** Confirmed: 28 of 957 pixel shaders and 22 of 257 corner shaders give other results on the M1 than on the Arc card; on the same card all 921 compared agree, so the step from the game's files to Vulkan's form is sound; 20 of the 22 corner shaders have infinite or undefined values from made-up input. **Cause open:** the last step to Metal's language, Apple's compiler or the graphics card. SDL and bgfx ran the same Metal text, so their agreement does not decide it. **Must be resolved in the graphics milestone, before the first original 3D shader is used in the game** | none for the menus, which use our own short shader |
| **UI-R4** | **Kinds of shaders not run:** 4 pixel shaders without colour, 1 with whole numbers, 37 with five constant blocks on SDL's Vulkan, all corner shaders on SDL's Vulkan, whole pictures of a match. **Must be resolved in the graphics milestone:** each kind runs before its first use | unknown |
| **UI-R5** | **Two faults of SDL 3.4.22 on Direct3D 12** (confirmed): vertex steps of the drawing state before are kept; the smallest levels of compressed textures are refused. Vulkan and Metal have neither. **Must be resolved in the graphics milestone, before Direct3D 12 is offered:** a newer SDL is checked with `scene_sdl`, or Direct3D 12 stays off. Until then the program asks for Metal or Vulkan only | Windows computers without Vulkan are not served |
| UI-R6 | **Memory of the menus: resolved in UI-2 (2026-12-29).** Cause: unpacked pictures, held twice; they now stay in the compressed form of the game's files: 546 MB before, 303 MB now for the main menu on the M1. Left over: about 60 MB of compressed copies in the program beside those on the card. **Looked at again in UI-3**, where many screens follow each other and pictures of closed ones must go | none |
| **UI-R7** | **Compressed textures on phones:** many are said not to read the original's formats (general knowledge, not tested). **Must be resolved in milestone 13 (more platforms)**, by a test on a device and, if so, converting there | none on computers |
| **UI-R8** | **SDL gives no access to the graphics device** (confirmed: its makers declined on 2026-12-25). A significant limit of the architecture: makers' upscaling, ray tracing and frame generation need a backend of our own or an extension of SDL. **To be decided at the end of the graphics milestone**; until then the layer must not close that way | none for the original's look |
| **UI-R9** | **Vulkan on Windows ran on one graphics card only** (Intel Arc B580); other makers' cards, Linux and Steam Deck are untested. **Must be resolved in milestone 13**, at least one card of another maker | unknown |
| UI-P1 | **Limits of the layout player (stage UI-1, 2026-12-28; FINDINGS "three menu screens built"):** only the buttons for confirm and return have pictures at the foot of a screen, others stop with an error; of the codes in texts only colours are read, others count as missing letters; looping labels stop on their last frame; colour themes are not chosen; letters with `Decoration` 2 lack their thin dark outline | a screen that needs one of these is reported by the tool, except outline and loops. Each belongs to the first stage whose screens need it (UI-2 / UI-3) |
| **UI-P3** | **Text too wide for its box** (own row by decision of 2026-12-29): the original squeezes it or lets it move, ours cuts it off and reports it as `too_wide`. The original's rule is not read. **Must be resolved in UI-3**, whose screens show names and mail of every length | long texts are cut |
| **UI-P4** | **Blur behind panels** (own row by decision of 2026-12-29): the original blurs what lies under some panels, for example the lower one of the main menu; ours shows it sharp; on the page below the menu it is the whole picture. It needs drawing into a texture, so a renderer first. **Must be resolved in UI-6**, where the approved roadmap has it | those panels look different |
| UI-P2 | Main menu: colour themes other than the first, with a fifth footballer, are not rebuilt; when the original uses them is not read. (Footballer, colours, font and text numbers are read, 2026-12-29) | none seen yet; read with UI-3 |
| **UI-P5** | **Windows that are not 16:9:** the stage is fitted in and the rest stays black. What the original does there is not read. **Must be resolved in UI-6** | the picture in such windows |
| **UI-P6** | **Buttons:** which key or controller button confirms and goes back, when a stick counts, and the pictures of the buttons at the foot of a screen are not read; ours are Enter, Space or the lower button, and Escape, Backspace or the right button. The original's question before leaving the game and "back" on the first page are missing too. **Must be resolved in UI-3** (buttons) **and UI-6** (dialogs) | the feel of the menu, not what it does |
| **UI-P8** | **No real controller has been tried** (2026-12-29): the user's test of UI-2 passed with a DualShock 4 emulated by a phone app, which is not counted as equal. Open: the button layout of real models, sticks that do not rest exactly in the middle, USB and Bluetooth, pulling the cable. **Must be resolved before the first play test that judges how a match feels** | none known |
| T7-L3 | No full career has been played by a person with the port | the first one in the host |
| S1E-3 | At a change of club the original changes records of the profile outside the career (S2) and clears the store of a digest screen, EditData +0x1836AB8 (UI) | none in the career |
| FL27-1 | Formats of community databases that the original has no dates or draw for (Football Life 2027: regs 3 and 5 as one group of 36, reg 34 with 12 groups, regs 30, 54, 115, 122, 166, 167); reported in `DayReport::unsupported` | those competitions are not played; needs an extension layer |

## 4. Match engine

| Id | Item | Effect today |
|---|---|---|
| S1b-M1 | What a played match gives the career. **Built with MD1:** minutes, appearances, stamina by minutes, morale, progress after a win, the count of best ratings (phase 2), the injury draw of the lighter kind and from marks. **Open:** which blow sets which mark; the length of a serious injury (a bell curve, 0x141587180, read); 21 counts of the engine that raise abilities (0x14132B550); development phases 1, 20 and 21; cards and suspensions (0x141341B00); substitutes; a walkover when a side has fewer than 7 players (0x141331D60); the texts of messages 5 to 7 | the stand-in reports no harm, so no injury comes from a match; starters play 90 minutes |
| **S1b-M2** | **Fidelity defect, tracked, not an accepted approximation: training counters after a match that is simulated** (0x14132ADD0, static). The original runs them there too: an appearance for who played, a step of progress after a win, the count of best ratings, and one extra step for one of the best rated after a win. The port runs them after a match through the interface only, without that extra step, which belongs to simulated matches. **The training system is therefore not complete.** **Must be in the next migration of the references** (user, 2026-12-27), list below | too little training progress in every career whose matches are simulated (all reference careers with a manager); a typed career has the counters since MD1 |
| **S1b-M3** | **Fidelity defect, tracked, not an accepted approximation: an injured player can start for the manager when his match is simulated.** The original repairs the manager's line-up on the day of his match, however it is decided (0x1415251E0). Repaired since MD1 for matches that are played (typed careers). **Must be in the next migration of the references** (user, 2026-12-27), list below. Evidence in two parts: that nobody injured starts is read in the code and agrees with the captures (**runtime**, 18 cases); **who replaces him is not confirmed by captures** (emulator, probe 63; RV-6) | wrong elevens for the manager after injuries in simulated careers (all reference careers with a manager) |
| **S1E-4** | **A coach's tactics and the six set-piece takers. Built on branch `s1e4` (2026-12-28; `docs/s1e4-plan.md`, FINDINGS of the day):** all bytes of the three blocks, takers and their choice, save version 40, hand-over to the match. **Open:** what switches, sliders and options are called and do (D4); the settings of the preset the original gives the exhibition's world selection (only its positions are known); the two numbers a coach's record holds at +0x3C; the state files of the reference careers do not hold tactics yet (joins the next migration, with S1b-M2 and S1b-M3) | none until matches are played |
| **S1E-4a** | **Unknown byte of the season** (own row by decision of 2026-12-29): in the manager's own first tactics block the byte at +0x9C is 1 from his club's first match-day stop on (438 of 608 captures), 0 in every other record. What sets it and what it means are not read; the port keeps it 0. **Must be resolved in UI-5**, whose screen works on these blocks; if a step of the career sets it, the change joins a migration of the references | one byte differs; no rule of the port reads it |
| S1E-4b | **Limit of the step from older saves, not a fault of a career (2026-12-29):** saves of versions 38 and 39 do not hold the six set-piece takers, and nothing in them gives the original's back. A holder stays until he misses an eleven, so the takers depend on every eleven since the start, and such a save holds the present one only. They are chosen anew from the present eleven by the original's own rule: equal to a capture for 377 to 474 of 657 teams. Always the same result, kept byte for byte by later saves of version 40 (FINDINGS 2026-12-29). A career begun with version 40 has the original's takers. More would need a decision of the user | other takers than the original in old careers |
| S131-4 | Settings Match Level and Match Time | none until matches are played |
| S1D-M | Four messages and six scenes that need a real match | not shown |
| **ME-P1** | **Whether the single players of a career feel like themselves in PES 2021** (user, 2026-12-28): their abilities reach the match, but a view from above without animations shows only weight and differences of speed. To be assessed when animations and the play around a player exist; the measured difference of a sprint with the ball was not compared with the original either | not assessed, neither passed nor failed |
| ME-A3 to ME-A14 | Slice A's open cases, in section 8 | match engine only |

### The next migration of the references must contain (user, 27 December 2026)

Whatever causes the next change of the reference careers, it is not proposed for approval without S1b-M2 and S1b-M3.

1. Both corrections in the day step's own simulation: the line-up repair of `run_day` without its condition `opt.play_match`, and the training counters with the extra step for one of the best rated.
2. Each correction run alone first, against the references then in force, with the first day that differs and its cause; then both together.
3. What follows from them is checked, not only accepted as different:
   - **line-up repair:** nobody injured in an eleven of the manager in any reference career; the other ten keep their places; the replaced player stays on the bench after his injury; stamina, appearances, ratings, morale, results and table follow from the new eleven; the repair draws no random number itself, so the first day that differs is a match day of his with somebody injured in the squad;
   - **training counters:** the first day that differs is his first match; appearances equal the matches played; progress, phases and abilities; then what depends on abilities: ratings, market values, salaries, offers and transfers, growth at the end of a season;
   - **both:** money, save and reload on a match day, careers of several seasons without missing competitions, comparison with the recorded days of the original (`ml_consistency_test`) not worse in any field.
4. Every other defect of the simulated careers that is known by then gets its own line in the proposal: in it, or not and why.

## 5. Runtime verification: original behaviour not yet seen running

None blocks a milestone. Until a capture exists, no document may call these runtime-confirmed. Queue: `docs/vm-capture-queue.md`.

| Id | Item | Evidence today |
|---|---|---|
| **S1E-6** | **Dismissal and its aftermath.** The routine and the conditions of its five scenes equal the original in the emulator. What follows (no matches, a club to be chosen by the last day, the career's end) is static. Not held: flag +0x1795D3B and a counter in bits 28 to 30 of the dismissal word | emulator; aftermath static |
| S1c-V1 | An exchange deal, a renewal of eight or more rounds, a purchase of a short-loaned player before New Year (queue row 34) | static, two by emulator |
| RV-1 | User wake date's four writers (row 26): with a scout's find 5 of 8 captured stops agree, in all 15 of 17 (accepted, decision D5); no close of other negotiations after a user purchase (row 27) | wake date: runtime, partly; row 27: static, probable |
| RV-2 | The extra stops of the calendar in 2023 and 2024 (those of 2022 are captured) | static |
| RV-3 | Gate bytes EditData +0x1787A4D and +0x1787A4E, set in every capture; who clears them is not read (row 3) | taken as set |
| **RV-4** | **A borrowed player bought for the day after his loan ends:** agreed while the window is closed, loan until 30 June, purchase from 1 July. The loan sends him home first; the purchase then pays and writes the contract, but nobody moves him: the manager has paid and does not have the player, and the contract stays in his list (a second one beside it if he buys the player again later through a loan's buy-out). Read so in the original (FINDINGS "One orphaned contract entry", session 126), queue row 38 | static, probable |
| **RV-5** | **Spectators on a ground that is not full.** The gate of the manager's home match (`expected_spectators`) follows from both teams' ratings, the fans of the squad and the seats. Every recorded home match with a gate filled its ground, so the captures confirm the cap by the seats, the receipts, the shares and the season sums, **not** the number of people below the cap. Queue row 37 | full ground: **runtime** (15 of 15 spans, 20 of 21 season sums, the last explained); below the seats: **static**, two readings of 0x14154DA50, probable |
| **RV-6** | **Who replaces an injured starter of the manager.** The captures hold the state after the day, not the moment of the choice, and none with line-up setting 0 tells the place the injured man had. Eight states compared on 27 December 2026 decide nothing: form has changed since, and any place filled by its best man fits. Queue row 39 | nobody injured starts: **runtime** (18 cases, none in an eleven); the replacement: **emulator** (probe 63), read in the code |
| **RV-7** | **What a played match does to a career (MD1).** The 29 recorded matches confirm the result, table, statistics, stamina, morale and finance of the days after, inside the limits of `docs/md1-plan.md` | those effects: **runtime**; the injury table and its draw, the training counters, the walkover and the order of the day: **static** (not verified by the 29 matches) |

## 6. Approximations and accepted limits in the career

Approximations are rules of ours. S2 replaced the four that touched every career (package E); what is left is kept with its reason.

| Id | Item | Kind |
|---|---|---|
| S1-A4 | The power function in the game's player value: since 2026-12-27 `powf` of the Windows C library (its SSE2 version). The library's second version differs in 43 of 156,271 possible inputs; which one a career runs is not established | closed, one rest |
| S1-A7 | **Formation of the World Selection** when its best eleven hold fewer than three centre forwards and wingers: the original then takes another preset (number 3), which no recording shows and whose routine lies in relocated code that was not read. The program reports the case and keeps the formation it has. Effect: places of one exhibition side, once a year at most | unknown, reported by the program |
| S1-A8 | **Order of the random draws after the manager's own match** (morale of both squads): the port goes through the squad in its order; the original goes through the places of the match engine. Same chances, other players hit by the same numbers. MD1 looked at it: the places are the engine's own, a report does not hold them; slice E of the match engine brings them | order of ours, chances as in the original |
| S1-A5 | 90 declared shortcuts in `src/game/ml` (comments `shortcut:`), each with its limit; reviewed one by one in `docs/s1c-assumptions.tsv` | reasons kept |
| S1-A6 | The older transfer model stays in the code only for the references without the search (`MlOptions{}`); a career does not use it | approximate, not in a career |
| S1b-C1 | Accepted 2026-12-24, each stops with a report: the manager as seller asking for a player in exchange; a borrowed player bought with an exchange player; an exchange player with contract state 2 to 4 | not built |
| T7-L1 | Accepted, cause unknown: summer 2023 releases 66 against 68 to 76; January 2024 loan returns 251 against 210 to 247; new loans in three windows about 8 % above the median | behavioural |
| S1D-6 | A signing forced by a retirement of 30 June carries 1 July | length of that one contract |
| S1D-12 | On dates passed without a stop three groups of rules run once per stop, not per date | none known |
| S1E-5 | A career loaded from a capture does not know agreed coach moves, open offers to the manager, his own request and the user's tracker entries; the port's saves hold them | captures only |
| S2-L1 | Files of a career are written on POSIX systems only (tested on macOS); on Windows the build stops with a message until its storage is written | platform work before a Windows build |
| S2-L2 | A save survives a killed program and a refused write (tested); a power cut is not tested and depends on the disk's flush | storage |
| S2-L3 | A career loaded in the running program keeps the generators, the marks of the season's objectives and the renewal table, as read in the original (static; optional capture: queue row 35) | static |

## 7. Optional research

Taken up only with a concrete lead: PS4 cross-checks T7-A8-1-V1 (word +0x78 of a regulation), V5-1-V2 (stop schedule), A1-V2 (retirement path); who calls the match-triggered competition passes; readers of +0x1798BA0 / +0x1798B98. Tools: there is no procedure to rebuild the PS4 reference databases from nothing; the hand-curated tables are saved.

## 8. Match engine: open cases of slices A and B (2026-12-27)

Slice A (ball contacts and kicks) is accepted within its scope (`docs/me/slice-a-report.md`). Slices: `docs/me/roadmap.md`. None of these reopens slice A; each is looked at again only when its slice needs it. ME-B: slice B (`docs/me/slice-b.md`, `docs/me/slice-b-report.md`).

| Id | Item | Kind | Slice |
|---|---|---|---|
| ME-A1 | The search for goal frame, boards and stands is **behavioural**: the original uses the publisher's physics engine. 272 of 300 test movements within 0.1 mm; of 2,058 recorded frames 1,739 exact, 255 within 1 mm, 13 farther off (one by 20 cm), 51 met by one side only (50 in the stands) | accepted limit | none; again only when a goal or rebound visibly goes wrong |
| ME-A2 | After a contact the physics engine lets its own ball bounce for a frame; the port starts the next search from the match's ball (`shortcut` in `match_frame.cpp`). Shows only when a ball rolls up the stands | accepted limit | none |
| ME-A3 | One planted fault of 368 goes unnoticed: another height of the receiver in the choice of a pass (`kick_choice`, `solving(s, record.receiver)`). The port follows the machine code; no recorded call tells the two apart | gap in the check | D, when passes to a chosen receiver are compared |
| ME-A4 | Numbers whose change no recorded call notices, listed per part in `docs/me/slice-a.md` (starting values, limits at 0, rarely hit net faces, three real cases) | gap in the check | none |
| ME-A5 | Contacts of the ball with bodies and corner flags are answered by the port but not found by it | open | B for the player on the ball, C for the others and the flags |
| ME-A6 | A shot, pass and free kick by a player whom a user steers, against the original | **partly done** (2026-12-27): shots, clearances, manual passes and kick feints of a steered player offline and in the running game; no free kick | E, with the restarts |
| ME-A7 | A real penalty with its image, shot and goalkeeper together (`-Options pk` in the lab gives a shoot-out) | runtime check | C |
| ME-A8 | The ball touched by a goalkeeper, a slide tackle, a tackle | runtime check | C |
| ME-A9 | The flag that decides which team's touch counts first (+597 of the team data) | **answered** (2026-12-27): possession, read in 0x1404FE9C0 and 0x140A428D0 | none |
| ME-A10 | Aim kinds 27, 28, 49 and 97 to 99; how the computer chooses target, power, curl and lift | open | D |
| ME-A11 | The level of a team in the error of set pieces (+41620): what sets it | open meaning | D |
| ME-A12 | The steps of a match (restart, new place, stop) and the scenes that place the ball are inputs | open | E |
| ME-A13 | Which goals, boards and stands belong to a stadium | open | E, with the host |
| ME-A14 | Two relocated functions stay unread, one calls `atan2f`, one holds an indirect jump (0x144046290, 0x143F56560); the offline free kick stops there after 164 frames | blocked, decision of the user | when a slice needs them |
| ME-B1 | A skill move by script offline | **solved** (2026-12-26): the message names the player it is meant for; both followed skill moves equal the original | none |
| ME-B2 | 0x1406F19F0 (2,851 instructions of its own) | **answered** (2026-12-25): it plants the feet; stays out of the outfield players' rules | C, for goalkeepers |
| ME-B3 | One method of the "super cancel" (0x1408B66B0) lies in the relocated area and is not on the approved list. The combination is not supported: the port ignores it | blocked | when the user decides about it |
| ME-B4 | The mixing of clips is planned as behavioural (0.1 mm per step); the original uses its general animation engine | accepted limit (user, 2026-12-25: behavioural animation mixing) | B |
| ME-B5 | Skill moves of the right stick were never seen in the running game: no key of the scripted player reaches that stick, and the recordings hold 60 of 315 skill move clips. Compared are single frames and two whole moves offline | **verification outstanding** until shown against the running original (user, 2026-12-28) | C: first the input set through the debugger in the lab copy; a virtual controller needs a driver and the user's word |
| ME-B6 | Bringing a limb to the ball in a trap (0x1408C42B0, 0x1406FF2E0) and foot planting (0x1406F19F0) are not ported. Switched off in the original they move the ball by about 3 cm when a pass is taken, and computer players may then act differently (B-11b). Five other left-out functions changed nothing in four scenes: a finding bounded by these scenes, no proof that they are never needed | **required in slice C** (user, 2026-12-28) | C: the foot meets the ball where it does in the original, checked against it; how the port gets there is open |
| ME-B7 | A steered player who is to receive a pass is led onto the ball by the original (request kind 5, 0x140514500 from 0x14094E0E0, seven strategies in 0x140945EC0; 18,079 instructions). The port moves him by the stick only | open | C4 or D2, with the first decisions |
| ME-B8 | With help on, a pass or cross looks for a team mate. The port plays the length and direction of a pass without a receiver | open | D2 |
| ME-B9 | How a player stands without the ball: a defender in front of his goal, a kick on its way and a ball he is about to win are not in `style_at` | open | C2 |
| ME-B10 | A steered player followed in the running game keeps the same clips for 2 seconds in the middle case, not for 5 (B-9). Causes by kind in `docs/me/slice-b.md`, B9 | **open, target not met** (user, 2026-12-28: no accepted approximation) | measured again after C and after D; then what is left and its cause goes to the user |
| ME-B11 | Slide with the ball (action 5), movements of the data-driven table (action 93), dribble step 14, shielding, duels: the port says so and he goes on dribbling | open | C1, C2 |
| ME-B12 | One situation of 5,000 in the search of a kick draws one random number more or less (seed 60, case 3519); one frame of random kicks with seed 1 (kick 7, frame 39: the original begins the next kick in the same frame) | open | when the search is touched again |
| ME-B13 | The first of two touches in a trap notes as its aim the ball's present place plus the way to the next touch; the original starts from the place planned for the touch. The ball's new speed is the same, only the note differs, and nobody reads it yet | open | D, where others read the aim of a kick |
| ME-B14 | Two of 1,500 new made-up dribbles differ (`dribble_check.py`, seed 41): in case 87 (step 13) the original begins a new step, step 6 with clip 558, and the port goes on; in case 702 (step 7) the original draws one random number more or less | open | C1, with the next change of the dribble |
| ME-B15 | Numbers without backing: 3.456 in `player_skill_touch.cpp` (rows 1119 and 1120) and the clips 3665 and 3666 in `trap_touch.cpp`. No recording reaches them, and they were not found in the original's constants. The second touch of a trap (`trap_again.cpp`) has thin evidence: 5 of 32 changed numbers noticed | open | C1, with the next change of traps and skill moves |
| ME-B16 | Planted faults: 309 of 558 numbers changed grossly in dribble, trap and skill moves go unnoticed (B-11). Sort them by program first (does the line run, does a situation come near the limit, is the change without effect), by hand only where play is affected, and add situations there | **verification limit, open** (user, 2026-12-28) | C, beside the work on the same files |
| ME-B17 | The user's own test of the V1 view (`docs/playtests.md`) | open | the user |

## 9. Save format: rules for new World fields

Host save `src/game/ml/world_save.{h,cpp}`: `save_career` keeps the persistent state (a new process starts its generators, renewal table and search layers as after a restart), `save_session` keeps everything. A new World field needs three places: `world_state.h` (hash, size guards), the loader, `world_save.cpp` with `kWorldSaveVersion` raised and its line in the version history (`world_save.h`). Version 38 is accepted (user, 2026-12-26) and the oldest that loads. **From it on every version must load in every later one:** the four steps for a change of the format stand in `world_save.h`; `world_save_versions_test` and `career_samples_test` ask for a stored sample of every version. Files and slots: `src/game/ml/save_slots.h`.

## 10. Placeholders

Parts that stand in for something not yet reconstructed (guide 18.15). They are named as placeholders in the program and never counted as reconstructed. A milestone does not close while a placeholder it should have replaced is still here.

| Id | Placeholder | Stands in for | Removed by |
|---|---|---|---|
| PH-1 | A stand-in plays the manager's matches (`src/game/match/stand_in.h`): the reconstructed simulation of results between two computer clubs, behind the match interface, with random numbers of its own. The simulation is verified for those matches; its use for the manager's is ours. It knows no minutes of goals, energy, injuries or substitutions, and the program says so each time. **Must be replaced by the match engine; MD1's closing accepted the interface, not this** (user, 2026-12-28) | a played match | match engine, slice E |
| PH-2 | The view of the match engine's demonstration: a pitch from above, plain shapes, no body and no animation | a picture of the match | the renderer; the view itself stays as a test view |
| PH-3 | Nobody else is on the pitch in the demonstration, and in the test view of a career's match the others only stand there: no opponent, team mate, goalkeeper or referee; a ball that goes out rolls on until it is called back | the other players and the rules | match engine: C (opponent, goalkeeper), D (teams), E (rules) |
| PH-4 | What a player looks at, and what his steps keep in view, is always the ball | two decisions (0x1409F4D40, 0x140515610) | match engine, D |
| PH-5 | In the test view of a career's match (`view`, MD1 part 6) the others stand where the coach's formation puts them (since S1E-4), but how the original turns those numbers into metres is not read: the distances are ours | the original's conversion | match engine, D4 |
| PH-6 | In the main menu a choice whose mode this program does not have is answered in the window's title ("... is not available in this program yet"), and "Continue" can never be taken, because no automatic save is looked for | the modes behind the menu | UI-3 for the Master League (new, load, continue); the other modes are outside the present roadmap |
