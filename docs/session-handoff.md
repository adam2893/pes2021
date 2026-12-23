# Session handoff (rolling operational snapshot)

Updated 2026-12-23, session 145. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27k; preserve c27k / c27koff, c27j / c27joff and c27i / c27ioff; fresh-career references fc1j and, for the career defaults with the transfer search off, fd1; IA2 ia2s145f; with the search on, the career default: fd2, ag1, ia2ag1). S1b and T7 are closed; the next milestone is S1c, planned in docs/s1c-plan.md. Then resume at section 1 "NEXT (session 146)" and the queue in section 2.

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

- **NEXT (session 146):** milestone **S1c** (compatibility and clean-up), plan `docs/s1c-plan.md`. **Approved with both decisions (2026-12-23): start at once, no further question needed.** Working rules: section 6 of the plan. First package A (scan of all `shortcut:` assumptions, no game code), then package B.
  Package B starts from held captures: ranking rebuild on 26 June 2021 (probe 40), 29 December 2021 (probe 45), 26 June 2022 (probe 47), 30 December 2023 (probe 114); European knockout list filled on 11 July 2021 (probe 42). Tools: `private-reference/s1c/`.
- **T7 closed (2026-12-23; approved, merged, full chain after the merge green):** the computer clubs' original transfer search is the default of a career (`ml::career_options`). Accepted limits and what stays unverified: `docs/t7-checklist.md` sections 2 and 6.
  Ten random courses lie as close to the captured games as our own courses lie to each other (15 % against 12 % of the varying measures outside; the old default model 83 %). FINDINGS "T7 items W3, W1, J2 and A3" and "T7 items W2, W4 to W7".
- **Milestone:** S1c next, not started; T7 closed. **S1b is formally accepted and closed** (2026-12-23, `docs/s1b-closure-report.md` section 9); reopen it only for a concrete finding that blocks acceptance. Open items by milestone: first section of `docs/s1b-obligations.md`.
- **Checks done at the acceptance:** private backup repaired and pushed; emulator evidence compared with the running game's data, no S1b evidence affected (FINDINGS "S1b acceptance: emulator evidence check").
- **Session 145 on `s1b-close`, merged (each change its own commit; evidence in FINDINGS "Session 145" entries, status in the checklist):**
  - Default simulation: stored-wage scaling (6e5afe8), 1 January builds before the development (98f3336), scouting with stops "Never", season-start writer and state at
    load (292e6ec), the computer clubs' moves of 1 August in an August-start career (371484b, probe 115: 25 of 25 deals, exact), all lists of 5 August
    drawn before any fixture is filed (3c8ff5c, probe 115: 332 of 332 records).
  - Probe 115, careers 2 and 3: transfer settings and stops follow the port's rules; first window Disabled corrected (7381834).
  - Defaults (user decision D6): `ml::career_options` switches on scouting, player events and incoming offers for a career with a user club; `MlOptions{}` stays the bare set for tests.
    `pes_host --ml-days` starts only from a memory dump, which has no scout state; new careers are created by library code and the audits.
  - IA2 scenario `loan_buy` added (09e5ce7). Row 29's difficulty settings answered by emulation (afd42f2).
  - `august_start_gate_test` now expects the moves on 1 August, by probe 115's evidence (told to the user at the approval).
- **Session 145, `winter-order` merged into master (abb7edb):** European finals draw and reg 46 (f96c5dd), T7 1 January order (dff43ce); probes 113 and 114 analysed.
- Session 144: `reoffer` merged (3436bb9), the renewal re-offer after the player's counter. FINDINGS "Session 144".
- Session 143: menu renewal ported, `renewal` merged (07b881c). Session 142: probes 108-111 analysed. Earlier: FINDINGS and `git log`.

## 2. Work queue (the only authoritative queue; in order)

