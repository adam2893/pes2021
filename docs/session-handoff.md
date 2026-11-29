# Session handoff (start a fresh session from this file)

Last updated: 2026-11-29, end of a long session. Read this, then `CLAUDE.md`, then only the docs a task needs.

## State
- Stage: **S1b** (daily and seasonal simulation). The following stages are S1c, S1d, S2, UI and ME (plan section 38). Batches B1-B10 are in `docs/s1b-triage-2026-11-29.md`, and the inventory is `docs/s1b-inventory-2026-11-28.md`.
- Baseline: **C4** (`private-reference/remediation/*_c4*`; `gates.sh <tag>` compares against it). Changes that move C4 need user approval, with a gate diff and earliest-divergence attribution (`PES_AUDIT_STEPTRACE`).
- master: pushed to `github.com/adam2893/pes2021` (verify with `git ls-remote origin master`).

## Work in progress (branches on the private remote)
- `s1b-wip-scout` (B3): `src/tools/oracle/spec_scout_step.py`. ScoutComponent_Step is exact under emulation on all three probe 66f steps (FINDINGS 2026-11-29).
  - Next: the host port. It needs about ten helpers and two World additions: the scout block (3 records plus the 32-entry tracked table at +0x5AC) and the user club's Agent plan.
- `s1b-wip-d4` (B4): the retirement roll (draw-exact on probe 40), with a free-pool regression (the IccEligible gate for free records).
  - Newer B4 work, an unbuilt `winter_switch.cpp` edit, is on branch `s1b-wip-b4` (057308c), worktree `.claude/worktrees/agent-a8e57708e582e52ce`.
  - B4 numbers to beat:
    - With the roll ported, retirements are 607-744 per summer, against the game's 746-775 and C3's 734-809.
    - The free pool grows 1,187 to 1,560 over five seasons.
    - Suspected cause (not confirmed): Competition_Team_IccEligible for a free record (slot 0 invalid) falls back to the user club and evaluates false in the audit world; probe 42's dump gives true.
    - Read the gate in Retirement_RollFlags 0x140FD0550 and Retirement_PostPlayerLeaves; compare with probe 42/45 dumps.
- B7 (owner objectives): worktree `.claude/worktrees/agent-a4b0037659e412d5f` has no code yet, and its reading was not written to disk.
  - Known: 121 condition classes; the daily activation touches only flag-0 records 55..88 (the reward ids).
  - Start from the FINDINGS entries on MLObjectives_DayStep (0x14132DC10) and the OwnerObjective records (0x1434C4630).

## UI (parallel research track; the stage itself comes after S2)
- Reports: `private-reference/ui/day3_2026-11-29/`, `day4_...`, `day5_.../report.md`.
- Reference screenshots of the main menu and Choose Lineup Type: `private-reference/ui/shots/`.
- Done:
  - the AFP placement model, the frame-label table and the label-stop rule;
  - the slot-origin fix and the WFNT text blitter;
  - the compositor (`src/engine/ui`, `src/tools/afp_render`).
- Next:
  - the runtime scroll layout of `_page` / `uirScroll` (the main-menu screenshot shows the resting grid: 4 + 3 tiles in the upper left);
  - the per-tile icon index and text binding;
  - the AS3 frame-script layer.
- `s1b-wip-ms67`: merged (user-match lineup flag).

## Open tooling items
- `spec_transfersteps` (probe 65) spins at 0x1414BB790, a team-table scan. This predates the page-slack fix and is not traced.

## VM
- The probe VM is the **Unraid** Windows VM, reached with `src/tools/vm.sh` (ssh). Never use the local Parallels VM.
- Probes run through scheduled tasks `pesprobeNN`, which can be recovered remotely (see memory `probe-vm-is-unraid`). The session starts and copies probes itself; the user only drives the game UI.
- Queue: `docs/vm-capture-queue.md`. One combined session is planned at the end of the S1b offline reads.

