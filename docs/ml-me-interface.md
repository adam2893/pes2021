# Master League and match engine: the shared interface

Draft of 2026-12-26 by the Master League session, under review by the match-engine session. It has to be agreed before package C of S2 builds the two types. It fixes **what** passes between the two sides, not the C++ names. Addresses are PES2021.exe 1.01.00.

**Classes used here.** **V** verified: compared with captures or with the original's own code. **R** read in the executable, not compared. **T** only inferred from the game's own descriptions; the code is not located. **?** unknown. A T entry is never built as a rule before its code is found.

## 1. What a match receives

| Value | Class | Source in the career |
|---|---|---|
| Both squads: abilities, positions, skills, age, height, weight, playing style, condition arrow | V | `World::players`, one read-only view (package C) |
| Eleven, bench, 40 formation slots, captain | V | the team's line-up record; the captain is kept when he plays and is fit, else the highest captain score (0x141500A60, 0x1415099A0) |
| Six set-piece takers | R | 0x141500D30 with the role scores of 0x14150FD00; **not in the port** (S1E-4) |
| Tactics: three blocks with coordinates and sliders | R | the coach's record; **not in the port** (S1E-4) |
| Stamina at kick-off, computer opponent | V, 35 of 35 players of one opponent | stamina ability - 10 + 3 x days since his last match, limited to 0 to 100; set the day before, 100 again after the match (0x141330140, 0x1412FD680) |
| Stamina at kick-off, manager's side | V | the player's own value; only the manager's club loses stamina in matches |
| Rules of the tie: leg, first result, extra time, penalties, away goals | V | `Match::rules` |
| Day or night, kick-off time, stadium, weather | V time and stadium; weather R | weather: one draw and a table of month and region (0x14154F670) |
| Match level, match time | R | settings; no effect until matches are played (S131-4) |
| Role effects on the pitch: Team Spirit, a captain who slows the team's tiring, players who lift or lower team-mates | **T** | texts 277:764 to 862 of the 22 team roles only; whether the engine reads a role at all is **?** |

## 2. What a match returns

One record per match, the same for a played and a simulated one. The original keeps it at the match record +0x24, two sides of 17 entries (V for simulated matches):
player, played, minutes, goals, assists, rating x 10, position group.
For the manager's match the original fills it after the whistle from the engine's 40 player slots (0x14134AA50, 0x141349EE0; R): minutes = slot +0x18ED minus +0x18EC, or 1 for a player who came on at the very end.

| Also needed | Class | Used by the career for |
|---|---|---|
| Score after 90 and 120 minutes, penalties | V | tables, ties, prize money |
| Substitutions | R (minutes only) | appearances, growth, morale; today the port knows starters of 90 minutes only |
| Yellow and red cards | ? where the engine leaves them; R that each player holds 15 entries, one per competition, at +0xF0, read when a line-up is made | suspensions |
| Stamina at the end | R | the manager's club only (0x1412FD680 to `Player_PostMatchStaminaLoss`) |
| Injuries | R | drawn by the career after the match, manager's club only: `Below(100)`, then `Below(6)` or `Below(13)`; whether the engine reports injuries of its own is **?** |
| Match statistics for reports and development phases 1, 2, 20, 21 | ? | S1b-M1, S1D-M |

## 3. Who owns the random numbers

- **The career owns its generator.** Preparation draws from it before the match: the weather (V: one `Below(100)`), then four to nine draws in relocated code and one more (counted in logs, meaning ?). After the match it draws again: morale for each player (R) and injuries (R).
- **The match owns its generators.** The match-wide one starts from one 32-bit number that the match setup takes from the clock (V, three matches). Others start from fixed numbers or a player's index, and four kinds start from the clock on their own: substitutions, each team's AI, each player's action object, the control side (R; `docs/me/findings.md`, "sources of randomness"). No draw from the career's generator inside a match is known; that there is none is not checked against a recorded match.
- **Proposal (our design, not the original's):** the career passes the match one seed as part of the input and never its generator; the match derives every start value that the original takes from the clock from this seed. The seed does not come from the career's generator, because the original does not draw there; a test passes a fixed one. The same input with the same seed then gives the same record, which saves, replays and tests need.
- A simulated match is career code and keeps drawing from the career's generator. Its strength rule calls the engine once: `MatchEngine_EvaluateSide` (0x1408FD6A0), 80 by default, 93 seen (R; not read).

## 4. Rules of the boundary

1. The match never writes career data; it returns the record and the career applies it, in the original's order.
2. Neither side reads the other's packed words or memory layout.
3. A field that is not known yet is marked as missing in the record, never filled with a plausible value.
4. Each addition to the record names its class (V, R, T, ?) here first.

## 5. Questions to the match-engine session

1. Does any match code you have read use a player's team role, his Team Spirit or a captain flag?
2. Where does the engine keep cards and injuries at the end, and does it draw injuries itself?
3. Does your input for one player (slice B) need a value that section 1 does not list?
4. Do you agree with one seed as an input, from which the port derives all start values that the original takes from the clock?
