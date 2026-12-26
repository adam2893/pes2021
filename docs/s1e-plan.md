# S1e plan: the manager's career (jobs, national teams, dismissal, coaches)

Status: **approved by the user on 2026-12-25**, with the further requirements in `docs/user-decisions.md` (policies apart from rules; scripted careers for every change of post; no unasked early end of long runs; every field accounted for; laboratory copy before manual sessions; unread code as exact-fidelity obligations). **Packages A to G are done** (A to D merged as integration 1 on 2026-12-25; E to G finished on 2026-12-26 on branch `s1e`, FINDINGS "S1e package E", "F", "G" and "package D's rules in the original's own code"). Result against the criteria, limits and verification: `docs/s1e-closure-report.md`, which waits for the user's decision. After package A this plan was then updated once: sections 1, 2, 5, 6, 7 and 9. Milestones L0 to L5 are defined in `docs/ml-career-lifecycle-plan.md` and guide 18.10; this plan makes them concrete.

Gameplay goal: the manager's own career works. Other clubs and national teams offer him a post, he can accept, refuse or let the offer pass, move to another club in the middle of a career, manage a club and a national team at once, give up the national team, and lose his post. Around him the computer clubs change their coaches, as in the original.

## 1. What we already hold

| Subject | Evidence today |
|---|---|
| Club job offers | read in full; all 11 captured offers agree with the rule in day, league and place |
| Coach market | read in full; 33 captured changes in 11 rings of three; all 22 clubs with a known table agree |
| Dismissal | the handler and the conditions of all six scenes are read; the career goes on after it; no capture |
| Moves of the manager | every handler of a change of post is read; table of about 35 parts in the inventory; no capture |
| National team | offers, acceptance, giving up and the squad are read; the job word is empty in all captures before S1e; the laboratory session of 25 December 2026 added two careers with a national post |
| Offers as negotiations | the game uses its contract station for coaches too (kinds 2 and 3); the port has the station, the rounds and the inbox for players |
| Texts and messages | nine message kinds, their mails and five scenes are catalogued (`docs/s1d-messages.tsv`, `docs/s1d-scenes.tsv`) |

Size, measured on the names database: nine groups of 217 functions, about 68 KB of original code. The largest is the computer clubs' coach agent (45 functions, 24 KB). No rule of S1e needs code that we do not read: the function counted against the coach of the year belongs to a menu class.

## 2. Work packages

