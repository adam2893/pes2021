# T7 checklist: the computer clubs' original transfer search as the default (2026-12-23)

**Closed on 2026-12-23:** every point of section 5 holds; the full chain after the merge (s145tp, master 1707c34) is green. Limits that stay: section 6.

Approved as the next milestone on 2026-12-23. This list is finite: when section 5 holds, T7 is done. Criteria A1 to A8 and their approved text stay in
`docs/t7-promotion-assessment-2026-12-05.md`; this file only says what is left. **Scope rule:** a new discovery joins the list only if it breaks one of the criteria; everything else goes to its own milestone.

Gameplay goal: computer clubs look for players, bid and loan by the original's rules, and the "transfer frequency" setting works.

## 1. Criteria: evidence held and what is left

| # | Criterion | Held | Left | Item |
|---|---|---|---|---|
| A1 | Rules come from the executable | processes 1 to 24 ported; first-day club pass exact in three careers; second club search exact (probe 48); fee and youth rules fixed; second daily call (W1); player values 69,156 of 69,156 and leavers of an ineligible manager club 674 of 674 (W2) | nothing | W2 done |
| A2 | Decisions pass by pass | probe 69 exact, 29 of 29 deals; probe 73 behavioural | nothing; stated as it is (its random state was not captured) | - |
| A3 | Volumes per window | August 2020, summer 2023, lowest and highest frequency close to the game | nothing; the named limits of section 2 are accepted | W5 done |
| A4 | No broken squads or contracts | five-season runs clean: main, idle, new career, two scripted users, on the final code | nothing | W6 done |
| A5 | Same result every time, save and resume | passing; resume with the search on identical (both databases) | nothing | W6 done |
| A6 | State after loading a career | the game saves the clubs' lists with cursor and set; ported and tested (save version 32) | nothing | W3 done |
| A7 | The user's club | purchases, loans, renewals, incoming offers and contract rules done in S1b; the search index leaves the user's players out, so the search never bids for them; no case reported in five seasons | nothing | W4 done |
| A8 | A modded database | Football Life 2027 inventory and literal audit; five seasons offline finish, resume identical, no fault that the search-off run does not have | nothing for T7; that database's competitions: S1c | W7 done |

## 2. Volumes, closed 2026-12-23

Evidence: FINDINGS "T7 item J1" and "T7 items W3, W1, J2 and A3". Three causes, each read in the executable and shown on captures or save files; nothing fitted: the search cycle restarted at every load (W3), the
second daily call was missing (W1), and the clubs' plans were refreshed daily while the game keeps them until the squad changes (J2).

| Ten random courses (minimum, median, maximum) | Game | Search on |
|---|---|---|
| January 2023 permanent / loans / free signings | 244 / 205 / 72 | 204-230-252 / 189-194-228 / 61-75-78 |
| January 2024 permanent / loans / free signings | 213 / 217 / 17 | 190-212-233 / 172-194-233 / 15-18-26 |

- The five extra passes of January 2023, **provisional explanation (probable):** the deadline day can repeat its day step while its clock runs. Probe 51's log has 31 August 2022 six times and 31 January 2023 twice, which gives the five extra passes;
  that the clock causes the repeats is read in the code, not observed. A second career shows 2 or 3 extra passes without a log (guess). The port has no such clock (T7-L2 in `docs/s1b-obligations.md`).
- August 2020 at three transfer frequencies: 16 of 18 intervals inside ten courses, two miss by one deal.
- J3 (a capture) is not needed. J4 is answered: no limit to accept for January's deals.
- The January table above is from the code before W2. Final code (W5; FINDINGS "T7 items W2, W4 to W7"), start 30 June 2023:

| Ten random courses (minimum, median, maximum) | Summer 2023, game | Search on | January 2024, game | Search on |
|---|---|---|---|---|
| Permanent / loans / free signings | 881 / 328 / 85 | 873-901-950 / 287-305-329 / 71-78-88 | 213 / 217 / 17 | 193-215-228 / 178-203-220 / 12-21-28 |
| Releases / loan returns | 66 / 214 | 68-70-76 / 198-209-215 | 59 / 251 | 51-59-72 / 210-231-247 |

- January 2023 on the final code: 244 / 205 / 72 against 227-237-256 / 177-188-216 / 65-72-80.
- Of 390 measures that vary, the game lies outside in 15 %; one of our own courses against the other nine in 12 %; the default transfer model until now 83 %.
- **Named limits, cause unknown, accepted by the user on 2026-12-23:** summer releases 66 against 68 to 76; January 2024 loan returns 251 against 210 to 247; new loans in the upper part of the port's range in three windows (about 8 % above the median; August 2020 does not show it).

## 3. Other work

| Item | Work | Proof |
|---|---|---|
| W1, done | Second daily call of the club pass (from MLDay_TrackerComponentsStep; acts only on clubs still short) | reading, emulation on a captured state, test |
| W2, done | Process 23: the missing valuation part (a loaned player's value uses his parent club); A1-V3 by an edited capture in the emulator | valuations and leavers equal |
| W3, done | The game keeps the lists, cursors and sets in the save (probe 70); the port drops them. Read the save path, port it (save version 32), and read what updates the lists when ranks change and the 2 passes at creation | a loaded career continues the cycle; the three captured positions reproduced by the port's own new career |
| W4, done | Bids of the search for the user's players: count reached cases in the new-career run, handle or show unreachable | no silent skip |
| W5, done | Ten random courses for each window with a capture | minimum, median and maximum beside the game's value |
| W6, done | Five seasons, search on: main, idle user, new career, save and resume, scripted user | no new kind of broken state |
| W7, done | Football Life 2027: five seasons offline | criteria of its own document |

## 4. Order

J1, W1 to W7 and J2 are done. W5 also found three differences outside the original list, each breaking A3 or A4, and fixed them: renewals with the agent's club plan, the moved bits on 1 July, the winter countdown of released players. The gate chain s145t passed on the final tree (163 of 163 tests twice; every search-off reference identical; section 5, point 3 met). The user approved the default, the limits and the new references fd2, ag1 and ia2ag1 on 2026-12-23. The gates after the merge passed the same day (chain s145tp).

**Test machine:** not needed. It is shared with the match-engine work; ask that session before use and tell it afterwards.

## 5. T7 is complete when

1. Every "Left" entry of section 1 is done, or is a named limit the user accepted.
2. A3: for each window with a capture, the game's value lies inside the spread of the ten random courses, or the cause of the difference is known and the user accepted it.
3. One full gate chain on an unchanged tree with the search on and off: the search-off references (c27k, c27koff, fc1j, fd1, ia2s145f) stay identical.
4. New references for the search as default, with the cause of the change, approved by the user. Until then the search stays off.
5. The transfer frequency limit is removed from the documents and the dashboard; report, merge, gates after the merge.

## 6. Limits that stay after T7

- The three named differences of section 2 (accepted).
- **Save version 32:** saves of version 31 and older are refused, not converted (`docs/s1b-obligations.md` D).
- **The five extra days of January 2023** have a provisional explanation only (section 2).
- **No full career played by a person** has been run with the port's search. The evidence is captured games, scripted users and an idle user; the program has no menus to play a career yet.
- The old behaviour model stays available for the references without the search (`PES_ML_AGENTS=0`, `PES_AUDIT_AGENTS=0`); in it the transfer frequency setting has no effect.

Not part of T7: the open items handed to S1c, S1d, S1e, S2 and ME (`docs/s1b-obligations.md`, first section).
