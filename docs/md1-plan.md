# MD1: a match day through the interface and back (proposal, not approved)

27 December 2026, written during S2. The stage begins after S2 is closed and this plan is approved (guide 18.2a, 18.15). Career side only; the match-engine session estimates its share when its slice B closes. Interface: `docs/ml-me-interface.md`.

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
| 5. Repeatable | The log keeps the seed and the whole report. A logged career can then be repeated after the match engine has changed |
| 6. A window on the match engine | The match engine's plain test view opens with the teams of the setup and shows what it can do by then. It does not decide the result. Share of the match-engine session |

**Part 3 in detail.** What the original does after a match you played, from our readings (`ML_UserMatch_PostFlow` and what it calls; read, not all compared):

| Step | In the port |
|---|---|
| each player's entry in the match record: minutes, goals, assists, rating | yes (`store_report`) |
| morale of both squads, one draw per player | with package E, after your decision |
| appearances; loss of stamina by minutes, your club only | yes, with 90 minutes for every starter; the report brings the real minutes |
| injuries, drawn after the match, your club only | **missing**: the draws are located, the rule behind them is to be read |
| the opponent's players rested again; the Old Boys leave | yes; the second with package E |
| training counters and progress of those who played, more after a win, more for the best rating | **missing** (register S1b-M1), read in part |
| objectives, series of wins and defeats | yes |
| gate receipts; the followers' total | yes |
| statistics of the season per player | not needed: nothing in a career reads that table |

A stand-in's match counts as a played one, so the two missing steps belong to MD1. Cards and what the match itself does to a player wait for slice E.

## Accepted when

1. **Automated correctness:** the same career with the same seed and commands gives the same result, also after save and load on a match day; every reference is unchanged.
2. **Fidelity:** recorded matches of the original (probes 43 to 45 hold 56 matches of the manager) go in as reports, and the day after equals the recording as well as it does today or better. Every difference that stays is named.
3. **Integration:** one career runs through a league match, a cup tie with extra time and penalties, a match of a national team and a final, each through the interface, with no data made up in between.
4. **Play:** you do the task list (about 20 minutes, `docs/playtests.md`) and give your verdict.

## Not in it

Tactics and set-piece takers (S1E-4), cards and injuries from the match, weather, officials, match length and level: the career does not hold them, or the place in the original is not read. They stay marked as missing. PH-1 stays in the register; it changes from "your match is simulated inside the career" to "a stand-in plays your match", until slice E.

## The match engine's share (part 6; remarks of its session, 27 December 2026)

- Read the hand-over, take the players' abilities from it, start the test view from it, give a report back in the agreed form. Its own estimate: 3 to 5 working hours, after its slice B is accepted.
- **What it needs per player is in the setup already:** all abilities, height, stronger foot, use and accuracy of the weak foot, skills, playing style, position; the name by the player's number. **Missing: shirt numbers.** The career does not hold them (S2-B-3); the view shows names or places until it does.
- Form and fitness change a player's abilities during a match; that rule is not ported there. The view says so and uses the plain abilities.
- Whatever the view returns is a placeholder, never a result of the career, and gets its row in the register, section 10.

## Order and time

- **Before it:** S2 closed. The decision on the three rules of package E comes first, because one of them is the morale after a match (part 3).
- **My time:** about 3 working hours and one full pass of half an hour. Measure: S2's packages were planned with 24 to 37 hours together and have taken about 12, computing included. Part 3 is the uncertain one: if the original does more after a played match than the port knows, I report it before I go on.

## One question for you

Should you be able to choose your eleven by hand before the match? The program cannot do it yet (S2-B-3), and a match day without it is thin. I recommend to include it: at most one hour more, and only if the original's rule for exchanging two places is readable at once.
