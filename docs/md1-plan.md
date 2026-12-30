# MD1: a match day through the interface and back (approved)

**Closed on 28 December 2026 with the user's approval**; what that covers and what stays open: section "Closing" at the end. References: ag10, fd11, ia2ag10 and **mp5**. "How it is today" below describes the state before MD1.

**Approved by the user on 27 December 2026, with the additions marked "approval".** The stage begins only after S2 is formally closed, which includes the user's play test of package B (guide 18.2a, 18.15). Career side only; the match-engine session estimates its share when its slice B closes. Interface: `docs/ml-me-interface.md`.

## What you can do afterwards

In a career played by typed commands you reach a match day, see both teams as the match receives them, start the match, and find its result in the table, news, fitness, statistics and finances. The match in the middle is still a stand-in and says so.

## How it is today

- The day step (`run_day`, `src/game/ml/ml_day.cpp`) plays every match of the day itself. Your match is simulated like one between two computer clubs, with the career's own random numbers. That is placeholder PH-1.
- The step has a second path, for a match that was really played: it takes the recorded result and applies fitness, appearances and morale. The replay tests use it with matches from recordings of the original. No program uses it.
- `match_setup` and `store_report` (`ml/match_exchange.h`) exist and are tested. Nothing hands a setup to anybody yet.

## What is built

| Part | Content |
|---|---|
| 1. One place where the match is asked for | The day step receives a function "play this match": setup in, report out. It is called where your match is decided today. Without it everything stays as it is, so long unattended careers and their references do not change |
| 2. The stand-in, apart from the career | The reconstructed simulation behind that function, with random numbers of its own from the setup's seed. It gives the score, the scorers and the players' entries. It gives no minutes of goals, because the simulation knows none; the program says "minute unknown" |
| 3. One path after the match | Whatever comes back goes the way of a played match, in the original's order: record, table, prize money, fitness, appearances, morale, growth, statistics, news. The two paths of today become one where the original has one |
| 4. The match day in the program | `match` shows both teams, competition, ground and kick-off. `next` plays the match first and shows the report |
| 5. Repeatable | The log keeps the seed and the whole report, with the version of its format. A logged career can then be repeated after the match engine has changed. This protects against changes of the match engine only: when a rule of the career changes, an old log repeats exactly only in the build it was made with |
| 6. A window on the match engine | The match engine's plain test view opens with the teams of the setup and shows what it can do by then. It does not decide the result. Share of the match-engine session |

**Part 3 in detail.** What the original does after a match you played, from our readings (`ML_UserMatch_PostFlow` and what it calls; read, not all compared):

| Step | In the port |
|---|---|
| each player's entry in the match record: minutes, goals, assists, rating | yes (`store_report`) |
| morale of both squads, one draw per player | with package E; the order of the draws is open (register S1-A8) |
| appearances; loss of stamina by minutes, your club only | yes, with 90 minutes for every starter; the report brings the real minutes |
| injuries, drawn after the match, your club only | **missing**: the draws are located, the rule behind them is to be read |
| the opponent's players rested again; the Old Boys leave | yes; the second with package E |
| training counters and progress of those who played, more after a win, more for the best rating | **missing** (register S1b-M1), read in part |
| objectives, series of wins and defeats | yes |
| gate receipts and bonuses of cup matches | yes: spectators are counted before the match, the money is booked after it |
| the followers' total | **missing**: grows by scenes only (register S1D-8) |
| statistics of the season per player | not needed: nothing in a career reads that table |

A stand-in's match counts as a played one, so the two missing steps belong to MD1. Cards and what the match itself does to a player wait for slice E.

## Checks on a report before it is applied (approval)

`store_report` refuses a report already today, before it writes anything, when the match was broken off, a player is unknown, a side has more than 17 players or the list of goals does not add up to the score. Added in MD1:

- **Identity:** setup and report carry the match they belong to; a report for another match is refused.
- **Version:** the report carries the version of its format; an unknown version is refused.
- **Sides:** every player belongs to the side that names him, and nobody stands in it twice. The eleven the user chose reaches the match unchanged.
- **Score:** the goals of a side's players fit its score; only own goals may explain a difference. Extra time and penalties appear only where the competition's rules have them, and a tie that needs a winner has one.
- **Once only:** a match that has its result takes no second report.
- **All or nothing:** every check comes before the first change of the career. After a refused, failed or interrupted match the career stands where it stood before the match.

Each of these gets a test with a wrong report, which also shows that the career is unchanged.

## Accepted when

1. **Automated correctness:** the same career with the same seed and commands gives the same result, also after save and load on a match day (the random numbers kept along; an ordinary save holds none, as in the original, so a reloaded match may end differently); every reference is unchanged. The references are those after the gate receipts: ag10, fd11, ia2ag10, mp4. Result: all unchanged by MD1; two of mp4 were then replaced (mp5) because of a fault found on the way, a national team without a line-up.
2. **Fidelity:** recorded matches of the original (probes 43 to 45 and 47: 29 matches of the manager with a recording before and after; this plan first said 56, which was a wrong count) go in as reports, and the day after equals the recording as well as it does today or better. Every difference that stays is named.
3. **Integration:** one career runs through a league match, a cup tie with extra time and penalties, a match of a national team and a final, each through the interface, with no data made up in between.
4. **Play:** you do the task list (about 20 minutes, `docs/playtests.md`) and give your verdict.

