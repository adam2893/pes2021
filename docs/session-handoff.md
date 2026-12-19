# Session handoff (rolling operational snapshot)

Updated 2026-12-19, session 135. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27g; preserve c27g and c27goff; fresh-career references fc1g; IA2 ia2s133). Then resume at section 1 "NEXT (session 136)" and the queue in section 2.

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

- **NEXT (session 136):** (1) `a1-paths`: s135a1 (5e080dc, fee fix) recorded SAME; A1-1 committed 282adfc (age-20 youth leave gate +
  queued-deal exception, `queued_deal_of` shared; focused tests 5/5) with gate s135a1b started at session end (check
  `logs/gate_s135a1b.log`, record it); a SAME result means no default change (ICC-eligible user club); then A1-2 (SignKeptRegens:
  Offer_Check per kept regen, refused -> free list) with a focused test and a gate; A1-2 may move default baselines: stop for approval if
  it does; no synthetic switch test covers A1-1's gate composition yet (helper unit-tested only); (2) merge `probe103-replay` 28c2c00 (replay test; skips without private files) after its gate;
  (3) T7-A8-1 as its own batch (group -> knockout target from regulation +0x78; needs the +0x78 in World or tables); (4) V5 port
  comparison (on_slot_closed's TC date vs the game's 9/9 release at FUN_140F57492) and V6 follow-ups (FINDINGS "Session 135: probe 103");
  (5) integrated IA2 loan-then-buy scenario (new reference needs approval); (6) runtime-blocker list and S1b acceptance matrix.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
  Current workstream: A7, the user club's transfer lifecycle, plus the integrated simulation audits that S1b closure requires.
- **Session 133 (2026-12-18).** `renewal-order` merged (9d0d36c; fc1f / ia2s132), then `august-start` and `audit-config` (8bb5c60;
  fc1g / ia2s133): the first July of an August-start career follows the game's gates (FINDINGS "Session 133"); the bounded audit is
  closed. `private-reference/ia2b/run.sh <build> <scenario> <seasons> <tag> default|retry` (writes <tag>.config); gates.sh / fresh.sh unset
  PES_IA2_RETRY. A7 closure items merged (3f9a537; FINDINGS "Session 133, later"); post-merge s133pm3 / s133pm3off SAME.
- **Session 134 (2026-12-19).** A8 classification started (no code change).
- **Session 135 (2026-12-19).** A8 classification done (224397a): every id literal is an original exe constant except T7-A8-1. VM back:
  probe 103 run A (V1-V5) and 103b (V6, van Dijk accepted 29/8) captured, saves unchanged. Offline: V1 pass, V3 8/8, V2 7/8 exact (hit 1
  not attributable: excluded list partial), V5 PC release synchronous / TC deferred to 9/9, V6 accept -> ProcessDeal -> PostDeal_B with no
  AnswerOffer, Mode0 on 30/8 via the mode-0 queue run (player not identified). A1 read: FUN_140F5D270 fixed on `a1-paths`, countdown
  stale, A1-1 and A1-2 open (M).

## 2. Work queue (the only authoritative queue; in order)

1. **T7 local items:** A1-1 / A1-2 fixes (`a1-paths`), T7-A8-1, the IA2 loan-then-buy scenario; then the runtime-blocker list and the
   S1b acceptance matrix. A8 classification done (session 135).
2. **A7 runtime items:** I3b (row 25) and the inbox close (row 27); local closure done (session 133), kept distinct from these.
3. **T7 (mandatory for S1b: guide 18 S1b row includes CPU transfers; acceptance A1-A8, guide 18.8)**, off by default and unpromoted
   until owner approval; A4 results are stability only, not game verification. VM items: A3 game runs, A6, A8 FL27 runs. Status per
   criterion: `docs/t7-promotion-assessment-2026-12-05.md`.
