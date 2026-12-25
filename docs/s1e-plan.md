# S1e plan: the manager's career (jobs, national teams, dismissal, coaches)

Status: **approved by the user on 2026-12-25**, with the further requirements in `docs/user-decisions.md` (policies apart from rules; scripted careers for every change of post; no unasked early end of long runs; every field accounted for; laboratory copy before manual sessions; unread code as exact-fidelity obligations). Package A is being worked on. Milestones L0 to L5 are defined in `docs/ml-career-lifecycle-plan.md` and guide 18.10; this plan makes them concrete.

Gameplay goal: the manager's own career works. Other clubs and national teams offer him a post, he can accept, refuse or let the offer pass, move to another club in the middle of a career, manage a club and a national team at once, give up the national team, and lose his post. Around him the computer clubs change their coaches, as in the original.

## 1. What we already hold

| Subject | Evidence today |
|---|---|
| Club job offers | 11 different offers (message 0x3B) in the 508 captures, May 2021 to June 2022, up to three on one day; the generator 0x140FA21B0 and the answer 0x140FA4820 decompile cleanly |
| Coach market | 33 coach changes in 10 pairs of captures, in rings of three clubs; the move 0x140F6A830 is read |
| Dismissal | `MLUser_Dismissal` 0x141589B10 is read; five scenes (149 to 153) and scene 33 lead to it; no capture |
| Moves of the manager | the two listeners 0x140FB95C0 and 0x140FB9A60 decompile cleanly; no capture |
| National team | the job word EditData +0x1798AB4 is empty in all 508 captures; the squad routine 0x141318100 is partly read |
| Offers as negotiations | the game uses its contract station for coaches too (kinds 2 and 3); the port has the station, the rounds and the inbox for players |
| Texts and messages | nine message kinds, their mails and five scenes are catalogued (`docs/s1d-messages.tsv`, `docs/s1d-scenes.tsv`) |

Size, measured on the names database: nine groups of 217 functions, about 68 KB of original code. The largest is the computer clubs' coach agent (45 functions, 24 KB). One function of the coach-of-the-year group (behind 0x140FD9990) lies in code we do not read; a rule that needs it stays closed.

## 2. Work packages

| Package | Content | Needs | Changes existing careers? |
|---|---|---|---|
| **A. Reading and catalogue (L0)** | every reader and writer of the two job words; the offer generators with dates, eligibility, terms and deadline; accept, refuse, resign and dismissal handlers; a table with one row per part of the career: what the game keeps, resets or builds anew at a move. The 11 offers and 33 coach changes of the captures are checked against the reading. After it the plan is updated once | nothing | no |
| **B. Coaches as part of the career** | coach records in the World and the save; coach market with tactics and line-up (S1D-1); coach of the year (S1D-9, as far as readable) | A | **yes** (line-ups and draws) |
| **C. Offers** | generation, terms, deadline, messages 0x3B, 0x3C, inbox; refusing and letting pass | A, B | **yes** (draws of the generator) |
| **D. Rests that change draws** | emergency signing (S1D-6), the three rests of S1D-12 | A | **yes** |
| **E. One operation for every change of post** | accept a club, take or leave a national team, dismissal: one shared operation that updates squads, user flags, objectives, budgets, training, scouting, calendar, negotiations, messages and scenes; messages 0x2D, 0x31, 0x6B, 0x58; scenes 33 and 149 to 153 | A, B, C | only careers in which a post changes |
| **F. National team** | the user's squad (0x03), fixtures, tournaments, both posts at once, resigning | E | the same |
| **G. Saving and long runs (L5)** | pending offers, both posts and the manager's history in the save; new scripted long runs: one with a club change in mid-season and one at the season's boundary, one with both posts, one with a dismissal | E, F | adds reference runs |

## 3. Combined implementation and verification

- **Integration 1: B, C and D.** Everything that moves the course of the existing careers goes in together: one reference change, one save version, one full chain before and one after the merge. First difference per commit with a proved cause, as in S1d.
- **Integration 2: E, F and G.** Existing references must stay equal; the new scripted runs become additional references. One full chain before, one after.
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
2. **One unattended session on the test machine**, all cases in one script: accept a club offer in mid-season; accept, hold and give up a national team over one international break; refuse an offer and let one pass; if a safe way to cause it is found in A, a dismissal. The separate copy of the game (`docs/me/vm-lab.md`) already starts, recognises menus and sends keys without a person; the input tool has a watch for the date. **Not known yet:** whether a career save can be loaded in that copy, and the career menus are not in its list of screens. Both are tested first, before a script is written.
3. **A session with the user at the machine** only if 2 fails, with everything prepared: the same script, one sitting.

Rows 16 to 18 of `docs/vm-capture-queue.md` are merged into this one session. The machine is shared with the match-engine work; the time is agreed with that session.
If no session can be held, E and F can still be complete under the rule of S1c and S1d (original code and port agree in the emulator with the memory accounted for); the closing report then says that no capture shows a change of post.

## 6. The user's part

| When | What | Kind |
|---|---|---|
| Now | approve this plan | one answer |
| After A | what an automatic career does with offers and with a dismissal (proposal: it lets offers pass; a dismissal ends the run with a report, unless the script says otherwise). As with the scenes this is our rule for automatic runs, not the game's | one answer |
| Integration 1 | new references and merge | one answer |
| Integration 2 | merge, additional references, closing if the criteria hold | one answer |
| Session on the test machine | none if the unattended way works, otherwise one sitting | zero or one |

How long a sitting would take is not estimated: no comparable script exists yet.

## 7. Working time

My own working time for the whole stage: about 15 to 20 hours, without waiting for answers or for the shared machines. Basis: S1c took 17 hours from its approval to the green chain, S1d about 22 hours including the waiting for two approvals. The estimate is renewed after package A. The least certain part is E: the number of parts a change of post touches is only known after the reading.

## 8. Not part of S1e

The screens for offers and squads (UI), playing national matches (match engine), career creation and files on disk (S2), a player's career (Become a Legend). Rare cases without effect on a career do not hold the stage.

## 9. Risks

- **Automatic careers fail their aims.** With the first answer the club missed its aim in five of five seasons (FINDINGS "S1d closing work"). If the original dismisses for that, long runs would end early; hence the question after A.
- **Every part of the career knows the user's club.** The audit of all readers in A comes before any code, so that E is one operation and not patches in many places.
- **Protected code:** functions that are not on the list of readable ones stay closed, and what depends on them is reported.