1. **S1c:** the packages of `docs/s1c-plan.md` in the order A, B, then C, D, E; afterwards the order of guide v5 section 18.
2. **Housekeeping:** delete `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* / edit115_* dumps on the VM (copies verified), after agreement with the match-engine session.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86: **in use by the match-engine session** since 2026-12-23 (restart, larger disk, second Windows account, copy of the game). Do not use it until that session writes that it is back; S1c plans no VM session.
  The saves from before probe 115 were restored and compared (7 of 7 files equal). About 11 GB free. Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp works again since probe 114). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). I4 / I4b agreed re-offers keep the I3b boundary.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **Transfer search:** on by default. `PES_ML_AGENTS=0` and `PES_AUDIT_AGENTS=0` give the old behaviour model (no transfer frequency setting); the audits run it unless told otherwise, because the older references need it. Full list of explicit limits: `docs/s1b-obligations.md` C.
- **S145-3 (S1c):** one overdue loan at an October checkpoint of the scripted-user runs, only with the old transfer model (0 at all 62 checkpoints with the search on); cause not examined.
- Hindsight: refreshed 2026-12-23 (session 145).

## 4. Outstanding user decisions

- None open. Next planned question: the new references and the merge after package B.
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v32 (`kWorldSaveVersion` 32: search layers in the career save). **v31 and older are refused, not converted**; no user save exists yet. Version history: FINDINGS and `world_save.h`.
- Baselines (2026-12-23, from s145f*): gates.sh default c27k; scouting-off c27koff (`c27k_refs.sha256`); fresh career fc1j (`fresh.sh <tag> <tree> build-opt fc1j`); career defaults fd1
  (search off: `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd1`); IA2 ia2s145f with mixed, mixed_retry and loan_buy (`private-reference/ia2b/ia2s145f_refs.sha256`). All read-only.
  Previous c27j / c27joff / fc1i / ia2s145 and c27i / c27ioff / fc1h / ia2s141 kept.
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- With the search on (approved 2026-12-23, from chain s145t, read-only): fd2 (career defaults: `PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd2`), ag1 (main and idle audit with `PES_AUDIT_AGENTS=1`), ia2ag1 (mixed, mixed_retry, loan_buy).
  The search-off references above stay as they are; fd1 is reproduced with `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1`.
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 145 (2026-12-23, last): **S1c plan approved**: search-on references only after package B (old model: unit tests and the smoke test `audit_idle_one_season`); emulator agreement closes rules no capture shows, with branches reported;
  overdue loan and old model without long work; no workarounds for Football Life 2027; long runs in the background, no parallel agents; approval stops: references and merge in one question per combined run, then the acceptance.
- Session 145 (2026-12-23): **T7 approved in full**: search as default, three accepted limits, references fd2 / ag1 / ia2ag1, merge and push, closure only after the verification after the merge; club ranking and Football Life 2027
  competition faults to S1c; then one consolidated S1c plan. S1c starts in a new session (user, 2026-12-23).
- Session 145 (2026-12-23): T7 steps approved: cycle in the save, second daily check, January with ten courses, the five-pass offset without fitting, no loss in summer, frequency or squads; offline evidence first.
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

- Session 145: branch `t7-january` is merged into master; it stays checked out in the worktree `.claude/worktrees/winter-order`. `s1b-close` and `winter-order` are merged.
  private-reference: probe112/row32, probe113, probe114, probe115 and s1bclose are new and on Gitea (e01dc02e).
- Worktrees `reoffer`, `s140`, `s141` were removed. New worktrees need an `eFootball-PES-2021`
  symlink, `db/functions.sqlite` and a `build-opt` configure (`-DCMAKE_BUILD_TYPE=RelWithDebInfo
  -DCMAKE_CXX_FLAGS_RELWITHDEBINFO='-O2 -g'`) before gates.sh. The main tree and `ia2` have no build folder since 2026-12-23 (disk cleanup): configure one before use.
- Worktrees: ia2 on branch `a7-close` (merged; reusable); `gate125` (clean post-merge gate worktree); `eboot-enrichment` (locked, PS4
  reference tooling); `agent-a063898532623c88a` (4 unmerged oracle commits), `agent-a8e57708e582e52ce` on `b4` (WIP), `s94unc`
  (unmerged release change, needs approval): kept for their unique work. IDA copy `private-reference/ida-bench/db/s134.i64` kept (row 27).
- Gate runs are serialized by `private-reference/remediation/.gate_lock`: a second gates.sh stops at once; IA2 (run.sh) is not locked.
- The public site's presentation lives in `adam2893/pes2021-dashboard` (dashboard.js, external.js, validate.mjs; session 139 commits
  046d392, 079a2d5, 9ba91f2); this repo's deploy workflow ships only the data files (summary, data, ps4-eboot, external-reference).
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` takes the gate
  stdout as `--out`, the verification log as `--log` and, in a worktree, `--dir` = the main tree's `private-reference/remediation`; IDA scans work on copies under `private-reference/ida-bench/db/`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md). It had stopped after 22 December: three cloned repositories in `external/s138` were nested in the backup. They are now
  stored as `src-clone.tar.gz` (restore compared, no difference) and ignored; pushed 2026-12-23, remote = local. After cloning anything into private-reference run `privref_backup.sh check`.
- Disk cleanup 2026-12-23 (user decision): the old `pesrecomp` folder is deleted; what we use is in `private-reference/pesrecomp` (`PROVENANCE.md`; includes the venv
  for `rebuild_names.sh` and `pesemu`), and the old path is a symlink to it. `git lfs dedup` in private-reference makes working files share space with the LFS store;
  rerun it after large additions (needs a clean tree: run `privref_backup.sh` first). ctest after the move: 164/164 passed, 0 skipped.

## 8. Last clean verification (session 145, master 1707c34, after the T7 merge; later commits are records only)

- Chain s145tp in `gate125` (2026-12-23, INPUTS UNCHANGED 477838039229ac73): ctest 163/163 passed, 0 failed, 0 skipped, main and scouting-off. Search off, SAME: main and idle vs c27k, scouting-off vs c27koff, fresh vs fc1j, fd1 (both resume SAME),
  IA2 mixed / retry / loan_buy vs ia2s145f. Search on, SAME: career defaults vs fd2 (resume SAME), main and idle vs ag1, IA2 mixed / retry / loan_buy vs ia2ag1. Rows in `docs/verification-log.tsv`.
- Chain script for the next integration: `private-reference/remediation/run_s145tp.sh` (compile the gate tree first; copy `db/functions.sqlite` after `rebuild_names.sh`).
