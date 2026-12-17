# Session handoff (rolling operational snapshot)

Updated 2026-12-17, session 131. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27g; preserve c27g and c27goff; fresh-career references fc1e). Then resume at section 1 "NEXT (session 132)" and the queue in section 2.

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

- **NEXT (session 132):** (1) branch `renewal-order` (worktree ia2, 767bdc7) is NOT mergeable yet: gates s131ro / s131rooff vs
  c27g / c27goff all SAME (152/152); fresh s131rofc vs fc1e diverges from STEP 1 (2020-07-02; expected: the scout block's placeholder draw
  is now skipped while the August-start flag is set; to attribute); but IA2 s131ro_mixed and _retry exit 4: STRUCTURAL INVARIANT BROKEN
  `player_owned_by_more_than_one_club` and `dup_player_12c_differs_from_roster_club` from 2020-10-03: record idx 317 (id 101316) on the
  rosters of clubs 101 (user) and 134, team0 101, loan_owner 103 (one-season rerun with a temporary print, `private-reference/ia2b/s131ro_dbg2.out`;
  the print was not committed). renewal_accept_day changes no rosters, so look at the order change's knock-ons: the acceptance now after
  the day's deals (on_deal_executed's entry replacement, then a sale or loan of the same player), or the wake-date sweep now earlier.
  User decision (session 131 end, `docs/user-decisions.md`): isolate the three changes (acceptance move, sweep move, August-start scout
  suppression) in separate builds; one-season IA2 step trace each vs master (PES_AUDIT_STEPTRACE, PES_IA2_TRACE); trace 101316 through
  negotiations, contracts, execution, squad add / remove, ownership; decide order-wrong vs latent defect (expected: unported CloseSlot /
  inbox close); no cleanup hacks or order revert; focused regression test; integration bar: 0 violations both IA2 modes, renewals
  accepted, c27g / c27goff clean, fresh divergence attributed exactly, save / resume consistent, references preserved. If VM-only
  evidence (row 27) is needed, bring options to the user. (2) after that, the bounded August-start audit (`private-reference/settings131/august_audit.md`, driver
  rows D1-D5 and 17 other readers; classify, then one corrections branch); (3) A7 closure; (4) T7; VM groups A -> C -> B -> D alongside;
  (5) final S1b acceptance audit.
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
  Current workstream: A7, the user club's transfer lifecycle, plus the integrated simulation audits that S1b closure requires.
- **Session 131 (2026-12-17; Tracks B, C).** Settings audit done and integrated (merge a684514; `docs/settings-audit-2026-12-17.md`;
  save v30; references fc1e and ia2s131; fc1d and s129 / s130 IA2 results kept as superseded history). Renewal order: the acceptance runs
  in ML_DayDriver's tracker step (sweep, acceptance, CallerB), all skipped while the August-start flag is set; the same gate skips more of
  the driver (FINDINGS "Session 131, later"). VM capture groups A-I recorded.

## 2. Work queue (the only authoritative queue; in order)

1. **`renewal-order`** (section 1 NEXT), then the **August-start skipped region** obligation.
2. **A7 closure items** (`docs/s1b-obligations.md` B): CloseSlot side effects and the "End negotiations" command; the user agent's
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

- Hindsight refreshed 2026-12-17 (session 131 end; sessions 130-131, 22 parts accepted). The VM itself was not retried.

## 4. Outstanding user decisions

- None pending (renewal-order promotion will be asked after its gates if a reference changes).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v30 on master (`kWorldSaveVersion` 30, World::transfer_stops; v29 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27g; scouting-off c27goff (read-only, hashes `c27g_refs.sha256`); fresh-career fc1e
  (`fresh.sh <tag> <tree> build-opt fc1e`; `fc1e_refs.sha256`, read-only); IA2 ia2s131 (`private-reference/ia2b/ia2s131_refs.sha256`).
  c27f / c27foff / fc1c / fc1d kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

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

- Session 131: main checkout on master (a684514 = merge of `settings131`, plus records), pushed; verify with ls-remote.
- Worktrees: ia2 on branch `renewal-order` (767bdc7, gated, not merged); `gate125` detached at a684514 (clean post-merge gate worktree:
  check out the merge commit detached, run gates.sh with it as tree); `eboot-enrichment` (locked, PS4 reference tooling);
  `agent-a063898532623c88a` (4 unmerged oracle commits: spec_scout_step.py),
  `agent-a8e57708e582e52ce` on `b4` (WIP, unbuilt), `s94unc` (unmerged release change, needs approval): kept for their unique work.
  Removed in session 129: i4, i4b, agent-ad764885393983d37, b4-t10 (no unique commits). IDA copy `private-reference/ida-bench/db/scan129.i64`
  deleted at session end. Session 130's `wake130.i64` deleted. Session 131's `set131.i64` deleted.
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` in a
  worktree needs `--out` / `--ctest` with absolute `private-reference/remediation/` paths; seed rows need `seed_db.py`,
  `classify_relocated.py`, `sigs.py make`, `check_names.py` before the pre-commit hook accepts them (the Ghidra step of
  `rebuild_names.sh` runs on the main checkout only); IDA scans work on copies under `private-reference/ida-bench/db/` (session 129:
  `scan129.i64`, delete when done); PS4 lookups: `python3 -I .claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py win|fn|search ...`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 131, master a684514)

- Post-merge s131pm / s131pmoff (gate125 detached at a684514) vs c27g / c27goff: METRICS, LOG, STATE, STEPS, IDLE METRICS / LOG / STATE
  SAME; ctest 152/152, 0 skipped; INPUTS UNCHANGED (6b60913497798b04). Fresh s131pmfc vs fc1d: METRICS, LOG, STEPS, RESUME STATE SAME;
  STATE only the negotiation value (0 -> 2) in `user_tracker`: recorded as fc1e. Rows in `docs/verification-log.tsv`.
- IA2 ia2s131_mixed / _retry (build de3b177, code identical to a684514): exit 0, 0 violations; earliest divergence from s130 STEP 5,
  2020-07-06 (negotiation 0 -> 2).
