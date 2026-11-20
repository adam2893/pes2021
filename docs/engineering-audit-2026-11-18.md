# Engineering audit of the C++ reconstruction (2026-11-18)

Audit only. No implementation code was changed for it. Scope: `src/game`, `src/engine`, `src/platform`, `tests/`, `CMakeLists.txt`. Line numbers refer to commit 554063f. (`ml_day.cpp` has since been split: see "Where the code is now" at the end.)

Fidelity levels used below, as in the request:
1. Recovered algorithm (read from the executable).
2. Verified against original-game snapshots or probes.
3. Approximation calibrated on game observations.
4. Our own feature.

## 1. Baseline

| Item | Value |
|---|---|
| Commit | 554063f (master, clean apart from untracked third-party folders) |
| Compiler | Apple clang 17.0.0, C++20 |
| Build type | `Debug` (no `-O`): every timing below is unoptimised |
| Test registration | 60 ctest tests, one `CMakeLists.txt` |
| Full ctest with game data | 60 run: 60 passed, 0 skipped, 0 failed (1,121 s). No test printed a partial-skip message. |
| Full ctest without game data | 28 passed, 32 skipped (exit 77, reported as Skipped), 0 failed. 8 of the 28 passes skipped their game-data part (section 6.2). |
| Deterministic outputs | `ml_audit_test`, five seasons, CPU user, seed 0, start `probe38/edit38_1.bin`: two runs gave byte-identical metrics (5,196 lines, SHA-256 `f45d2369e32d69ebbb56d56c3a9ab695e06225cee6e2ef7821f60a0f7e3c4081`); 936 day steps, 5 switches, end 1 October 2025, 0 family failures. This file is the reference that any orchestration change must reproduce exactly. It covers every generator path of the free run. It does not cover replay-only paths (`on_block`, given lists), which `ml_day_replay` and `ml_consistency` cover. |
| Game-reference comparison | `ml_consistency` with `PES_BUILD=1` (probes 42, 47, 48 season builds): CL/EL lists as recorded in FINDINGS 2026-11-18 (EL 40/40 for probes 42 and 48, 38/40 for probe 47; reg 2 one club wrong in probe 47) |

Baseline artefacts (local only, `private-reference/audit_baseline/`): `ctest_data.xml` / `.txt` (JUnit and console of the data run), `ctest_nodata.txt`, `audit5_cpu_seed0_run1.tsv` and `_run2.tsv` (five-season metrics, identical), `cons_build.txt` (season-build list comparison).

## 2. Measurements

| Measure | Value | External claim |
|---|---|---|
| `src/game/ml/ml_day.cpp` | 3,145 lines | about 3,135: confirmed |
| `run_day` | lines 735 to 2165, 1,431 lines | about 1,400: confirmed |
| Next largest functions | `run_season_switch` 290 (`ml_day.cpp:2389`), `load_ml_world` 220 (`editdata.cpp:130`), `read_ml_tables` 206 (`exe_tables.cpp:231`), `lists_for` 150 (`season_build.cpp:274`), `create_continental_knockout` 119, `settle_user_finance` 112 | |
| All of `src/` (excluding tools) | 12,769 lines; `ml_day.cpp` is 25% of it | |
| `ml_day.h` | 461 lines, includes 16 project headers; included by 21 files | |

## 3. `run_day`: what it holds and whether its size is justified

### 3.1 Responsibilities (in execution order)

| Lines | Section | Level |
|---|---|---|
| 741-762 | block/tap instrumentation, record filing helper | infrastructure |
| 764-878 | 1. CPU matches of the day, skipped user matches (stamina, morale, f13c counter), leg chaining | 1/2 (sim exact on probe 36), user branch 3 |
| 880-888 | next stop day | 2 (probable rule) |
| 890-910 | 2-4. weekly roll, unmodelled draw, development sample, scout draw | 1/2 |
| 912-933 | 5. post-match morale pass | 1/2 |
| 935-1176 | in-season knockout draws, promotion playoffs (England/Spain, Chile, Italy), European play-offs | 1/2/3 mixed |
| 1177-1359 | CL/EL group and knockout stages, World Cup knockout | 1/2 |
| 1360-1509 | next season's Libertadores/AFC, Club World Cup | 2/3 |
| 1510-1678 | playoff finals, fixed brackets, season-end draw, ICC entrants | 1/2 |
| 1679-1787 | 6-8. injury countdown, fatigue injuries, condition pass, boost | 1/2 |
| 1788-1815 | 8b. calendar-year step: winter switch, ageing, winter development, year build | 2/3 |
| 1816-2039 | 9. player-event roll, ICC fixtures, reg 106, reg 108, World Cup qualifiers and groups | 1/2 |
| 2040-2160 | user finance, date advance, winter window, contract expiry, monthly settlement, user morale | 2/3 |

