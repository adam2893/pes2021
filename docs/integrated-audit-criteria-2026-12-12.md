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

- IA2: the scripted user policy, as separate scenarios: criteria `docs/ia2-scripted-user-criteria-2026-12-14.md` (session 126).
- IA3: path I I2 / I3 plugged in (maturity posts offers; acceptance completes).
- IA4: agents on (T7d) as a separate integrated configuration.
- IA5: the save / resume leg.

## 3. Fresh-career integrated audit FC (user decision 2026-12-13; criteria written before code)

An additional, independent five-season regression configuration that starts from native career creation instead of a game dump, so the
paths a dump-loaded World cannot run (the tracker's entry contracts, A7 I2a-0; the club pick's fee cap, I2a; later the offer generator,
I2b) run for five seasons. It is regression protection for the port, **not** original-game fidelity evidence. C27e / c27eoff, `ia1` and
`s122i2aia` are unchanged (FC writes its own references `audit5f_<tag>.*` / `state5f_<tag>.tsv`).

### FC1 (this step)

Port / harness changes:
1. `tests/game/audit_core.cpp`: `PES_AUDIT_FRESH=1` (optionally `=<club>:<seed>:<coach>:<budget level>`) builds the start World with
   `platform::construct_world(vfs, exe, club, seed, World{}, settings)` (no base World, no dump-sourced field: the standard constructor of
   `creation_constructed_test`) and runs `run_audit` from it with the integrated policy (idle user club, player-event step, renewals) and
   the constructor's own generator (`ConstructedWorld::rng`, after the creation BuildSeason) instead of the audit's fixed seed. Defaults:
   club 101, seed word 0x049DA7B3, coach 136021, budget level 2, own fake slots 1, Club Team Lineup = probe 58's creation settings (the
   user's menu choices of that career, read once from its creation-boundary dump; settings, not outcomes). No scouting fixture (since
   session 145 the constructed World holds the setup's scout block and the run scouts; before, it had none). `construct_world` failing its own checks (`!ok()`) fails the run (exit 1).
2. Station-health metrics at every state checkpoint, emitted only when `World::deals.entries_known` (so every dump-loaded run's metrics
   stay byte-identical): `<stage>.station.contracts` (and per kind, per status), `.free_ids`, `.deferred_ids`, `.max_id`, `.next_serial`;
   `<stage>.entries.{live,dead}`, `.loaned_in.{live,dead}`, `.loaned_out.{live,dead}`; integrity counts `.entries.orphan` (a live entry
   whose player is neither in the user squad nor on loan from the user club), `.entries.duplicate` (more than one live entry per player),
   `.entries.missing` (a user-squad player, not loaned in, with no live entry), `.refs.wrong_kind` (an entry that is not a PlayerContract
   or a loan reference that is not a TeamContract with a loan date), `.station.unreferenced` (a registered contract no live reference,
   tracker negotiation, mode-0/1 queue or agent list names: the growth risk), and the run maxima `run.station.max_contracts`,
   `run.station.max_next_serial`.
3. Save / resume leg: `PES_AUDIT_RESUME=1` replaces, after every step on which a checkpoint fired, the World, the generator and the second
   generator with `load_world(save_session(...))`; a round trip whose state hash differs from the World it was taken from is a hard
   failure (exit 5). The resumed run's state file must equal the uninterrupted run's.
4. Runner `private-reference/remediation/fresh.sh <tag> [tree] [build] [ref]`: builds `ml_audit_test`, runs the fresh audit twice
   (uninterrupted, then resumed), compares the two state files, prints the integrity counts per checkpoint and compares with `ref`.

Acceptance:
- **FC1-1:** gates vs c27e / c27eoff all SAME; integrated audit vs `s122i2aia` METRICS / LOG / STATE / STEPS SAME (the new metrics are
  emitted only for a World with known entries).
- **FC1-2:** the fresh audit completes five seasons (exit 0) and records first references (`fc1`); the uninterrupted and resumed state
  files are identical (deterministic save / resume), and no round trip changes a hash.
- **FC1-3:** at every checkpoint `entries.orphan`, `entries.duplicate`, `entries.missing` and `refs.wrong_kind` are 0, or each
  non-zero count is attributed (a port defect is fixed with a test; a game behaviour is documented with its evidence). `station.unreferenced`
  and the run maxima are recorded; growth without a bound over the five seasons is a finding to attribute, not a pass.
- **FC1-4:** every `unsupported:` class is listed (expected: the player-event hooks without a port; the club pick now decidable).

Stated gaps: nobody drives the user club in FC1 (idle policy): the user's own transfers, loans and buy-outs (paths E, U, L) are not issued,
so their entry-contract handlers run only through CPU-side moves, expiries, loan returns and renewals. The scripted user policy is IA2
(its own criteria). Incoming CPU offers need I2b (generator, shared deal queue) and their execution I3.
