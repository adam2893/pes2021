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
| Contract end (+0x138 year, +0x13A month) | Player.bin +0x0C, remapped or drawn | **confirmed** data, **probable** rule | File end in 2021 or later: kept, month ≤ 6 → 31 Aug, else 31 Jan next year (6,401 of 7,097; 696 unexplained). Expired or 0: a new length drawn per run (5,911 of 10,068 differ between runs; 5,983 in probe 52). Drawing code unread |
| Wage (+0x15C) | the wage rule with the creation fame at the player's file club | **confirmed** | 17,289 of 17,289 from files (`ml::creation_wage`) |
| Stamina, condition, days out | constants | **confirmed** | 100, 2, 0 for every player |
| Morale (+0x13C bits 18-24) | per player, four values | **confirmed** data, rule **unknown** | 55, 60, 40, 80 |
| +0x144 | drawn | **confirmed** data, meaning **unknown** | Differs between runs for 3,730 players (3,747 in probe 52) |
| +0x104, +0x108 | drawn for a few players | **confirmed** data, meaning **unknown** | Probe 52: 205 and 76 players differ between two Arsenal runs |
| Growth word (EditData +0x1676324 array) | drawn | **confirmed** drawn, rule **unknown** | Probe 52: 2,362 entries (20-byte stride) differ between two Arsenal runs |
| Team record order and handles | Team.bin + CompetitionEntry.bin | **probable** | `ml_club_records` equals probes 21 to 23 |
| Team country | Team.bin bit 562 | **confirmed** | 659 of 659 |
| Team tier (+0x63C bits 5-8) | Team.bin bit 571, width 4 | **confirmed** | 659 of 659 (edit23) |
| Team stadium (+0x294) | Team.bin u16 at byte 0x3C | **confirmed** (3 exceptions) | 656 of 659 |
| Team kind (+0x41C) | computed | **unknown** | 36 values, no Team.bin field matches |
| Team preset transfer figure (+0x644) | Team.bin u32 at byte 0x34, low 22-24 bits | **confirmed** | 659 of 659 |
| Parent club (+0x628) | set later in setup | **probable** | Unset at the `DrawPots` dump; `Competition_MLSetup_Run` fills it from `Team_GetParentClub` |
| Team rosters | PlayerAssignment.bin + loan step | partial | Team keys 330 of 330 from files |
| Formations (`pos`, `slots`) | unknown; `Team_AutoSelectLineup` in the Original Lineup branch | **unknown** | Index = record index. Probe 52: identical in two Arsenal runs except team +0x2EC to +0x33C for at most 9 clubs; 505 clubs differ in +0x14C to +0x2EC with Vasco |
| User club and start type | user choice; `edit+0x17893F4` | partial | Start type flag **confirmed** (probe main9) |
| Regulation table, words, team lists | CompetitionRegulation.bin, creation filter, draws | partial | 214 → 199 **confirmed**; draws exact on probes 24 to 28; user-league shuffle drawn |
| Fixtures, day table, events | round tables, date cases, event table | partial | 380 of 380 Premier League records **confirmed**. Probe 52: the match table and two 32-byte-stride tables after +0xD0BD04 differ between two Arsenal runs (drawn) |
| Date | depends on the user club's league | **confirmed** | Probe 52: Arsenal 1 July 2020 (day 181), then July runs by itself and the menu opens on 1 August; Vasco da Gama 1 January 2020 (day 0) |
| Starting transfer and wage budgets | `Finance_InitBudgets` 0x141566150 | **confirmed** for level 2, tiers 2 and 8 | Formula below; exact for three careers, both branches (probe 52); computed from installed data end to end by `platform::career_budgets_from_files` (FINDINGS "starting budgets from installed data") |
| Fans, season figures | `Finance_UserClubSetup`, `Finance_InitClub` | **probable** (read) | `Club_FanCount`; 23,000,000 / (rank + 10) − 40,000 ± 10 %. Probe 52: the season figure at +0x16ECC20 differs between two Arsenal runs (drawn part) |
| National ranking, venue tables, entry keys | unknown | **unknown** | |
| RNG | one xorshift128, clock-seeded at boot | **confirmed** | At creation start the state is one clock word plus Marsaglia's defaults (three runs); one 32-bit word fixes all creation draws |

