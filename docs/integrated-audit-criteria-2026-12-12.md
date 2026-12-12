# Integrated five-season audit: criteria (2026-12-12, session 120)

Scope: handoff section 1, item 2 (user directive 2026-12-12) and `docs/verification-coverage-matrix-2026-12-12.md` section 6. An
additional audit configuration that complements `gates.sh` and never replaces it. Baseline C27e / c27eoff unchanged; T7 off in the
gates; no promotion; no baseline change without approval.

## 1. Step IA1 (this branch): persistent player-event state and the `integrated` policy

Port changes:
1. `World::player_events` (`PlayerEventState`, the mode object's pending-event vector, FINDINGS 2026-11-12). Saved in both save kinds
   (save v24), loaded empty from EditData (the vector is not in EditData), hashed as state component `player_events` only when non-empty.
2. `MlOptions::player_event_step` (default false): block 9 runs `roll_player_events` on `World::player_events` with the World-derived
   in-scope test (the player's slot 0 is the user club, or his state is 3: the same rule as the candidate walk). Hooks without a port
   keep their stated defaults (manager lists false; matured_gone false; in_lineup false; valid_hit true; tracker_gate 0) and the block
   reports them in `DayReport::unsupported` once per step that runs it. `MlOptions::player_events` (explicit hooks, replay tests) keeps
   precedence.
3. `tests/game/audit_core.cpp`: policy `PES_AUDIT_USER=integrated` = the idle policy (scouting fixture as idle) plus
   `player_event_step`; metrics `run.policy integrated`, player-event counts (posts per type, matured flips, records at each checkpoint).
4. Runner `private-reference/remediation/integrated.sh <tag> [tree] [build] [ref]`: builds, runs the integrated audit, compares with its
   own references `audit5g_<ref>.*` / `state5g_<ref>.tsv`, prints the distinct `unsupported:` classes with counts and any class absent
   from the references.

Known gap in IA1 (stated): the club pick PlayerEvent_PickClubs (0x140F66610, read 2026-11-14, not ported) draws its own Below(n) per
roll hit and may drop the hit; the port keeps every hit and takes none of those draws, so the integrated run's generator stream leaves
the game's after the first hit. Porting it is an I2 prerequisite (it also names the buyer of the incoming offer).

Start-state assumption (stated, not evidence): the pending list is empty at the probe 38 start (the dump does not carry it).

Acceptance:
- **IA1-1:** `gates.sh` vs c27e and c27eoff: METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME; ctest all pass,
  0 skipped.
- **IA1-2:** `world_save_unit`: a non-empty pending list (matured and unmatured records, club0 set) round-trips through `save_career`
  and `save_session`; v23 is refused.
- **IA1-3:** `player_event` (new case): `run_day` with `player_event_step` gives the same draw bounds, posts and pending list as
  `run_day` with explicit hooks over a local `PlayerEventState` and the same in-scope rule, over several consecutive steps.
- **IA1-4:** the integrated audit completes five seasons (exit 0) and records its first references (tag `ia1`); player events post on
  user-club days (non-zero posts and matured flips), and the run lists every `unsupported:` class.

## 2. Later steps (each with its own criteria before code)

- IA2: the scripted user policy (deterministic command script for paths E, U, L and the answers to incoming offers).
- IA3: path I I2 / I3 plugged in (maturity posts offers; acceptance completes).
- IA4: agents on (T7d) as a separate integrated configuration.
- IA5: the save / resume leg.
