# New Master League career: what the host still needs (Gate D part 2, 2026-11-20)

Track B/C, milestone 8. Investigation only: no code, simulation or baseline changed. Evidence is in FINDINGS.md, entries "2026-11-20: new-career start values, Mac-only pass" and earlier ones named per row. Scripts and decompiler output are in `private-reference/gateD/`.

Labels: **confirmed** = shown by original-game data (dumps, probes); **probable** = read in the code or inferred from cross-references, not yet compared with a fresh career; **unknown** = neither read nor captured.

## What already exists

- Creation probes P2 to P4 (2026-11-03), the ML setup probes (mlswap, 2026-11-04) and probes 19 to 23 (2026-11-05) were all taken during new-career creation.
- `private-reference/probes/edit21.bin`, `edit22.bin` and `edit23.bin` are creation-time dumps of EditData offset 0 to 0xD0BCF0 (players and teams only), taken at the first `DrawPots` entry. No dump holds a whole fresh career (regulations, fixtures, finance, calendar) before its first day. Every full dump (probe 28 onwards) is mid-career.
- Host code built from files: `ml_club_records` (team record order), `build_ml_squads` (loan loading and returns), `compute_team_keys` / club ranking, `season_select` (events and include list), the draw ports, `league_round_table` / `league_matches`, and `season_build` (the 1 July rebuild).

## Field gap list

| World field | Source at creation | Status | Evidence |
|---|---|---|---|
| Player abilities, age, position, gk, class | Player.bin bit fields | **confirmed** | 5,000 players (FINDINGS 2026-11-05) |
| Player loan owner and loan end | Player.bin +0x04, +0x10, ML loan loader | partial | `build_ml_squads`: 1,010 of 1,021 loads in file order |
| Contract end (+0x138 year, +0x13A month) | Player.bin +0x0C, remapped or drawn | **confirmed** data, **probable** rule | File end in 2021 or later: kept, month ≤ 6 → 31 Aug, else 31 Jan next year (6,401 of 7,097; 696 unexplained). Expired or 0: a new length drawn per run (5,911 of 10,068 differ between runs). Drawing code unread |
| Wage (+0x15C) | computed from the player | **confirmed** deterministic, formula **unknown** | Identical in two runs for all 17,289 players; `Finance_Player_WageValue` 0x1415681C0 is a candidate |
| Stamina, condition, days out | constants | **confirmed** | 100, 2, 0 for every player |
| Morale (+0x13C bits 18-24) | per player, four values | **confirmed** data, rule **unknown** | 55, 60, 40, 80 |
| +0x144 | drawn | **confirmed** data, meaning **unknown** | Differs between runs for 3,730 players |
| Growth word (EditData +0x1676324 array) | unknown | **unknown** | `Finance_UserClubSetup` resets only the user-club training block behind it |
| Team record order and handles | Team.bin + CompetitionEntry.bin | **probable** | `ml_club_records` equals probes 21 to 23 |
| Team country | Team.bin bit 562 | **confirmed** | 659 of 659 |
| Team tier (+0x63C bits 5-8) | Team.bin bit 571, width 4 | **confirmed** | 659 of 659 (edit23) |
| Team stadium (+0x294) | Team.bin u16 at byte 0x3C | **confirmed** (3 exceptions) | 656 of 659 |
| Team kind (+0x41C) | computed | **unknown** | 36 values, no Team.bin field matches |
| Team preset transfer figure (+0x644) | computed | **unknown** | Set for 392 of 659 clubs, not in Team.bin; writer unread |
| Parent club (+0x628) | set later in setup | **probable** | Unset at the `DrawPots` dump; `Competition_MLSetup_Run` fills it from `Team_GetParentClub` |
| Team rosters | PlayerAssignment.bin + loan step | partial | Team keys 330 of 330 from files |
| Formations (`pos`, `slots`) | unknown; `Team_AutoSelectLineup` in the Original Lineup branch | **unknown** | Index = record index |
| User club and start type | user choice; `edit+0x17893F4` | partial | Start type flag **confirmed** (probe main9) |
| Regulation table, words, team lists | CompetitionRegulation.bin, creation filter, draws | partial | 214 → 199 **confirmed**; draws exact on probes 24 to 28; user-league shuffle drawn |
| Fixtures, day table, events | round tables, date cases, event table | partial | 380 of 380 Premier League records **confirmed** |
| Date | day 181 of 2020 (1 July) | **probable** | Creation runs the day-181 events 0 and 3 (P3) |
| Starting transfer and wage budgets | `Finance_InitBudgets` 0x141566150 | **probable** (read) | Formula below; not compared with a fresh career |
| Fans, season figures | `Finance_UserClubSetup`, `Finance_InitClub` | **probable** (read) | `Club_FanCount`; 23,000,000 / (rank + 10) − 40,000 ± 10 % |
| National ranking, venue tables, entry keys | unknown | **unknown** | |
| RNG | one xorshift128, clock-seeded at boot | **probable** | Two careers never match; exact replay needs the state captured at creation start |