### Starting budgets (read 2026-11-20, confirmed by probe 52)

`Finance_InitBudgets` zeroes both budgets, then:

- **Transfer budget** = team `+0x644` if at least 1, otherwise 2 × the mean of the first 16 sorted squad values. The squad is the club's own players not loaned out plus its players loaned out elsewhere. The result is multiplied by `Finance_BudgetLevelFactor[edit +0x1789487]` = {0.5, 0.7, 1.0, 5.0, 20.0}, and set to 10,000 when not positive.
- **Wage budget** = squad wage sum + (first 16 sorted wages / 16) × the same factor × (1.5 − tier / 10 when tier ≠ 0), and never below the wage sum.

Probe 52 settled: both arrays are sorted largest first, the mean of values is an integer, and the divisor at `0x143509800` is 16.0 in memory. Still open: the player value function `0x141569090` (its outputs are logged for two squads), the level factors other than 1.0, and what sets `+0x644` (Arsenal 1,118,233; 267 of 659 clubs have 0).

## Executable tables changed at run time

Probe 52: the dumped `.rdata` window, holding 110 of the 152 table addresses in `exe_tables.cpp`, equals the file byte for byte in all five dumps (three careers, boundary and menu). The `.data` window holds 2 table addresses and the budget divisor; all three are unchanged. It differs from the file only in about 500 small pointer-like ranges, none at a table address. Not checked: 40 table addresses outside the windows (34 in `.rdata`, 1 in `.data`, 5 code immediates). Decision for now: keep reading tables from the pinned exe file.

## Creation order (probable, call list of `Competition_MLSetup_Run` 0x141267040)

Regulation selection (`0x141264880`) → entry tables (`0x1412687A0`) → team handles and parents → `0x141269EF0` → `MLSetup_LoadLoans` → `0x141269400` → Original Lineup / mode-10 branch (`Team_AutoSelectLineup`) → `Competition_MLSetup_BuildRankings` → transfer steps → `0x14126E970`, `0x14126FF30` → `Competition_MLSetup_BuildTeams` → `Competition_RegulationTable_RebuildFromList`. Then, at points not yet placed: `Finance_UserClubSetup` (virtual, no static caller) and the first `BuildSeason` (worker thread, P3).

## Capture procedure (run as probe 52, 2026-11-20)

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
3. Vasco da Gama (Brazil) instead of Inter: another league and continent, and `+0x644` = 0, so the computed transfer budget runs.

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

## Probe 52 results (2026-11-20)

Evidence: `private-reference/probe52/` (`run1_*`, `run2_*`, `run3_*`; comparisons `exe_compare.txt`, `edit_r1_r2_dd.txt`, `edit_r1dd_r3menu.txt`, `edit_r1dd_r1menu.txt`), FINDINGS entry "2026-11-20: fresh-career capture, probe 52". Changes to the procedure: hardware breakpoints are re-armed on new threads (the setup runs on worker threads); the generator state is read at `Competition_MLSetup_Run` entry instead of at the first draw; budget inputs are read after the two sorts instead of at exit.

| Run | Club | Boundary dump | Generator at creation start | `+0x644` | Tier | Transfer budget | Wage budget |
|---|---|---|---|---|---|---|---|
| 1 | Arsenal | `ML_DayDriver` entry, 1 Jul 2020 | `0005820F` + defaults | 1,118,233 | 2 | 1,118,233 | 876,989 |
| 2 | Arsenal | `ML_DayDriver` entry, 1 Jul 2020 | `004B4B19` + defaults | 1,118,233 | 2 | 1,118,233 | 876,989 |
| 3 | Vasco da Gama | ML menu, 1 Jan 2020 (`ML_DayDriver` not entered) | `00513879` + defaults | 0 | 8 | 25,164 | 120,664 |

