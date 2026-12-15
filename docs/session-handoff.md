# Session handoff (rolling operational snapshot)

Updated 2026-12-15, end of session 129. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27f; preserve c27f and c27foff; fresh-career references fc1c). Then resume at section 1 "NEXT (session 130)" and the queue in section 2.

Binding decisions: docs/user-decisions.md. Open obligations and limits: docs/s1b-obligations.md. Runtime questions: docs/vm-capture-queue.md. Evidence: FINDINGS.md (never read whole: `python3 -I src/tools/findings_index.py <regex>` then `--show <line>`).

Static research uses both binaries (CLAUDE.md "Cross-platform static research", guide v5 18.13); report cross-platform coverage. Keep strict fidelity: behaviour from the executable, no fitted rules, persistent state, shared implementations. Report default and PES_IA2_RETRY=1 results separately.

Use build-opt, focused tests while working, the full gates.sh run at each integration (never edit a worktree while its gate runs). Keep the verification log, seeds, handoff, runtime register and public dashboard current. Give short progress summaries and keep working. Stop only for blockers, VM interaction, significant regressions, baseline approvals or material architectural decisions.
```

## Handoff completeness (before saying "handoff updated")

1. `python3 -I src/tools/handoff_check.py` prints `ok` (it also warns when this file exceeds 200 lines or about 5,000 tokens).
2. Read sections 1-8 against what the session changed (state, decisions, limits, repo, backup, verification) and replace stale text.
3. Results go to their authoritative documents first (FINDINGS, verification log, criteria, `docs/s1b-obligations.md`,
   `docs/user-decisions.md`, `docs/vm-capture-queue.md`, `docs/public-progress.json`); the handoff only points to them.
4. After the handoff and FINDINGS are committed, refresh Hindsight (log `logs/hindsight_sync.log`, every part `accepted`):
   `python3 -I private-reference/hindsight_push.py state docs/session-handoff.md > logs/hindsight_sync.log 2>&1 && python3 -I private-reference/hindsight_push.py findings FINDINGS.md >> logs/hindsight_sync.log 2>&1; grep -c accepted logs/hindsight_sync.log`
   Add new or changed memory files, criteria docs, registers and plans to the same command.

## 1. Current state

- **NEXT (session 130):** (1) User wake date EditData +0x1674D94 on a separate branch (section 2 item 1). (2) Career settings
  coverage audit (item 2). (3) T7 local items as mandatory S1b work (item 3). (4) Locally actionable A7 closure items (item 4). While
  the VM is down, prioritise mandatory local work; runtime questions stay in the capture queue (no repeat investigation without new
  evidence); no optional research or documentation work (user, 2026-12-15). Every session report keeps the remaining S1b requirements
  visible, in the plain-English format.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
  Current workstream: A7, the user club's transfer lifecycle, plus the integrated simulation audits that S1b closure requires.
- **Session 129 (2026-12-15; Tracks B, C).** (1) IA2 deadline cause found and fixed: the game's ML_DayDriver clears the August-start
  flag EditData +0x1795D25 once the date reaches the season start (0x1413067E6); the port never did, so creation-started careers demoted
  every event-day window status 2 for the whole career. Merged 7767c0d (user approval), fresh references re-recorded as fc1c.
  (2) User agent inbox read (structure, producers, triggers, release); the routing question blocks the close (runtime row 27); nothing
  ported. (3) Slot lookups consolidated (one `slot_round_contract`, last round, kind 4 = any): merged ebf26cb, all gates SAME. (4) Merged worktrees removed.
  (5) Handoff consolidated into this snapshot plus `docs/user-decisions.md`, `docs/s1b-obligations.md` and runtime rows 25-28;
  CLAUDE.md consolidated (full previous text `docs/agent-instructions-reference.md`); FINDINGS kept whole with `findings_index.py`.
  Details: FINDINGS "Session 129".

## 2. Work queue (the only authoritative queue; in order)

1. **User wake date EditData +0x1674D94** (user decision 2026-12-15: implement on a separate branch, not promotion): only with all four
   writers established (0x140FA80B0's caller via vtable 0x1427FBB38 and its payload; UserClubTracker_SweepWakeDate 0x140F05840;
   ScoutComponent_StampListDate; ScoutComponent_Step's no-result branch), initialisation, persistence (rename / extend
   `World::scout_list_date`) and the window-status reader; otherwise the reader stays off with an explicit unsupported marker. Fix the
   over-restrictive "event 2 / 9 needs +0x1674D94" for dates other than today. Standard and idle audits, every difference explained,
   baseline change presented for approval. Reads so far: FINDINGS "session 128"; capture requirement: runtime row 26.
2. **Career settings coverage audit** (guide 18.12), fresh session: storage, default, values, save / load, readers / writers, simulation
   effect, port status and verification need for every career / ML setting.
3. **T7 (mandatory for S1b: guide 18 S1b row includes CPU transfers; acceptance A1-A8, guide 18.8)**, off by default and unpromoted
   until owner approval. Local items first: A1 unread paths, A6 club lists after a load, A8 FL27 static audit and five-season runs, the
   January shortfall (only with a lead); A3 independent game runs need the VM. Status per criterion: `docs/t7-promotion-assessment-2026-12-05.md`.
4. **A7 closure items** (`docs/s1b-obligations.md` B): CloseSlot side effects and the "End negotiations" command; the user agent's
   close of other-buyer negotiations (after runtime row 27 settles the routing); I3b (after row 25); response ordering and the two fee
   fields.
5. Remaining residuals by classification in `docs/s1b-obligations.md` B (M before O). Match engine work starts with guide 18.13 step 7.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 (Unraid, `src/tools/vm.sh`) unreachable since 2026-12-13: probe 103 (row 25) staged; do not retry repeatedly.
- **I3b:** an accepted incoming offer stops at `first_unsupported` (IA2 accept-offer paths end at that boundary); needs row 25.
- **Inbox close:** unported; scope depends on routing (row 27). Never reintroduce the old broad same-player close.
- **Wake date:** only the scout writer is held; the window-status reader for other dates is unsupported (row 26).
- **T7 agents** off by default and unpromoted; generator (`MlOptions::player_event_offers`) opt-in.
- Full list of explicit limits of merged work: `docs/s1b-obligations.md` C.

## 4. Outstanding user decisions

- None pending at handoff. The wake-date branch will need approval before any baseline promotion (user decision 2026-12-15).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v29 on master (`kWorldSaveVersion` 29; v28 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27f; scouting-off c27foff (read-only, hashes `c27f_refs.sha256`); fresh-career fc1c
  (`fresh.sh <tag> <tree> build-opt fc1c`; `fc1c_refs.sha256`, read-only; fc1b historical). Integrated references: FINDINGS "IA1" /
  "I2a". IA2 scenario runs are references only (`private-reference/ia2b/run.sh`), never baselines.
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 129 (2026-12-15): `ia2-deadline` merged and fresh references fc1c recorded (approved); handoff consolidation (this file)
  approved, not to be reopened without a concrete problem; session 130 order: wake date, settings audit, T7 local items, local A7
  closure items; T7 confirmed mandatory for S1b.
- Session 128 end (2026-12-15): wake date on a branch (no reader with an incomplete writer set; no promotion without approval); inbox
  investigated before any cleanup, no broad close; deadline failures reproduced, no fallback deadline; slot lookups consolidated only
  where offsets show equivalence (a difference is a gated fix); bounded items one session each, the settings audit not postponed.

## 7. Repository, branch, worktrees

- Session 129 end: main checkout on branch `master` (ebf26cb = merge of `slot-consolidate`, plus the session-129 handoff commit),
  pushed and verified with ls-remote; untracked third-party folders only.
- Worktrees: `ia2` on `slot-consolidate` (cd0064c, merged; free for the next branch: `git -C .claude/worktrees/ia2 checkout -b <branch>
  master`); `gate125` detached at ebf26cb (clean post-merge gate worktree: check out the merge commit detached, run gates.sh with it as
  tree); `eboot-enrichment` (locked, PS4 reference tooling); `agent-a063898532623c88a` (4 unmerged oracle commits: spec_scout_step.py),
  `agent-a8e57708e582e52ce` on `b4` (WIP, unbuilt), `s94unc` (unmerged release change, needs approval): kept for their unique work.
  Removed in session 129: i4, i4b, agent-ad764885393983d37, b4-t10 (no unique commits). IDA copy `private-reference/ida-bench/db/scan129.i64`
  deleted at session end.
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` in a
  worktree needs `--out` / `--ctest` with absolute `private-reference/remediation/` paths; seed rows need `seed_db.py`,
  `classify_relocated.py`, `sigs.py make`, `check_names.py` before the pre-commit hook accepts them (the Ghidra step of
  `rebuild_names.sh` runs on the main checkout only); IDA scans work on copies under `private-reference/ida-bench/db/` (session 129:
  `scan129.i64`, delete when done); PS4 lookups: `python3 -I .claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py win|fn|search ...`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 129, master ebf26cb, C27f)

