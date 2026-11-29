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
  - Worktree `.claude/worktrees/agent-a8e57708e582e52ce` holds newer uncommitted B4 work. Check it with `git -C <worktree> status` before redoing anything.
- B7 (owner objectives): worktree `.claude/worktrees/agent-a4b0037659e412d5f`. Early reading only: 121 condition classes; the daily activation touches only flag-0 records 55..88.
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