The function is one day of the game's ML step, and its order is the game's (block order confirmed by draw-site logs of probes 38 and 40). That part of the size is justified: the order is the specification. What is not justified is that 25 or so independent systems share one scope. The sections communicate through the `World`, the generator and five locals (`today`, `next_date`, `found`, `days`, the `block`/`file_records` helpers). `club_match` (777, 877) and `user_match_today` (777, 782) are set and never read.

### 3.2 Is event order and generator use explicit and testable?

Mostly, and this is the best-engineered part of the driver:
- `block()` (741-753) with `Tap` (55-64) attributes every draw inside a block to a `BlockReport` (kind, item, bounds). `MlOptions::on_block` lets replay tests resynchronise to a logged state. `ml_day_replay` compares block bounds with game logs.
- **Gap:** five generator users run outside any block, so their draws appear in the global trace but in no `BlockReport`, and `on_block` cannot resynchronise before them:
  - skipped-user-match morale `rng.below(99)` (`ml_day.cpp:824`);
  - `run_winter_switch` (1793);
  - `winter_development` (1796);
  - `run_winter_window_day` (2050).

  Severity: medium. Smallest fix: wrap each in `block(Block::X, ...)` with new `Block` values. This is report-only for the draw count (the `Tap` passes draws through unchanged) but it changes `DayReport::blocks`, so the replay tests' expected block lists must be checked.

### 3.3 Extraction boundaries (if authorised)

Each section can become a free function in its own file with one signature: `void step_X(World&, const MlTables&, DayStep&)`. `DayStep` holds the generator, the report, the options, `today`, `next_date`, `found`, `days` and the `block`/`file_records` helpers. `run_day` then reads as the game's ordered list. Proposed files, keeping order and draws identical:
1. `ml_day_matches.cpp`: section 1 (764-878).
2. `ml_day_knockouts.cpp`: 935-1176, 1287-1359, 1510-1591 (bracket fills and playoffs).
3. `ml_day_continental.cpp`: 1177-1286, 1360-1509 (group stages, next-season lists).
4. `ml_day_calendar.cpp`: 1592-1678, 1832-2039 (event-day competitions).
5. `ml_day_players.cpp`: 1679-1831 (injuries, condition, boost, calendar-year step, player events).
6. `ml_day_finance.cpp`: 2040-2160 (already partly separate).

Proof required for each extraction (one extraction per commit):
- `ml_day_replay` and `ml_consistency` unchanged (they compare draw bounds and world state with game logs and dumps);
- a new determinism check: run `ml_audit_test` five seasons with seed 0 before and after, and require the metrics file to be byte-identical (`cmp`). The audit consumes every generator path the driver has, so any change in order or draw count changes its output. Today this check is manual (the baseline file is in section 1);
- full ctest.

Recommendation: do extraction 1 and 5 first (they are the most edited sections). The rest only when they are next touched. Splitting is a maintainability gain, not a correctness one; it should not displace the defects in section 5.

## 4. Fidelity provenance in the code

Strengths:
- Every exe address in `src/game` is in a comment (164 occurrences, 0 in code). Every address cited in FINDINGS has a seed row (`names_cover_findings`, 0 gaps), and ports have `db/seeds/ports/*.tsv` rows with `port_status` and `fidelity`.
- Comments state evidence next to code ("probe 44, 1,737 of 1,738", "guess: two observations"). `shortcut:` marks 54 known simplifications.

