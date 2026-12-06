# Session handoff (start a fresh session from this file)

Consolidated 2026-12-06 (session 93, after C25). This file holds only the current state and the work queue. History is in `FINDINGS.md`
and git: the previous long-form handoff (sessions up to 93, every per-session "NEXT SESSION START" block, B5/B6/B7/B10 histories) is
`git show 8f033a4:docs/session-handoff.md`; the one before the 2026-12-01 consolidation is `git show f37a691:docs/session-handoff.md`.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v4.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c25). Then resume at "Work queue" in the handoff.

Continue on your own through the approved S1b roadmap. Keep strict fidelity: behaviour taken from the executable, no fitted rules, persistent state, shared implementations.

Use the optimised verification workflow: build-opt, focused tests while working, and the full gates.sh run at each integration. Give me short progress summaries (stage, what's done, what's next) and keep working. Stop only for blockers, VM interaction, significant regressions or baseline approvals.
```

## 1. Current state

- **Stage:** S1b (daily and seasonal simulation). Then S1c (compatibility shortcuts), S1d (news and narrative), S1e (career lifecycle),
  S2 (architecture and quality audit), UI, ME (plan section 38; `docs/ml-career-lifecycle-plan.md`). Triage `docs/s1b-triage-2026-11-29.md`.
- **Baseline: C25** (user decision 2026-12-06): C24 plus B10b's training kind (`ml::training_default_kind`, rule from the PS4 twins,
  4,233/4,233 Windows captured kinds; FINDINGS "session 93", `private-reference/b10b/evidence_s93.md`). The idle audit scouts with probe
  92's block as a fixture (C24 decision).
- **References:** `c25off` = C25 code with scouting off (PES_AUDIT_SCOUT=off; use it for a scouting-off regression gate). Historical,
  kept, not gate targets for current code: c24 (scouting on, before the kind), c23 (scouting off, before the kind), c18 and older
  (FINDINGS "baseline Cnn" entries). Their idle audits differ from current code by design.
- **Gates:** `sh private-reference/remediation/gates.sh <tag> [tree] [build-dir] [baseline]`; defaults main tree, `build-opt`
  (-O2 -g, asserts on, ccache), baseline c25. Runs build, full ctest (without `audit_five_seasons`), tracked known failures apart, the
  five-season audit with step trace, the idle-user audit; compares metrics, log, state, steps.
- **Last verification (master 8f033a4, 2026-12-06):** `rebuild_names.sh` 0 gaps (1,482 cited); full ctest 131/131 (section 8); gates s93master = C25 on every gate (standard and idle: METRICS, LOG, STATE, STEPS SAME).
- **Tracked known failures:** none (`split_stage_e2e` passes since C16; no test carries the `known_failure` label).
- **Rules of thumb:** never build in `build-opt` while gates run there; run `src/tools/rebuild_names.sh` before gates when FINDINGS or
  seeds changed, and after a checkout or merge that touches seed files (a stale db fails `names_cover_findings`); the post-commit hook
  pushes HEAD (log `logs/autopush.log`), a merge commit does not trigger it: push master by hand after a merge and verify with
  `git ls-remote origin master`. Focused tests need absolute `PES_DATA` and `PES_PRIVATE`
  (`PES_DATA="/Users/Adam/Documents/pes2021/eFootball-PES-2021/eFootball PES 2021/Data" PES_PRIVATE=/Users/Adam/Documents/pes2021/private-reference`).
- **Decompilers:** IDA is the default reader (`src/tools/ida_query.py --platform win|ps4` on copies in `private-reference/ida-bench/db/`:
  `native.i64`, `ps4.i64`; MCP `ida-pro` through `ida_mcp_guard.py`); Ghidra for automation and second readings (CLAUDE.md "Decompilers").
  PS4 findings go to `db/seeds/ps4/functions.tsv` (three confidences); PS4-derived logic enters `src/game/` only with Windows corroboration.

## 2. Work queue (in order)

1. **U9 / B10b: `ML_UserClub_DailyPointsRoll` 0x1412DF260** (user instructions 2026-12-06, three stages, each separately testable):
   - Stage 1, training entry state: +0x158 and +0x15C (semantics, widths, initial values, writers, consumers; Windows static and
     captures first, PS4 only as a supplement, no PS4 offsets carried over). Add them to `World::TrainingEntry`, loader, save/load,
     state hash; cover creation, re-initialisation, regeneration, existing players, career/session persistence; verify against the
     captures before any behaviour is wired. Known so far: SetKindWeights stores +0x158 = PlayerDev_StyleKey(record) and +0x15C = 0x28
     when that is non-zero, else 0 (Windows decompile, probable).
   - Stage 2, DailyPointsRoll (3,934 bytes, 811 decompile lines; copy in `private-reference/b10b/ida/win/0x1412df260.json`): read it
     completely with its helpers; it calls the helper as (&entry +0xF8 kind, &style = 0), the kind->style inverse branch (PS4
     idx_by_kind table), and compares the style with +0x158. Account for every draw (generator, order, bounds, conditions). Acceptance
     criteria before code; replay probe 81 leg B (per player, state writes, draw sequences); name branches without evidence.
   - Stage 3, integration: session save/load and career restart; gates against C25 and c25off; earliest-divergence attribution; stop
     for approval before a new behavioural baseline.
2. **T7 (CPU agents, `MlOptions::agent_transfers`, default off, not promoted):** open A3 (late July), A7 (user branches), A8; the club
   lists after a load are a shortcut (not verified); January permanent deals 219 vs 244. Assessment
   `docs/t7-promotion-assessment-2026-12-05.md` (verdict not ready); plan `private-reference/t7/plan_t7d.md`. Promotion needs a gate diff
   and user approval.
3. **B3 residuals (scouting wired behind `MlOptions::scout_day`, host default off):** the season start writer at a switch, the gate date
   branch, +0x17B5788 high bits, career-load scout initialisation, user-club negotiations/offers (A7). Uncaptured Step cases: grades 7/8,
   a preference rejection, a kept tier-1 player, the R shuffle with n > 1. Notes `private-reference/b3/notes.md`.
4. **B7a residuals:** about 95 objective classes static-only (no capture activity); pending rename check of
   `OwnerObjective_NextMatch_GetRegulationKind` 0x140ED6CE0 (returns a regulation id, not a kind; behaviour already correct).
5. **B10 residuals:** D2b gates 1, 2, 18-21 unsupported (tracked, `private-reference/b10/notes.md`; assess before playable ML); OPEN-1
   tie order deferred (user accepted); mid-season joiners; the match term (needs ME's result record).
6. **S1d:** the event-0x19 keep purge (needs ML_DayDriver's r13d and cStack_7c7) and message 0x1B's own free are outstanding; do not
   infer them (`private-reference/s1d/notes.md`).
7. **B5:** reg 131 refill (L); C2 (European play-off held clubs) deferred to VM queue row 15.
8. **VM captures:** rows not staged in `docs/vm-capture-queue.md` (3, 5, 7, 8, 10, 11, 14-18). The user is at the VM when needed;
   probes via `src/tools/vm.sh` (Unraid VM), restore saves after each probe.

## 3. Outstanding limitations of recent work (keep explicit)

- B10b kind (C25): +0x158 / +0x15C not modelled; DefaultKind's 30 (record missing) not modelled (unreachable behind KindGate);
  user-selected kinds >= 0x16 have no capture coverage (the game resets the kind wherever InitTraining runs; the port does the same,
  only there); PS4 eboot patch identity unresolved (game-version string 1.00.00; user: v1.08 or v1.03); no Windows static reading of
  DefaultKind / DefaultKindHelper (relocated bodies, not allowlisted).
- B3: probe 92's scout block is an audit fixture for the probe38/edit38_1 start, not evidence of a career load's scout state. The +0xE8
  ratings are saved in session snapshots only.
- Pinned exe is 1.01.00; the 1.07.02 update exe and the PS4 eboot are other versions: no assumed equivalence.

## 4. Obligations before playable Master League acceptance

- Gate E management lifecycle (club change, national job, dual jobs, resignation) end to end against captures; S1d N0-N5 and S1e L0-L5
  (`docs/ml-career-lifecycle-plan.md`, VM queue rows 16-18).
- Physical save-file integration (file I/O, host commands), restart semantics (agents' layers on a game load, host boot seeding of both
  generators), save-format migration (older versions are refused today).
- In-process career load vs load after restart: only the restart case is modelled; both need verification.
- Idle-user audit invariants (roster below 11/18, owner field) must be resolved; unsupported D2b gates assessed.
- Results resting on `spec_transfersteps` stay unconfirmed until it runs again (it spins at 0x1414BB790).

## 5. Persistent state and save/load

- Host save format `src/game/ml/world_save.{h,cpp}`: `save_career` (persistent state, fresh-process values for generators, latch,
  renewal table, agents' layers) and `save_session` (everything). Every new World field: `world_state.h` (hash, size guards), the
  loader, `world_save.cpp` (field saved, `kWorldSaveVersion` raised).
- Not in the World yet: the Agent club plans, the national-team job (+0x1798AB4), user training entry fields other than those in
  `World::TrainingEntry` (+0x158, +0x15C are next), the record word at +0x1676324 + 0x186A4 and the second table at +0x72B24.

## 6. User decisions in force (details in CLAUDE.md, FINDINGS and memory)

- 2026-12-06: C25 accepted; C24 / C23 historical; host `scout_day` default stays off; T7 not promoted; no new tooling investigation.
- 2026-12-06: IDA default reader, Ghidra for automation; PS4 namespace rules (CLAUDE.md "Decompilers").
- 2026-12-04 review: shared match-result record (Match::result); T7 no fitting (keep process 12's 65 floor); S1d engine vs UI split.
- 2026-12-01: fidelity policy (guide 18.5); raw addresses only as provenance; AS3 scoping before S2, bounded.

## 7. VM, repo, worktrees

- Probe VM = the Unraid Windows VM (`src/tools/vm.sh`), never Parallels. No probe is staged. Zombie PES2021 processes may remain after
  probes; kill them before a restore.
- Untracked third-party mod folders in the main tree are never committed. Agent worktrees under `.claude/worktrees/` are older and
  clean; `rebuild_names.sh` step 4 (Ghidra) fails in a worktree (run steps 1-3 plus `check_names.py` there, the full script after merging).
- Branch `s93-b10b-kind` is merged (kept on the remote). `private-reference/` is its own repo, backed up nightly to Gitea.

## 8. Session 93 clean verification

- 2026-12-06, master 8f033a4: `rebuild_names.sh` exit 0, check_names 1,482 cited / 0 gaps; build ok; full ctest (without
  `audit_five_seasons`, no known-failure label in use) **131/131 passed**, 0 failed, 0 skipped (334 s;
  `private-reference/remediation/ctest_s93clean.txt`).

Follow the efficiency rules in `CLAUDE.md`: one primary session, no forks, local scripts for bulk data, summaries only.
