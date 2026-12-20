# Session handoff (rolling operational snapshot)

Updated 2026-12-20, session 139. Replace superseded text; do not append history (CLAUDE.md "Handoff maintenance"). The previous
long-form handoff (sessions up to 128, all NEXT blocks, gate histories) is `git show 8947b77:docs/session-handoff.md`; older ones are
`git show 8f033a4:docs/session-handoff.md` and `git show f37a691:docs/session-handoff.md`. Hindsight bank `pes2021` holds them for recall.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27i; preserve c27i / c27ioff, c27h / c27hoff and c27g / c27goff; fresh-career references fc1h; IA2 ia2s138). Then resume at section 1 "NEXT (session 140)" and the queue in section 2.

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

- **NEXT (session 140):** in a fresh session, queue item 0 (mandatory cdb lint gate), then item 1 (targeted A2b rerun, row 33 first), then the VM groups and R1 / R2. S1b acceptance stays
  PAUSED until the runtime programme is reviewed. The VM input replayer is ON HOLD (user decision "Session 139 replayer"; rows 13 / 28
  stay manual). The external reference workstream is CLOSED; its catalogue stays as a permanent reference (CLAUDE.md "Cross-platform").
- **Milestone:** S1b, Master League simulation completeness (guide v5 section 18; closure obligations `docs/s1b-obligations.md` A).
- **Session 139 (2026-12-20).** s139 merged (b8ef3ab): `agent_on_unregistered`'s LABEL_32 now reads the TeamContract's exchange
  players (TeamContract_IncludesPlayer, Windows + PS4), tests I3-4 corrected, I3-4b / I3-4c; VM input replayer `src/tools/vm/`
  (R1, R2, R3, R5, R6 pass; R4 open: match-day cutscenes; `private-reference/replay139/notes.md`). dash3 (dashboard schema 3, the
  external catalogue publication, `ref.py win` external_refs, the enrichment results and obligations B8) merged (0cf950f) and published.
  External references: 20 repos surveyed; FL_2026 shares 1.01.00's layout (23,723 of 23,907 module sites byte-identical); FL27 vs
  1.01.00: 894 of 38,983,680 `.trace` bytes differ; vanilla caps confirmed by disassembly (teams 750, coaches 1300, regulations 300,
  players 30001, fixtures 2000, match records 13000); 72 catalogue addresses match our seeds (44 agree, 10 extend, 2 contradict our
  names); follow-ups in obligations B8. Catalogue: `private-reference/extref/` (build_catalogue.py, query.py, catalogue.tsv).
- Earlier sessions: FINDINGS and `git log` (session 138: I3b merged, ia2s138).

## 2. Work queue (the only authoritative queue; in order)

0. **Mandatory cdb lint gate (user decision "Session 139 closure"; before any VM probe):** `src/tools/vm/cdb_lint.py` (refuses a `;`
   inside a `$$` comment, `$$><` inside `.if`, and `kc`) plus `src/tools/vm/push_probe.sh <dir>` that lints every cdb script and only
   then copies the folder to the VM; probe files reach the VM only through it (CLAUDE.md line, focused test, ctest registration).
