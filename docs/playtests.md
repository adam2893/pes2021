# Tests by a person

Every major milestone is tried by the user where practical (guide 18.15). One entry per test: written before it with tasks and placeholders, completed after it with the verdict. Newest first.

**Four verdicts, kept apart:** automated correctness, fidelity to the original, integration, play. A finding is first repeated, then compared with the original. What equals the original stays; what does not is a fault, and gets a regression test where practical.

| Finding class | Meaning |
|---|---|
| fault | differs from the original, or breaks; repaired, with a test where practical |
| as in the original | unexpected but the same in PES 2021; stays |
| handling | our program, not the game (a command, a text, a view) |
| placeholder | known stand-in, register section 10 |

## Match engine V1: one player with a ball (open)

- **Milestone:** first step after slice B of the match engine (`docs/me/roadmap.md`). About 20 minutes. It does not hold up other work.
- **Build:** start with `sh ~/Documents/pes2021/private-reference/playtest/me-v1/play.sh`. It stays as it is while the project goes on. A controller may be connected before or during the test; the keyboard works too.
- **What it is:** a pitch from above, plain shapes, one player, one ball. Everything that moves is computed by our own engine from the data of your installed game: movements, touches of the ball, kicks, flight of the ball. No recording is played.

| | Controller | Keyboard |
|---|---|---|
| move | left stick | W A S D |
| sprint / slow, steady | RB / RT | left Shift / Space |
| short pass, through pass, long pass, shot | A, Y, B, X | K, I, L, J (hold: more power) |
| manual pass or shot, modifier | LT, LB | E, Q |
| press of the right stick | right stick in | C |
| skill moves | right stick | arrow keys |
| ball back to the start, near or whole view | Start, Back | Backspace, Tab |
| pause, end | | P, Esc |

- **Task:**
  1. Without the ball: walk, run, sprint, stop, turn sharply in both directions. (3 minutes)
  2. Run to the ball, take it along, dribble slowly and at a sprint, turn with it, let go of the stick. (4 minutes)
  3. Short pass, through pass, long pass, shot, each with little and with full power, while standing and while running; shoot at the goal from 20 and from 11 metres. (5 minutes)
  4. Run after your own pass and take the ball while it still rolls or bounces. (3 minutes)
  5. Skill moves: they start from the right stick, as in your own game (command setting "simple"). Hold it ahead of the player, to their left, to their right or behind them, and push the left stick within a quarter of a second. Hold RT, push the right stick shortly to one side and let it go: a feint without touching the ball. Tap RB twice while moving. Press the right stick in twice while the left one is pushed: the ball goes up over the opponent. Try each while standing, dribbling and sprinting. (4 minutes)
  6. Anything that looks wrong: remember roughly when it was. Everything pressed is written to `recordings/` beside the program and can be played again exactly.
- **Look at:** does the player do what you press, and when; do speed, turning and first touch feel like PES 2021; do passes and shots have the right pace and height.
- **Placeholder in it:** the view (plain shapes, no animation of the body); no opponent, goalkeeper, team mates or referee; a ball that leaves the pitch rolls on until you call it back. Passes go in the direction of the stick, because nobody is there to receive them.
- **Known limits:** `docs/me/slice-b.md`, "Not ported" under B6 to B8.
- **Verdict:** open.

## MD1, part 6: the match engine's window beside the career (prepared 27 December 2026, not played yet)

- **Purpose:** you see your own next match in the match engine's window and steer your own players in it, with the abilities they have in the career.
- **Build:** `private-reference/playtest/md1-view`, started with `sh play.sh`; the same saved match days as MD1. About 15 minutes.

| # | Task | Look at |
|---|---|---|
| 1 | `load 11`, `match`, then `view` | the same two elevens in both; every player stands where his position belongs |
| 2 | Steer your forward: run, sprint, dribble, turn, shoot, pass | as in the V1 test: does he do what you press |
| 3 | `N` through the whole eleven, sprint and dribble with a quick winger, a centre back and the goalkeeper | the difference between them is there, and fits what you know of them from PES 2021 |
| 4 | Close the window with Esc, then `next` | the career goes on as if there had been no window; the result comes from the stand-in, and the program says so |

