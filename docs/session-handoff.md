# Session handoff (rolling operational snapshot)

Updated 2026-12-24, session 146. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default ag2, with fd3 and ia2ag2, or the names section 5 gives; every earlier reference is kept as history). S1b and T7 are closed; S1c waits for the user's answer (section 4). Then resume at section 1 "NEXT (session 147)" and the queue in section 2.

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

- **NEXT (session 147):** milestone **S1c**, plan `docs/s1c-plan.md`, state against its closing criteria in section 7 there. All five packages are done. A and B are merged into master.
  C (user commands, deadline day), D (objectives, prize money, European play-off places, youth leavers) and E (the first season's competitions, Football Life 2027) are on branch `s1c-user` (worktree `winter-order`), which contains master.
  To do after the user's answer (section 4): `promote_s1c.sh s147b ag3 fd4 ia2ag3`, set the gates.sh default to ag3, merge `s1c-user` into master and push by hand, `rebuild_names.sh`, chain `run_s1c.sh <tag> ag3 fd4 ia2ag3` on master in `gate125`, rows in the verification log.
  After the merge also run `src/tools/enrich/refresh.sh` from the main checkout and commit `docs/ps4-eboot.json` (two new PS4 names, a review flag of the dashboard check).
  Evidence: FINDINGS "Session 146, S1c packages C, D and E", with the first difference per commit and its proved cause.
- **T7 closed (2026-12-23; approved, merged, full chain after the merge green):** the computer clubs' original transfer search is the default of a career (`ml::career_options`). Accepted limits and what stays unverified: `docs/t7-checklist.md` sections 2 and 6.
  Ten random courses lie as close to the captured games as our own courses lie to each other (15 % against 12 % of the varying measures outside; the old default model 83 %). FINDINGS "T7 items W3, W1, J2 and A3" and "T7 items W2, W4 to W7".
- **Milestone:** S1c active, waiting for the acceptance; T7 closed. **S1b is formally accepted and closed** (2026-12-23, `docs/s1b-closure-report.md` section 9); reopen it only for a concrete finding that blocks acceptance. Open items by milestone: first section of `docs/s1b-obligations.md`.
- **Checks done at the acceptance:** private backup repaired and pushed; emulator evidence compared with the running game's data, no S1b evidence affected (FINDINGS "S1b acceptance: emulator evidence check").
- **Session 145 (merged):** S1b close and T7; evidence in FINDINGS "Session 145" entries. `pes_host --ml-days` starts only from a memory dump, which has no scout state; new careers are created by library code and the audits (HOST-1, S2).

## 2. Work queue (the only authoritative queue; in order)

1. **S1c:** integration and closure after the user's answer (section 4).
2. **S1d:** execution plan first, then offline research on news, messages, narrative events and cutscene triggers; no merge of S1d gameplay changes without the user's approval. Inputs from S1c: the message for a youth player who leaves (0x140EF5DD0), the payments of players' bonus clauses (0x140F7A710), the year's award player (0x141328230).
3. **VM queue row 34** when the machine is free: an exchange deal both ways, a renewal of eight or more rounds, the purchase of a short-loaned player.
4. **Housekeeping:** delete `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* / edit115_* dumps on the VM (copies verified), after agreement with the match-engine session.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86: **in use by the match-engine session** since 2026-12-23 (restart, larger disk, second Windows account, copy of the game). Do not use it until that session writes that it is back (unattended lab matches until about 16:00 AEDT on 24 December; the file `C:\games\me_lab\lab_run.stop` ends them after the running match, then tell that session); S1c plans no VM session.
  The saves from before probe 115 were restored and compared (7 of 7 files equal). About 11 GB free. Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp works again since probe 114). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). Since session 146 a sale agreed after a counter-offer runs at the accept.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **Transfer search:** on by default. `PES_ML_AGENTS=0` and `PES_AUDIT_AGENTS=0` give the old behaviour model (no transfer frequency setting); the audits run it unless told otherwise, because the older references need it. Full list of explicit limits: `docs/s1b-obligations.md` C.
- **Exchange players:** three deals stay refused with a report (plan section 7, items 1 to 3). **Formats of community databases** without dates or draw in the original program are reported and not built (FL27-1, extension layer in S2).
- Hindsight: refreshed 2026-12-23 (session 145).

## 4. Outstanding user decisions

- **Open, one question:** (a) promote the references of chain s147b as ag3, fd4 and ia2ag3, merge `s1c-user` into master and push; (b) accept the kept items of `docs/s1c-plan.md` section 7 and close S1c after the green chain on master. The night approvals of 23 December covered about eight hours and have ended.
- **Merge order agreed with the match-engine session:** S1c first; it then merges master into `match-engine` and repeats its gates before its own merge, which needs its own approval.
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v34 on `s1c-user` (`kWorldSaveVersion` 34: last finished results per competition, deadline clock); master has v33. **Older versions are refused, not converted**; no user save exists yet. Version history: FINDINGS and `world_save.h`.
- **Current baselines (search on, the career default; session 146, chain s146b, read-only):** ag2 (gates.sh default: main and idle audit), fd3 (career defaults), ia2ag2 (mixed, mixed_retry, loan_buy). Chain: `run_s1c.sh <tag> ag2 fd3 ia2ag2` in `gate125`.
- History, search off (2026-12-23, from s145f*): c27k (`PES_AUDIT_AGENTS=0`); scouting-off c27koff (`c27k_refs.sha256`); fresh career fc1j (`fresh.sh <tag> <tree> build-opt fc1j`); career defaults fd1
  (search off: `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd1`); IA2 ia2s145f with mixed, mixed_retry and loan_buy (`private-reference/ia2b/ia2s145f_refs.sha256`). All read-only.
  Previous c27j / c27joff / fc1i / ia2s145 and c27i / c27ioff / fc1h / ia2s141 kept.
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Before package B, search on (approved 2026-12-23, from chain s145t, read-only): fd2 (career defaults: `PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd2`), ag1 (main and idle audit with `PES_AUDIT_AGENTS=1`), ia2ag1 (mixed, mixed_retry, loan_buy).
  The search-off references above stay as they are; fd1 is reproduced with `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1`.
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 146 (2026-12-23, night): **standing approvals for that night**: packages C to E, both combined integrations and a formal close if every criterion holds; no VM, no scope growth, nothing destructive, no S1d gameplay merge. The first integration was done under it; the period has ended.
- Session 145 (2026-12-23): **S1c plan approved** with its working rules (plan section 6): search-on references only, emulator agreement closes rules no capture shows, no workarounds for Football Life 2027, no parallel agents, one question per combined run.
- Session 145 (2026-12-23): S1b accepted; T7 approved in full with three accepted limits; VM shared with the match engine; offline evidence before manual probes.
- Older decisions: `docs/user-decisions.md`.

## 7. Repository, branch, worktrees

- Session 146: branch `s1c-user` is checked out in the worktree `.claude/worktrees/winter-order`, contains master c1661f3 and is pushed; `s1c-calendar` is merged. `gate125` is the gate worktree (detached, clean, copy `db/functions.sqlite` into it first).
  Commit 235da79 carries an unasked line "Claude-Session: ..." in its message; it is pushed and stays.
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

## 8. Last clean verification (session 146)

- `s1c-user` at 15df694, chain s147b (2026-12-24): ctest 167/167, 0 skipped; main, idle, career and scripted runs complete with 0 missing competitions, resume SAME, inputs unchanged. They differ from ag2 / fd3 / ia2ag2 as packages C to E require (FINDINGS "First difference per commit"). Not promoted.
- Master c1661f3 after the merge of package B, chain s146bp (2026-12-23): ctest 165/165, main and idle SAME as ag2, career defaults and resume SAME as fd3, scripted runs SAME as ia2ag2, inputs unchanged.
- Chain script: `private-reference/remediation/run_s1c.sh <tag> <ag> <fd> <ia2ag>` (about 20 minutes; copy `db/functions.sqlite` into `gate125` first).
