# S1e closing report (sessions 148 and 149)

**Status: closed on 2026-12-26.** The project owner approved the merge of integration 2, the references, save version 38 and the closing on the condition that the full chain on master equals the approved references; it does (section 6). Evidence stays in FINDINGS (entries "S1e ..." of 25 and 26 December 2026) and the tables named here; this report collects it and claims nothing beyond.

## 1. What S1e delivers, in plain words

The manager now has a career of his own. Clubs offer him a post twice a year and national teams in summer; he can ask a club himself, take an offer, let it pass, or take a choice back before the last day.
When he moves, he finds his new club as the original sets it up: its budgets and objectives, a new training plan, scouts without a task, its youth list, its own kind of season. What belonged to the old club ends there: open negotiations, its youth players, his choice of training. His history, his national team and the messages go with him.
He can manage a club and a national team at once. Both teams' matches are his, and the rules for his club ask for the club only. A national team that he does not renew ends on its day.
An owner who has lost patience dismisses him. His old club's matches are then simulated, and he needs a new post by the last day of the half season.
Around him the other clubs change coaches too, national teams choose their squads anew on the call-up days, and there is a coach of the year.

**Not claimed.** No person has played such a career side by side with the original. No dismissal has been seen in the running game. The screens for offers and squads come with the UI milestone, and the matches of a national team are simulated until the match engine is there.

## 2. Criteria

| Criterion (`docs/s1e-plan.md` section 4) | Result |
|---|---|
| A: every handler and every written field has a row with its evidence; the captured offers explained | met: about 35 parts of a change of post in `docs/s1e-inventory.md` section 7; all 11 captured offers agree with the rule |
| B: the captured coach changes come out; equal in the emulator with and without a move | met: the draws of probe 48 and nine captured rings; 22 of 22 clubs with a known table fit the rule |
| C: offers equal the original on captured states, positive counts | met: 1,832 offers and mails, 199 refusals; captured offers agree in club, day and terms |
| D: each rule equals the original in the emulator, positive counts | met: the daily player events draw for draw in 54 states (3,346 draws, all 17 types that can occur); emergency signing in 10 of 10 cases |
| E, F: the state after a change of post equals the original's own handlers, part by part | met: five changes of club, one dismissal, 96 cases of friendlies in the emulator; 104 steps of a captured career with both posts |
| G: five seasons to their end with a club change, with both posts and with a dismissal; saved and resumed equal, also with a pending offer and with both posts | met: four careers of five seasons (two policies, two seeds): ten changes of club and four national posts in each "every offer" run, two dismissals (scenes 151 and 153) with a new club afterwards; all four run again with a reload after every step (4,369 times) and equal to the end |
| All: full test suite, no weakened test, old references kept, unread behaviour reported | met: 197 of 197 tests, none skipped (chain s148d on 27aff5d); no test expectation was lowered; ag6, fd7, ia2ag6 and all older references stay; what is not in the port is in section 5 |

## 3. What a change of post does to every part of the career

The project owner asked for particular attention to eight parts. The full table is in `docs/s1e-inventory.md` section 7.

| Part | Change of club | National post | Evidence |
|---|---|---|---|
| Negotiations | every live round is closed; the new squad's contracts are followed | untouched | emulator, five changes |
| Scouting | reports and tasks reset; a target stays only with a live negotiation of the new club | untouched | emulator |
| Training | emptied, then new entries for the new squad and the new youth players | untouched | emulator; the kind of an entry only by the next captured morning |
| Finances | season value and budgets from the new club, no draws | untouched | emulator and captures |
| Objectives | reset; the new club's are written by the daily cycle | untouched | emulator and capture of 1 July 2022 |
| Messages | kept; one is added | one is added, none at a renewal | emulator and captures |
| Competitions | the calendar is filled again for the new league's kind of season; tables and results stay | twelve friendlies or fewer on 5 August; the nation's matches become his | emulator, captures |
| Flags of the user's club | old club to the computer, new club to the user; one accessor in the port for the club, one for the nation | the nation carries the flag as well | emulator, and 104 captured steps |

## 4. Evidence by kind

