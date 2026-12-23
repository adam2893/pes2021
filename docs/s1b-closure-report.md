# S1b acceptance report (2026-12-23, session 145)

**Status: formally accepted by the project owner on 2026-12-23, within the scope and limits stated here** (section 9). Evidence stays in FINDINGS and the documents named; this report collects it and claims nothing beyond the captures.

**In one paragraph.** Of the 14 requirements of S1b, 11 are met for the tested scope and three were moved to later milestones by the owner's decisions (original transfer search, management
lifecycle, save files and restart). They are not claimed as met. A career runs five seasons, with an idle or an acting user; the runs with an idle user end in the same state when they are saved and resumed on the way.

## 1. What S1b delivers, in plain words

A Master League career runs day by day over several seasons without the original program: fixtures and competitions, results of simulated matches, condition and injuries,
player growth, ageing and retirement, contracts and wages, club finances, owner objectives, scouting, the computer clubs' transfers, and the user's own purchases,
loans, renewals and answers to offers. A career can be created from the user's game files and saved and resumed with the same result. There is no match play and no
menu yet: those are the match engine and the UI milestones.

**Not claimed.** That a career equals the original's day for day. Single mechanisms are exact where section 2a says so. As a whole, a career is a behavioural reconstruction with
the limits of section 4.

## 2. Requirements

Evidence: **runtime** = compared with captures of the original game; **oracle** = compared with the original's own functions run in the emulator; **static** = read in the
executable; **regression** = only shown not to change. Numbers are those of `docs/s1b-acceptance-matrix-2026-12-20.md`.

| # | Requirement | Status proposed | Evidence | Confidence and what it does not cover |
|---|---|---|---|---|
| 1 | Daily simulation over several seasons | met for the tested scope | runtime on many subsystems; five-season audits; tests 161 of 161 | exact and behavioural parts mixed, listed per batch in the S1b inventory; morale after matches partial |
| 2 | Integrated verification | met for the tested scope, confirmed on master after the merge | five-season audits (active and idle user), a constructed career with save / resume, user scenarios with and without retries, `loan_buy` | regression evidence: it finds breaks, it does not prove equality with the game |
| 3 | Calendar corrected | met | runtime for the 2022 stops (probe 47); static | the even-year stops of 2023 and 2024 rest on the same rule, static |
| 4 | Settings audit | met with one named exception | static for all rows; oracle for every value of the transfer settings; runtime for all four stops values (exact), the first window and both ends of the transfer frequency | **exception: the transfer frequency has no effect in the default transfer model** (sections 5 and 6); negotiation difficulty not captured in the game; match level and time belong to the match engine, salary display and currency to the UI |
| 5 | The user's transfers, loans, renewals, incoming offers | met for the tested scope | runtime (probes 98 to 113) for the outcomes observed; static for the rest | wake date accepted under decision D5; unsupported cases fail closed (section 4) |
| 6 | Original transfer search (T7) | **moved, not met**: own milestone T7 (D3, 2026-12-23) | runtime: see section 5 | the default model stays in use |
| 7 | Management lifecycle (sacking, job offers, national teams) | **moved, not met**: S1d / S1e (D4, 2026-12-22) | - | - |
| 8 | Physical save files, restart, migration of old saves | **moved, not met**: host stage, before the UI (D4, 2026-12-22) | round trip and resume tests of the port's own format | the original's save file is not written |
| 9 | Idle-user career explained | met | five-season idle audit; dump counts | - |
| 10 | Player record initialisation | met | static; runtime (four dumps) | - |
| 11 | Career setup emulation runs to its end | met | oracle: generator equal to probe 65b | - |
| 12 | Scouting for the user's club | met for the tested scope | runtime (probe 92 start state); static | the find messages' screen is not ported |
| 13 | Special development phases | met, four phases later | runtime (3,728 player-days) | phases 1, 2, 20 and 21 need counters from played matches |
| 14 | Unsupported cases explicit | met | the register itself, fail-closed checks | section 4 |

## 2a. Functionality and fidelity

Levels (guide 10.4): **exact** = same output as the original for the same input, order and random draws included; **behavioural** = same decisions or distributions, not draw by draw;
**approximate** = fitted to observations because the rule is not in use. Of the 437 original functions with a port, 281 are recorded as exact and 156 as behavioural. "Exact" is a statement about the function
as read or compared; it does not make a whole career exact.