Weaknesses:
- **Vocabulary is not uniform.** `src/game` mixes `exact` (73), `probable` (61), `shortcut:` (54), `guess` (27), `ours` (26), `fitted` (19), `confirmed` (17), `behavioural` (9), `inferred` (5) and `approximate` (4). The request's four levels (and the new "verified game algorithm / matches observed / only ours" wording in FINDINGS) appear in one comment each. A reader cannot grep for "all level-3 code". Smallest fix: a short legend in `docs/` mapping the words to levels 1-4, then use one tag per function header when the function is next edited. No mass edit.
- **Header comments are stale.** `ml_day.h:5-18` lists step 5 as "user-club month pass, unmodelled, hook only" (it is the modelled post-match morale pass, `ml_day.cpp:912`). It also says "ages advance only at the season switch" (they advance on 1 January, `ml_day.cpp:1788`). Severity: low, but these are the first lines a new reader trusts.
- **Approximations embedded in recovered code.** Examples where a level 3 rule sits inside a level 1 or 2 function, so replacing it later means editing the exact code:
  - contract expiry on 1 February "assumed the same" as 1 September (`ml_day.cpp:2058-2071`);
  - the exhibition squad guess (72-87);
  - the user morale fit (2072-2142);
  - the age-weighted retirement model inside `run_season_switch` (2424).

  The transfer model is the counter-example: a separate `pes::transfer::World` built by `transfer_world` (2191) and applied by `apply_deals` (2247). It can be swapped for a port without touching the driver. Recommendation: when one of these approximations is next replaced, give it the same value-in, value-out boundary first.

## 5. State ownership and invariants

### 5.1 Club membership has four representations; only one is maintained (high)

| Field | Meaning | Updated on a move? |
|---|---|---|
| `Team::roster` | player indices | yes (`squad.h` `roster_remove` / `roster_add`) |
| `Team::slots` | formation map, roster index per slot | yes (same helpers) |
| `Team::squad` | raw squad refs from the dump | **never** |
| `Player::team0` (+0x12C) | team of slot 0 | **never** |
| `Player::club164` (+0x164) | owning club | regens only (game behaviour: deals leave it, FINDINGS) |

Concrete defects that follow:
- **`manager_input` (`ml_day.cpp:166-188`)** indexes the stale `squad` refs with `slots`, which `squad.h` now renumbers against the *roster*. After any change to the user's roster (contract expiry at `ml_day.cpp:2068` includes the user club), `squad_by_slot` names the wrong players. That feeds the player-event manager lists (types 8, 9, 13). Replays are unaffected because they do not mutate the user's roster first.
- **`squad_slots` (`renewal.cpp:47-60`)** uses the raw refs whenever their non-null count equals the roster size. A club that lost one player and gained one keeps the same count. Its CPU renewal then walks the departed player and skips the new one, and maps slots through `tm.slots` with squad indices that no longer match. The comment's assumption ("a free run moves players ... without touching the refs") is handled only for count changes.
- **`player_event_candidates` (`ml_day.cpp:157`)** gates on `team0 == user handle`. Players who joined or left the user club keep their old `team0`.

Smallest safe correction: make `roster_remove` / `roster_add` the single path that also invalidates `Team::squad` (clear it; `squad_slots` already falls back to the roster) and sets `team0` for a club move. Rule that protects it: a world invariant check (in `ml_consistency` and the audit) that `squad` is empty or describes `roster` exactly, and that every rostered club player's `team0` is his club. Fix now: it is cheap, and the renewal path runs every season in free runs. Exactness risk: none for replays (they never mutate before the read). Free-run outputs will change, which is the intended effect.

### 5.2 Packed copies kept in sync by hand (medium)

- `Player::morale` and `Player::w13c` bits 18-24; `Player::f13c` and `w13c` bits 6-17. Synced at `ml_day.cpp:773, 821, 2094, 2290, 2628, 2858`, but **not** at `ml_day.cpp:931` (the CPU post-match morale pass increments `morale` only). Nothing reads `w13c` bits 18-24 today, so this is latent.
- The state code is `w13c & 0xF` and also `dev[idx].state`, synced by hand at six sites (2256, 2490, 2630, 2665, 2715, 2854).

Smallest correction: one setter per packed field (`set_morale` already exists at 2290: use it at 931), and an invariant check that `dev.state == (w13c & 0xF)` and `morale == (w13c >> 18 & 0x7F)`. The check comes first, so a regression shows up as a count.

### 5.3 Exhibition sides bypass the squad helpers (medium)

`fill_exhibition_squad` (`ml_day.cpp:84-85`) pushes to `roster` directly and leaves `slots` as loaded. The comment in `squad.h:2` says every roster mutation goes through the helpers, which is not true for this one. The players intentionally stay on their clubs too, so these players are in two rosters. Whether the audit's "players in two rosters" count includes them was not checked. Fix: build the slot map with `set_starters` / `roster_add`, and exclude kind 0x7B from the two-roster invariant explicitly.

