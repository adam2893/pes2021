# Register of open obligations

The one list of what is open, by the milestone that owes it. Every row here is current; nothing else in the project counts as open work. Rebuilt on 2026-12-26 after S1e, by the user's order; everything finished or superseded is in `docs/s1b-obligations-archive.md` with a verdict per line (evidence only).

Older documents that cite "the first section", "section A" to "D" or a "session ... updates" part of this file mean the archive; ids (HOST-1, S1D-10 ...) are the same in both.

Rules: an item gets a row when it is found and leaves this file, into the archive, when it is done or accepted. A row names its effect on a career and the kind of evidence there is. Evidence kinds: **runtime** (seen in the running original or its captures), **emulator** (the original's own code run apart from the game), **static** (read, not run), **fit** (a rule of ours that fits captures; the original's code is not found).

## 1. In work

| Id | Item | Effect | Evidence | State |
|---|---|---|---|---|
| S2-B-1 | The second question of the first press conference (scenes 0 to 5): which answer the record keeps, and whether the other one changes anything | 30 points for the first of the three answers at most | static: texts and the effect table; the screen is not read | UI milestone; the program names the question and takes no answer |
| S2-B-2 | An offer made on 1 July 2020 in a career that starts in August lapses before anyone answers it, without a mail | an offer on the first day is lost | tests of the port; the original skips the whole transfer step while its August-start flag is set (static, S1b), a first day with an offer was never captured | runtime question, queue row 36 |
| S2-B-3 | Commands of the original without a function in the career code: releasing a player (1), and 8, 0xA, 0xE, 0x11; squad numbers and line-ups by hand; which skills the training menu leaves out; the sentences of the owner's objectives | not possible in the program, or shown by internal names | the dispatcher's list (static) | UI milestone, with the menus that hold them |

## 2. S2: architecture, quality, host integration

Closed on 27 December 2026 (`docs/s2-closure-report.md`); nothing is owed here. Its last two rows, S1E-3 and FL27-1, belong to section 3, the limits of package A are the rows S2-L1 to S2-L3 in section 6. Not tried yet: a build on Windows and Linux.

## 3. UI and modding stage

| Id | Item | Effect today |
|---|---|---|
| **S1E-9** | **Manual choice of the national squad:** the squad menu's command. The original's replacement of injured players (message 0x03) is in a branch the game never reaches and is reported if it ever is | the squad is always the automatic one |
| **S1E-10** | **Line-up setting of the user's club** (formation +0x257): the port knows 0, which every new career has. With 2 the original orders the reserves differently after a player joins; who writes the setting is not read | none until the menu exists |
| **S1D-10** | **Mails:** the career program writes a mail for each message of the day with the original's texts (`ml/career_texts.h`); it forgets them when it ends. Open: the pass that sends mails at a stop (0x14133B1B0), the mailbox of 128 (EditData +0x181ED6C) and its place in the save, mail 5, the 24 mails that tell a state and no message, **the three mails of the manager's career: offers of clubs, offers of nations, the dismissal with the last day for a new club**; the draws of scenes 180, 181 and 184 | mails of the day only, in the program |
| S1D-7 | Message 0x3A follows a mark the manager sets on a player in a menu (0x140AC7170, 80 entries at +0x1719B84) | message missing |
| S2-P3 | The finance screen's two latest notices (0x1415692B0, EditData +0x16F0ADC, also written at a change of club): the bonus of a match, and by how many percent star players raised the month's gate | not shown; the money itself is right |
| S1D-8 | The report of a stop (0x141275C80) and the followers its entries bring (0x1421847A0) | the shown total of followers grows by scenes only |
| S1D-9 | Mail 16 about the coach of the year, call 0x132 of 0x1412F7180 when the manager wins (not read), a winner's marks in squad history and development entries (0x140FCD3E0), two news lists of scenes 196 to 199 (0x144B264D0), a split season's last part | none in the simulation |
| S1D-11 | 18 story scenes without effect stay closed (`docs/s1d-scenes.tsv`); 16 need a capture with an open negotiation | optional |
| S1E-2 | Words the original writes at a change of club and no ported rule reads: +0x181C1A0, +0x181C1A8, +0x1872AA4, +0x1824474, +0x1798AC0 / +0x1798AC4, +0x181ED2C, the 40-row and 80-entry tables of the club set-up | none known |
| S131-3 | Setting for salary and currency display | display only |
| S131-5 | The settings screen must leave the current day's stop as decided before the change | none until the screen exists |
| UI-T1 | How the menus edit the terms of an offer, and which clubs the request menu lists (`menu::TeamSelectRequestML`): the rules behind the commands are in the port, the menus' own limits are not read | scripted users give terms directly |
| UI-R1 | **Choice of the renderer (user, 2026-12-26):** a bounded technical evaluation of bgfx against the GPU API of SDL3, for Windows, macOS, Linux, Steam Deck, Android and iOS, before any graphics development. Until then only guide 10.2, rule 7 applies. The comparison includes whether the shaders of the user's own game files can be translated at run time | none |
| UI-R2 | **Study of the original's graphics (user, 2026-12-26):** rules, tools, verification and the first capture test in `docs/presentation-plan.md` | none; planning only |
| T7-L3 | No full career has been played by a person with the port | the first one in the host |
| S1E-3 | At a change of club the original changes records of the profile outside the career (S2) and clears the store of a digest screen, EditData +0x1836AB8 (UI) | none in the career |
| FL27-1 | Formats of community databases that the original has no dates or draw for (Football Life 2027: regs 3 and 5 as one group of 36, reg 34 with 12 groups, regs 30, 54, 115, 122, 166, 167); reported in `DayReport::unsupported` | those competitions are not played; needs an extension layer |

