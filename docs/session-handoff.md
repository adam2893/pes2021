# Session handoff (rolling operational snapshot)

Updated 2026-12-17, session 130. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27g; preserve c27g and c27goff; fresh-career references fc1d). Then resume at section 1 "NEXT (session 131)" and the queue in section 2.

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

- **NEXT (session 131):** user order 2026-12-17 (`docs/user-decisions.md`): (1) career settings coverage audit (item 1, fresh
  session); (2) AcceptRenewals placement and the local A7 closure items (item 2); (3) T7 (item 3); (4) runtime queue when the VM returns;
  (5) final integrated S1b acceptance audit. Mandatory local work only; no optional research. Keep the remaining S1b requirements
  visible in every report, in the plain-English format.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
  Current workstream: A7, the user club's transfer lifecycle, plus the integrated simulation audits that S1b closure requires.
- **Session 130 (2026-12-17; Tracks B, C).** User wake date EditData +0x1674D94: every writer and the reader read (Windows), the sweep
  and the scout no-result write ported, the reader consults the field only for today. Merged 8082cb8 with user approval; references
  re-recorded as c27g / c27goff / fc1d (log-only change: the obsolete diagnostic lines). Found: AcceptRenewals 0x140F04540 runs later in
  the game (ML_DayDriver, August-flag gated) than in the port. Details: FINDINGS "Session 130".

## 2. Work queue (the only authoritative queue; in order)

1. **Career settings coverage audit** (guide 18.12; user scope 2026-12-17 in `docs/user-decisions.md`): inventory career / ML /
   relevant system settings; per setting: storage, default, permitted values, save / load, readers / writers (actual consumers),
   simulation effect, port status, verification need. Implement missing simulation-relevant settings from executable evidence, bounded
   to mandatory S1b, each on a gated branch (baseline change -> approval); presentation-only settings recorded for the UI milestone;
   tests for default and non-default values; PS4 reference where clearer. Regression controls c27g / c27goff / fc1d.
2. **AcceptRenewals placement, then A7 closure items** (`docs/s1b-obligations.md` B): first UserClubTracker_AcceptRenewals 0x140F04540's position (game: ML_DayDriver after the wake-date sweep, skipped while the August-start flag is set; establish the order with the static reading and probe 51's timing, focused tests, earliest-divergence analysis, gated); then CloseSlot side effects and the "End negotiations" command; the user agent's
   close of other-buyer negotiations (after runtime row 27 settles the routing); I3b (after row 25); response ordering and the two fee
   fields.
3. **T7 (mandatory for S1b: guide 18 S1b row includes CPU transfers; acceptance A1-A8, guide 18.8)**, off by default and unpromoted
   until owner approval. Local items first: A1 unread paths, A6 club lists after a load, A8 FL27 static audit and five-season runs, the
   January shortfall (only with a lead); A3 independent game runs need the VM. Status per criterion: `docs/t7-promotion-assessment-2026-12-05.md`.
4. Remaining residuals by classification in `docs/s1b-obligations.md` B (M before O). Match engine work starts with guide 18.13 step 7.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 (Unraid, `src/tools/vm.sh`) unreachable since 2026-12-13: probe 103 (row 25) staged; do not retry repeatedly.
- **I3b:** an accepted incoming offer stops at `first_unsupported` (IA2 accept-offer paths end at that boundary); needs row 25.
- **Inbox close:** unported; scope depends on routing (row 27). Never reintroduce the old broad same-player close.
- **Wake date (merged 8082cb8):** the menu writer (TeamSelectRequest dialogs) has no port producer; MLStepContext_Flag4 taken as clear.
- **T7 agents** off by default and unpromoted; generator (`MlOptions::player_event_offers`) opt-in.
- Full list of explicit limits of merged work: `docs/s1b-obligations.md` C.

- **Unraid down (2026-12-17):** VM and the Hindsight server unreachable (HTTP 523). Hindsight refresh for session 130 pending: run the
  section "Handoff completeness" item 4 command once the server is back (no polling). The repo stays authoritative.