| Area | Level | Shown against the original game | Not shown |
|---|---|---|---|
| Calendar, day stops, setting "stops" | exact | 17 of 17 next stops in two recorded careers with changed settings; the extra stops of 2022 | the even-year stops of 2023 and 2024 (static); the wake date, 15 of 17 |
| Competitions, fixtures, draws | exact | 332 of 332 records of 5 August 2020, 92 of 92 of August 2023 (place, round, date), 240 of 240 European group fixtures, 296 of 296 qualifiers | return of the national tournaments in 2027 (static); their knockouts are missing |
| Results between computer clubs | exact | 661 of 662 matches roll for roll | the user's own match: needs the match engine |
| Condition, injuries, ageing, retirement | exact where compared | 20,329 of 20,329 condition levels in the off-season, 775 of 775 retirements | morale after matches is partial |
| Player development | exact where compared | 16,646 of 16,668 players' abilities after 1 January fit the rule; 3,728 player-days of the user's special phases | phases 1, 2, 20, 21; user-chosen training kinds (static) |
| Computer clubs' moves of 1 August in a new career | exact | 25, 24 and 23 deals in three careers, 555 squads each | - |
| Computer clubs' transfers on all other days | **approximate** | summer 2023: 989 / 998 permanent moves against 888; loans 600 / 566 against 332 | who moves, on which day; no effect of the frequency setting |
| Contracts, wages, renewals | exact rule, with one term missing | 15 of 16 adjusted wages; 473 of 487 new wages of July 2021 | star players' extra term (limit D2) |
| Finance, owner objectives | exact as read | finance states of recorded careers; objectives of probes 43 and 74 | about 95 objective classes never seen active; rewards tied to season awards |
| Scouting | exact as read | start state equal to a recorded career; settings by emulation | the finds of a whole career; wake date with a find 5 of 8 |
| The user's purchases, loans, renewals, answers | behavioural | outcomes of probes 98 to 113; renewal chance equal for two of three players | draw order in a negotiation; combinations never captured |
| Computer clubs' offers to the user, player events | behavioural | 1,187 of 1,187 event rolls given the state; an accepted sale completing the next day | the place of the delivery within the day; checks that need manager lists |
| Save and resume | own format | same end state after 16 round trips in five seasons | the original's save files |
| A whole career, day for day | **not verified** | - | no recorded career was compared from start to end; five-season runs show stability, not equality |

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
| C27k, fc1j, ia2s145f, fd1 | 2026-12-23 | the closure work, table below; fd1 is the first reference for the career defaults, ia2s145f includes the first one for `loan_buy` |

What moved the last references (branch `s1b-close`, final chain s145f at 576d90f, ctest 161 passed, 0 failed, 0 skipped; every earlier configuration identical to chain s145d at 415bec1):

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
numbers and are not traced one by one. No kind of invariant break is new. Audit counters above zero, the same kinds as in the earlier references: the stale owner field of players (the original has it too,
checked on its captures), the squad of a user who signs nobody falling below 18 players, up to three clubs below 18 at the start of a new career and one at a season build, and one loan still open after its
end date at one October check of each run with a scripted user (S145-3, not examined). One test expectation changed with the game's evidence:
`august_start_gate` now expects the moves on 1 August.

## 4. Limits and deferred obligations, with their milestone

| Limit | Proposed milestone |
|---|---|
| Star-player term of the reference wage (decision D2): star renewals and wages stay slightly low | S1d / S1e (season awards) |
| Default transfer model is approximate: fewer club-less youngsters than the game; the transfer frequency setting has no effect | T7 (D3) |
| Original transfer search, all open criteria (A1 follow-ups, A2 probe 73, A3 January, A6 club lists after a load, A8) | T7 (D3) |
| Knockout rounds of the European, Asian and American national finals are not filled (S145-2) | S1c |
| Management changes, jobs, the calendar refill after a club change, owner meetings, awards, most news messages | S1d, S1e |
| Development phases 1, 2, 20, 21; the match's part of player growth; match level and time | ME |
| Save files of the original, restart rules, migration of old saves, saving in the middle of a day | host stage |
| User commands that stop with a report: exchange players in counters, a second negotiation with the same seller at a buy-out, re-offer of a loan with a buy-out, a counter or refusal by a sold player | S1c |
| About 95 owner objective classes read but never seen active | S1c, or when a capture shows one |
| Rare competition cases without capture (rows 14 and 15 of the capture queue; leagues with an August start outside the captured region; stale group lists of regulation 9 until February; the refill of regulation 131) | S1c |
| Rules read in the code but never seen in a capture: training style progress and user-chosen training kinds, overage youth leaving, rare scouting grades and preference refusals, days out after a return (rows 20, 21) | S1c |
| Wake date with a scout's find: equal on 5 of 8 stops in probe 115 | S1c (accepted, D5) |
| Runs with a scripted user: one loan is still open after its end date at one October check and gone at the next one (S145-3); cause not examined | S1c |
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

