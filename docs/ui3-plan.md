# UI-3: the first playable career (plan, 29 December 2026)

Track C, with readings of the original (Track B). Branch `ui-3`. Approved as stage 3 of the interface roadmap (`docs/ui-study-2026-12-28.md` section 7; decisions of 28 and 29 December in `docs/user-decisions.md`).

**Goal:** a person plays one month of a career through the original's screens, without a typed command.

## 1. Accepted when

1. The user plays a month through the original's screens (load, look at mail, schedule, table, squad and a player, go on from day to day and through a match day, save, load again).
2. **The career is the same** as the same month played by typed commands: equal state files after the same decisions (automatic test, not by eye).
3. Every screen is built from the user's own game files. Against a capture of the running original with the same content every piece lies within 1 pixel; what differs is listed with its cause.
4. The interface knows no renderer and no platform (test `layers`), and reads the career only through `ml/career_view.h` (test `check_views`). It changes the career only through the commands the career program uses; no rule exists twice.
5. The reference careers stay as they are (ag10, fd11, ia2ag10, mp5); full pass before the merge.
6. Each screen is counted as fully working, partly supported, placeholder or unsupported. An entry of a menu that leads nowhere yet says so and is never counted as finished.
7. The working time is measured per screen; the hours of UI-4 to UI-6 are estimated again from it, with audio (AU) and transitions (UI-P10) placed.

## 2. Screens

Creators and exits come from the original's table of screens and its flow files; the layouts were opened with our layout player on 29 December (a first survey, no comparison yet).

| # | Screen (flow name) | Layout | Survey | Career side |
|---|---|---|---|---|
| 1 | Main menu, "Continue" and "Load" (`TopMenu/TopMenu`, `Common/CmnLoadIdle`) | `topModeSelectDMM`; list of saves: layout not found yet | menu works (UI-2) | saves exist (`load`, `saves`) |
| 2 | Career menu (`ML/MLMainManu`) | `modeMainMenuFl` with its menu and dialog | opens, all parts found | next match, date, club: exist |
| 3 | Mailbox (`ML/MLMailBox`) | `mail` | opens, all parts found | `news`: exists |
| 4 | Schedule and one match (`Common/CmnScheduleMenu`, `CmnMatchInfoMenu`) | `schedule`, `teamPower` | opens | `fixtures`, `results`: exist |
| 5 | Competitions (`CmnCompeInfoMenu`, `CmnCompeSelectMenu`) | `compeSelect`, `compeCategorySelect` | opens, all parts found | `competitions`: exists |
| 6 | Table (`Common/CmnStandingsMenu`) | `rankingGroupLeaguePes` | opens, all parts found | `table`: exists |
| 7 | Squad (`ML/MLMyTeamMemberList`) | the common player list, about 20 files | base files open | `squad`: exists |
| 8 | Player (`CmnPlayerBasicInfoTopics` and the panels of the list) | `playerState`, `playerListInfo...` | opens, some parts files to be added | `player`: exists |
| 9 | Going on: next day, match day, result | flow is mostly processes; screens to be captured | open | `next`, `match`: exist |
| 10 | Save (`Common/CmnSaveIdle`) | layout not found yet | open | `save`: exists |

The career menu has 59 exits. Those of the ten screens are built here; the others are shown as the original shows them and answered with our own message (placeholder PH-6) until UI-4 to UI-6.

## 3. Order

1. Reference captures of the original (career of its own in the lab copy, offline), and the same content for our side as test data.
2. Career menu: entries, groups, focus, info panel; then the way in (load) and out (save).
3. Mailbox, schedule, table: lists that scroll. Here the shared parts are built: list with scroll bar, long texts (UI-P3), the original's buttons and their pictures (UI-P6).
4. Squad and player: the common player list, which 13 later screens use too.
5. Going on: day, match day, result; the month as an automatic test and as the user's play test.

## 4. Dependencies found

| Dependency | Consequence |
|---|---|
| Buttons: assignment and pictures are not read (UI-P6) | needed from the first career screen, whose foot shows more than confirm and return |
| Long texts (UI-P3) | needed for names, mails and tables |
| The career menu switches between a club's and a national team's set of entries | both tables are read together |
| Player and club pictures, emblems | files are readable; which picture belongs to whom has to be read for lists |
| The result of a match comes from the stand-in (PH-1) | the screens show it, and say so where the original would show minutes the stand-in does not have |
| Story scenes in 3D between the days | not part of UI-3 (graphics milestone); a scene that waits for an answer needs a plain way to give it |
| Sound (UI-P9, milestone AU) and running transitions (UI-P10, UI-6) | not begun here; new transitions are added to the row UI-P10 |

## 5. Result (29 December 2026)

**Counted strictly:** a screen is "fully working" only when nothing the original offers on it is missing; what is missing is in the register.

