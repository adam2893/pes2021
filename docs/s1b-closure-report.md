# S1b closure report (DRAFT, 2026-12-23, session 145)

**Status: draft, not an acceptance claim.** It is prepared for section 5 of `docs/s1b-closure-checklist.md`. Fields marked PENDING wait for
the user's approval of the new references, the merge and the gates after it. Evidence stays in FINDINGS and the documents named; this report only collects it.

## 1. What S1b delivers, in plain words

A Master League career runs day by day over several seasons without the original program: fixtures and competitions, results of simulated matches, condition and injuries,
player growth, ageing and retirement, contracts and wages, club finances, owner objectives, scouting, the computer clubs' transfers, and the user's own purchases,
loans, renewals and answers to offers. A career can be created from the user's game files and saved and resumed with the same result. There is no match play and no
menu yet: those are the match engine and the UI milestones.

**Not claimed.** That a career equals the original's day for day. Single mechanisms are exact where section 2 says so. As a whole, a career is a behavioural reconstruction with
the limits of section 4.

## 2. Requirements

Evidence: **runtime** = compared with captures of the original game; **oracle** = compared with the original's own functions run in the emulator; **static** = read in the
executable; **regression** = only shown not to change. Numbers are those of `docs/s1b-acceptance-matrix-2026-12-20.md`.

| # | Requirement | Status proposed | Evidence | Confidence and what it does not cover |
|---|---|---|---|---|
| 1 | Daily simulation over several seasons | met for the tested scope | runtime on many subsystems; five-season audits; tests 161 of 161 | exact and behavioural parts mixed, listed per batch in the S1b inventory; morale after matches partial |
| 2 | Integrated verification | met for the tested scope, gates after the merge PENDING | five-season audits (active and idle user), a constructed career with save / resume, user scenarios with and without retries, `loan_buy` | regression evidence: it finds breaks, it does not prove equality with the game |
| 3 | Calendar corrected | met | runtime for the 2022 stops (probe 47); static | the even-year stops of 2023 and 2024 rest on the same rule, static |
| 4 | Settings audit | met with one named exception | static for all rows; oracle for every value of the transfer settings; runtime for all four stops values (exact), the first window and both ends of the transfer frequency | **exception: the transfer frequency has no effect in the default transfer model** (section 5); negotiation difficulty not captured in the game; match level and time belong to the match engine, salary display and currency to the UI |
| 5 | The user's transfers, loans, renewals, incoming offers | met for the tested scope | runtime (probes 98 to 113) for the outcomes observed; static for the rest | wake date accepted under decision D5; unsupported cases fail closed (section 4) |
| 6 | Original transfer search (T7) | moved to its own milestone by the user's decision (D3, 2026-12-23) | runtime: see section 5 | the default model stays in use |
| 7 | Management lifecycle (sacking, job offers, national teams) | moved to S1d / S1e (decision D4) | - | - |
| 8 | Physical save files, restart, migration of old saves | moved to the host stage (decision D4) | round trip and resume tests of the port's own format | the original's save file is not written |
| 9 | Idle-user career explained | met | five-season idle audit; dump counts | - |
| 10 | Player record initialisation | met | static; runtime (four dumps) | - |
| 11 | Career setup emulation runs to its end | met | oracle: generator equal to probe 65b | - |
| 12 | Scouting for the user's club | met for the tested scope | runtime (probe 92 start state); static | the find messages' screen is not ported |
| 13 | Special development phases | met, four phases later | runtime (3,728 player-days) | phases 1, 2, 20 and 21 need counters from played matches |
| 14 | Unsupported cases explicit | met | the register itself, fail-closed checks | section 4 |

## 3. Reference history

Every change of the reference results had an attribution and the user's approval. Full record: `private-reference/remediation/REFERENCE_PROVENANCE.md`.

| References | Date | Reason |
|---|---|---|
| C25, C26a, C26do, C26b | 2026-12-06 and 12-07 | user training kinds, loan status, days out, the complete leave operation |
| C27, a, b, c | 2026-12-08 to 12-10 | the user club's renewals, contract ids, user purchases and the finance fields behind them |
| C27d, C27e | 2026-12-11 and 12-12 | user offers and the floating-point policy (results unchanged), renewal options |
| C27f, fc1b | 2026-12-13 | dated calendar: nine more stops, renewals in later years |
| C27g, fc1d, fc1e | 2026-12-17 | an obsolete diagnostic line removed; the default negotiation setting |
| fc1f, fc1g, ia2s132, ia2s133 | 2026-12-18 | acceptance order, August start |
| C27h, C27i, fc1h, ia2s136 | 2026-12-20 | refused youth players, state format (no change of behaviour), release order |
| ia2s138, ia2s141 | 2026-12-20 and 12-21 | accepted incoming offers |
| C27j, fc1i, ia2s145 | 2026-12-22 | national tournaments of 5 August |
| c27k / c27koff, fc1j, ia2s145f (with `loan_buy`), fd1 (names proposed; runs s145f*) | **PENDING approval** | below; fd1 is the first reference for the career defaults |

What moves the proposed references (branch `s1b-close`, final chain s145f at 576d90f, ctest 161 passed, 0 failed, 0 skipped; every earlier configuration identical to chain s145d at 415bec1):

