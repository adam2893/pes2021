# Session handoff (start a fresh session from this file)

Consolidated 2026-12-01 (master f37a691, pushed); section 2-3 updated at 6f63ce1. History lives in `FINDINGS.md` and git; this file holds only current state.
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

State on 2026-12-01 (master 6f63ce1, pushed):
- **Native, verified against captures (probable beyond the cases):** classes DummyJudge, ScDomestic, ScUefa, LgScWin, UefaScWin, ICCStart, ICCWin, Lg1stFixture, Lg1stFixtureWin, LeagueWin, SSCompeChamp; `regulation_complete`, `leader_or_winner`, `team_match_outcome` (single-leg only), `objective_match_today` (block builder, behavioural), `objectives_match_tasks` (EvaluateMatchTasks; caller ML_UserMatch_PostFlow -> 0x14132E2A0). ctest `objectives_probe74` (18), `objectives_probe43` (12: activations, results incl. two failures, 30-day resets, probe 40 season end); 284-dump scan of 55/87 (0 mismatches).
- **Wired behind `MlOptions::objective_cycle` (default off)**, audit `PES_AUDIT_OBJECTIVES=1`, outcomes `PES_AUDIT_OBJLOG=<file>`. Gate diff `private-reference/b7/b7a_gate_diff.md`: on = metrics/log/steps equal C7, state differs only in the objective states.
- **Not done:** about 110 classes (unsupported, reported); 0x14132E2A0's work after EvaluateMatchTasks; two-leg `team_match_outcome`; type-6 `regulation_complete`; `OwnerObjective_CounterRewrite` (0x140EC2880); news posts and AssignSeason / owner meeting (S1d, B7b); state hash for full records, `objective_latch`, `scene_active`, `club_job`.

## 3. Next actions, in order

1. **Approval pending (user):** promote `objective_cycle` to the default (C7 -> C8) per `b7a_gate_diff.md`, and extend the state hash (full records, latch, scene flag, club job) in the same baseline move or a separate one.
2. While waiting: more condition classes by evidence (cond_inputs.tsv; probe 43/74 cover only 4, 5, 6, 14, 55, 87); id 2 and 15..34 (match tasks).
3. Then the remaining roadmap: B4/T7 residuals (below), B3 wiring, B1, B2, B5, B6, B10.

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
- Pending user approvals: B7a `objective_cycle` promotion (C7 -> C8). Later: T7d option promotion, B3 wiring.

Follow the efficiency rules in `CLAUDE.md`: one primary session, no forks, local scripts for bulk data, summaries only.
