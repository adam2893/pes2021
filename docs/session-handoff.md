# Session handoff (rolling operational snapshot)

Updated 2026-12-22, session 145. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27i; preserve c27i / c27ioff, c27h / c27hoff and c27g / c27goff; fresh-career references fc1h; IA2 ia2s141). Then resume at section 1 "NEXT (session 146)" and the queue in section 2.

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

- **NEXT (session 146):** VM group C, probe 114, RUNNING since 2026-12-22 (`private-reference/probe114/`; task pessnap114 = snap114.ps1,
  a read-only memory watcher, no debugger; first dump checked): from the 7/3/2023 save the user presses Proceed to 1/2/2024, over several
  sittings if needed. At SNAP114_DONE in snap114.log: fetch edit114_*.bin, run restore114.ps1 (PES closed), analyse rows 23, 11 and T7 A3.
  Then the other VM groups (section 2 item 2). Pending user decision: the wage-value gaps (`docs/s1b-obligations.md` "Wage value: star term and stored-wage
  scaling"). S1b acceptance stays PAUSED until the consolidated report and the user's approval. The VM input replayer is ON HOLD (rows
  13 / 28 stay manual). The external reference workstream is CLOSED.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
- **Session 145 (2026-12-22, no code change):** row 32 done (probe 113, forced refusal: append order, last Below(2) draws and states as
  the port's A1-2; each offer is checked twice, so squad.h's "shortcut" note on sign_kept_regen is wrong and is corrected with the next
  code batch). Row 31 follow-up: the offer-table lifetime fits the port; session 144's "stay marked for days after the refusal" withdrawn.
  B8 closed: the New Year close covers the regulations the build refills. FINDINGS "Session 145".
- **Session 144 (2026-12-22):** `reoffer` merged (3436bb9; sigs bb4cc1d). The renewal re-offer after the player's counter
  (run_user_reoffer list 2); after a refusal a new offer or re-offer is Invalid (probe 110). Van Dijk's 85 vs 80 explained (probable):
  the reference wage omits Finance_Player_StarTerms (+0.10 gives exactly 80); a second gap, stored-wage scaling, in the same function.
  Neither ported (pending decision). Miss at chance >= 80 settled by the assembly. FINDINGS "Session 144". Branch gates s144g / s144goff
  / s144fc / IA2 SAME (pesemu_relocated skipped in the new worktree for want of the game-dir link; rerun with the link passed).
  Post-merge gates SAME (section 8). Probe 112: row 31 corroborated, V5-1-V1 answered.
- Session 143: menu renewal ported, `renewal` merged (07b881c). Session 142: probes 108-111 analysed. Earlier: FINDINGS and `git log`.

## 2. Work queue (the only authoritative queue; in order)

1. **Next code batch:** correct the sign_kept_regen note in `src/game/ml/squad.h` (session 145), and the wage-value change once the user
   decides. Row 27 deferred (optional).
2. **VM groups (mandatory, keep all visible):** B2 remainder (row 20 loan returns, its own run; row 21 if an injured user player), C (probe 114, running; 7/3/2023, no debugger:
   rows 23, 11, T7 A3), B3 January pass (row 13), D new careers (rows 28, 29, 30, 5), T7 A8 FL27 five-season run. The user presses Proceed.
