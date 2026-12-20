# Session handoff (rolling operational snapshot)

Updated 2026-12-20, session 138. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27i; preserve c27i / c27ioff, c27h / c27hoff and c27g / c27goff; fresh-career references fc1h; IA2 ia2s138). Then resume at section 1 "NEXT (session 139)" and the queue in section 2.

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

- **NEXT (session 139):** follow the user decision "Session 139 direction" (`docs/user-decisions.md`): (1) the VM input replayer as
  reusable infrastructure (`docs/vm-input-replayer-criteria-2026-12-20.md` R1-R6; R4, the ten-day Proceed test, needs the user once and
  gates any capture use); (2) the exchange-player contract-release correction (queue item 2); (3) the dashboard schema change (queue item
  3); then rows 13 / 28 with the replayer and the rest of the runtime programme. S1b acceptance stays PAUSED. I3b's acceptance probability
  stays runtime-unverified (row 33); probe 104's 11 / 11 is one save, not a rule. Backups checked in session 138: no late-December save;
  the 16/3/2021 Liverpool save (`save-backup-2026-11-06` ML00000000) predates 25 May 2022 for row 28.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
  Current workstream: A7, the user club's transfer lifecycle, plus the integrated simulation audits that S1b closure requires.
- **Session 138 (2026-12-20).** I3b merged (15aa65a; criteria `docs/a7-path-i3b-criteria-2026-12-20.md`; FINDINGS "Session 138"):
  ComAgent_RoundUsesWindowEnd has no PlayerContract test in ML, so the flush answers the incoming PC at once (one Below(100), AnswerGuard
  fails: IncludesPlayer reads the ref vector); the user's accept runs ProcessDeal -> PostDeal_B (`agent_process_deal`). IA2: the
  2020-07-16 accept-offer boundary is gone; new first boundary 2020-07-20 (incoming PC refused / countered: fail closed); ia2s138 promoted
  (approval). Row 27 answered statically (the Agent entity holds UserCoachAgentComponent in ML; 0x10C0015/16 go to the tracker entity:
  no inbox close on a purchase); row 26 side result: the ML slot-18 writer does not write the wake word (`private-reference/t7/row27/notes.md`).
- **Session 137 (2026-12-20).** V5-1 merged (e02dbd9, ia2s136); runtime reconciliation; probes 104 (I3b state) and 105 (A2).
- Earlier sessions: FINDINGS and `git log` (session 136: a1-paths, a1-regens, probe103-replay, T7-A8-1 merged, C27i / c27ioff / fc1h).

## 2. Work queue (the only authoritative queue; in order)

1. **VM input replayer (approved, sessions 138-139):** implement and test per `docs/vm-input-replayer-criteria-2026-12-20.md` (R1-R6,
   R4 needs the user once), then use it for the long legs (rows 13, 28). Keep Sider / online proxy DLLs out of the probe VM.
2. **Exchange-player contract-release correction (M):** `agent_on_unregistered`'s LABEL_32 uses the TeamContract's own player; the game's
   TeamContract_IncludesPlayer reads the +0x18 ref vector (`docs/s1b-obligations.md` C, session 138). Fix with a test and gates.
3. **Dashboard schema change (approved, session 139 direction):** extend `docs/public-progress.json` (schema 3), `docs/build_data.py`
   and `docs/index.html` so each subsystem states implemented, statically supported, runtime-confirmed behaviour and outstanding
   uncertainties as separate fields; migrate every area, keep `build_data.py --check` passing, review each entry (never invent a status).
