# Session handoff (rolling operational snapshot)

Updated 2026-12-26, session 149 (after session 148). Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, ag8, with fd9, ia2ag8 and mp2, or the names section 5 gives; every earlier reference is kept as history). S1 is closed; S2 is approved in full (order A, B, D, E, C, G) and under way. Then resume at section 1 "NEXT (session 149)" and the queue in section 2.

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

- **NEXT (session 149):** **S2 is approved in full (2026-12-26, evening)**: packages A, B, D, E, C, G with the acceptance criteria of `docs/s1-assessment-2026-12-26.md` section 6; the conditions stand in `docs/user-decisions.md`.
  **Package A (save files) is done and merged** (chain s149e, section 8): numbered slots with the save before the last one, a storage interface without platform types, atomic writes (macOS; POSIX), saves of version 38 readable by every later version, a load inside the running program. Evidence: FINDINGS "S2 package A".
  **Package B (a career played by typed commands) is built and verified by machine** (chain s149f, section 8; FINDINGS "S2 package B"; for the player: `docs/career-program.md`). It closes with the user's own test, from the creation of a career to the winter transfer window (`docs/playtests.md`). The tested build is kept unchanged: tag `s2b-playtest`, program and start script in `private-reference/playtest/s2b/`.
  **The user's test does not hold up the rest** (night mandate, `docs/user-decisions.md`): packages D, E and C follow in this order on branch `s2-program` or branches of their own. S2 is not closed before that test.
  Each package is merged and pushed without asking when the full pass is green and every reference is unchanged; a change of a reference needs the user's approval first.
  After every merge: `src/tools/light_checks.sh <tree>`; the full pass again unless `src/tools/same_inputs.py compare` proves all inputs identical.
- **S1e closed (2026-12-26; integration 2 merged as 332e03d, chain s149a on master equal to the approved references):** offers, change of club, national team beside the club, end of a post, dismissal, coach market. Report with limits: `docs/s1e-closure-report.md`; what a change of post does to every part of the career: `docs/s1e-inventory.md` section 7; tools and notes: `private-reference/s1e/notes.md`.
  Scripted careers with changes of post: `PES_AUDIT_POSTS`, `src/game/ml/manager_automation.h` (policy, not game behaviour). A dismissal at runtime stays a verification obligation (S1E-6).
- **S1d closed (2026-12-25; integration 2 merged, full chain on master green, closing approved by the user on that condition):** 57 of 88 kinds of message, 104 of 205 story scenes with their effects, awards, players of the year, mail and scene texts. Report with limits and evidence kinds: `docs/s1d-closure-report.md`; accounting of all scenes: `docs/s1d-inventory.md`.
  A played career stops at a story scene (`ml/scenes.h`); unattended runs must choose a policy (`MlOptions::scene_answer = first_answer()`, `ml/scene_automation.h`; audits: `PES_AUDIT_SCENES`). The star players' wage equals all 17,719 captured renewals. Three small rests of S1b-D1 were handed to S1e (S1D-12).
- **S1c closed (2026-12-24; accepted, merged, full chain on master green):** rare transfer commands of the user, transfer deadline day by the hour, objectives and prize money, club ranking, national finals, complete first season. State per criterion and the four accepted limits: `docs/s1c-plan.md` section 7.
  Evidence: FINDINGS "Session 146" entries, with the first difference per commit and its proved cause; what stays unverified against the running game: queue row 34 of `docs/vm-capture-queue.md`.
- **T7 closed (2026-12-23; approved, merged, full chain after the merge green):** the computer clubs' original transfer search is the default of a career (`ml::career_options`). Accepted limits and what stays unverified: `docs/t7-checklist.md` sections 2 and 6.
  Ten random courses lie as close to the captured games as our own courses lie to each other (15 % against 12 % of the varying measures outside; the old default model 83 %). FINDINGS "T7 items W3, W1, J2 and A3" and "T7 items W2, W4 to W7".
