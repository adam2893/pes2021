# Session handoff (start a fresh session from this file)

Consolidated 2026-12-01 (master f37a691, pushed). History lives in `FINDINGS.md` and git; this file holds only current state.
Previous long-form handoff: `git show f37a691:docs/session-handoff.md`.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v4.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default). Then resume at "Next actions" in the handoff.

Continue on your own through the approved roadmap: B7a (in progress), then B4/T7 residuals, B3 wiring, B1, B2, B5, B6, B10, then S1c, S1d, S2, UI and ME. Keep strict fidelity: behaviour taken from the executable, no fitted rules, persistent state, shared implementations.

Use the optimised verification workflow: build-opt, focused tests while working, and the full gates.sh run at each integration. Give me short progress summaries (stage, what's done, what's next) and keep working. Stop only for blockers, VM interaction, significant regressions or baseline approvals.
```

## 1. Current state

- **Stage:** S1b (daily and seasonal simulation). Then S1c (compatibility shortcuts), S1d (news and narrative), S2 (architecture and quality audit), UI, ME (plan section 38). Batches: `docs/s1b-triage-2026-11-29.md`; inventory `docs/s1b-inventory-2026-11-28.md`.
- **Baseline: C7** (2026-11-30, user approved; gate diff `t7d5s_gate_diff.md`). Anything that moves C7 needs the gate diff, earliest-divergence attribution and user approval.
- **Gates:** `sh private-reference/remediation/gates.sh <tag> [tree] [build-dir] [baseline]`. Defaults: main tree, `build-opt` (-O2 -g, asserts on, ccache), baseline **c7** (`BASE=${4:-c7}`). Builds, runs full ctest (without `audit_five_seasons`), the five-season audit with the step trace, and compares metrics, log, state and steps; prints the first diverging step. Audit about 34 s, full ctest about 235 s.
- **Last verification:** gates b7a4 on f37a691: build 0, ctest 110/110 passed (none skipped in the main tree), audit exit 0, metrics/log/state/steps equal C7. `check_names`: 1246 cited, 0 gaps.
- **Rules of thumb:** never build in `build-opt` while gates run there (it pollutes the run); run `src/tools/rebuild_names.sh` before gates when FINDINGS or seeds changed (else `names_cover_findings` fails); the push wrapper prints "remote rejected" after a successful push, so verify with `git ls-remote origin master`.

## 2. Active work: B7a (owner objectives), plan `private-reference/b7/plan_b7a.md`, notes `private-reference/b7/notes.md`

Status by layer (native implementation / host integration / original-game verification are separate):
- **Done (native, not wired):**
  - Step 1: `World::objectives` (full 0x2C records).
  - Step 2: `src/game/ml/objectives_cycle.{h,cpp}`: `objectives_day_step`, `objectives_event19`, `reset_objective`, `objective_tier(_list)`, per-id class table (`objective_classes`, 121 RTTI classes); an unported class reports `unsupported` and leaves the record unchanged.
  - Steps 3-4 (part): daily order settled (DayStep, then Event19 + EvaluateFlagged, same date; probe 74). Managed club = `World::club_job` (EditData +0x1798AB0, FindTeamByKind kind 0), passed as `ObjectiveContext::club`. `ObjectiveMatch` = the presentation block (present, reg +0xA, state +0xC, round +0x10).
  - Classes ported: DummyJudge, ScDomestic, ScUefa, LgScWin, UefaScWin, ICCStart (plus `knockout_winner`, `regulation_kind_of`, `is_super_cup`).
- **Verified:** ctest `objectives_cycle_unit` (synthetic) and `objectives_probe74` (10 cases, every CA/EV result of ids 4, 5, 14 equal to the game). One career: classes are **probable** beyond those cases.
- **Not done:** about 114 classes (report unsupported); ICCWin; id 6 pair; block builder from the World's fixtures; `MLObjectives_EvaluateMatchTasks` (0x14132D800, ids 2, 6, 15..34) caller not found; `OwnerObjective_CounterRewrite` (0x140EC2880) not ported (reported as "rederive"); news posts (S1d); owner meeting / AssignSeason caller (B7b, S1d).
- **Shortcuts in the code:** `knockout_winner` uses played/recorded for the final's +0x204 test; a Request called without a counter gets 0 (game keeps the object's last +0x14); FindTeamByKind's scan fallback is `manager_team` (one user).

## 3. Next actions, in order

1. **ICCWin** (id 14 Request): port `Competition_Regulation_IsComplete` 0x141546C70 (reading in `b7/notes.md` "ICCWin inputs"; type 6 branch unsupported until 0x1414CDA80 is read) and `Competition_Regulation_GetLeaderOrWinnerTeam` 0x14151B3E0 (compare with `ml::league_champion`). Ground truth: probe 74 EV 14 0 on days 213, 216, EV 14 1 on day 219 (dump 3). Add cases to `objectives_probe74`.
2. **Id 6** (Lg1stFixture 0x140ED8730 / Lg1stFixtureWin 0x140ED8820): helpers FUN_140ED70C0, FUN_14151CAB0, FUN_140ED7440. Ground truth: CA 6 / EV 6 on day 233 (dumps 8, 9; block reg 0x11, round 0).
3. **Block builder**: `ObjectiveMatch` from the World (the managed club's match of today, after it is played); check against run74.log P lines (block +0, +0xA, +0xC, +0x10 on days 177-243).
4. **Step 5**: probe 43 transitions for the same ids (near-daily dumps, Aug-Sep 2021: 14 failed 8 Aug, 5 failed 11 Aug, 4/6 achieved, 30-day resets on 15 and 26 Sep).
5. **Step 6 (moves C7 -> approval)**: wire into `run_day` in the settled order, replace `season_switch.cpp`'s `obj_state` clear by Event19, and add `objective_latch` (process state), `scene_active` (saved flag) and `club_job` (saved job) to the runtime-state hash with their category. Present the gate diff with earliest divergence; distinguish "integrated" from "full condition coverage".
6. Then the remaining roadmap: B4/T7 residuals (below), B3 wiring, B1, B2, B5, B6, B10.

## 4. Other open work (not active)

- **T7 (CPU agents, `MlOptions::agent_transfers`, default off):** T7a-c done, T7d partial. Probe 73: seeded per pass our layer pass gives the game's volume; the late-July gap is state drift in our run. Promotion of the option needs a gate diff and user approval (user 2026-11-30: no promotion yet). Plan and status: `private-reference/t7/plan_t7d.md`. Unread: countdown writer (Retirement_PostPlayerLeaves), refused-offer path in YouthPath, process 23 map (fails closed), user-club deals on 1 July.
- **B3 (scout):** `scout::scout_step` exact on probe 66f (f6713e3), not wired. Wiring needs the scout block and Agent plan at the audit start (probe 73 has the scout block) and moves C7 (approval). Notes `private-reference/b3/`.
- **B4 worktrees (older):** `s1b-wip-b4` 057308c (unbuilt `winter_switch.cpp` edit, worktree `.claude/worktrees/agent-a8e57708e582e52ce`), `s1b-wip-d4`. The free-pool drift hypothesis (IccEligible for free records) is unconfirmed; much of B4 was superseded by T7. Review before resuming; merge `origin/<branch>`, never stale local refs.
- **D6 residuals:** the regens' contract month writer (`winter_switch.cpp:247`, `season_switch.cpp:428/472`) unread; `Calendar_NextContractWindowEnd` 0x14156F080 callers (`python -I src/tools/pe_dis.py 14156f080 --callers`).
- **Tooling:** `spec_transfersteps` (probe 65) spins at 0x1414BB790; root cause unknown (plan: bisect pesemu/state/oracle_prod history; fail closed).
- **UI track (after S2):** reports `private-reference/ui/day3..day5`; next is the `_page`/`uirScroll` scroll layout, per-tile icon/text binding, and scoping the AS3 runtime (interpreter at 0x1429BEA60) before more screens.

## 5. Verification obligations and acceptance

- **Gate E management lifecycle** (guide section 18, user decision 2026-12-01): club change, national-team job accept/resign, simultaneous club and country management, each verified end to end against a capture. Only the club job is modelled; no capture has a national job or a club change.
- Inventory S1b-O1..O5 open; VM queue `docs/vm-capture-queue.md`; C21 key 12 stays probable (VM queue item 11).
- Dashboard (`docs/build_data.py`) not regenerated since C4.
- Results that rest on `spec_transfersteps` stay unconfirmed until it runs again.

## 6. Persistent state and save/load

- No host save format yet; `src/game/ml/world_state.h` serialises the World for state hashes only (size guards there: update them with a comment whenever a World/Player/Team field is added).
- Not in the state hash (deliberately, until their integration step): `objective_latch`, `scene_active`, `club_job` (B7a step 6); `Player::stored_wage/value`, `Team::search`, `World::agents` (T7d); `manager_club`, `season_month`, `club_team_lineup`.
- Not yet in the World: the scout block (3 records + 32-entry table at +0x5AC), the Agent club plans, the user player table (EditData +0x1676324), the national-team job (+0x1798AB4).
- Obligation: `run_audit()` holds process-wide state and runs once per process; fix before repeated new-career, save/load or restart tests.

## 7. S2 items (do not interrupt current work)

From `docs/engineering-audit-2026-11-18.md` 10.2-10.4 and reviews: audit exit codes on aborted runs; ctest labels and correct 77 skips; generator use inside blocks; club-membership single storage; a RelWithDebInfo build dir; one read-only player view and match-result type before ME; `MlTables` split; `run_audit()` process state; agent conventions from the fork era; every World component one owner and one writer path; CMake consolidation, portability, headless builds.

## 8. VM and probes

- Probe VM = the **Unraid** Windows VM via `src/tools/vm.sh` (ssh), never Parallels. Probes run as scheduled tasks `pesprobeNN`; the session stages and starts them, the user only drives the game UI. Restore the user's saves after each probe (probe-state saves go to `C:\games\PES2021\probe6\save-backup-post-probeNN`).
- Probes 73 and 74 are done and the saves restored. No probe is staged.
- Unraid `/mnt/cache/pes2021-verify` exists, empty; no offload set up.

## 9. Repo and worktrees

- master f37a691 = origin/master. Untracked third-party mod folders in the main tree are never committed.
- Agent worktrees under `.claude/worktrees/` are clean and pushed (`private-reference/usage/worktree_state.sh`); `rebuild_names.sh` step 4 (Ghidra) fails there, so run steps 1-3 plus `check_names.py` in a worktree and the full script after merging.
- Pending user approvals: none outstanding. Next approval due at B7a step 6 (C7 move), T7d option promotion, B3 wiring.

Follow the efficiency rules in `CLAUDE.md`: one primary session, no forks, local scripts for bulk data, summaries only.
