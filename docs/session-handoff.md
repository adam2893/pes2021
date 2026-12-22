# Session handoff (rolling operational snapshot)

Updated 2026-12-23, session 145. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27j; preserve c27j / c27joff, c27i / c27ioff and c27h / c27hoff; fresh-career references fc1i; IA2 ia2s145). The open work is on branch s1b-close (unmerged). Then resume at section 1 "NEXT (session 146)" and the queue in section 2.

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

- **NEXT (session 146):** work on branch `s1b-close` (worktree `.claude/worktrees/winter-order`), ahead of master (`git log master..s1b-close`), **not merged**. In order:
  1. Probe 115, careers 2 and 3 (row 29; the user plays by hand, steps in `private-reference/probe115/README115.md`). The recorder `pessnap115` was running on 2026-12-23
     and career 2 had not started. Afterwards: fetch the dumps, create `C:\games\PES2021\probe6\stop115`, run post115.ps1, then restore115.ps1 with PES closed, and delete
     the VM task `pesrun115`. Record row 29 in FINDINGS and the capture queue.
  2. Ask the user to approve the new references (section 4), then merge, rebuild_names, post-merge gates with the agents-on audit.
  3. Consolidated S1b report and the user's formal acceptance (`docs/s1b-closure-checklist.md` section 5). Acceptance stays PAUSED until then.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
- **Session 145 on `s1b-close` (each change its own commit; evidence in FINDINGS "Session 145" entries, status in the checklist):**
  - Default simulation: stored-wage scaling (6e5afe8), 1 January builds before the development (98f3336), scouting with stops "Never", season-start writer and state at
    load (292e6ec), the computer clubs' moves of 1 August in an August-start career (371484b, probe 115: 25 of 25 deals, exact), all lists of 5 August
    drawn before any fixture is filed (3c8ff5c, probe 115: 332 of 332 records).
  - T7 only (off by default): the day's second club search after the first one's deals (033e332). DailyClubPass's second daily call from the tracker step is open (O).
  - IA2 scenario `loan_buy` added (09e5ce7). Row 29's difficulty settings answered by emulation (afd42f2).
  - `august_start_gate_test` now expects the moves on 1 August, by probe 115's evidence; tell the user again at the approval.
- **Session 145, `winter-order` merged into master (abb7edb):** European finals draw and reg 46 (f96c5dd), T7 1 January order (dff43ce); probes 113 and 114 analysed.
- **Session 144 (2026-12-22):** `reoffer` merged (3436bb9; sigs bb4cc1d). The renewal re-offer after the player's counter
  (run_user_reoffer list 2); after a refusal a new offer or re-offer is Invalid (probe 110). Van Dijk's 85 vs 80 explained (probable):
  the reference wage omits Finance_Player_StarTerms (+0.10 gives exactly 80); a second gap, stored-wage scaling, in the same function.
  Neither ported (pending decision). Miss at chance >= 80 settled by the assembly. FINDINGS "Session 144". Branch gates s144g / s144goff
  / s144fc / IA2 SAME (pesemu_relocated skipped in the new worktree for want of the game-dir link; rerun with the link passed).
  Post-merge gates SAME (section 8). Probe 112: row 31 corroborated, V5-1-V1 answered.
- Session 143: menu renewal ported, `renewal` merged (07b881c). Session 142: probes 108-111 analysed. Earlier: FINDINGS and `git log`.

## 2. Work queue (the only authoritative queue; in order)

