# Verification coverage matrix (2026-12-12, session 120)

Purpose: the user directive of 2026-12-12 (handoff section 1, item 1). Record which implemented Master League systems the regression
gates exercise, which only dedicated tests exercise, which original-game captures verify, and which stay unverified. State what a
comprehensive integrated five-season audit needs. This is documentation, not an audit change. Comprehensive integrated simulation
verification is a mandatory S1b closure requirement (handoff section 4).

Sources read: `tests/game/audit_core.cpp` (`audit_main`, `run_audit`), `private-reference/remediation/gates.sh`, `src/game/ml/ml_day.h`
(`MlOptions`), `src/game/ml/ml_day.cpp` (block 9, the per-date pass), `src/game/ml/player_event.h`, the C27e baseline logs
`audit5_c27e.log` / `audit5i_c27e.log` (distinct `unsupported:` classes), the ctest list (145 tests) and the probes each test cites.

## 1. Verification levels used here

- **G (regression gate):** `gates.sh` runs two five-season audits from `probe38/edit38_1.bin` and compares metrics, log, state and step
  trace byte for byte with the approved baseline (C27e). G proves *unchanged behaviour*, not correct behaviour. Two policies:
  - **G-cpu:** the user flag is cleared (`run_audit`: `tm.user = false`), so no user club exists: no user-club block, no renewals, no
    youth picks, no player events (block 9 returns without a user team), scouting off.
  - **G-idle:** `PES_AUDIT_USER=idle`: the user club keeps its flag; nobody issues commands. Scouting on with the probe 92 fixture
    (`c27e`); `c27eoff` = scouting off.
- **D (dedicated test):** a ctest that exercises the system directly (unit fixtures or a probe dump), outside the five-season run.
- **O (original-game behavioural verification):** a test or recorded comparison against an original-game capture (probe dumps, draw
  logs). The probe numbers are listed; the scope of each capture is limited to what that test compares.
- **U (unverified):** implemented, but neither gate-exercised nor tested against the original game beyond static reading.

## 2. MlOptions in the gate audits (`run_audit`, both policies)