### 5.4 Player identity

A player is a record index into `World::players`, with a parallel `World::dev` (abilities, state, presence). The game recycles records for regens, and the model does the same (`run_season_switch`, 2526 onwards). Old `Match::lineup`, `user_history`, `loan_owner`-style references then point at the new person. This matches the game's storage and is acceptable, but nothing documents it. The two-vector design (`players` and `dev` parallel, conversions `to_dev`/`from_dev` at 2172-2182) is the main thing a match engine will have to read. See section 8.

## 6. Tests: how much confidence they give

### 6.1 Registration and skip handling

- 60 tests in `CMakeLists.txt`. 33 have `SKIP_RETURN_CODE 77`, and every one of them is reported as `Skipped` by ctest when the data is missing (checked: the run without data lists exactly 32 skips plus `names_cover_findings`, which ran because the db exists). A skipped game comparison is never counted as a pass by ctest itself.
- `audit_five_seasons` and `audit_idle_one_season` carry the label `audit`; nothing else is labelled. There is no label separating unit tests from game-fidelity tests, so `ctest -L` cannot run "fidelity only" or "fast only".

### 6.2 Tests that pass while skipping their game-reference part (medium)

Without `PES_DATA` / `PES_PRIVATE` these report `Passed` after running only their synthetic part: `season_select` ("replay skipped"), `league_order` ("real-data replays skipped"), `team_rating` and `club_ranking` ("data check skipped"), `injury_countdown` ("probe 39 check skipped"), `ml_italy` ("exe table shapes not checked"), `player_event` (returns 0 at `player_event_test.cpp:396-398`), and `match_sim` (its data block at `match_sim_test.cpp:80` is skipped without a message). On this machine the data is always set, so no result so far was affected. On a machine without the data, "60/60" would overstate what ran. Smallest correction: return 77 from the data branch when nothing game-derived ran, as the others do, or split each into a `_unit` and a `_game` test. Protecting test: a ctest run without data must show these as skipped.

### 6.3 What the passes are evidence of

| Group | Tests | Evidence of |
|---|---|---|
| Exact replays against game logs and dumps (draw bounds, generator state, records) | `match_day` (47/47 probe 36 matches), `ml_day_replay`, `dev_sample`, `weekly_roll`, `condition`, `condition_boost`, `foul_severity`, `fixtures`, `group_draw`, `knockout_draw`, `worldcup_draw`, `league_order`, `season_host`, `groups_host`, `knockouts_host`, `continental_host`, `ml_knockouts`, `ml_libafc`, `ml_continental`, `ml_continental_records`, `ml_continental_next`, `ml_year_build`, `ml_wc_qual`, `ml_finance`, `renewal`, `regen`, `youth_intake`, `season_development`, `winter_development`, `mover_wage`, the format goldens | Levels 1 and 2: expected values come from the game (logs, dumps, files), independent of the implementation |
| Tolerance comparisons against game dumps | `ml_consistency` (99 dump pairs), `standings_icc`, `ml_deals` | Level 2 within a ceiling. `ml_consistency` passes as long as each mismatch count stays at or under a fixed ceiling (`ml_consistency_test.cpp:1161-1188`, for example `build_lists_wrong <= 22` for probe 42). Improvements do not tighten the ceilings, so a later regression back to the old count still passes |
| Distribution checks | `transfer_behaviour`, `ml_season` (leagues finish, goal rates plausible, structural counts) | Level 3: bands fitted to game observations; the comment at `ml_season_test.cpp:1-4` says results are not expected to equal the game's |
| Synthetic or own-rule tests | `squad`, `club_money`, `transfer_model`, `ml_squads`, `filing`, `ml_calendar`, the engine unit tests | Mostly that the code does what it was written to do. `squad` checks the read renumbering rule plus our own refill. `club_money` tests a feature of ours (level 4) |
| Report-only | `audit_five_seasons`, `audit_idle_one_season` | Only that the program ends with exit 0 (next item) |

### 6.4 The audits can pass a broken run (high)

`ml_audit_test` catches exceptions (`ml_audit_test.cpp:863-864`) and stops on a stalled date (879). In both cases it prints `RUN STOPPED`, and then `return 0` (`:965`) unless `PES_AUDIT_STRICT_FAMILIES=1`. The CMake comment for `audit_idle_one_season` says "a crash fails it" (`CMakeLists.txt:275`), but only a hard crash (signal) does. Invariant counts (players in two rosters, slot map duplicates, overdue loans) never fail it either; they are reported into the metrics only. Smallest correction: exit non-zero when `aborted`, and assert a short list of structural invariants that are 0 in every game dump (for example the slot-map invariant, now 0 in the model). Protecting test: a forced exception through an environment switch must turn the ctest red.

