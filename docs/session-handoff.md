# Session handoff (rolling operational snapshot)

Updated 2026-12-27, session 149 (after session 148). Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (the names section 5 gives: ag10, fd11, ia2ag10, mp5; every earlier reference is kept as history). S1 and S2 are closed; MD1 is built and in the user's play test. Then resume at section 1 "NEXT (session 149)" and the queue in section 2.

Binding decisions: docs/user-decisions.md. Open obligations by milestone and limits: docs/s1b-obligations.md (its archive holds nothing open). Runtime questions: docs/vm-capture-queue.md. Evidence: FINDINGS.md (never read whole: `python3 -I src/tools/findings_index.py <regex>` then `--show <line>`).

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

- **NEXT (session 149): MD1 is built, branch `md1`** (`docs/md1-plan.md`; evidence FINDINGS "MD1: what a played match does to a career"). A match day goes through the match interface and back (`Career::play_match`, `ml/played_match.h`, `match/stand_in.h`), the program shows it (`match`) and logs the report. Criteria 1 to 3 are tested. **The user is doing the play test** (`docs/playtests.md`, first entry; program and saves in `private-reference/playtest/md1`, build d14de197: leave that folder alone). Every finding is repeated, compared with the original, classed and recorded there.
  **MD1 is closed only when** (user, 2026-12-27) the play test is accepted, the match engine's test view (part 6 of the plan, with that session) is complete, and all agreed gates have passed. Before the push to master: tell the match-engine session.
  Decided on 2026-12-27: references mp5; training counters after simulated matches wait for the next change of references (S1b-M2, a known gap: training is not complete); the eleven by hand waits for the UI stage (UI-L1).
  After every merge: `src/tools/light_checks.sh <tree>`; the full pass again unless `src/tools/same_inputs.py compare` proves all inputs identical.
- **S2 closed on 27 December 2026** (`docs/s2-closure-report.md`): save files, a career played by typed commands and tested by the user, four approximations replaced, gate receipts, structure for menus and match engine. A full ground is confirmed at runtime, a ground that is not full is static (register RV-5). The tested builds, saves and logs stay unchanged (`private-reference/playtest/s2b`, tag `s2b-playtest`; copies with checksums `private-reference/s2b/playtest-evidence-20261227` and `playtest-check-20261227`).
- **Milestones closed:** S1a, S1b (2026-12-23, `docs/s1b-closure-report.md` section 9; reopen only for a finding that blocks acceptance), T7 (`docs/t7-checklist.md` sections 2 and 6), S1c (`docs/s1c-plan.md` section 7), S1d (`docs/s1d-closure-report.md`, scenes `docs/s1d-inventory.md`), S1e (`docs/s1e-closure-report.md`, `docs/s1e-inventory.md` section 7), S1E-8. Accepted limits stand in those reports, open items by milestone in `docs/s1b-obligations.md`.
  A played career stops at a story scene (`ml/scenes.h`); unattended runs choose a policy (`ml/scene_automation.h`, `ml/manager_automation.h`; audits `PES_AUDIT_SCENES`, `PES_AUDIT_POSTS`): policy, not game behaviour. A dismissal at runtime stays a verification obligation (S1E-6).
- `pes_host --career` creates and plays a career; `pes_host --ml-days` still starts from a memory dump, which has no scout state.
- **Match engine, slice A accepted and merged (2026-12-25):** ball contacts and every kick of the plan are portable code (`src/game/match/`), equal to the original in recorded matches; `pes_host --data <dir> --kick <file>` plays one kick. **Slice B (one player: movement and ball control) is finished on 2026-12-27 on branch `worktree-match-engine`, waits for the user's acceptance and play test V1** (`docs/playtests.md`, build and start line there).
  Other players only stand, goalkeepers and decisions are missing. Report `docs/me/slice-b-report.md`, hours for slices C to E `docs/me/roadmap.md`, state and next steps `docs/me/handoff.md`. No career code changes.

## 2. Work queue (the only authoritative queue; in order)