| Package | Content | Needs | Changes existing careers? |
|---|---|---|---|
| **A. Reading and catalogue (L0)** | every reader and writer of the two job words; the offer generators with dates, eligibility, terms and deadline; accept, refuse, resign and dismissal handlers; a table with one row per part of the career: what the game keeps, resets or builds anew at a move. The 11 offers and 33 coach changes of the captures are checked against the reading. After it the plan is updated once | nothing | no |
| **B. Coaches as part of the career** | coach records in the World and the save; coach market with tactics and line-up (S1D-1); coach of the year (S1D-9, readable in full) | A | **yes** (line-ups and draws) |
| **C. Offers** | generation, the manager's own request to a club, terms, deadline, messages 0x3B, 0x3C, inbox; letting pass; the policy of automatic careers, apart from the rules | A, B | **yes** (draws of the generator) |
| **D. Rests that change draws** | emergency signing (S1D-6), the three rests of S1D-12 | A | **yes** |
| **E. One operation for every change of post** | accept a club, take or leave a national team, dismissal: one shared operation for the parts in section 7 of the inventory; first one question for "the user's club" instead of three; messages 0x2D, 0x31, 0x58; scenes 33 and 149 to 153. (Message 0x6B belongs to a player's career and is dropped) | A, B, C | only careers in which a post changes |
| **F. National team** | the user's squad (0x03), fixtures, tournaments, both posts at once, giving up the post by not renewing | E | the same |
| **G. Saving and long runs (L5)** | pending offers, both posts and the manager's history in the save; new scripted long runs: one with a club change in mid-season and one at the season's boundary, one with both posts, one with a dismissal | E, F | adds reference runs |

## 3. Combined implementation and verification

- **Integration 1: B, C and D.** Everything that moves the course of the existing careers goes in together: one reference change, one save version, one full chain before and one after the merge. First difference per commit with a proved cause, as in S1d.
- **Integration 2: E, F and G.** Existing references must stay equal; the new scripted runs become additional references. One full chain before, one after. *This did not hold:* package E changes no draw of the existing runs, but the national squads of the call-up days (F) and faults of the port found on the way (G) change every career. Each first difference has its proved cause (FINDINGS "S1e packages E, F and G, full chain"); new references are proposed.
- B and C share the contract station with the player negotiations, so their emulator checks use the harness that exists (`spec_day_rules.py`, `spec_scenes.py`). E is built once and used by all four changes of post.
- Focused tests while working, no full chain between single changes. No more than two integrations.

## 4. Acceptance criteria

| Package | Accepted when |
|---|---|
| A | every handler and every written field has a row with its evidence; each of the 11 captured offers is explained by the rule, or the difference is named |
| B | the captured coach changes come out in number, day, clubs, tactics and line-up given the captured state; the rule equals the original in the emulator on states with and without a move |
| C | offers equal the original in the emulator on captured states, with a positive count; the captured offers agree in club, day and terms as far as the captures hold them |
| D | each rule equals the original in the emulator, with a positive count |
| E, F | the state after a change of post equals the original's own handlers in the emulator, part by part; where a runtime session is held, it equals the captures as well. A part that is only read is marked static |
| G | five seasons run to their end with a club change, with both posts and with a dismissal; saved and resumed equals uninterrupted, also on a day with a pending offer and on a day with both posts |
| all | full test suite, no weakened test, old references kept, evidence types apart, unread behaviour reported and not invented |

## 5. Runtime evidence

What captures already show (offers, coach changes) needs no new session. What no capture shows is the state after a change of post. Order of means:

1. **The original code in the emulator** on held captures: generator, answer, coach market, the handlers of a move. This should decide most of B, C, D and much of E.
2. **One unattended session in the laboratory copy.** Tested on 2026-12-25: a career save loads there without a person, the career menus and Manager Offers are reached with keys, and time can be advanced. The save stands on 4 July 2022. Cases, in one script:
   - 4 August 2022: national offers; accept one; the squad after the next daily step; one international break;
   - "Transfer Request" to a club, its answer, acceptance, the change of club on 31 December;
   - an offer that is left to pass;
   - whether the game can be saved while a scene waits (HOST-3).
   Still to be tried before the script is written: a match day and a scene without a person, and a memory image in a career. A dismissal has no safe way to be caused; it stays with the emulator unless one of the runs brings it.
3. **A session with the user at the machine** only if 2 fails, with everything prepared: the same script, one sitting.

Rows 16 to 18 of `docs/vm-capture-queue.md` are merged into this one session. The machine is shared with the match-engine work; the time is agreed with that session.
If no session can be held, E and F can still be complete under the rule of S1c and S1d (original code and port agree in the emulator with the memory accounted for); the closing report then says that no capture shows a change of post.

## 6. The user's part

| When | What | Kind |
|---|---|---|
| Done | approval of this plan (2026-12-25) | - |
| Done | the rules for automatic careers (below), approved 2026-12-25 | - |
| Integration 1 | new references and merge | one answer |
| Integration 2 | merge, additional references, closing if the criteria hold | one answer |
| Session on the test machine | none: the unattended session of 25 December 2026 worked | - |

**Automatic careers (approved 2026-12-25).** As with the scenes, this is our rule for runs without a person, not the game's. A played career has none of it and waits for the manager.

- Offers are left to pass. In the original this has no effect on the club post.
- A dismissal does not end a run. Two policies, named in every report:
  - *keep the post*: the dismissal is reported but not carried out. For the existing long reference runs, so that they stay comparable and at one club for five seasons;
  - *take an offer*: the dismissal is carried out as in the game, and on the last day to choose the first open offer is taken. For the new runs that test changes of post. When there is no offer on that day, the run stops with a report instead of inventing one.
- Scripts can choose any offer, request, refusal or national post by date.

How long a sitting would take is not estimated: no comparable script exists yet.

## 7. Working time

First estimate for the whole stage: 15 to 20 hours of my own working time. Package A took about an hour and a half. **Now: about 12 to 17 hours more**, without waiting for answers or for the shared machines:

| Part | Hours |
|---|---|
| B, C, D | 4 to 6 |
| Integration 1 (two full chains of 14 minutes, causes of the differences, records) | 1 to 2 |
| E, F | 5 to 7 |
| G and integration 2 | 2 |

Basis: S1c took 17 hours, S1d about 22 hours including two waits. What became easier: the coach of the year has no unreadable part, a career loads in the laboratory copy, and an ordinary change of club can reuse the port's start of a career. What became larger: the manager's own request to a club, the ultimatum in autumn and the check in December, and the three ways the port asks for the user's club. The least certain part is still E.

## 8. Not part of S1e

The screens for offers and squads (UI), playing national matches (match engine), career creation and files on disk (S2), a player's career (Become a Legend). Rare cases without effect on a career do not hold the stage.

## 9. Risks

- **Automatic careers fail their aims.** With the first answer the club missed its aim in five of five seasons (FINDINGS "S1d closing work"), so the original would dismiss the manager in each of them. The policies of section 6 keep long runs alive.
- **Two teams with the user flag.** With a national team the port's "first team of the user" could be the nation. One accessor for the club and one for the nation comes before any other work of E; the references must stay equal.
- **A change of post at the season's boundary** comes on the days on which contracts, loans, youth players and the season itself change. The order within the day decides; it is checked with the original's day step in the emulator.
- **Protected code:** no rule of this stage depends on it, as far as the calls were followed (depth 4). Functions that are not on the list of readable ones stay closed.