## 4. Match engine

| Id | Item | Effect today |
|---|---|---|
| S1b-M1 | What a played match gives the career: development phases 1, 2, 20 and 21, the match part of growth, training progress below 40 (entry bytes +8 to +0x15), morale after matches, injuries, bookings and substitutes, minutes | simulated matches stand in; starters play 90 minutes, no substitutes |
| **S1E-4** | **A coach's tactics (three blocks with coordinates and sliders) and the six set-piece takers:** the port keeps positions, the 40 slots and the captain; a change of coach must then carry the rest | none until matches are played |
| S131-4 | Settings Match Level and Match Time | none until matches are played |
| S1D-M | Four messages and six scenes that need a real match | not shown |
| ME-A3 to ME-A14 | Slice A's open cases, in section 8 | match engine only |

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

## 6. Approximations and accepted limits in the career

Approximations are rules of ours. S2 replaced the four that touched every career (package E); what is left is kept with its reason.

| Id | Item | Kind |
|---|---|---|
| S1-A4 | The power function in the game's player value: since 2026-12-27 `powf` of the Windows C library (its SSE2 version). The library's second version differs in 43 of 156,271 possible inputs; which one a career runs is not established | closed, one rest |
| S1-A7 | **Formation of the World Selection** when its best eleven hold fewer than three centre forwards and wingers: the original then takes another preset (number 3), which no recording shows and whose routine lies in relocated code that was not read. The program reports the case and keeps the formation it has. Effect: places of one exhibition side, once a year at most | unknown, reported by the program |
| S1-A8 | **Order of the random draws after the manager's own match** (morale of both squads): the port goes through the squad in its order; the original goes through the places of the match engine. Same chances, other players hit by the same numbers. To be settled with the match report: MD1 looks at it, slice E of the match engine brings the order of places | order of ours, chances as in the original |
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
| ME-A5 | Contacts of the ball with bodies and corner flags are answered by the port but not found by it | **bodies done** (2026-12-29, "The ball meets bodies" in `docs/me/slice-c.md`); corner flags open | E, with the corner kick |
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
| ME-B2 | 0x1406F19F0 (2,851 instructions of its own) | **answered** (2026-12-25): it plants the feet; stays out of the outfield players' rules | for goalkeepers: see ME-C6 |
| ME-B3 | One method of the "super cancel" (0x1408B66B0) lies in the relocated area and is not on the approved list. The combination is not supported: the port ignores it | blocked | when the user decides about it |
| ME-B4 | The mixing of clips is planned as behavioural (0.1 mm per step); the original uses its general animation engine | accepted limit (user, 2026-12-25: behavioural animation mixing) | B |
| ME-B5 | Skill moves of the right stick were never seen in the running game: no key of the scripted player reaches that stick, and the recordings hold 60 of 315 skill move clips. Compared are single frames and two whole moves offline | gap in the material | the user's play test V1, then C with a pad |
| ME-B6 | Functions left out because nothing changed when they were switched off | being tried again in four scenes (B-11b) | the end of slice B |
| ME-B7 | A steered player who is to receive a pass is led onto the ball by the original (request kind 5, 0x140514500 from 0x14094E0E0, seven strategies in 0x140945EC0; 18,079 instructions). The port moves him by the stick only | open | C4 or D2, with the first decisions |
| ME-B8 | With help on, a pass or cross looks for a team mate. The port plays the length and direction of a pass without a receiver | open | D2 |
| ME-B9 | How a player stands without the ball: a defender in front of his goal, a kick on its way and a ball he is about to win are not in `style_at` | open | C2 |
| ME-B10 | A steered player followed in the running game keeps the same clips for 2 seconds in the middle case, not for 5 (B-9). Causes by kind in `docs/me/slice-b.md`, B9 | accepted with the slice, if the user agrees | C, D: look, bodies, being led |
| ME-B11 | Slide with the ball (action 5); the trap for a long pass onto his run (kind 1); the gestures in play (actions 80 to 83, `InplayDemo`: hurt, calling for the ball, after a shot), which are presentation. Duels came with C1; the data-driven table (action 93), the rules for an opponent near him and for a ball that comes high on 2026-12-30 | open, smaller | C2 |
| ME-B12 | One situation of 5,000 in the search of a kick draws one random number more or less (seed 60, case 3519); one frame of random kicks with seed 1 (kick 7, frame 39: the original begins the next kick in the same frame) | open | when the search is touched again |
| ME-B13 | The first of two touches in a trap notes as its aim the ball's present place plus the way to the next touch; the original starts from the place planned for the touch. The ball's new speed is the same, only the note differs, and nobody reads it yet | open | D, where others read the aim of a kick |
| ME-B14 | The sprint button without a direction: a player with the ball stops and turns to the front or to the goal. Ported on 31 December (slice-c.md); the distances the original keeps for up to five frames are ported too, and all six recordings are equal. Open: the steady button's own part (message bit 24) | in work | C2 |
| ME-C1 | **Placeholder:** the goalkeeper in the practice decides on his saves and keeps his place by himself (`keeper_play.cpp`), gets ready for a shot, comes out, picks the ball up, clears it with his foot and walks up after a catch. With the ball in his hands he follows a user (walks, punts, throws, drops it). Not there, and named in the code: when and to whom he sends the ball by himself (slice D); running to meet the ball while a clearance waits comes with slice D | placeholder | C4 |
| ME-C2 | **Placeholder:** whom each side counts on to be first at the ball (team data +120) is the first by the times of arrival (`name_first_men`); the original's tactics choose him with weights and often name nobody (0x1404F0E50). The times of arrival themselves are exact since 30 December | placeholder | D |
| ME-C3 | Where neck and head look (layers of the pose for waist, neck and head; targets 0x140515610, 0x1409F4D40): in followed scenes the head is 1 to 4 cm, seldom 9 cm, from the original's while the trunk is within 1 cm. Matters for headers with an opponent close by | open | D, with what a player looks at (PH-4) |
| ME-C4 | The ragdoll that holds an arm or a leg off another man (0x141B2EEA0) is the publisher's physics engine. Without it a duel can last up to 7 frames less or more than in the original, and a leg can lie up to 35 cm lower. Measured with the ragdoll switched off in the emulator (`docs/me/slice-c.md`, "Legs that meet") | gap, named | after D, when a contact in play visibly goes wrong |
| ME-C5 | A player's own bones (chest, head, shoulders, arms) and his own form of running are inputs: the values come from recordings of the original. The rule that makes them from the player's edit data is not read; without values a player of usual proportions is used | open | D, when whole teams stand on the pitch |
| ME-C6 | A goalkeeper's feet: the three further ways of planting them in 0x1406F19F0, a foot led to the ball in a save (0x1407615E0), feet set by his own movement (0x1407132D0). His feet are up to 13 cm off for some frames; place, ball and frames of the recorded saves agree without it | open, smaller | D |
| ME-C7 | Small branches read and left out, each marked in the code or named in `docs/me/slice-c.md`: the arms' clip begins one frame late, a trap that is touched long (0x14079A310, 0x140799DB0), wet pitch, gestures, 0x1407D0390, 0x140519550, chests and shoulders of two finer bodies, the goalkeeper's buttons without the ball (pick up by sprint, call out, tackle, block) | open, smaller | D; buttons with the restarts in E |
| ME-C8 | Actions that nobody orders beyond the tackle: the slide (0x140971BA0) and the decisions that read a player's reaction time | open | D |
| ME-C9 | Entries 12 to 16 of the reactions that a player cannot help (0x14263EC60) belong to restarts and to the referee | open | E |