Acceptance: boundary dumps taken with no day run (the date is not always day 181: it follows the user club's league); the budgets equal the formula for both branches; the memory tables equal the file for the dumped windows, with the uncovered addresses listed. Met, except that 40 table addresses were not dumped.

### Field comparison, run 1 against run 2 (same club and settings)

Equal: every Player.bin-derived field, wages, stamina, condition, morale, days out, team country, tier, stadium, kind, `+0x644`, both budgets, the date, rankings, the derbies. Different (drawn), with counts:

| Field | Count | Status |
|---|---|---|
| Player contract end `+0x138` | 5,983 players | rule probable, draw unread |
| Player `+0x144` | 3,747 | meaning unknown |
| Player `+0x104`, `+0x108` | 205, 76 | meaning unknown |
| Player `+0xF8`, `+0xFC` | 3 | meaning unknown |
| Team `+0x2EC`, `+0x314`, `+0x328`, `+0x33C` | at most 9 clubs | lineup block, unknown |
| Regulation records | scattered, under 1 KB | draws or user-league shuffle |
| Two tables after `+0xD0BD04`, 32-byte stride | 380 and 156 records | unknown (380 = Premier League matches) |
| Match table `+0xE9FF08`, 596-byte records | about 5,000 ranges | fixture draws |
| Growth array `+0x1676324`, 20-byte stride | 2,362 entries | drawn, rule unknown |
| Blocks near `+0x16BF742` (36-byte stride) and `+0x16E8E51` (192-byte stride) | 119 and 19 ranges | unknown |
| Season figure `+0x16ECC20` | 2 bytes | ± 10 % draw (probable) |
| Small blocks: `+0xDBC8B8` (520-byte stride), `+0xDC1404`, `+0x1643780`, `+0x1674E92` (24-byte stride), `+0x1795DBA`, `+0x1877060` | under 500 bytes in total | unknown |

Run 3 against run 1 differs far more: about 13,000 players differ in the ability words `+0x0` to `+0x18` and in `+0xFC`, `+0x100` and `+0x168`, and 505 clubs differ in the lineup block. Cause unknown (guess: a January start uses other player data or applies growth). Between the boundary and the menu, July changes 22 players and a few clubs (transfers).

### Still unexplained after the capture

The contract-length draw and the 696 non-matching kept contracts, `+0x144`, `+0x104`/`+0x108`, the growth word, the 32-byte tables after `+0xD0BD04` and the blocks near `+0x16BF742` and `+0x16E8E51`, the lineup block, the writer of `+0x644`, the wage formula, morale, team kind, why a January start changes player abilities, and the 40 undumped table addresses.

### Open investigation J1: the January-start discrepancy

Blocks calling the new-career constructor faithful across league calendars. In the Vasco da Gama career (start 1 January 2020), about 13,000 players differ from the Arsenal careers (start 1 July 2020) in the ability words `+0x0` to `+0x18` (and in `+0xFC`, `+0x100`, `+0x168`), and 505 clubs differ in the lineup block `+0x14C` to `+0x2EC`. The Arsenal runs agree with each other on all of these. Questions: does a January start load other player data, or apply a development step, or rebuild lineups from changed abilities? Evidence to start from: `private-reference/probe52/edit_r1dd_r3menu.txt`. Not investigated yet.

### Smallest next implementation step

Done 2026-11-20: `ml::initial_budgets` in `src/game/ml/initial_budgets.{h,cpp}` reproduces the three probe 52 budget pairs exactly (FINDINGS "starting budgets ported"). It takes the squad values and wages as inputs; the player value function and the wage formula are the next reads it depends on. Everything else in the constructor waits for the reads listed above.