4. Remaining residuals by classification in `docs/s1b-obligations.md` B (M before O). Match engine work starts with guide 18.13 step 7.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 reachable again (2026-12-19); probe 103 / 103b run. Row 25's V6 squad-movement date needs a roster dump or the
  user's observation (not captured).
- **I3b:** an accepted incoming offer stops at `first_unsupported` (IA2 accept-offer paths end at that boundary); needs row 25.
- **Inbox close:** unported; scope depends on routing (row 27). Never reintroduce the old broad same-player close.
- **Wake date (merged 8082cb8):** the menu writer (TeamSelectRequest dialogs) has no port producer; MLStepContext_Flag4 taken as clear.
- **T7 agents** off by default and unpromoted; generator (`MlOptions::player_event_offers`) opt-in.
- Full list of explicit limits of merged work: `docs/s1b-obligations.md` C.

- Hindsight refresh failed 2026-12-19 (session 135: connection error at initialize); last good refresh 2026-12-18. Retry next session.

## 4. Outstanding user decisions

- None pending.
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v30 on master (`kWorldSaveVersion` 30, World::transfer_stops; v29 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27g; scouting-off c27goff (read-only, hashes `c27g_refs.sha256`); fresh-career fc1g
  (`fresh.sh <tag> <tree> build-opt fc1g`; `fc1g_refs.sha256`, read-only); IA2 ia2s133 (`private-reference/ia2b/ia2s133_refs.sha256`).
  c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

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
- Session 129 (2026-12-15): `ia2-deadline` merged and fresh references fc1c recorded (approved); handoff consolidation (this file)
  approved, not to be reopened without a concrete problem; session 130 order: wake date, settings audit, T7 local items, local A7
  closure items; T7 confirmed mandatory for S1b.
- Session 128 end (2026-12-15): wake date on a branch (no reader with an incomplete writer set; no promotion without approval); inbox
  investigated before any cleanup, no broad close; deadline failures reproduced, no fallback deadline; slot lookups consolidated only
  where offsets show equivalence (a difference is a gated fix); bounded items one session each, the settings audit not postponed.

## 7. Repository, branch, worktrees

- Session 135: master 224397a (A8 records) plus uncommitted session-135 records until the gate ends (FINDINGS probe 103 / A1 sections,
  seeds `db/seeds/a1s135.tsv`, `db/seeds/skip/s135.tsv`, docs). New worktrees: `a1-paths` (branch, 282adfc: fee fix 5e080dc gated SAME, A1-1 gate s135a1b), `probe103-replay`
  (branch, 28c2c00, unmerged). Probe 103 captures: `private-reference/probe103/` (run103.log, run103b.log, edit103_h1..8.bin, analysis/).
  `s134.i64` still used (A1 reads): delete when A1 is done.
- Session 134: master unchanged except records. Session 133: main checkout on master (merges 9d0d36c, 8bb5c60 and the records), pushed; verify with ls-remote.
- Worktrees: ia2 on branch `a7-close` (merged 3f9a537; reusable); `gate125` detached at 3f9a537 (clean post-merge gate worktree:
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

## 8. Last clean verification (session 135, branch gate s135a1; master code still 3f9a537's)

- Session 135: s135a1 (`a1-paths` 5e080dc, unmerged) vs c27g: METRICS, LOG, STATE, STEPS, IDLE METRICS / LOG / STATE SAME; ctest 154/154
  passed with 1 skipped (pesemu_relocated: the worktree lacked the `eFootball-PES-2021` link; rerun after linking: passed); INPUTS UNCHANGED
  (80dad9520a1a0096). Row in `docs/verification-log.tsv`. Worktrees need that link before a gate (both new worktrees now have it).
- Master post-merge (session 133, gate125 at 3f9a537): s133pm3 / s133pm3off SAME vs c27g / c27goff, ctest 154/154, 0 skipped; fresh
  s133pm3fc SAME vs fc1g. References: c27g / c27goff, fc1g, ia2s133.
