# S1c plan: compatibility and clean-up (2026-12-23)

Prepared after the user's decision of 2026-12-23 (T7 approved; "one consolidated execution plan"). Status: **closed on 2026-12-24.** The user approved the plan on 2026-12-23 and accepted the kept items (section 7) on 2026-12-24. All five packages are merged into master; references ag3, fd4, ia2ag3. Section 6 holds the two decisions and the working rules.
**Scope rule:** the list in section 2 is finite. A new discovery joins only if it breaks an item of that list; everything else goes to the milestone of its subject.

Gameplay goal: careers stay right over many seasons. National finals are played to the end, clubs rise and fall in the ranking, the rare transfer commands of the user work, and a large community database runs without broken competitions.

## 1. What the review found (offline, 2026-12-23)

- **European finals, knockout rounds: provable without the test machine.** Of 490 captures read, probe 42 holds one for every day from 27 June to 30 July 2021. The 16-team list of the knockout is empty on 10 July and filled on 11 July.
  So the rule can be checked for teams, places and dates against the game. The Asian and American knockouts (regs 43, 45) are empty in every career capture and stay static.
- **Club ranking: four rebuilds are captured day by day.** The table changes from 25 to 26 June 2021 (probe 40), 25 to 26 June 2022 (probe 47), 28 to 29 December 2021 (probe 45) and 29 to 30 December 2023 (probe 114).
  Each has a capture of the day before and the day after, so the port's result can be compared club by club.
