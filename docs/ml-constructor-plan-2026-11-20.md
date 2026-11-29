# Native Master League career constructor: dependency map and plan (Gate D, 2026-11-20)

Track C, planning only: no code, simulation, C2 baseline or J1 work. Target: a fresh July-start Club Team Lineup career for Arsenal, built from the installed PES 2021 files and a creation seed, with no captured EditData as input. Reference (expected values only): `private-reference/probe52/run1_edit52_dd.bin`, EditData at the first `ML_DayDriver` entry, 1 July 2020 (day 181), before any day has run.

Labels: **have** = ported and checked from files; **partial** = ported but approximate, or only part of the data; **gap** = not ported. Confidence labels as in FINDINGS.

## 1. The key result: the target state is sufficient

The five-season audit harness (`tests/game/ml_audit_test.cpp`) can start from any dump. Started from the fresh Arsenal dump (`PES_AUDIT_START=probe52/run1_edit52_dd.bin`, 2 seasons, log `private-reference/gateD/audit_p52.log`), the existing simulation ran 408 day steps and 2 season switches to 1 October 2022. It exited 0, and every dated record of both seasons was played (6,911 and 6,760). **confirmed** (run).

So the constructor's job is exactly the `ml::World` that `platform::load_ml_world` reads from that dump. Nothing outside that World is needed to run a career with the existing driver (`ml::run_until`). The fields the loader does not read are not needed for function.

Two consequences:
- **Acceptance harness.** `load_ml_world(run1 dump)` and `construct(files, seed)` produce the same type, so the check is a World-to-World comparison by player id and team handle, with no new dump parsing.
- **Functional acceptance.** The audit, given a constructed World instead of a dump, is the functional test (hard invariants, exit codes, record completion).

## 2. The original creation order (what runs before day 181, what after)

From `Competition_MLSetup_Run` (`0x141267040`, call list read), probes P2-P4, 19-28 and 52:

1. Load the database: player records from Player.bin. `Player_LoadDerivedFields` (`0x140AF2DA0`) sets class from rating buckets, `+0x178` = age, `+0x179` = rating and the fame. Team records come from Team.bin; formations and tactics from `Tactics.bin` and `TacticsFormation.bin`.
2. Regulation selection (`0x141264880`, 214 → 199 regulations), entry tables (`0x1412687A0`), team handles and parents (`Team_GetParentClub`), `0x141269EF0`.
3. `Competition_MLSetup_BuildRankings`. The club ranking is built over the **file** squads (before loans): strength, rank and rank byte. `Competition_MLSetup_SetFame` then sets every player's fame at that club. The wages follow the same pre-move clubs (17,289 of 17,289).
4. `MLSetup_LoadLoans` and the loan returns (`build_ml_squads`), the Original Lineup / mode-10 branch (not taken for Club Team Lineup), then the transfer steps (`0x14126E970`, `0x14126FF30`). Together they move about 790 players away from their file club. The contracts are remapped or drawn, and morale, `+0x144`, the growth word and the squad meter are set (points not placed).
5. `Competition_MLSetup_BuildTeams`, then `Competition_RegulationTable_RebuildFromList`.
6. `Finance_UserClubSetup` (virtual): fans, the season figures (a `Below(21)` variation), user-club tables, the training entries (`Below(10000)` per user player), then `Finance_InitBudgets`. It runs after the squads are final: the budget squad includes the loaned-out players.
7. `BuildSeason` (`0x1413156E0`) at day 181 (1 July 2020) on a worker thread: entrant lists, draws, fixtures and the calendar for 2020/21 (6,345 match records, none with a result).
8. **Boundary:** the first `ML_DayDriver` entry at day 181. Everything after this is the existing simulation's: the game runs the July days by itself and the menu opens on 1 August 2020 (probe 52). Our `run_until` runs those same days from a 1 July world: no second switch, then the window days.

The order matters in two places. Fame and wages use the file club (step 3, before step 4). Budgets use the final squad (step 6, after step 4).

## 3. Field map of the World

