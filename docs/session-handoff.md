# Session handoff (rolling operational snapshot)

Updated 2026-12-20, session 137. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27i; preserve c27i / c27ioff, c27h / c27hoff and c27g / c27goff; fresh-career references fc1h; IA2 ia2s136). Then resume at section 1 "NEXT (session 138)" and the queue in section 2.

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

- **NEXT (session 138):** the user approved the revised runtime programme (`docs/runtime-reconciliation-2026-12-20.md`;
  decision "Session 138 start"); formal S1b acceptance stays PAUSED (not approved). Work the section 2 queue in order. Rules: distinguish
  capture completion from verification completion (A2 ran; rows 26, 27, 31 and V5-1-V1 stay open); check the VM save backups for a
  December save (January pass) and a pre-25-May-2022 save (row 28) before any long simulation; use automated simulation periods for
  static and port work; stop only for manual VM steps, material behavioural baseline changes (the I3b fix will change IA2: approval),
  significant scope decisions or formal S1b acceptance.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
  Current workstream: A7, the user club's transfer lifecycle, plus the integrated simulation audits that S1b closure requires.
- **Session 133 (2026-12-18).** `renewal-order` merged (9d0d36c; fc1f / ia2s132), then `august-start` and `audit-config` (8bb5c60;
  fc1g / ia2s133): the first July of an August-start career follows the game's gates (FINDINGS "Session 133"); the bounded audit is
  closed. `private-reference/ia2b/run.sh <build> <scenario> <seasons> <tag> default|retry` (writes <tag>.config); gates.sh / fresh.sh unset
  PES_IA2_RETRY. A7 closure items merged (3f9a537; FINDINGS "Session 133, later"); post-merge s133pm3 / s133pm3off SAME.
- **Session 134 (2026-12-19).** A8 classification started (no code change).
- **Session 137 (2026-12-20).** V5-1 conditions: 2x2 isolation showed timing has its own IA2 effect (user widened the criterion);
  order corroborated (decompile, PS4 0x12523B0, probe 103); merged e02dbd9 (ia2s136 promoted, ia2s133 kept). Runtime reconciliation
  written; probes 104 (I3b answered: incoming PC status 3 from creation, TC waits to the window end) and 105 (A2: Davies purchase
  executed 31/8; rows 26 / 27 / 31 captured but criteria open; V5-1-V1 watch not captured) run; post-merge gates SAME. FINDINGS "Session 137".
- **Session 136 (2026-12-19/20).** `probe103-replay` merged (0687bba; s136r / s136rpm SAME). T7-A8-1 merged (c5d26cb; C27i / c27ioff / fc1h, hash migration, approved), V5-1 fixed on `v5-station`; port table accepts `approximate`. `a1-paths` merged (e161f88: A1 fee fix, A1-1 youth departure gate; s136a1 / s136m SAME vs c27g).
  `a1-regens` merged (1d05836: A1-2, a refused kept regen is freed with the Below(2) draw) and promoted C27h / c27hoff with approval
  (one extra draw on 2024-07-01; dummy-draw check shows nothing else; fc1g, ia2s133 unchanged; REFERENCE_PROVENANCE.md). Open:
  A1-V1..V4 (`docs/s1b-obligations.md`). Dashboard deploys of f3c54d1 and 1d05836 failed the self-check (a hex address in a
  verification-log note; fixed, nothing was published).
- **Session 135 (2026-12-19).** A8 classification done (224397a): every id literal is an original exe constant except T7-A8-1. VM back:
  probe 103 run A (V1-V5) and 103b (V6, van Dijk accepted 29/8) captured, saves unchanged. Offline: V1 pass, V3 8/8, V2 7/8 exact (hit 1
  not attributable: excluded list partial), V5 PC release synchronous / TC deferred to 9/9, V6 accept -> ProcessDeal -> PostDeal_B with no
  AnswerOffer, Mode0 on 30/8 via the mode-0 queue run (player not identified). A1 read (fixed in session 136).

## 2. Work queue (the only authoritative queue; in order)

1. **I3b port (A7, row 25):** read the writer that creates the incoming offer pair (PC at status 3 with kind-1 and kind-2 rounds on the
   offer day; TC round B = window end), Windows and PS4 corroboration first, then fix the port's offer creation and run the accept through
   ProcessDeal -> PostDeal_B. Acceptance: whether the IA2 first unsupported boundary (2020-07-16, accept offer) is eliminated; IA2
   references change -> approval. Evidence: FINDINGS "Session 137", `private-reference/t7/i3b/notes.md` "Probe 104 run 3". V6 move date
   from `private-reference/probe104/out*/edit104_d*.bin` (Davies-style roster diff, see `private-reference/probe105/notes.md`).
2. **Row 27 static read** (which component handles an executed user purchase: posters of 0x10C0015/16/18/19; UserAgent_OnDealExecuted /
   OnUserMove were not called in probe 105), then prepare and run the targeted A2 rerun (also: row 26's other wake-word writer, row 31
   positive evidence, V5-1-V1 write watch once the day-advance object address is known).
3. **VM groups (mandatory, keep all visible):** check VM save backups first; B2 (26/6/2022 save: rows 32, 20), C (7/3/2023, no debugger:
   rows 23, 11, T7 A3), B3 January pass (row 13; December save or long sim), D new careers (rows 28, 29, 30, 5), T7 A8 FL27
   five-season run. Stage and start autonomously; the user only for manual steps.