## 6. Default configuration of a career (D6, decided 2026-12-23)

| Part | Default | Remark |
|---|---|---|
| Scouting of the user's club | on | new careers and saves; a memory capture has no scout state |
| Daily events of the user's players | on | with a user club |
| Computer clubs' offers for the user's players | on | with a user club |
| Automatic renewal requests of the user's players | on | since 2026-12-08 |
| Owner objectives | on | since 2026-12-01 |
| Computer clubs' original transfer search | **off** | T7 milestone; until then the transfer frequency setting has no effect |
| Playing or fully simulating the user's own match | off | match engine |

`ml::career_options` switches on the scouting of the user's club, the daily events of the user's players and the computer clubs' offers for them, for every career with a user club. Before, all three were off by
default. The scouts need their state in the career: a new career and a save have it; a career loaded from a memory capture of the original (the program's `--ml-days` command, a research path and today the only
way the program itself starts a career) does not and keeps the placeholder. The earlier configurations stay available and keep their references.

Verified together (run s145fdef): five seasons with an idle user, 1,077 day steps, 5 season switches, 132 scouting steps, 305 event posts, 152 offers made and all delivered, 50 renewals. The run with save and resume
(16 round trips) ends in the same state; no invariant breaks that did not break before; no competition failed. The result equals, step by step, the earlier configuration with the offers switched on. A user who
acts is covered by the user scenarios, which already ran with all three on.

## 7. Verification

Final branch chain s145f (576d90f): 161 of 161 tests passed, 0 failed, 0 skipped, with scouting on and off; all earlier configurations identical to the chain before it; the defaults as in section 6.

Master after the merge (54e3506, chain s145pf, one unchanged tree):

| Run | Compared with | Result |
|---|---|---|
| Tests, scouting on and off | - | 161 of 161 passed in both, 0 failed, 0 skipped |
| Five seasons, main and idle user, scouting on | c27k | identical |
| Five seasons, main and idle user, scouting off | c27koff | identical |
| New career, five seasons, save and resume | fc1j | identical; resumed run ends in the same state |
| New career with the defaults of section 6, idle user, save and resume | fd1 | identical; resumed run ends in the same state |
| Scripted user, default and retry mode, and loan then purchase | ia2s145f | identical |
| New career with the original transfer search on | run s145fag | identical |

History: `docs/verification-log.tsv` holds every recorded run since 2026-12-13 with commit, reference and result; earlier runs are in FINDINGS and `REFERENCE_PROVENANCE.md`. The log keeps runs
with differences too. Regression runs show that nothing changed unintentionally; they are not evidence of equality with the game.

## 8. Recommended next milestone: T7

Purpose: the computer clubs find and buy players by the original's rules, and the transfer frequency setting works. The criteria A1 to A8 stay as approved
(`docs/t7-promotion-assessment-2026-12-05.md`, entry state and open items in its section 0).

1. Offline first: the second club pass of a day, the club lists after a load, the invariant rerun, five seasons on the Football Life 2027 database.
2. January, 151 / 176 permanent moves against 213: needs a new hypothesis or a capture of January passes. The capture waits until the match-engine work has released the test machine.
3. Then the comparison with the search switched on, new references and the owner's approval of the switch.

Out of its scope: rows of S1c, messages (S1d), management lifecycle (S1e), save files (host stage).

## 9. Acceptance record

- **Accepted on 2026-12-23** by the project owner, "within its documented scope and limitations". Accepted state: master 2897fe3 (code of 54e3506), references c27k / c27koff, fc1j, ia2s145f, fd1.
  The text of sections 1 to 8 is the one submitted.
- **Open items:** each has a milestone in the first section of `docs/s1b-obligations.md`. The program's missing career creation (section 6) is HOST-1, milestone S2.
- **Integrity check of the emulator evidence, done at the acceptance:** **no S1b evidence is invalidated.** The emulator takes the initial contents of the game's data section from the program file; the question was
  whether the running game has other values there. 45,808 of 3,360,768 bytes do differ (two captures). Every emulator check the project cites was run again with a recorder on those reads: the only differing value any of
  them reads is the compiler's stack-protection value, which cannot change a result. The two data tables the port reads from that section are unchanged. One research check, of the scouting step, stops at memory that was not
  captured, as it is designed to; the scouting evidence is the comparison with three captured game steps (`scout_step_test`). Details: FINDINGS "S1b acceptance: emulator evidence check".