| Option | Gate value | Effect on coverage |
|---|---|---|
| `sim_user_matches` | true | user matches are simulated by the port's match model, not skipped |
| `user_match_morale` | false (default) | only applies to skipped user matches: not exercised |
| `stop_date` | 0 (the game's next-stop rule) | exercised |
| `world_cup_state` | unset | the draw runs on its own generator copy from the free state (no logged state) |
| `on_block` | null | no resynchronisation (correct for a free run) |
| `present` | null | the default presence rule for MonthPass, Injury, Transfer |
| `forced_group_order` | empty | group draws are drawn (exercised) |
| `player_events` | **null** | **block 9 (PlayerEvent_DailyStep_ML) draws nothing and changes nothing** |
| `agent_transfers` (T7d) | **false** (only `PES_AUDIT_AGENTS`, research) | **the CPU agents' chain is not run; the C6 transfer behaviour model stands in** |
| `objective_cycle` | true (C8) | exercised |
| `alt_random` | set, fixed seed 0x2F3D2 | exercised; the game seeds from the clock, so values are not the game's |
| `scout_day` | G-idle with `c27e` only | exercised in G-idle; G-cpu and `c27eoff` run the one-draw placeholder |
| `user_renewals` | true (C27) | exercised in G-idle only (needs a user club) |

## 3. Why the gate audits supply no player-event hooks

1. `PlayerEventHooks` needs a `PlayerEventState` (the mode object's pending-event vector, `MLMode_PendingEvents_*`) or a `pending`
   callback, plus the manager-list callback for types 8, 9, 10, 13, 16. That state is **not in `World`**: it is not loaded from
   EditData (the vector belongs to the mode object, FINDINGS 2026-11-09 / 2026-11-12), not saved by `world_save`, not hashed by the
   state output. The audit has nowhere persistent to keep it across steps, saves and switches.
2. The start dump `probe38/edit38_1.bin` carries no pending vector. Probes 46 and 47 dumped it (season 2, other dates), but no start
   dump pairs a world with its pending list for a five-season run.
3. The manager lists (`build_manager_lists`) need the user's recorded matches with per-player match ratings. The audit simulates user
   matches without ratings ("today's user match has no result record (no ratings without the match engine)", 258 / 247 occurrences in
   the C27e logs), so types 8, 9 and 13 cannot be evaluated from the run.
4. Turning block 9 on changes the generator stream from the first user-club day: every later draw shifts. That is a baseline change and
   was deliberately kept out (handoff section 1, path I bullet: "wiring player events into the audit is a separate baseline decision").

Excluded player-event behaviour (implemented in `ml/player_event.*`, never run by a gate):
- the candidate walk (user club or state 3) and the per-type roll with its `Below(10000)` draws;
- the skip of players with a pending record, maturity draws and the flip to matured (+0x28);
- cleanup (`MLMode_PendingEvents_Cleanup`) and the clear-all after calendar events 5 / 8;
- the tracker gate, lineup cancellation and `valid_hit` checks (hooks; defaults only in tests);
- the downstream path I chain once I2 lands (offer posting at maturity, Offer_Checks, record drop).
D: `player_event` (unit cases plus probe logs). O: probes 45 (1,303 draws, 57 / 57 testable days exact with the log's pending list and
manager conditions), 46 (pending vector, 8 / 8 flips), 47 (906 carried records, 12 / 12 flips, 18 resets; 4 matured records vanish on
15 / 16 July unexplained, type 15 has no condition), 49; `ml_day_replay` chained through events with empty hooks (probes 38 / 40 spans).

## 4. Matrix (implemented systems)

Status column: the strongest level reached. "G-idle only" means the CPU policy cannot reach it.

| System (code) | G-cpu | G-idle | Dedicated tests | Original-game verification | Gaps |
|---|---|---|---|---|---|
| Day driver, calendar, competitions, switches (`ml_day`, `season_*`, `day_competitions`) | yes | yes | `ml_season`, `ml_calendar`, `season_run`, `ml_knockouts`, `ml_continental*`, `ml_italy`, `split_stage`, ... | `ml_day_replay` (probes 38, 40, 42, 43, 44, 47, 67), `ml_consistency` (probe 47 pairs) | 18 `shortcut:` comments in `ml_day.cpp` (substitutes, gate bytes taken as set, per-date interleaving). Session 124 (C27f): the dated calendar and its refills (`ml/calendar`, `calendar_test` CR-1 / CR-6, `creation_constructed` CR-2 365 / 365 rows; fresh FC1b with renewals 50 / 50 and `PES_AUDIT_RESUME=all` 1,077 round trips SAME); the even-year 0x15 / 0x16 stops are static only (probable), and the manager-changed-club refill is not ported (S1e) |
| CPU match results (`match/match_sim`) | yes | yes | `match_sim`, `match_day` | draw sites in replay spans | result model, not the match engine |
| Development, growth, regen, retire (`dev_pass`, `development`, `regen`) | yes | yes | `development`, `season_development`, `winter_development`, `dev_*`, `regen`, `retire_flag` | probe dumps in those tests | |
| CPU transfers, behaviour model (C6) | yes | yes | `transfer_model`, `transfer_behaviour` | `transfer_behaviour` (probes 38, 51), T7 seed spreads | the model is approximate by design; replaced by T7d when agents are on |
| **CPU agents' chain, T7d** (`scout::run_agents_day`: club pass, layer passes, flush) | **no** | **no** | `daily_club_pass`, `layer_pass`, `clubpass_search`, `agents_snapshot` | probes 48, 51, 68, 69, 89; January / late-July single-run comparisons (A3 provisional) | off in every gate (T7 off by decision); `scout::` shortcuts (player_search 5, club_plan 2, ...); agent_issues not gated |
| Owner objectives cycle (`objectives_cycle`) | yes | yes | `objectives_cycle_unit`, `objectives_probe43`, `objectives_probe74` | probes 43, 74 | 6 shortcuts; alt generator values are not the game's |
| Finance daily and monthly (`finance`, `user_finance`) | partly | yes | `ml_finance`, `club_money`, `user_finance_unit` | finance dump loads | ledger writers from commands only in D |
| User-club block: weekly roll, user growth, training, user dev pass (`user_growth`, `user_training`, `user_dev_pass`) | no | **G-idle only** | `weekly_roll`, `user_growth_unit`, `user_growth_probe`, `user_training*`, `user_dev_pass` | probes 40, 81 | special-phase gates: decided by the data the port holds in the idle and fresh runs (0 reports, session 145); phases 1, 2, 20, 21 wait for user-match counters; match term off (no ratings); training entry creation for some members not modelled (859 CPU log lines) |
| Youth intake at the switch | no | G-idle only | `youth_intake` | | |
| Scouting, user club (`scout::scout_day`, B3) | no | G-idle with `c27e` | `scout`, `scout_step`, `scout_upkeep`, `scout_day` | probes 81, 92 | the constructed career starts with the game's own block (equal to probe 92, session 145) |
| Renewals, automatic (A7 2b, `user_renewal`) | no | G-idle only | `user_renewal`, `user_renewal_unit`, `renewal` | probes 51, 95, 97, 102 | UI path, acceptance model not on the automatic path |
| Contract tracker and station step (`user_tracker`) | no | G-idle (renewal traffic only) | `user_tracker_unit`, `ml_deals` | probe 101 / 102 dumps (in path tests) | list 0/1 traffic from commands never in G |
| Window status events | no | G-idle (substitute) | | | day status and window gate equal the emulated original for every setting (register row 29, session 145); no unread event left |
| **Player events** (`player_event`) | **no** | **no** | `player_event` | probes 45, 46, 47, 49 | see section 3 |
| **Path E: user finance commands** (`user_commands`, ledger) | no | **no** | `user_commands_unit`, `user_finance_unit` | | idle user issues no command |
| **Path U: user purchase offers, counters, rounds** (`user_offer`, `user_answer`, `send_due_negotiations`) | no | **no** | `user_offer`, `user_offer_p100`, `user_answer`, `user_plan` | probes 98, 100, 101 (outcome compatibility; re-offer draws exact on the port's world) | send block runs in G only if agent lists are non-empty (never) |
| **Path L: loans and buy-out** (`user_offer` loan form, `execute_buyout`, queue mode 1) | no | **no** | `user_loan_unit`, `user_offer` (A1, A2) | probe 102 (one run, outcomes) | refused / queued exercise and expiry static only |
| **Path I: incoming CPU offers** (`user_incoming`; I1) | no | **no** | `user_incoming` (A1-A7), `user_tracker_unit` | probe 101 dumps (11 offers, lapse 1/9) | producer I2b opt-in (`PES_AUDIT_OFFERS=1`, off in G). Session 124, branch `a7-i3` (not merged at writing): the CPU agent's list 4 and the release path (`user_incoming` I3-1..I3-10; fresh audit with offers: 127 offers, `unreferenced` 0 at every checkpoint, per-step resume SAME); execution of an accepted offer (I3b) and counters (I4) not ported |
| Save / resume (`world_save`) | state hash per checkpoint | yes | `world_save_unit`, `days_out_store`, `messages_store` | | no gate saves and resumes mid-run; restart seeding of both generators |
| Messages / news store (`messages`) | yes | yes | `messages_unit`, `messages_store`, `messages_stop_purge_probe` | stop/purge probe | many message kinds reported only (82, 83, 0x10C00xx) |
| CPU-CPU deal execution with agents (flush shortcuts) | no | no | agent tests above | | per-stop execution instead of per date (`ml_day.cpp` per-date `shortcut:`) |

## 5. Exclusions that are not MlOptions flags

- **User commands never issued.** G-idle's user is passive: no offer, loan, answer, refusal, counter, finance command, squad edit or
  training choice. Every command-driven path (E, U, L, I acceptance, command 2, command 0x12, CloseSlot when ported) is D-only.
- **The CPU policy removes the user club entirely**, which is not a state the game can reach. It exists to compare CPU-world
  invariants without user effects.
- **Per-date interleaving.** Dates passed without a stop run only the user-club block, the send block, due deals and the station step
  (`ml_day.cpp` `shortcut:`); scouting, agents and player events run once per stop.
- **Start state.** One start dump (`probe38/edit38_1.bin`, season 1 day 75); one generator seed per audit (`PES_AUDIT_SEED` is
  research only); `alt_random` fixed.
- **No mid-run save / load** in the gate (only the state hash at checkpoints).

## 6. What a comprehensive integrated five-season audit needs

Each item is a prerequisite; none changes `gates.sh` or the C27e references.

1. **Persistent player-event state.** Move the pending-event vector into `World` (new field, loader default, `world_save` with a
   version raise, state hash component) so block 9 can run across steps, switches and saves without hooks. Manager-list conditions
   fall back to false where ratings do not exist (documented exclusion until a match engine supplies ratings). The start pending list
   is a fixture decision: empty at the probe 38 start (assumption, stated), or a start dump from probe 46 / 47 that carries the
   vector.
2. **Path I producer (I2)** so a player-event maturity posts incoming offers, and I3 so an accepted one completes; until then the
   integrated run sees only posts and lapses.
3. **A scripted user policy** (third audit policy beside cpu / idle): a deterministic, data-driven command script that issues each
   command family over the five seasons (purchase offers with counters, a loan with a buy-out and its exercise, answers to incoming
   offers including acceptance and refusal, finance commands). Commands are inputs, so this adds no fitted behaviour; it is the only
   way G can reach paths E, U, L, I.
4. **Agents on** as a separate integrated configuration (T7d), so the club pass, layers and flush run with the user paths
   interacting with CPU deals. T7 stays off in the regression gates by decision; the integrated run records its own references.
5. **A save / resume leg**: save at fixed checkpoints, reload in a fresh `World`, continue, and require identical state output with the
   uninterrupted run (both `save_career` and `save_session` semantics).
6. **Own references and report.** The integrated configuration gets its own reference set (never promoted into C27e / c27eoff), lists
   every `unsupported:` class and agent issue with counts, and fails on new classes. Any wish to promote it to a gate is a baseline
   decision for the user.

Ordering proposal: (1) and (3) do not depend on path I and can be built first with a passive start (player events posting nothing yet
beyond flags, the script exercising U / L / E); (2) plugs in as I2 / I3 land; (4) and (5) follow. Item 1 changes save format (v24)
and needs the usual state-component care; it is the first code step.

## 7. Cross-platform coverage note

No static reading was needed for this matrix (repository and audit-log analysis only). PS4: not attempted (no binary question).
