# Porter brief: A7 stage 2b, user-club renewal requests (session 101)

The specification is `docs/a7-renewals-criteria-2026-12-08.md`. Sections 1, 4 and 5 are binding. The reading details are in
`private-reference/t7/a7/notes.md`, sections "Session 100 reads" to "Session 101: probe 97": grep them, do not read the whole file.
If anything there contradicts the criteria, stop and report. Do not guess.

## Where the code goes

- `src/game/ml/user_tracker.{h,cpp}` (stage 1 / 2a: station, lists, tracker_daily_step, station_daily_step, add_negotiation). Extend
  it, or add `src/game/ml/user_renewal.{h,cpp}` for the request step and the acceptance when the tracker file would mix concerns.
- World state: `src/game/ml/ml_day.h` (World::deals is the stage-1 UserDeals). Save and load are in `src/game/ml/world_save.cpp` (bump
  to save v17; versions <= 16 are refused, as at earlier bumps). The state hash is in the same place as the other `deals` parts.
- Day wiring: `src/game/ml/ml_day.cpp`, where `tracker_daily_step` / `station_daily_step` are called (stage 2a: once per calendar
  date). Order on a day:
  1. daily_step_first (event 6 only);
  2. tracker_daily_step;
  3. the acceptance (event 5 / 8): in the game it is entered at 0x140F04C60, adjacent to the tracker step, and it runs within the
     tracker block. Place it right after tracker_daily_step and record this as probable;
  4. station_daily_step at its existing place.
- Reuse, do not duplicate:
  - the MSVC sort replicas (grep `msvc_sort`);
  - `ComAgent_PlanFlagsOfPlayer` (src/game/scout/club_plan.h);
  - `Player_ClassCapped` (ml/career_growth.h);
  - the registered-position rating (grep `Player_GetPositionRatingByRef`, ml/national_squads.h);
  - `MLSetup_PlayerWage` (ml/career_contracts.cpp, scout/club_pass.cpp);
  - World::squad_meter (ml/squad_meter.h);
  - the club ranking byte +14 (grep `rank_byte`);
  - the contract-end season anchoring (ml/contract_offer.h `contract_offer_end`);
  - the World settings bytes (`agents.difficulty` = +0x1789485, `finance.level` = +0x1789487): hold +0x1789486 the same way and load
    it from the same source.
  - the World gate fields EditData +0x1795DBC / +0x181ED29: default 0, loaded from a dump when the World is built from one.
- No raw executable addresses as data or keys in `src/game/` (addresses only in provenance comments). No platform headers.

## Tests (tests/game/, CTest labels like the existing user_tracker_unit_test)

- Game vectors (section 5 of the criteria):
  - probe 95 creator draws from `private-reference/probe95/edit95_create.bin` with the xorshift states in
    `private-reference/probe95/run95.log` (lines `B95_RNG_CREATE` / `B95_RNG_COMMIT`; four requests in log order);
  - score and selection on that dump and on `private-reference/probe51/edit51_2.bin`;
  - the end dates.

  Find how existing tests load EditData dumps into a World (grep tests for `edit` dumps and `PES_PRIVATE`). Tests that need private
  files must skip with a clear message when `PES_PRIVATE` is unset, and must NOT skip silently in the gates (follow the existing
  pattern).
- Internal tests: everything else listed in section 5.
- Print the computed scores of the 7 + 5 candidates in the test output (they go into FINDINGS).

## Build and run

- Work in your own git worktree on branch `a7-stage2b-renewals`, created from the current master HEAD. Build in that
  worktree's own build directory, `-j2` only. Do not touch `build-opt` in the main tree.
- Use a private scratch directory inside your worktree. Do not delete anything outside it.
- Focused tests while working. At the end run the full ctest in your build dir (`ctest -j2`) and report passed, failed and skipped
  separately. Do not run the gates (gates.sh): the main session runs them.
- Commit on the branch with clear messages and push it (`git push origin a7-stage2b-renewals`). Do not merge into master.

## Report back (20 lines or fewer)

- Branch and commit.
- Files changed.
- Test results.
- The 12 candidate scores.
- Whether the probe 95 draw vectors reproduce exactly.
- Every point where the code had to choose without a reading (each one marked guess in a comment).
- Anything that contradicts the criteria.
