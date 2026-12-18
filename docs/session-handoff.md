# Session handoff (rolling operational snapshot)

Updated 2026-12-18, session 133. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27g; preserve c27g and c27goff; fresh-career references fc1f; IA2 ia2s132). Then resume at section 1 "NEXT (session 134)" and the queue in section 2.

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

- **NEXT (session 134):** (1) the user's decision on the `august-start` promotion (section 4); on approval merge `august-start` and
  `audit-config` (gate the latter's sidecar change with the integration), clean post-merge gates, record the references; (2) A7 closure
  (the retry-mode loan-contract stops fell to 0 on the branch: confirm after merge); (3) T7; VM groups A -> C -> B -> D alongside (row 30
  extended); (4) final S1b acceptance audit.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
  Current workstream: A7, the user club's transfer lifecycle, plus the integrated simulation audits that S1b closure requires.
- **Session 133 (2026-12-18).** `renewal-order` merged (9d0d36c), fc1f / ia2s132 recorded. August-start audit on branch
  `august-start` (b82111e, verified, not merged): the first July of an August-start career now skips what the game skips (daily step,
  daily update, objectives, finance, summer-window transfer days); FINDINGS "Session 133". Branch `audit-config` (6d3ee77): the
  PES_AUDIT_CONFIG sidecar; `private-reference/ia2b/run.sh` now takes `default|retry`; gates.sh / fresh.sh unset PES_IA2_RETRY.

## 2. Work queue (the only authoritative queue; in order)

1. **`august-start` promotion** (section 4), then its merge with `audit-config`.
2. **A7 closure items** (`docs/s1b-obligations.md` B, plus the retry-mode registered-loan-contract stops): CloseSlot side effects and the "End negotiations" command; the user agent's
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

- Hindsight refreshed 2026-12-18 (session 133 integration; 22 parts accepted). The VM itself was not retried.

## 4. Outstanding user decisions

- **august-start promotion (asked session 133):** merge b82111e; new fresh reference fc1g = s133agfc (diverges from fc1f at STEP 1,
  attributed: weekly and points rolls and summer-window model days skipped while the flag is set; RESUME STATE SAME); new IA2 references
  from s133ag_mixed / _retry (exit 0, 0 violations); c27g / c27goff unchanged (every comparison SAME).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v30 on master (`kWorldSaveVersion` 30, World::transfer_stops; v29 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27g; scouting-off c27goff (read-only, hashes `c27g_refs.sha256`); fresh-career fc1f
  (`fresh.sh <tag> <tree> build-opt fc1f`; `fc1f_refs.sha256`, read-only); IA2 ia2s132 (`private-reference/ia2b/ia2s132_refs.sha256`).
  c27f / c27foff / fc1c / fc1d / fc1e / ia2s131 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 133 (2026-12-18): merge `renewal-order` and promote fc1f / ia2s132 (done); keep the static exclusion rule and its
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

- Session 133: main checkout on master (merge 9d0d36c plus the session 133 records), pushed; verify with ls-remote.
- Worktrees: ia2 on branch `august-start` (b82111e, verified, not merged; `audit-config` 6d3ee77 also unmerged); `gate125` detached at f7521b0 (clean post-merge gate worktree:
  check out the merge commit detached, run gates.sh with it as tree); `eboot-enrichment` (locked, PS4 reference tooling);
  `agent-a063898532623c88a` (4 unmerged oracle commits: spec_scout_step.py),
  `agent-a8e57708e582e52ce` on `b4` (WIP, unbuilt), `s94unc` (unmerged release change, needs approval): kept for their unique work.
  Removed in session 129: i4, i4b, agent-ad764885393983d37, b4-t10 (no unique commits). IDA copy `private-reference/ida-bench/db/scan129.i64`
  deleted at session end. Session 130's `wake130.i64` deleted. Session 131's `set131.i64` and session 132's `s132.i64` deleted.
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` in a
  worktree needs `--out` / `--ctest` with absolute `private-reference/remediation/` paths; seed rows need `seed_db.py`,
  `classify_relocated.py`, `sigs.py make`, `check_names.py` before the pre-commit hook accepts them (the Ghidra step of
  `rebuild_names.sh` runs on the main checkout only); IDA scans work on copies under `private-reference/ida-bench/db/` (session 129:
  `scan129.i64`, delete when done); PS4 lookups: `python3 -I .claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py win|fn|search ...`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 133)

- Master (post-merge 9d0d36c): s133pm / s133pmoff vs c27g / c27goff every comparison SAME, ctest 153/153; fc1f / ia2s132 recorded.
- Branch `august-start` cd6c6f9: s133ag / s133agoff vs c27g / c27goff every comparison SAME; ctest 154/154, 0 skipped; INPUTS UNCHANGED
  (aec2403997a9c638). Fresh s133agfc: RESUME STATE SAME; vs fc1f from STEP 1 (attributed). IA2 s133ag_mixed / _retry: exit 0, 0
  violations, renewals 54/54 both. Rows in the branch's `docs/verification-log.tsv`.