- **Milestone:** S1a, S1b, T7, S1c, S1d and S1e closed; S1E-8 merged; S2 in work. **S1b is formally accepted and closed** (2026-12-23, `docs/s1b-closure-report.md` section 9); reopen it only for a concrete finding that blocks acceptance. Open items by milestone: `docs/s1b-obligations.md`.
- **Checks done at the acceptance:** private backup repaired and pushed; emulator evidence compared with the running game's data, no S1b evidence affected (FINDINGS "S1b acceptance: emulator evidence check").
- `pes_host --career` creates and plays a career; `pes_host --ml-days` still starts from a memory dump, which has no scout state.
- **Match engine, slice A accepted and merged (2026-12-25):** ball contacts and every kick of the plan are portable code (`src/game/match/`), equal to the original in recorded matches; `pes_host --data <dir> --kick <file>` plays one kick. Slice B (one player: movement and ball control) is active.
  Players, goalkeepers and decisions still come from outside, nothing is playable. Report and estimate for slices B to E: `docs/me/slice-a-report.md`; state and next steps: `docs/me/handoff.md`. No career code changes.

## 2. Work queue (the only authoritative queue; in order)

1. **S2 packages D,** E (hard limit five hours, morale first), C (also: lists of the typed program as data, apart from printing), G. Then the plan of **MD1**, a career's match day through the match interface and back (guide 18.2a, 18.15). Write to the match-engine session before every push to master and before a full pass; at most two heavy jobs over both sessions.
2. **VM queue row 34** when the machine is free: an exchange deal both ways, a renewal of eight or more rounds, the purchase of a short-loaned player.
3. **Housekeeping:** delete `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* / edit115_* dumps on the VM (copies verified), after agreement with the match-engine session.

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
- Hindsight: refreshed 2026-12-26 (session 149).

## 4. Outstanding user decisions

- **Match engine:** moving the name proposals and findings of `docs/me/` into `db/seeds` and FINDINGS.md; whether the classifier of relocated functions may admit `atan2f` and indirect jumps (two functions wait for it).
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v38 on master (accepted by the user 2026-12-26). **From version 38 on every later version must load older saves** (rule and steps in `world_save.h`; stored samples of each version in `tests/golden/saves` and, for a real career, in private-reference); versions before 38 are refused with their reason. Slots on disk: `ml/save_slots.h` over `engine/storage/storage.h`. A career cannot be saved while a story scene waits.
- **Current baselines (search on, the career default; approved 2026-12-26, chain s149c, read-only):** ag8 (main and idle audit), fd9 (career defaults), ia2ag8 (mixed, mixed_retry, loan_buy), mp2 (four careers with changes of post). Chain: `run_s1c.sh <tag> ag8 fd9 ia2ag8` in `gate125`, then `posts.sh <tag>_posts <tree> <remediation>/mp2`.
- S1e integration 2 (chain s148d, read-only): ag7, fd8, ia2ag7, mp1.
- S1e integration 1 (chain s148a, read-only): ag6, fd7, ia2ag6.
- S1d integration 2 (chain s147r, read-only): ag5, fd6, ia2ag5.
- S1d integration 1 (chain s147p, read-only): ag4, fd5, ia2ag4.
- Before S1d, search on (chain s147b, read-only): ag3, fd4, ia2ag3.
- Before packages C to E, search on (chain s146b, read-only): ag2, fd3, ia2ag2.
- History, search off (2026-12-23, from s145f*): c27k (`PES_AUDIT_AGENTS=0`); scouting-off c27koff (`c27k_refs.sha256`); fresh career fc1j (`fresh.sh <tag> <tree> build-opt fc1j`); career defaults fd1
  (search off: `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd1`); IA2 ia2s145f with mixed, mixed_retry and loan_buy (`private-reference/ia2b/ia2s145f_refs.sha256`). All read-only.
  Previous c27j / c27joff / fc1i / ia2s145 and c27i / c27ioff / fc1h / ia2s141 kept.
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Before package B, search on (approved 2026-12-23, from chain s145t, read-only): fd2 (career defaults: `PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd2`), ag1 (main and idle audit with `PES_AUDIT_AGENTS=1`), ia2ag1 (mixed, mixed_retry, loan_buy).
  The search-off references above stay as they are; fd1 is reproduced with `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1`.
- Persistence rules for new World fields: `docs/s1b-obligations.md` section 9.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 149, after session 148 (2026-12-26, night): **progressive playable integration and human tests** as a rule of the project (guide 18.15, `docs/playtests.md`, placeholders in the register section 10); MD1 right after S2; the match engine's roadmap brings visible play per slice. History, line editing and Tab in package B; no FTXUI, the original menus directly after S2.
- Session 149, after session 148 (2026-12-26, evening): **S2 approved in full**, with rules for merging, the stop after package B, five hours at most for package E, a three-hour feasibility study of assets and presentation when the UI stage begins, a storage interface without platform types, and a command reference for the playable career.
- Session 149, after session 148 (2026-12-26, evening): **platforms and renderer:** Windows, macOS, Linux, Steam Deck, Android, iOS; bgfx or SDL3 GPU chosen later by a bounded evaluation; no work on it now.
- Session 149, after session 148 (2026-12-26, evening): **S1E-8 approved** (ag8, fd9, ia2ag8, mp2; merge; S1 closes if the full pass on master is green); a second full pass only left out on proof by hashes; shared specification between Master League and match engine; short original quotes allowed in public; preliminary positions on S2, which begins only after approval.
- Session 149, after session 148 (2026-12-26): **S1e integration 2 approved and S1e closed**: ag7, fd8, ia2ag7, mp1; save v38; HOST-2 mandatory in S2; S1E-8 at once; register reconciled; then the assessment; no substantial S2 work before its review.
- Session 148 (2026-12-25): **S1e integration 1 approved** (references ag6, fd7, ia2ag6; save v37; merge); packages E, F and G without further approval between them; requirements for integration 2 and the closing report in the register.
- Session 147 (2026-12-25): **S1d integration 2 approved**: references ag5, fd6, ia2ag5; merge; first answer to scenes as a policy of automatic runs only; save v36; accounting of the 205 scenes; closing of S1d if the chain on master is green; then the plan for S1e, automation first.

## 7. Repository, branch, worktrees

- Session 149 (after session 148): branch **`s2-program`** (package B, then D) in worktree `.claude/worktrees/winter-order`. `s2-saves` (package A) and `s1-close` are merged.
- Branch `worktree-match-engine` (worktree `.claude/worktrees/match-engine`, the match-engine session's own): groundwork merged on 2026-12-24, slice A merged on 2026-12-25; it goes on with slice B. Leave the worktree to that session.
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

- **S2 package B, chain s149f on e58cdef (2026-12-26, session 149, after session 148):** ctest 207/207, 0 skipped; main and idle SAME as ag8, career defaults and resume SAME as fd9, scripted runs SAME as ia2ag8, four manager careers SAME as mp2, also with a reload after every step; 0 missing competitions, inputs unchanged. Typed careers: 3,248 fingerprints over three careers of five seasons, 0 different; test `career_typed` 298 stops, 0 different. The commits after it change documents only.
- **Branch `worktree-match-engine` with slice A and master 75dd5a3, gate me3 on afd5070 (2026-12-25):** ctest 190/190, 0 skipped; main and idle SAME as ag5, career defaults and resume SAME as fd6, inputs unchanged. Scripted runs not repeated: the branch changes no code that a career uses.
- Whole pass: `same_inputs.py record <gate125> <remediation>/<tag>.before.json`, then `full_pass.sh <tag> <ag> <fd> <ia2ag> <mp>` in `private-reference/remediation` (about 30 minutes alone; copy `db/functions.sqlite` into `gate125` first).