| Change | Commit | First effect | Evidence |
|---|---|---|---|
| 1 January: squads completed before the players develop | 98f3336 | main audits, step 159 (2 January 2022) | runtime order (probe 45) |
| Stored wages of 29 players scaled by their rating | 6e5afe8 | wages of these players, first at the 2021 season build; the random numbers do not move | runtime: 15 of 16 wage changes (probe 114), renewals of probes 42, 47 and 48 |
| Scouting at career start and with stops "Never" | 292e6ec | constructed careers | static; oracle for the settings |
| Computer clubs' moves of 1 August in a new career | 371484b | fresh career, step 31 (1 August 2020) | runtime, exact: 25 of 25 moves, 555 squads |
| "1st window transfers" Disabled respected everywhere | 7381834 | none: no reference uses the setting | runtime (probe 115, career 3) |
| Scouting, player events and incoming offers on by default | 576d90f | none for the existing references (they choose their own configuration); a first reference for the new defaults | user decision D6 |
| All lists of 5 August drawn before the fixtures are filed | 3c8ff5c | August 2023 tournaments; audits from step 662 | runtime, exact: 332 of 332 records |

Size: against c27j, 242 season metrics above 50 change by 0.42 % in the median and 26 by more than 10 %; against fc1i 1.26 % and 23. Later differences follow from the shifted random
numbers and are not traced one by one. No invariant broke and no health counter is above zero. One test expectation changed with the game's evidence:
`august_start_gate` now expects the moves on 1 August.

## 4. Explicit limits, with their milestone

| Limit | Proposed milestone |
|---|---|
| Star-player term of the reference wage (decision D2): star renewals and wages stay slightly low | S1d / S1e (season awards) |
| Default transfer model is approximate: fewer club-less youngsters than the game; the transfer frequency setting has no effect | T7 milestone (D3) |
| Knockout rounds of the European, Asian and American national finals are not filled (S145-2) | S1c |
| Management changes, jobs, the calendar refill after a club change, owner meetings, awards, most news messages | S1d, S1e |
| Development phases 1, 2, 20, 21; the match's part of player growth; match level and time | ME |
| Save files of the original, restart rules, migration of old saves, saving in the middle of a day | host stage |
| User commands that stop with a report: exchange players in counters, a second negotiation with the same seller at a buy-out, re-offer of a loan with a buy-out, a counter or refusal by a sold player | S1c |
| About 95 owner objective classes read but never seen active | S1c, or when a capture shows one |
| Rare competition cases without capture (rows 14 and 15 of the capture queue; leagues with an August start outside the captured region; stale group lists of regulation 9 until February; the refill of regulation 131) | S1c |
| Rules read in the code but never seen in a capture: training style progress and user-chosen training kinds, overage youth leaving, rare scouting grades and preference refusals, days out after a return (rows 20, 21) | S1c |
| Wake date with a scout's find: equal on 5 of 8 stops in probe 115 | S1c (accepted, D5) |
| Computer clubs' offers to the user: their delivery place in the day is provisional; the event checks that need manager lists and the record map keep default answers | S1d, with the messages |
| Payments of contract bonuses; the messages and listeners after a player joins | S1d |
| Careers loaded from a memory capture of the original (a research path) miss the user's tracker entries | none: not a player feature |

The milestones in this table are proposals except where a decision is named. The full register is `docs/s1b-obligations.md`. Its section C and
the open lines of section B were compared with this table on 2026-12-23. Not repeated here: missing cross-checks against the PS4 version (they limit the confidence, not the
behaviour) and points where the port follows the original on purpose. All of this describes version 1.01.00 of the game.

## 5. Decision D3, the numbers

Players who change clubs. T7 is the original search, off by default; "default" is the approximate model in use.

| Period | Game | T7 | Default |
|---|---|---|---|
| 1 to 7 August 2020 | 30 | about 36 | about 290 |
| 7 to 21 August 2020 | 204 | about 204 | about 512 |
| 21 to 27 August 2020 | 199 | about 287 | about 139 |
| 27 to 31 August 2020 | 222 | about 211 | about 51 |
| Frequency lowest, 1 to 4 August 2020 | 2 | 4 / 3 | 176 |
| Frequency highest, 4 to 19 August 2020 | 234 | 241 / 252 | 578 |
| Frequency highest, 19 to 31 August 2020 | 775 | 844 / 840 | 229 |
| Summer 2023, permanent | 888 | 875 / 904 | 989 / 998 |
| Summer 2023, loans | 332 | 302 / 297 | 600 / 566 |
| January 2024, permanent | 213 | 151 / 176 | 250 / 249 |
| January 2024, loans | 217 | 148 / 123 | 212 / 207 |
| January 2024, free signings | 17 | 13 / 15 | 72 / 81 |

Two values are two random courses. T7 is nearer to the game in time and volume and follows the frequency setting, except in January: there its cause of the shortfall was not found and the default
model is nearer in permanent moves and loans. Switching it on would be a new, larger change of all references and needs its own
acceptance (criteria A3, A6 and A8 are open). Decided on 2026-12-23: S1b closes with T7 off, T7 is the next milestone, and no substitute rule is added for the frequency setting.

## 5a. What a career has switched on (D6, decided 2026-12-23)

`ml::career_options` switches on the scouting of the user's club, the daily events of the user's players and the computer clubs' offers for them, for every career with a user club. Before, all three were off by
default. The scouts need their state in the career: a new career and a save have it; a career loaded from a memory capture of the original (the program's `--ml-days` command, a research path and today the only
way the program itself starts a career) does not and keeps the placeholder. The earlier configurations stay available and keep their references.

Verified together (run s145fdef): five seasons with an idle user, 1,077 day steps, 5 season switches, 132 scouting steps, 305 event posts, 152 offers made and all delivered, 50 renewals. The run with save and resume
(16 round trips) ends in the same state; no invariant breaks that did not break before; no competition failed. The result equals, step by step, the earlier configuration with the offers switched on. A user who
acts is covered by the user scenarios, which already ran with all three on.

## 6. Verification for the request

PENDING: gates after the merge on one unchanged tree (main, scouting off, fresh career with resume, user scenarios, agents on), with passed, failed and skipped tests.
