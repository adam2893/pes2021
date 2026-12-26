# The Master League after S1: consolidated assessment and proposed S2 roadmap

**S1 is formally closed since 2026-12-26** (full pass on master 82226b00, chain s149d: 198 of 198 tests, every career equal to its reference). Written the same day (session 149) at the user's order, after S1a to S1e, T7 and the popularity awards. **For review: S2 does not start before the user has approved section 6.** Open items: `docs/s1b-obligations.md`; evidence: FINDINGS and the closing reports named below. This report collects and judges; it adds no new claim.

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
| **Career to UI and match engine** | stable read-only views, so that neither reads the World's packed words | missing: S2 package C; the interface is specified in `docs/ml-me-interface.md` |

The match-engine session works in parallel on player movement (slice B). It needs nothing from S2 until a whole match runs; what passes between the two sides is specified in `docs/ml-me-interface.md`, reviewed by that session on 26 December.

## 6. Proposed S2 roadmap

**Aim:** you can create a career in the program, play it by typed commands, save it, close the program and carry on, on a code base that the user interface and the match engine can build on.
**Rule for the whole stage:** the reference careers stay byte-identical. A package that has to change one says so before and asks.

### 6.1 Overview

| Step | Package | Working hours | Depends on | What you can use afterwards |
|---|---|---|---|---|
| 1 | **A. Save files** (mandatory) | 4 to 6 | - | nothing to play yet; a career run by the program can be stopped, copied and carried on from a file |
| 2 | **B. Career in the program** (mandatory) | 6 to 9 | A | **the first playable career:** in a terminal, without menus; your own matches are simulated |
| 3 | **D. Build and tests** | 3 to 5 | - (after B, so that B's program is covered) | nothing new to play; the project builds on another computer |
| 4 | **E. The four approximations**, one bounded look | 3 to 5, hard limit 5 | - | possibly a truer morale of your squad at the turn of a month; else nothing |
| 5 | **C. Structure for interface and match engine** | 8 to 12 | A, the agreed interface with the match engine | nothing new to play; the UI stage can start |
| 6 | **G. Close** | 2 to 3 | all | the same career, checked over long runs |
| | **Sum** | **26 to 40** | | |

**What the hours mean.** They are the assistant's own working hours with test runs, without pauses, usage limits, your reviews and time on the test machine. They come from the commit times of the last three stages: S1c (5 packages), S1d (7) and S1e (7) took 14.9, 14.7 and 15.6 working hours, spread over 19 to 33 hours of the clock, so one package of that size took 2 to 3 hours. A is counted as two such packages, B as three, D as one and a half, C as four, G as one; E has a fixed limit. By the same ratio of working hours to the clock S2 would take about one and a half to four days. This is a projection, not a promise: S2 is a different kind of work from S1, and only package A will show whether the pace holds.

### 6.2 The packages

**A. Save files (HOST-2, HOST-4)**
- *Content:* files on disk, written safely (new file first, then replaced); several slots with a small header (club, date, version); loading after a restart; **conversion from version 38 on**, one step per version, with a stored sample of each version as a test; versions before 38 stay refused, because they lack values and nobody has one; saving in the middle of the deadline day; what the original does when a career is loaded in the running program (reading; one capture only if the test machine is used anyway).
- *Accepted when:* (1) for every reference career, saved in one process and carried on in another equals the uninterrupted run, at every stop; (2) each stored sample loads and carries on; (3) a damaged, cut-off or too new file is refused with its reason, and the old file survives an interrupted write; (4) full pass unchanged.

**B. Career in the program (HOST-1, HOST-3)**
- *Content:* commands of the host program: create a career (club, start in July or August, settings) from your installed game; go on by a day, to the next stop or to a date; show squad, table, fixtures, news, finances and offers; answer scenes and offers; buy, sell, loan, renew, list players, set training and scouting; save and load. All through the functions that exist and their original checks and refusals.
- *Accepted when:* (1) a scripted career typed into the program equals the same career run by the tests, byte for byte; (2) every command of the career code can be reached, and a refused one names the original's reason; (3) you play one season start to the winter window without help from the source code; (4) full pass unchanged.
- *Not in it:* menus, pictures, sound, a played match.

**D. Build and tests**
- *Content:* shared code as a few libraries (two files are listed about a hundred times each in the build file, for 178 programs); build file split by area; no paths of this computer in 28 files; build and tests without game data, screen or sound, with data tests clearly reported as skipped.
- *Accepted when:* a fresh copy of the repository builds and runs its tests in an empty account; the same tests as before run here, none lost (list compared); full pass unchanged.

**E. The four approximations, one bounded look**
Limit: 5 working hours together, one try per item with a new idea, then the item is accepted with its reason.

| Item | What it means in play | New idea | Hours |
|---|---|---|---|
| S1-A1 morale of your squad at the turn of a month (fitted rule: +3 to -7) | **you would notice it:** unhappy reserves react differently from the original; morale feeds scenes, renewals and form | the earlier search saw ordinary code only; since then 1,590 moved functions may be read. If that fails, one watch on a player's morale in the running game at a month's end names the writer (about half an hour on the test machine) | 1 to 2.5 |
| S1-A3 squad of the world selection | one exhibition match a year; you see names, no effect on a career | callers of the exhibition's squad code, same newly readable functions | 0.5 to 1 |
| S1-A2 day of the monthly settlement | none known: equal in every replayed month; a gap only if a step passes a month's end in an unusual way | use the read window rule directly | 0.5 |
| S1-A4 last bit of a player's value | none: no compared value differs | compare the known power functions on the differing inputs | 0.5 to 1 |

- *Accepted when:* each item is replaced by the original's rule, or stays with a written reason; a changed reference is attributed and approved by you.

**C. Structure for interface and match engine**
- *Content:* read-only views of player, club, calendar and match, so that nobody outside the career reads its packed words (1,153 uses in 114 files today); one result record as agreed in `docs/ml-me-interface.md`; the large table object split by owner; one owner and one writer for each part of the career's state; formats of competitions behind one description, **so that community formats can be added later without a rebuild of the career** (no such format is built in S2).
- *Accepted when:* no file outside the career code uses packed words (checked by a script that stays in the tests); the match-engine session confirms that the result record serves a whole match; saves of version 38 still load; references identical.
- *Two integrations,* each with a full pass, because it touches the whole career code.

**G. Close**
- *Content:* the long careers once more, a career of twenty seasons, register, handoff, closing report.
- *Accepted when:* all criteria above hold on master and the register names an owner for every rest.

### 6.3 Order, risks, and what is left out

- **Order: A, B, D, E, C, G.** A and B come first because they are the only packages you will notice, and because every later change of the state then has to carry its conversion. C comes late, when saves protect it.
- **The interface with the match engine is written:** `docs/ml-me-interface.md`, one page, reviewed by the match-engine session. Two points stay open until its slice C: where cards and injuries lie at the end of a match, and whether team roles act on the pitch. Neither blocks package C. The match engine does not wait for S2.
- **Left out:** screens and mails, the original's own save file, new career rules beyond E, the match engine, community competition formats (after the UI), everything in `docs/after-fidelity.md`.
- **Platforms and renderer (your requirement of 26 December, no extra work in S2):** the packages must leave room for Windows, macOS, Linux, Steam Deck, Android and iOS and for either renderer, bgfx or SDL3 GPU. In practice: A gets its save folder from the platform layer, B's commands need neither window nor keyboard, C's views hand out plain data. The choice of the renderer comes after a bounded comparison at the start of the presentation work.
- **Risks:** C touches every file of the career; conversion binds us to old versions from then on; E may find nothing, as before; the hours of B grow if commands need checks that only the original's menus made (their number is not known, UI-T1).
- **Test machine:** optional only, about half an hour for E and one capture for A.

## 7. Your decisions

Preliminary positions of 2026-12-26: order approved with the interface early; conversion from version 38 on; community formats after the UI with room in the architecture; one more bounded look at the four approximations, depending on what they mean in play and on the effort (table in 6.2). Open:

1. Approve or change this roadmap; S2 begins only then.
2. Package E: all four items within 5 hours (proposed), or only S1-A1, the one with a visible effect.
3. Whether the watch on the running game for S1-A1 may use the test machine if reading fails.

## Appendix: files and presentation of the original, state of the research

**In short:** the files are found and counted, and about half of the kinds that matter can be read. No model of a player or stadium has been decoded, and no original menu runs. What it would take to show the original's presentation is therefore an open question, not a plan.

| Kind | Installed | State | Evidence |
|---|---|---|---|
| Archives (cpk) | 88,388 entries | read, byte-exact | tested on real entries |
| Textures (ftex, dds) | 58,327 | read; textures split over several files are not | tested |
| Database, texts, fonts | 16,464 texts in each of 4 languages, 23 fonts | read | tested |
| Menu layouts and their animations (binary files under `common/menu`) | 761 | placement, labels and part of the animation read; jump and stop commands inside them not | one background drawn by the program and one screen by a research script; not compared with a picture of the original |
| Menu flow (`common/script/flow`) | 2,158 text files | **located, not read**: which screen follows which | none |
| Player animation (gani) | 6,466 | read by the match-engine session | positions within 0.08 mm of the running game |
| Stadium collision (geom) | 111 | read for ball contacts | tested on recorded matches |
| Player and stadium models (fmdl), packages (fpk, fpkd) | 365 loose models, 3,834 and 3,830 packages | **located, not read**; most models probably lie in the packages (hypothesis) | none |
| Films (usm), sound (acb, awb) | 121, 123 | located, not read | none |
| Lua | 10 | located; the mods' interface is not studied | none |

**What a separate workstream would contain,** cheapest first; every step ends with a sample shown beside the original:
1. **Menu flow and menu scripts.** Text files, so probably the cheapest, and the UI stage needs them first: one screen and its way to the next.
2. **The rest of the menu animation** (jump and stop commands), so that a screen moves as it should.
3. **Packages and models:** open one package, decode one player and one stadium, draw them without light. Community tools for these formats exist and would be read, not copied, unless their licence allows it.
4. **Skeleton and clothes on the animated player,** where the match engine's animation work and this one meet.
5. **Light, materials, crowd, film, sound.** Not looked at.

**Proposal:** a limited study of 3 hours for the first point and one sample of the third, at the start of the UI stage, and an estimate only after it. No hours are given for the whole, because nothing measured supports a number.
