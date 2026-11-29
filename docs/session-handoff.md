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

## Next actions, in order
1. B4: resume from its worktree (fix the free-pool drift from the exe, then T10).
2. B3: the scout host port.
3. B7: the owner objectives.
4. B1, B2, B5, B6, B10, per the triage.

Follow the efficiency rules in `CLAUDE.md` (one primary session, no forks, local scripts for bulk work).
