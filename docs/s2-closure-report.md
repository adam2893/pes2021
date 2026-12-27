# S2 closing report

S2 (architecture and integration) was approved in full on 26 December 2026. Criteria: `docs/s1-assessment-2026-12-26.md` section 6.2. Evidence: FINDINGS "S2 package A" to "E", "gate receipts", `docs/playtests.md`, `docs/verification-log.tsv`. Approval of the closing in advance, if everything is green: `docs/user-decisions.md`, 27 December 2026.

**State: closed on 27 December 2026.**

## 1. What can be done now that could not be done before

You create a career in the program, play it by typed commands, save it, leave, and carry on another day. The career follows the original in four more rules (value of a player, morale of the squad, days a career stops at with the monthly settlement, two exhibition teams), and home matches bring money. A fresh copy of the project builds and tests itself on another account. Menus and match engine have one plain way into a career and one report for a match.

## 2. Criteria

| Package and criterion | Result |
|---|---|
| A1 saved in one process, carried on in another, at every stop | met on the final code: ten careers, 10,542 stops, 0 different |
| A2 each stored sample loads and carries on; A3 a damaged or too new file is refused, the old one survives | met: tests in every full pass |
| B1 a career typed into the program equals the same career run by the tests | met on the final code, five seasons each: `every` 1,091 checks, `dism` with its dismissal 1,071; 0 different. The run without a policy for the manager's posts (`defaults`) can no longer be typed to its end: it only reports the dismissal of 26 June 2021, the program carries it out; the 177 checks before that day agree, and `dism` is the same career with the dismissal. Of four more careers tried (starting numbers 2, 9, 10, 11) none kept its manager for five seasons, so there is no typed career without a change of post |
| B2 every command reachable, refusals with their reason | met; one rule of `accept` is a guess (when the original's menu offers it) |
| B3 the user plays from the start of a season to the winter window | met: played on 27 December 2026 from 1 January to 1 July 2020, the career's mid-season window; the corrected program checked the same day; accepted by the user |
| C no packed words outside the career code; one owner for each part of the state; saves of version 38 load | met: checked by tests |
| C the match-engine session confirms the result record | met by reading only; no match has gone through it (MD1) |
| D a fresh copy builds and runs its tests in an empty account; none lost | met on macOS; Windows and Linux not tried |
| E each approximation replaced or kept with a reason; changed references attributed and approved | met: all four replaced (`docs/s2e-approval.md`) |
| Faults found by the play test | three of the engine repaired with tests, gate receipts built (`docs/s2-gate-approval.md`), the rest classed (`docs/playtests.md`) |
| G twenty seasons on the final code | met: no competition missing, unplayed or without a winner; mean rating of the world in the last year 70.63, before the gates 70.55 |
| G one full pass on the final code | met: chain s152a on `cb62bf85`, 213 of 213 tests, all ten careers equal to ag10, fd11, ia2ag10 and mp4, reloads equal, inputs unchanged during the pass |
| G every rest has an owner in the register | met: read from end to end on 27 December; S1E-3 (profile records, store of a digest screen) and FL27-1 (formats of community databases) go to the UI and modding stage |

## 3. Verdicts

| Dimension | Verdict |
|---|---|
| **Automated correctness** | green: 213 of 213 tests, ten reference careers and their reloads equal, five typed seasons equal, twenty seasons sound, every career carried on in another process. This proves that nothing changes unnoticed, not equality with the original |
| **Fidelity to the original** | better than at the start of S2, and the evidence stays graded. Runtime: morale (99 of 99 pairs of recordings), next stop (100 of 100), gate receipts of **full** grounds (15 of 15 spans, 20 of 21 season sums, the last explained). Static only: spectators on a ground that is **not full** (RV-5), dismissal and what follows (S1E-6), a borrowed player bought for the day after his loan (RV-4), and the other rows of register section 5 |
| **Integration** | career, files, program, log and tests work together over seven months played by a person and over five seasons typed by a script. The match of the manager is still simulated (PH-1), and no match has passed through the interface yet |
| **Play as the user experiences it** | complete without help from the code; the user is satisfied with the corrected program. Presentation is a terminal on purpose |

## 4. What stays open, and where

- **MD1:** the match day through the interface, injuries drawn after a match, training counters of those who played (parts of S1b-M1).
- **UI and modding stage:** everything that needs a screen, followers after results (S1D-8), S2-B-1 to S2-B-3, S2-P3, S1E-3, FL27-1.
- **Match engine:** PH-1 and register sections 4 and 8.
- **Runtime evidence when the test machine is used anyway:** register section 5, queue rows 34 to 38.
- **Not tried:** a build on Windows and Linux.

## 5. Time

Planned were 24 to 37 working hours for the packages. The table by package is on the public status page.
