# Constructor-completion programme: inventory (2026-11-25)

Goal: a standard Master League constructor (Club Team Lineup) that builds a new career from the installed game files and the pinned exe
alone. No captured career dump, no fitted rule, no unexplained placeholder. The programme joins K4 (national squads), K6 (the match
and day tables in the constructor) and K8 (calendar, finance, user history, setup values, setup draws, the development-phase pass),
user decision 2026-11-25. Milestone ids are kept for traceability; the order below comes from the setup's call order, not the numbers.

Source of the field list: `construct_world_test` on probe 52 (2026-11-25, after K7).
- 103 compared fields: 51 built from the files, 6 derived, 9 stand-ins, 37 dump-sourced.
- Labels: **confirmed**, **probable** and **guess**, as in FINDINGS.

## 1. The setup's order (from `Competition_MLSetup_Run` 0x141267040 and `Competition_MLSetup_BuildRankings` 0x1412695B0, read 2026-11-25)

1. Regulation selection, entry tables, the teams competition, the live table (K5, ported).
2. FUN_141269EF0, then `MLSetup_LoadLoans` (K3, ported), then FUN_141269400 (the regulation word setters, K5b, ported).
3. The user club's `Team_AutoSelectLineup` kind 3 (K4, ported).
4. `Competition_MLSetup_BuildRankings`:
   1. the user league's calendar type and `Calendar_IsAugustStart` (K8);
   2. `MLSetup_PickNationalSquads` (K4, not ported);
   3. `Competition_Ranking_Build` and the national ranking (K5b rule ported, strengths need K4);
   4. FUN_141315E00;
   5. `Calendar_FillEventSlots` 0x1412E8480 (K8);
   6. `ML_UserMatch_Prepare`;
   7. `Competition_MLSetup_SetFame` (K1, ported);
   8. `MLSetup_DevPhasePass` 0x141329EF0 (game kind 9; K8 phase pass);
   9. FUN_141321E30 and thunk FUN_14479E610 (not read);
   10. `MLSetup_RemapContracts` and `MLSetup_NormalizeLoanEnds` (K7, ported);
   11. FUN_1412E2F50, FUN_141328100 (kind 9), the user club handle and fan count (+0x1798AB0, +0x1798B80), FUN_14131D610 (kind 9) or
       FUN_1413269F0 (kind 10), `Club_FanCount_Reader`, FUN_14132E0D0 (kind 9), `ML_Condition_UpdateDay`, FUN_1415869D0 (kind 9) and
       `MLSetup_RebuildLineupsByKind` (not read, except the lineup rebuild, K4).