## 4. Outstanding user decisions

- None pending.
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v29 on master (`kWorldSaveVersion` 29; v28 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27g; scouting-off c27goff (read-only, hashes `c27g_refs.sha256`); fresh-career fc1d
  (`fresh.sh <tag> <tree> build-opt fc1d`; `fc1d_refs.sha256`, read-only). c27f / c27foff / fc1c kept as the previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 130 end (2026-12-17): integration accepted; wake date closed subject to game verification (row 26); settings audit scope
  recorded; Hindsight outage must not block work.
- Session 130 (2026-12-17): `wake-date` merged; references c27g / c27goff / fc1d for the removed diagnostic lines only; order after
  integration: settings audit, renewal order and A7 closure, T7, runtime queue (VM), final S1b acceptance audit.
- Session 129 (2026-12-15): `ia2-deadline` merged and fresh references fc1c recorded (approved); handoff consolidation (this file)
  approved, not to be reopened without a concrete problem; session 130 order: wake date, settings audit, T7 local items, local A7
  closure items; T7 confirmed mandatory for S1b.
- Session 128 end (2026-12-15): wake date on a branch (no reader with an incomplete writer set; no promotion without approval); inbox
  investigated before any cleanup, no broad close; deadline failures reproduced, no fallback deadline; slot lookups consolidated only
  where offsets show equivalence (a difference is a gated fix); bounded items one session each, the settings audit not postponed.

## 7. Repository, branch, worktrees

- Session 130: main checkout on `master` (8082cb8 = merge of `wake-date`, plus records and this handoff), pushed and verified with ls-remote. Session 129 end: main checkout on branch `master` (ebf26cb = merge of `slot-consolidate`, plus the session-129 handoff commit),
  pushed and verified with ls-remote; untracked third-party folders only.
- Worktrees: `ia2` on `wake-date` (a4118bc, merged; free for the next branch: `git -C .claude/worktrees/ia2 checkout -b <branch>
  master`); `gate125` detached at 8082cb8 (clean post-merge gate worktree: check out the merge commit detached, run gates.sh with it as
  tree); `eboot-enrichment` (locked, PS4 reference tooling); `agent-a063898532623c88a` (4 unmerged oracle commits: spec_scout_step.py),
  `agent-a8e57708e582e52ce` on `b4` (WIP, unbuilt), `s94unc` (unmerged release change, needs approval): kept for their unique work.
  Removed in session 129: i4, i4b, agent-ad764885393983d37, b4-t10 (no unique commits). IDA copy `private-reference/ida-bench/db/scan129.i64`
  deleted at session end. Session 130's `wake130.i64` deleted.
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` in a
  worktree needs `--out` / `--ctest` with absolute `private-reference/remediation/` paths; seed rows need `seed_db.py`,
  `classify_relocated.py`, `sigs.py make`, `check_names.py` before the pre-commit hook accepts them (the Ghidra step of
  `rebuild_names.sh` runs on the main checkout only); IDA scans work on copies under `private-reference/ida-bench/db/` (session 129:
  `scan129.i64`, delete when done); PS4 lookups: `python3 -I .claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py win|fn|search ...`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 130, master 8082cb8)

- Post-merge s130pm / s130pmoff on master 8082cb8 (detached `gate125`) vs c27f / c27foff: METRICS, LOG, STATE, STEPS, IDLE METRICS,
  IDLE STATE SAME; IDLE LOG exactly 688 / 700 removed obsolete diagnostic lines (approved); ctest 152/152, 0 skipped; INPUTS UNCHANGED
  (a151734396f639e3). Fresh s130pmfc vs fc1c: METRICS, STATE, STEPS, RESUME STATE SAME, LOG -872 (and resume -872) same lines. These
  runs are the c27g / c27goff / fc1d references. Rows in `docs/verification-log.tsv`.
- IA2 (fresh career, `private-reference/ia2b/s130_*`): mixed 5 seasons default and PES_IA2_RETRY=1 both exit 0, no violations, metrics
  byte-identical to session 129.