1. **MD1**: the play test's findings, part 6 with the match-engine session, a full pass against mp5, the merge. Write to the match-engine session before every push to master and before a full pass; at most two heavy jobs over both sessions.
2. **UI and modding stage** after MD1, beginning with the three-hour study of formats and presentation (`docs/presentation-plan.md`).
3. **VM queue row 34** when the machine is free: an exchange deal both ways, a renewal of eight or more rounds, the purchase of a short-loaned player.
4. **Housekeeping:** delete `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* / edit115_* dumps on the VM (copies verified), after agreement with the match-engine session.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86: **free since 2026-12-25, shared with the match-engine session**: ask it before use (it runs unattended lab matches; `C:\games\me_lab\lab_run.stop` ends them after the running match). It has a second Windows account and a separate copy of the game, which also loads a copied career save (`docs/me/vm-lab.md`; S1e tried it on 2026-12-25 and left it as found, own folder `C:\games\me_lab\s1e`).
  **The VM crashed on 24 December at 13:24 AEDT** (blue screen 0x1A, first parameter 0x3F: a page read back from the swap file was wrong) and restarted by itself. Disk scan clean, no disk error on the server, cause not proved (`docs/me/vm-lab.md`).
  The saves from before probe 115 were restored and compared (7 of 7 files equal). About 11 GB free. Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp works again since probe 114). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). Since session 146 a sale agreed after a counter-offer runs at the accept.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **Transfer search:** on by default. `PES_ML_AGENTS=0` and `PES_AUDIT_AGENTS=0` give the old behaviour model (no transfer frequency setting); the audits run it unless told otherwise, because the older references need it. Explicit limits: `docs/s1b-obligations.md` section 6.
- **Exchange players:** three deals stay refused with a report (accepted; `docs/s1c-plan.md` section 7, items 1 to 3). **Formats of community databases** without dates or draw in the original program are reported and not built (FL27-1, extension layer in S2).
- **Test `career_terminal` can hang on macOS** (seen once in 14 and once in 10 runs, fails after about 35 s): the test stops reading the terminal before the program ends. A fault of the test, repaired on the match-engine branch, comes with its merge; until then run it again and say so.
- Hindsight: refreshed 2026-12-27 (session 149).

## 4. Outstanding user decisions

- **MD1:** the play test's verdict.
- **Match engine:** moving the name proposals and findings of `docs/me/` into `db/seeds` and FINDINGS.md; whether the classifier of relocated functions may admit `atan2f` and indirect jumps (two functions wait for it).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v39 on `md1` (adds how often a player's match rating was the best, `TrainingEntry::top_ratings`; v38 loads, samples stored); master has v38 (accepted by the user 2026-12-26). **From version 38 on every later version must load older saves** (rule and steps in `world_save.h`; stored samples of each version in `tests/golden/saves` and, for a real career, in private-reference); versions before 38 are refused with their reason. Slots on disk: `ml/save_slots.h` over `engine/storage/storage.h`. A career cannot be saved while a story scene waits.
- **Current baselines (search on, the career default; approved 2026-12-27, chain s151a, read-only):** ag10 (main and idle audit), fd11 (career defaults), ia2ag10 (mixed, mixed_retry, loan_buy), **mp5** (four careers with changes of post: every and every7 from s153a, approved 2026-12-27; dism and dism3 as in mp4, which stays; code before the national line-up repair needs mp4). Whole pass: `full_pass.sh <tag> ag10 fd11 ia2ag10 mp5` (section 8), one process at a time with `one_lane/full_pass.sh`. **Always name them.** `gates.sh` (default ag10) and `posts.sh` count as inputs of `same_inputs.py`; a pass against mp3 or older needs `posts.sh.before_ag10`. A scripted career by hand needs `PES_AUDIT_AGENTS=1`, as the full pass sets it; without it even an unchanged tree differs.
- Earlier ones, search on, all read-only (chain: names): s149j: ag9, fd10, ia2ag9, mp3; s149c: ag8, fd9, ia2ag8, mp2; s148d: ag7, fd8, ia2ag7, mp1; s148a: ag6, fd7, ia2ag6; s147r: ag5, fd6, ia2ag5; s147p: ag4, fd5, ia2ag4; s147b: ag3, fd4, ia2ag3; s146b: ag2, fd3, ia2ag2.
- History, search off (2026-12-23, from s145f*): c27k (`PES_AUDIT_AGENTS=0`); scouting-off c27koff (`c27k_refs.sha256`); fresh career fc1j (`fresh.sh <tag> <tree> build-opt fc1j`); career defaults fd1
  (search off: `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd1`); IA2 ia2s145f with mixed, mixed_retry and loan_buy (`private-reference/ia2b/ia2s145f_refs.sha256`). All read-only.
  Previous c27j / c27joff / fc1i / ia2s145 and c27i / c27ioff / fc1h / ia2s141 kept.
  Older ones: `private-reference/remediation/REFERENCE_PROVENANCE.md`.
- Before package B, search on (approved 2026-12-23, from chain s145t, read-only): fd2 (career defaults: `PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd2`), ag1 (main and idle audit with `PES_AUDIT_AGENTS=1`), ia2ag1 (mixed, mixed_retry, loan_buy).
  The search-off references above stay as they are; fd1 is reproduced with `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1`.
- Persistence rules for new World fields: `docs/s1b-obligations.md` section 9.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 149, after session 148 (2026-12-27): **package B accepted** after the user's play test and check of the corrected program; next the references of the gate receipts, G, the closing of S2, then MD1. No further long test by hand without a new fault of weight.
- Session 149, after session 148 (2026-12-27): **package E approved** with new references, and **the MD1 plan approved** with checks on the match report and the choice of the eleven within one hour, if the original's rule is readable at once.
- Session 149, after session 148 (2026-12-26, night): **progressive playable integration and human tests** as a rule of the project (guide 18.15, `docs/playtests.md`, placeholders in the register section 10); MD1 right after S2; the match engine's roadmap brings visible play per slice. History, line editing and Tab in package B; no FTXUI, the original menus directly after S2.
- Session 149, after session 148 (2026-12-26, evening): **S2 approved in full**, with rules for merging, the stop after package B, five hours at most for package E, a three-hour feasibility study of assets and presentation when the UI stage begins, a storage interface without platform types, and a command reference for the playable career.
- Session 149, after session 148 (2026-12-26, evening): **platforms and renderer:** Windows, macOS, Linux, Steam Deck, Android, iOS; bgfx or SDL3 GPU chosen later by a bounded evaluation; no work on it now.
- Session 149, after session 148 (2026-12-26, evening): **S1E-8 approved** (ag8, fd9, ia2ag8, mp2; merge; S1 closes if the full pass on master is green); a second full pass only left out on proof by hashes; shared specification between Master League and match engine; short original quotes allowed in public; preliminary positions on S2, which begins only after approval.
- Session 149, after session 148 (2026-12-26): **S1e integration 2 approved and S1e closed**: ag7, fd8, ia2ag7, mp1; save v38; HOST-2 mandatory in S2; S1E-8 at once; register reconciled; then the assessment; no substantial S2 work before its review.
- Session 148 (2026-12-25): **S1e integration 1 approved** (references ag6, fd7, ia2ag6; save v37; merge); packages E, F and G without further approval between them; requirements for integration 2 and the closing report in the register.

## 7. Repository, branch, worktrees

- Beside session 148 and session 149: branch `worktree-match-engine` (worktree `.claude/worktrees/match-engine`, the match-engine session's own): slice B with master a40470d9, not merged, waits for the user; `worktree-me-slice-c` in the same worktree is the start of slice C. Leave the worktree to that session.
- Session 149 (after session 148): **`md1`** (active) in `.claude/worktrees/s2-morale`, where `s2-gate-receipts` was before. `s2-gate-receipts` (gate receipts and closing of S2) is merged (2026-12-27); `s2-playtest-fixes` (merged 2026-12-27) in `.claude/worktrees/s2-structure`.
- Session 149 (after session 148): branch **`s2-powf`** (S1-A4 and package C part 1) in worktree `.claude/worktrees/winter-order`; `s2-structure2` (package C part 2) in `.claude/worktrees/s2-structure`, both merged; `s2-morale2` (package E, merged 2026-12-27) in `.claude/worktrees/s2-morale` (both worktrees created 2026-12-27, each with a build folder). `s2-build`, `s2-structure`, `s2-program`, `s2-saves` and `s1-close` are merged; `s2-approx` and the older `s2-morale` are contained in `s2-morale2`.
- Branch `md1-view` (match-engine session, begun 2026-12-27): part 6 of MD1, slice B merged with `md1`. Planned order for master, each with the user's word: slice B, `md1`, `md1-view`. The view opens beside the career and never decides a result.
- Branch `s1d-catalogue` is merged into master (2026-12-25, merge 2e3f97a). `gate125` is the gate worktree (detached, clean, copy `db/functions.sqlite` into it first).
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

## 8. Last clean verification (sessions 148, 149 and the match-engine session)

- **Branch `worktree-match-engine` with slice B and master b6d40d7c, whole pass me4 on b09caae3 (2026-12-27, beside session 148):** all ten careers SAME as ag9, fd10, ia2ag9 and mp3, inputs unchanged; ctest 218/218, 0 skipped, on b7f9e1b8 (one test repaired after the pass, no program code changed).
- **MD1, chain s153a on d14de197 (branch `md1`, 2026-12-27, session 149, after session 148; one lane):** ctest 217/217, 0 skipped; main, idle, career defaults, resume and three scripted careers SAME as ag10, fd11, ia2ag10; dism and dism3 SAME as mp4; **every and every7 DIFF** as expected from the national line-up repair (with MD1 alone both were SAME); every reload equal, inputs unchanged. Commits after it change documents only. Both are now in mp5.
- **S2 package G, chain s152a on cb62bf85 (2026-12-27, session 149, after session 148):** ctest 213/213, 0 skipped; all ten careers SAME as ag10, fd11, ia2ag10 and mp4, every reload equal, 0 missing competitions, inputs unchanged. What was merged differs from that commit in documents only (compared by hashes, `same_inputs.py`).
- Whole pass: `same_inputs.py record <gate125> <remediation>/<tag>.before.json`, then `full_pass.sh <tag> <ag> <fd> <ia2ag> <mp>` in `private-reference/remediation` (about 30 minutes alone; copy `db/functions.sqlite` into `gate125` first).
