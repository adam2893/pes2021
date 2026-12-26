# The Master League after S1: consolidated assessment and proposed S2 roadmap

Written 2026-12-26 (session 149) at the user's order, after S1a to S1e, T7 and the popularity awards. **For review: no substantial S2 work starts before the user has approved section 6.** Open items: `docs/s1b-obligations.md`; evidence: FINDINGS and the closing reports named below. This report collects and judges; it adds no new claim.

## 1. In plain words

A Master League career exists as portable code. It is created from the user's own game files and runs day by day over many seasons: fixtures and competitions, results between simulated teams, condition and injuries, growth, ageing and retirement, contracts and money, owner objectives, scouting, the computer clubs' transfer market, the manager's own purchases, loans, renewals and answers to offers, news and story scenes with their effects, awards, and the manager's career with changes of club, a national team and dismissal.

**What it is not yet.** Nobody can sit down and play it. There are no menus, no played match, no way to start a career in the program and no save file on disk. Only automatic and scripted careers have been run; no person has played one beside the original.

**How close it is to the original.** Single mechanisms equal the original where they were compared, often draw for draw. A whole career does not repeat the original's day for day, because that needs the same random numbers, the user's own matches and every small rule at once. Taken as a whole it is a behavioural reconstruction built from the original's rules, with one fitted rule and a few approximations left (section 4).

## 2. What is there, by area