### 6.5 Coverage of state transitions and cross-module interactions

Covered well:
- single days and steps against dumps (`ml_consistency`, 99 pairs over probes 42 to 48);
- the 1 July switch on three captures;
- the 1 January step;
- the CL/EL build on three captures.

Not covered by any assertion:
- multi-season state (only the report-only audit runs past one switch);
- membership consistency across `roster` / `squad` / `team0` (section 5.1);
- the packed-field copies (5.2);
- leap years (section 7).

Test scaffolding is duplicated: 48 files define their own `CHECK` macro and 23 their own `slurp`. That is harmless, but a shared `tests/game/check.h` would stop the drift.

## 7. Other findings

- **The season loop exists only in tests.**
  - The host CLI runs `run_day` N times and nothing else (`src/platform/ml_cli.cpp:12-27`).
  - The 1 July sequence (stop at 1 July, `run_season_switch`, `run_season_build`, `run_preseason_day` for days 181 to 211) is written out in `ml_audit_test.cpp:700-890`. Variants are in `ml_season_test.cpp:219-250`, `ml_consistency_test.cpp:961-998` and `ml_day_replay_test.cpp:606-645`.
  - The winter switch, in contrast, is called inside `run_day` (1793). So the yearly order is defined in two places and in two styles, and a front end would have to copy the audit's driver.
  - Severity: high for the match-engine phase (section 8). Smallest correction: a `run_until(World&, ..., uint32_t date)` in `src/game/ml` that owns the 1 July sequence, used by the audit and the host. The tests keep their own explicit sequences, where they deliberately inject logged states.
- **Hard-coded day indices.** `run_preseason_day(..., 181, ...)` assumes 1 July is day index 181 (`ml_audit_test.cpp:803`), which is false in a leap year (day 182). The 2024 and 2028 seasons of the 20-season runs take this path. Unverified effect; check before relying on leap-year seasons.
- **Debug build.** `CMAKE_BUILD_TYPE=Debug` makes the 20-season audits about 18 minutes each. A `RelWithDebInfo` build directory would cut them several-fold. It must be proven not to change results: there is no `-ffast-math`, but clang may fuse multiply-adds (FMA contraction) on arm64 in optimised code, and the sim has a few float comparisons (for example `ml_day.cpp:2502`). Proof: byte-identical audit metrics between the two builds. If they differ, add `-ffp-contract=off`. Worth doing before the match engine.
- **Determinism is good.**
  - No global or static mutable state in `src/game`.
  - No unordered container drives simulation order (the one `unordered_map`, in `team/ml_squads.cpp`, is a lookup).
  - Every `std::sort` on a simulation path has a total comparator.
  - The generator is passed explicitly everywhere.
- **Error handling.** `src/game` reports failures through return values (`false`, empty lists, `kInvalidTeamHandle`) and rarely throws. Indices into `players`/`teams` are mostly unchecked (`w.players[idx]` with `idx` from rosters), which is fine while the loaders validate input (`editdata.cpp` checks counts). There is no manual memory management, so memory safety is not a concern here.

## 8. Can the match engine be developed and tested without Master League?

Yes for the code structure; no for the data model, yet.

What already supports it:
- `src/game/match` and `src/game/competition` do not include `ml/` (checked: 0 includes). The CPU quick-sim takes value snapshots: `sim_cpu_match(SimTeam, SimTeam, TieRules, RatingTables, Xorshift128&)` (`match/match_day.h:49`). The ML builds those with `sim_team` (`ml_day.cpp:89-105`) and consumes the result. That is the right shape: ML as a consumer.
- The generator is explicit, and draw attribution (`block`/`Tap`) already exists for replay against logs.
- No platform headers in `src/game`; the front end (`src/platform/sdl`) is separate.