## Not in it

Tactics and set-piece takers (S1E-4), cards and injuries from the match, weather, officials, match length and level: the career does not hold them, or the place in the original is not read. They stay marked as missing. PH-1 stays in the register; it changes from "your match is simulated inside the career" to "a stand-in plays your match", until slice E.

## The match engine's share (part 6; remarks of its session, 27 December 2026)

- Read the hand-over, take the players' abilities from it, start the test view from it, give a report back in the agreed form. Its own estimate: 3 to 5 working hours, after its slice B is accepted.
- **What it needs per player is in the setup already:** all abilities, height, stronger foot, use and accuracy of the weak foot, skills, playing style, position; the name by the player's number. Shirt numbers: the career holds them since 31 December 2026 (`Player::shirt`, stage UI-4); the hand-over does not pass them on yet, the view shows names or places.
- Form and fitness change a player's abilities during a match; that rule is not ported there. The view says so and uses the plain abilities.
- Whatever the view returns is a placeholder, never a result of the career, and gets its row in the register, section 10.

## Order and time

- **Before it:** S2 closed. The three rules of package E are merged; one of them is the morale after a match (part 3).
- **My time:** about 3 working hours and one full pass of half an hour. Measure: S2's packages were planned with 24 to 37 hours together and have taken about 12, computing included. Part 3 is the uncertain one: if the original does more after a played match than the port knows, I report it before I go on.

## Choosing the eleven by hand (approval)

Included, with a condition: at most one hour, and only if the original's rule for exchanging two places is readable at once. If not, the work stops there, the choice stays out (S2-B-3), and the user is asked.

**Result:** the rule is not readable at once. It sits in the original's match plan screen, and no ordinary function that exchanges two places of a team was found. The choice stays out until that screen is investigated in the UI stage (UI-L1, user, 27 December 2026).

## Three things that are kept apart

| | What it is | What it decides |
|---|---|---|
| the simulation of matches between computer clubs | reconstructed and verified | those matches |
| the stand-in for the user's match | the same simulation behind the match interface; its use there is ours (placeholder PH-1) | the user's result, until slice E of the match engine |
| the window on the match engine | what the match engine can do by then, a demonstration | nothing |

The program says each time which of them the user sees.

## Closing (28 December 2026)

**What the closing means (user):** acceptance of the interface between career and match and of its present integration. It is **not** acceptance of a complete or faithful simulation of a match.

| Criterion | Result |
|---|---|
| 1 Automated correctness | full pass s155a on 15203987, the merged content: 224 of 224 tests, 0 skipped; all ten careers equal to ag10, fd11, ia2ag10 and mp5, also saved and reloaded |
| 2 Fidelity | 29 recorded matches of the original go in as reports; the next day agrees as well as before or better (`FINDINGS.md`, "MD1: what a played match does to a career") |
| 3 Integration | league match, cup tie with extra time and penalties, national team and a final, each through the interface |
| 4 Play | seven tasks passed on 27 December; the test view accepted on 28 December after a repair (`docs/playtests.md`) |

**Stays open and tracked** (`docs/s1b-obligations.md`):

- **PH-1:** a stand-in decides the manager's match. The match engine must replace it (slice E).
- **S1b-M2, S1b-M3:** in simulated careers players miss the training progress of a match, and an injured player can start. Known fidelity defects, not accepted approximations; the next migration of the reference careers must repair both.
- **RV-7:** which rules of MD1 the recordings confirm and which are known from the code only.
- **ME-P1:** whether the single players feel like themselves is not assessed. It needs animations and the play around them.

**Inputs of the full pass** (`src/tools/same_inputs.py`; equal before and after the pass and in the merged content). One digest over the list of every file with its own hash for each group (the first two SHA-256, the others the tool's own); the lists are kept privately as `s155a.before.json` and `s155a.after.json`:

| Group | Files | Digest |
|---|---|---|
| program and tests, with the two digests below | 1,594 | `8db3948e6249f2db9929010cb3fbb02d7eb49fadded6db32a57362bc92a3c610` |
| name records | 247 | `8ca520b1e980ef1720bc0599069cf87085cc8cf165583373245a6025af1323cd` |
| captures | 8,653 | `af72df29074108d1540115824ec77c0176df8eca9a52dac34da33030784cb72a` |
| files of the installed game | 54 | `3cdd80e30268f13303aca68fbb951c1f9d517b0f2f53c4532a4257770330f0fa` |

**Merge:** commit `4cebcd50c005bbea7bf09fbc1e251f7444a5905b` on master (28 December 2026). After it: `same_inputs.py compare` against the green pass: program and names identical, all four digests as above, so the full pass was not repeated. Light checks on the merged commit: build, 78 of 78 unit and naming tests, names, dashboard and handoff green. The status page was published from this commit.
