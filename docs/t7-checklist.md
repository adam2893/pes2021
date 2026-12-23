# T7 checklist: the computer clubs' original transfer search as the default (2026-12-23)

Approved as the next milestone on 2026-12-23. This list is finite: when section 5 holds, T7 is done. Criteria A1 to A8 and their approved text stay in
`docs/t7-promotion-assessment-2026-12-05.md`; this file only says what is left. **Scope rule:** a new discovery joins the list only if it breaks one of the criteria; everything else goes to its own milestone.

Gameplay goal: computer clubs look for players, bid and loan by the original's rules, and the "transfer frequency" setting works.

## 1. Criteria: evidence held and what is left

| # | Criterion | Held | Left | Item |
|---|---|---|---|---|
| A1 | Rules come from the executable | processes 1 to 24 ported; first-day club pass exact in three careers; second club search exact (probe 48); fee and youth rules fixed | process 23 (302 of 413 valuations); second daily call of the club pass; overage youth under a manager club without the national-club flag (A1-V3) | W1, W2 |
| A2 | Decisions pass by pass | probe 69 exact, 29 of 29 deals; probe 73 behavioural | nothing; stated as it is (its random state was not captured) | - |
| A3 | Volumes per window | August 2020, summer 2023, lowest and highest frequency close to the game | **January too quiet** (section 2); ten random courses on the current code | J1 to J4, W5 |
| A4 | No broken squads or contracts | five-season runs clean (session 133; new career session 145) | main and idle runs on the final code | W6 |
| A5 | Same result every time, save and resume | passing | resume run with the search on | W6 |
| A6 | State after loading a career | search index passing | the clubs' lists after a load: does the game save, rebuild or build them on demand? | W3 |
| A7 | The user's club | purchases, loans, renewals, incoming offers and contract rules done in S1b | the search bidding for the user's players directly: show that the path is handled or never reached | W4 |
| A8 | A modded database | Football Life 2027 inventory and literal audit | five seasons offline on the Mac (`docs/fl27-acceptance-criteria-2026-12-07.md`) | W7 |

## 2. January, the one open discrepancy

| January | Game | Search on | Default model |
|---|---|---|---|
| 2024 permanent | 213 | 151 / 176 | 250 / 249 |
| 2024 loans | 217 | 148 / 123 | 212 / 207 |
| 2024 free signings | 17 | 13 / 15 | 72 / 81 |

**J1 result (2026-12-23): most of the gap is the starting point of the search's cycle, not a rule.** With the cycle's position computed from captures or dates: 2024 permanent 184 / 220, loans 193 / 177, free 16 / 28;
2023 (game 244 / 205 / 72) 202 to 238, 186 to 219, 52 to 62. The table above is the state before. Evidence: FINDINGS "T7 item J1".

Before that, January 2023 showed the same: the game lies above every random course of the port. The gap covers all kinds, ages and loan lengths, most of it 17-year-olds, while the supply of players is equal.
**Already excluded, not to be repeated:** order of the 1 January steps, a rule on the join date, too few passes, a missing kind of loan. Nothing may be fitted.

| Step | Method | Result needed | Limit |
|---|---|---|---|
| J1 | **Captures held:** 31 December 2023, 1 and 3 January, 1 February 2024 (probe 114); January 2022 (probe 45); 2023 (probe 51). Deals per interval, by kind, age and buyer's tier, game against port started at each capture | the first interval and the group of clubs where the port falls behind | 1 session |
| J2 | **The original's functions in the emulator** on the captures of 31 December and 1 January: window status, club plan, position needs, candidate search and offer check for a sample of those clubs, against the port on the same state | the first function whose answer differs, or proof that all agree on equal state | 1 to 2 sessions; stop when a needed object is in no capture and cannot be built by the game's own code |
| J3 | **One capture** of the January passes with the clubs' lists and layers (capture queue row 13), only if J1 and J2 leave the cause open; scripted, one sitting, agreed with the match-engine session first | state at the entry of each pass | 1 sitting |
| J4 | Fix from the evidence, or, if no cause is found after J3, a named limit for the user to accept or refuse | - | - |

## 3. Other work

| Item | Work | Proof |
|---|---|---|
| W1 | Second daily call of the club pass (from MLDay_TrackerComponentsStep; acts only on clubs still short) | reading, emulation on a captured state, test |
| W2 | Process 23: read the missing valuation part, or state its effect (it is closed in January); A1-V3 by an edited capture in the emulator | valuations equal, or a named limit with its size |
| W3 | **First, because of J1.** The game keeps the lists, cursors and sets in the save (probe 70); the port drops them. Read the save path, port it (save version 32), and read what updates the lists when ranks change and the 2 passes at creation | a loaded career continues the cycle; the three captured positions reproduced by the port's own new career |
| W4 | Bids of the search for the user's players: count reached cases in the new-career run, handle or show unreachable | no silent skip |
| W5 | Ten random courses for each window with a capture | minimum, median and maximum beside the game's value |
| W6 | Five seasons, search on: main, idle user, new career, save and resume, scripted user | no new kind of broken state |
| W7 | Football Life 2027: five seasons offline | criteria of its own document |

## 4. Order

J1 is done. Now W3, then W1, then the January comparison again with ten random courses; J2 only if the game still lies outside them. Then W2, W4, W7. W5 and W6 once, on the final code. J3 only if needed. One gate chain at the end, not one per item: focused tests and a trace
per change, so that every change keeps its own cause.

**Test machine:** not needed before J3. It is shared with the match-engine work; ask that session before use and tell it afterwards.

## 5. T7 is complete when

1. Every "Left" entry of section 1 is done, or is a named limit the user accepted.
2. A3: for each window with a capture, the game's value lies inside the spread of the ten random courses, or the cause of the difference is known and the user accepted it. January is decided by J4.
3. One full gate chain on an unchanged tree with the search on and off: the search-off references (c27k, c27koff, fc1j, fd1, ia2s145f) stay identical.
4. New references for the search as default, with the cause of the change, approved by the user. Until then the search stays off.
5. The transfer frequency limit is removed from the documents and the dashboard; report, merge, gates after the merge.

Not part of T7: the open items handed to S1c, S1d, S1e, S2 and ME (`docs/s1b-obligations.md`, first section).