- **Placeholders in it:** PH-2 to PH-5 (plain picture; the others only stand there; what a player looks at; places by position).
- **Verdict:** open.

## MD1: a match day from both teams to the day after (prepared 27 December 2026, not played yet)

- **Purpose:** criterion 4 of `docs/md1-plan.md`. You go through match days and judge what the program shows before, at and after a match. The match itself is decided by a stand-in, so its result is not under test.
- **Build:** `private-reference/playtest/md1`, started with `sh play.sh`. Three saved match days are in it. Commands: `docs/career-program.md`.
- **Time:** about 20 minutes. Write down anything that looks wrong, also when you are not sure.

| # | Task | Look at |
|---|---|---|
| 1 | `chance 38` as the first command, `load 11`, `match`, `next` (a cup tie) | both elevens make sense; competition, ground and kick-off; what happens when it is level at the end. After it: the score with what came after 90 minutes, scorers, ratings |
| 2 | `squad`, `table`, `finances`, `news` | your starters lost stamina, the others did not; the news fit the result. The tie brings no gate: neutral ground, as in the original |
| 3 | `load 11 sure=yes`, `next` | the career stands before the match again and plays it anew. **The result may be another one, as in the original:** a save holds no random numbers |
| 4 | `load 12 sure=yes`, `match`, `next` (a cup final) | the final is called one, on its own ground; prize money in `finances`; the news after it |
| 5 | `load 13 sure=yes`, `match`, `next` (your national team) | the eleven of the national team, one goalkeeper, sensible positions; the result does not enter the league table |
| 6 | `exit sure=yes`, start again, repeat task 1 | the same match as the first time: `chance` fixes the random numbers of a session |
| 7 | `new` with a club you like, then play five match days with `next` | the program tells you on a match day that there is a match; `match` always shows your next one; results, table, morale and stamina fit together. Save on one match day, go on, load it: career as before the match |

- **Placeholders in it:** PH-1, a stand-in plays your matches. It knows no minutes of goals, no injuries, cards or substitutions, and starters play 90 minutes. The program says so. Tactics (S1E-4), shirt numbers (S2-B-3) and choosing the eleven by hand (UI-L1) are not there. Followers change by scenes only (S1D-8).
- **Verdict:** open.

## S2 package B: check of the corrected program (27 December 2026)

- **Purpose:** closes package B; only what was repaired. Commands: `docs/career-program.md`.
- **Build:** commit `fde4a2a1`, with the gate receipts. Its saves, log and program are kept with checksums (`private-reference/s2b/playtest-check-20261227`); typed in again, the log gives the same career at every command.
- **Played by the project owner:** a new career from 1 January to 25 March 2020.

| Check | Result |
|---|---|
| A second loan offer for a player under negotiation | refused with its reason |
| An offer to a player without a club | answered on the day announced |
| One of two talks ended | the other kept its number; ended and settled talks left the list |
| A loan carried out | once: squad 23 to 24, fee 1,162,400 taken once; a further offer for him refused |
| `objectives`, and what `finances` says is not built | in plain words |
| Gate of the first home match | 894,600 |
| Salary budget on 1 February | 79,500 more. Recomputed: 67,100 are the share of the gate (7.5 % after a defeat), 12,400 the daily income from the squad's fans in January |
| Save and leave | worked |
| Mail older than the last 20 | not reached by 25 March; now an automated test (`career_program`): 39 mails in half a season, the 19 older ones open in the right order, a number beyond the last is refused |

Looked into afterwards:

| # | Finding | Class | What became of it |
|---|---|---|---|
| 1 | Scene 43 showed three answers, but a later `answer 1` was refused: "no scene waits for an answer" | handling; the state was right | the first `answer 1` had been taken: the manager's reply was shown, and the next scene of the day followed, a team talk (scene 154) that asks nothing. After `objectives` a second `answer 1` found nothing to answer. The refusal now says that a scene without answers to choose from needs none |
| 2 | `offersnext`, refused as an unknown command (also in the first test) | handling of any command line | the arrow key brings `offers` back, and `next` typed after it is added to it. Pasted and quickly typed line ends all arrive (tried) |