1. **`docs/s1b-closure-checklist.md`** (runs V-A to V-D, items I1 to I8, decisions D1 to D5). Scope rule there: a discovery joins only if it breaks a matrix requirement.
2. **Housekeeping:** delete
   `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* dumps on the VM (copies verified).
3. **After S1b or on request:** checklist section 4 (deferrable items), replayer.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 up (2026-12-22). Probes 106-114 ran from `probe6`; saves restored after probe 114 (MD5); probe 115 in progress (backup
  `save-backup-pre-probe115`); about 13 GB free, edit113_* / edit114_* dumps still there. Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp works again since probe 114). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). I4 / I4b agreed re-offers keep the I3b boundary.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **T7 agents** off by default and unpromoted. Full list of explicit limits: `docs/s1b-obligations.md` C.

- Hindsight: refreshed 2026-12-22 (session 145).

## 4. Outstanding user decisions

- D1 to D5 were taken as recommended (2026-12-22, `docs/user-decisions.md`).
- **New references** (successors of c27j / c27joff / fc1i / ia2s145, from s145d / s145doff / s145dfc / s145d_mixed, plus a first `loan_buy` reference): ask after careers 2
  and 3. Attribution: main audit from step 159 (2022-01-02, S145-1), fresh career from step 31 (2020-08-01, row 30), row 5 from the August 2023 tournaments.
- **D3 again:** probe 115 shows the original transfer search (T7) much closer to the game than the default in August 2020 and summer 2023; January stays too low.
  The user confirms "off, own milestone" or changes it.
- **D6 (new):** scouting, daily player events and the computer clubs' offers for the user's players are finished but off by default; recommended: switch them on in the program
  that runs careers (`docs/s1b-closure-report.md` section 5a).
- Formal S1b acceptance after the consolidated report (draft: `docs/s1b-closure-report.md`).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v31 on master (`kWorldSaveVersion` 31, RegWords::next; v30 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27j; scouting-off c27joff (read-only, `c27j_refs.sha256`; 2026-12-22 from s145g / s145goff); fresh-career fc1i
  (`fresh.sh <tag> <tree> build-opt fc1i`; `fc1i_refs.sha256`); IA2 ia2s145 (`private-reference/ia2b/ia2s145_refs.sha256`). They differ from the previous
  c27i / c27ioff / fc1h / ia2s141 (kept) from 5 August 2023 on.
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 145 (2026-12-22): new references and the merge of `winter-order` approved; claims kept apart (2023 confirmed, 2027 static only, knockouts
  outstanding, T7 order corrected except S145-1, January shortfall open); then the VM captures and a finite S1b closure checklist.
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

- Session 145: branch `s1b-close`, checked out in the worktree `.claude/worktrees/winter-order` (from master 9239424, pushed, unmerged). Branch `winter-order` is merged.
  private-reference: probe112/row32, probe113, probe114, probe115 and s1bclose are new (Gitea by the daily job).
- Worktrees `reoffer`, `s140`, `s141` were removed. New worktrees need an `eFootball-PES-2021`
  symlink, `db/functions.sqlite` and a `build-opt` configure (`-DCMAKE_BUILD_TYPE=RelWithDebInfo
  -DCMAKE_CXX_FLAGS_RELWITHDEBINFO='-O2 -g'`) before gates.sh. Rebuild the main `build-opt` after switching branches in the main tree.
- Worktrees: ia2 on branch `a7-close` (merged; reusable); `gate125` (clean post-merge gate worktree); `eboot-enrichment` (locked, PS4
  reference tooling); `agent-a063898532623c88a` (4 unmerged oracle commits), `agent-a8e57708e582e52ce` on `b4` (WIP), `s94unc`
  (unmerged release change, needs approval): kept for their unique work. IDA copy `private-reference/ida-bench/db/s134.i64` kept (row 27).
- Gate runs are serialized by `private-reference/remediation/.gate_lock`: a second gates.sh stops at once; IA2 (run.sh) is not locked.
- The public site's presentation lives in `adam2893/pes2021-dashboard` (dashboard.js, external.js, validate.mjs; session 139 commits
  046d392, 079a2d5, 9ba91f2); this repo's deploy workflow ships only the data files (summary, data, ps4-eboot, external-reference).
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` takes the gate
  stdout as `--out`, the verification log as `--log` and, in a worktree, `--dir` = the main tree's `private-reference/remediation`; IDA scans work on copies under `private-reference/ida-bench/db/`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 145, master post-merge at 4a1c037; later commits are records only)

- Branch `s1b-close` at 415bec1 (2026-12-23, chain s145d, tree unchanged): ctest 161/161 passed, 0 failed, 0 skipped, main and scouting-off; audits, fresh career and IA2
  DIFF against the references as predicted (section 4), resume SAME, 0 status-transition violations, `loan_buy` and the agents-on fresh career exit 0.
- Master: s145pm / s145pmoff vs c27j / c27joff all SAME; ctest 160/160 passed, 0 failed, 0 skipped; INPUTS UNCHANGED (b364d7f751661de8).
- Fresh s145pmfc SAME vs fc1i, resume SAME, 5 known unsupported classes. IA2 s145pm_mixed / _retry identical to ia2s145.
- Branch gates s145a (dff43ce, SAME as c27i), s145g / s145goff / s145fc / IA2 (a267d82, first difference 5 August 2023 as predicted). Rows in `docs/verification-log.tsv`.