5. Message plumbing (FUN_140EEEBB0, FUN_140EEECC0, FUN_140EEAC50, FUN_140F16A50).
6. `MLSetup_TransferSteps_Run` 0x140F68300: `MLTransfer_LoanReturns_Run` (K7, ported), then 0x140F0A230 and 0x140F1DEB0 (not read; no
   draw and run before the scouting pass in probe 65b's emulation), then `MLSetup_TransferSteps_Scouting` 0x140F31E50 (**built 2026-11-26**,
   `src/game/scout`: listing bits, squad mixes, the player search's four layer shuffles; exact on probe 65b, emulated and constructed).
7. `Competition_MLSetup_CollectPlayersKind8`, FUN_14126FF30, `Competition_MLSetup_BuildTeams`, `Competition_RegulationTable_RebuildFromList`.
8. Then BuildSeason (K6, ported as `ml::run_creation_build`; exact on probes 58 and 60 from the probe log's S0).

## 2. Dump-sourced fields (37)

| Field group | Count | Writer | Owner | State |
|---|---|---|---|---|
| `match.*` (12 fields), `calendar.day_matches` | 13 | BuildSeason | K6 | **built 2026-11-26** when the career's coach is given: `construct_world` reproduces S0 (probes 52, 58, 60, 65b) and runs `run_creation_build`; exact on probes 52, 58 and 60 (day row 365 overlaps calendar state, K8) |
| `calendar.events`, `calendar.event_first` | 2 | `Calendar_FillEventSlots` -> `Calendar_EventsForDate` 0x141575A90 | K8 | **built 2026-11-25** (`ml/calendar_fill`), exact on probe 52 runs 1 and 3 |
| `calendar.date`, `day`, `year` | 3 | `Competition_MLSetup_BuildRankings` from the user league's calendar type | K8 | **built 2026-11-25**, exact (same probes) |
| `finance.*` (19) | 3 | `MLSetup_ResetOwnerObjectives` 0x14132E0D0 (objectives, flags); `level` is a creation setting | K8 | **built 2026-11-27**: all 19 with the coach and `budget_level` given (objectives from `ml::reset_owner_objectives`, without the coach too); equal on probes 52, 58 and 60 |
| `user_history.size` | 1 | the match table's recorded records (bit 30) | K6 | **built 2026-11-27** with BuildSeason: empty (no recorded record at creation in probes 52, 58, 60) |
| `ranking.nation` | 1 | `Competition_Ranking_Build` over the national squads | K4 | **built 2026-11-27**: `ml::pick_national_squads` then `national_strengths`; all 102 squads (order, numbers, slots, captains) and the ranking equal probe 57; squads equal probes 58, 60 |

Not dump-sourced, but known to differ from the creation boundary:
- `team.roster` and `team.slots` of the 102 national and special teams (K4 pick);
- the regulation fields, which BuildSeason changes after the setup (K6 inside the constructor).

## 3. Stand-ins (9) and placeholders

Every row of this section and the `kOwnFakeSlots` row of section 5 is an explicit unresolved obligation (user decision 2026-11-26). None
may survive the programme silently: each ends either reconstructed from the game's writer, or as a recorded P2/S1a row with evidence. For
a field whose meaning is not established, its semantics and consumers are read first, and only then its permanent representation in the
World is decided.

| Field | Today | Writer (known or likely) | Draws |
|---|---|---|---|
| `dev.phase`, `dev.bucket`, `dev.progress` (+ new `dev.pairs`, `dev.phase_mark`) | **built 2026-11-26** (`ml/dev_pass`): exact on probes 52, 58, 60; whole-pass oracle exact on probe 64 A | `MLSetup_DevPhasePass` | none in Club Team Lineup (the 0x16 pick and the specials are Original Lineup, K9) |
| `player.morale` | 55 (placeholder: the commonest value) | not traced | unknown |
| `player.growth`, `player.age_adj` | **built 2026-11-26** (`ml/career_growth`): exact on probes 52 and 65b | `Player_CreationGrowthWord` (FUN_1412DBE20) | one Below(100) per record |
| user-club training table (+0x1676324 + 0x493EC), its eviction rule, the +0x186A4 words | not in the World; the training draws are consumed exactly | `MLUser_Player_InitTraining`, `MLUser_TrainingTable_Allocate`, `Player_InitWord186A4` | 1,553 (training) |
| `player.f14a`, `player.f148` (the transfer and loan list flags, +0x148 byte 2) | bits 17 and 18 (= f14a bits 1 and 2) **built 2026-11-26** (`scout/club_plan`): 17,289 of 17,289 against probe 65b's emulated setup; the other bits of both words stay stand-ins (their writers are not traced) | `MLSetup_Scouting_MarkListedPlayers` (bits 17, 18) | none |
| the player search's layer lists (agent heap state: four shuffled lists and cursors) | `ConstructedWorld::search_layers`, not in the World | `PlayerSearch_Layer_BuildClubList`; the cursors after the four batches (FUN_140F9C0A0) and whether a save keeps the lists are not established | 550 (the shuffles) |
| `dev.user_club` | not set | not traced (31 players differ: the user squad) | unknown |

## 4. Generator

- `Random_Xorshift128_Init` (0x1415870F0) creates the state with word 0 = `Time_ScaleTicks(Time_ReadCounter())` and Marsaglia's three
  words. So the game's seed word is a clock value, and a constructor input is the faithful model, not a shortcut. **confirmed** (read;
  the only writer of the constants in the code).
- At the remap's entry the state is freshly created (probe 64 A). So the setup frees and re-creates it between the phase pass and the remap.
  The free (0x1415876E0) and the init are reached only indirectly; the static call graph has no edge to either.
- Two generator instances therefore matter: the one the phase pass draws from (its 0x16 pick), and the one from the remap on.
- From the remap's end to BuildSeason's S0 the setup makes 19,398 draws (probe 58, Arsenal) and 19,546 (probe 60, club 139). Their
  consumers are the unread steps of section 1: 4.11, 6 and 7. **confirmed** (the counts, from the recovered seeds).

## 5. Hard-coded setup values and shortcuts in the constructor path

| Item | Where | Owner |
|---|---|---|
| Season start | `ml::creation_contract_setup` | **resolved 2026-11-25**: from the calendar type; `Calendar_IsAugustStart` is protector-transformed, so types 0 and 3 (August) and 1 (January) are taken from captures; types 2 and 4 raise an issue (capture needed) |
| `EditData +0x1795D20` | `ml::user_calendar_type` | **resolved 2026-11-25**: the user league's calendar type, not a setting |
| Calendar events 5, 8, 0xF, 0x11 | `ml::creation_contract_setup` | **resolved 2026-11-25**: from the built calendar |
| Seed word | `construct_world` parameter | correct as an input (section 4); the second instance's seed is also an input |
| +0x1795D25 calendar flag (the formation step's mode) | `career_formations.h` | K8 |
| The user club's formation byte +0x257 taken as 0 | `career_formations.cpp` | K8 / K4 |
| `own_fake_slots` (+0x1789466) = 1 (`kOwnFakeSlots` in `construct_world.cpp`, used by the team slots and the calendar) | `career_teams.h` | K8 obligation: its writer is not read; 1 in every vanilla capture |
| `EditData +0x17893F4` (start type) clear in Helper54510 and the reg-7 fill | `creation_entrants.cpp` | K9 (Original Lineup) |
| `EditData +0x1787B58` = 0x56 ICC branch | `creation_entrants.cpp` | P2 (0xFFFFFFFF in every vanilla probe); keep |
| The 0x12 branch's 11 keys, the special-club immediates, the deleted set | `career_files.cpp` | recorded P2 / S1a rows |
| `Competition_Regulation_SetTeamAt` limit, the season-creation failure cases, Helper53890 and the fix-ups | `regulation_setup.cpp`, `season_creation.cpp`, `creation_entrants.cpp` | recorded S1a rows (unreached on vanilla) |
| The value rule's `pow` | `career_values.h` | the game function is not identified |
| The newface list's state rule | `career_population.h` | recorded |
| `team::build_ml_squads` returns on raw file ends | `compute_team_keys` (season CLI) | tracked shortcut |

### Calendar types supported (2026-11-25)

| League calendar type | Stored at +0x1795D20 | Start | Evidence |
|---|---|---|---|
| 0 | 0 | August (2020-08-01, day 181) | captures (probe 52 run 1, Arsenal; many careers) |
| 1 | 1 | January (2020-01-01, day 0) | capture (probe 52 run 3, Vasco) |
| 3 | 3 | August | capture (probe 60, club 139) |
| 5 | 1 (converted by `Competition_MLSetup_BuildRankings`) | January, as type 1 | read: the conversion, and `Calendar_IsAugustStart` is called with the stored value; type 1's answer from the capture |
| 2, 4 | as is | not established | unreachable on vanilla data (P2); the constructor reports an issue |

`Calendar_IsAugustStart` is protector-transformed and is not read; its answers for 0, 1 and 3 come from the captures (**probable**).

### Development phase: status (2026-11-26)

- Verified functions (oracle, 17,289 captured and 3,000 random records): `ml::next_phase`, `phase_candidates`, `phase_check`,
  `category_score`, `dev_bucket`.
- Club captains (2026-11-26): built. The team load's PlayerAssignment captain (bit 21), kept by `Lineup_FinaliseA`; `Team::captain`
  in the World, maintained by every lineup select and removal (setup and season). Exact for 555 of 555 clubs (probes 52 and 64).
  `ML_UserMatch_Prepare` is not the setup's captain step (its captain writers are game kind 10 only).
- Integrated (2026-11-26): the constructor runs the pass after SetFame and before the remap, with the load's captains. The loan
  returns apply the move rule (`ml::phase_after_move`). Exact: probe 52 all 17,289 records; probes 58 and 60; the game's whole pass
  under emulation on probe 64 A (one stated thunk substitution).
- S1b obligations: the in-season phase reset at the six move and departure sites; the daily sample's mark-0x12 branch; regen
  handling of the pair bytes and the mark; the remaining readers and writers of the new fields (FINDINGS 2026-11-26).
- Moved to K9 (Original Lineup): the 0x14/0x15 specials and the random 0x16 pick (gates 0x14132A71E, 0x14132A8B4).
- National team captains depend on K4; club captains do not, and the phase pass reads only club captains.

### The creation job after MLSetup_Run (2026-11-26)

- Built: `ml/creation_job` (FUN_1412F2EA0's two drawing steps: Finance_InitClub's season figures, the coach pick). The coach (EditData
  +0x17B54D4) is a constructor input. S0 equal to the log on three careers; season_a and season_b equal probe 65b.
- Finance fields built (2026-11-27): `finance.fans`, `finance.rank`, and (with the coach) `finance.season_a` and `finance.season_b`. Equal
  on probes 65b, 52, 58 and 60. The fan count is `Club_FanCount` over the user squad before the loan returns: on probe 60 the squad at
  BuildSeason entry gives 116,392 and the dump holds 116,218, that earlier squad's value. Writer read (later the same day):
  `Competition_MLSetup_BuildRankings` writes it right after FUN_1412E2F50 (confirmed).
- The job's finance block (2026-11-27): `ml::reset_club_finance` (Finance_ResetClubWithBudgets: clear, InitClub, default destinations).
  With the coach, 16 of the 19 finance fields are built and all 19 equal probes 52, 58 and 60. From the base: `level` (a creation
  setting, to be declared as an input like the coach), `objectives` and `objective_flags` (setup writer before TransferSteps, not read).
  Later the same day: the objectives' writer read and ported (`MLSetup_ResetOwnerObjectives`, its definition table's static initializer
  simulated: flags 1 for ids 1..40, 2 for 41..54); `budget_level` is a constructor input; `user_history` is derived empty with the build.
  With coach and level given, the only dump-sourced field left is `ranking.nation` (K4 national squads).
- K4 national squads (2026-11-27): `MLSetup_PickNationalSquads` ported; `ranking.nation` built. With coach and level given, no field of the
  standard constructor is dump-sourced. Open: the national captain index 5 at MLSetup_Run entry (the pick reads the file index after
  RebuildFromList; source not read); +0xF0 discipline entries and team slot 1 not modelled.
- Without a captured career (2026-11-27): `construct_world` over an empty base with club, seed word, coach and budget level equals the
  base-built World in all 106 fields on probes 58 and 60 (S0 and the post-build generator equal). Remaining: the stand-ins (morale, f14a,
  f148, dev.user_club; all built later the same day: `creation_morale`, the load bit and loan flag, the final user roster), club `team.slots` (458 of 555; 555 of 555 later the same day: the load's 40-slot fill), the declared shortcuts and the state with no World field (FINDINGS 2026-11-27).
- Outstanding verification obligations (tracked, not established): the coach component's list order (observed, writer not read); the
  pick tables' contents and meaning (runtime block, not captured after the step); the job's ordering on its own thread (observed on three
  careers, scheduling not read); the rest of the job (UI and mode steps); the 40 player entries at +0x16EE854 and the mirror +0x16ECC28
  (no World field); 0x1447E3190 at the end of Finance_ClearClubBlock (not read).

### Scouting pass: status and open items (2026-11-26)

- Built: `MLSetup_TransferSteps_Scouting` (FUN_140F31E50) in `src/game/scout`: listing bits, squad mixes (`team_mix` state component,
  C2 baseline updated with approval; previous kept as `state5_c2_pre_team_mix.tsv`), the four layer shuffles. Exact on probe 65b,
  emulated and constructed.
- Tracked, not established: the layer lists' cursors after the four batches (FUN_140F9C0A0) and whether a save keeps the lists (agent
  heap state; `ConstructedWorld::search_layers` only); the other bits of `player.f148` and `player.f14a` (stand-ins); the passes
  0x140F0A230 and 0x140F1DEB0 (no draw, not read; their EditData writes not yet diffed).
- S1b behavioural correction (separate, needs independent verification and baseline approval): align the renewal's
  `ml::club_plan_tiers` with `scout::build_club_plan` (the bench grade against the lowest starter at the registered position, or the best
  playable position, not the squad average; an unranked club's tier from the ranking table's first entry, not 0).

## 6. Offline reads, in dependency order

1. **Calendar** (unblocks the window dates, the season start, `calendar.*`):
   - `Calendar_EventsForDate` 0x141575A90 and `Calendar_FillEventSlots`;
   - `Calendar_IsAugustStart` and the user league's calendar type;
   - the writers of `EditData +0x178946C` (season start), `calendar.date/day/year`, +0x1795D20 and +0x1795D25.
2. **Phase pass, the deterministic part:**
   - `PlayerDev_ComputeRecord`, `PlayerDev_NextPhase`, `PlayerDev_PhaseCandidates`, the per-phase check, `FUN_14153E150`, the progress
     byte, the bucket and the two side tables;
   - the second loop for players without a club.
   - Everything except the 0x16 pick's draw value.
3. **The setup's draws after the remap**, to attribute the 19,398 draws: the steps of section 1 at 4.11, 6 and 7. The likely consumers are
   `MLUser_Player_InitTraining` (it draws), growth and age adjustment, the list flags and the transfer passes.
4. **National squads** (K4): `MLSetup_PickNationalSquads` and its draws. It runs before the phase pass, so on the first generator instance.
5. **Finance and user history:** `Finance_UserClubSetup` and the other finance writers, and the user-history writer.
6. **K6 in the constructor:** feed `run_creation_build` the constructor's own generator after item 3, instead of the probe log's S0.

## 7. Captures (to consolidate once the reads above say which values are missing)

One VM session with three careers, each logged the way probe 61 and probe 64 were:
1. An August-start club, default settings (Arsenal, comparable with probes 52, 58 and 64).
2. A January-start club (Vasco da Gama, team 136, or club 139), default settings. It tests the season start and the calendar type.
3. Not needed (2026-11-25): +0x1795D20 is the calendar type, not a setting. The vanilla league regulations have calendar types 0 (26), 1
   (11), 3 (1: reg 30) and 5 (1: reg 52, stored as 1), all covered by captures. Types 2 and 4 are unreachable on vanilla data (P2): no
   league-type regulation lies in a zone-2 area, and the zone table has no zone 4. The constructor still reports an issue for them.

Per career:
- Breakpoints on `Random_Xorshift128_Init` and `Random_Xorshift128_Free`: the caller and the state.
- The generator state at `MLSetup_DevPhasePass` entry (its 0x16 pick) and at `MLSetup_PickNationalSquads` entry.
- Dumps at `MLSetup_Run` entry, at the phase pass's entry and return, at the remap entry, at TransferSteps entry and return, and at
  BuildSeason entry (with S0) and return.
- A per-call-site count of `Random_Xorshift128_Below` (and `_Next`) between the remap and BuildSeason, so the draws can be attributed.

## 8. Acceptance tests (planned)

- `construct_world` with an empty base World builds every field. No field is dump-sourced or a stand-in, except the deliberately
  user-chosen inputs (club, start type, setup options, seed words).
- Against each capture career: every constructed field equals the BuildSeason-entry dump, and the creation build is exact (records, day
  rows, regulation words, lists, generator S1).
- The existing tests stay exact (probes 52, 58, 60, 64) and C2 stays byte-identical, or changes only by approved, recorded changes.

### Unmodelled persistent state: downstream significance (2026-11-27)

Each item judged by its readers in the exe (immediate scans and decompiles), not by the absence of a World field.

| State | Readers found | Verdict |
|---|---|---|
| Owner objective states (+0x1818404, state word) | host `user_finance` reads them; no host code moves them out of 0 | **affects simulation**: on a constructed career the owner reward never pays. States are 0 at BuildSeason entry and at the creation boundary; `MLObjectives_DayStep` (0x14132DC10) activates and evaluates them through 89 x 2 runtime condition objects (FINDINGS 2026-11-27). Not ported: a new day-loop subsystem, needs a decision and a capture. |
| Team slot 1 (+0x130, national team) | national duty stamina | **covered**: the host takes national membership from the national rosters (probe 40 exact); constructed rosters are exact since K4 |
| Finance player entries (+0x16EE854, 40 x 0x34) and total +0x16EF074 | `FUN_1415657D0` (under Finance_AccrueStepIncome) adds the step income per player; MLUser_OnPlayerJoins creates, `FUN_1415660B0` (on leave) clears; two large UI-side functions read | **reports only** (probable): no budget write found from the ledger |
| Finance mirror +0x16ECC28 | Finance_InitClub, one UI-side function | **reports only** (probable) |
| Discipline entries (+0xF0) | lineup availability (suspensions) | **affects real-match lineups** once discipline is modelled; the host has none (match_day.h shortcut). Creation state: the competition ids per confederation |
| Squad numbers (+0x29A) | lineups, display | cosmetic for the quick sim (probable); national numbers are kept beside the World |
| Tactic bytes +0x248..+0x24D | match engine (set pieces, guess) | no quick-sim reader found |
| +0x17B578C table, +0x181953C | only the writer references the absolute offsets | inconclusive (relative readers off +0x17B54D4 not searched) |
| Objective records' other words, records 89..99 | owner-objective evaluators (not read) | inconclusive, tied to the first row |
| Coach pick tables (runtime +0x39A8F8, +0x39A978) | not read | inconclusive (K8 obligation) |
| Search layers (runtime) | the CPU player search | needed if the host's transfer model is replaced by the game's search |
