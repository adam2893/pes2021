# S1d closing report (2026-12-25, session 147)

**Status: closed on 2026-12-25. The project owner approved the closing on that day, on the condition that every criterion after the merge holds; section 2 shows that it does. One point was found at the closing and handed over, not met: S1D-12 (section 6).** Evidence stays in FINDINGS (entries "S1d ..." of 24 and 25 December 2026) and the tables named here; this report collects it and claims nothing beyond.

## 1. What S1d delivers, in plain words

A career now tells its story. The manager's inbox fills on the right day with the original's messages: transfers and contracts, injuries, objectives, cup finals, awards, the team of the month, the players of the year. The original removes them again by its own rules, and so does the port.
The story scenes of a career happen for the original's reasons: the first press conference, the owner's meetings, derbies, the title race, the locker room before big matches. They change the career: the season's objective, the club's followers, a player's morale and the points a result brings.
A played career stops at a scene until the manager answers, like the original. The texts of all of it are found in the user's own installed game. The screens that show them come with the UI milestone.

Season awards also feed older rules: the wages of star players are now those of the game, and players develop with the goals and assists of simulated matches.

**Not claimed.** No person has played a career with these messages and scenes against the original side by side. The course of a whole career stays a behavioural reconstruction with the limits of the S1b report.

## 2. Criteria

| Criterion (`docs/s1d-plan.md` section 4) | Result |
|---|---|
| B, C: messages and their lifetime | met: 57 kinds of message (section 3) |
| D: the rules behind the remaining messages | met, except the emergency signing (S1D-6), one message that needs a menu (S1D-7) and the coach of the year (S1D-9) |
| E, F required: frame, every scene that changes the career, scene 71 | met for the scenes of the career state; six need the match engine and the dismissal belongs to S1e |
| F wanted: the other scenes | 104 of 122; 18 in the presentation backlog (S1D-11) |
| G: texts | met: every message with a mail and every ported scene, in the four languages checked; 55 captured mails equal |
| All: tests, save and reload, two equal runs, references kept | met: chain s147s on master, 185 of 185 tests, none skipped; saved and resumed equal; every run equal to the new references; no test expectation loosened |
| Before the closing (user, 2026-12-25): the star players' wage | confirmed: 17,719 of 17,719 renewed wages of four captures equal the game's |
| Before the closing: answers of automatic careers | a separate policy, tested and documented (`docs/s1d-plan.md` section 5) |

## 3. Messages: 88 kinds

| | Kinds |
|---|---|
| Implemented | 57 |
| Later, S1e | 9: 0x03, 0x2D, 0x30, 0x31, 0x3B, 0x3C, 0x58, 0x6B and the emergency signing 0x1E |
| Later, match engine | 4: 0x05, 0x06, 0x32, 0x35 |
| Later, UI | 2: 0x3A, 0x62 |
| Become a Legend only | 16 |

Evidence of the 57: 47 seen in captures (most with the rule read as well), 5 compared with the original code in the emulator only, 5 read and unit-tested only. Per message: `docs/s1d-messages.tsv`.

## 4. Story scenes: all 205

| Status | Scenes | Of these change the career | Milestone of what is missing |
|---|---|---|---|
| Implemented | 104 | 54 | the dismissal that scene 33 leads to: S1e |
| Deferred | 6 | 6 | match engine |
| Deferred | 5 | 3 | S1e (dismissal) |
| Deferred, presentation backlog | 18 | 0 | UI milestone, S1D-11 |
| Unsupported: Become a Legend only | 5 | 0 | none |
| Never shown by the original | 67 | 0 | none |

Evidence of the 104: the condition of 103 agrees with the original code in the emulator, on states where it holds and where it does not; four of them (2, 4, 9, 11) are also seen in captures with their effects; scene 71 is read and unit-tested only. The effects of the other scenes are read from the effect table and the code, not observed. Per scene: `docs/s1d-scenes.tsv`; summary: `docs/s1d-inventory.md`.

## 5. Evidence by kind

- **Runtime-confirmed (captures of the original game):** the first stop of two careers with its scenes, messages, answers and effects; the time of an effect (after the scene is closed); 47 kinds of message; award tables, title race won; star players' wages; 55 mails; the first July of a career that starts in August.
- **Emulator-confirmed (the original's own functions on captured or prepared states):** the other scenes' conditions, players of the year, skill training, bonus clauses, play-off ties, title race lost, both sizes of the wage term of a player of the year (one such wage is also in the captures of July 2022).
- **Static only:** effects of the other scenes, scene 71, five kinds of message, how a scene opens the next series (PS4 build and captures, probable), the places of mail and scene texts.

## 6. Limits that stay

- Automatic careers answer every scene with the first answer. This always asks for the highest aim, which the club then missed in five of five seasons; another answer leads to another wage budget and, with the third answer, to another course from the second summer on (FINDINGS "S1d closing work").
- The follower total grows by the scenes only; the report of a stop that adds most of it in the game is a news screen (S1D-8).
- Mails and texts are functions without a caller until the UI exists (S1D-10).
- Save version 36; older saves are refused (HOST-2 for reading old ones). A career cannot be saved while a scene waits.
- **Handed over, not met (S1D-12):** three small rests the S1b report had given to S1d: the place of the computer clubs' offers within the day is provisional, eleven checks of the daily player events and the lists that need the ratings of the user's matches keep default answers, and a buy-out reaches only the listener that posts its message. The approved S1d plan did not hold them as criteria, and they were noticed at the closing. They go to S1e, which works on the same components.
- Open points by milestone: `docs/s1b-obligations.md`, rows S1D-1 and S1D-6 to S1D-12.

## 7. References and verification

- References since 2026-12-25: ag5 (main and idle audit), fd6 (career defaults), ia2ag5 (scripted users), from chain s147r on 09bfa94. All earlier references stay. First difference per commit with its proved cause: FINDINGS "S1d packages D to G".
- Chain s147s on master 2e3f97a after the merge: 185 of 185 tests, inputs unchanged, main, idle, career defaults, resume and scripted runs identical to the references, no missing competition in any of the seven runs (`docs/verification-log.tsv`).
- Integration 1 (24 December): chains s147p and s147q, references ag4, fd5, ia2ag4.
- Not repeated after the merge: the emulator comparisons of package D to F (their code is unchanged since they were run) except the award and star wage check, which was run again on the final code, and the players of the year, run again on two of eight states.
