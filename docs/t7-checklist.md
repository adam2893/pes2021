# T7 checklist: the computer clubs' original transfer search as the default (2026-12-23)

Approved as the next milestone on 2026-12-23. This list is finite: when section 5 holds, T7 is done. Criteria A1 to A8 and their approved text stay in
`docs/t7-promotion-assessment-2026-12-05.md`; this file only says what is left. **Scope rule:** a new discovery joins the list only if it breaks one of the criteria; everything else goes to its own milestone.

Gameplay goal: computer clubs look for players, bid and loan by the original's rules, and the "transfer frequency" setting works.

## 1. Criteria: evidence held and what is left

| # | Criterion | Held | Left | Item |
|---|---|---|---|---|
| A1 | Rules come from the executable | processes 1 to 24 ported; first-day club pass exact in three careers; second club search exact (probe 48); fee and youth rules fixed | process 23 (302 of 413 valuations); overage youth under a manager club without the national-club flag (A1-V3). Second daily call: done (W1) | W2 |
| A2 | Decisions pass by pass | probe 69 exact, 29 of 29 deals; probe 73 behavioural | nothing; stated as it is (its random state was not captured) | - |
| A3 | Volumes per window | August 2020, summer 2023, lowest and highest frequency close to the game | January and August 2020 done (section 2); releases and summer 2023 loan returns slightly outside; ten courses once more on the final code | W5 |
| A4 | No broken squads or contracts | five-season runs clean (session 133; new career session 145) | main and idle runs on the final code | W6 |
| A5 | Same result every time, save and resume | passing | resume run with the search on | W6 |
| A6 | State after loading a career | the game saves the clubs' lists with cursor and set; ported and tested (save version 32) | nothing | W3 done |
| A7 | The user's club | purchases, loans, renewals, incoming offers and contract rules done in S1b | the search bidding for the user's players directly: show that the path is handled or never reached | W4 |
| A8 | A modded database | Football Life 2027 inventory and literal audit | five seasons offline on the Mac (`docs/fl27-acceptance-criteria-2026-12-07.md`) | W7 |

## 2. January, closed 2026-12-23

Evidence: FINDINGS "T7 item J1" and "T7 items W3, W1, J2 and A3". Three causes, each read in the executable and shown on captures or save files; nothing fitted: the search cycle restarted at every load (W3), the
second daily call was missing (W1), and the clubs' plans were refreshed daily while the game keeps them until the squad changes (J2).

| Ten random courses (minimum, median, maximum) | Game | Search on |
|---|---|---|
| January 2023 permanent / loans / free signings | 244 / 205 / 72 | 204-230-252 / 189-194-228 / 61-75-78 |
| January 2024 permanent / loans / free signings | 213 / 217 / 17 | 190-212-233 / 172-194-233 / 15-18-26 |

- The five extra passes of January 2023: the deadline day repeats its day step while its clock runs. The port has no such clock (listed in `docs/s1b-obligations.md`).
- August 2020 at three transfer frequencies: 16 of 18 intervals inside ten courses, two miss by one deal.
- J3 (a capture) is not needed. J4 is answered: no limit to accept for January's deals.
- **Outside the ten courses, small:** releases (66 against 49 to 58 in summer 2023, 59 against 32 to 51 in January 2024) and loan returns of summer 2023 (214 against 239 to 252). To be explained or accepted at W5.

## 3. Other work

| Item | Work | Proof |
|---|---|---|
| W1, done | Second daily call of the club pass (from MLDay_TrackerComponentsStep; acts only on clubs still short) | reading, emulation on a captured state, test |
| W2 | Process 23: read the missing valuation part, or state its effect (it is closed in January); A1-V3 by an edited capture in the emulator | valuations equal, or a named limit with its size |
| W3, done | The game keeps the lists, cursors and sets in the save (probe 70); the port drops them. Read the save path, port it (save version 32), and read what updates the lists when ranks change and the 2 passes at creation | a loaded career continues the cycle; the three captured positions reproduced by the port's own new career |
| W4 | Bids of the search for the user's players: count reached cases in the new-career run, handle or show unreachable | no silent skip |
| W5 | Ten random courses for each window with a capture | minimum, median and maximum beside the game's value |
| W6 | Five seasons, search on: main, idle user, new career, save and resume, scripted user | no new kind of broken state |
| W7 | Football Life 2027: five seasons offline | criteria of its own document |

## 4. Order

J1, W3, W1 and J2 are done. Next W2, W4, W7; then W5 and W6 once, on the final code. One gate chain at the end, not one per item: focused tests and a trace per change, so that every change keeps its own cause.

**Test machine:** not needed. It is shared with the match-engine work; ask that session before use and tell it afterwards.

## 5. T7 is complete when

1. Every "Left" entry of section 1 is done, or is a named limit the user accepted.
2. A3: for each window with a capture, the game's value lies inside the spread of the ten random courses, or the cause of the difference is known and the user accepted it.
3. One full gate chain on an unchanged tree with the search on and off: the search-off references (c27k, c27koff, fc1j, fd1, ia2s145f) stay identical.
4. New references for the search as default, with the cause of the change, approved by the user. Until then the search stays off.
5. The transfer frequency limit is removed from the documents and the dashboard; report, merge, gates after the merge.

Not part of T7: the open items handed to S1c, S1d, S1e, S2 and ME (`docs/s1b-obligations.md`, first section).
