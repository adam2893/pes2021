# Master League and match engine: the shared interface

2026-12-26 (additions 2026-12-27), written by the Master League session, reviewed by the match-engine session on the same day. It fixes **what** passes between the two sides, not the C++ names; package C of S2 builds it.

**First use:** the joint step MD1 right after S2 (guide 18.2a and 18.15): a career's match day through this interface and back, with a placeholder in the middle.

**Classes.** **V** verified: compared with captures or the original's own code. **R** read in the executable, not compared. **T** only described by the game's texts, code not located. **?** unknown. A T or ? entry is never built as a rule before its code is found.

## 1. What a match receives

| Value | Class | Remark |
|---|---|---|
| Players: id, abilities **before** the form of the day, form, positions, age, body, playing style | V | the match works out the changed abilities itself; a few player ids have movements of their own (R) |
| Stronger foot, weak foot use and accuracy; all 64 skill bits; computer playing styles; own motions (dribbling, free kick, penalty) | R, the kick and movement rules that use them V | the career holds them, no view gives them yet |
| Eleven, bench, 40 formation slots, captain | V | 0x141500A60 |
| Six set-piece takers; tactics (three blocks of 160 bytes) | V | `SetupSide::takers` (index in the squad per role number, chosen for this match's eleven) and `SetupSide::tactics` (`src/game/team/tactics.h`; sliders, switches and options as numbers, meanings unread), since 28 December 2026 (S1E-4) |
| Fitness at kick-off, apart from the stamina ability | V | manager's side: the player's own value. Computer opponent: stamina ability - 10 + 3 x days since his last match, 0 to 100 (0x141330140; 35 of 35 players of one opponent). The energy store is ability x fitness (R) |
| Rules of the tie; kick-off time, stadium | V | `Match::rules` |
| Weather, pitch wet or dry | R | weather roll 0x14154F670; wet or dry changes turns and dribbling |
| Five officials | R, officials **probable** | shuffled by career code (0x141551080); other ids change the whole match |
| Match length, match level, substitutions and bench allowed (the last two **?**); who steers which player and the help level belong to the running match, not to the career | R | the length scales the energy store, so it changes tiring |
| Seed | our design | section 3 |
| Team roles: Team Spirit, a captain who slows tiring, players who lift or lower team-mates | **T** | texts 277:764 to 862. No match code read so far uses a role or a captain; team AI and duels are not read, the energy rules in part |

## 2. What a match returns

One record per match, the same for a played and a simulated one; the original keeps it at the match record +0x24, two sides of 17 entries: player, played, minutes, goals, assists, rating x 10, position group (V for simulated matches; for a played one filled from the engine's 40 player slots by 0x14134AA50, R).

| Also needed | Class | For |
|---|---|---|
| Score after 90 and 120 minutes, penalties | V | tables, ties, prize money |
| Every goal: minute with added time, kind, place, scorer, assistant, **own goal as a field of its own**; per side as many as the score of 90 minutes and extra time, the kicks of a shoot-out left out | R (added time: our design) | statistics, news; deliverable from slice B on |
| Final energy of each player | R | loss of stamina, manager's club only |
| Substitutions with minutes | R | appearances, growth, morale (the career knows starters of 90 minutes today) |
| Cards | ? where they lie at the end | suspensions: 15 entries per player at +0xF0, one per competition (R) |
| Injuries | R on the career's side; which blow sets which mark **?** | the match leaves marks on a player, the career draws after the match from them, manager's club only (0x14134AA50). A player the match marks as injured is out by that draw too |
| Whether the match was finished or broken off | our design; the original's rule for a broken-off match **?** | the career refuses a broken-off match until that rule is read |
| Match statistics for reports and development phases 1, 2, 20, 21 | ? | S1b-M1, S1D-M |

**In the code since 27 December 2026** (`src/game/match/match_interface.h`, checked by the match-engine session by reading: the shape serves a whole match). Without a field, because the career does not have them or nobody has read them: cards, statistics. With an optional field the career leaves empty: weather, wet pitch, officials, length, level, substitutions and bench allowed. The manager's eleven holds nobody who is injured (the original repairs it on the day of the match). How many players a side names is known to the career (`lineup_cap`, 18 in most competitions, else 23) but has no field yet; `places` always fills all it can.

**Used since MD1** (`src/game/ml/played_match.h`, tests `match_report`, `played_match`, `match_day_career`, `ml_consistency_played`). `Career::play_match` receives the setup and returns the report; a stand-in fills it today (placeholder PH-1).

- **Identity and version.** Setup and report carry the record's number and the day. A report has the version of its form (`kReportVersion`, 1); every change of what a report says raises it.
- **Checked before anything changes** (`report_fault`): version, match, finished; extra time and penalties only where the tie is open and its rules have them, and then a winner; every player in the squad of his side, once, at most 17 a side and at least 7 who played (the original gives a walkover below that, 0x14152C730); goals of the players against the score, own goals explain a difference; the list of goals against both. A refused report or a match that fails leaves the career as it was before the day.
- **What the match did to a player** (`ReportPlayer::harm`): six values the original's injury draw reads (0x14134AA50, R). The names of the three marks are ours and their meaning is guessed. Empty: the career draws no injury. An injury that is not of the lighter kind (3) is refused until the bell curve of its length is built (S1b-M1).
- **Ground.** The one filed with the match, or the home team's own (0x14154ED60, R).
- **A goal in extra time** decides a level second leg for the visitors when the competition says so (`extra_time_away_goals`, V in the simulation).
- **Order after the match** as in the original (section 2 of `docs/md1-plan.md`, FINDINGS "MD1: what a played match does to a career").

## 3. Who owns the random numbers

- **The career owns its generator.** It draws before the match (weather, officials and other preparation) and after it (morale, injuries). A match never draws from it. That the original's match does not either is not yet checked in a recorded match.
- **The match owns its generators.** In the original some start from fixed numbers or a player's index, and the match-wide one, substitutions, team AI, action objects, control side and the choice of goal scenes from the clock or from the program's start (R; the match-wide one V).
- **Our design, not the original's:** the career passes one seed, taken from outside its own generator; the match derives every start value from it by a documented rule. Tests and replays of recordings can set each start value separately, because no recording comes from one seed. Same input and same seed give the same record.
- A simulated match is career code. It asks the engine for one number, `MatchEngine_EvaluateSide` (0x1408FD6A0; 80 by default, 93 seen; not read).

## 4. Rules of the boundary

1. The match never writes career data. It returns the record, and the career applies it in the original's order.
2. Neither side reads the other's packed words or memory layout.
3. A field that is not known yet is marked as missing, never filled with a plausible value.
4. Every addition is entered here first, with its class.

**Open, to be answered from slice C on:** where cards and injuries lie at the end and whether the engine draws injuries; whether team AI or duels use a team role. Sources on the match side: `docs/me/findings.md` ("The effective ability", "energy of the players", "sources of randomness", "Why equal matches part").