- **Runtime-confirmed (captures of the original game):** offers and their days; an offer taken on 30 June and on 31 December; one refused; national offers taken and left to pass; the end of a national post; ten call-up days with every squad; both posts over 104 steps; friendlies; coach changes; that the game cannot be saved during a scene.
- **Emulator-confirmed (the original's own functions on captured or prepared states):** the whole change of club including the youth list, its star player and the generator; the dismissal routine and the conditions of its five scenes; offers, refusals and the request to a club; friendlies for 16 nations and six years; coach of the year; the daily player events; the emergency signing; the line-up of every team on two dates with both posts (1,313 of 1,313).
- **Static only:** what follows a dismissal (his matches simulated, a club to be chosen by the last day), the order inside the day apart from the deals, the national squads in special years, the notice before the last rounds of his national team's cups.
- **Our policy, not the game's:** what an unattended career does about offers and a dismissal (`src/game/ml/manager_automation.h`). A played career has none and waits for the manager.

## 5. Limits that stay

The rows are in `docs/s1b-obligations.md`; nothing was dropped.

- **Popularity awards (S1E-8): the first item after S1e, in work since the closing.** Only the call-up day's part is in the port. In the game the awards at the end of a season and in early January raise the popularity of players, and with it the fans and the income of a season (Benfica on 1 July 2022: 161,985 fans in the game, 155,076 in the port). This is the only known limit that moves an ordinary career. It was found in S1e and does not belong to its criteria.
- **No dismissal at runtime (S1E-6).** The routine equals the original in the emulator; what follows it is read only. It stays a runtime verification obligation (user, 2026-12-26): no document may call it runtime-confirmed until it has been seen in the running game.
- **Words that only screens read (S1E-2, S1E-3)** and the tactics of a coach (S1E-4) are not held.
- **No command yet** for changes in the national squad (S1E-9) and for the line-up setting (S1E-10).
- **Careers loaded from a memory capture** do not know open offers and agreed coach moves, because the game keeps them elsewhere (S1E-5). The port's own saves hold them.
- **The mails of offers and of the dismissal** belong to the pass that sends mails (S1D-10, UI milestone).
- Accepted since integration 1: the date of a signing at a retirement of 30 June, and three groups of daily rules that run once per stop on dates passed without a stop (S1D-6, S1D-12).
- Save version 38; older saves are refused (HOST-2, S2). A career cannot be saved while a scene waits; the original does not offer it either.

### Faults of the port found and removed on the way

- Four values were copied at the start of a career and then read although training or age had changed the original: age, stamina, injury resistance and form value. One accessor or field is left for each, and the audit now fails if a copy differs.
- Two rules did not know the national post: the notice before the last rounds of a cup, and the choice of line-ups with his national players. They were found by listing every place of the original that asks for the national team.

## 6. References and verification

- **Chain s148d on 27aff5d (branch `s1e`):** 197 of 197 tests, resumed career equal, no missing competition in seven runs, inputs unchanged. No "unsupported" report in the main, idle and career runs.
- **The reference runs differ from ag6, fd7 and ia2ag6.** The plan had expected them to stay equal. Package E changes nothing in them. The differences come from the national squads of the call-up days, the international appearances in the wages (F) and from the faults named above (G). Each part was switched on alone; without all parts every step equals the commit before (FINDINGS "S1e packages E, F and G, full chain").
- **Size:** five-season means move by at most 14 % in the main and idle runs, without a direction. One shift is systematic and explained: wages. The manager's club pays 8 to 22 % more from the second season on, the mean wage of all players is 1 to 5 % higher. Without the appearances part it returns to the old values. The appearances equal the game in 104 captured steps.
- **References since 2026-12-26 (approved):** chain s148d as ag7 (main and idle), fd8 (career defaults) and ia2ag7 (scripted users); the four careers with changes of post as mp1. All older ones stay.
- **After the merge:** chain s149a on master 332e03d: 197 of 197 tests, none skipped; main, idle, career defaults, resumed and scripted careers identical to ag7, fd8 and ia2ag7; no missing competition; inputs unchanged. The four careers with changes of post, run again on the same build and once more with a reload after every step, identical to mp1.

## 7. Decisions of the project owner (2026-12-26)

1. Merge of `s1e` with save version 38: approved, done (332e03d). Conversion of older saves and save files on disk stay mandatory obligations of S2 (HOST-2).
2. The references of section 6: approved.
3. Closing with the limits of section 5, if the chain on master equals the references: approved, condition met.
4. Next: the popularity awards (S1E-8), then a consolidated assessment of the whole Master League work with a roadmap for S2. No substantial S2 work before the owner has reviewed that roadmap.
