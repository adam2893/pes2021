# Session handoff (rolling operational snapshot)

Updated 2026-12-27, session 149 (after session 148). Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (the names section 5 gives: ag9, fd10, ia2ag9, mp3; every earlier reference is kept as history). S1 is closed; S2 is approved in full (order A, B, D, E, C, G) and under way. Then resume at section 1 "NEXT (session 149)" and the queue in section 2.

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

- **NEXT (session 149):** **S2 is approved in full (2026-12-26)**: packages A, B, D, E, C, G with the acceptance criteria of `docs/s1-assessment-2026-12-26.md` section 6; the conditions stand in `docs/user-decisions.md`.
  **Done and merged:** A (save files, chain s149e), E (four approximations replaced by the original's rules, chains s149h and s149j, approved 2026-12-27, `docs/s2e-approval.md`), B (a career played by typed commands, chain s149f), D (build and tests on another computer, chain s149g), and with chain s149h package C part 1 (read-only views `ml/career_view.h`, match interface `match/match_interface.h`, confirmed by the match-engine session by reading); with chain s149i package C part 2 (tables by owner, competition formats, one owner per state part), which completes C. Evidence: FINDINGS "S2 package A" to "E".
  **Package B: the user's play test is done (27 December, `docs/playtests.md`, 19 findings with classes); acceptance is conditional** on the repairs and on a check of the corrected program by the user. Three faults of the engine are repaired (one player, one set of talks; clubless players answered; contracts closed and their number used again), with tests (chain s150f). The tested build, its saves and logs stay unchanged (`private-reference/playtest/s2b`, tag `s2b-playtest`; copy with checksums `private-reference/s2b/playtest-evidence-20261227`).
  **Gate receipts** (finding 3, register S2-P2) are built on branch `s2-gate-receipts`, equal to the captures, together with the scripted manager's keeping to the menus (S2-P1). They change every career with a manager: run the candidates, then ask the user for new references.
  What is left of S2: the user's check of the corrected program, the decision on the gate receipts, then G.
  Each package is merged and pushed without asking when the full pass is green and every reference is unchanged; a change of a reference needs the user's approval first.
  After every merge: `src/tools/light_checks.sh <tree>`; the full pass again unless `src/tools/same_inputs.py compare` proves all inputs identical.
- **Milestones closed:** S1a, S1b (2026-12-23, `docs/s1b-closure-report.md` section 9; reopen only for a finding that blocks acceptance), T7 (`docs/t7-checklist.md` sections 2 and 6), S1c (`docs/s1c-plan.md` section 7), S1d (`docs/s1d-closure-report.md`, scenes `docs/s1d-inventory.md`), S1e (`docs/s1e-closure-report.md`, `docs/s1e-inventory.md` section 7), S1E-8. Accepted limits stand in those reports, open items by milestone in `docs/s1b-obligations.md`.
  A played career stops at a story scene (`ml/scenes.h`); unattended runs choose a policy (`ml/scene_automation.h`, `ml/manager_automation.h`; audits `PES_AUDIT_SCENES`, `PES_AUDIT_POSTS`): policy, not game behaviour. A dismissal at runtime stays a verification obligation (S1E-6).
- `pes_host --career` creates and plays a career; `pes_host --ml-days` still starts from a memory dump, which has no scout state.
- **Match engine, slice A accepted and merged (2026-12-25):** ball contacts and every kick of the plan are portable code (`src/game/match/`), equal to the original in recorded matches; `pes_host --data <dir> --kick <file>` plays one kick. **Slice B (one player: movement and ball control) is finished on 2026-12-27 on branch `worktree-match-engine`, waits for the user's acceptance and play test V1** (`docs/playtests.md`, build and start line there).
  Other players only stand, goalkeepers and decisions are missing. Report `docs/me/slice-b-report.md`, hours for slices C to E `docs/me/roadmap.md`, state and next steps `docs/me/handoff.md`. No career code changes.

## 2. Work queue (the only authoritative queue; in order)

1. **Gate receipts:** candidates for new references on `s2-gate-receipts`, decision of the user; a check of **the corrected program** by the user (short task list in `docs/playtests.md`).
2. **S2 package G** after both. Then, when S2 is formally closed, **MD1** (`docs/md1-plan.md`, approved 2026-12-27), a career's match day through the match interface and back (guide 18.2a, 18.15). Write to the match-engine session before every push to master and before a full pass; at most two heavy jobs over both sessions.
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
- Hindsight: refreshed 2026-12-27 (session 149).

## 4. Outstanding user decisions

- **S2 package B:** the check of the corrected program (`docs/playtests.md`), and the gate receipts with their new references (branch `s2-gate-receipts`).
- **Match engine:** moving the name proposals and findings of `docs/me/` into `db/seeds` and FINDINGS.md; whether the classifier of relocated functions may admit `atan2f` and indirect jumps (two functions wait for it).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v38 on master (accepted by the user 2026-12-26). **From version 38 on every later version must load older saves** (rule and steps in `world_save.h`; stored samples of each version in `tests/golden/saves` and, for a real career, in private-reference); versions before 38 are refused with their reason. Slots on disk: `ml/save_slots.h` over `engine/storage/storage.h`. A career cannot be saved while a story scene waits.
- **Current baselines (search on, the career default; approved 2026-12-27, chain s149j, read-only):** ag9 (main and idle audit), fd10 (career defaults), ia2ag9 (mixed, mixed_retry, loan_buy), mp3 (four careers with changes of post). Whole pass: `full_pass.sh <tag> ag9 fd10 ia2ag9 mp3` (section 8). **Always name them.** The default inside `gates.sh` is ag9; that file counts as an input of `same_inputs.py`, so change it only right before a full pass. A scripted career by hand needs `PES_AUDIT_AGENTS=1`, as the full pass sets it; without it even an unchanged tree differs.
- Earlier ones, search on, all read-only (chain: names): s149c: ag8, fd9, ia2ag8, mp2; s148d: ag7, fd8, ia2ag7, mp1; s148a: ag6, fd7, ia2ag6; s147r: ag5, fd6, ia2ag5; s147p: ag4, fd5, ia2ag4; s147b: ag3, fd4, ia2ag3; s146b: ag2, fd3, ia2ag2.
- History, search off (2026-12-23, from s145f*): c27k (`PES_AUDIT_AGENTS=0`); scouting-off c27koff (`c27k_refs.sha256`); fresh career fc1j (`fresh.sh <tag> <tree> build-opt fc1j`); career defaults fd1
  (search off: `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd1`); IA2 ia2s145f with mixed, mixed_retry and loan_buy (`private-reference/ia2b/ia2s145f_refs.sha256`). All read-only.
  Previous c27j / c27joff / fc1i / ia2s145 and c27i / c27ioff / fc1h / ia2s141 kept.
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Before package B, search on (approved 2026-12-23, from chain s145t, read-only): fd2 (career defaults: `PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd2`), ag1 (main and idle audit with `PES_AUDIT_AGENTS=1`), ia2ag1 (mixed, mixed_retry, loan_buy).
  The search-off references above stay as they are; fd1 is reproduced with `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1`.
- Persistence rules for new World fields: `docs/s1b-obligations.md` section 9.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 149, after session 148 (2026-12-27, morning): **the play test of package B is done, acceptance conditional** on repaired blocking findings and a verified corrected program; every finding gets a class, original behaviour stays.
- Session 149, after session 148 (2026-12-27): **package E approved** with new references, and **the MD1 plan approved** with checks on the match report and the choice of the eleven within one hour, if the original's rule is readable at once.
- Session 149, after session 148 (2026-12-26, night): **progressive playable integration and human tests** as a rule of the project (guide 18.15, `docs/playtests.md`, placeholders in the register section 10); MD1 right after S2; the match engine's roadmap brings visible play per slice. History, line editing and Tab in package B; no FTXUI, the original menus directly after S2.
- Session 149, after session 148 (2026-12-26, evening): **S2 approved in full**, with rules for merging, the stop after package B, five hours at most for package E, a three-hour feasibility study of assets and presentation when the UI stage begins, a storage interface without platform types, and a command reference for the playable career.
- Session 149, after session 148 (2026-12-26, evening): **platforms and renderer:** Windows, macOS, Linux, Steam Deck, Android, iOS; bgfx or SDL3 GPU chosen later by a bounded evaluation; no work on it now.
- Session 149, after session 148 (2026-12-26, evening): **S1E-8 approved** (ag8, fd9, ia2ag8, mp2; merge; S1 closes if the full pass on master is green); a second full pass only left out on proof by hashes; shared specification between Master League and match engine; short original quotes allowed in public; preliminary positions on S2, which begins only after approval.
- Session 149, after session 148 (2026-12-26): **S1e integration 2 approved and S1e closed**: ag7, fd8, ia2ag7, mp1; save v38; HOST-2 mandatory in S2; S1E-8 at once; register reconciled; then the assessment; no substantial S2 work before its review.
- Session 148 (2026-12-25): **S1e integration 1 approved** (references ag6, fd7, ia2ag6; save v37; merge); packages E, F and G without further approval between them; requirements for integration 2 and the closing report in the register.
- Session 147 (2026-12-25): **S1d integration 2 approved**: references ag5, fd6, ia2ag5; merge; first answer to scenes as a policy of automatic runs only; save v36; accounting of the 205 scenes; closing of S1d if the chain on master is green; then the plan for S1e, automation first.

## 7. Repository, branch, worktrees

- Beside session 148 and session 149: branch `worktree-match-engine` (worktree `.claude/worktrees/match-engine`, the match-engine session's own): slice B with master b6d40d7c, not merged, waits for the user; `worktree-me-slice-c` in the same worktree is the start of slice C. Leave the worktree to that session.
- Session 149 (after session 148): **`s2-playtest-fixes`** (repairs after the play test, merged 2026-12-27) in `.claude/worktrees/s2-structure`; **`s2-gate-receipts`** (gate receipts and the scripted manager's menus, not merged, waits for the user) in `.claude/worktrees/s2-morale`.
- Session 149 (after session 148): branch **`s2-powf`** (S1-A4 and package C part 1) in worktree `.claude/worktrees/winter-order`; `s2-structure2` (package C part 2) in `.claude/worktrees/s2-structure`, both merged; `s2-morale2` (package E, merged 2026-12-27) in `.claude/worktrees/s2-morale` (both worktrees created 2026-12-27, each with a build folder). `s2-build`, `s2-structure`, `s2-program`, `s2-saves` and `s1-close` are merged; `s2-approx` and the older `s2-morale` are contained in `s2-morale2`.
- Branch `s1d-catalogue` is merged into master (2026-12-25, merge 2e3f97a). `gate125` is the gate worktree (detached, clean, copy `db/functions.sqlite` into it first).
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

## 8. Last clean verification (sessions 148, 149 and the match-engine session)

- **Branch `worktree-match-engine` with slice B and master b6d40d7c, whole pass me4 on b09caae3 (2026-12-27, beside session 148):** all ten careers SAME as ag9, fd10, ia2ag9 and mp3, inputs unchanged; ctest 218/218, 0 skipped, on b7f9e1b8 (one test repaired after the pass, no program code changed).
- **S2 package B after its play test, chain s150f on ad65ae31 (2026-12-27, session 149, after session 148):** ctest 213/213, 0 skipped; all ten careers SAME as ag9, fd10, ia2ag9 and mp3, every reload equal, 0 missing competitions, inputs unchanged. What was merged differs from that commit in documents only (compared by hashes, `same_inputs.py`).
- Before it package E, chain s149j on 025d838: ctest 212/212; its ten careers are the references in force.
- Whole pass: `same_inputs.py record <gate125> <remediation>/<tag>.before.json`, then `full_pass.sh <tag> <ag> <fd> <ia2ag> <mp>` in `private-reference/remediation` (about 30 minutes alone; copy `db/functions.sqlite` into `gate125` first).