- Post-merge s129pm2 / s129pm2off on master ebf26cb (detached `gate125`) vs c27f / c27foff: METRICS, LOG, STATE, STEPS, IDLE METRICS,
  IDLE LOG, IDLE STATE all SAME; ctest 151/151, 0 skipped; INPUTS UNCHANGED (e7ca37bd6c732e6d). Fresh s129pm2fc vs fc1c SAME (resume
  SAME). Earlier in session 129, all SAME: s129dl / s129dloff (3ddc148), s129pm / s129pmoff (7767c0d), s129sl / s129sloff (cd0064c).
  Rows in `docs/verification-log.tsv` (the log starts 2026-12-13; earlier results: FINDINGS session entries, previous handoff in git).
- IA2 (fresh career, `private-reference/ia2b/s129_*`): mixed 5 seasons default and PES_IA2_RETRY=1 both exit 0, 0 status violations,
  no deadline failures; the slot consolidation leaves IA2 mixed byte-identical.
## 8. Last clean verification (session 129, master 7767c0d, C27f)

- Post-merge s129pm / s129pmoff on master 7767c0d (detached `gate125`) vs c27f / c27foff: METRICS, LOG, STATE, STEPS, IDLE METRICS,
  IDLE LOG, IDLE STATE all SAME; ctest 151/151, 0 skipped; INPUTS UNCHANGED (e7ca37bd6c732e6d). Fresh s129pmfc vs fc1c SAME (resume
  SAME). Pre-merge s129dl / s129dloff on `ia2-deadline` 3ddc148 also all SAME. Rows in `docs/verification-log.tsv` (the log starts
  2026-12-13; earlier gate results are in the FINDINGS session entries and the previous handoff in git).
- IA2 (fresh career, `private-reference/ia2b/s129_*`): mixed 5 seasons default and PES_IA2_RETRY=1 both exit 0, 0 status violations,
  no deadline failures.
