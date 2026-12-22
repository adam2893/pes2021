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

- **NEXT (session 146):** branch `s1b-close` (worktree `.claude/worktrees/winter-order`), ahead of master (`git log master..s1b-close`), **not merged**. All S1b captures are done and
  D1 to D6 are decided. In order:
  1. Gate chain on the final tree **done** (s145f at 576d90f, section 8).
  2. Wait for the user's approval of the new references (section 4). Then `private-reference/remediation/promote_c27k.sh`, the gates.sh default, REFERENCE_PROVENANCE.md,
     `private-reference/s1bclose/progress.py` (dashboard text, run in the worktree), the merge, rebuild_names and the post-merge gates.
  3. Final S1b report (`docs/s1b-closure-report.md`, fields PENDING) and the user's formal acceptance (`docs/s1b-closure-checklist.md` section 5).
  4. Then the T7 milestone (`docs/t7-promotion-assessment-2026-12-05.md` section 0).
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
- **Session 145 on `s1b-close` (each change its own commit; evidence in FINDINGS "Session 145" entries, status in the checklist):**
  - Default simulation: stored-wage scaling (6e5afe8), 1 January builds before the development (98f3336), scouting with stops "Never", season-start writer and state at
    load (292e6ec), the computer clubs' moves of 1 August in an August-start career (371484b, probe 115: 25 of 25 deals, exact), all lists of 5 August
    drawn before any fixture is filed (3c8ff5c, probe 115: 332 of 332 records).
  - Probe 115, careers 2 and 3: transfer settings and stops follow the port's rules; first window Disabled corrected (7381834).
  - Defaults (user decision D6): `ml::career_options` switches on scouting, player events and incoming offers for a career with a user club; `MlOptions{}` stays the bare set for tests.
    `pes_host --ml-days` starts only from a memory dump, which has no scout state; new careers are created by library code and the audits.
  - T7 only (off by default): the day's second club search after the first one's deals (033e332). DailyClubPass's second daily call from the tracker step is open (O).
  - IA2 scenario `loan_buy` added (09e5ce7). Row 29's difficulty settings answered by emulation (afd42f2).
  - `august_start_gate_test` now expects the moves on 1 August, by probe 115's evidence; tell the user again at the approval.
- **Session 145, `winter-order` merged into master (abb7edb):** European finals draw and reg 46 (f96c5dd), T7 1 January order (dff43ce); probes 113 and 114 analysed.
- Session 144: `reoffer` merged (3436bb9), the renewal re-offer after the player's counter. FINDINGS "Session 144".
- Session 143: menu renewal ported, `renewal` merged (07b881c). Session 142: probes 108-111 analysed. Earlier: FINDINGS and `git log`.

## 2. Work queue (the only authoritative queue; in order)

1. **`docs/s1b-closure-checklist.md`** (runs, items and decisions are done; section 5 remains). Scope rule there: a discovery joins only if it breaks a matrix requirement.
2. **Housekeeping:** delete
   `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* / edit115_* dumps on the VM (copies verified) when the match-engine work has released it.
3. **After S1b:** the T7 milestone. On request: checklist section 4 (deferrable items), replayer.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86: **released to the match-engine session on 2026-12-23** (its task pesme1, files me_* in `probe6`); start nothing there until it says the VM is free. The saves from before
  probe 115 were restored and compared (7 of 7 files equal). About 13 GB free. Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp works again since probe 114). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). I4 / I4b agreed re-offers keep the I3b boundary.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **T7 agents** off by default; own milestone after S1b (D3). While off, the transfer frequency setting has no effect. Full list of explicit limits: `docs/s1b-obligations.md` C.

- Hindsight: refreshed 2026-12-22 (session 145).

## 4. Outstanding user decisions

- D1 to D6 are decided (`docs/user-decisions.md`).
- **New references** (successors of c27j / c27joff / fc1i / ia2s145, plus first references for `loan_buy` and the new defaults): **asked 2026-12-23**, proposed names c27k / c27koff, fc1j, ia2s145f, fd1 (career defaults). Attribution: main audit from
  step 159 (2022-01-02, S145-1), fresh career from step 31 (2020-08-01, row 30), row 5 from the August 2023 tournaments; 7381834 and the defaults change no existing configuration.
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

- Session 145 (2026-12-23): T7 off in S1b and its own milestone, no workaround for the frequency setting; scouting, player events and incoming offers on by default, verified together;
  combine gate runs where safe; no wider scope unless a discrepancy blocks acceptance; VM released to the match engine.
- Session 145 (2026-12-22): new references and the merge of `winter-order` approved; claims kept apart (2023 confirmed, 2027 static only, knockouts
  outstanding, T7 order corrected except S145-1, January shortfall open); then the VM captures and a finite S1b closure checklist.
- Session 144 (2026-12-22): session 143 closure approved; investigate Van Dijk without fitting; assembly may settle the high-chance
  miss without a probe; continue row 31, V5-1-V1 and the mandatory VM groups, row 27 deferred unless incidental; focus on closing S1b.
- Session 143 (2026-12-21): no new decisions (the M classification of session 142 was carried out).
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

- Branch `s1b-close` at 576d90f (2026-12-23, chain s145f, INPUTS UNCHANGED 483e1f10f1408131): ctest 161/161 passed, 0 failed, 0 skipped, main and scouting-off. Main, scouting-off, fresh career, IA2 default / retry,
  `loan_buy` and agents-on all SAME as chain s145d (415bec1), which differs from the current references as predicted (section 4). Career defaults s145fdef: five seasons, idle user, resume SAME.
- Master: s145pm / s145pmoff vs c27j / c27joff all SAME; ctest 160/160 passed, 0 failed, 0 skipped; INPUTS UNCHANGED (b364d7f751661de8).
- Fresh s145pmfc SAME vs fc1i, resume SAME, 5 known unsupported classes. IA2 s145pm_mixed / _retry identical to ia2s145.
- Branch gates s145a (dff43ce, SAME as c27i), s145g / s145goff / s145fc / IA2 (a267d82, first difference 5 August 2023 as predicted). Rows in `docs/verification-log.tsv`.