4. **Reconciliation R1 / R2:** rows 1 and 6 criterion by criterion; correct `docs/vm-capture-queue.md` (rows 19, 13, 6, 1, 25, 26, 27,
   31, A2 status as "captured, criteria open"); sync obligations, acceptance matrix, dashboard.
5. **Housekeeping:** PS4 enrichment refresh (`src/tools/enrich/refresh.sh`; clears the dashboard PS4 flag 68 vs 67); worktree cleanup
   (merged a1-paths, a1-regens, probe103-replay, t7-a8-1, v5-station; scratch v5iso) keeping unique work; `private-reference/ida-bench/db/s134.i64`
   once no longer needed.
6. **Then:** IA2 loan-then-buy scenario (reference needs approval), T7 A4 rerun and promotion assessment (T7 off and unpromoted until
   approval), the consolidated S1b report for review. Residuals: `docs/s1b-obligations.md` B (M before O).

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 up (2026-12-20); probes 104 (three runs) and 105 run; probe scripts `private-reference/probe104|105/gen*.py`
  (stage*.ps1 backs up and MD5-verifies saves; close the game with taskkill after the user is done, then verify saves vs the backup).
- **I3b:** an accepted incoming offer still stops at `first_unsupported` in the port; the game behaviour is now known (probe 104), port pending.
- **Inbox close:** unported; scope depends on routing (row 27). Never reintroduce the old broad same-player close.
- **Wake date (merged 8082cb8):** the menu writer (TeamSelectRequest dialogs) has no port producer; MLStepContext_Flag4 taken as clear.
- **T7 agents** off by default and unpromoted; generator (`MlOptions::player_event_offers`) opt-in.
- Full list of explicit limits of merged work: `docs/s1b-obligations.md` C.

- Hindsight: refreshed 2026-12-20 (session 137, 24 parts accepted).

## 4. Outstanding user decisions

- None open. Pending approvals ahead: the I3b IA2 reference change; formal S1b acceptance after the consolidated report.
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v31 on master (`kWorldSaveVersion` 31, RegWords::next; v30 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27i; scouting-off c27ioff (read-only, `c27i_refs.sha256`; 2026-12-20 from s136k2 / s136k2off, hash migration); fresh-career fc1h
  (`fresh.sh <tag> <tree> build-opt fc1h`; `fc1h_refs.sha256`, read-only); IA2 ia2s136 (`private-reference/ia2b/ia2s136_refs.sha256`; ia2s133 kept).
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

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

- Session 137: master e02dbd9 (merge of v5-station), records 1ccce36 and the end-of-session handoff commit; pushed, check ls-remote. Scratch outputs: `private-reference/ia2b/v5iso/`, `private-reference/a1/s137/`, `private-reference/probe104/`, `private-reference/probe105/`. gate125 detached at e02dbd9 (post-merge gates SAME).
- Session 136: master fd84cf4 plus the end-of-session handoff commit (merges e161f88, 1d05836, 0687bba, c5d26cb); pushed, check ls-remote. Worktrees
  `a1-paths` (merged, removable), `a1-regens` (merged, removable), `probe103-replay` (merged 0687bba, removable), `t7-a8-1` (merged c5d26cb, removable), `v5-station` (merged e02dbd9, removable); `v5iso` (scratch V5-1 isolation toggles, never merge; removable). `gate125` detached at c5d26cb.
  `private-reference/ida-bench/db/s134.i64` still present: delete once T7-A8-1 no longer needs it. A1 notes `private-reference/a1/s136/`.
- Session 134: master unchanged except records. Session 133: main checkout on master (merges 9d0d36c, 8bb5c60 and the records), pushed; verify with ls-remote.
- Worktrees: ia2 on branch `a7-close` (merged 3f9a537; reusable); `gate125` (clean post-merge gate worktree:
  check out the merge commit detached, run gates.sh with it as tree); `eboot-enrichment` (locked, PS4 reference tooling);
  `agent-a063898532623c88a` (4 unmerged oracle commits: spec_scout_step.py),
  `agent-a8e57708e582e52ce` on `b4` (WIP, unbuilt), `s94unc` (unmerged release change, needs approval): kept for their unique work.
  Removed in session 129: i4, i4b, agent-ad764885393983d37, b4-t10 (no unique commits). IDA copy `private-reference/ida-bench/db/scan129.i64`
  deleted at session end. Session 130's `wake130.i64` deleted. Session 131's `set131.i64` and session 132's `s132.i64` deleted.
  Session 134's `s134.i64` kept for the A8 hand review (delete when A8 is done).
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` in a
  worktree needs `--out` / `--ctest` with absolute `private-reference/remediation/` paths; seed rows need `seed_db.py`,
  `classify_relocated.py`, `sigs.py make`, `check_names.py` before the pre-commit hook accepts them (the Ghidra step of
  `rebuild_names.sh` runs on the main checkout only); IDA scans work on copies under `private-reference/ida-bench/db/` (session 129:
  `scan129.i64`, delete when done); PS4 lookups: `python3 -I .claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py win|fn|search ...`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 137, master post-merge at e02dbd9)

- s137pm / s137pmoff (gate125 at e02dbd9) vs c27i / c27ioff: METRICS, LOG, STATE, STEPS, IDLE METRICS / LOG / STATE SAME; ctest 157/157
  passed, 0 failed, 0 skipped; INPUTS UNCHANGED (e08c0f85654a7f95). Fresh s137pmfc SAME vs fc1h, resume SAME; IA2 s137pm_mixed / _retry
  identical to ia2s136. Rows in `docs/verification-log.tsv`.