- **The overdue loan (S145-3) occurs only with the old transfer model.** All 62 checkpoints of the new references with the search on count 0. It no longer reaches a career; the remaining step is to name the player and the cause in the old model, or to close it with this reason.
- **Football Life 2027: about three causes, not 18 (guess, from the run's log).** (1) The Champions League and Europa League lists end with 23 of 24 and 38 of 40 clubs from the second season on, so their groups and the European super cup are not created (12 failures and the 5 wrong lists).
  (2) Fixtures without a date (374 to 378 per season) and cups left unplayed (5 failures). (3) No World Cup in the season ending in 2023 (1 failure).
- **132 `shortcut:` comments** (118 in `src/game`, 5 in `src/engine`, 9 in `src/platform`). Many only state an assumption about a value ("set in every dump", "never seen"). One program can test all of these on every held capture at once.

Tools: `private-reference/s1c/scan_regs.py`, `scan_rank.py`.

## 2. Work packages

| Package | Items | Evidence used | Changes references? |
|---|---|---|---|
| **A. Assumption scan** (first; no game code) | All `shortcut:` comments and the old rows U23, C12, C17, C18, C19, T4, T5, T15, D10, K9-R1 to R5, R8, R9 in one table with a verdict: replace, keep with reason, or other milestone. One scan over the held captures for every assumption that names a field. S145-3 closed or explained | 490 captures; the code | no |
| **B. Calendar and competitions** | RANK-1 ranking rebuild; S145-2 knockouts of regs 42, 43, 45; refill of reg 131 on 1 January; reg 9's group lists until February; what the scan of A finds wrong in competitions | probes 40, 42, 45, 47, 77, 114 (exact comparison); emulation of the fill for regs 43 and 45 | **yes, once, all together** |
| **C. User commands** | S1b-C1: exchange players in counters, second negotiation with the same seller at a buy-out, re-offer of a loan with a buy-out, counter or refusal by a sold player; T7-L2: the deadline day's clock; T15 | static reading, emulation of the original answer functions on the captures of probes 99 to 112; probe 51's log for the clock | only the scripted-user references |
| **D. Rules never seen in a capture** | S1b-C3: about 95 owner objective classes, training kinds, rare scouting grades and refusals, days out (rows 20, 21), the wake date's three misses; S1b-C2: rows 14, 15 and August-start leagues outside the captured region | one emulation harness: the original function and the port on held captures with edited inputs, compared field by field | not expected |
| **E. Football Life 2027** | FL27-1, the three causes above | offline five-season runs of that database; the rules of the pinned executable | no for the standard database |

Order: A, then B, then C, D and E. C, D and E do not depend on each other. A comes first because its table decides what else belongs to B, and B is the only package that changes every reference.

How tasks are combined:
- **B is one reference change instead of four.** Each item keeps its own commit and its own first-divergence record (ranking: June; knockouts: July; reg 131: January), then all are approved together.
- **D uses one harness** (session 145's method for player values: 69,156 of 69,156) for objectives, training, scouting and rare competition cases instead of one probe each.
- **C and D share the captured states**; the emulator setup is written once.

## 3. Verification

| Step | When | Content |
|---|---|---|
| Focused tests and capture comparisons | every commit | the tests of the touched area; the exact comparison of the item |
| Combined run 1 | end of B | full chain, new references for approval, merge, chain after the merge |
| Combined run 2 | end of C, D and E | full chain, merge, chain after the merge |

So two integrations with four full chains for the whole milestone; one integration per item would need about ten. The chain of 2026-12-23 took 27 minutes. A test that fails is examined with a focused run; the chain is not repeated for each attempt.

## 4. Test machine

No session is planned. Two rare cases stay open to a capture if one ever occurs by itself (rows 14 and 15 of `docs/vm-capture-queue.md`), and a match-engine session could take them along. If an item turns out to need the game, it is reported first and grouped into one session.

## 5. S1c is complete when

1. Every item of section 2 is done, or kept with a stated reason that the user accepted.
2. The table of package A covers every `shortcut:` comment, and each comment that stays names its reason.
3. The ranking and the European knockouts equal the captures; every difference is named.
4. Five seasons of Football Life 2027 end without a failed competition, or each remaining failure is shown to be the database's own.
5. Both combined runs are green, and new references are approved by the user.

Not part of S1c: wages of award winners (S1d / S1e), news and messages (S1d), club and national jobs (S1e), save files and career creation in the program (S2), rules that need match results (ME).

## 6. Decisions and working rules (user, 2026-12-23)

1. **References after package B: search on only.** New references are recorded only for the runs with the transfer search on (the career default). All search-off references and their verification records stay as history.
   - The old transfer model keeps its unit tests and one short smoke test. The existing test `audit_idle_one_season` is that smoke test (it runs the old model for one season); nothing new is needed.
   - The scouting-off long runs end too, because they use the old model. The default comparison of `gates.sh` and the test `audit_five_seasons` move to the search on.
2. **Rules no capture shows: closed by emulator agreement**, when the original function and the port agree on meaningful inputs and branches and the memory the function reads is accounted for. For each rule, report which branches were covered.
   Agreement shows that the port equals the original for those inputs; it does not show that the game reaches that case.
3. **Evidence type is stated next to the confidence:** runtime-confirmed, emulator-confirmed, static-derived or provisional. It adds to `confirmed / probable / guess` and does not replace it.
4. **Overdue loan (S145-3):** a short look at the cause in the code. Close it as "old model only" if the code supports that; otherwise as "not seen with the search on" (0 at 62 checkpoints is absence, not proof). No long investigation of the old model.
5. **Football Life 2027:** find the actual causes; no workaround for that database without evidence.
6. **Work at the same time** means long runs in the background while the next package goes on, within the limit of two heavy jobs. No parallel agents.
7. **Reuse first:** held captures, the emulator setup and the external reference catalogue. The test machine stays with the match-engine session unless a concrete S1c blocker needs it.
8. **Approval stops:** one question for each combined run, covering the new references and the merge together, then the formal acceptance of S1c. In between only for a material blocker. Discoveries of later milestones do not join S1c.
9. Dashboard, handoff, roadmap, verification log and Hindsight are kept current.

## 7. State against the criteria of section 5 (2026-12-24)

| Criterion | State |
|---|---|
| 1. Every item done, or kept with a reason the user accepted | Done: the user accepted the kept items below on 2026-12-24 |
| 2. The table covers every `shortcut:` comment, each kept one with its reason | Done: `docs/s1c-assumptions.tsv`, no row without a verdict |
| 3. Ranking and European knockouts equal the captures | Done in package B (FINDINGS "Session 146") |
| 4. Football Life 2027: five seasons, or each failure shown to be the database's own | Done: every remaining failure is a competition format for which the original program has no dates or draw; reported, not built (obligation FL27-1) |
| 5. Both combined runs green, new references approved | Done: first run s146b (ag2, fd3, ia2ag2); second run s147b (ag3, fd4, ia2ag3, approved 2026-12-24); chain s147m on master after the merge identical to them |

Kept items, accepted as limits on 2026-12-24. Each stops with a report and changes nothing; none has a capture:

1. The manager sells and asks the buying club for a player in exchange. The game's menu offers it. By the reading, the order of two answers decides whether the fee is booked before the deal runs, so a capture must show it (queue row 34 b).
2. The manager buys a player who is on loan at the own club and offers a player in exchange.
3. The manager offers an exchange player whose contract state is 2 to 4.
4. The 90 rows with the verdict "keep" in `docs/s1c-assumptions.tsv` (unreachable with the standard data, a policy, or no reference), each with its reason.