What would become expensive later:
1. **No shared player definition.**
   - Player data is split across `ml::Player` (career state), `ml::World::dev` (`team::DevSamplePlayer`: the ability array `f[]`, state, presence), `match::SimPlayer` (a copy made per match) and `transfer::World` players (another copy).
   - A live match engine needs the abilities, positions, condition and stamina of both squads, and writes back stamina, injuries, cards and appearances.
   - Today the write-back is a few hand-written lines in `run_day` (843-866), and the ability layout is accessed by raw getter id (`f[0x30]`, `kAbilityIds`).
   - Before the engine grows, define one read-only player view (abilities by name, position, condition) and one match-result type that the ML applies. Both should be shaped by what the engine needs, not by `World`.
2. **The match result is "goals plus XI".** `Match` holds goals and `lineup[2]`. Substitutes, cards and injuries from a match are not represented ("shortcut: players substituted off are not tracked", 848). A match engine produces these, and the ML systems (morale, f13c counter, condition, injuries) must consume them. Agree the result type before the engine exists. Otherwise each system will read engine internals.
3. **Gameplay constants have no home yet.** `MlTables` is one struct of 50-odd exe tables loaded by `exe_tables.cpp`. Match-engine constants (dt18 `constant_match.bin` and others) should not be added to it. A separate `MatchTables` loaded the same way keeps `ml_day.h` from becoming the engine's header too.
4. **User matches are skipped.** `sim_user_matches` is off by default and the user-side sim is not ported. The engine will be the user-match path, so the skip branch (791-838, approximations) is the seam to replace.
5. **Controlled experiments against the exe** work today through dumps and draw logs (`ml_day_replay`, `ml_consistency`). For a match engine the same pattern needs per-match captures (inputs, generator state, outputs); `match_day_test` (probe 36, 47 of 47 matches) is the template.

## 9. What is well engineered and should be kept

- The block/tap draw attribution and `on_block` resynchronisation (`ml_day.cpp:55-64, 741-753`). This is what makes exact replay against game logs possible. Do not replace it with a more abstract event system.
- Plain value structs (`World`, `Team`, `Player`, `Match`) and free functions, with no class hierarchy. That fits a reconstruction whose truth is the game's memory layout. Don't introduce class hierarchies or getters for their own sake.
- The platform boundary: game layouts and exe tables are only read in `src/platform/pc` (`editdata.cpp`, `exe_tables.cpp`). `src/game` holds no offsets in code.
- The transfer model's value-in, value-out boundary (`transfer_world` / `apply_deals`), which keeps a level 3 model replaceable.
- `squad.h`: small, documented with what was read versus what is ours, and tested (`squad` ctest).
- The comment discipline of stating evidence counts next to rules; the seed and port tables.
- Keeping `run_day`'s statement order equal to the game's: an extraction must keep it, not "improve" it.

## 10. Conclusions

### 10.1 Overall assessment

The reconstruction is in better shape than its largest file suggests:
- layering is one-way (`ml` depends on `competition`, `team`, `match` and `transfer`, never the reverse);
- the platform boundary holds;
- determinism is real;
- provenance is traceable from code comment to seed row to FINDINGS;
- the exact-replay tests compare against independent game data.

The debt is concentrated in two places:
- **`ml_day.cpp` as a container.** One 1,431-line function, plus the season switch, transfers glue and finance in the same file.
- **Duplicated state with no single mutation path.** Membership is kept in four forms, packed fields in two, the state code in two.

The second is producing actual wrong reads in free runs today (section 5.1). The first is a cost, not a defect. Test confidence for exact replays is high. For long runs it is low: the audits cannot fail on a broken run.

### 10.2 Five highest-priority improvements

1. Membership invariants (section 5.1): `roster_remove` / `roster_add` invalidate `Team::squad` and set `team0`, plus an invariant check. Fixes the renewal and manager-list reads. High, now.
2. Make the audits fail on an aborted or stalled run, and on a short list of structural invariants that are 0 in the game (6.4). High, now.
3. Put every generator use in `run_day` inside a block (3.2), so replay tooling sees all draws. Medium, now (tiny change, checked by `ml_day_replay`).
4. Move the 1 July sequence into `src/game/ml` (`run_until`) and use it from the audit and the host (7). High before the match engine.
5. Mark data-optional tests as skipped when their game part did not run (6.2), and add ctest labels `unit` / `game` / `audit`. Medium, now.

### 10.3 Sequence of small, verifiable changes

