# Session handoff (rolling operational snapshot)

Updated 2026-12-23, session 145. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27k; preserve c27k / c27koff, c27j / c27joff and c27i / c27ioff; fresh-career references fc1j and, for the career defaults, fd1; IA2 ia2s145f). S1b is accepted and closed; the active milestone is T7 (docs/t7-checklist.md). Then resume at section 1 "NEXT (session 146)" and the queue in section 2.

Binding decisions: docs/user-decisions.md. Open obligations by milestone and limits: docs/s1b-obligations.md. Runtime questions: docs/vm-capture-queue.md. Evidence: FINDINGS.md (never read whole: `python3 -I src/tools/findings_index.py <regex>` then `--show <line>`).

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

- **NEXT (session 146):** milestone **T7**: every item of `docs/t7-checklist.md` is done and the full gate chain has passed on branch `t7-january`. Waiting for the user's approval (section 4), then: fast-forward merge into master,
  push by hand, gates after the merge (`gate125`), `rebuild_names.sh` from the main checkout, the T7 lines of the guide, dashboard and handoff closed, Hindsight refresh.
- **Done on `t7-january`, not merged:** the search is the default of a career (`ml::career_options`); W1 to W7 and J2 done. W5 found and fixed three more differences: renewals with the agent's club plan, the moved bits on 1 July, the winter countdown.
  Ten random courses lie as close to the captured games as our own courses lie to each other (15 % against 12 % of the varying measures outside; default model until now 83 %). FINDINGS "T7 items W3, W1, J2 and A3" and "T7 items W2, W4 to W7".
- **Milestone:** T7, the computer clubs' original transfer search as the default (approved 2026-12-23). **S1b is formally accepted and closed** (2026-12-23, `docs/s1b-closure-report.md`
  section 9); reopen it only for a concrete finding that blocks acceptance. Its open items, by milestone: first section of `docs/s1b-obligations.md`.
- **Checks done at the acceptance:** private backup repaired and pushed; emulator evidence compared with the running game's data, no S1b evidence affected (FINDINGS "S1b acceptance: emulator evidence check").
- **Session 145 on `s1b-close`, merged (each change its own commit; evidence in FINDINGS "Session 145" entries, status in the checklist):**
  - Default simulation: stored-wage scaling (6e5afe8), 1 January builds before the development (98f3336), scouting with stops "Never", season-start writer and state at
    load (292e6ec), the computer clubs' moves of 1 August in an August-start career (371484b, probe 115: 25 of 25 deals, exact), all lists of 5 August
    drawn before any fixture is filed (3c8ff5c, probe 115: 332 of 332 records).
  - Probe 115, careers 2 and 3: transfer settings and stops follow the port's rules; first window Disabled corrected (7381834).
  - Defaults (user decision D6): `ml::career_options` switches on scouting, player events and incoming offers for a career with a user club; `MlOptions{}` stays the bare set for tests.
    `pes_host --ml-days` starts only from a memory dump, which has no scout state; new careers are created by library code and the audits.
  - T7 only (off by default): the day's second club search after the first one's deals (033e332). The second daily call from the tracker step followed on `t7-january`.
  - IA2 scenario `loan_buy` added (09e5ce7). Row 29's difficulty settings answered by emulation (afd42f2).
  - `august_start_gate_test` now expects the moves on 1 August, by probe 115's evidence (told to the user at the approval).
- **Session 145, `winter-order` merged into master (abb7edb):** European finals draw and reg 46 (f96c5dd), T7 1 January order (dff43ce); probes 113 and 114 analysed.
- Session 144: `reoffer` merged (3436bb9), the renewal re-offer after the player's counter. FINDINGS "Session 144".
- Session 143: menu renewal ported, `renewal` merged (07b881c). Session 142: probes 108-111 analysed. Earlier: FINDINGS and `git log`.

## 2. Work queue (the only authoritative queue; in order)