Evidence: **R** runtime (captures of the running game), **E** emulator (the original's own code run apart from it), **S** static (read only).

| Area | State | Strongest evidence | Weakest part |
|---|---|---|---|
| Career creation from installed files (S1a, K1 to K9) | both start types, first season complete | R: squads, deals and generator of recorded careers | branches only edited data reaches (queue row 8) |
| Calendar, day stops, settings | complete | R: 17 of 17 stops with changed settings, extra stops of 2022 | extra stops of 2023 and 2024: S |
| Competitions, fixtures, draws, tables | all of the original's formats | R: 332 of 332, 92 of 92, 240 of 240 and 296 of 296 records | national finals in Asia and America: E; community formats not built |
| Results between simulated teams | complete | R: 661 of 662 matches roll for roll | the manager's own match is simulated too |
| Condition, injuries, ageing, retirement, youth | complete for simulated matches | R: 20,329 of 20,329 condition levels, 775 of 775 retirements | month-turn morale of the user's squad: a fit |
| Player development and training | complete for simulated matches | R: 16,646 of 16,668 players on 1 January; 3,728 player-days | phases 1, 2, 20, 21 and progress below 40 need a played match |
| Contracts, wages, renewals | complete | R: 17,719 of 17,719 renewed wages | last bit of a value (power function not identified) |
| Club finances and prize money | complete | R: budgets of recorded careers; daily income in 173 of 173 captured steps | trigger of the monthly settlement is behavioural |
| Owner objectives and meetings | complete | E: 157,500 comparisons; R: recorded cycles | 95 classes never seen active in a capture |
| Scouting | complete | R: three chained days; E: settings and grades | a find's screen |
| Computer clubs' transfer market (T7) | the original's search is the default | R: 29 of 29 decisions of a captured pass; ten random courses as close to the game as to each other | three volumes slightly off, cause unknown (T7-L1) |
| The manager's transfers (A7, S1c) | purchases, loans, buy-outs, counters, renewals, sales, deadline day | R: outcomes of probes 98 to 113 | order of draws in a negotiation; rare deals S or E; three exchange deals refused |
| News, story scenes, awards (S1d) | 57 of 88 messages, 104 of 205 scenes, awards, players of the year | R: 47 messages, award tables; E: scene conditions | effects of most scenes: S; mails not sent |
| The manager's career (S1e) | offers, change of club, both posts, dismissal, coach market | R: offers, both posts over 104 steps; E: five changes of club, dismissal | **dismissal and what follows never seen running** |
| Popularity awards (S1E-8) | complete | R: ten captured award days, every player equal, fans on four days; E: 360 days in eight states | eleven of the month: read, never reached in captures |
| Save and resume | own format, version 38; equal after every one of 4,369 reloads | regression only | no file on disk, no older versions; not compared with the original's load |

## 3. Evidence in numbers

- **Ported functions of the original:** 561, of which 359 are marked exact and 202 behavioural. "Exact" speaks about one function as read or compared, not about a career.
- **Kind of evidence named in the port table for `src/game`** (counted by its text, so a rough measure): of 356 exact ones 181 name captures of the running game, 27 the emulator, 53 both and 95 only a reading; of 202 behavioural ones 92, 2, 1 and 107. The static ones are mostly small helpers whose caller is checked on captures.
- **Checks:** 198 automatic tests, 38 emulator comparisons (`src/tools/oracle/spec_*.py`), captures from 106 numbered probes of the running game, five-season reference careers with an idle manager, career defaults, three scripted managers and four careers with changes of post, each repeated on every integration.
- **What the reference careers prove:** that nothing changes unnoticed, that squads, contracts and competitions stay sound, and that save and resume are equal. **They do not prove equality with the original.**
- **Not proved by any run of the game:** dismissal and aftermath, a career of a person, several seasons of the original beside ours. The longest chain of the original we hold is a set of captures of single days over three and a half seasons.

## 4. Gaps, by kind

1. **Rules of ours in place of the original's:** morale of the user's squad at the turn of a month (fit, S1-A1); squad of the world selection in one exhibition match (guess, S1-A3); trigger of the monthly settlement (behavioural, S1-A2); last bit of a player's value (S1-A4). The first is the only one a player would notice.
2. **Read but not seen running:** S1E-6 dismissal, S1c-V1 rare deals, RV-1 to RV-3. No work is needed for them, only a capture when the machine is used anyway.
3. **Refused with a report:** three exchange deals (S1b-C1), formats of community databases (FL27-1), code on the closed list of the startup protection (never read or run).
4. **Missing because there is no screen:** manual choice of the national squad (S1E-9), line-up setting (S1E-10), mails with offers and dismissal (S1D-10), report of a stop with followers (S1D-8), a player's mark (S1D-7), limits of the menus (UI-T1).
5. **Missing because there is no played match:** section 5.
6. **Missing host:** creating a career, files, restart, conversion of saves (HOST-1, HOST-2, HOST-4).

## 5. What S1 waits for elsewhere

| From | What the career needs | What the career offers today |
|---|---|---|
| **Match engine** | one result record per match: minutes, substitutes, goals, assists, ratings, cards, injuries, condition; from it development phases 1, 2, 20, 21, growth, training progress, morale, appearances, bookings; a coach's tactics and set-piece takers (S1E-4); four messages and six scenes | the place where the manager's match is skipped (`MlOptions::sim_user_matches`), the squad, line-up and condition of both sides, `Match::result` |
| **UI** | commands and screens of section 4, point 4; settings (S131-3, S131-5); mails and digest screens | every command as a function with the original's own checks and refusal codes; all texts and scenes as data |
| **Career to UI and match engine** | stable read-only views, so that neither reads the World's packed words | missing: S2 package C |

The match-engine session works in parallel on player movement (slice B). It needs nothing from S2 until a whole match runs; the result record should be agreed with it before package C fixes it.

## 6. Proposed S2 roadmap

**Aim:** a career can be created, saved, closed, reopened and carried on in the program, on a code base that the UI and the match engine can build on. **Rule for the whole stage:** the reference careers stay byte-identical; a package that must change one says so before.

| Package | Content | Done when | Depends on |
|---|---|---|---|
| **A. Saves (mandatory, HOST-2, HOST-4)** | files on disk, written safely (new file, then replace), several slots with a small header; load after restart; **conversion of older versions from 38 on**, with one stored sample per version kept as a test; versions before 38 stay refused, because they lack values and no player has one; saving inside the deadline day; what the original does on a load in the running program (static, then one capture if the machine is used) | a career saved in one process and carried on in another equals the uninterrupted one, for every reference career; a sample of each version loads; a damaged or cut-off file is refused with its reason and the old file stays | - |
| **B. Career in the program (mandatory, HOST-1, HOST-3)** | create a career from the installed files (club, start type, settings), step days, stop at scenes, offers and matches, give the manager's commands, save and load: as commands of the host, without screens | a scripted career run through the host equals the same career run by the tests | A |
| **C. Structure for UI and match engine** | read-only views of player, club, calendar and match; one result record; tables of `MlTables` split by owner; one owner and one writer per part of the World; copies kept by hand removed | no reader outside the career uses packed words; references identical | agreed with the match-engine session |
| **D. Build and tests** | shared platform code as one library (`exe_tables.cpp` and `editdata.cpp` are listed about 100 times in the build file); build file split by area; no paths of this computer in tools and tests; build and tests without game data, screen or SDL, with data tests clearly skipped | a fresh copy of the repository builds and tests with nothing else present; the usual chain unchanged | - |
| **E. Fidelity rests (small, bounded)** | S1-A1 to S1-A4: look once more for the original's code of the month-turn morale and the world selection with the methods found since; use the read window rule for the settlement | each is replaced by the original's rule, or stays with a written reason; reference changes attributed and approved | - |
| **F. Extension layer for competition formats (FL27-1)** | a format described by data: groups, rounds, dates, draw | the formats of Football Life 2027 run as data; original careers identical | C; **optional: could wait until after the UI** |
| **G. Close** | long runs, documentation, register | criteria above | all |

**Order proposed:** A, B, then D beside E, then C, then G; F after the UI unless the user wants mods earlier. A and B come first because they are the only packages a player will notice, and because every later change of the World then has to carry its conversion.

**Not in S2:** screens, mails, the original's own save file (no need shown; reading it could be a later import function), new career rules beyond package E, anything of the match engine.

**Risks.** Package C touches every file of the career, so it needs small steps with the full chain; conversion of saves binds us to old versions from then on; finding the code of package E may fail, as it did before.

**Verification machine:** none needed for A to D; one optional capture for A (load in the running game) and for E.

## 7. Decisions for the user

1. Approve, change or reorder the packages of section 6.
2. Conversion of saves from version 38 on (proposed), with older ones refused.
3. Package F inside S2 or after the UI (proposed: after).
4. Whether package E belongs to S2 (proposed) or the four approximations are accepted as they are.