| # | Screen | Count | What is missing | Against the original |
|---|---|---|---|---|
| 1 | Continue and Load | partly | "Continue" takes the newest save, there is no automatic one (PH-6) | list: 1 capture |
| 2 | Career menu | partly | diary, news and marks of something new (UI-P11); 8 of its entries lead on (next, skip one hour, skip match, schedule, squad list, messages, competition info, save), the others say that they are missing | 2 captures |
| 3 | Mailbox | fully working | details in UI-P14; 13 kinds of mail are not sent by the career yet (S1D-10) | 1 capture; mails of 87 captured days |
| 4 | Schedule and the round of a match | partly | cup days still to come, rare events (UI-P13) | 3 captures |
| 5 | Competitions | partly | of twelve entries only "Rankings" opens a page (UI-P15) | 4 captures |
| 6 | Table | partly | groups (UI-P12) | 2 captures |
| 7 | Squad | partly | "Add to Listed Players", "Team Role Effect" (UI-P16) | 5 captures |
| 8 | Player | partly | three of nine pages are placeholders, the 3D player is missing (UI-P16) | 11 captures |
| 9 | Going on, match day, result | partly | scenes as plain questions (PH-7), staff's report as a dialog (PH-8), match by a stand-in (PH-1), some questions before time goes on (UI-P12) | question and results page: 2 captures |
| 10 | Save | fully working | number of places and overwriting question assumed (UI-P12) | 2 captures |

Together: 2 fully working, 8 partly, 0 pure placeholders; inside them 3 placeholder pages. Of the 88 screens that the original's table gives to the career alone, three are among them (career menu, mailbox, squad); the other seven belong to the screens it shares with other modes.

| Condition (section 1) | State |
|---|---|
| 1 a person plays a month | play test written (`docs/playtests.md`), verdict open |
| 2 the same career as by typed commands | met: `menu_career`, 82 days, 40 stops, 5 matches, 55 of 55 fingerprints equal. Limit: one career, one way of playing |
| 3 within 1 pixel of captures | met where a capture exists: every piece within 0.05 pixel, named exceptions listed in FINDINGS and in the golden tests |
| 4 layers | met: tests `layers` and `check_views` |
| 5 references unchanged, full pass | met: chain s159e, 238 of 238 tests, all ten careers equal |
| 6 counted | above |
| 7 time measured | section 6 |

Beside the tests, about 21,000 random button presses in the real menu program ended without a fault (29 December; not a test of the suite).

## 6. Pace, and the hours of UI-4 to UI-6 again

Measured from the times of the commits on 29 December; elapsed time of the session, readings of the original, captures on the VM, tests and documents included, the full pass not.

| Part | Minutes |
|---|---|
| plan and first captures to the career menu | 96 |
| question over a screen, into a career, lists of saves | 38 |
| results, table, going on, deadline day | 40 |
| schedule and round | 40 |
| mails sent by the career (career side) and mailbox | 41 + 27 |
| competitions: three pages and a question | 47 |
| squad list, sort dialog, comparison, nine pages of a player | 117 |
| closing: keys, themes, play test, documents, two faults of tests | about 60 |
| **together** | **about 8.5 hours** (estimate: 8 to 12) |

**What the numbers say.** A page whose parts and career values exist takes 10 to 20 minutes. The first of a new kind takes 30 to 50. What costs most is a value the career does not have: the mails alone took 41 minutes, and the three missing pages of the player are missing for that reason.

| Stage | Before | Now | Why |
|---|---|---|---|
| UI-4 Running the club | 10 to 15 | **13 to 18** | about 45 screens, but only about 22 kinds (13 use the player list that now exists, 9 the same money page). At 15 to 20 minutes each 11 to 15 hours, plus what UI-P11 to UI-P16 moved here |
| UI-5 Game plan | 5 to 8 | **6 to 9** | one large screen of a kind not built yet, plus the player's two tactic pages, which need the use of players for a tactic |
| UI-6 Career start and the rest | 6 to 9 | **8 to 12** | about 25 screens; blur (UI-P4), windows of other shapes (UI-P5), dialogs and settings (UI-P6), **transitions beside the running original (UI-P10)** |
| UI-7 Mods | 4 to 6 | 4 to 6 | nothing measured that changes it |
| **AU Audio** | none | **none yet** | no format was read; its study comes first and gives the number. Placed by the user at this review at the earliest |

Uncertain in these numbers: how many of the values that UI-4 shows the career already has. That is counted at the start of UI-4, screen by screen, before anything is built.

**Dependencies newly found:** use of the players for a tactic (two pages); forecast of a player's ratings (development sheet); effect of team roles; a player's influence on the day he joined and the affection of players on loan, which the career does not keep; a place in the save for "explained once" (Skip Match) and for what the manager has seen. The last three need the next save version. Which competitions have no table of scorers is open: the function that decides it (0x1414CFE40) was not read, because the automatic check of the working session refused the call; registered in UI-P15.

**Classified on 30 December 2026 (static reading; FINDINGS of the day).** Mechanics: use for a tactic (S1b-M4, changes the reference careers) and the day a player joined (S1b-M5). Display: forecast of ratings (UI-P17), team role dialog (UI-P18), places in the save (UI-P20). Open: affection of players on loan (UI-P19). The lost key presses are UI-P21, the table of scorers UI-P22.

**Play test, 30 December 2026:** works as it should as far as the user can tell; the calendar between two stops was missing from our lists (UI-P23), and the career's pages have no opening movements (UI-P10 corrected). "Going on" stays partly supported.