3. **Reconciliation R1 / R2:** done (session 145): rows 1, 6, 13, 19 and 32 corrected in the register. Row 13's January part stays open.
4. **Obligations B8:** done (session 145).
5. **Housekeeping:** PS4 enrichment refresh (`src/tools/enrich/refresh.sh`; clears the dashboard PS4 flag 70 vs 67); delete
   `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it. `rebuild_names.sh` step 4 fails inside
   `.claude/worktrees`, because Ghidra rejects a path element starting with '.'. Run steps 1-5 by hand with the project path, or fix the
   script.
6. **Then:** IA2 loan-then-buy scenario (reference needs approval), T7 A4 rerun and promotion assessment (T7 off until approval), the
   consolidated S1b report. Residuals: `docs/s1b-obligations.md` B (M before O). Replayer resume only on user request.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 up (2026-12-22). Probes 106-113 ran from `probe6`; probe 113's saves restored (MD5); probe 114
  in progress (backup `save-backup-pre-probe114`). Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp to the VM fails since session 142). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). I4 / I4b agreed re-offers keep the I3b boundary.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **T7 agents** off by default and unpromoted. Full list of explicit limits: `docs/s1b-obligations.md` C.

- Hindsight: refreshed 2026-12-22 (session 144, 24 accepted).

## 4. Outstanding user decisions

- Wage-value gaps (session 144, `docs/s1b-obligations.md` "Wage value: star term and stored-wage scaling"): stored-wage scaling within
  S1b (small; changes the multi-season baselines, needs approval) and the star term deferred (needs season-awards data, a new
  subsystem) was proposed; classification and timing await the user.
- Pending approval ahead: formal S1b acceptance after the consolidated report.
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v31 on master (`kWorldSaveVersion` 31, RegWords::next; v30 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27i; scouting-off c27ioff (read-only, `c27i_refs.sha256`; 2026-12-20 from s136k2 / s136k2off, hash migration); fresh-career fc1h
  (`fresh.sh <tag> <tree> build-opt fc1h`; `fc1h_refs.sha256`, read-only); IA2 ia2s141 (`private-reference/ia2b/ia2s141_refs.sha256`; 2026-12-21; ia2s138 / ia2s136 / ia2s133 kept).
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 145 (2026-12-22): no new decisions.
- Session 144 (2026-12-22): session 143 closure approved; investigate Van Dijk without fitting; assembly may settle the high-chance
  miss without a probe; continue row 31, V5-1-V1 and the mandatory VM groups, row 27 deferred unless incidental; focus on closing S1b.
- Session 143 (2026-12-21): no new decisions (the M classification of session 142 was carried out).
- Session 142 renewal (2026-12-21): the menu renewal is S1b M when bounded (assessed about 3 sessions); command and contract
  lifecycle only, no UI; reuse probes 106 / 109; one consolidated probe 110.
- Session 141 IA2 (2026-12-21): ia2s141 promoted (ia2s138 historical), s141 merged; downstream differences are consistent with the
  rule and RNG change, not individually verified; row 33's two unobserved paths are separate obligations. Session 141 I3b fix: tests
  follow the game.
- Session 140 closure (2026-12-21): approved; row 33 targeted probe; answer-3 trace; branch 2 renewal obligation; kind-1 fix stays
  statically supported.
- Session 139 closure (2026-12-20): approved; session 140 at A2b; cdb lint a mandatory pre-execution gate; replayer not accepted until
  in-game input and state detection are shown; the exchange-player correction stays probable until runtime-verified.
- Session 139 FootballLife enrichment (2026-12-20): bounded scope (region table, caps, query / ref.py, dashboard counts, typed rows with
  separate byte / semantic evidence, FL27 vs 1.01.00 comparison, 15-20 S1b leads); port discrepancies become gated fixes; workstream
  closed when done (done), catalogue permanent. Dashboard publication widened to the external catalogue.
- Session 139 external references (2026-12-20): survey approved, enrichment bounded by milestone; external claims are leads only.
- Session 139 replayer (2026-12-20): on hold; R4 open; rows 13 / 28 manual.
- Session 139 direction (2026-12-20): replayer as reusable infrastructure (done, on hold), exchange-player fix (done), dashboard schema 3 (done).
- Session 138 I3b (2026-12-20): promote ia2s138 (ia2s136 kept), merge `i3b`, post-merge gates; VM row 33 (incoming PC chance) as an obligation.
- Session 138 start (2026-12-20, recorded at the end of session 137): runtime programme approved (not S1b acceptance); I3b with Windows / PS4 corroboration and the IA2
  boundary check; row 27 read + targeted A2 rerun; B2, C now; B3, D, FL27 stay mandatory and visible; backups before long sims; R1 / R2 and
  syncs; capture != verification; PS4 refresh and worktree cleanup; optional / later captures deferrable where justified.
- Session 137 later (2026-12-20): reconcile the runtime programme (done: `docs/runtime-reconciliation-2026-12-20.md`), I3b capture first,
  start staged probes autonomously, static-first = targeting not exhausting; S1b acceptance paused until the programme is reviewed.
- Session 137 (2026-12-20): V5-1 criterion widened (order and timing together, each game-backed); ia2s136 promoted; merge done.
- Session 136 end (2026-12-20): V5-1 approved with conditions (causal isolation 2x2, boundary vs RNG explanation, executable evidence
  for the order, ia2s133 kept, full post-merge gates, V5-1-V1 open, test asserts game behaviour); then V6 and the consolidated S1b report.
- Older decisions: `docs/user-decisions.md`.

## 7. Repository, branch, worktrees

- Session 145: records, seeds and probe scripts only, on master (no branch); check ls-remote for the push. private-reference: probe113,
  probe114 and probe112/row32 are new (Gitea by the daily job). Worktrees unchanged.
- Session 144: `reoffer` merged into master (3436bb9, sigs bb4cc1d), then records-only commits (post-merge gates, probe 112 analysis);
  master d02b95c pushed (ls-remote checked). private-reference 75767268 (probe 112 out, notes, rescue scripts; Gitea by the daily job).
  Worktree `.claude/worktrees/reoffer` merged and removable (the `renewal` worktree was removed). gate125 detached at bb4cc1d.
- Session 142: records-only commit on master (FINDINGS, obligations, capture queue, struct seed, handoff); no branch, no code change.
- Session 141: master 35f83f1 (merge of s141) plus the end-of-session records and the probe 108 handoff note; pushed, check ls-remote. Worktrees
  `.claude/worktrees/s140` and `s141` are merged and removable (their build dirs too). New worktrees need an `eFootball-PES-2021`
  symlink, `db/functions.sqlite` and a `build-opt` configure (`-DCMAKE_BUILD_TYPE=RelWithDebInfo
  -DCMAKE_CXX_FLAGS_RELWITHDEBINFO='-O2 -g'`) before gates.sh. Rebuild the main `build-opt` after switching branches in the main tree.
- Worktrees: ia2 on branch `a7-close` (merged; reusable); `gate125` (clean post-merge gate worktree); `eboot-enrichment` (locked, PS4
  reference tooling); `agent-a063898532623c88a` (4 unmerged oracle commits), `agent-a8e57708e582e52ce` on `b4` (WIP), `s94unc`
  (unmerged release change, needs approval): kept for their unique work. IDA copy `private-reference/ida-bench/db/s134.i64` kept (row 27).
- Gate runs are serialized by `private-reference/remediation/.gate_lock`: a second gates.sh stops at once; IA2 (run.sh) is not locked.
- The public site's presentation lives in `adam2893/pes2021-dashboard` (dashboard.js, external.js, validate.mjs; session 139 commits
  046d392, 079a2d5, 9ba91f2); this repo's deploy workflow ships only the data files (summary, data, ps4-eboot, external-reference).
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` takes the gate
  stdout as `--out` and the verification log as `--log`; IDA scans work on copies under `private-reference/ida-bench/db/`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 144, master post-merge at bb4cc1d; session 145 changed no code and ran no gates)

- s144pm / s144pmoff vs c27i / c27ioff: METRICS, LOG, STATE, STEPS, IDLE METRICS / LOG / STATE SAME; ctest 160/160 passed, 0 failed,
  0 skipped; INPUTS UNCHANGED (0da96563a3ebfee5).
- Fresh s144pmfc SAME vs fc1h, resume SAME. IA2 s144pm_mixed / _retry identical to ia2s141.
- Branch gates s144g / s144goff / s144fc / IA2 SAME (one environment skip, see section 1). Rows in `docs/verification-log.tsv`.