- **Placeholders met:** PH-1, your matches are simulated; followers change by scenes only (S1D-8).
- **Verdict (project owner, 27 December 2026):** satisfied, on condition that finding 1 is explained and older mail verified. Both are done, so **package B is accepted**. No further long test of the career by hand unless a new fault of weight calls for one.

## S2 package B: a career by typed commands (27 December 2026)

- **Milestone:** closes with this test (`docs/s1-assessment-2026-12-26.md` 6.2, B, criterion 3). Commands: `docs/career-program.md`.
- **Build:** tag `s2b-playtest`, kept unchanged with its saves and logs (`private-reference/playtest/s2b`, read-only copy with checksums in `private-reference/s2b/playtest-evidence-20261227`). Its logs repeat only with this build.
- **Played by the project owner:** a career from 1 January to 1 July 2020, the start of the mid-season transfer window: squad, search, a loan, talks and counter-offers, a sale, two renewals, scenes, training, scouts, saving, leaving and carrying on. All tasks were done; the sale and the accepted renewal were right, saving and loading too.
- **Placeholder in it:** PH-1, your matches are simulated.

| # | Finding | Class | What became of it |
|---|---|---|---|
| 1 | A player on loan could be signed twice through two talks: twice in the squad, two fees, two notices | **fault** | repaired: the original's menu rule stands before every offer; same for purchases, exchanges and offers with a later start; test `user_commands_unit` |
| 2 | A renewal was accepted on the last day of the window without the manager's word | as in the original (static) | the program says so on that day |
| 3 | Gate receipts stay at zero | **fault**: a part that was not built and was not in the register | built and measured apart from the repairs (register S2-P2): the receipts equal the captures; every career with a manager has more money for salaries. The bonus is rightly zero in the league |
| 4 | Followers stay the same for months | known gap, S1D-8 | the program says so in `finances` |
| 5 | A loan leaves the free salary budget as it was | as in the original: the owner's club pays on (static) | explained in the manual |
| 6 | Numbers of talks change when others end | handling | repaired: a number stays until its talks end |
| 7 | Closed talks show "?: over" | handling | repaired: they are gone from the list, and the end is told once, by its outcome |
| 8 | An objective reads "open DummyJudge" | handling | repaired: goals in our own words |
| 9 | A famous forward has no club at the start | as in the original: the game's own data give him only a national team | none |

Found by going through all logs and by repeating them:

| # | Finding | Class | What became of it |
|---|---|---|---|
| 10 | A player without a club never answers: nobody without a club could be signed | **fault** | repaired; signed, saved and loaded in a trial |
| 11 | Settled talks take the name of the next player who gets an offer; closing them would have removed his offer | **fault** (found while trying the repair of 1) | repaired; test `user_tracker_unit` |
| 12 | On 1 July both budgets rise a little more than the sale | as in the original: the month's income (captured) | explained in the manual |
| 13 | `finances` lists no competitions and no transfers after 1 July | as in the original (captured) | explained in the manual |
| 14 | Eight mails about the youth team on one day | as in the original: one for each player (static) | none |
| 15 | A second team ("B") bids for a player | as in the original: only a club and its own second team do not trade (static, probable) | none |
| 16 | Offers for a player stay open after his renewal, or after he announced his retirement | no rule against it in what we have read of the original (probable) | none |
| 17 | A scene calls one win and two defeats "not a bad start" | as in the original: points against what a club of this rank should have (its rule was run in the emulator) | none |
| 18 | The club stands last after 19 matches | chance: over 22 other seeds it takes as many points as clubs of the same strength | none |
| 19 | "exit" is not known; mail older than the last 20 cannot be found | handling | repaired |

- **Packages C, D and E:** the tested build is older than package E. None of the faults was repaired by these packages: master, with all three in it, still showed them before the repairs.
- **Verdicts:** automated correctness: three faults of the engine (1, 10, 11), repaired with tests. Fidelity: 2, 5, 9 and 12 to 17 stay; gate receipts (3) were missing and are built since. Integration: career, saves and program worked together over seven months. Play: complete without help from the code.
- **Acceptance: conditional** (project owner, 27 December 2026): package B is accepted when the blocking findings are resolved and the corrected program is verified. Met the same day by the check above.