1. **T7 closure** after the user's approval: the steps of section 1 "NEXT".
2. **Housekeeping:** delete `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* / edit115_* dumps on the VM (copies verified), after agreement with the match-engine session.
3. **After T7:** S1c, then the order of guide v5 section 18.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86: shared with the match-engine session, which reported it free on 2026-12-23 (its me_* files stay in `probe6`). Ask that session before use and tell it afterwards; T7 needs no VM.
  The saves from before probe 115 were restored and compared (7 of 7 files equal). About 11 GB free. Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp works again since probe 114). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). I4 / I4b agreed re-offers keep the I3b boundary.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **T7 search:** on by default on `t7-january`; off on master until the merge, where the transfer frequency setting has no effect. `PES_ML_AGENTS=0` and `PES_AUDIT_AGENTS=0` give the behaviour model. Full list of explicit limits: `docs/s1b-obligations.md` C.
- **S145-3 (S1c):** one overdue loan at an October checkpoint in the scripted-user runs, present in older references, not examined (`docs/s1b-obligations.md`).
- Hindsight: refreshed 2026-12-23 (session 145).

## 4. Outstanding user decisions

- **T7:** approve the search as default, the new search-on references (fd2, ag1, ia2ag1; section 5) and the merge of `t7-january` into master; accept the named limits (summer releases 66 against 68 to 76, January 2024 loan returns 251 against 210 to 247,
  new loans about 8 % above the port's median in three windows).
- **Club ranking:** the game rebuilds it twice a year (late June, about 29 December), the port never. Porting it changes all references; recommended for S1c, not T7. (`docs/s1b-obligations.md`, session 145)
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v32 on `t7-january` (`kWorldSaveVersion` 32: search layers in the career save; v31 and older refused, no conversion); master has v31. Version history: FINDINGS and `world_save.h`.
- Baselines (2026-12-23, from s145f*): gates.sh default c27k; scouting-off c27koff (`c27k_refs.sha256`); fresh career fc1j (`fresh.sh <tag> <tree> build-opt fc1j`); career defaults fd1
  (`PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd1`); IA2 ia2s145f with mixed, mixed_retry and loan_buy (`private-reference/ia2b/ia2s145f_refs.sha256`). All read-only.
  Previous c27j / c27joff / fc1i / ia2s145 and c27i / c27ioff / fc1h / ia2s141 kept.
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Proposed for approval (from chain s145t): fd2 = s145tdef (career defaults with the search on), ag1 = s145tag (main and idle audit, search on), ia2ag1 = s145tag_mixed / mixed_retry / loan_buy. The search-off references above stay as they are;
  fd1 is reproduced with `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1`.
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 145 (2026-12-23, last): T7 steps approved: cycle in the save, second daily check, January with ten courses, the five-pass offset without fitting, no loss in summer, frequency or squads; offline evidence first.
- Session 145 (2026-12-23): S1b accepted; T7 next, bounded checklist before implementation; emulation, held captures and automated runs before manual probes; VM shared with the match engine.
- Session 145 (2026-12-23, later): references and merge approved; report contents fixed; any post-merge difference is reported; then the acceptance request.
- Session 145 (2026-12-23): T7 off in S1b and its own milestone, no workaround for the frequency setting; scouting, player events and incoming offers on by default, verified together;
  combine gate runs where safe; no wider scope unless a discrepancy blocks acceptance; VM released to the match engine.
- Session 145 (2026-12-22): new references and the merge of `winter-order` approved; claims kept apart (2023 confirmed, 2027 static only, knockouts
  outstanding, T7 order corrected except S145-1, January shortfall open); then the VM captures and a finite S1b closure checklist.
- Session 144 (2026-12-22): session 143 closure approved; investigate Van Dijk without fitting; assembly may settle the high-chance
  miss without a probe; continue row 31, V5-1-V1 and the mandatory VM groups, row 27 deferred unless incidental; focus on closing S1b.
- Session 143 (2026-12-21): no new decisions (the M classification of session 142 was carried out).
- Older decisions: `docs/user-decisions.md`.

## 7. Repository, branch, worktrees

- Session 145: branch `t7-january` (T7 work, from master dfd6196), checked out in the worktree `.claude/worktrees/winter-order`. `s1b-close` and `winter-order` are merged.
  private-reference: probe112/row32, probe113, probe114, probe115 and s1bclose are new and on Gitea (e01dc02e).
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
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md). It had stopped after 22 December: three cloned repositories in `external/s138` were nested in the backup. They are now
  stored as `src-clone.tar.gz` (restore compared, no difference) and ignored; pushed 2026-12-23, remote = local. After cloning anything into private-reference run `privref_backup.sh check`. Mac disk: 26 GB free.

## 8. Last clean verification (session 145, branch `t7-january` at d9bdb2a; later commits are records only)

- Branch d9bdb2a (2026-12-23, chain s145t in `winter-order`, INPUTS UNCHANGED 477838039229ac73): ctest 163/163 passed, 0 failed, 0 skipped, main and scouting-off. Search off, SAME: main vs c27k, scouting-off vs c27koff, fresh vs fc1j,
  career defaults vs fd1 (both resume SAME), IA2 mixed / retry / loan_buy vs ia2s145f. Search on: career defaults (resume SAME), main, idle and scripted runs equal the W6 / W7 runs of the same code.
- Master 54e3506 (2026-12-23, chain s145pf in gate125, INPUTS UNCHANGED 99655a4f5f3a2e40): ctest 161/161, all references SAME. Rows in `docs/verification-log.tsv`.