### Starting budgets (probable, read 2026-11-20)

`Finance_InitBudgets` zeroes both budgets, then:

- **Transfer budget** = team `+0x644` if at least 1, otherwise 2 × the mean of the first 16 sorted squad values. The squad is the club's own players not loaned out plus its players loaned out elsewhere. The result is multiplied by `Finance_BudgetLevelFactor[edit +0x1789487]` = {0.5, 0.7, 1.0, 5.0, 20.0}, and set to 10,000 when not positive.
- **Wage budget** = squad wage sum + (first 16 sorted wages / 16) × the same factor × (1.5 − tier / 10 when tier ≠ 0), and never below the wage sum.

Open: the sort direction (assumed largest first), the player value function `0x141569090`, what `+0x1789487` is (probably a budget option on the ML setup screen), and the divisor 16.0 at `0x143509800`, which is in writable `.data`.

## Executable tables changed at run time

Not checked. One new candidate: the budget divisor at `0x143509800` lives in `.data`. The capture below compares the `MlTables` ranges and that word in memory with the file.

## Creation order (probable, call list of `Competition_MLSetup_Run` 0x141267040)

Regulation selection (`0x141264880`) → entry tables (`0x1412687A0`) → team handles and parents → `0x141269EF0` → `MLSetup_LoadLoans` → `0x141269400` → Original Lineup / mode-10 branch (`Team_AutoSelectLineup`) → `Competition_MLSetup_BuildRankings` → transfer steps → `0x14126E970`, `0x14126FF30` → `Competition_MLSetup_BuildTeams` → `Competition_RegulationTable_RebuildFromList`. Then, at points not yet placed: `Finance_UserClubSetup` (virtual, no static caller) and the first `BuildSeason` (worker thread, P3).

## Capture procedure (proposed, not run)

Purpose: one complete fresh-career state per run, and the difference between runs.

Fixed setup, recorded in the probe log header:
- exe SHA-256 `58964c5a…45ad9` checked on the VM before the run; game data unchanged since the last probe; VM started from the same snapshot each time;
- Master League, Club Team Lineup, the same difficulty and ML setup options (including the budget option that `+0x1789487` probably holds), coach mode, no edits.

Breakpoints (hardware only, fixed count, nothing re-arms):
1. `Random_Xorshift128_Below` entry, first hit after `Competition_MLSetup_Run` entry: dump the four state dwords at `*0x1437066A8` once. That fixes the creation draws for an exact replay.
2. `Finance_InitBudgets` exit: log the two budgets, the team's `+0x644`, tier and `+0x1789487`.
3. `ML_DayDriver` (`0x141304810`) first entry: dump all of EditData (as probes 28 onwards), the generator state, and the `MlTables` address ranges plus `0x143509800` from memory. Then detach. This is the "creation finished" state: nothing of the first day has run.

Runs:
1. Arsenal (Premier League).
2. Arsenal again, same settings: fields that differ from run 1 are drawn.
3. A club in another league (Inter): what depends on the user's choice.

Original Lineup is a separate follow-up.

Acceptance for the capture: three full dumps whose date is day 181 of 2020; the logged budgets equal the formula above for the user club (or the formula is corrected); the memory `MlTables` ranges equal the file, or the differences are listed.

## Remaining gaps after the capture

The capture shows *what* the values are; these still need reading to *produce* them for any club: the wage formula, the expired-contract length draw, morale, `+0x144`, team kind and `+0x644`, formations, the growth word, the national ranking, the venue tables and the user-league shuffle. Each is a bounded static read checked against the capture.

## Implementation plan (for review; not started)

A portable `ml::new_career(data, tables, club, options, seed)` in `src/game/ml/`, fed by a platform reader of pesdb tables (`src/platform/pc/`), in this order:
1. Players and teams from Player.bin / Team.bin / PlayerAssignment.bin (existing readers), team order (`ml_club_records`), squads and loans (`build_ml_squads`).
2. Contracts, wages and start state by the rules above (drawn parts behavioural, from the seeded generator).
3. Regulations, entrant lists and draws (existing ports), fixtures and calendar (existing ports, first-season path).
4. Rankings, finance (`Finance_InitBudgets`, `Finance_InitClub`), the user-club tables.
5. Test: field-by-field comparison with the three capture dumps. Deterministic fields must match exactly; drawn fields must match in distribution (and exactly when the captured generator state is used, where the draw order is ported).