1. **Targeted A2 rerun (group A2b):** row 33 (incoming PC answer: AnswerOffer / AcceptChance on a PC of a user player, the follow-up after
   a counter or refusal), row 27 optional (0x140F3F570 message ids during a purchase), row 26 (the wake word's 31/8 writer), row 31
   positive evidence, V5-1-V1 write watch once the day-advance object is known. Static first: Coach slot 17 0x140FA6830 unread.
2. **VM groups (mandatory, keep all visible):** check VM save backups first; B2 (26/6/2022 save: rows 32, 20), C (7/3/2023, no debugger:
   rows 23, 11, T7 A3), B3 January pass (row 13), D new careers (rows 28, 29, 30, 5), T7 A8 FL27 five-season run. The user presses Proceed.
3. **Reconciliation R1 / R2:** rows 1 and 6 criterion by criterion; correct `docs/vm-capture-queue.md` statuses; sync obligations,
   acceptance matrix, dashboard.
4. **Obligations B8 (session 139):** the New Year regulation close (0x141363210) vs the winter switch; seed renames 0x141589E90 (writer
   of +0x1798B8C) and 0x141794410 (folded empty function) as a naming batch.
5. **Housekeeping:** PS4 enrichment refresh (`src/tools/enrich/refresh.sh`; clears the dashboard PS4 flag 70 vs 67); delete
   `private-reference/ida-bench/db/s134.i64` when row 27 no longer needs it; cdb script lint `src/tools/vm/cdb_lint.py` (no `;` in `$$`).
6. **Then:** IA2 loan-then-buy scenario (reference needs approval), T7 A4 rerun and promotion assessment (T7 off until approval), the
   consolidated S1b report. Residuals: `docs/s1b-obligations.md` B (M before O). Replayer resume only on user request.

## 3. Blockers and unsupported boundaries

- **VM** 100.88.38.86 up (2026-12-20). Session 139 probes: replay self-test (`probe6\vm\selftest`), R4 tries (`probe6\r4`, saves
  MD5-equal to `save-backup-pre-r4` after each). cdb consoles must start minimized when a tool needs the game in the foreground.
- **I3b:** a refused or countered incoming PlayerContract fails closed (IA2 2020-07-20). I4 / I4b agreed re-offers keep the I3b boundary.
- **Inbox close:** unported; never reintroduce the old broad same-player close. **Wake date:** menu writer unported, Flag4 taken as clear.
- **T7 agents** off by default and unpromoted. Full list of explicit limits: `docs/s1b-obligations.md` C.

- Hindsight: refreshed 2026-12-20 (session 139, 24 parts accepted).

## 4. Outstanding user decisions

- None open. Pending approval ahead: formal S1b acceptance after the consolidated report.
- Decisions in force and their conditions: `docs/user-decisions.md` (newest first).

## 5. Baseline and save format

- Save v31 on master (`kWorldSaveVersion` 31, RegWords::next; v30 and older refused). Version history: FINDINGS and `world_save.h`.
- Baselines: gates.sh default c27i; scouting-off c27ioff (read-only, `c27i_refs.sha256`; 2026-12-20 from s136k2 / s136k2off, hash migration); fresh-career fc1h
  (`fresh.sh <tag> <tree> build-opt fc1h`; `fc1h_refs.sha256`, read-only); IA2 ia2s138 (`private-reference/ia2b/ia2s138_refs.sha256`; default and retry differ after the boundary; ia2s136 / ia2s133 kept).
  c27h / c27hoff / fc1g / c27g / c27goff / c27f / c27foff / fc1c / fc1d / fc1e / fc1f / ia2s131 / ia2s132 kept as previous references
  (provenance: `private-reference/remediation/REFERENCE_PROVENANCE.md`).
- Persistence rules for new World fields: `docs/s1b-obligations.md` D.

## 6. Recent user decisions (full register: `docs/user-decisions.md`)

- Session 139 closure (2026-12-20): approved; session 140 at A2b; cdb lint a mandatory pre-execution gate; replayer not accepted until
  in-game input and state detection are shown; the exchange-player correction stays probable until runtime-verified.
- Session 139 FootballLife enrichment (2026-12-20): bounded scope (region table, caps, query / ref.py, dashboard counts, typed rows with
  separate byte / semantic evidence, FL27 vs 1.01.00 comparison, 15-20 S1b leads); port discrepancies become gated fixes; workstream
  closed when done (done), catalogue permanent. Dashboard publication widened to the external catalogue.
- Session 139 external references (2026-12-20): survey approved, enrichment bounded by milestone; external claims are leads only.
- Session 139 replayer (2026-12-20): on hold; R4 open; rows 13 / 28 manual.
- Session 139 direction (2026-12-20): replayer as reusable infrastructure (done, on hold), exchange-player fix (done), dashboard schema 3 (done).
- Session 138 I3b (2026-12-20): promote ia2s138 (ia2s136 kept), merge `i3b`, post-merge gates; VM row 33 (incoming PC chance) as an obligation.
- Session 138 start (2026-12-20, recorded at the end of session 137): runtime programme approved (not S1b acceptance); I3b with Windows / PS4 corroboration and the IA2
  boundary check; row 27 read + targeted A2 rerun; B2, C now; B3, D, FL27 stay mandatory and visible; backups before long sims; R1 / R2 and
  syncs; capture != verification; PS4 refresh and worktree cleanup; optional / later captures deferrable where justified.
- Session 137 later (2026-12-20): reconcile the runtime programme (done: `docs/runtime-reconciliation-2026-12-20.md`), I3b capture first,
  start staged probes autonomously, static-first = targeting not exhausting; S1b acceptance paused until the programme is reviewed.
- Session 137 (2026-12-20): V5-1 criterion widened (order and timing together, each game-backed); ia2s136 promoted; merge done.
- Session 136 end (2026-12-20): V5-1 approved with conditions (causal isolation 2x2, boundary vs RNG explanation, executable evidence
  for the order, ia2s133 kept, full post-merge gates, V5-1-V1 open, test asserts game behaviour); then V6 and the consolidated S1b report.
- Older decisions: `docs/user-decisions.md`.

## 7. Repository, branch, worktrees

- Session 139: master 0cf950f (merges of s139 b8ef3ab and dash3 0cf950f) plus the end-of-session records; pushed, check ls-remote.
  Worktrees s139 and dash3 removed after the merges (all work merged). gate125 detached at 0cf950f. New worktrees need an
  `eFootball-PES-2021` symlink to the main checkout's install and `db/functions.sqlite` (seed_db.py + classify_relocated.py) before
  the pre-commit hook accepts a commit.
- Worktrees: ia2 on branch `a7-close` (merged; reusable); `gate125` (clean post-merge gate worktree); `eboot-enrichment` (locked, PS4
  reference tooling); `agent-a063898532623c88a` (4 unmerged oracle commits), `agent-a8e57708e582e52ce` on `b4` (WIP), `s94unc`
  (unmerged release change, needs approval): kept for their unique work. IDA copy `private-reference/ida-bench/db/s134.i64` kept (row 27).
- Gate runs are serialized by `private-reference/remediation/.gate_lock`: a second gates.sh stops at once; IA2 (run.sh) is not locked.
- The public site's presentation lives in `adam2893/pes2021-dashboard` (dashboard.js, external.js, validate.mjs; session 139 commits
  046d392, 079a2d5, 9ba91f2); this repo's deploy workflow ships only the data files (summary, data, ps4-eboot, external-reference).
- Procedures: a merge commit does not trigger the post-commit autopush (push by hand, check ls-remote); `gate_record.py` takes the gate
  stdout as `--out` and the verification log as `--log`; IDA scans work on copies under `private-reference/ida-bench/db/`.
- Backups: Gitea private-reference and local extras by the daily launchd job (CLAUDE.local.md).

## 8. Last clean verification (session 139, master post-merge at 0cf950f)

- s139fin / s139finoff (gate125 at 0cf950f) vs c27i / c27ioff: METRICS, LOG, STATE, STEPS, IDLE METRICS / LOG / STATE SAME; ctest 158/158
  passed, 0 failed, 0 skipped (replay_input_parse added in session 139); INPUTS UNCHANGED (248a2736846a3036). Fresh s139finfc SAME vs fc1h,
  resume SAME; IA2 s139fin_mixed / _retry identical to ia2s138. Branch gates s139x / s139xoff / s139xfc / s139d and post-merge s139pm* of
  b8ef3ab SAME. Rows in `docs/verification-log.tsv`.
