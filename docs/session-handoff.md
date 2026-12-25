# Session handoff (rolling operational snapshot)

Updated 2026-12-25, session 147. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, ag4, with fd5 and ia2ag4, or the names section 5 gives; every earlier reference is kept as history). S1b, T7 and S1c are closed. Then resume at section 1 "NEXT (session 148)" and the queue in section 2.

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

- **NEXT (session 148):** milestone **S1d** (news, messages, story scenes), plan `docs/s1d-plan.md` approved 2026-12-24. **Integration 1 is merged** (2026-12-24, user approval): packages A (catalogue), B and C (the career stores 44 of the 47 planned messages, with the original's removals), and S1D-5 (the first July of an August-start career is one day step, exact).
  Packages D (awards, match statistics, skill training, better terms, bonus clauses, play-off ties, players of the year), E and F (104 of 205 story scenes, owner meetings, followers, title race) and G (mail and scene texts of the installed game; no effect on a career) are written on branch `s1d-catalogue` (save v36) and stay out of master until the user approves integration 2; the full chain on them is green (s147r). The star players' wage (S1b-D2, S1c-D2) is complete with the players of the year. Closure checklist and estimate: plan section 9. Evidence: FINDINGS "S1d package A" to "S1d package G"; tables `docs/s1d-messages.tsv`, `docs/s1d-scenes.tsv`; obligations S1D-1 to S1D-10.
- **S1c closed (2026-12-24; accepted, merged, full chain on master green):** rare transfer commands of the user, transfer deadline day by the hour, objectives and prize money, club ranking, national finals, complete first season. State per criterion and the four accepted limits: `docs/s1c-plan.md` section 7.
  Evidence: FINDINGS "Session 146" entries, with the first difference per commit and its proved cause; what stays unverified against the running game: queue row 34 of `docs/vm-capture-queue.md`.
- **T7 closed (2026-12-23; approved, merged, full chain after the merge green):** the computer clubs' original transfer search is the default of a career (`ml::career_options`). Accepted limits and what stays unverified: `docs/t7-checklist.md` sections 2 and 6.
  Ten random courses lie as close to the captured games as our own courses lie to each other (15 % against 12 % of the varying measures outside; the old default model 83 %). FINDINGS "T7 items W3, W1, J2 and A3" and "T7 items W2, W4 to W7".
- **Milestone:** S1c and T7 closed; S1d is active. **S1b is formally accepted and closed** (2026-12-23, `docs/s1b-closure-report.md` section 9); reopen it only for a concrete finding that blocks acceptance. Open items by milestone: first section of `docs/s1b-obligations.md`.
- **Checks done at the acceptance:** private backup repaired and pushed; emulator evidence compared with the running game's data, no S1b evidence affected (FINDINGS "S1b acceptance: emulator evidence check").
- **Session 145 (merged):** S1b close and T7; evidence in FINDINGS "Session 145" entries. `pes_host --ml-days` starts only from a memory dump, which has no scout state; new careers are created by library code and the audits (HOST-1, S2).

- **Match-engine groundwork merged (2026-12-24, gate me2):** the ball between two contacts and the exact Windows mathematics are ported and tested, but the host does not use them. The rest are tools: the original engine runs offline frame by frame, and a lab copy
  of the game on the VM plays repeatable matches without a person. State and next steps: `docs/me/handoff.md`; plan for M1 to M9 (proposal): `docs/me/roadmap.md`. That work goes on in its own worktree `match-engine`.

## 2. Work queue (the only authoritative queue; in order)

1. **S1d:** plan `docs/s1d-plan.md`, checklist in section 9. The full chain s147r on 09bfa94 is green. In order: (a) the user's answer on integration 2 (new references ag5, fd6, ia2ag5 from s147r with `promote_s1c.sh`; merge up to 09bfa94 or later record commits; default of plan section 5); (b) after the approval merge, chain on master, `docs/public-progress.json`, PS4 export (212 identities in the seeds, 210 in the export); (c) closing question. No full chain between individual changes.
2. **VM queue row 34** when the machine is free: an exchange deal both ways, a renewal of eight or more rounds, the purchase of a short-loaned player.
3. **Housekeeping:** delete `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; old edit113_* / edit114_* / edit115_* dumps on the VM (copies verified), after agreement with the match-engine session.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86: **in use by the match-engine session** since 2026-12-23 (restart, larger disk, second Windows account, copy of the game). Do not use it until that session writes that it is back (unattended lab matches; the file `C:\games\me_lab\lab_run.stop` ends them after the running match, then tell that session); nothing in the queue needs the VM at once.
  **The VM crashed on 24 December at 13:24 AEDT** (blue screen 0x1A, first parameter 0x3F: a page read back from the swap file was wrong) and restarted by itself. Disk scan clean, no disk error on the server, cause not proved (`docs/me/vm-lab.md`).
  The saves from before probe 115 were restored and compared (7 of 7 files equal). About 11 GB free. Unguarded reads in a breakpoint script freeze the game: every handler sets EditData itself and wraps reads in .catch.
  A paused cdb can be driven remotely by WriteConsoleInput (`private-reference/probe112/rescue6/send112d.ps1` via an interactive task). Fetch logs with `vm.sh 'type <path>' > file`, binaries with certutil -encode + type + `base64 -D` (scp works again since probe 114). Run VM watch scripts with `powershell -ExecutionPolicy Bypass -File` (probe 108's watcher
  failed without it). Probe files go only through `push_probe.sh`. cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** the incoming PlayerContract is agreed with no draw (session 141); only an Offer_Check refusal fails closed. AnswerFromChance kind 2
  (the user's renewal) is ported for the menu renewal (session 143) and its re-offer (session 144). Since session 146 a sale agreed after a counter-offer runs at the accept.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **Transfer search:** on by default. `PES_ML_AGENTS=0` and `PES_AUDIT_AGENTS=0` give the old behaviour model (no transfer frequency setting); the audits run it unless told otherwise, because the older references need it. Full list of explicit limits: `docs/s1b-obligations.md` C.
- **Exchange players:** three deals stay refused with a report (accepted; `docs/s1c-plan.md` section 7, items 1 to 3). **Formats of community databases** without dates or draw in the original program are reported and not built (FL27-1, extension layer in S2).
- Hindsight: refreshed 2026-12-24 (session 147).

## 4. Outstanding user decisions

- **S1d, now:** integration 2 (D, E, F, G and the players of the year): references from chain s147r, merge into master. With it: the default for automatic runs that closes a scene on the same day with the first answer (`docs/s1d-plan.md` section 5).
- **Match engine:** the groundwork is merged (2026-12-24). Open with the user: when M1 starts, and moving about 200 name proposals and the findings of `docs/me/` into `db/seeds` and FINDINGS.md (`docs/me/roadmap.md`, "Decisions that will need the user").
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v36 on `s1d-catalogue` (packages D, E and F, players of the year); master has v35 (season mark of messages 0x5D / 0x61) until integration 2. **Older versions are refused, not converted**; no user save exists yet. Version history: FINDINGS and `world_save.h`.
- **Current baselines (search on, the career default; approved 2026-12-24, chain s147p, read-only):** ag4 (gates.sh default: main and idle audit), fd5 (career defaults), ia2ag4 (mixed, mixed_retry, loan_buy). Chain: `run_s1c.sh <tag> ag4 fd5 ia2ag4` in `gate125`.
- Before S1d, search on (chain s147b, read-only): ag3, fd4, ia2ag3.
- Before packages C to E, search on (chain s146b, read-only): ag2, fd3, ia2ag2.
- History, search off (2026-12-23, from s145f*): c27k (`PES_AUDIT_AGENTS=0`); scouting-off c27koff (`c27k_refs.sha256`); fresh career fc1j (`fresh.sh <tag> <tree> build-opt fc1j`); career defaults fd1
  (search off: `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd1`); IA2 ia2s145f with mixed, mixed_retry and loan_buy (`private-reference/ia2b/ia2s145f_refs.sha256`). All read-only.
  Previous c27j / c27joff / fc1i / ia2s145 and c27i / c27ioff / fc1h / ia2s141 kept.
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Before package B, search on (approved 2026-12-23, from chain s145t, read-only): fd2 (career defaults: `PES_AUDIT_DEFAULTS=1 sh fresh.sh <tag> <tree> build-opt fd2`), ag1 (main and idle audit with `PES_AUDIT_AGENTS=1`), ia2ag1 (mixed, mixed_retry, loan_buy).
  The search-off references above stay as they are; fd1 is reproduced with `PES_AUDIT_AGENTS=0 PES_AUDIT_DEFAULTS=1`.
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 147 (2026-12-24): **S1d integration 1 approved**: references ag4, fd5 and ia2ag4, merge up to 2efec74, chain on master after it. Package D stays out until its own requirements hold; its open comparisons and the star-player wage term are to be examined; related work in batches, no unnecessary full chains.
- Session 147 (2026-12-24): **S1d plan approved**, with its rules in `docs/s1d-plan.md` section 6.
- Session 147 (2026-12-24): **S1c accepted**: references ag3, fd4 and ia2ag3, merge of `s1c-user`, the four kept items, closure after the green chain on master.
- Session 146 (2026-12-23, night): **standing approvals for that night**: packages C to E, both combined integrations and a formal close if every criterion holds; no VM, no scope growth, nothing destructive, no S1d gameplay merge. The first integration was done under it; the period has ended.
- Session 145 (2026-12-23): **S1c plan approved** with its working rules (plan section 6): search-on references only, emulator agreement closes rules no capture shows, no workarounds for Football Life 2027, no parallel agents, one question per combined run.
- Session 145 (2026-12-23): S1b accepted; T7 approved in full with three accepted limits; VM shared with the match engine; offline evidence before manual probes.
- Older decisions: `docs/user-decisions.md`.

## 7. Repository, branch, worktrees

- After session 147: branch `s1d-catalogue` in worktree `.claude/worktrees/winter-order` is merged into master up to 2efec74 (2026-12-24) and goes on with packages D (a2cb52f, 6822e1c, 08a2cc2), E and F (d7f5a4f) and G; that part is not merged; chain s147r on 09bfa94 is green. Master is merged back into it. `gate125` is the gate worktree (detached, clean, copy `db/functions.sqlite` into it first).
  Commit 235da79 carries an unasked line "Claude-Session: ..." in its message; it is pushed and stays.
- After session 147: branch `worktree-match-engine` (worktree `.claude/worktrees/match-engine`, the match-engine session's own) is merged into master on 2026-12-24 and goes on for the next steps of that work. Leave the worktree to that session.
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

## 8. Last clean verification (session 147 and the match-engine session)

- **`s1d-catalogue` at 09bfa94 with D, E, F, the players of the year and G, chain s147r (2026-12-25, session 147):** ctest 184/184, 0 skipped (with `audit_five_seasons` run apart: passed); resume equal, 0 missing competitions, inputs unchanged; every career differs from ag4, fd5 and ia2ag4 as planned, first difference per commit proved. Emulator comparisons without a difference: players of the year 176 steps, star players 4,432, objectives 11,580 on each of two states. Mails: 55 captured ones equal.
- **Master 71b234f8 after S1d integration 1, chain s147q (2026-12-24):** ctest 176/176, 0 skipped; main and idle SAME as ag4, career defaults and resume SAME as fd5, scripted runs SAME as ia2ag4, 0 missing competitions, inputs unchanged. The references come from `s1d-catalogue` at 0a1ed5d, chain s147p (differences from ag3, fd4 and ia2ag3: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- **Match-engine groundwork merged with master ad0ecbb after session 147, gate me2 on dcbf28f:** ctest 175/175, 0 skipped; main and idle audits SAME as ag3, inputs unchanged. Career defaults and scripted runs were not repeated: the branch changes no code that a career uses. The run on master after the merge (me2p on 4707fb3) gave the same result.
- Chain script: `private-reference/remediation/run_s1c.sh <tag> <ag> <fd> <ia2ag>` (about 20 minutes; copy `db/functions.sqlite` into `gate125` first).
