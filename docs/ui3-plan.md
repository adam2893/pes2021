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

## 5. State

See `docs/session-handoff.md` for the current step. Counted on 29 December 2026:

| # | Screen | State | Against the original |
|---|---|---|---|
| 1 | Continue and Load | working; "Continue" takes the newest save (PH-6) | list compared with 1 capture |
| 2 | Career menu | working; diary, news and marks empty (UI-P11) | 2 captures |
| 3 | Mailbox | working; 13 of the original's mails are not sent yet (S1D-10, UI-P14) | 1 capture; mails of 87 captured days |
| 4 | Schedule and the round of a match | working; some coming cup days empty (UI-P13) | 3 captures |
| 5 | Competitions | working: categories, competitions, teams, the question; of its entries only "Rankings" opens a page (UI-P15) | 4 captures |
| 6 | Table | working after a match and from the competitions; groups not built (UI-P12) | 2 captures |
| 7 | Squad | working: seven lists, sort dialog, player's menu, comparison; "Add to Listed Players" missing (UI-P16) | 5 captures |
| 8 | Player | partly: six of nine pages work; both tactic pages and the development sheet are placeholders (UI-P16) | 11 captures |
| 9 | Going on, match day, result | working, deadline day too; scenes as plain questions (PH-7), staff's report as a dialog (PH-8) | question and results page: 2 captures |
| 10 | Save | working | 2 captures |

**Acceptance 2 is met for these parts:** `menu_career` plays 82 days by the buttons (5 matches, 7 looks at the mailbox, saved and loaded once, one hour of the deadline day) and the typed program repeats them; 50 of 50 fingerprints are equal.