## In flight at session end (2026-11-29, latest)
- **B4 / D4, resumed in worktree `.claude/worktrees/agent-ad764885393983d37`.** Branch `s1b-wip-d4` is at **84cb574**: master 53c4f76 merged into 94bdc18, pushed.
  - Candidate fix for the free-pool drift (94bdc18, **unverified**):
    - Cause found by the D4 agent: the audit harness hands the user club to the CPU (it clears `Team::user`), so the retirement roll's and Retirement_PostPlayerLeaves' fallback to the manager's club (EditData_FindTeamByKind kind 3) found no team.
    - The fix adds `World::manager_club`, set in construct_world and editdata, and `detail::manager_team()`, used in season_switch and winter_switch.
    - `World::manager_club` is not in the state baseline (`world_state.h`).
  - A verification chain was started in that worktree:
    - build (`-j2`);
    - focused ctest `retire_flag|ml_season|ml_consistency|ml_day_replay|renewal|winter`;
    - `sh private-scratch/gates.sh d4f`, the worktree audit compared with **C4** (outputs `private-scratch/audit5_d4f.{tsv,log}`, `state5_d4f.tsv`).
    - If those outputs are missing or incomplete, rerun the chain: it may have stopped when this session ended.
  - Acceptance:
    - focused tests pass;
    - retirements per summer near the game's 746-775 (C4: 735-821; before the fix 607-744);
    - the free pool stays near C4's 1,148-1,256 instead of drifting up to about 1,560.
    - C4 will move: attribute the earliest divergence (`PES_AUDIT_STEPTRACE`), write the gate diff, and ask the user for approval before merging.
  - Then the rest of B4 (T10, D4 January moves, D5/D6, T7 map). `s1b-wip-b4` (057308c) holds a separate unbuilt `winter_switch.cpp` edit from the B4 agent. Diff it against `s1b-wip-d4` before reusing it.
- The guide consistency update is committed (53c4f76): precedence, superseded markers, fidelity terms, S2 and ME scope in guide 18.2a.

## Next actions, in order
1. B4: resume from its worktree (fix the free-pool drift from the exe, then T10).
2. B3: the scout host port.
3. B7: the owner objectives.
4. B1, B2, B5, B6, B10, per the triage.

Follow the efficiency rules in `CLAUDE.md` (one primary session, no forks, local scripts for bulk work).

## Supplement (end of session 2026-11-29)