Each step is one commit. Each is checked by: full ctest with data; the five-season seed-0 audit metrics byte-identical to the baseline (`private-reference/audit_baseline/audit5_cpu_seed0_run1.tsv`), except where the step is meant to change free-run behaviour, which is said in advance.
1. Add the invariant checks only (membership, packed copies, state copy) to `ml_consistency` and the audit as reported counts. Behaviour unchanged: metrics gain new keys, old keys identical.
2. Audit exit codes (6.4). Behaviour unchanged.
3. ctest labels and the 77 returns of 6.2. Behaviour unchanged.
4. Wrap the five unblocked generator uses (3.2). Draw sequence unchanged (proof: identical audit metrics, `ml_day_replay` passes); the block list gains entries.
5. Use `set_morale` at `ml_day.cpp:931`; sync `dev.state` through one setter. Free-run metrics unchanged (nothing reads the packed copy), so they must be byte-identical.
6. Membership fix (5.1). Expected to change free-run metrics (renewals). Replays must stay identical; the change in free-run renewals is reported, not hidden.
7. `run_until` for the season loop (7), with the audit switched to it. Metrics byte-identical.
8. Extract `run_day` sections one per commit (3.3), each with byte-identical metrics and an unchanged `ml_day_replay`.
9. A `RelWithDebInfo` build directory, after proving byte-identical metrics (7).

### 10.4 Architectural risks to address before match-engine work

- The player data split (section 8, item 1): agree one read-only player view and one match-result type before the engine reads `World::dev` getters directly.
- The season loop living in tests (7): an engine-driven user match must slot into the same day loop the host runs.
- `MlTables` as the place for every constant (section 8, item 3): give match constants their own loader.
- The skip branch for user matches (section 8, item 4) is where the engine connects; keep its approximations isolated there.

### 10.5 Where the current design is better than a conventional one

- Plain structs mirroring the game's records, free functions, explicit generator: right for a byte-faithful reconstruction. An object model with encapsulated state would hide exactly the packed words that replays compare.
- One ordered function per game step: once the sections are named, the long, flat sequence is the most direct encoding of the game's event order. Do not replace it with an event bus or a scheduler; the order is data the game fixes.
- Block-level draw attribution instead of a mocked generator: tests compare against the game's own logs, not against expectations written by us.
- Recording known mismatches as ceilings in `ml_consistency` rather than failing: it lets partly reconstructed systems be tested at all. The fix is to lower the ceilings after improvements, not to remove them.

## Where the code is now (step 8, 2026-11-20)

Step 8 split `src/game/ml/ml_day.cpp` without changing behaviour (each stage's five-season audit metrics, state and log byte-identical to the C2
baseline; commits 23ee231 to f673b5b plus the cleanup commit). The `ml_day.cpp` line numbers in this and the other dated documents refer to the
file before the split; this is where that code lives now. The public API is still `ml_day.h`; shared internals are in `ml_day_internal.h`.

| File | What it holds |
|---|---|
| `ml_day.cpp` | `run_day` (the step's orchestration: CPU matches, morale, injuries, the step to the next stop, the year turn, player events, finance and the month turn), exhibition squads, duty stamina, `to_dev` / `from_dev` / `rating_of` |
| `day_competitions.cpp` | the day's competition passes, called by `run_day` in its order: `day_knockout_draws`, `day_playoffs`, `day_group_stages`, `day_knockouts`, `day_next_continental`, `day_brackets`, `day_season_end_draw`, `day_icc_entrants`, and after the transfer area `day_icc_fixtures`, `day_reg106`, `day_reg108`, `day_world_cup`; `DayCtx` is in `ml_day_internal.h` |
| `competition_rules.cpp` | tables (`reg_table`, `carried_table`), champions and cup winners, `file_match`, `association_key`, the continental knockouts and group stages, the Libertadores, Italy and two-part league playoffs, and the record helpers (`tie_winner`, `group_order`, `drop_regs`, `table_date`, `add_record`, `set_rules`) |
| `season_switch.cpp` | the 1 July switch (`run_season_switch_pre` / `_post`), the renewal tables, `wage_rule` |
| `winter_switch.cpp` | the 1 January step (`run_winter_switch`, `winter_development`, `winter_retirements`) and the January window (`run_winter_window_day`) |
| `player_moves.cpp` | the transfer model's view (`transfer_world`, `store_budgets`), `apply_deals`, `club_contract_month`, the loan returns, `run_preseason_day` |
| `user_finance.cpp` | the user club's finance (`credit_user_result`, `settle_user_finance` and helpers) |
| `world_calendar.cpp` | the calendar (`day_number`, `date_from_day_number`, `day_of_year`, `next_stop_day`) and the World queries |