## 9. Save format: rules for new World fields

Host save `src/game/ml/world_save.{h,cpp}`: `save_career` keeps the persistent state (a new process starts its generators, renewal table and search layers as after a restart), `save_session` keeps everything. A new World field needs three places: `world_state.h` (hash, size guards), the loader, `world_save.cpp` with `kWorldSaveVersion` raised and its line in the version history (`world_save.h`). Version 38 is accepted (user, 2026-12-26) and the oldest that loads. **From it on every version must load in every later one:** the four steps for a change of the format stand in `world_save.h`; `world_save_versions_test` and `career_samples_test` ask for a stored sample of every version. Files and slots: `src/game/ml/save_slots.h`.

## 10. Placeholders

Parts that stand in for something not yet reconstructed (guide 18.15). They are named as placeholders in the program and never counted as reconstructed. A milestone does not close while a placeholder it should have replaced is still here.

| Id | Placeholder | Stands in for | Removed by |
|---|---|---|---|
| PH-1 | The manager's own matches are decided by the reconstructed simulation of results, as between two computer clubs; the simulation itself is verified, its use for the manager's matches is ours | a played match | match engine, slice E; from MD1 on step by step |
| PH-2 | The view of the match engine's demonstration: a pitch from above, plain shapes, no body and no animation | a picture of the match | the renderer; the view itself stays as a test view |
| PH-3 | Nobody else is on the pitch in the demonstration: no opponent, team mate, goalkeeper or referee; a ball that goes out rolls on until it is called back | the other players and the rules | match engine: C (opponent, goalkeeper), D (teams), E (rules) |
| PH-4 | What a player looks at, and what his steps keep in view, is always the ball | two decisions (0x1409F4D40, 0x140515610) | match engine, D |
| PH-5 | The opponent of the contact scenes has no mind of his own: he is steered or runs on | the decisions of a defender | match engine, C4 for one defender, D for all |
| PH-6 | "Who of his team goes for the ball" is the nearest one; nobody covers | the team's plan (entries 58 and 120 of its data) | match engine, D |