4. **Targeted A2 rerun (group A2b):** row 33 (incoming PC answer: AnswerOffer / AcceptChance returns on a PC of a user player, the
   follow-up after a counter or refusal; user approval "Session 138 I3b"), row 27 optional confirmation (breakpoint 0x140F3F570 logging
   message ids during a purchase), row 26 (the wake word's 31/8 writer: watch the sweep, not 0x140FA80B0), row 31 positive evidence,
   V5-1-V1 write watch once the day-advance object address is known. Static first: Coach slot 17 0x140FA6830 (TargetDeadline's ML
   counterpart) unread.
5. **VM groups (mandatory, keep all visible):** check VM save backups first; B2 (26/6/2022 save: rows 32, 20), C (7/3/2023, no debugger:
   rows 23, 11, T7 A3), B3 January pass (row 13; December save or long sim), D new careers (rows 28, 29, 30, 5), T7 A8 FL27
   five-season run. Stage and start autonomously; the user only for manual steps.
6. **Reconciliation R1 / R2:** rows 1 and 6 criterion by criterion; correct `docs/vm-capture-queue.md` (rows 19, 13, 6, 1, 25, 26, 27,
   31, A2 status as "captured, criteria open"); sync obligations, acceptance matrix, dashboard.
7. **Housekeeping:** PS4 enrichment refresh (`src/tools/enrich/refresh.sh`; clears the dashboard PS4 flag 70 vs 67); `private-reference/ida-bench/db/s134.i64`
   once the row-27 follow-up no longer needs it.
8. **Then:** IA2 loan-then-buy scenario (reference needs approval), T7 A4 rerun and promotion assessment (T7 off and unpromoted until
   approval), the consolidated S1b report for review. Residuals: `docs/s1b-obligations.md` B (M before O).

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 up (2026-12-20); probes 104 (three runs) and 105 run; probe scripts `private-reference/probe104|105/gen*.py`
  (stage*.ps1 backs up and MD5-verifies saves; close the game with taskkill after the user is done, then verify saves vs the backup).
- **I3b:** merged; a refused or countered incoming PlayerContract fails closed (unread follow-up; IA2 2020-07-20). I4 / I4b agreed re-offers keep the I3b boundary.
- **Inbox close:** unported; scope depends on routing (row 27). Never reintroduce the old broad same-player close.
- **Wake date (merged 8082cb8):** the menu writer (TeamSelectRequest dialogs) has no port producer; MLStepContext_Flag4 taken as clear.
- **T7 agents** off by default and unpromoted; generator (`MlOptions::player_event_offers`) opt-in.
- Full list of explicit limits of merged work: `docs/s1b-obligations.md` C.

- Hindsight: refreshed 2026-12-20 (session 138, 26 parts accepted).

## 4. Outstanding user decisions

- None open. Pending approval ahead: formal S1b acceptance after the consolidated report.
- Decided for session 139: "Session 139 direction" (replayer, exchange-player fix, dashboard schema 3).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v31 on master (`kWorldSaveVersion` 31, RegWords::next; v30 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27i; scouting-off c27ioff (read-only, `c27i_refs.sha256`; 2026-12-20 from s136k2 / s136k2off, hash migration); fresh-career fc1h
  (`fresh.sh <tag> <tree> build-opt fc1h`; `fc1h_refs.sha256`, read-only); IA2 ia2s138 (`private-reference/ia2b/ia2s138_refs.sha256`; default and retry differ after the boundary; ia2s136 / ia2s133 kept).
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 138 I3b (2026-12-20): promote ia2s138 (ia2s136 kept), merge `i3b`, post-merge gates; VM row 33 (incoming PC chance) as an obligation.
- Session 138 start (2026-12-20, recorded at the end of session 137): runtime programme approved (not S1b acceptance); I3b with Windows / PS4 corroboration and the IA2
  boundary check; row 27 read + targeted A2 rerun; B2, C now; B3, D, FL27 stay mandatory and visible; backups before long sims; R1 / R2 and
  syncs; capture != verification; PS4 refresh and worktree cleanup; optional / later captures deferrable where justified.
- Session 137 later (2026-12-20): reconcile the runtime programme (done: `docs/runtime-reconciliation-2026-12-20.md`), I3b capture first,
  start staged probes autonomously, static-first = targeting not exhausting; S1b acceptance paused until the programme is reviewed.
- Session 137 (2026-12-20): V5-1 criterion widened (order and timing together, each game-backed); ia2s136 promoted; merge done.
- Session 136 end (2026-12-20): V5-1 approved with conditions (causal isolation 2x2, boundary vs RNG explanation, executable evidence
  for the order, ia2s133 kept, full post-merge gates, V5-1-V1 open, test asserts game behaviour); then V6 and the consolidated S1b report.
- Session 136 later (2026-12-20): T7-A8-1 re-record as a hash migration, merged; V5-1 from executable evidence with full coverage, stop if a
  behavioural reference changes; port table gains `approximate`.
- Session 136 (2026-12-20): promote s136a2 -> C27h and merge `a1-regens` under the promotion protocol (shift check, references kept,
  A1-2 stays probable, A1-V1..V4 obligations never closed by promotion); then probe103-replay, T7-A8-1, V5, runtime blockers, S1b matrix;
  approval stops kept for material baseline changes and final S1b acceptance.
- Session 135 (2026-12-19): offline probe analysis before any further VM capture (V2-V4 harness reusing production functions, missing
  inputs unverifiable; V5; V6 via station ids, no execution inferred from a status-5 entry); A1 fee fix first; T7-A8-1 a separate
  mandatory batch; no T7 promotion or A7 runtime closure until criteria are met.
- Session 134 (2026-12-19): A8 five-way classification (original constant / original db id / data-derived fixed value / port assumption /
  unresolved; keep game-hardcoded values, moddable data optional later); A1 bounded by status; integrated loan-then-buy IA2 scenario; A4 not game
  verification; T7 stays off; then runtime blockers and the S1b matrix.
- Session 133 (2026-12-18): `august-start` + `audit-config` merged, fc1g / ia2s133 (done; no recalibration of the approximate model; audit closed). Earlier: `renewal-order` merged, fc1f / ia2s132; keep the static exclusion rule and its
  behavioural adaptation distinct, neither runtime-confirmed; four new obligations; then August-start audit, A7 closure, T7, S1b audit.
- Session 132 (2026-12-17): option A for the renewal-order structural break (bounded lifecycle investigation, PS4 used proactively,
  original rule at its lifecycle stage with focused tests; no reservations / cancellations / cleanup; option C not pursued; full
  verification before promotion).
- Session 131 (2026-12-17): settings131 merged (fc1e, ia2s131, save v30); grouped VM plan A-I approved (prepare A -> C -> B -> D
  interleaved with the roadmap; no approval needed for routine probe preparation); settings audit approved; fresh defaults 2 / 2 / enabled (direction approved, reference sign-off after gates);
  S131-1 and S131-2 before integration; per-value behaviour tests; fc1d kept; c27g / c27goff unchanged; no UI / ME research.
- Session 130 end (2026-12-17): integration accepted; wake date closed subject to game verification (row 26); settings audit scope
  recorded; Hindsight outage must not block work.
- Session 130 (2026-12-17): `wake-date` merged; references c27g / c27goff / fc1d for the removed diagnostic lines only; order after
  integration: settings audit, renewal order and A7 closure, T7, runtime queue (VM), final S1b acceptance audit.
- Older decisions: `docs/user-decisions.md`.

## 7. Repository, branch, worktrees

- Session 138: master 15aa65a (merge of i3b) plus the end-of-session records; pushed, check ls-remote. Removed worktrees: a1-paths,
  a1-regens, probe103-replay, t7-a8-1, v5-station, i3b (all merged) and v5iso (toggles saved as `private-reference/ia2b/v5iso/v5iso_toggles.patch`).
  gate125 detached at 15aa65a. New worktrees need an `eFootball-PES-2021` symlink to the main checkout's install, or ctest skips pesemu_relocated.
- Worktrees: ia2 on branch `a7-close` (merged 3f9a537; reusable); `gate125` (clean post-merge gate worktree:
  check out the merge commit detached, run gates.sh with it as tree); `eboot-enrichment` (locked, PS4 reference tooling);
  `agent-a063898532623c88a` (4 unmerged oracle commits: spec_scout_step.py),
  `agent-a8e57708e582e52ce` on `b4` (WIP, unbuilt), `s94unc` (unmerged release change, needs approval): kept for their unique work.
  IDA copy `private-reference/ida-bench/db/s134.i64` kept for the row-27 follow-up (Coach slot 17); delete when done.
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` in a
  worktree needs `--out` / `--ctest` with absolute `private-reference/remediation/` paths; seed rows need `seed_db.py`,
  `classify_relocated.py`, `sigs.py make`, `check_names.py` before the pre-commit hook accepts them (the Ghidra step of
  `rebuild_names.sh` runs on the main checkout only); IDA scans work on copies under `private-reference/ida-bench/db/`; PS4 lookups: `python3 -I .claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py win|fn|search ...`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 138, master post-merge at 15aa65a)

- s138pm / s138pmoff (gate125 at 15aa65a) vs c27i / c27ioff: METRICS, LOG, STATE, STEPS, IDLE METRICS / LOG / STATE SAME; ctest 157/157
  passed, 0 failed, 0 skipped; INPUTS UNCHANGED (f56ab173d71384a2). Fresh s138pmfc SAME vs fc1h, resume SAME; IA2 s138pm_mixed / _retry
  identical to ia2s138. Branch gates s138i3b / s138i3boff / s138i3bfc SAME (1 skip: worktree without the install link). Rows in
  `docs/verification-log.tsv`.