### 1. Commits, worktrees, unpushed work
- master `8c34eb5` (this file's commit follows it), pushed. The main tree has no tracked changes; the untracked folders are third-party mods, never committed.
- Active branches on origin:
  - `s1b-wip-scout` 5c20c0c (B3, worktree `.claude/worktrees/agent-a063898532623c88a`);
  - `s1b-wip-d4` 94bdc18 (D4: roll port plus the uncommitted edits saved at session end, not built; worktree `agent-ad764885393983d37`);
  - `s1b-wip-b4` = `b4` 057308c (B4: merged master plus a `winter_switch.cpp` edit, not built; worktree `agent-a8e57708e582e52ce`);
  - `s1b-wip-ms67` cced278 (merged; dc5d37c is the merged head).
- Every agent worktree is clean and pushed (`private-reference/usage/worktree_state.sh` prints the state).
- The agents' gitignored scratch (scripts, gate diffs, notes) was copied to `private-reference/agent-scratch/<worktree>/` (4.3 MB). Nothing was deleted.
- `private-reference/wt/old` is an older detached worktree with one modified test file; it was left as is.
- The `s1b-pending-*` and `worktree-agent-*` branches on origin are already merged, or have been superseded by the branches above.

### 2. Last verification
- Gates on merged master (`ms67`, 2026-11-29): ctest **103/103 passed**, none skipped in the main tree; ml_audit exit 0; metrics, log and state byte-identical to **C4**; `check_names` 1141 cited, 0 gaps (after the skip row for 0x1414BB790).
- Worktree builds skip `pesemu_relocated` and `names_cover_findings` without the main tree's `db/functions.sqlite`; agents copied it in.
- Open failure: `spec_transfersteps` (below). No failing ctest.

### 3. spec_transfersteps diagnostic plan (root cause unknown; do not assume one)
- Symptom: on probe 65 `ts65b.dmp` it reaches the 3e9 instruction limit at rip 0x1414BB790, inside a team-table scan (the handle compare). The generator differs from the capture. It is identical with the pesemu from before the page-slack fix, so it is older than that fix.
- Plan:
  1. Bisect pesemu.py, state.py and prod_driver/`oracle_prod` history for the last commit where the spec returned.
  2. At that commit and at HEAD, trace the call stack at the first entry of the 0x1414BB72F function and its loop bound (team count +0xD0BCEC) and targets (r12/r15).
  3. Compare the two runs' first diverging call or read.
- Keep fail-closed handling: never default an unknown read to make it pass.
- Results that rest on this spec stay unconfirmed until it runs again (FINDINGS 2026-11-29, re-check entry).

### 4. Persistent World state and save/load obligations
- The World does not yet carry these runtime components, which the game keeps outside EditData:
  - the scout block (3 records plus the 32-entry tracked table at +0x5AC);
  - the Agent club plans;
  - the user player table (EditData +0x1676324, D2b);
  - the duty and status date (+0x1789474, now loaded).
  - Each needs a World field, an initialiser from creation (for example ScoutComponent_InitBlock 0x140F1C8F0), the in-season writers ported, and a dump loader for tests.
- Save/load:
  - No host save format exists yet. `tests/game/world_state.h` serialises the World for state hashes only, so it is the starting point.
  - Obligation from 2026-11-18: `run_audit()` holds process-wide state and can run once per process. Fix it before repeated new-career tests, save/load tests or restarting careers in the app (`docs/engineering-audit-2026-11-18.md` sections 6-7; `docs/state-duplication-findings-2026-11-18.md` for the club-membership representations).
- Audit item for S2: every World component must have one owner and one writer path.

### 5. UI: scope the AS3 runtime early, work sequentially
- The frame scripts are AVM2 bytecode. Two builtins are used (0x440, read as stop; 0x442, read as goto-label). Interpreter dispatch is at 0x1429BEA60 (UI day 4 and day 5 reports).
- Scope the AS3 runtime early, before more screens: which opcodes, classes and natives the menus use; interpreter versus reimplementation. A playable-UI estimate is not possible until this is done.
- Do UI research by switching tasks sequentially in the main session between batch integrations, not with parallel agents (CLAUDE.md efficiency rules).

### 6. S2 items from the external review
- Reference: `docs/engineering-audit-2026-11-18.md` sections 10.2-10.4; the step 8 split of `run_day` is done (section "Where the code is now").
- Still to verify or do in S2:
  - audit exit codes on aborted or stalled runs (6.4);
  - ctest labels `unit` / `game` / `audit` and correct 77 skips (6.2);
  - every generator use inside a block (3.2);
  - club-membership single storage (5.1);
  - a `RelWithDebInfo` build directory (not present in CMakeLists.txt);
  - one read-only player view and match-result type before ME (10.4);
  - `MlTables` split for match constants;
  - the `run_audit()` process state;
  - competing agent conventions (fork-era code) to review in S2.
- Status of each step is in git history and is not re-verified here; S2 starts by checking them.

### 7. Approvals, hypotheses, workarounds, obligations
- **Pending user approvals:** none. U3 and C21 were approved and merged as C4. B4 will need approval (it moves C4).
- **Unresolved hypotheses:**
  - B4's free-pool drift comes from IccEligible for free records (not confirmed);
  - probe 40 span 1 (the CL final from the match screen) may involve the live-object path;
  - how the scout tracked table gains entries over time (not read);
  - C21 key 12 stays **probable** (VM queue item 11).
- **Temporary workarounds in research code (not production):**
  - 66f's tracked table is rebuilt from logged IsTracked results;
  - the scout spec reused 66c's plan for 66e;
  - user matches are exercised by quick-sim only.
- **Verification obligations:**
  - inventory S1b-O1..O5 (O6 closed);
  - the VM queue (`docs/vm-capture-queue.md`);
  - the dashboard (`docs/build_data.py`) has not been regenerated since C4. Regenerate at the next commit that changes status.

### 8. Autonomous continuation
Proceed through the batches in `docs/s1b-triage-2026-11-29.md` (B4, B3, B7, then B1, B2, B5, B6, B10) without stopping for confirmation between them.
- Stop only for:
  - a change that moves C4 (present the gate diff and attribution, then continue with independent work while it waits);
  - a genuine blocker;
  - a VM capture (stage it, start it when the user is at the VM).
- Keep the fidelity rules: no fitted rules, no premature closure, executable-derived and verified.
- Follow the efficiency rules: one primary session, sequential, local scripts, summaries only.
- Commit research and production separately, push and verify with `git ls-remote`.