| World part | Source at creation | Status | Notes |
|---|---|---|---|
| Player abilities, age, position, class, gk, fields 0x27/0x28/0x29 (`dev.f`, `Player`) | Player.bin getters | **have** | `pesdb::player_getters`; ratings and classes equal the dump for every tested player |
| Stamina 100, condition 2, days out 0, post-draw, last played none | constants | **have** (data) | 17,289 of 17,289 |
| Fame `f13c` | `creation_fame` at the file club | **have** | 17,289 of 17,289; state nibble needed for 1,326 teamless players |
| Wage | `creation_wage` at the file club | **have** | 17,289 of 17,289 |
| `f149`, stored value, stored wage | Player.bin | **have** | |
| State nibble (`+0x13C` bits 0-3) | teamless players only, values 1-4 | partial | 0 or 1 from "has a team"; states 2-4 (180 players) unknown |
| Contract end | file end remapped (31 Aug / 31 Jan), expired: drawn | partial | rule probable (6,401 of 7,097 kept ones); the length draw unread |
| Morale | 55, 60, 40 or 80 | gap | rule unknown, deterministic (same in two runs) |
| `+0x144` (`f144`, read by the youth intake) | drawn | gap | differs between runs for 3,747 players |
| Growth word (`+0x1676324`: development factors, `age_adj`) | drawn | gap | read by the season development every year |
| Dev state: phase `+0x150`, bucket `+0x140 >> 30`, progress `+0x155` | deterministic, varied | gap | same in two runs; source unread |
| `f148` (bit 19 = youth-intake exclusion, 2,106 players) | unknown | gap | |
| Loan fields (`f14a`, `+0x160`, `+0x164`, `team0`, `loan_end`) | loan loading + transfer steps | partial | `build_ml_squads` 1,010 of 1,021 loans; transfer steps unported |
| Team order and handles | `ml_club_records` | partial | 555 of 555 clubs exact; the 104 non-club records' order not built |
| Team kind `+0x41C` (36 values) | unknown | gap | `is_club_team` and the reg-0x45 pick read it; probably from the club's competition (guess) |
| National / special flags (`+0x420` bits 26-28: 556 / 102 / 1) | unknown | partial | national = area-25 entries (used by `build_ml_squads`) |
| Parent club `+0x628` | `Team_GetParentClub` | gap | reserve sides only |
| Tier, country, stadium | Team.bin | **have** | stadium 656 of 659 |
| User flag | the user's choice | **have** | |
| Rosters | file squads, loans, transfer steps | partial | user club exact (budget test); about 790 movers elsewhere |
| Formation `pos`, `slots` | `TacticsFormation.bin` (669 records of 792 bytes, team id inside) and `Tactics.bin` (24 bytes) | gap | the tables exist in the install; the layout is not mapped (the dump's position codes are not stored as plain bytes) |
| Club ranking, rank bytes | files | **have** | 555 of 555 |
| National ranking (102 entries) | unknown | gap | read by the World Cup qualifier picks and pot sorts |
| Regulation table (199 rows), `reg_words`, `regs` | CompetitionRegulation.bin + filter | partial | ids exact; the in-memory `+0x308` type and `+0x7C` link only partly match file fields (116 and 111 of 199). K5a: the load-time table (214 records) is built exactly (section 16: children remap their type, `+0x7C` is set only for kind 1); the setup's reduction to 199 is K5b |
| Live lists `reg_teams`, `league_keys`, `reg2_teams` | lists + creation draws | partial | season_select and the draw ports; exact on probes 24-28 for the draws covered |
| Entry keys (89 non-empty of 0x7B) | Team.bin, Country.bin, CompetitionEntry.bin + exe tables (K5a, section 16) | built at load (123 of 123) | WC qualifier entrants, Libertadores and AFC pools |
| Match records (6,345) | fixtures of every live regulation | partial | league and knockout builders exist (`league_matches`, `knockout_matches`, `refile_regulation`); 380 of 380 Premier League records |
| Day table `day_matches`, events, `event_first` | calendar from records + event table | partial | event and include tables ported (season_select); the day table is the records' filing order |
| Venue tables (52 stadiums, 470 pairs) | Stadium.bin, StadiumWeight.bin (K5a, section 16) | built at load (exact on probe 54) | filing draws pick venues from them |
| Squad meter (31 user players, 20 to 60) | drawn | gap | |
| Finance: budgets | `career_budgets_from_files` | **have** | 3 of 3 careers |
| Finance: fans (154,392), season figures (940,800 / 399,760), dates | `Finance_UserClubSetup`, `Finance_InitClub` | partial | formulas read; the season figure has a draw |
| Finance: items, expense, per-competition records, objectives | all zero / empty at creation | **have** (data) | |
| Date, day, year | 1 July 2020, 181, 2020 | **have** | |
| Renewal thresholds | first renewal call | **have** | not set at creation |
| `MlTables` | the pinned exe | **have** | `read_ml_tables`, complete |

## 4. Seed and draw order

**confirmed (probe 52):** at creation start the generator is one clock-derived word followed by the three default constants, so the seed is one 32-bit word.

**Exact replay** needs every creation draw ported, in the original order:
- the contract-length draws;
- `+0x144`;
- the growth word;
- the squad meter;
- the user training entries (`Below(10000)`);
- the season-figure variation;
- the user-league shuffle and the other list draws;
- the filing draws of every fixture (`Competition_Calendar_FileMatchOnDay`).

Only the list draws covered by probes 24-28 and the filing draws are ported, and their place in the creation sequence is not known.

Proposal:
- **Tier A (first career):** the constructor takes a seed and draws in a fixed order of its own. The result is deterministic per seed and valid, but not the game's draws.
- **Tier B (exact replay):** a later probe logs every `Random_Xorshift128_Below` / `Next` call between `Competition_MLSetup_Run` and the first `ML_DayDriver` entry, with return addresses. The probe 29 method covers this. The constructor then follows that order with the captured seed word.

## 5. Gap classification

**Required for a functioning first July-start career** (the audit must run from the constructed World):
1. **Team records.**
   - The full 659-record order: clubs from files, the 104 non-club records by a rule still to read, or kept in a test fixture at first.
   - Kind and the national flags: needed by `is_club_team`.
2. **Squads.** File squads with the loan loader. The user club must be exact; that part is done.
3. **Formations.** Map `TacticsFormation.bin`, or use a default formation per team as a stated stopgap. CPU lineups are re-picked before every match by the ported `Team_AutoSelectLineup` mode 3.
4. **Regulations, live lists, entry keys, the national ranking and the venue tables.** These are what the competition code reads.
5. **The 2020/21 fixtures and calendar.** This is the creation `BuildSeason`, the largest item. The builders exist; the creation path that feeds them lists from files does not.
6. **Plausible values for drawn or unknown player state.**
   - Contract lengths, morale, growth words, dev state and `+0x144` are all read by the yearly systems.
   - Stopgap: their distributions in the reference dump, drawn from the seed.
7. **The finance block.** Budgets and fans; the rest is zero.

**Required for exact original-game fidelity, not for function:**
- The creation transfer steps (about 790 movers) and the in-memory player record order (loan-loader tie order).
- The morale rule, dev state and `f148` sources.
- The exact contract-length, `+0x144`, growth and squad-meter draws, and the full creation draw order (tier B).
- The `+0x308` / `+0x7C` regulation words where they differ from the file.
- The 696 kept contracts that break the month rule, and the 3 stadium exceptions.
- The value formula branch beyond 5 cases; the stored-value C runtime function.

**Required only for other clubs, leagues or Original Lineup:**
- January-start careers (J1: ability and lineup differences), and the start date derived from the user club's league.
- The budget squad rule for clubs whose players move in the transfer steps.
- Budget levels other than 2.
- The Original Lineup branch (`Team_AutoSelectLineup` at creation, generated players).

## 6. Proposed stages

Stages are named K0 to K8 so that they are not confused with the C2 audit baseline. Each stage ends with a test that runs on its own. Every comparison takes the reference dump through `load_ml_world` as expected values only.

| Stage | Builds | Checkpoint |
|---|---|---|
| K0 | Comparison tool: World against World, by player id and team handle, field by field, with a per-field match count; the audit gains a start-from-constructor mode | the dump compared with itself gives all fields equal; the audit from the dump is unchanged (C2 state and log byte-identical) |
| K1 | Players: file fields, constants, fame, wage, stored values | every field marked **have** in section 3 equals the dump for 17,289 players |
| K2 | Teams: 659 records (order, handles, kind, flags, tier, country, stadium, parent), club ranking | clubs 555 of 555 in order; the other fields count-matched, differences listed |
| K3 | Squads and loans: file squads, `build_ml_squads`, loan fields | user club exact; all-club roster agreement reported (no target beyond the current 1,010 of 1,021 loans) |
| K4 | Formations: `TacticsFormation.bin` reader, or a stated default | if read: `pos` / `slots` against the dump; if default: none, flagged as a stopgap |
| K5 | Regulations, live lists, entry keys, national ranking, venue tables | regulation ids 199 of 199; lists against the dump; each table's agreement reported |
| K6 | Creation season build: 2020/21 fixtures, day table, events, filing | records per regulation against the dump (Premier League 380 of 380 already); calendar events equal |
| K7 | Drawn and unknown player state (contracts, morale, growth, dev state, `+0x144`, squad meter) from the seed (tier A) | deterministic per seed; distributions within the dump's (tests state the measure) |
| K8 | Finance block and the user club; assembly `construct(files, club, seed)` | budgets 1,118,233 / 876,989; fans equal |

**Acceptance for the first constructed career** (after K8):
1. The constructed Arsenal World equals the reference World on every field marked **have**. Every other field difference is listed by field and count; none is a hidden mismatch.
2. The audit started from the constructed World runs at least two seasons, ideally five, with exit 0, no hard-invariant break, and every dated record played.
3. The same seed gives a byte-identical World and audit state twice; a different seed gives a different but valid one.
4. The existing C2 audit from `probe38/edit38_1.bin` stays byte-identical (no change to the simulation).

## 7. Blockers, in order of size

1. **The creation season build (K6).** The builders exist for the 1 July switch of a finished season. At creation the lists come from the files and the draws instead of last season's tables, and the order of those draws is unread.
2. **Formations (K4).** `TacticsFormation.bin` has to be mapped. A default formation keeps the career running but changes the matches.
3. **Entry keys, national ranking and venue tables (K5).** Their sources are unread. `Stadium.bin` and CompetitionEntry are likely sources (guess).
4. **Team kind and flags, and the order of the 104 non-club records (K2).** Small reads, but the sim depends on them.
5. **Drawn player state (K7).** Tier A stopgaps are easy; exact rules need reading.

## 8. Evidence of this pass

- The audit from the fresh dump: `private-reference/gateD/audit_p52.log` (exit 0, 2 seasons).
- The tables in the install: `Tactics.bin` (16,056 bytes unwrapped, 669 × 24), `TacticsFormation.bin` (529,848 bytes, 669 × 792, team id at +16, +28, +40 and +52), `Coach.bin`, `Stadium.bin` (20,384 bytes). Extracted to `private-reference/gateD/tables/` by `private-reference/gateD/vfs_dump.cpp`. No dump formation's position codes appear as plain bytes in `TacticsFormation.bin`.
- Creation-time facts from the reference dump:
  - no recorded results among 6,345 records;
  - 36 team kinds;
  - `+0x420` classes 556 / 102 / 1;
  - fans 154,392;
  - season figures 940,800 and 399,760;
  - items, expense, per-competition records and objectives all zero;
  - national ranking 102 entries; 52 stadiums and 470 venue pairs; 89 non-empty entry keys;
  - squad meter 31 entries of 20 to 60;
  - dev phase, bucket and progress varied but equal in both Arsenal runs.

## 9. K0 delivered (2026-11-20)

**Reference boundary.** The reference world is EditData at the first `ML_DayDriver` entry on 1 July 2020 (day 181), before the game's automatic July: `private-reference/probe52/run1_edit52_dd.bin` (Arsenal; `run2_edit52_dd.bin` is the second seed). The ML-menu snapshots (`*_menu.bin`) are 1 August 2020, after the automatic July, and are never compared with a constructed world at creation. They serve only for a later check of "constructed world, then our July, against the game's July". **confirmed** (probe 52 logs: `DAYDRIVER date=010707e4 day=181`, menu `date=010807e4 day=212`).

**Comparison schema** (`src/game/ml/world_diff.h`, `compare_worlds`): 101 named fields, explicit and never raw memory.
- Players and their development records are matched by record id (`id30`); teams by handle; match records by record index; the remaining tables by key.
- Player references inside rosters, lineups and the squad meter are compared as record ids.
- Every field is classed deterministic, drawn or provisional. A differing deterministic field is reported as unexplained.
- The drawn set (`drawn_fields`) is the measured difference between the two Arsenal careers:
  - `player.contract_year` (5,983 players);
  - `player.growth` and `player.age_adj` (5,535);
  - `match.home`, `match.away`, `match.hour`, `match.venue`, `match.night` (the dates, rounds and minutes are equal);
  - `competition.reg_teams` (26 of 73 lists) and `competition.league_keys`;
  - `finance.season_a`.
- `tests/game/world_diff_test.cpp` asserts that run 1 against run 2 differs in exactly these 11 fields and in no deterministic one, and that a world against itself is 101 of 101 exact.
- The provisional class stays empty until stage K7.

**Fingerprint.** `world_state::fingerprint(world, rng)` is the `"all"` hash of the canonical serialisation the audit already wrote (`src/game/ml/world_state.h`, moved from `tests/game/` unchanged) plus the generator state. Equal for a world and its copy, different for the two seeds and for a changed generator.

**In-memory audit entry** (`tests/game/audit_core.h`): `run_audit(World, MlTables, AuditRun{label, seasons, idle})`. The `ml_audit_test` executable is now `audit_main()`, which loads the start dump and calls `run_audit`; its metrics, state and log stay byte-identical to the C2 baseline. `tests/game/audit_entry_test.cpp` runs one season from a world held in memory.

**Corrections from the comparison** (the field map in section 3 is updated by these):
- The World's `f144` (the u16 at `+0x144`) is equal in both runs. The run-to-run difference noted earlier in the dword at `+0x144` lies in bits the World does not hold (the high bits of bytes `+0x146` and `+0x147`).
- The squad meter is equal in both runs, so it is deterministic, not drawn.
- The player dev state (phase, bucket, progress) and `f148` are equal in both runs (deterministic, sources unread).

## 10. K1 delivered (2026-11-20)

Players and development records from the files (`platform::career_player_files`, `ml::build_players`), compared with the creation boundary by `tests/game/career_players_test.cpp`.

- **Built:** 17,897 players, a superset of the reference's 17,289.
- **Exact on every deterministic field** except fame, wage and the state nibble of the 180 clubless players whose reference state (2-4) has no known source. The test confines those differences to exactly those players.
- **Provisional, named in `BuiltPlayers::provisional`:**
  - K7: morale, contracts, growth and age adjustment, dev phase, bucket and progress;
  - K3 / K8: the squad and loan fields (`team0`, `f14a`, loan end and owner, `club164`, post-match flag, `f148`) and `dev.user_club`.
- **Open, for later stages:**
  - the selection of clubless players (608 extra);
  - the state source of clubless players (180 players);
  - the order of the last 185 records;
  - the club order of national teams (K2; resolved in section 11).
- `career_budgets_from_files` now reads its clubs through the shared `platform::career_clubs` (no duplicated ranking code); its three budget pairs are unchanged.

## 11. K2 delivered (2026-11-21)

Team records from the files (`platform::career_team_files`, `ml::build_teams`), compared with the creation boundary by `tests/game/career_teams_test.cpp`. Details and evidence: FINDINGS 2026-11-21.

- **Built:** 659 records in the game's order with the game's handles (659 of 659): 555 clubs, then 102 nations by confederation slot and name, then the two special sides.
- **Exact:** kind (the club slot, from the read rule with keys built from files), national flag, roll skip, country, tier, stadium, parent, user flag, the club ranking table and the 555 rank bytes.
- **One listed difference:** `non_club` of World Selection (in-memory class 2, no file source known).
- **Provisional:** rosters (K3), formation positions and slots (K4).
- **Player order:** with the K2 team order, 16,081 of 17,289 positions agree, up from 15,963. With the reference's membership, the team-ordered part is exact (17,104). So record order needs no separate investigation. The rest depends on the clubless selection (national rosters add 1,440 clubless players; the game keeps fewer) and the 185-record tail.
- **Clubless players:** all 1,934 are listed in `BuiltPlayers::selection_unresolved`. No K3+ operation may use them as confirmed members until the selection rule is known. No K2 code touches squads, transfers, youth intake or competition selection.
- **Open:**
  - the source of World Selection's class 2;
  - the 0 to 29 stadium rule (3 clubs, guess);
  - the source of EditData `+0x1789466` (1 in every dump);
  - which national-roster clubless players the game keeps (608 dropped in total);
  - the order of the 185 tail records.

## 12. Compatibility limitations (vanilla-specific assumptions)

Compatibility with existing PES 2021 mods and SP Football Life is a core project goal. The constructor is built against the vanilla database first. Every assumption that holds only for vanilla data or the pinned exe is listed here, tagged `shortcut:` in the code, and kept in `src/platform/pc` (none in `src/game`). New assumptions from K3 to K8 are added here when they are introduced.

| Assumption | Where | Holds because | General replacement | Disposition |
|---|---|---|---|---|
| `kNotMl`: 10 Team.bin ids without an ML record | `src/platform/pc/team_keys.cpp` | absent from every vanilla ML dump | read the ML team-map code (which teams get a record). K3: the 10 are the special clubs 140, 2469, 2696, 2703, 2704 and the AFC extra teams 65831, 65846, 69630, 70709, 70931, which the setup maps and `Competition_RegulationTable_RebuildFromList` then drops (669 records at the Run entry, 659 at 1 July) | open |
| Club record order: 26 league competition ids in a fixed order, then categories 2, Libertadores, 6, AFC, 7 | `ml_club_records`, `team_keys.cpp` | inferred from vanilla dumps (555 of 555), not read | read `Competition_MLSetup_MapAllTeams` `0x141266AB0` and the setup regulation list it walks; assess at K3 or K5 | **replaced 2026-11-23** by `ml::club_record_order` (MapTeam call order, FINDINGS 2026-11-23) |
| Pool keys 69 / 73 / 75 from Team.bin category 2 / 6 / 7 | `career_team_files`, `career_files.cpp` | set equality on vanilla dumps | read the entry-table builder (`Competition_MLSetup_BuildEntryTables` `0x1412687A0`) | **replaced 2026-11-21 (K5a)** by `ml::build_entry_table` (`Pesdb_BuildEntryTable` `0x1414F6E20`), 123 of 123 lists of probe 54 in order |
| Nation key from Country.bin confederation byte (UEFA 0, CAF 1, CONCACAF 2, CONMEBOL 3, AFC and OFC 4) | `career_team_files` | 102 of 102 vanilla nations; OFC has one sample | the same entry-table builder | **replaced 2026-11-21 (K5a)**, as above |
| League key test through CompetitionRegulation.bin bits 143-144 | `career_team_files` | equals the in-memory type test on 199 live vanilla regulations | the live regulation table's `+0x308` type once K5 builds it | **replaced 2026-11-21 (K5a)**: the type test on `ml::build_regulation_table` (214 of 214 records of probe 54) |
| National flag = Team.bin bit 671 | `pesdb.cpp` | 659 of 659 vanilla teams; other bits fit too | read where team `+0x420` bits 26-28 are set | **closed 2026-11-22**: Pesdb_LoadTeams sets bit 26 from bit 671 and bit 27 from bit 669 (confirmed) |
| Stadium 0 becomes 29 | `ml::build_teams` (`career_teams.cpp`) | 3 vanilla AFC clubs | read the stadium load (guess: ids outside the stadium table) | open |
| EditData `+0x1789466` (`own_fake_slots`) = 1 | `ml::build_teams` default | 1 in every vanilla dump | read its writer | open |
| Exe tables at pinned addresses (ratings, level factors, kick-off table, ML tables) | `exe_tables.cpp`, `career_budgets.cpp` | only the pinned PES2021.exe (`exe_is_pinned`) | locate tables by signature (`db/sigs.tsv`) in other builds, including Football Life's patched exe | open |
| Files read only from the Data folder's archives | `vfs::Vfs::mount_game` | vanilla install layout | add a mount source for LiveCPK / sider folders (the VFS interface stays) | open |
| Special clubs 140, 2469, 2696 (setup lists `+0xC8`, `+0xE0`, `+0xF8`) | `career_player_files` (`career_files.cpp`) | immediates in `Competition_MLSetup_CollectSpecialClubs` `0x141264F70`, filed from entry key 72 | read the immediates through the function's signature, and build entry key 72 | open |
| Extra-team list from the `+0x7C == 0x12` branch (keys of `0x1428BFAB0`), teams in first-listed file order within a key | `career_player_files` | the probe 53/54 setup (5 players, order exact); the `0x13`/`0x14` branch and the team-variant ranking (`0x1428BFB30`) not ported | read setup `+0x7C`'s writer and the entry-table builder's order | open |
| User-region inputs: league region 1 and newface list 0 (`CareerUser` defaults) | `career_files.h` | Arsenal (probe 53); they set the state of 180 special-club and newface players | read: `ml::user_region` (section 26) | resolved 2026-11-22, except the reserve-pair flag (no vanilla team has the link) |
| Loan end moved to the close of its half-year | `ml::build_creation_squads` (`career_squads.cpp`) | a fit of 144 of 145 vanilla loans; the step is not read | read the setup step after `MLSetup_LoadLoans` that rewrites `+0x16C` | open |
| Deleted-player set: only PlayerDeleteList.bin (the owner `+0x50` list of `0x1414D9A60` not read) | `career_player_files` | the owner list removes nobody in vanilla | read the `+0x50` object's list (edit-mode deletions are a likely source) | open |
| K4: the lineup-rebuild flag (EditData `+0x1795D25`) is a fixed input, true (`FormationInput::user_league_august_start`) | `ml::build_creation_formations` default (`career_formations.h`) | the probe 52 Arsenal career (an August-May league); the game sets it from the user league's calendar type (`Regulation_GetCalendarType` `0x1415762A0`, `Calendar_IsAugustStart` `0x141577A60`, not read) | read the two calendar functions and take the user league from the K8 user setup | open |
| K4: the rebuild pass's regulation test is taken as true for every team in the mask slots | `ml::build_creation_formations` | 154 of 154 vanilla teams in those slots were rebuilt (probe 55) | test the team's regulation once K5 builds the regulation tables | open |
| K4: bench order (slots 11-39) after a mode 3 rebuild | `match::auto_lineup_slots` (`match_day.cpp`) | **replaced 2026-11-21** by the reconstructed `Lineup_AssignB` bench (rounds, limits, alternative-position swap with the bench criteria order, sort); checked against the emulation oracle (probe 56) | none (the in-season path still uses `set_starters`, unchanged for the C2 audit) | replaced |
| K5a: competition to entry key through the kick-off table (first kick-off row of a regulation of the competition) | `career_team_files` (`career_files.cpp`) | gives the game's 123 lists on vanilla (probe 54) | read `0x1414CB030`, the loader's own mapping | open |
| K5a: regulation `+0x300` bits 0-15 = 0x16 (`RegulationRules::owner_word`) | `ml::RegulationRules` default | 0x16 in all 27 dumps of probes 38, 40, 52, 54, 56 (2020 and 2021, several careers); copied from EditData owner `+0x50` object `+0x3FCCE` | read that field's writer (save or edit-data load) | open |
| K5a: every Stadium.bin row is available | `ml::build_venue_table` (`available` nullopt) | 52 of 52 vanilla stadiums are listed | read the list resource behind `Stadium_BuildAvailableSet` `0x1414FEB50` (an added stadium without that entry would be listed by the port but not by the game) | open |
| K4: the loss repair (Team_AutoSelectLineup context mode 1) as "kept starters locked, open slots by the mode 3 search" | `career_formations.cpp` (`auto_lineup` with `keep`) | 132 of 137 vanilla repairs give the game's XI; mode 1's criteria are not read | read the mode 1 criteria and weights of `Team_AutoSelectLineup_Core` | open |

**Exit criterion for the native PES 2021 port:** every `shortcut:` in the repository (a repo-wide grep, not only this table) has a disposition. It is either replaced by the game's reconstructed rule, proven harmless within its scope, or documented as an unresolved limitation with its effect on compatibility. Passing vanilla tests is not evidence that a data-dependent shortcut is safe on modded installs: that needs modded data or a read of the game's code. Low-priority rows (stadium, national-flag bit, `+0x1789466`) stay tracked.

The rules ported from code (club slot, fame, wage, budgets, values) carry no vanilla data. They apply to modded tables as they are.

## 13. K3 delivered (2026-11-21)

Player population, club squads and loans from the files (`ml::creation_population`, `ml::build_creation_squads`, `platform::career_player_files`), compared with the creation boundary by `tests/game/career_players_test.cpp` and `tests/game/career_squads_test.cpp`. Details and evidence: FINDINGS 2026-11-21 (K3).

- **Clubless rule read, not fitted:** the setup collection of `Competition_MLSetup_BuildTeams` `0x14126C640`, with its duplicate test, special clubs, newfaces and free-agent filter (SpecialPlayerAssignment.bin kinds 5, 6, 8, 9 and PlayerDeleteList.bin). `BuiltPlayers::selection_unresolved` is removed.
- **Exact:** the population and record order (17,289 of 17,289), the state nibble, and with it fame and wage for every player. The team class comes from Team.bin bit 669 (World Selection) as well as 671, so `non_club` is 659 of 659.
- **Squads and loans:**
  - club rosters 554 of 556 in order;
  - team0 and loan_owner 17,288 of 17,289;
  - club164 17,289;
  - loan end 17,287;
  - loan flag 17,288.
  The two players that differ are named in the test and in FINDINGS.
- **Provisional:**
  - national and special rosters: the setup empties them, and a later step not read picks them again (1 of 103 match). This is the narrowly scoped K3 blocker. The provisional alternative is an empty national squad, never presented as the game's.
  - the transfer and loan list flags (`f14a`, `f148`);
  - `dev.user_club` (K8).
- **New `shortcut:` rows** in section 12: special clubs, the extra-team branch, the user-region inputs, the loan-end fit and the deleted-player set.


## 14. K4 delivered (2026-11-21)

Formation positions and starting slots from the files and the exe (`ml::formation_positions`, `ml::build_creation_formations`, `platform::career_formation_positions`, `read_lineup_rebuild_kinds`), compared with the creation boundary by `tests/game/career_formations_test.cpp`. Details and evidence: FINDINGS 2026-11-21 (K4).

- **Read from the files, exact:** `team.pos` for 659 of 659 teams, from Tactics.bin and TacticsFormation.bin as the team loader `Pesdb_LoadTeams` `0x1414F5120` writes them. The rest of both tactic blocks also matches 659 of 659 (private check `formation_check.py`), but the World does not hold it.
- **Reconstructed from the exe, with probe 55:** the order of the setup's lineup writes:
  1. load order;
  2. the national pick;
  3. the slot-mask rebuild `MLSetup_RebuildLineupsByKind` `0x1413338C0` (mask read from the exe);
  4. the loan returns (mode 1 repair at the loan club, mode 3 rebuild at the owner).
- **Club starting XIs:** 548 of 555.
  - Exact for every club whose last write was the load (98 of 99), the slot-mask rebuild (117 of 117) or a return rebuild (201 of 202). The two misses hold the K3 residual players.
  - Loss repairs: 132 of 137 (provisional repair rule).
- **Provisional:**
  - the bench order of rebuilt clubs (full maps 181 of 555);
  - the August-start flag as a fixed input;
  - the regulation test of the rebuild pass.
- **Unresolved, not presented as the game's:** national and other non-club teams keep empty rosters and empty slot maps (0 of 104). Probe 55 located their pick: `MLSetup_PickNationalSquads` `0x141318D20` inside `Competition_MLSetup_BuildRankings`, one `NationalSquad_Build` `0x141318100` call per nation, ending in a mode 3 rebuild. It is not read; this is the K3 national-squad dependency, now with an address.
- **New `shortcut:` rows** in section 12: the August-start flag, the regulation test, the bench order and the loss repair.

## 15. K5 read pass and scope (2026-11-21)

Static read (Ghidra) of the load-time entry-table builder and the creation-path functions; no code yet. K5's World targets already exist: `regs`, `reg_words`, `reg2_teams`, `league_keys`, `nation_ranking`, `venue` (`club_ranking` was built in K2).

| Function | Size | What it does (probable, decompile) | Inputs | Verify against |
|---|---|---|---|---|
| `Pesdb_BuildEntryTable` `0x1414F6E20` (load) | 2.7 KB | the 123 key lists at EditData +0xD0BD04: teams by category through table `0x14297D090` (0→none, 1→5, 2→69, 3→70, 4→71, 5→72, 6→73, 7→75, 8→none, 9→74); a national team without a category key gets its confederation key (2→0, 5→1, 6→2, 4→3, 3/7→4), a non-national club of a confederation-5 country key 75; CompetitionEntry rows by competition key (`0x1414CB030`), first competition to claim a key wins; side table +0x184C538 (count +0x184DB18) for rows with byte +10; aggregates 76 = 2+3, 77 = 5+6, 78 = 0..4, 79 = 87 keys (`0x14297D0E0`), 80 = 78+77+79 | Team.bin, Country.bin, CompetitionEntry.bin, exe tables | probe 54 (Run entry, load state) |
| `Competition_RegulationLoader_BuildTable` `0x1414F1480` (load) | 3.0 KB | the 300-slot regulation table (0x314 bytes per row) from Competition.bin, CompetitionEntry.bin and CompetitionRegulation.bin through `Competition_RegulationLoader_ParseRecord` | the three files | probe 54 |
| `Competition_MLSetup_SelectRegulations` `0x141264880` | 0.35 KB | mode 0x13 (UEFA ML): every loaded regulation passing `Competition_ML_SkipRegulation` and `Competition_ML_IsExcludedRegulationId` (both ported in November) into the setup list | regulation table | probe 52 |
| `Competition_MLSetup_BuildEntryTables` `0x1412687A0` | 0.66 KB | for each selected league regulation of kind 1, 5 or 6 with a key below 0x7B: its teams from the entry table key (count, `SetTeamAt`) | entry table | probe 52 |
| `Competition_MLSetup_CopyToLiveTable` `0x14126F000` | 2.0 KB | copies the setup list into the live table (19 callees, mostly regulation accessors) | setup list | probe 52 |
| `Competition_Setup_BuildTeamsCompetition` `0x14126BE60` | 2.0 KB | team mapping (`MapAllTeams`, `MapTeam`) and value-sorted team lists (`Competition_TeamList_CopySortedByValue`) | teams, entry table | probe 52 |
| `Competition_RegulationTable_RebuildFromList` `0x14126F7E0` | 1.9 KB | the live table from the list; also national-roster emptying, the user club division swap and one loan clear (part read in K3) | live list, players | probe 52 |
| `Competition_MLSetup_RefreshTable` `0x141269380` | 0.1 KB | `0x1414BBE60` and `0x1414BC680(edit, 2)`, keeping +0xD0BCF8/+0xD0BCFC | | |

Not yet located: the national ranking writer (EditData +0x167348C). The venue table builders are `Pesdb_LoadStadiums` `0x1414F4A80` and `Pesdb_LoadStadiumWeights` `0x1414F5080` (section 16).

First `Competition_Season_BuildSeason`: probe 52's log orders Run entry, `BUILDSEASON date 2020-07-01 day 181`, then the first `ML_DayDriver`; its only static caller is `Competition_Season_EventDriver` (no static callers: a task). So the first season build runs after the setup, at 1 July, before the creation boundary: K6.

**Scope:** about 12 KB of code plus the record parser; no new World field groups; no VM probe needed (probe 54 holds the load state, probe 52 the creation state). That is above one stage's comfortable size, so the proposal is a split:
- **K5a, load-time tables** (entry table, regulation table, venue tables), checked against probe 54. It retires the K2 shortcuts for pool keys, nation keys and the league-key test.
- **K5b, creation-path changes** (selection, entry tables, live copy, team competition, rebuild, refresh, national ranking), checked against probe 52.

## 16. K5a delivered (2026-11-21)

Load-time tables from the files and the exe, each checked against probe 54 (`Competition_MLSetup_Run` entry, the load state). Details and evidence: FINDINGS 2026-11-21 (K5a). Each is a separate module under `src/game/ml/`; `day_competitions.cpp` and `season_build.cpp` are unchanged.

| Table | Module | Probe 54 | Tests |
|---|---|---|---|
| Entry keys (123 lists) | `entry_table.{h,cpp}` | 123 of 123 lists, in order | `entry_table`, `entry_table_unit` |
| Regulation table (214 records) | `regulation_table.{h,cpp}` | 214 of 214 records, ids in order, every built field equal (packed words bit by bit); 4 mutations caught | `regulation_table`, `regulation_table_unit` |
| Venue (52 stadiums, 470 pairs) | `venue_table.{h,cpp}` | 52 of 52 ids and 470 of 470 pairs, in order; 3 mutations caught | `venue_table`, `venue_table_unit` |

- **Regulation fields built and verified:** id, competition (+0x80), parent / next / prev (+0x76 / +0x78 / +0x7A), link and below (+0x7C / +0x7E), kind (+0x84), +0x230, +0x2F4, +0x2F8, the words +0x300 / +0x304 / +0x308 / +0x30C, and the team list (+0x170, count in +0x308).
- **Not built (the port does not read them):** the name (+2, language dependent), +0x2FE, and +0x310 to +0x313.
- **Replaced shortcuts:** pool keys, nation keys and the league-key test (section 12).
- **New shortcuts:** the competition-to-key mapping (`0x1414CB030` not read), the owner word 0x16, and stadium availability (section 12).
- **Not yet wired into the host World:** the three tables feed `career_team_files` (entry keys, league keys) only. Filling `regs`, `reg_words`, `reg_teams`, `league_keys` and `venue` from them is a later step.
- **Dependency for K5b:** every post-setup dump holds 199 regulation records against the 214 loaded, so the setup removes 15 (`Competition_RegulationTable_RebuildFromList` `0x14126F7E0`, section 15). K5b builds that from this table.

## 17. K5w delivered: the integration foundation (2026-11-21)

`platform::construct_world(vfs, exe, club, seed, base)` (`src/platform/pc/construct_world.{h,cpp}`) assembles a World from the constructor stages K1–K5a, in the game's initialization order: the pesdb load (files, entry table, load-time regulation table, venue tables), then the ported setup steps (team records and club ranking, players, squads and loans, formations), then the declared dump-sourced groups. Every later stage replaces dump-sourced groups here. No stage adds a parallel assembly path.

**Rules:**
- Every `compare_worlds` field has a provenance: `files`, `derived`, `stand-in` (a stage's declared placeholder, kept as built) or `dump` (copied from the base World, with the stage that replaces it).
- A constructed value is never replaced by a dump value.
- References in dump-sourced groups (player indices, team handles) are copied only when the record orders agree; otherwise the group stays empty and is declared.
- Phases stay apart: the 214-record load-time regulation table is in `ConstructedWorld::load_regulations`, and `World::regs` / `reg_words` keep the base's 199-record creation table until K5b.

**Host:** `pes_host --data <dir> --construct <base dump> <club id>` builds, validates and prints the provenance report. Its output starts with `HYBRID WORLD ... not a native career`, and it runs no season. The dump-based host paths are unchanged.

**Result on probe 52 (Arsenal run 1), `tests/game/construct_world_test.cpp` and ctest `construct_host`:**

| Source | Fields | Equal to probe 52 |
|---|---|---|
| files | 41 | 35 |
| derived | 3 | 3 |
| stand-in | 11 | 0 |
| dump | 46 | 46 (copies) |

- **Reconstructed** (files + derived): 44 of 101 fields (43.6%).
- **Equal to the reference:** 84 of 101 fields (83.2%).
- The two shares are separate: the 46 dump fields match because they are copies, not because they are reconstructed.
- **Constructed fields that differ** are only the documented ones. The test fails on any other.
  - K3: players 61470 and 117642 (`player.team0`, `loan_owner`, `loan_end`, `post_draw`).
  - K4: `team.roster` 555 of 659 and `team.slots` 426 of 659. These are the 104 non-club teams whose pick is not ported, plus the loss repairs, the user club's mode 1 rebuild and the two K3 clubs.
- **Perturbation checks:**
  - a constructed field changed in the base does not reach the constructed World;
  - a dump-sourced field changed in the base is taken over and stays declared as dump;
  - a change on either side is reported against that field.

**Remaining dump dependencies, by the stage that removes them:**
- **K5b:**
  - fields `competition.regs`, `reg_words`, `reg_teams`, `reg2_teams`, `league_keys` and `ranking.nation`;
  - the work: the 214 → 199 transition (`Competition_MLSetup_SelectRegulations`, `BuildEntryTables`, `CopyToLiveTable`, `Competition_Setup_BuildTeamsCompetition`, `Competition_RegulationTable_RebuildFromList`, `RefreshTable`; section 15) and the national ranking writer (not located).
- **K6:**
  - the 6,345 match records (`match.*`), `calendar.events`, `calendar.day_matches`, `calendar.event_first` and `competition.next_entrants`;
  - the work: the first `Competition_Season_BuildSeason` at 1 July;
  - also the renewal thresholds (`renewal.*`), which are filled by the session's first renewal call.
- **K7:**
  - the 11 stand-ins: `player.morale`, `contract_year`, `contract_month`, `growth`, `age_adj`, `f14a`, `f148`, `dev.phase`, `dev.bucket`, `dev.progress`, `dev.user_club`;
  - and `squad_meter`;
  - all drawn from the seed or read.
- **K8:**
  - the user setup: `calendar.date`, `year`, `day` (the user league's start; the creation date is also a `shortcut:` inside `construct_world`), `finance.*` except the two budgets (fans, objectives, entries, the level setting), and `user_history.size`.
- **Open in the constructed groups** (not dump-sourced):
  - the national and special squads and their slot maps (K3/K4 dependency, `NationalSquad_Pick` `0x1413162E0`);
  - the mode 1 loss repair;
  - the two K3 players.

## 18. K5b read pass and scope (2026-11-22)

Load state (probe 54, 214 records) against the creation boundary (probe 52 run 1, 199 records). Probe 52 is after both the setup (K5b) and the first season build (K6), so each change has to be attributed to its stage by the code that makes it.

**What changes:**
- **Selection, 214 → 199 (K5b, known):** `Competition_MLSetup_SelectRegulations` `0x141264880` runs the mode 0x13/0x14 branch: `Competition_ML_SkipRegulation` plus `Competition_ML_IsExcludedRegulationId`. It drops the 11 KONAMI records (47, 48, 99 and the eight children of 47) and the hard-coded 149, 150, 157 and 158. Ported in November as `ml_keeps_regulation`; here it runs on the built table's own fields.
- **Team lists, 111 of 199 records change:**
  - 55 keep their ids but take full handles (id << 14 | team record index, from the setup's team mapping);
  - 43 get a different team set;
  - 13 are filled from empty.
  - Sources, from the decompile:
    - `Competition_MLSetup_BuildEntryTables` `0x1412687A0` gives each selected league regulation of kind 1, 5 or 6 its entry-key list (key from `0x1414CB2E0`, list from `0x141518610`), and sets the count with `0x1414CA080` (+0x30A bits 0–6, emulation).
    - `Competition_RegulationTable_RebuildFromList` `0x14126F7E0` copies the list into the table (`0x141261CA0`). Leagues get w304 bit 8 (`0x1414CA020`, emulation; the 70-record change). Records of two other kinds (`0x1414CF460`, `0x1414CF6C0`) take the team list of a linked regulation (`0x1414CA4C0`).
- **Not yet attributed (K5b or K6):**
  - w300 bits 19–24 (54 records);
  - +0x2FC bits 0–4 and 11–15 (76);
  - the +0x88 round-index lists (54).
  - The +0x88 lists are fixture indices, so they most likely belong to K6 (guess).
  - Still unread: `0x141269090` and `0x14126B340` (both called by RebuildFromList), `Competition_MLSetup_CopyToLiveTable` `0x14126F000` and `Competition_Setup_BuildTeamsCompetition` `0x14126BE60`.
- **National ranking (EditData +0x167348C):** the writer is still not located.

**Proposed K5b scope:**
1. Selection on the load-time table.
2. BuildEntryTables (entry-key lists into league regulations).
3. The team handles from the setup's team mapping (K2 already builds the record order).
4. RebuildFromList's copy, w304 bit 8 and the linked-list copy.
5. Read `0x141269090`, `0x14126B340`, `CopyToLiveTable` and `BuildTeamsCompetition` to attribute w300 bits 19–24 and +0x2FC.
6. Locate the national ranking writer.
- Check: `construct_world` takes `regs`, `reg_words`, `reg_teams`, `reg2_teams`, `league_keys` and `ranking.nation` from the K5b table, compared with probe 52.
- Any field that only K6 writes stays dump-sourced and declared.

**Measurement gap:** no dump exists between the end of the setup and the first `BuildSeason`. A one-shot probe would separate K5b from K6 exactly: one breakpoint at the `Competition_Season_BuildSeason` entry on a new career, dumping EditData once, then continue (about 20 minutes at the VM). Without it, the attribution in step 5 rests on the decompile alone.

The user club's division swap (`Competition_MLSetup_SwapUserClubDivision`) and the user-squad steps in RebuildFromList belong to K8.

## 19. K5b result (2026-11-22)

The probe proposed in section 18 ran as probe 57 (dumps at the Run, RebuildFromList, BuildSeason and first DayDriver entries). It replaced the decompile-only attribution with measurements. FINDINGS 2026-11-22 has the rule and the evidence.

**Done:**
- `src/game/ml/regulation_setup.{h,cpp}`:
  - `build_creation_regulations` (selection, BuildEntryTables, MapAllTeams, RebuildFromList, counts);
  - `set_regulation_state` (the World's regulation fields from a table);
  - `build_nation_ranking`.
- Exe inputs:
  - the kick-off row's link list (`KickoffRow::links`, row +8/+0x10);
  - `RegulationRules::no_link_types` (0x142979EB8).
- `construct_world` takes regs, reg_words, reg_teams, reg2_teams and league_keys from K5b, all marked Files. `ConstructedWorld::setup_regulations` keeps the table.
- Tests:
  - `regulation_setup_unit`: synthetic rules.
  - `construct_world`: the K5b fields exactly equal probe 57's BuildSeason entry. The national rule reproduces probe 57's ranking from its stored strengths. Against probe 52 the regulation fields are documented K6 differences.

**Result on probe 52:**

| | before K5b | after K5b |
|---|---|---|
| reconstructed (files + derived) | 44 of 101 (43.6%) | 49 of 101 (48.5%) |
| equal to the reference | 84 of 101 (83.2%) | 79 of 101 (78.2%) |
| dump-sourced | 46 | 41 |

The equal share dropped by five fields. Those five hold the setup's state now, not a copy of the boundary. Against probe 57's BuildSeason entry all five are equal.

**Remaining or moved:**
- **ranking.nation:** stays dump-sourced, pending the K4 national squad pick. The rule is ported and verified; only its strength input is missing.
- **K6 starts from `setup_regulations`.** The BuildSeason changes it must reproduce are measured in probe 57 (BuildSeason entry to the first DayDriver):
  - w300 bits 19–24;
  - +0x2FC;
  - the +0x88 round lists;
  - 43 filled lists, 43 w304 bits and the counts.
  - Probe 57's BuildSeason-entry dump is K6's exact input and its DayDriver dump its exact output. The 26 run-to-run differences against probe 52 are BuildSeason draws.
- **Not ported, by design:**
  - the user-club special mapping in MapAllTeams and the division swap (K8);
  - the entry-list modes other than 0 (not used at ML creation: mode 0 at BuildEntryTables, set to 2 before RebuildFromList).

## 20. K6 read pass and scope (2026-11-22)

Input: probe 57's dump at the `Competition_Season_BuildSeason` entry. Reference output: its dump at the first `ML_DayDriver` entry. Probe 52's log puts `Finance_InitBudgets` before BuildSeason, so the budget setup is not in this diff. Nothing else is known to run between BuildSeason's return and the first DayDriver; that is not verified (see the probe proposal).

### 20.1 Observed changes (probe 57, BuildSeason entry → first day)

**World fields (`compare_worlds`):** only five groups change.
- **Fixtures:** match records go from 0 to 6,345.
- **Day table:** the match lists of 69 days change (`calendar.day_matches`).
- **Regulations:**
  - `reg_words` change for 64 of 199 records;
  - `reg_teams`: 43 lists filled and 1 changed;
  - the counts (`regs`, `reg2_teams`);
  - `league_keys` (4 lists).

**Already final at BuildSeason entry (so not K6):** players, teams, finance, `calendar.events`, `event_first`, `date`/`day`/`year`, `renewal.*`, `squad_meter`, `next_entrants`, `ranking.*` and `entry_keys`. The K5w provenance map wrongly lists `calendar.events`, `event_first`, `renewal.*` and `next_entrants` as pending K6. They belong to earlier setup steps; K6 work should correct their owners.

**Raw EditData (100,084 changed dwords):**

| region | changed | modelled by the World |
|---|---|---|
| match records +0xE9FF08 (0x254) | 43,993 dwords | yes (`matches`) |
| player records, +0xF0 to +0x10C only | 9,720 players | no |
| round-slot array +0xD65F64 (0x208 per record, 16 entries of 3 match ids per round) | 725 records | no (fixtures carry the round instead) |
| day table +0x16038A8 | 3,298 dwords | yes (`day_matches`) |
| regulation records: +0x88 round lists, w300 bits 19–24 (round count, 2 × (n − 1) for leagues), w304, +0x2FC, team lists | 78 records | partly (+0x88 and +0x2FC are not in `RegWords`) |
| team records, +0x2EC / +0x300 / +0x314 / +0x328 / +0x33C (stride 0x14) | 333 teams | no |
| +0x178951C, records of 0x640 bytes (about 30), next to the user-club word +0x1789468 | 1,857 dwords | no; meaning unknown |

**Regulations touched (78):**
- 15 leagues: round count, +0x2FC and round lists; the team list is kept, except reg 17.
- 19 national cups (type 2): list filled from empty.
- 11 super cups (type 3, 2 teams).
- Continental: regs 1, 2, 3, 5 and 7, and the CL group children 1026 … 8194.
- ICC: regs 105 and 107.
- The split-league stages 134, 147 and 155.
- Regs 4, 115, 133, 135, 136, 141, 148, 151, 156, 159, 172 and 175: +0x2FC or w304 only.

### 20.2 BuildSeason call structure (read 2026-11-22)

`Competition_Season_EventDriver` `0x141314FC0` fires the day-181 events (keys 0 and 3, and key 14 with day −1; `read_creation_tables` already selects them) and calls `BuildSeason` once. The ML path then runs:
1. `Competition_Season_RunMLSteps` `0x141367290`. Each event key is a step:
   - 0/1 `YearTurnStepA` `0x141366380`; 2/3 `Dec31StepA` `0x1413664D0`; 4 `Dec31StepB`; 5 `0x141366200`; 6/7 Reg106; 8 Reg108; 9 Reg56; 10–13 `YearTurnStepB`.
   - It collects the step object's regulation ids, then calls `Competition_Season_FillEntrantLists` `0x14135BFF0`. That function resets each list and rebuilds it from the stored entrants.
   - At creation only steps 0 and 3 run. They are the July switch's steps: `FilterLeaguesByConfederation`, then `StoreLeagueEntrants`, then the next-list redraw and the cups.
   - Two creation-specific branches:
     - the step object's byte +0x32, passed to the confederation filter as a flag (a first-season flag: guess);
     - the 2020-only call of `Competition_Season_YearRoutine` for the ICC (regs 0x69 / 0x6B without w304 bit 8).
2. `Competition_Season_BuildFixturesAndEnter` `0x1413AC170` for each id. It builds by kind: league rounds, knockout pairings, groups.
3. `Competition_Season_ScheduleMatches` `0x141350B40` for each id: round-slot array to day table, with the kick-off and venue draws.
4. `Player_UpdateDerivedState` `0x1415234E0` on every player, when an event key in 10–13 fired or an id's +0x230 is 1. A likely source of the player +0xF0..+0x10C changes (guess; not read).
5. Event key 0: `thunk_FUN_144AF18E0(4)`, unread.

### 20.3 Reuse

The host already runs this path for the 1 July season switch and the 1 January build, and the C2 audit covers it:
- `run_season_build`, `season_lists` and `refile_regulation` (season_build.cpp);
- `competition_rules`, `fixtures`, `group_draw`, `knockout_draw`, `continental_next`, `filing`;
- `pick_match_slot` and the venue pick.

Fixture generation, filing, dates and the continental slot picks exist. What does not exist is the list source at creation. The host's July rules derive lists from the finished season's tables and results. At creation there is no finished season:
- league lists stay in setup order (14 of 15 unchanged);
- cup and super-cup lists come from what the step functions read at creation (entry lists and file order: guess, to be read);
- CL, EL and qualifiers come from the slot tables with the club ranking.

So K6 is mostly a creation list source plus a driver. The fixture, filing and draw machinery is reused, and no second season generator is needed.

### 20.4 Dependencies

- **Random seed:**
  - BuildSeason draws: cup shuffles and pots, the user league order, CL/EL pots, the kick-off and venue draws.
  - The 26 lists that differ between probe 57 and probe 52 run 1 are such draws.
  - The generator state at BuildSeason entry was not captured (probe 52 has it only at Run entry, and setup steps draw in between).
- **User club:** `Competition_Season_OrderUserLeague` (the user's league is shuffled), and the user division swap (K8, runs before).
- **Selected league and calendar:** creation date 2020-07-01 (the August-start case). A January-start career (Vasco) takes another path (J1, open).
- **National teams:** the ICC and the regulations with +0x230 == 1 sort by the national ranking. That ranking is still dump-sourced (K4 national squads).
- **Career date:** the 2020-only ICC routine.

### 20.5 Verification

**Exact against probe 57 without new data** (none of these draws):
- which regulations are touched;
- list sets for leagues and seeded lists;
- round counts (w300 19–24);
- +0x88 round lists and the round-slot array structure;
- record counts per regulation;
- match pairings for leagues whose order is fixed.

**Exact only with the generator state** (draw-dependent):
- cup and pot orders, the user league order;
- kick-off times, venues, and dates where a draw picks them.

**Behavioural otherwise:** set equality, structure, counts, date ranges, the 26 run-variant lists checked as sets.

**Proposed probe 58 (one new career, about 20 minutes):**
- the generator state at BuildSeason entry (dd of the state pointer);
- one EditData dump at BuildSeason's return;
- a draw-site log inside BuildSeason only (armed at entry, cleared at return; the drawprobe run13 pattern).

This makes K6 exactly checkable, including draws, and separates BuildSeason from anything that runs before the first DayDriver.

### 20.6 Proposed sequence

| step | content | size |
|---|---|---|
| K6a | Reassign the provenance of events, event_first, renewal and next_entrants to their real (earlier) owners. Driver skeleton `season_creation.{h,cpp}`: event keys, then the touched regulation ids, with an exact check of the touched set and round counts against probe 57. | small |
| K6b | Creation list source: read YearTurnStepA, Dec31StepA, StoreLeagueEntrants and the cup and super-cup builders on their creation branch (+0x32), then port. Check list sets against probe 57, and orders where no draw is involved. | medium-large |
| K6c | Fixtures and filing through the existing `refile_regulation`, `knockout_draw`, `group_draw` and `filing`. Check record counts, pairings, rounds and the round-slot array against probe 57. Dates and kick-offs exact after probe 58. | medium |
| K6d | Draw-exact replay with probe 58's generator state. Lists, kick-offs and venues equal the first-day dump. | medium |
| K6e | Decide on the unmodelled regions (player +0xF0..+0x10C, team +0x2EC block, +0x178951C records, regulation +0x2FC/+0x88): model them only if the day loop reads them. The C2 audit passes without them today. | read first |

Module split: before K6 adds callers, move the list rules and `refile_regulation` out of season_build.cpp (640 lines) into `season_lists.cpp` and `season_refile.cpp`. Nothing new goes into season_build.cpp or day_competitions.cpp (1,120 lines). C2 baselines: the July and January builds keep their code paths. The creation branch is a separate entry point. If a shared rule must change for fidelity, it changes behind a flag with its own test, and the C2 tests must stay green.

**Acceptance (K6 complete):**
- `construct_world` takes `matches`, `day_matches` and the post-build regulation fields from K6, with provenance Files.
- Against probe 57's first-day dump: everything draw-free is exact. With probe 58's generator state, the full fixture table and day table are exact.
- Probe 52 is used only as a second career (sets and structure).
- The C2 and audit ctests are unchanged.

## 21. Probe 58 result (2026-11-22)

Probe 58 confirms the section 20 scope without material change (FINDINGS 2026-11-22, probe 58):
- **BuildSeason's return is the K6 boundary.** It equals the first DayDriver except one date word, +0x1789478. That word is set after the return, so it belongs to K8 (date and calendar).
- **The draw sequence is replayable.** All 12,804 draws can be replayed from S0 (`806e1199 bfa39692 791e7938 75ffed30`). They are kick-off and venue picks (12,414), team shuffles (382), the user-league order (1) and 7 `Next` calls. K6d can be exact.
- **Probe 58 is K6's reference.** Its BuildSeason-entry dump is K6's exact input, and its return dump the exact output with the matching S0. Probe 57 becomes a second career for structural checks: the deterministic part (regulations, rounds, dates, day table) equals probe 58's.
- **Setup draws between Run and BuildSeason** (player contract year, age adjustment and growth) differ between runs. They are K3/K7 and do not affect K6's input regulation state.

## 22. K6a (2026-11-22)

- **Split, no behaviour change.** `season_build.cpp` (640 lines) is now three files plus an internal header:
  - `season_refile.cpp`: the shared helpers and `refile_regulation`;
  - `season_lists.cpp`: the list rules, `fill_order` and `draw_lists`;
  - `season_build.cpp`: the July and January drivers, `free_include_key` and the World Cup qualifiers;
  - `season_detail.h`: the shared helpers, internal only.
  - `season_build.h` and its callers are unchanged. `day_competitions.cpp` is untouched.
- **Creation driver, first piece.** `season_creation.{h,cpp}` holds `creation_build_regs`: the include-table entries of the fired event keys, in table order. `MlTables::include_table` keeps that order.
  - At creation the fired keys are 0 and 3 (probe 58's logged key vector); the July switch adds key 14 (regs 1, 58, 103).
  - Against probe 58's logged include vector: 91 of 91 ids in order (ctest `season_creation`).
- **Provenance.** `calendar.events`, `calendar.event_first`, `renewal.*` and `competition.next_entrants` are now owned by "setup (writer not traced)", no longer by K6. They are already final at BuildSeason entry.
- **Ownership pass (after K6a, read-only).** Trace the writers of those fields, plus `squad_meter` and +0x1789478 (the date word set after BuildSeason returns), and assign each a stage.
- **Next, K6b.** The creation list source: what FillEntrantLists stores for each of the 91 regulations, read from YearTurnStepA and Dec31StepA on their creation branch. It is checked against probe 58's return dump before any fixtures. The July rules' `draw_lists` already covers the draw kinds probe 58 logged (user-league order, cup pots, reg 2 shuffle), so its reuse is the first hypothesis to test.

## 23. K6b, creation entrant lists (2026-11-22)

**Result.** `src/game/ml/creation_entrants.{h,cpp}` builds every list the creation BuildSeason stores before FillEntrantLists. It replays the entrant phase's draws from S0. Against probes 58 and 59 (two Arsenal careers with different generator states), ctest `creation_entrants` shows:
- 60 of 60 lists equal in membership and order on each probe.
- Probe 59: the 60 StoreEntrants calls in the same order.
- On both probes, the generator state after the entrant phase equals the logged state of the first fixture draw. Every entrant draw is accounted for: 390 draws on probe 58.

**Source, by family** (read 2026-11-22; probe 59's StoreEntrants log names each list's writer). The mechanism is the July builder's own code on its creation branch, not a different system. No list comes from results.

| family | writer | rule | membership | order |
|---|---|---|---|---|
| leagues (21 incl. split stages) | StoreLeagueEntrants | the setup (K5b) list; the user's league through OrderUserLeague; a split league's period-12 stage takes its list | exact | exact (draw replayed) |
| national cups (13) | 0x141364370 via the league/cup pairs | the league's list, then the division below (+0x7E); reserve sides out | exact | exact (key sort + DrawPots replayed) |
| Copa Argentina (59) | 0x141363B00 | no reg 30 results: the user's clubs, then the rest by club rank, at most 24 | exact | exact |
| super cups (11) | 0x14135C980 | the regulation's own entry key, two places, reversed in +0x300 mode 2 (reg 87) | exact | exact |
| reg 7 | 0x141360B20 | entry key 25 in key order (the holders at creation) | exact | exact |
| regs 3, 2, 5 and the 8 ties of reg 2 | BuildByKind (types 0, 1, 2) | see below | exact | exact (reg 2 shuffle replayed) |
| ICC 105, 107 | YearRoutine → DrawRegulation69Pool | entry key 116 pool, user first, shuffled; eligible clubs fill 8; shuffle; deal by association | exact | exact |

**Regs 3, 2 and 5 rule.**
1. Each UEFA league (+0x304 top bits 01, periods 1/6/11, table order) is incomplete, so Helper57470 applies. The league takes its country's slot-row count for the type (table 0x1434F1FA0). It takes clubs from its own entrants, in tiers: entry key 23, then 24, then the rest (24 first for the EL), each tier by club rank. Placed clubs are skipped. A holder in the league can add one place.
2. The holders from reg 7 come next (Helper571C0).
3. Then the kind-0x45 pool by club rank (Helper55750): first the clubs with +0x420 bit 25, then all.
4. The list is cut to 24, 16 or 40.

**Two rules found along the way.**
- **Zones.** A step builds only the leagues, cups and super cups whose country zone equals its event key's zone. Key 0 is Europe. Key 3 covers Argentina (area 17) and area 20. This is why the calendar-year CONMEBOL leagues (29, 51, 67, 119) are not built in July.
- **No runtime objects.** BuildSeason creates a fresh step object. Probe 59 dumped the runtime competition block (owner +0x78) at BuildSeason entry, and it holds no objects. So every "results" path is inactive: Flag90750 is false, and there are no winners from regs 4 and 6.

**Not stored here.** Reg 1 (Club World Cup, [103] at return) is not written by RunMLSteps (probe 59). It is K6c's to trace.

**Shortcuts: unverified mechanisms, not proven rules.** None changes probes 58/59; each is marked `shortcut:` in the code. The port's behaviour on these branches is a stand-in. It is exact only because vanilla data never reaches them. The "exact" in `db/seeds/ports` means exact output on probes 58/59, not a complete port.
- The association limit (Helper53890) and the drop of clubs whose association has a league (FUN_1413540D0) in the pool fill.
- The user-club skip with EditData +0x17893F4 clear (set in both probes).
- Reg 7's UEFA filter and club-rank fill.
- The super cups' source check and fix-ups.
- ICC eligibility: zone 3 countries not read; in a UEFA league stands in.

Edited-entry tests pin four rules: key 25 order, the mode-2 reversal, the key tiers, and league plus division below. A probe with an edited CompetitionEntry would exercise the unported branches.

**World and provenance.**
- `Team::pool_first` (+0x420 bit 25) comes from Team.bin bit 675. This is confirmed: `Pesdb_LoadTeams` copies dword 0x15 bit 3 into +0x420 bit 25, and it holds on 659 of 659 teams on probes 52, 58 and 59. `build_teams` sets it, so it has Files provenance with no dump copy.
- It stays out of `world_state` (no change to the C2 baselines).
- `MlTables` gains `key_zone` and `area_zone` from the exe.
- `competition::draw_reg69_pool` takes an optional eligibility predicate; its existing callers are unchanged.

**Next: K6c.** File these lists through the existing refile and fixture code and match the 6,345 records and 69 days. Also trace reg 1's writer.

**K6b checks before K6c (2026-11-22).**
- Full ctest: 84 of 84 passed; naming 869 of 869 with 0 gaps.
- The five-season seed-0 audit metrics, state TSV and log are byte-identical to the C2 baseline (`private-reference/remediation/audit5_c2.tsv`, `state5_c2.tsv`, `audit5_c2.log`). The July and January paths are unchanged.
- RNG parity covers the entrant phase only: probe 58's first 390 of 12,804 draws, up to the first fixture draw. The fixture, venue and scheduling draws are K6c/K6d.
- After the K6b push, local HEAD and GitHub `master` both resolved to `3a4dcc9`.

## 24. K6c, the creation BuildSeason's fixtures (2026-11-22)

**Result.** `run_creation_build` (`src/game/ml/season_creation.{h,cpp}`) runs the whole creation BuildSeason on the BuildSeason-entry World. Against the return dumps of probes 58 and 59 (ctest `season_creation`):
- **Records:** all 6,345 equal, field by field: record index, regulation, round, date, home, away, rules, hour, minute, night and venue.
- **Days:** the day table is equal on all 365 day rows (69 days with matches).
- **Regulation words:** all four words equal on 199 of 199 regulations. These include the round count (+0x300 bits 19-24), the entrant count (+0x308 bits 16-22) and the mode bit (+0x304 bit 8).
- **Lists:** 73 of 73 live team lists equal; `regs`, `reg2_teams` and `league_keys` equal.
- **Generator:** it ends at the logged S1 on both probes. Every one of the 12,804 draws is reproduced in order, so K6d's exact-replay goal is met for these two careers.

**No new fixture generator.** The fixtures, dates and filing draws are the July build's `refile_regulation`, unchanged. The creation path adds only:
- the step's entry list;
- FillEntrantLists' reset and set (`ResetRegulation` zeroes the round count; `SetEntrants` sets the list, its count and +0x304 bit 8 from the store's mode);
- the round count after filing;
- reg 1's holder.

**Reg 1 (Club World Cup).** Its writer is the relocated 0x144AF18E0, BuildSeason's last call (thunk argument 4, run when key 0 fired). It appends reg 7's first club. It was read by decompile only and never emulated or run.

**Rules fitted, not read (probable; both read in K6d, section 25):**
- **Entry order.** The step's entry order is the stored regulations in store order, then the include ids nothing stored. Only this order gives the game's record indices on both probes; the include order does not. The step object's constructor (0x1413514B0) and how the include vector reaches it are not read.
- **Venue.** A record's venue word is 0 where no venue draw wrote it, because creation starts from empty record memory. The July build's records keep −1 for unset, and that is unchanged.

**Not K6c.**
- Day row 365 is not a day. It overlaps calendar state that changes in BuildSeason (year, day), so it is K8.
- The round slot array (+0xD65F64), the regulations' round indices (+0x88) and the player and team regions are not in the World; they stay K6e.

**Next.**
- K6d: re-scope. Exact replay is reached on two careers; what remains is the entry-order rule (read the step constructor) and a career with another user club.
- K6e: the derived state.
- An end-to-end run on the constructed (hybrid) World: probe 58's return from files plus K5b, instead of the entry dump.

## 25. K6d, mechanisms and the constructed World (2026-11-22)

K6d was re-scoped after K6c (review 2026-11-22). Exact replay was already reached on probes 58 and 59, so K6d's job became: read the two fitted rules, run the build on the constructed World, and test a career with another user club. Items 1, 2 and 4 are done offline. Item 3 needs a new probe (see the end of this section).

**1. Processing order: read, now confirmed by code.** The fitted rule of section 24 ("stored regulations in store order, then the include ids nothing stored") was half right:
- `Competition_SeasonStep_Init` (0x1413514B0) builds the step with an empty entry vector at +0x18.
- `Competition_Season_StoreEntrants` (0x14135B8E0) appends a 0x30-byte entry the first time it stores a regulation, and only overwrites the list and mode after that.
- `Competition_Season_RunMLSteps` (0x141367290) copies that vector, in order, to BuildSeason's id list. FillEntrantLists, BuildFixturesAndEnter and ScheduleMatches all walk it in that order.
- So the step's order is StoreEntrants' first-store order. Nothing appends the unstored include ids.
- The six regulations the fitted tail used to reach (135, 136, 148, 156, 172, 175: the period 13 and 14 stages of the split leagues 134, 147 and 155) are reset and cleared by `FilterLeaguesByConfederation` (0x141365C50). It resets and clears every league-type regulation of the zone whose period is not 1, 6 or 11 (mask 0x842), outside the step.
- Port: `CreationEntrants::cleared` lists them; `run_creation_build` resets and clears them, and its entries are exactly the store order. Probes 58 and 59 stay exact in every field. Without the clear, those six keep +0x304 bit 8, which the dumps show cleared.

**2. Venue: read, confirmed.**
- `Competition_Calendar_FileMatchOnDay` (0x141350290) writes the venue word (+0x12) only when `Competition_Match_VenueNeeded` is true.
- `Competition_MatchTable_AllocFree` writes only the index. The emit functions (EmitLeague, EmitTie) write only +4 and the sides.
- The record clear (0x140AF1ED0, named `Competition_MatchRecord_Clear`) zeroes all 0x254 bytes before setting its template, so +0x12 is 0.
- All 13,000 free records of probes 58 and 59 at BuildSeason entry hold that template, with venue 0.
- So 0 is the original value for a record without a venue draw. The host's `Match::venue` defaults to −1 everywhere. Changing that default would move the C2 baselines, so only the creation build sets 0 (recorded as a shortcut in the code).

**4. The constructed World: exact on probe 58** (ctest `creation_constructed`).
- Setup: `construct_world` (club 101, base = probe 58's BuildSeason-entry dump), then `run_creation_build` from S0, compared with probe 58's return dump.
- Result: all 6,345 records equal in every field, day rows 0 to 364 equal, 199 of 199 regulation words, 73 of 73 lists, and the generator ends at S1.
- Constructed inputs that differ from the entry dump: player.team0, loans and post_draw (K3), team.roster (104 teams) and team.slots (233 teams) (K4), and the declared stand-ins. None changes the build's output on this career. That is observed only; it is not shown for other careers.
- Sensitivity: reversing the constructed club ranking changes the lists, so the build reads constructed state.
- Dump-sourced inputs the build still reads:
  - `calendar.year` (`season_date`; owner K8);
  - the generator state S0, from the probe log (the setup draws before BuildSeason; owner K7).
- The match and day tables are dump-sourced but empty at BuildSeason entry. No reference value is substituted anywhere.

**Proven versus observed.**
- Read from code: the step order, the reset and clear of the other-period leagues, the venue default, and reg 1's writer.
- Exact only on the two probes (one club, Arsenal): every entrant rule of section 23 marked probable there, and the insensitivity of the build to the K3/K4 input gaps.

**3. Another user club: probe 60, exact.**
- **Setup:** a fresh career with club 139 of the Argentine league (reg 30, zone 3), default settings, captured with probe 59's scripts. Logged: S0, S1, 12,809 draws (the Arsenal careers: 12,804), and the StoreEntrants log.
- **Branches exercised for the first time on real data:**
  - OrderUserLeague on a non-European league;
  - the user-first Copa Argentina list (reg 59);
  - the ICC draw with a non-UEFA user club;
  - the step order on another career.
- **K6b** (ctest `creation_entrants`): 60 of 60 stored lists equal in membership and order, the store order equal, and the generator equal at the first fixture draw.
- **K6c** (ctest `season_creation`): 6,345 of 6,345 records equal in every field, day rows 0 to 364 equal, 199 of 199 regulation words, 73 of 73 lists, `regs`, `reg2_teams`, `league_keys` and `entry_keys` equal, and the generator ends at S1.
- **Constructed World** (ctest `creation_constructed`, club 139): the output is the same exact result.
- **New input gap (not a build dependency).** The population's user-region inputs (`platform::CareerUser`) default to Arsenal's (the section 12 shortcut). So on this career 32 newface players swap states 2 and 3, and 28 special-club players swap states 2 and 4. Their fame, wage and the user's wage budget follow (`dev.state`, `player.wage`, `player.f13c`, `player.w13c_other`, `finance.wage`). The build does not read them. Owner: K1. The fix is to read the region inputs' file sources; no reference values are substituted.

**K6d status.** Done.
- **Read from code:** the step order, the other-period league clear, the venue default, and reg 1's writer.
- **Exact on three careers (two clubs, two zones), not proven in general:** the K6b entrant rules, and the build's insensitivity to the K1/K3/K4 input gaps.
- **Still open (owners):**
  - `calendar.year` and S0 as dump or probe inputs (K8, K7);
  - day row 365 (K8);
  - the round slot array and player and team regions (K6e);
  - the user-region inputs (K1);
  - the host-wide venue default (a C2 rebaseline decision).

## 26. K1 correction: the user-region inputs (2026-11-22)

**Defect.** The player collection's user-region inputs (`platform::CareerUser`) were Arsenal's defaults, a section 12 shortcut. On probe 60 (Argentine club 139) this gave 32 newface players and 28 special-club players the wrong state nibble, and their fame and wage followed.

**Mechanism (read).**
- The user club's setter (`ML_UserClub_Set`, 0x140ADFAC0) stores the user league regulation at EditData +0x1789400. It uses `Competition_Team_GetLeagueRegulation` (0x141510280) in mode 0, which is `Competition_Team_FirstLeagueRegulation` (0x141510160): the first regulation in table order whose period is 1, 6, 11 or 49 and whose live list holds the club.
- The special clubs (0x141267790) take that regulation's +0x300 bits 25-28 (9 when there is none).
- The newface collection (0x141265080) takes its confederation group (`Competition_Regulation_ConfederationGroup`, 0x141511070, through the +0x76 parent when set: 0 or 2 -> 2, 1 -> 0, 3 -> 5, 5 -> 1, 6 -> 4, else 6). Groups 0-3 give that list state 3; any other group gives list 0.

**Port.** `ml::user_region` (`career_population.cpp`), called by `construct_world` on the load-time table before the player files are built.

**Evidence.**
- The rule's user league equals EditData +0x1789400 on probe 58 (17) and probe 60 (30).
- The state nibble, fame, wage and `w13c` are equal for all 17,289 players on both careers (ctest `creation_constructed`). The Arsenal careers (probes 52, 53/54, 57, 58, 59) are unchanged (`construct_world`, `career_players`).
- Groups 2, 4, 5 and 6, the parent step and the no-league case are unit-tested only (`career_population`).

**Coverage.**
- Tested on real data: confederation groups 0 (Europe) and 1 (South America).
- Read from code but untested on any career: groups 2, 4, 5, 6 (the other confederations) and the +0x76 parent step.

**Not covered.**
- The reserve-pair flag (0x141571BA0, 0x1415719D0): when the user club and its reserve side (team +0x62C) are both in regulation 19 or 80, no newface list gets state 3. No vanilla team has +0x628 or +0x62C, so it is unreachable on vanilla data. A modded database that adds reserve sides (team +0x62C) in regulation 19 or 80 would get wrong newface states. It is recorded as a `shortcut:` for S1.
- `finance.wage` on probe 60 is 438,838 in the dump and 421,375 constructed, while the transfer budget is equal. That is the starting-budget rule's wage sum, not the population. It is not traced. S1 priority P0; owner: the finance and budget constructor (`ml::career_starting_budgets`), not K1.


## 27. K6e, the creation build's derived EditData state (2026-11-22)

**Scope (read first, agreed 2026-11-22).** The build writes these regions, which the World does not model:
- A: the regulations' round index lists (+0x88);
- B: the round fixture records (+0xD65F64);
- C: each team's competition list (+0x2EC);
- D: the player block +0xF0..+0x10C;
- E: 32 entered-competition lists (+0x178951C);
- F: calendar words from +0x1642A50 (K8).

All except F come from fixture filing and `Competition_Season_OnCompetitionEntered` (0x1413AC310). `Player_UpdateDerivedState` does not run at creation: it needs event keys 10-13, or an include regulation with +0x230 == 1. That pass belongs to the July path.

**Approach.** Derive each region from the World and compare it with the return dumps. If the derivation is exact, the World already holds the information and no new state is stored. C2 is unaffected, because `world_state` is unchanged.

**A and B: exact, read from code** (`ml::fixture_records`, ctest `fixture_records`).
- Mechanism:
  - `Competition_FixtureRecord_Allocate` takes the first free record and appends to +0x88.
  - Leagues (EmitLeague) take one entry per pair, with the match id at +8.
  - Knockouts (EmitTie) take the entry at the tie's bracket position (a `tie` field added to `competition::KnockoutMatch`), with the id by leg.
  - `Competition_Knockout_LinkRounds` links entry i to entry i >> 1 of the next round that has it, and back at +0x18 or +0x1C by i's parity.
- Result: on probes 58, 59 and 60, all 2,000 records are equal byte for byte (725 used: 636 league, 89 knockout) and all 199 +0x88 lists are equal.
- Not ported: LinkRounds' round-1 branch, which writes bye clubs from the team list. It has no effect on the three probes.

**C and E: exact, read from code** (`ml::team_competitions`, `ml::entered_competitions`, checked in ctest `season_creation`).
- Mechanism:
  - `run_creation_build` now reports the `OnCompetitionEntered` calls in order (`CreationBuildReport::entered`): bit-8 regulations of types 2, 5 and 6 always, and types 1 and 3 when filed. "A builder with no record fails" is probable.
  - C adds the regulation to each listed team, under the condition `0x141548510`.
  - E adds it to 32 identical lists.
- Result: on probes 58, 59 and 60, 659 of 659 teams' lists are equal (including the unchanged bytes of each 0x14 entry) and 32 of 32 entered lists. Making the condition always true breaks 16 teams, so the test catches it.
- Not ported: `0x14134A540` (copies the +0x2EE byte between split-league stages), which is zero at creation.

**D: read, documented, not ported.**
- Mechanism: `Competition_Players_RegisterForCompetition` (0x141342050) gives each player of the entrant clubs' rosters (or every player when +0x230 == 1) an entry in 15 per-competition u32 slots at +0xF0. The slot holds the regulation id, bits 22-24 (a limit from +0x2F4: 5, 3, 4 or 2) and bits 25-26. Guess: the yellow-card suspension state.
- Why not ported: the host models no per-competition discipline, and nothing in its day loop reads +0xF0.
- Helpers not read: `0x141341080`, `0x141341490`, `0x141341600`, `0x1415483E0`.
- Owner: the discipline subsystem, recorded in the S1 inventory.

**F** stays K8 (calendar state).

**Result.** Every EditData region the creation build writes is now exact against three careers, read and checked (A, B, C, E); assigned to K8 (F); or documented and assigned (D). The derived lists are computed, not stored, so they must be recomputed if a later stage needs them natively.

## 28. S1 shortcut inventory (2026-11-22, for review)

**What this is.** Every unresolved shortcut, fitted rule, placeholder and dump dependency, grouped by the game mechanism behind it, so one root cause is investigated once. Sources:
- the 104 `shortcut:` markers in `src/` and `tests/`;
- the port rows that are not exact (39 behavioural, 1 free) or that list unported branches (31);
- the constructor's stand-in and dump-sourced fields;
- the open items of sections 23 to 27.

Nothing was changed while building this inventory.

**Priorities:**
- P0: known incorrect behaviour, a state mismatch, or a critical dump dependency.
- P1: a behaviour-affecting approximation or an unverified original mechanism.
- P2: a harmless difference, unreachable on vanilla data, or optional compatibility.

**Status words:**
- *open*: work is needed;
- *assign*: the item belongs to K7 or K8, and only its dependency is recorded here;
- *keep*: it already matches the game or is unreachable;
- *resolved*: only the marker remains;
- *separate track*: compatibility work, kept apart from fidelity.

**Counts by group and priority:**

| Group | P0 | P1 | P2 |
|---|---|---|---|
| G1 constructor setup | 5 | 14 | 8 |
| G2 creation regulations | 0 | 2 | 4 |
| G3 creation build | 0 | 11 | 6 |
| G4 day loop | 0 | 33 | 8 |
| G5 season switch | 1 | 3 | 1 |
| G6 loader | 0 | 0 | 2 |
| G7 tools | 0 | 0 | 18 |
| G8 compatibility | 0 | 0 | 3 |

**Checklist:**

| Group | Pri | Where | Item | Owner | Offline | Status / resolution |
|---|---|---|---|---|---|---|
| G1 constructor setup | P0 | `calendar.events, event_first, renewal.*, next_entrants` | dump-sourced; writers not traced | setup (owner not assigned) | yes | **traced 2026-11-22**: renewal.* and next_entrants are runtime initial values (code-derived, resolved); events and event_first come from Calendar_FillEventSlots 0x1412E8480 -> 0x141575A90 (assign K8) |
| G1 constructor setup | P0 | `calendar.year/date/day, finance.*, user_history` | dump-sourced in the constructed World | K8 | yes | assign K8 |
| G1 constructor setup | P0 | `finance.wage (probe 60)` | starting wage budget 421,375 vs 438,838 (transfer budget equal) | finance/budget constructor | yes | **resolved 2026-11-22** (code-derived): Finance_InitBudgets' squad read; ml::budget_squad on the constructed World; exact on probes 52 (3 careers), 58, 60 |
| G1 constructor setup | P0 | `generator state S0` | the BuildSeason generator state comes from the probe log | K7 (setup draws before BuildSeason) | yes | assign K7 |
| G1 constructor setup | P0 | `stand-ins (construct_world)` | player morale, contract year/month, growth, age_adj, f14a, f148, club164, dev phase/bucket/progress/user_club | K7 (setup draws) | yes (read) / generator needs S0 | assign K7 |
| G1 constructor setup | P1 | `ranking.nation` | dump-sourced (rule ported, strengths need national squads) | K4 national squads | yes | open |
| G1 constructor setup | P1 | `squad_meter` | dump-sourced | K7 | yes | assign K7 |
| G1 constructor setup | P1 | `src/game/ml/career_budgets.h:41` | budget squad from user clubs of probe 52 only | K2 budgets | yes | **resolved 2026-11-22**: replaced by the read rule (ml::budget_squad over the setup World); marker removed |
| G1 constructor setup | P1 | `src/game/ml/career_formations.cpp` `remove_and_repair` | mode-1 rebuild not read (132 of 137 XIs) | K4 formations | yes | **ported 2026-11-23** (`match::repair_lineup_slots`, mode-aware scoring and variant rule): probe 63 4 of 4 natively (40 of 40), probe 52 loss repairs 137 of 137 XIs and full maps, C2 identical. Open: the in-season `squad.h` refill (Step B, changes C2), the availability clause `MatchSim_PlayerUnavailable` (read 2026-11-24: the suspension check of the discipline block for a real match; no effect at creation or repairs, match id 0xFFFF; waits for the discipline subsystem), the role bytes (+0x248..+0x251) set by Lineup_FinaliseA/B (read 2026-11-24, port deferred to the match engine: needs skill fields in the World), the AddPlayer mode-1 path (kind-3 record; **creation step ported 2026-11-24**, user club 101 full map exact, probe 52 553 of 555; in-season roster_add rebuild assigned to S1b by decision 2026-11-24, with its own exe-derived port and divergence audit, moves C2). Roles: assign match engine; not implemented |
| G1 constructor setup | P1 | `src/game/ml/career_formations.h:43` | +0x1795D25 calendar flag taken as true | K8 calendar | yes | assign K8 (calendar-type read) |
| G1 constructor setup | P1 | `src/game/ml/career_squads.cpp:65` | loan end moved to the half-year close (fit 144 of 145) | K3 squads | yes | **writer identified 2026-11-23 (probe 61)**: MLSetup_NormalizeLoanEnds 0x141574A20, rule 145 of 145 with the dump contracts; port blocked on the setup's contract remap (file contracts: 118 of 145; constructor contracts are a K7 placeholder) |
| G1 constructor setup | P1 | `src/game/ml/career_teams.cpp:51` | stadium id 0 becomes 29 | K2 teams | yes | **resolved 2026-11-23**: ported (platform::stadium_list, ml::team_stadium); team.stadium 659 of 659; code-derived |
| G1 constructor setup | P1 | `src/game/ml/venue_table.cpp:13` | available-stadium set not read | K5a venue | yes | **resolved 2026-11-23**: construct_world passes the data_st_list.bin set (53 stadiums); 52 of 52 venue rows kept on vanilla |
| G1 constructor setup | P1 | `src/platform/pc/career_files.cpp:68` | extra-team branch, order within a key, no team-variant ranking | K3 population | yes | **partly resolved 2026-11-22**: the 0x12 branch read (port is code-derived); 0x13/0x14 and default branches open (no captured career uses them) |
| G1 constructor setup | P1 | `src/platform/pc/career_files.cpp:89` | deleted set = PlayerDeleteList.bin only | K3 population | yes | partly resolved 2026-11-23: layout read (u32 ids +0x153E4, u16 count +0x33CF4; the list un-deletes ids); probe 61 contents = Player.bin minus PlayerDeleteList.bin (no effect on vanilla); **writer read 2026-11-24**: SystemData_SeenPlayers_Append 0x1414E2DD0 appends (players not deleted) plus roster members to a system-save list kept over the install's life; no vanilla deleted id is on a roster, so the port equals a fresh save; reading the system save stays open (P2: edited data, older saves) |
| G1 constructor setup | P1 | `src/platform/pc/construct_world.cpp:94` | creation date fixed to 2020-07-01 (August start) | K8 calendar | yes | assign K8: the user league calendar type |
| G1 constructor setup | P1 | `src/platform/pc/team_keys.cpp` `ml_club_records` | vanilla club order inferred from dumps | K2 teams | yes | **replaced 2026-11-23** by `ml::club_record_order` (`regulation_setup.cpp`): MapAllTeams lists then the club extra keys, base-id skip; 555 of 555 on probe 23 (club_ranking), C2 identical. Still a shortcut: the user club's own MapTeam call when no league holds it, the +0x1789468 skip and the variant ranking; assign K9 (section 31, probe 62) |
| G1 constructor setup | P1 | `src/platform/pc/team_keys.cpp:16` | ML team set = Team.bin minus 10 teams (from a dump) | K2 teams | yes | **ported 2026-11-24**: platform::ml_team_records (club_record_order over the 16 keys, then 4971 and 5129) gives the 659 teams and drops the 10 exclusions by itself; the dump list is removed; user-absent step not exercised: assign K9 (section 31) |
| G1 constructor setup | P1 | `team.roster / team.slots / player loans` | K3/K4 gaps: 104 rosters, 233 slot maps, 2 loans differ from the dump | K3/K4 | yes | **explained 2026-11-24**: the 2 residual players (61470 dropped, 117642 end moved) are MLSetup_NormalizeLoanEnds on the remapped contracts; assign K7 with the loan-end port ; the 104 non-club rosters wait for the national squad pick (K4, not ported); club maps are 553 of 555 on probe 52 |
| G1 constructor setup | P2 | `src/engine/formats/pesdb/pesdb.h:67` | team class bits chosen among candidates | K2 teams | yes | resolved 2026-11-22 (Pesdb_LoadTeams read, e6aac57): remove the stale marker |
| G1 constructor setup | P2 | `src/game/competition/club_ranking.h:130` | heap fallback not verified | K2 ranking | yes | open |
| G1 constructor setup | P2 | `src/game/ml/career_population.h:71` | reserve-pair newface flag | K1 population | yes (needs +0x62C in team data) | open (vanilla unreachable; matters for modded reserve sides) |
| G1 constructor setup | P2 | `src/game/ml/career_teams.h:53` | own_fake_slots = 1 as in every dump | K2 teams | yes | open: read the +0x1789466 writer |
| G1 constructor setup | P2 | `src/game/ml/career_values.h:55` | std::pow for the value exponent (unreached at creation) | K2 values | yes | open: identify the run-time function |
| G1 constructor setup | P2 | `src/game/ml/initial_budgets.h:22` | squads under 16 | K2 budgets | yes | keep (reads heap past the array; never seen) |
| G1 constructor setup | P2 | `src/platform/pc/career_files.cpp:157` | competition-to-key map via the kick-off table (equal on vanilla) | K5a entry keys | yes | open: read 0x1414CB030 |
| G1 constructor setup | P2 | `src/platform/pc/career_files.cpp:74` | special clubs are exe immediates written as constants | K3 population | yes | open: read 0x141264F70 |
| G2 creation regulations | P1 | `src/game/competition/season_select.h:32` | year bump skips on LastBumpDate | K6a include vector | yes | **resolved 2026-11-24** (code-derived): the global is Date_Invalid (year 0xFFFF), set only by a static initializer; the compare is implied by the year test, so the port is exact; marker removed |
| G2 creation regulations | P1 | `src/game/ml/regulation_table.h:32` | w300 bits 0-15 = 0x16 taken from a dump | K5a regulation table | yes | **resolved 2026-11-24** (code-derived): the word is the ball id set by Pesdb_LoadBalls 0x1414F0710 (last BallCondition.bin row of condition 0x1A, ball 22 on vanilla); ported as ml::regulation_ball; no-0x1A fallback approximate (P2, modded data) |
| G2 creation regulations | P2 | `src/game/competition/fixtures.h:136` | table index >= 300 blank, parent cycle | competition library | yes | keep (matches the game) |
| G2 creation regulations | P2 | `src/game/competition/season_select.h:38` | two runtime-only conditions | K6a include vector | yes | open (no shipped row needs it) |
| G2 creation regulations | P2 | `src/game/ml/regulation_setup.cpp:39` | SetTeamAt not read | K5b | yes | open: read SetTeamAt (no vanilla list exceeds 48) |
| G2 creation regulations | P2 | `src/game/ml/regulation_table.cpp:126` | child of a missing main skipped | K5a regulation table | yes | keep (the game crashes on that input) |
| G3 creation build | P1 | `calendar day row 365` | overlaps calendar state changed in BuildSeason | K8 | yes | assign K8 |
| G3 creation build | P1 | `src/game/competition/fixtures.h:117` | knockout override lists, double byes, final rules | competition library | yes | **reclassified P2 2026-11-24**: no Master League creation regulation reaches them (58 entered regulations exact on probes 58-60); open for other modes and edited data |
| G3 creation build | P1 | `src/game/competition/league_order.h:63` | pre-sorts not ported | competition library | yes | **reclassified P2 2026-11-24**: the Master League path (game kind 9) is the value-descending sort, which creation_entrants and season_lists run before draw_pots; regulation 0x30 and the pot_sort_kind sorts are other modes |
| G3 creation build | P1 | `src/game/competition/league_order.h:72` | team-rating key supplied by the caller | competition library | yes | **resolved for ML 2026-11-24**: the ML callers supply season_team_keys (best-11 rating); the library keeps the key as a parameter |
| G3 creation build | P1 | `src/game/ml/creation_entrants.cpp:123` | Helper54510 user-club skip flag | K6b entrants | yes (read); verification needs an edited capture | assign K9 (section 31): Original Lineup branch only (flag written by MenuModeStartType_ApplyChoice 0x140B88380; FINDINGS 2026-11-23) |
| G3 creation build | P1 | `src/game/ml/creation_entrants.cpp:139` | association limit and league-association drop | K6b entrants | yes (read); verification needs an edited capture | reclassified P2 (modded data): data-fixed, not triggered on three careers |
| G3 creation build | P1 | `src/game/ml/creation_entrants.cpp:213` | super-cup source check and fix-ups | K6b entrants | yes (read); verification needs an edited capture | reclassified P2 (modded data): data-fixed, every key club present |
| G3 creation build | P1 | `src/game/ml/creation_entrants.cpp:224` | reg 7 filters and fill | K6b entrants | yes (read); verification needs an edited capture | UEFA filter data-fixed (P2); user skip and rank fill: assign K9 (section 31), Original Lineup branch only |
| G3 creation build | P1 | `src/game/ml/creation_entrants.cpp:248` | ICC eligibility zone 3 not read | K6b entrants | yes | **resolved 2026-11-23** (code-derived): IccEligible ported; zone-3 path unexercised |
| G3 creation build | P1 | `src/game/ml/season_creation.cpp:67` | Match::venue defaults to -1 outside creation (game: 0) | day loop records | yes | **resolved 2026-11-24** (approved C2 change; section 30): default 0 host-wide, creation loop removed |
| G3 creation build | P1 | `user_region groups 2, 4, 5, 6` | read and unit-tested, no career reference | K1 population | needs a career dump of another confederation | open (verification only) |
| G3 creation build | P2 | `"a builder with no record fails"` | OnCompetitionEntered for types 1/3 only when records were filed | K6e | yes | **resolved 2026-11-23** (code-derived): builders succeed when the regulation exists; special group builders and the override path not read |
| G3 creation build | P2 | `LinkRounds round-1 bye branch, 0x14134A540 split byte` | not ported, no effect at creation | K6e | yes | open |
| G3 creation build | P2 | `player +0xF0 discipline block` | read in part, not ported (host has no per-competition discipline) | discipline subsystem | yes | open (unscheduled) |
| G3 creation build | P2 | `src/game/competition/fixtures.h:89` | 16-entry / 13000-record overflow | competition library | yes | open (no shipped league hits it) |
| G3 creation build | P2 | `src/game/competition/league_order.h:35` | record walk for pool clubs | competition library | yes | open |
| G3 creation build | P2 | `src/game/competition/league_order.h:52` | xorshift path only (other RNG in modes 0/1) | competition library | yes | open |
| G4 day loop | P1 | `Player_UpdateDerivedState (July path)` | runs for keys 10-13; check its port on the July path | season switch | yes | open: verify |
| G4 day loop | P1 | `behavioural ports (39) and roster_add (free)` | see db/seeds/ports fidelity column; transfers are approximate by decision | per row | mostly | open: rank per row inside G4/G5 |
| G4 day loop | P1 | `src/game/competition/fixtures.h:95` | group builder not read | competition library | yes | open: read 0x1413F3C30 / 0x1413F40F0 |
| G4 day loop | P1 | `src/game/competition/knockout_draw.h:29` | places from the input order | competition library | yes | open: needs the group standings (simulated groups) |
| G4 day loop | P1 | `src/game/competition/reg106_pick.h:8` | eligibility taken as true; user league kind 5 branch | competition library | read only (relocated) | open: read FUN_1415774C0 |
| G4 day loop | P1 | `src/game/ml/competition_rules.cpp:324` | final leg rule from the date list | competition rules | yes | open: evaluate IsSingleLegRound from the row |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:199` | European-place replacement in the playoff not ported | day competitions | yes | open |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:279` | season-end draws not read | day competitions | yes | open: read the season-end draws |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:284` | next-round draws only for regs 4 and 6 | day competitions | yes | open: read DrawByRegulation |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:353` | restored draw keeps the input order; reg 7 holder from the loaded list | day competitions | yes | open |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:797` | association key and user-qualification branch | day competitions | yes | open: read the association key and the user-qualification branch |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:871` | reg 2 draws without the list | day competitions | yes | open: needs the season chain |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:95` | period-12 split leagues on the day loop | day competitions | yes | open: port FUN_141343D70 |
| G4 day loop | P1 | `src/game/ml/day_competitions.cpp:987` | mode-0x14 branch and unrecorded cup final | day competitions | yes | open |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:144` | window +0x1789474 not read | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:176` | substitutes not tracked | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:199` | CPU stored starters stand for played entries | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:224` | draw order per roster, opponent squad untouched | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:256` | final XI stands for played entries | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:267` | stored XI plays 90 minutes | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:304` | one draw, effect not modelled | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:317` | draw only, effect not read | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:409` | window start and user match squads ignored | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:437` | gate byte +0x1787A4E taken as set | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:472` | draw only | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:547` | settlement: item 0 scaling, pending expense, loanee wages | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:55` | one-sample rule | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:604` | appearance count rule unverified | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.cpp:637` | star/named side term taken as 1.0 | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P1 | `src/game/ml/ml_day.h:18` | no injuries from matches, stamina loss, form or results kept | match engine | partly | assign: match engine (milestone 11) |
| G4 day loop | P1 | `src/game/ml/user_finance.cpp:192` | key 5 rows and the tier id list | finance | yes | open: read FUN_140EC2F00 |
| G4 day loop | P1 | `src/game/ml/user_finance.cpp:221` | prize window not modelled | finance | yes | open: model the window and +0x230 filter |
| G4 day loop | P1 | `src/game/team/condition_boost.h:32` | trait-10 branch unmodelled | day loop | yes | open: read the trait-10 branch |
| G4 day loop | P2 | `src/game/competition/group_draw.h:40` | super cup without a champion | competition library | yes | open |
| G4 day loop | P2 | `src/game/competition/match_sim.h:52` | leg-1 special case | match sim | read only (relocated, never run) | open: read 0x144ADC450 |
| G4 day loop | P2 | `src/game/ml/competition_rules.cpp:101` | rows past the first not read | competition rules | yes | open (unreachable with 3+ clubs) |
| G4 day loop | P2 | `src/game/ml/day_competitions.cpp:1027` | pick uses the step-start state | day competitions | yes | open |
| G4 day loop | P2 | `src/game/ml/day_competitions.cpp:466` | creation day of the CL groups assumed | day competitions | yes | open |
| G4 day loop | P2 | `src/game/ml/ml_day.cpp:191` | interim post-match write | day loop (ml_day) | yes | open (moves C2; needs approval per change) |
| G4 day loop | P2 | `src/game/ml/player_event.cpp:32` | heap-sort fallback as stable_sort | player events | yes | keep (unreachable under 127) |
| G4 day loop | P2 | `src/game/team/dev_sample.h:5` | user flag passed instead of a handle compare | day loop | yes | open |
| G5 season switch | P0 | `src/game/ml/winter_switch.cpp:56` | winter switch draws, user club untouched, contracts unchanged | winter switch | yes | assign S1b (decision 2026-11-24): the winter switch draws are not the game's; not implemented |
| G5 season switch | P1 | `src/game/ml/continental_next.cpp:27` | incomplete league gives its stored list | continental lists | yes | open: port FUN_141546C70 branch |
| G5 season switch | P1 | `src/game/ml/season_lists.cpp:192` | split group stage not filed by the day driver | season lists | yes | open: port Competition_Playoff_BuildSplit |
| G5 season switch | P1 | `src/game/ml/season_switch.cpp:375` | contract month from other players of the club | K8 calendar | yes | assign K8 (league calendar) |
| G5 season switch | P2 | `src/game/competition/worldcup_draw.h:9` | rating sort for non-ML kinds | competition library | yes | keep (other game kinds only) |
| G6 loader | P2 | `src/engine/formats/pesdb/pesdb.cpp:227` | string slot length from the next language | pesdb | yes | open |
| G6 loader | P2 | `src/platform/pc/editdata.cpp:364` | first leg = previous match record | loader | yes | open: read 0x141510B30 |
| G7 tools | P2 | `src/platform/group_cli.cpp:185` | any league of the area, not only its first. | CLI harness | yes | open (probe replay CLIs; the ml path supersedes them) |
| G7 tools | P2 | `src/platform/group_cli.cpp:325` | group counts from the list size (reg 8: ties of 2, reg 15: 4 groups per half, reg 9: group | CLI harness | yes | open (probe replay CLIs; the ml path supersedes them) |
| G7 tools | P2 | `src/platform/season_cli.cpp:114` | association = Team.bin country; the game keys league clubs by their league's country (cont | CLI harness | yes | open (probe replay CLIs; the ml path supersedes them) |
| G7 tools | P2 | `src/platform/season_cli.cpp:122` | draws of unported code (reg 105/107 pool step plus 7 unattributed draws) are skipped by co | CLI harness | yes | open (probe replay CLIs; the ml path supersedes them) |
| G7 tools | P2 | `src/tools/analysis/contdraw24.py:11` | Team_InvalidHandle compared by value, real compare is id+index fields FUN_1414cdbe0: leagu | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/contdraw24.py:48` | edit dump ends before the reg count at +0xD0BCF4; stop at id 0 | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/day37.py:102` | the game compares the player's team with the user's team handle | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/days38.py:118` | assumes no later match in the span changes that stamina again. | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/days38.py:84` | recovers over the whole span to the next dump (probe 38 span 3 fits 2 or 3 days), upgrade  | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/events33.py:9` | the rating fallback (no flagged bench player) is approximated by the first bench player. | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/groupdraw27.py:10` | Team_InvalidHandle compared by value, real compare is id+index fields | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/groupdraw27.py:33` | edit dump ends before the reg count at +0xD0BCF4; stop at id 0 | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/matchday36.py:141` | first leg = the previous match record (id - 1), as in probe 36 | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/analysis/msvcsort.py:63` | heap path not emulated exactly (only reached on pathological inputs); fall back to stable  | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/ghidra_apply_names.py:13` | names removed from the db stay in the project; recreate the clone to drop them. | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/ghidra_apply_names.py:14` | struct fields (fields table) are not applied as Ghidra types; do it when a struct is neede | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/save_crypt.py:29` | random.seed() drops leading zero words, which changes init_by_array; never seen | tools | yes | open (analysis scripts only; no game behaviour) |
| G7 tools | P2 | `src/tools/sigs.py:24` | functions with a duplicate body get no signature; anchor them through a unique caller when | tools | yes | open (analysis scripts only; no game behaviour) |
| G8 compatibility | P2 | `src/engine/vfs/vfs.h:24` | DpFileList.bin not parsed | compatibility | yes | separate track |
| G8 compatibility | P2 | `src/engine/vfs/vfs.h:26` | Data folder archives only | compatibility | yes | separate track (LiveCPK / sider) |
| G8 compatibility | P2 | `src/platform/pc/exe_tables.h:76` | tables at the pinned build only | compatibility | yes | separate track (other exe builds) |

**Proposed implementation order (for approval; no shortcut code changes until approved):**
1. **P0, constructor and offline, no C2 effect.**
   - The probe 60 wage budget (finance/budget constructor).
   - Trace the writers of `calendar.events`, `event_first`, `renewal.*` and `next_entrants`, and assign their owners.
   - The winter switch draws (`winter_switch.cpp`; this moves C2, so it comes with a baseline proposal).
2. **P0 dependencies, recorded only.** The stand-ins and S0 (K7), and calendar, finance and user history (K8). They are implemented in K7 and K8, not S1.
3. **P1, constructor rules read but not ported, or fitted:**
   - team map and club order (`team_keys.cpp`);
   - the loan-end step;
   - the formations' mode 1;
   - the stadium 0 -> 29 fallback;
   - the regulation owner word;
   - the available-stadium set;
   - the extra-team branch.

   All offline, checked against probes 52-60.
4. **P1, creation-build branches** (`creation_entrants.cpp`: user-club skip, association limit, super-cup checks, reg 7 filters, ICC zone 3). Read offline. Verification needs one edited-entry capture (one VM probe covering all five).
5. **P1, day loop and season switch** (`ml_day.cpp`, `day_competitions.cpp`, `user_finance.cpp`, `continental_next.cpp`, `season_lists.cpp`, the host-wide venue default). Each one moves C2, so each comes with its evidence, the before/after diffs and a baseline proposal for your approval. Grouped by mechanism:
   - the duty window +0x1789474 and the user-match squads (5 markers);
   - played entries and substitutes (4);
   - the settlement items (2);
   - competition progressions (10).
6. **P2:** the rest, plus the stale marker at `pesdb.h:67` (resolved in e6aac57).

Compatibility (other exe builds, DpFileList, LiveCPK and sider overrides) stays a separate track.

## 29. Combined VM probe plan (final for review, 2026-11-22; not run)

One VM session, one fresh career (probe 61). It settles the S1a questions that offline analysis could not close.
- **Career setup:** a user club that is a key-25 holder (102 or 103, the CL/EL holders of every vanilla career), with the ML setting behind option 9 set to its non-default choice (see risk R1). Vanilla data, no edits.
- **What this covers:** group 4's two vanilla-reachable branches, (a) the user-club skip in the UEFA lists and (d) reg 7's user skip and rank fill, in the same career as the 3A-3D captures.
- **Deferred:** the branches only modified data can reach ((b) the association limit and league-association drop, (c) the super-cup checks and fix-ups) need an edited CompetitionEntry. They are reclassified P2 (modded data) and left for a later run.

**Staged hardware breakpoints** (four debug registers, armed from the ld:imm32 hook and re-armed on thread creation, as probes 58-60):

| Phase | DR0 | DR1 | DR2 | DR3 |
|---|---|---|---|---|
| 0: boot | exec Pesdb_LoadTeams 0x1414F5120 | exec Stadium_BuildAvailableSet 0x1414FEB50 | exec Competition_MLSetup_Run 0x141267040 | exec BuildSeason 0x1413156E0 |
| 1: from Pesdb_LoadTeams entry | write, team slot 0 handle (EditData + 0xADF4BC) | (one-shot, then free) | unchanged | unchanged |
| 2: from MLSetup_Run entry | unchanged | write, player record 3363 +0x16C (117642; EditData + 0x138160) | exec Team_AutoSelectLineup 0x1414FF0E0, user handle only | unchanged |
| 3: BuildSeason entry | cleared | cleared | cleared | final dumps, then cleared |

**Captures and checks:**

1. **Team table (3A).**
   - Capture:
     - at every stage hook, the owner's +0x48 pointer (the EditData identity), the count +0xD0BCEC and slot 0's handle;
     - full table dumps (750 x 0x690) at Pesdb_LoadTeams return (a one-shot bp on the return address), at MLSetup_Run entry and at BuildSeason entry;
     - every DR0 hit: caller, `kb 8`, value before and after (capped at 64, never re-armed).
   - Check, offline:
     - the writer's decompile gives a rule reproducing, on probes 58-60, the 659 retained ids, their order and slots 659-668 empty;
     - the 10 dropped ids are traced through the stage dumps (moved, parked or cleared);
     - the result is compared with `team_keys.cpp`'s inferred order.
2. **Loan end (3B).**
   - Capture: every DR1 hit, with caller, `kb 8`, the old and new value and the player record's +0x138, +0x148, +0x14C and +0x160.
   - Check: the writer's rule reproduces all 145 loan ends of probes 58 and 60 (no special case), before it replaces `career_squads.cpp`'s half-year fit.
3. **Lineup rebuild (3B).**
   - Capture: at each DR2 hit for the user handle, the team record (0x690, including roster +0x14C and slots +0x220), the 40 slot bytes, the mode argument and the roster's player records' rating fields. Then a one-shot bp on the return address dumps the same after.
   - Check: an offline oracle replay of the mode-1 path from the captured input reproduces the output; then 137 of 137 probe 52 XIs.
4. **System data (3C, 3D).**
   - Capture, at BuildSeason entry:
     - `!heap -x` on the owner's +0x50 pointer (its allocation size);
     - a dump of that full size;
     - its first 0x40 bytes (vtable, identity).
   - Check: the allocation covers +0x3FCCE, +0x153E4 and +0x33CF4. The owner word equals the 0x16 the regulation table assumes. The deleted-list ids, applied to the population, keep 17,289 of 17,289 (no change expected on vanilla).
5. **Stadium availability (3D).**
   - Capture, at the DR1 hit in phase 0: the loader object (`rcx`, 0x100 bytes), the resource object (`poi(rcx)`, 0x100 bytes, including any name or path field), and its buffer (size at +0x48, data at +0x50).
   - Check: the resource identified offline (file name, format). The rule ported, with 659 of 659 team stadiums and 52 of 52 venue ids still exact. The venue-table item is closed by the same evidence.
6. **Group 4 (a)/(d).**
   - Capture: probe 59's StoreEntrants log and the BuildSeason entry and return dumps, S0 and S1.
   - Check: K6b and K6c exact on this career (60 lists, records, words, generator), and EditData +0x17893F4 logged at MLSetup_Run entry (expected clear).

**Risks:**
- **R1. Resolved offline (2026-11-23).** The "option 9" setting is the start type: Club Team Lineup (flag 1) or Master League Original Lineup (flag 0); see FINDINGS 2026-11-23. Original Lineup brings unported branches (division move-down, loan drop, generated squad), so the career-setup choice above is open for review.
- **R2. A table swap or bulk copy (memcpy or rep movs) is caught by the data watchpoint only if it writes slot 0.** The stage dumps and owner-pointer logs catch any swap that misses it. If the owner pointer changes, the script re-arms DR0/DR1 on the new EditData and logs it.
- **R3. Pesdb_LoadTeams may run before the ld:imm32 hook can arm DR0.** Mitigation: the stage dumps still give the before and after; the writer is then located by a second run with DR0 armed from MLSetup_Run entry only.
- **R4. Team_AutoSelectLineup runs often**, about 659 times in setup and before each match. The user-handle filter keeps the log small, and the dump is limited to the first two hits.
- **R5. Probe-design rules:** no files rewritten while running, no `;` in `$$` comments, `.catch` around dumps, `tasklist` checked before the start.

Approval needed before any VM time.

**Result (probe 61, run 2026-11-23; FINDINGS 2026-11-23):** Club Team Lineup, club 102. Creation build exact on the constructed World. 3A writer identified (rebuild from the setup vector; positions 0-479 confirmed, 480-658 not read). 3B loan-end writer identified, rule 145 of 145 on three careers. 3D stadium source identified, rule 659 of 659. 3C owner word 0x16 confirmed, deleted-list layout open. 3B lineup mode 1 not captured (filter bug). No constructor change until reviewed.


## 30. S1a completion criteria and closure (2026-11-24)

**Scope of S1a.** S1a is the standard constructor: a Club Team Lineup career (EditData +0x17893F4 = 1) on vanilla data, built natively from the game files and the pinned exe up to BuildSeason. Its work list is the P0 and P1 rows of section 28 in groups G1 to G3, plus the venue default (G3) and the winter switch draws (G5) that section 28 step 1 and 5 named.

**Completion criteria.** S1a closes when every one of those rows is in one of these states, and the gates hold:
1. *resolved*: ported from the read code (code-derived), with its check named in the row; or
2. *keep / reclassified P2*: the row records why the standard constructor does not reach it on vanilla data; or
3. *assigned*: the row names the milestone that owns it (K7, K8, K9, S1b, the match engine, the discipline subsystem) and the dependency that blocks it. An assigned row is **not implemented**. Its shortcut marker stays in the code until that milestone ports it.

Gates, all required at closure:
- full ctest with PES_DATA and PES_PRIVATE set: every test passes;
- `check_names`: 0 gaps;
- the C2 five-season audit: byte-identical to the recorded baseline, or changed only by an approved change whose before/after diff is recorded (as the venue default below);
- the creation build on the constructed World: exact on probes 58, 59 and 60 (ctest `creation_constructed` and the probe 60 test).

**Status at closure (2026-11-24): S1a closed.** All criteria hold. Resolved in S1a: the team set and club order, the regulation owner word, the year-bump date, the stadium fallback and available set, the budget squad and probe 60 wage, the formations' mode 1 and the user-club add path at creation, the deleted-list writer, ICC eligibility, the competition-library rows (P2 or resolved for ML), and the venue default (below).

**Venue default (approved 2026-11-24, conditional on the exe).** `Match::venue` now defaults to 0 host-wide; the creation-only loop is removed. Evidence (FINDINGS 2026-11-22, confirmed): `Competition_MatchRecord_Clear` 0x140AF1ED0 zeroes the record, `Competition_Calendar_FileMatchOnDay` writes +0x12 only when `Competition_Match_VenueNeeded` holds, and all 13,000 free records of probes 58 and 59 hold 0. Semantics: no host code reads `venue` except the state writer and the world diff, so the change can move only the serialized state. Regression check (C2 five seasons): metrics byte-identical; state differs only in the `matches` hashes (19 checkpoints, and the `all` hash that includes them). Divergence check: the old code with an unset venue (−1) saved as 0 gives a state file byte-identical to the new run, so the default is the only change. The C2 state baseline is updated to the new run; the previous files are kept as `*_c2_pre_venue0.tsv` (private-reference/remediation).

**Deferred, explicitly not implemented** (each row in section 28 names the owner):

| Item | Owner | Blocking dependency |
|---|---|---|
| Captain and set-piece roles (record +0x248..+0x251, Lineup_FinaliseA/B) | match engine | skill fields in the World; no host consumer yet |
| Two probe 52 slot maps (players 61470, 117642) | K7 | **resolved 2026-11-25** (section 32): equal to the dump |
| Loan-end rule (career_squads.cpp half-year fit) | K7 | **resolved 2026-11-25**: the fit is deleted; MLSetup_NormalizeLoanEnds ported |
| Stand-ins, generator state S0, squad meter | K7 | squad meter **resolved 2026-11-25**; the stand-ins and S0 are reassigned to the constructor-completion programme (section 32) |
| Calendar, finance, user history, events, creation date, +0x1795D25 flag | K8 | the user league calendar type |
| Suspension clause of MatchSim_PlayerUnavailable | discipline subsystem | the +0xF0 discipline block |
| Non-club rosters (104) and ranking.nation | K4 national squads | the national squad pick |
| Winter switch draws | S1b | decision 2026-11-24; moves C2 |
| In-season roster_add rebuild (Team_Squad_AddPlayer modes 3 and 1) | S1b | decision 2026-11-24: its own exe-derived port and divergence audit; moves C2 |
| Original Lineup branch (user-club skips, division move-down, loan drop, generated squad, variant ranking, user-absent MapTeam) | K9 (section 31) | probes 62 and 62b |
| Day-loop and season-switch P1 rows (G4, G5) | S1b | each moves C2; approval per change |

## 31. K9: the Original Lineup constructor (milestone, established 2026-11-24)

**What it is.** The alternative Master League constructor for a career started as Master League Original Lineup (EditData +0x17893F4 = 0, written by `MenuModeStartType_ApplyChoice` 0x140B88380; confirmed by probe 9 and the string read of 2026-11-23). S1a covers only Club Team Lineup; K9 adds the branches only flag 0 reaches. Nothing of K9 is implemented.

**Known branches (read in part):**
- `Competition_MLSetup_SwapUserClubDivision` 0x141262300: moves the user club down a division (the path at 0x14126266D runs only with flag 0; the swap write is `Competition_Regulation_SetTeamAt` 0x1414CA040). The choice of the promoted club is not read.
- The user-club skips: Helper54510 in the UEFA lists (`creation_entrants.cpp:123`) and reg 7's user skip and rank fill (`creation_entrants.cpp:224`).
- The loan drop for loans owned by the user club (not read).
- The generated squad: the fictional default players replacing the user's squad, with `Team_AutoSelectLineup` at creation (not read; the "small budget" claim is a guess from an outside description).
- The club-order shortcuts of `regulation_setup.h`: the user club's own MapTeam call (0x14126C8E3) when no league list holds the club, the extra list's skip of the +0x1789468 team, and the 0x1428BFB30 variant ranking; plus the user-absent step of `ml_team_records`.

**Offline investigation (first step, no VM):**
1. Read SwapUserClubDivision whole: the promoted-club pick, its inputs and any draw.
2. Read the flag-0 branches of `Competition_MLSetup_Run` 0x141267040: the loan drop and the generated-squad builder (player source, ids, attributes, contracts, any draws).
3. Read the budget writer for flag 0 (Finance_InitBudgets inputs).
4. Read the 0x1428BFB30 ranking and the user-absent MapTeam call.
5. List every generator draw the branch adds before BuildSeason, so probe 62 can log S0 and the draw count.
Output: a scope report (read, report scope, then port), with each rule labelled confirmed, probable or guess.

**Probes (VM, after the read):**
- **Probe 62:** a fresh Original Lineup career with a club whose league has a second division (Arsenal, as the earlier captures). Capture as probe 61: S0, S1, the StoreEntrants log, dumps at MLSetup_Run entry, at BuildSeason entry and return, and breakpoints in SwapUserClubDivision and the generated-squad builder.
- **Probe 62b:** an Original Lineup career with a club in a single-division league or one no league list holds, to reach the user-absent MapTeam call and the variant ranking.

**Implementation requirements:**
- A `start_type` input to `construct_world` (Club Team Lineup default); flag 1 output must stay byte-identical (C2 and probes 58-61 unchanged).
- Each branch ported from the read code, with a port row and fidelity.
- Acceptance: on probe 62 (and 62b), the constructed World equals the BuildSeason-entry dump in the fields S1a checks, and the creation build is exact (records, day rows, regulation words, lists, generator S1).
- The rows of section 28 marked "assign K9" close only on that evidence.

## 32. K7 closed (2026-11-25)

**Delivered** (FINDINGS 2026-11-25: K7 stage 3, integration stages 1-4, K7b; `docs/k7-stage3-2026-11-25.md`):
- the contract remap (wage, contract), the loan-end normalisation and the loan returns, in the setup's order;
- the squad meter;
- `Player::home_club`;
- one implementation each of the regulation queries and the dates.

Every constructed field is exact against independent captures. Probe 64 uses its captured seed; probes 52, 58 and 60 use recovered seed words. The executable oracle is exact on every function it ran.

**Gates at closure:**
- ctest 87 of 87 and check_names 0 gaps;
- C2 metrics and log byte-identical; the state baseline was replaced once, for the `player_home_club` component only (approved, structural check recorded);
- creation builds on probes 58 and 60 exact; probe 59 is not in the test set.

**Reassigned to the constructor-completion programme (K4 + K6 + K8; user decision 2026-11-25).** These are the rest of the section 17 K7 row; they are not implemented:
- `dev.phase`, `dev.bucket` and `dev.progress`: the setup's phase pass `MLSetup_DevPhasePass` (0x141329EF0). This includes `PlayerDev_ComputeRecord`, `PlayerDev_NextPhase` and its candidates, the user club's special phases 0x14-0x16 with the 0x16 random pick, the progress byte and the side tables. A VM capture of the generator at the pass is required (option A; the 0x16 pick is not to be omitted).
- `player.morale` (placeholder 55), `growth`, `age_adj`, `f14a`, `f148`, `dev.user_club`: the setup's other steps, not read.
- The generator between the remap and BuildSeason: 19,398 (probe 58) and 19,546 (probe 60) draws after the remap's final state. S0 is still taken from the probe log.
- The seed word's origin: a `construct_world` parameter.

## 33. S1a closed: the standard constructor (2026-11-27)

**Delivered:** a Club Team Lineup career (EditData +0x17893F4 = 1) on vanilla data, built from the game files, the pinned exe and the career settings (`platform::CareerSettings`: club, seed word, coach, budget level, +0x1789466). No field is dump-sourced and no stand-in remains; over an empty base it equals the base-built World in all 106 `compare_worlds` fields on probes 58 and 60 (`creation_constructed_test`, a permanent regression test). Stages: K1-K8 plus the national squads (K4), the creation job, the finance block, the owner-objective reset, morale and the +0x14A byte (FINDINGS 2026-11-26 and 2026-11-27).

**Retained in the inventory** (`docs/constructor-completion-2026-11-25.md`): the K8 verification obligations (coach list order, the pick tables' contents and meaning, the creation job's thread ordering, the job's UI and mode steps, 0x1447E3190, the national captain index 5 at Run entry), the unmodelled persistent state with its downstream verdicts, and the declared inputs.

**Outstanding subsystem, S1b (required, not optional): the owner objectives' day loop.** `MLObjectives_DayStep` (0x14132DC10, from ML_DayStep_Outer): activation of state-0 objectives (condition objects, date gate, the tier's id list), evaluation of active ones to achieved or failed with their news, the 30-day clearing; calendar event 0x19's re-evaluation (0x14132DFB0); and the reward lifecycle the host already pays from the states (`user_finance`, probe 40). Without it a constructed career's objectives stay in state 0 and its owner reward never pays. Needs the 89 x 2 condition classes enumerated and a capture spanning an activation and a result (FINDINGS 2026-11-27).

## 34. K9: Master League Original Lineup (2026-11-28)

**Delivered:** `CareerSettings::club_team_lineup = false` builds an Original Lineup career through the same constructor (no second constructor): the start-type branches sit in the shared stages (`ml/start_type.h`, `ml::creation_dev_pass`, `build_creation_squads`' loan drop, `build_creation_formations`' user rebuild and captain byte, `creation_entrants`' Helper54510 skip) and are selected by the flag, in the setup's order. Probe 62 (Arsenal, default settings) is reproduced exactly from the files and the settings over an empty World: all fields at BuildSeason entry, the finance block, S0, S1 and every BuildSeason output (`original_lineup_test`). Club Team Lineup is unchanged (`creation_constructed_test`, `career_players_test`, `construct_world_test`; gates). Details: FINDINGS 2026-11-28.

**Shared changes both start types run:** the club ranking is rebuilt over the squads RebuildFromList leaves (`platform::rank_career_clubs`; identical over the file squads); the budget inputs are the setup's (`career_budgets_from_files` with `setup_clubs` / `file_clubs`); the special club's records carry the game's state 10 until the start-type step.

**Refused, not guessed** (constructor issues): a user club of kind 0x45/0x46/0x49/0x4B (SwapUserClubDivision's other branches), more than 40 state-3 records (MLSetup_CapState3Players), an Original Lineup user club holding a reg 7 or national super-cup place (the refill rule is unread), an empty special club, a user club without formation positions.

**Verification limits:** one Original Lineup capture (region 1, a league with a division below). The other regions' special clubs and the no-division-below path are unit-tested only. Probe 62b (prepared, `private-reference/probe62b/`, not run) covers both in one career: three breakpoints (MLSetup_Run entry, BuildSeason entry and return) and the same test with `OL_PROBE=62b OL_CLUB=<id>`.

## 35. K9 closed (2026-11-28)

**Delivered:** one constructor builds Master League careers of both start types from the files and the creation settings. Eleven captured careers are exact end to end, with no constructor issue raised: probes 62, 62b, 62e-62i (Original Lineup) and 62j-62l (Club Team Lineup). Each is checked at BuildSeason entry (every field), on the finance block, on S0, on BuildSeason's built fields and on S1. The careers cover:
- July and January starts;
- a league with and without a division below;
- special-kind clubs placed by the creation menu (Alianza Lima, Melbourne Victory);
- super-cup holders;
- the creation-day club pass.

Full ctest 96/96; gates identical to C2 (metrics, log, state). FINDINGS 2026-11-28.

**Residual obligations:** K9-R1 to K9-R9 in `docs/s1b-inventory-2026-11-28.md`. Five are unported club-pass branches; the others are:
- the AFC cup-row fit;
- the state-3 cap;
- three unreachable setup branches;
- super cup 88.

Each still raises a constructor issue when reached, so no career silently takes an unported path.

## 36. S1b commenced (2026-11-28): the daily and seasonal loop

Scope: every daily and seasonal discrepancy of the running career, prioritised in `docs/s1b-inventory-2026-11-28.md` (about 100 rows, tiers P0-a to P2).

Method:
- Rules are read from the executable. Ordinary relocated bodies are read and run in the Unicorn oracle under the classifier's allowlist; unlisted bodies fail closed.
- Each fix is checked at function level in the oracle, then on the connected chain against probe dumps and logs.
- The earliest divergence of the daily generator chain is fixed first, never compensated downstream.

First items (P0-a):
- the MSVC shuffle 0x14475D910;
- the rest of the user-match pass after its Below(100) (0x144AEB2C0, 0x144B2DDC0);
- the scout step's 14-day draw.

`ml_day_replay` gets a continuity check: the first unmatched draw per span without per-block resynchronisation.

Baseline rule: changes that move the C2 gates (D4, T10 and most P0-c/d items) are proposed with their evidence and wait for approval.

## 37. S1b progress (2026-11-29): baseline C3

Merged after approval: D1/D3 (mark branch, youth reset), D2a (phase and bucket after a daily step), C31 (extra-time leg-1 away goals) and C4 (knockout next-round table; the CL and EL finals are bracket fills). The combined five-season audit stays within C2's own season-to-season spread, and no new issue kind appears. Its result is the new baseline, **C3** (FINDINGS 2026-11-29). Later changes that move C3 follow the same approval rule as C2.

Also closed offline:
- K9-R6, the AFC cup row;
- K9-R7, the state-3 cap, ported exactly with an oracle check;
- the review of the `.impdata` fixed-address stores inside allowlisted bodies, found dead by static liveness.

Captures still needed are queued in `docs/vm-capture-queue.md`.

## 38. Stages after S1b: S1c, S1d, S2, UI and ME (user definitions, recorded 2026-11-29)

These were set by the user earlier in S1b. They were not written into this plan at the time; this section records them.

- **S1c: remaining compatibility shortcuts and lower-priority issues.**
  - Scope: the P2 rows of the S1b inventory (26 rows on 2026-11-29) and the `shortcut:` markers in `src/game` (89 on 2026-11-29) that S1b does not close.
  - Every shortcut is either replaced by an executable-derived rule or kept with an explicit reason: unreachable on vanilla data, policy, or no reference.
  - The K9 residuals that stay unreachable (K9-R1..R5, R8, R9) are tracked here too.
  - Each closure carries its evidence. A change that moves the current baseline (C4 on 2026-11-29) waits for approval.
- **S1d: news and narrative systems.**
  - Scope: the game's news posts and narrative events, which the World currently does not model.
  - The only places that touch them now are the owner objectives (MLObjectives_EvaluateActive posts news 0x56 / 0x57 on success or failure; F1 in the S1b inventory) and the message posts already logged by the player-event and retirement handlers.
  - S1d starts with a read-only inventory: news ids, the code that posts them, their triggers and their text resources. It then ports them as data-driven events.
  - Not started on 2026-11-29.

- **S2: architecture and quality audit** (user definition, recorded 2026-11-29). A review of the reconstruction as a codebase, after S1d:
  - layer separation (`src/engine`, `src/game`, `src/platform`; no platform headers or raw game addresses in the portable layers);
  - shared implementations instead of duplicates; ownership and interfaces;
  - test coverage of risky code; the `shortcut:` debt that S1c left with reasons;
  - the modding and resource-override requirements (CLAUDE.md, UI and Modding Architecture).
  - Findings are fixed or tracked; behaviour-moving changes still follow the baseline approval rule.
  - Also, per the guide 18.2a: duplicated CMake compilation, machine-specific defaults, headless build support, five-season idle-user verification, machine-readable progress reporting, `run_audit()` process state, World component ownership.

- **UI: the original user interface** (user definition, recorded 2026-11-29). Guide milestones 9b (first complete original screen), 9c (navigation and input) and 9a (the playable ML management loop through the original menus). Original resources, data-driven layouts and the override/modding requirements. Research has run in parallel since K9 by user instruction (AFP, WFNT, compositor, frame labels; reference screenshots of the main menu and Choose Lineup Type taken 2026-11-29); the stage itself follows S2.
- **ME: the match engine** (user definition, recorded 2026-11-29). Guide milestones 10 (models and animation), 11 (first kick-about), 12 (integrated match logic), with the referee milestones 6 and 7 that gate them. Detailed subsystem planning is required before implementation and is deferred until the ME phase.

Order: S1b, then S1c, then S1d, then S2, then UI, then ME. Independent S1c or S1d research may start whenever S1b work is blocked on captures (user instruction 2026-11-29).

## 39. S1b triage and throughput plan (2026-11-29)

Every inventory row is classified in `docs/s1b-triage-2026-11-29.md` by impact, implementation versus verification, effort, VM need and shared investigation. The rows are grouped into batches B1-B10. Each batch is one investigation, run in an isolated worktree, with focused tests during development and full gates at integration. Thirteen rows were already resolved and are now marked closed with their evidence.

Estimates:
- A functionally complete ML simulation: 8-12 working days.
- Full S1b verification and residual closure: 3-4 weeks in total.
- A playable ML through the original UI: 6-10 weeks after that point, low confidence until the AS3 script layer is scoped.
- S1c: 1-2 weeks. S1d: 1-2 weeks after its inventory. S2: about 1 week.

S1c, S1d and S2 remain tracked in section 38. The S1b P2 rows moved to S1c (batch B9) are listed there.
