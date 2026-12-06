# Session handoff (start a fresh session from this file)

Consolidated 2026-12-01; updated 2026-12-02 (baseline C15; standings port session, last commit adds this line). History lives in `FINDINGS.md` and git; this file holds only current state.
Previous long-form handoff: `git show f37a691:docs/session-handoff.md`.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v4.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c24). Then resume at "Next actions" in the handoff.

Continue on your own through the approved roadmap: B7a (in progress), then B4/T7 residuals, B3 wiring, B1, B2, B5, B6, B10, then S1c, S1d, S2, UI and ME. Keep strict fidelity: behaviour taken from the executable, no fitted rules, persistent state, shared implementations.

Use the optimised verification workflow: build-opt, focused tests while working, and the full gates.sh run at each integration. Give me short progress summaries (stage, what's done, what's next) and keep working. Stop only for blockers, VM interaction, significant regressions or baseline approvals.
```

## 1. Current state

- **Stage:** S1b (daily and seasonal simulation). Then S1c (compatibility shortcuts), S1d (news and narrative), S2 (architecture and quality audit), UI, ME (plan section 38). Batches: `docs/s1b-triage-2026-11-29.md`; inventory `docs/s1b-inventory-2026-11-28.md`.
- **Baseline: C18** (2026-12-03, user approved: B5 C29 super cup opponents, gate diff `private-reference/b5/c29/c29_gate_diff.md`). C17 (2026-12-03, user approved: B5 C7 ICC selection, gate diff `private-reference/b5/c7/c7_gate_diff.md`). C16 (2026-12-03, user approved: B5 standings step 5, gate diff `private-reference/b5/b5st5_gate_diff.md`). C15 (2026-12-02, user approved: B5 C15 reg 106 pick + kept-regen squad limit, gate diff `private-reference/b5/b5c15_gate_diff.md`). C14 (B5 C8 European next lists, `b5c8_gate_diff.md`). C13 (B5 C1 split leagues' second phases, gate diff `private-reference/b5/b5s1_gate_diff.md`). C12 (objectives 41..45, 8..12, two-leg tie outcome), C11 (Cwc), C10 (derby/rival), C9 (manager streaks), C8 (objective cycle on) before it. Anything that moves C13 needs the gate diff, earliest-divergence attribution and user approval.
- **Gates:** `sh private-reference/remediation/gates.sh <tag> [tree] [build-dir] [baseline]`. Defaults: main tree, `build-opt` (-O2 -g, asserts on, ccache), baseline **c24** (`BASE=${4:-c24}`; c23 = scouting-off reference). Builds, runs full ctest (without `audit_five_seasons`), the five-season audit with the step trace, and compares metrics, log, state and steps; prints the first diverging step. Audit about 34 s, full ctest about 235 s.
- **Last verification:** gates b7c = C11 on 5976276's tree (ctest 110/111 + names 1/1 after rebuild, audit 0). gates b7d = C10 on 511ba56. Before it: gates b7s2 = C9 on 4a3466b's tree: build 0, ctest 111/111, audit exit 0; metrics, log and steps equal C8. `check_names` 0 gaps. The idle-user audit (`PES_AUDIT_USER=idle`) exits 4 on C8 and C9 alike (pre-existing roster/owner-field invariants; an S2 item).
- **Tracked known failures:** tests labelled `known_failure` are left out of the main ctest; `gates.sh` runs them apart and prints one line
  each: "still failing (expected, tracked)", "UNEXPECTED PASS" (the discrepancy is resolved: remove the label so the test returns to the main
  suite, close its tracking entry) or "NOT RUN". Current: `split_stage_e2e` (reg 155 tie order). Last gates: rv1 = C13 on every gate,
  ctest 113/113 + 1 known failure.
- **Rules of thumb:** never build in `build-opt` while gates run there (it pollutes the run); run `src/tools/rebuild_names.sh` before gates when FINDINGS or seeds changed (else `names_cover_findings` fails); do not push by hand after a commit: `.git/hooks/post-commit` already pushes HEAD in the background (log `logs/autopush.log`); a manual push races it and fails with "cannot lock ref ... is at <new> but expected <old>" although the commit is on the remote (cause of the old false failures, found 2026-12-01). Verify with `git ls-remote origin <branch>`; push by hand only to retry a failed autopush.

## 2. Active work: B7a (owner objectives), plan `private-reference/b7/plan_b7a.md`, notes `private-reference/b7/notes.md`

State on 2026-12-01 (master 6f63ce1, pushed):
- **Native, verified against captures (probable beyond the cases):** classes DummyJudge, ScDomestic, ScUefa, LgScWin, UefaScWin, ICCStart, ICCWin, Lg1stFixture, Lg1stFixtureWin, LeagueWin, SSCompeChamp; `regulation_complete`, `leader_or_winner`, `team_match_outcome` (single-leg only), `objective_match_today` (block builder, behavioural), `objectives_match_tasks` (EvaluateMatchTasks; caller ML_UserMatch_PostFlow -> 0x14132E2A0). ctest `objectives_probe74` (18), `objectives_probe43` (12: activations, results incl. two failures, 30-day resets, probe 40 season end); 284-dump scan of 55/87 (0 mismatches).
- **Wired and on by default (C8)**: `MlOptions::objective_cycle`; audit `PES_AUDIT_NO_OBJECTIVES=1` for the C7 behaviour, outcomes `PES_AUDIT_OBJLOG=<file>`. State hash components `objectives` and `management`.
- **Streaks (C9, 4a3466b):** `World::streaks` from 0x14132E2A0; Judges Lg4..44Wins (26-34), Lg3/6Lose (21-25, static read only), Request NextLgWin (21-34). 0 mismatches over 120 dump pairs of 8 probes (`private-reference/b7/diag_streaks*`).
- **Not done:** about 95 classes (unsupported, reported); 0x14132E2A0's work after EvaluateMatchTasks; two-leg `team_match_outcome`; type-6 `regulation_complete`; `OwnerObjective_CounterRewrite` (0x140EC2880); news posts and AssignSeason / owner meeting (S1d, B7b).
- **Pending semantic check (2026-12-04, do when next on owner-objective code):** `OwnerObjective_NextMatch_GetRegulationKind` (0x140ED6CE0)
  returns `Competition_Regulation_ParentOrSelf` of the next match's regulation, a regulation id, not a kind (FINDINGS "one name for
  0x141512D00"). Re-read its body, then rename it and `block_kind` in objectives_cycle.cpp if confirmed. Behaviour is already correct.

## 2a. B7a middle tasks (merged as baseline C12, user approval 2026-12-01)

- Ported: Judges/Requests 41..45 (staged, CounterRewrite), event-list 8..12, Requests by id for 38/39; two-leg Competition_Match_TieOutcome
  in `team_match_outcome`; block +0xC = the match record's leg (`objective_match_today`). FINDINGS "B7a middle tasks 41..45".
- Evidence: `private-reference/b7/diag_middle.cpp` 166 dump pairs (probes 38-51): 0 mismatches for 8..12, 41..45 (only id 39's activation,
  Judge unported). Gates b7m2: ctest 111/111, metrics/log/steps = C11, state only `objectives` from S2020.end (41/45 each season).
  Gate diff `private-reference/b7/b7m_gate_diff.md`. Merged; `gates.sh` default baseline c12.

## 2b. B7a id 39 (merged 2026-12-01, baseline unchanged)

- OwnerWatchCpFinal Judge + `pes::competition::XorshiftAlt` (the game's clock-seeded second generator; `MlOptions::alt_random`, host seed
  0x2F3D2 in audit/CLI; user decision: own seeded stream). Gates b7w = C12 on every gate. Triage (objscan_states.py, 337 dumps): no other
  unported objective id is ever active in a capture; the remaining classes (1, 35..37, 40, 46..54, 56..86, 88) are static-only work.

## 2c. B1 post-match state (started 2026-12-01; notes `private-reference/b1/notes.md`)

- Check 1: played entries = slots 0..10 in all 20,996 recorded sides (probes 42-44, 74): U5, U8, F3 empirical; U4, U7 (user subs) to ME.
- Check 2: discipline +0xF0 never changes in captures (CPU sim draws no cards): U18 inert, behaviourally equal; save/load must carry +0xF0.
- Check 3 (2026-12-02): U20 stamina exact wherever the XI is known (probes 38/40/44/45 user club all equal); U21 countdown 6/6 (only 3
  injuries in any capture). Fixed the skipped-user-match XI bug (`xi_of` held the GK only; audit unaffected). FINDINGS "B1 check 3".
- U17 (2026-12-02): no match injuries in simulated careers (MatchSim_UserMatchPost never draws in probe logs). B1 left: U15 interim
  opponent write (invisible in daily dumps), U4/U7 (ME). Probes 75/76 (forced fatigue hits, forced low stamina) done, saves restored; injury type draw ported (FINDINGS "FUN_14150F7D0", "probe 76"). Injury work closed for B1. Match-engine injuries deferred to ME (user 2026-12-02).
  B1 closed for S1b.

## 2d. Save/load and `run_audit()` (done 2026-12-02, baseline unchanged)

- `run_audit()`: every run-scoped audit global and function static is in `AuditRunState` (audit_core.cpp), reset on entry. `audit_entry`
  now calls it twice in one process: metrics and state files equal.
- Host save format `src/game/ml/world_save.{h,cpp}` (v2, corrected 2026-12-02 after review): two explicit kinds. `save_career` (normal
  career save and restart path): persistent state only; the process-lifetime state of the game (both generators, objective_latch, the
  renewal table, the agents' layers) is left out and comes back as at a fresh process (generators: host seeds them). `save_session`:
  everything, for deterministic in-process continuation (tests, replay). Explicit little-endian serialisation at declared widths; fails
  closed. Tests: `world_save_unit`; `season_run` criteria 6 (session) and 7 (career restart).
- Not done (open requirements, section 5): file I/O and host commands, agents' layers on a game load, the host's boot seeding policy,
  format-version migration.

## 2e. B5 (started 2026-12-02; plan `private-reference/b5/plan_c1.md`, decompiles `private-reference/b5/decomp` + `dc.py`)

- C1 done, merged as C13 (a305746): `create_split_stage` (BuildSplit). Verification corrected 2026-12-02: `split_stage` (component,
  game-ordered standings) exact 24/24 and 60/60; `split_stage_e2e` (our standings, exact) is a tracked known failure on probe 46 (reg 155
  tie order), label `known_failure`, run and reported apart by `gates.sh` ("KNOWN FAILURE (tracked)" lines). Remove the label when it passes.
- Reg 155 standings discrepancy: OPEN, investigation deferred (user 2026-12-02) until a suitable targeted VM capture (write watch on reg
  155's live standings rows on a match day) or new static evidence (the table class's update method; FINDINGS "corrections and tracking
  after review" lists what the bounded search found). No fitted exception for the pair. The +0x30C bits 8-11 field stays doubtful.
- Tie-break evidence (FINDINGS "B5 tie-break evidence"): GD/GF fits about 60 tied pairs (switch lists, split lists); the one exception is
  reg 155 in 2022 (unexplained). The +0x30C bits 8-11 flag varies between dumps. No code change; the runtime standings sort is not located.
  Tools: `b5/tie_fit.cpp`, `b5/live_table.cpp` (build: c++ -std=c++20 -Isrc/game -Isrc/engine -Isrc/platform <tool> src/platform/pc/editdata.cpp
  build-opt/libpes_game.a build-opt/libpes_engine.a).
- C8 merged as **baseline C14** (user approved 2026-12-02; 5f9c54a, gate diff `private-reference/b5/b5c8_gate_diff.md`,
  plan `private-reference/b5/plan_c8.md`, FINDINGS "B5 C8"). Regs 3/2/5 stored on reg 83's final day (row +0x234, loaded), July build
  redraws reg 2 from the stored order; probe 48 regs 2/3/5 exact. gates b5c8: ctest 113/113 + known failure, audit 0. gates.sh default
  baseline is c14. Re-triage 2026-12-02: C14, C24, C27 were already done (stale rows, closed); C11 ported (knockout legs from
  IsSingleLegRound, no record change). gates b5c11 = C14 on every gate (ctest 113/113 + known failure, audit 0).
  C13 done (fixed group tables ported, gates = C14). C15 merged as **C15** (reg 106 pick from the exe; kept regens refused when the
  club squad is full, which also cleared the audit's dup_12c / roster-below-18 invariants). Count field +0x30C bits 22..28: consumers
  read list membership only (S1d messages), low priority. Reg 83 no-winner case: unverified.
  After C15 (2026-12-02, 3bc1989..3fd212d): kept-regen signing is `sign_kept_regen` (squad.h) with squad_test case 8 (39, 40, two
  same-day offers, loaned-out count; documents the check-before-execute shortcut); audit metrics = C15. S1d inventory started
  (`docs/s1d-inventory.md`, N1 = the stored-list qualification message). C28 re-triage: the 5191/1195 and 1208/2067 misses are
  split-group standings with carried first-phase points (runtime standings, records purged 1 January), same question as reg 155 ->
  probe 77 plan `docs/vm-probe77-competition-plan.md` (queue row 6; offline prerequisites 3a-3c first).
  User decisions 2026-12-02 (after the probe 77 plan): (1) the same-day kept-regen order difference is accepted provisionally,
  classified **behavioural** (squad.h, ports/b5.tsv), no VM capture for it. (2) Split-league carried points: investigate the whole
  standings lifecycle (creation at BuildSplit, match updates, phase transition, the 1 January record purge, save/load persistence)
  and implement it as competition state in the World (persistent, saved), not as a fix of the two observed picks. (3) Complete probe
  77's offline prerequisites and verify the instrumentation (dry run of the cdb scripts against a dump or the emulator where
  possible) before asking the user for VM time.
  C28 offline part done 2026-12-02 (9ab8bfd, e024e3e; FINDINGS "B5 C28 offline part"): SlotPicks' branch read (IsComplete or
  Flag90750 -> FinalTablePicks, else Helper57470); `league_order` = final table when complete, live list when running (fitted half
  rule removed); AFC test input after the step (build follows RunDay: probe 45 stack + FUN_1412F8E60 order). AtPosition sends an
  incomplete regulation to the runtime result record's positions (FUN_1415905F0): running-league places and the unfinished-cup row
  are run-time values; the cup row stays guess (queue item 14). Gates c28a = C15 on every gate.
  Probe 77 captured; standings comparator reproduced 594/594; lifecycle read (FINDINGS "B5 standings lifecycle"): criteria by
  regulation row +0x2F8 mode (exact on 518 tables), team slots +0x2EC (allocation, split carry halve-up 8/11 copy 12/15, match update,
  reset at season events). **User approved the reconstruction direction 2026-12-02** (canonical World-owned statistics, shared update
  logic, ranking positions vs display order, multi-club h2h / rounding / fallback tests, save format + restart coverage, limitations
  kept explicit, `split_stage_e2e` back to the suite when it passes, gate diff + attribution before the baseline moves).
  User additions 2026-12-02 (in the plan): forward-simulation lifecycle tests separate from the 594-table load+sort test
  (allocation, match updates, split carry, season reset, 1 January purge, save/load); criterion 12 deferred with explicit
  unsupported handling; find the aggregate tables' consumers before deferring them; bounded check of the gate flags / FUN_140AF9A50.
  **Standings port in progress (2026-12-02, commits 7cc8ba1, 01bb779, 61e57b8; status at the end of `private-reference/b5/plan_standings.md`):**
  slots in the World (save v3, state component `competition_slots`), the game's comparator (594/594 from World data), the slot writer
  in run_day, allocation + split carry + reset at the builds; ctests `standings_unit`, `standings_probe77`, `standings_lifecycle_probe77`
  (the last needs PES_DATA and PES_PRIVATE). FINDINGS "B5 standings port" steps 1-3. Consumers still use the old `league_table`.
  **Gates b5st2 (61e57b8, vs C15):** build 0, ctest 116/116 + known failure, audit 0, METRICS/LOG/STEPS SAME; state: new component
  `competition_slots`, and `competitions` (+ `all`) differ at every stage (RegWords::w2f8 added). Baseline not moved.
  **2026-12-03: 4d and step 5 done (2027031, bc89fc6).** Year turn fix (8/9/15 family slots), restart tests, consumers switched to the
  slots + comparator, in-season builders reset/enter slots, `split_stage_e2e` passes (no known failure left). Gates b5st5: ctest
  117/117, audit 0, baseline moves (first step 27: reg 168 tie order seeds reg 160). Gate diff `private-reference/b5/b5st5_gate_diff.md`.
  **Approved as baseline C16 (user 2026-12-03).** Next B5 rows (triage `docs/s1b-triage-2026-11-29.md`, all M/L): C7 (ICC association
  key: read the game's key, SH :797), C5 (restored group draw keeps input order; reg 7 holder from the loaded list), C2 (needs VM),
  C22/C23; standings residuals in `private-reference/b5/plan_standings.md` (status 2026-12-03). Then B6, B10, B3 wiring.
  **2026-12-03: C7 done (a29696f), approved as baseline C17.** ICC_SelectEntrants as read; association_key = game's on probe 77 (8 dumps).
  Gates c7a: ctest 117/117, audit 0, baseline moves at 2025-08-02 (one ICC entrant: kind-0x45 walk stops at the reg 4 winner).
  Gate diff `private-reference/b5/c7/c7_gate_diff.md`.
  **2026-12-03 later:** C5 closed (fcdf7df: holder rule already the game's; draw fallbacks read, reported as unsupported, 0/13 draws).
  C28 closed (picks exact since C16). C29: super cup table ported (3747c59), approved as **C18**; reg 131 refill open (L).
  C2 in progress: 0x141346880/0x141352FC0 read (held clubs -> placeholders, refill from the period-11 standings for country
  indices 0xC and 8); next: count held-club cases in the audit, then port or defer to the VM queue. B5 closure review: `docs/b5-closure-2026-12-03.md` (B5 closed for S1b; C2 deferred to VM queue 15).
  **B6 done 2026-12-03** (5fe27ce + F6/F7 commit): F2 settlement before the 1 Sep expiry, shared `wage_headroom` with
  `World::finance.pending` (save v4); F4 evidenced exact; F5 tier list + key-5 rows; F6 +0x230 filter (window documented); F7 closed.
  Gates b6a: ctest 117/117, audit 0, METRICS/LOG/STEPS = C18; state differs only in `finance` (+`all`): the pending table joined
  the hash (no behaviour change). Pending user decision: accept the hash-only change as C18's state file. **Next: B10, then B3 wiring.**
  **B10 start point (fresh session, 2026-12-03):** D2b = the user-team development pass FUN_141328ED0 (FINDINGS "D2b ... read",
  2026-11-29). Its state is the user training table (82 entries at EditData +0x1676324 + 0x493EC; FINDINGS "The training draws"
  under the constructor section: allocation order user squad, loanees out, state-3 records; per entry 28 Below(10000) ability values,
  +0xF8 training kind, +0xFC seven bytes, +0x10C, +0x110 lock counter). Order of work: (1) read the entry layout, size and writers
  (allocation, eviction past 82, TrainingCapPairs 0x14153F950, TrainingApply 0x14153FA50, TrainingAmount 0x141534290 via disassembly);
  (2) add the table to the World (loader, save v5, state hash, constructor obligation noted in FINDINGS 3598); (3) port NextPhase's
  team-flag gates (FUN_14153D290); (4) port the pass; acceptance: probe 40/44 user-club dev records exact (FINDINGS 4050 names the
  one known moving record), CPU state and draws unchanged (the pass draws nothing). D7 (July path keys 10-13, probe 42) after D2b.
  **B10 progress (2026-12-03, efc3edb, 4971e01; notes `private-reference/b10/notes.md`, FINDINGS "B10 start" and "B10 steps 1-2"):**
  steps (1) and (2) done except the state hash (deferred until D2b is wired; baseline C18 unchanged). `World::training` loaded, saved
  (v5), test `user_training`. TrainingAmount read exactly (disassembly); entry fill readable after the classifier change (user decision:
  pure CRT import thunks allowed; allowlist 1545 -> 1584). Kind assignment for new entries is NOT readable (relocated helper
  0x144AE1BB0 rejected, mut:write_rsp0): loaded kinds stay, new entries reported unsupported. Counters +0x10C/+0x110 = user-match
  appearances (0x14132ADD0, played bit; subs and ratings are ME). **Next:** (3) port TrainingAmount / TrainingApply / TrainingCapPairs
  with their exe tables (0x142982B50 rows, PlayerDev_AbilityEntries, CategoryFactors, 0x1429859D0, float 0x142598578; still to read:
  FUN_1414C0180, FUN_1414C0300, 0x141537290, FUN_1414DB900); (4) NextPhase team gates FUN_14153D290; (5) the D2b pass + appearance
  counters for the XI; acceptance probe 40/44 user-club dev records.
  **B10 step 3 done (2026-12-03):** `ml/user_training.{h,cpp}` (TrainingAmount/Apply/CapPairs) + `raise_category_capped` /
  `set_category_score` (dev_phase); field 0x3B loaded. CapPairs/Apply run daily (key +0x16ECBCC invalid), not under gate A
  (FINDINGS correction). diag_pairs: 3,728 one-day user-club player-days, 0 mismatches with the day's abilities (D2b runs after the
  day's ability writer). Gates b10s3: ctest 119/119, audit 0, METRICS/LOG/STEPS = C18; state hash differs in `dev` (0x3B) and
  `finance` (B6): both hash-only. **User approved 2026-12-03: C18's state file refreshed** from b10s3 (old file kept as
  `private-reference/remediation/state5_c18_pre_hashcov_2026-12-03.tsv`, note `c18_state_refresh_2026-12-03.md`); metrics, log, steps unchanged. Next: step 4/5 scope in `private-reference/b10/notes.md`
  (gates 1, 2, 18, 19, 21 need unmodelled state; 0 user-club phase changes in captures).

## 3. Next actions, in order

1. **Done 2026-12-01:** the guide 18.5 audit and roadmap reassessment, `docs/engineering-audit-2026-12-01.md`. Critical: no host save format; `run_audit()` process state. Open user questions there: raw addresses in comments (finding 4), AS3 scoping before S2 (3.1).
2. B7a residuals: every capture-evidenced id is ported (8..14, 15..34, 39, 41..45, 55, 87; C12). The rest has no capture activity (triage 2b): static-only, lower priority than item 3 (guide 18.5). Manager history entries (+0x2B8) and +0x1824474 counters of 0x14132E2A0 are not modelled.
3. Then the re-ordered roadmap (audit 3.1): B1 (closed, 2c), save/load + `run_audit()` (done, 2d), B5 high rows (C1 done = C13; next: the standings tie-break comparator, then C8, C14, C24, C27; see 2e), B6 user side, B10, B3 wiring (approval), T7 behavioural acceptance then promotion (approval), B2.

## 3a. User decisions 2026-12-01 (after C9)

- Raw addresses: allowed as provenance in comments, docs, RE tools and probe scripts; production code must not depend on them (CLAUDE.md amended).
- AS3 runtime scoping starts before S2, bounded and sequential (task switching, never displacing the critical path): required AVM2 instruction coverage, native bindings, event handling, object lifecycle, AFP integration. No wholesale runtime implementation. Output: one scoping note under `private-reference/ui/`.
- Critical engineering requirements stay: native save format; `run_audit()` process-wide state.
- The idle-user audit failures (exit 4: roster below 11/18, owner field, dup 12c) must be resolved before playable Master League acceptance; pre-existing is not acceptable.
- Before prioritising the unmodelled manager history (+0x2B8) and +0x1824474 counters: find their consumers (fidelity triage, guide 18.5).
- Objective conditions: keep "static read" separate from "empirically verified" (FINDINGS and code comments say which).
- Push wrapper: fix its false "failed to push" when convenient.
- ME: feasibility not established until the per-frame match update is located; keep the spike open.

## 4. Other open work (not active)

- **T7 (CPU agents, `MlOptions::agent_transfers`, default off):** T7a-c done, T7d partial. Probe 73: seeded per pass our layer pass gives the game's volume; the late-July gap is state drift in our run. Promotion of the option needs a gate diff and user approval (user 2026-11-30: no promotion yet). Plan and status: `private-reference/t7/plan_t7d.md`. Unread: countdown writer (Retirement_PostPlayerLeaves), refused-offer path in YouthPath, process 23 map (fails closed), user-club deals on 1 July.
- **B3 (scout):** `scout::scout_step` exact on probe 66f (f6713e3), not wired. Wiring needs the scout block and Agent plan at the audit start (probe 73 has the scout block) and moves C7 (approval). Notes `private-reference/b3/`.
- **B4 worktrees (older):** `s1b-wip-b4` 057308c (unbuilt `winter_switch.cpp` edit, worktree `.claude/worktrees/agent-a8e57708e582e52ce`), `s1b-wip-d4`. The free-pool drift hypothesis (IccEligible for free records) is unconfirmed; much of B4 was superseded by T7. Review before resuming; merge `origin/<branch>`, never stale local refs.
- **D6 residuals:** the regens' contract month writer (`winter_switch.cpp:247`, `season_switch.cpp:428/472`) unread; `Calendar_NextContractWindowEnd` 0x14156F080 callers (`python -I src/tools/pe_dis.py 14156f080 --callers`).
- **Tooling:** `spec_transfersteps` (probe 65) spins at 0x1414BB790; root cause unknown (plan: bisect pesemu/state/oracle_prod history; fail closed).
- **UI track (after S2):** reports `private-reference/ui/day3..day5`; next is the `_page`/`uirScroll` scroll layout, per-tile icon/text binding, and scoping the AS3 runtime (interpreter at 0x1429BEA60) before more screens.

## 5. Verification obligations and acceptance

- **Gate E management lifecycle** (guide section 18, user decision 2026-12-01): club change, national-team job accept/resign, simultaneous club and country management, each verified end to end against a capture. Only the club job is modelled; no capture has a national job or a club change.
- Inventory S1b-O1..O5 open; VM queue `docs/vm-capture-queue.md`; C21 key 12 stays probable (VM queue item 11).
- Dashboard (`docs/build_data.py`) not regenerated since C4.
- Results that rest on `spec_transfersteps` stay unconfirmed until it runs again.

- **Before playable Master League acceptance (user 2026-12-02):** physical save-file integration (file I/O, host save/load commands),
  restart semantics (agents' layers on a game load, the host's boot seeding of both generators), save-format evolution (migration between
  versions; v2 refuses older versions). Tracked known failure: `split_stage_e2e` (standings tie order, reg 155).
- **Career-load lifecycle verification (user 2026-12-02, open):** loading a career inside a running process and loading it after an
  application restart are different cases in the game (the process-lifetime state survives the first, not the second). `save_career` /
  `load_world` model the restart case only (fresh-process values); what the game does to the latch, renewal table, generators and agents'
  layers on an in-process load is not read or captured. Both cases need verification against the game before playable ML acceptance.

- **Career lifecycle, news and narrative (user 2026-12-03):** milestones and acceptance criteria in `docs/ml-career-lifecycle-plan.md`:
  S1d N0-N5 (message store, posters, lifecycle, text, owner meetings) and a new stage S1e L0-L5 (club offers and change, national
  offers, dual jobs, resignation, save/load) before S2. Playable ML needs all of them. **Approved 2026-12-03** with rules: UI-independent
  operations shared by menus and headless checks; management transitions as one shared lifecycle operation; captures in VM queue
  rows 16-18 (debugger-forced, offline prep first). B10 gates 1, 2, 18, 19, 21 provisionally unsupported but tracked with their
  dependencies and long-term effects (absence in captures is not evidence of irrelevance).
- **B10 steps 4-5 done (2026-12-03):** `ml/user_dev_pass` wired in `run_day` (step 3b, on the day being finished, before DailySample);
  `World::training_hold_key` (save v6); state component `training`. Captures: pairs/phase/bucket exact over 3,728 user-club
  player-days, 6 known progress differences (OPEN-1 tie order, OPEN-2 another +2 writer). Unsupported gates 1, 2, 18-21 tracked in
  `private-reference/b10/notes.md` with dependencies and consequences. Gates b10s5: ctest 120/120, audit 0, METRICS/LOG/STEPS = C18;
  state: new component `training` only -> C18 state file refreshed (overnight self-approval, note
  `private-reference/remediation/c18_state_refresh_2026-12-03.md`, old file kept). The +2 progress writer is ML_UserClub_WeeklyStep's
  training growth (FUN_141535AE0): registered as **B10b** (S1b triage; user-club weekly training growth unmodelled; L). Tie order
  OPEN-1 deferred. **Unsupported D2b gates must be assessed before playable ML acceptance.**
- **D7 closed for S1b (fcd9a9a):** player +0xF0 (registration/discipline list) changes on the July switch and on moves (B1 note
  corrected); tracked for playable ML. **B3 wiring blocked (2026-12-04):** no scout block at the audit start, and the caller's three
  helpers (~1,100 decompiled lines) unread; scope and next steps in `private-reference/b3/notes.md` ("wiring scope").
- **B2 done for S1b (0482a59, 2026-12-04):** U14 closed (condition boost gate = ParentOrSelf(reg) row +0x230 == 0; gates b2a = C18 on
  every gate), U9 -> B10b, U10 -> B3, U6 deferred to ME (engine slot order). Next candidates: B10b (user training system: weekly
  growth FUN_141535AE0 + DailyPointsRoll; decompiles in `private-reference/b10/dec4`, `dec/`), then T7 acceptance/promotion.
- **Overnight 2026-12-03/04 summary (user authorised self-approval; review in the morning):**
  - Commits: 1a5e220 (B10 step 3), 76c9fdf (D2b pass), 5e80c20 (+2 writer = weekly training growth, B10b registered), fcd9a9a (D7),
    f344242 (B3 scope), 0482a59 (B2 U14 boost gate), 6d1c720 (B2 closed), c60ff15 (B10b blocked on ME ratings), 01a0936 (S1d N0 scan).
  - Self-approved baseline changes: C18 state file refreshed twice, hash coverage only (`dev` field 0x3B + `finance` pending table;
    then the new `training` component); metrics/log/steps byte-identical. Notes in
    `private-reference/remediation/c18_state_refresh_2026-12-03.md`; old files kept. No behavioural baseline moved.
  - Not promoted: T7 (January volume gap open). Blocked: B3 wiring (scout-block capture + 3 unread helpers), B10b (ME ratings and a
    non-EditData last-match object), U6 (ME).
  - S1d N0 started: 83 poster sites, 52 ids; the message store is in the dumps (EditData +0x1819548), so N1/N2 can start offline.
  - S1d N1 done (d8bbdff): World::messages (save v7, component `messages`; third hash-only C18 state refresh, self-approved).
    N2 started: message 0x1B (competition finished) read; lifecycle skeleton: second poster FUN_1414DC330 (31 sites, add to N0),
    the event-0x19 purge of ids {0x2E, 3, 0x1C, 0x2D, 0x1B, 0x1E, 0x1F, 0x39} in ML_DayDriver, record clear FUN_140AC6EA0 (15 sites).
    Next: port 0x1B post + purge, check on one-day pairs (`private-reference/s1d/notes.md`).
## 6. Persistent state and save/load

- Host save format: `src/game/ml/world_save.h` (2d). `src/game/ml/world_state.h` serialises the World for state hashes only (size guards there: update them with a comment whenever a World/Player/Team field is added; world_save.cpp has the same guards and needs the field saved and kWorldSaveVersion raised).
- Not in the state hash (deliberately, until their integration step): `objective_latch`, `scene_active`, `club_job` (B7a step 6); `Player::stored_wage/value`, `Team::search`, `World::agents` (T7d); `manager_club`, `season_month`, `club_team_lineup`.
- Not yet in the World: the scout block (3 records + 32-entry table at +0x5AC), the Agent club plans, the user player table (EditData +0x1676324), the national-team job (+0x1798AB4).
- `run_audit()` may run more than once per process (2d). Research hook `ml::g_remove_observer` (squad.h) is still a process global (S2).

## 7. S2 items (do not interrupt current work)

From `docs/engineering-audit-2026-11-18.md` 10.2-10.4 and reviews: audit exit codes on aborted runs; ctest labels and correct 77 skips; generator use inside blocks; club-membership single storage; a RelWithDebInfo build dir; one read-only player view and match-result type before ME; `MlTables` split; `run_audit()` process state; agent conventions from the fork era; every World component one owner and one writer path; CMake consolidation, portability, headless builds.

## 8. VM and probes

- Probe VM = the **Unraid** Windows VM via `src/tools/vm.sh` (ssh), never Parallels. Probes run as scheduled tasks `pesprobeNN`; the session stages and starts them, the user only drives the game UI. Restore the user's saves after each probe (probe-state saves go to `C:\games\PES2021\probe6\save-backup-post-probeNN`).
- Probes 73 and 74 are done and the saves restored. No probe is staged.
- Unraid `/mnt/cache/pes2021-verify` exists, empty; no offload set up.

## 9. Repo and worktrees

- master f37a691 = origin/master. Untracked third-party mod folders in the main tree are never committed.
- Agent worktrees under `.claude/worktrees/` are clean and pushed (`private-reference/usage/worktree_state.sh`); `rebuild_names.sh` step 4 (Ghidra) fails there, so run steps 1-3 plus `check_names.py` in a worktree and the full script after merging.
- Pending user approvals: none (C18 state refresh approved 2026-12-03). Next due at T7d option promotion, B3 wiring. Next due at T7d option promotion, B3 wiring.

Follow the efficiency rules in `CLAUDE.md`: one primary session, no forks, local scripts for bulk data, summaries only.

## 2026-12-04 review follow-ups (user review of the overnight run accepted with conditions)

- State refreshes: independently verified (masked re-run = pre-refresh C18 byte for byte; notes in the refresh file). CLAUDE.md
  was already committed in e201126.
- B10b: in VM queue row 19 / session 81 leg B. The last-match input is understood (probe 74); the consumer can read a shared
  per-match result record instead of the match engine. Next offline: the rest of FUN_141535AE0 and WeeklyStep's gate.
- OPEN-1 tie order: deferred (user accepted).
- B3: helpers read (`private-reference/b3/helpers_read_2026-12-04.md`); capture = session 81 leg A; next: write gen81a.
- T7: pending. January gap localised to club-less youth signings after 15 January (FINDINGS 2026-12-04); next: which youth
  process gate stops in our run (`private-reference/t7/plan_t7d.md`).
- S1d: continue N2 (0x1B post + event-0x19 purge, `private-reference/s1d/notes.md`).

## NEXT SESSION START (written 2026-12-06, session 93, end): C25 promoted; continue S1b

Baseline **C25** (user decision 2026-12-06): B10b's training kind (`ml::training_default_kind`, PS4-assisted, FINDINGS "session 93" x2,
private-reference/b10b/evidence_s93.md). gates.sh default c25; c25off = scouting-off reference; c24 and c23 historical (their idle audits
differ from current code by design). T7 not promoted, host scout_day off.
Next: S1b at the session-90 list (T7, B10b residuals: +0x158/+0x15C, U9 DailyPointsRoll's other helper branches; B3 residuals,
B7 residuals, VM captures).
- U9 scoping (session 93): `ML_UserClub_DailyPointsRoll` 0x1412DF260 (3,934 bytes, 811 decompile lines, IDA copy in
  private-reference/b10b/ida/win/) calls the helper as (&entry +0xF8 kind, &style = 0): the kind->style inverse branch (PS4 idx_by_kind
  table, the exact inverse of the corroborated map; kind 30 -> false), then compares the style with entry +0x158 (+0x15C cleared when
  equal and 0). So U9 first needs +0x158 / +0x15C in World::TrainingEntry (load, save, hash: a baseline change). Size L; Below(100)
  draws, so a capture check (probe 81 leg B logs) before wiring.

## NEXT SESSION START (written 2026-12-06, session 93): B10b kind ported on branch s93-b10b-kind; awaiting baseline approval

The session-92 first action is done (FINDINGS "session 93"). The PS4 twins of SetKindWeights (0x1B4EC50), DefaultKind (0x1B525F0) and
its helper (0x1B52720) were read in `ps4.i64`; rows in db/seeds/ps4/functions.tsv. Rule: kind = map(style_keys[field 0x3B]); key 0 or a
style above 0x15 gives 0; identity except 14 -> 15, 15 -> 17, 17 -> 18, 18 -> 14. Windows captures corroborate it: 4,233 of 4,233 entries in
64 probe dumps (private-reference/b10/diag_kind_all.txt, tool b10/tools/diag_kind.cpp).
- Port: `ml::training_default_kind`; training_init / creation_training take TrainingTables. Tests pass: user_training_rules 7,
  regen_test E1 (20/20 kinds), construct_world_test C1/C2 (66/66, 63/63).
- Gates s93kind vs C24: ctest 131/131, standard audit SAME, **idle audit differs** (earliest: S2021.build training hash, the youth
  picks' kinds; then ratings drift). Branch `s93-b10b-kind` holds the change; master is unchanged at C24.
- **Waiting on the user:** approve the idle-audit change as baseline C25 (then merge the branch, record C25 in gates.sh and FINDINGS),
  or reject it. Do not merge before that.
Then: S1b at the session-90 list (T7, B10b residuals: +0x158/+0x15C not modelled, B3 residuals, B7 residuals, VM captures).

## NEXT SESSION START (written 2026-12-06, session 92): tooling approved and promoted; resume S1b now

Track B tooling closed (user approval 2026-12-06; `docs/ida-ghidra-assessment.md` sections 19-21,
`docs/ps4-assessment.md` section 10, CLAUDE.md "Decompilers"). No game code, baseline (C24 / C23), T7 state or
roadmap changed; gates on this tree re-run against C24 and C23 (results in the session-92 commit message).
- Tool policy: IDA is the default for reading a function (`ida_query.py --platform win|ps4` or MCP `ida-pro`, both
  on copies in `private-reference/ida-bench/db/`: `native.i64`, `ps4.i64`; refresh a copy from the canonical file
  when it is stale). Ghidra for automation and second readings.
- Canonical: IDA `pc/ida/PES2021.i64` (native), Ghidra `pc/ghidra-project` (v2), PS4 `ps4/ida-native/eboot.i64`.
  Historical: `pc/ida-gemini-2026-12-05/`, `pc/ghidra-project-v1-original/`.
- MCP `ida-pro` goes through `src/tools/ida_mcp_guard.py` (only `.i64` copies in `ida-bench/db/`, no autoanalysis,
  no save/patch, isolated `IDAUSR`). The tools appear in a new session.
- Versions: Windows exe 1.01.00 (pinned; captures use it). 1.07.02 update exe present, unused. PS4 eboot: version
  unresolved (user: v1.08 or v1.03; game-version string reads 1.00.00).
- PS4 findings: `db/seeds/ps4/functions.tsv` (three confidences; validated by `check_names.py`; not in the db).

**First action: bounded PS4 investigation for the B10b gap.** Windows: `ML_UserClub_DailyPointsRoll`
(0x1412DF260) -> `MLUser_Training_DefaultKind` (stub 0x141531250, body 0x144AE14D0, ineligible) and
`MLUser_Training_DefaultKindHelper` (stub 0x141534470, body 0x144AE1BB0, ineligible `mut:write_rsp0`); FINDINGS
"Kind assignment is not readable" (around line 5063). Steps: (1) find the PS4 twins of the readable neighbours
first (`MLUser_Training_SetKindWeights` 0x141534978, `MLUser_Training_KindGate` 0x1415346D0,
`MLUser_Player_InitTraining` 0x1415305F0) by constants, call shape and strings in `ps4.i64`; (2) follow their
calls to the PS4 DefaultKind/Helper; (3) read them; record rows in `db/seeds/ps4/functions.tsv` with separate
identity / equivalence / behaviour confidence (behaviour stays `none`/`guess` until a Windows capture or reading
corroborates). Bound: half a day; stop and report if the twin of SetKindWeights cannot be found with evidence.
Nothing PS4-derived goes into `src/game/` without Windows corroboration.
Then: S1b at the session-90 list below (T7, B10b, B3 residuals, B7 residuals, VM captures).

## NEXT SESSION START (written 2026-12-06, session 91): Track B tooling done; back to S1b (T7, B10b)

IDA/Ghidra tooling (user decisions 2026-12-06, `docs/ida-ghidra-assessment.md` sections 11-18). No game code,
baseline (C24 / C23) or T7 state changed.
- IDA 9.5 is the approved secondary backend: `src/tools/ida_query.py` (ghidra_query JSON shape + switches,
  fail closed on `.impdata` 0x143D14000..), `ida_bench.py`, `ida_rtti_scan.py` (17,655 vftables / 9,167 classes,
  candidates only). Always on a copy of `private-reference/pc/ida/PES2021.i64` under `private-reference/ida-bench/db/`
  (excluded from backup). MCP server `ida-pro` registered (local scope); its tools appear in a new session.
- Corrected Ghidra project `private-reference/pc/ghidra-project-v2` (switch analysis, Function ID, strings on
  .rdata/.data; db names applied). Not canonical yet: **awaiting user approval** to swap it in (section 13).
  Tools default to the original; pass the v2 path to use it. v1 body-based callees/xrefs miss jump-table code in
  2,196 functions (71 cited, `private-reference/ida-bench/cited_boundary_changes.tsv`); no evidence conflict found.
- When Ghidra drops blocks ("Removing unreachable block"), run Parameter ID on the callee
  (`ghidra_bench.py --enable "Decompiler Parameter ID"`) or ask IDA.
- Review item: 0x1427ED4C0 `ComAgentComponent_DayHookB_vtable` (probable) is RTTI `SyncData<ComAgentComponentDataImpl>`.
Next: resume S1b at the session-90 list below (T7, B10b, B3 residuals, B7 residuals, VM captures).

## NEXT SESSION START (written 2026-12-05, session 90): B3 Step mode byte 1 ported, not wired

Step mode byte 1 is in `scout::scout_step` (FINDINGS "session 90"; b3/notes.md "session 90"). Mode 0 is still byte-exact on probe 66f.
M1 passes; it was run on probe 66f inputs, not leg A. Seeds: 0x140F1CB00, 0x14158AD70, 0x140F19E60.
Next, in order:
1. Record mode 1: done (FINDINGS "session 90", R1).
2. M2: done. Probes 91 and 92 were byte-exact on the no-result path (FINDINGS "Probes 91 and 92"). The tracked table is at block
   +0x5AC. Probe 93 (preference fields cleared) changed nothing: CB00 was never called. Probe 94 (tracked refs cleared at Step entry)
   captured a positive result: 839, grade 6. The port is byte-exact (M2c, commit 255e15f; FINDINGS "Probes 93 and 94"). Still
   uncaptured: grades 7/8, a preference rejection, a kept tier-1 player, the R shuffle with n > 1. Both probes left cdb and a
   windowless PES2021 running after quit; kill them before the restore.
3. CallerB wiring: done (647d7a0 + C24 commit). scout::scout_day behind MlOptions::scout_day (host default off). Baseline **C24**
   (user decision 2026-12-06): the idle audit scouts with probe 92's block as a fixture; C23 kept as the scouting-off reference
   (gates.sh c23 sets PES_AUDIT_SCOUT=off). FINDINGS "baseline C24". Open: season start writer at a switch, gate date branch,
   +0x17B5788 high bits, career-load scout initialisation, user-club negotiations/offers. Do not promote T7 prematurely.
Focused tests need absolute env paths:
`PES_DATA="/Users/Adam/Documents/pes2021/eFootball-PES-2021/eFootball PES 2021/Data" PES_PRIVATE=/Users/Adam/Documents/pes2021/private-reference`.

## NEXT SESSION START (written 2026-12-05, session 89, last): B3 Step mode byte 1, read done; port next (fresh session)

The read and acceptance M1/M2 are in private-reference/b3/notes.md ("Step mode byte 1"). Mode 1 differs from mode 0 in four ways:
- tier-1 candidates are kept;
- the FUN_140F1CB00 preference filter (user team +0x64C / +0x678 / +0x66C) and grades 6/7/8;
- the results are shuffled, and only the first is written and set as the record's player;
- there is no news post.
Before porting, load the missing inputs into the World: team +0x678 handle slots, +0x66C on the Team, the competition kind of a
team's league regulation (Competition_Team_GetLeagueRegulation mode 0), and DAT_14351AE28. Then port behind ScoutStepInput::mode,
with M1 as a unit test. M2 needs a forced-mode-1 probe (probe 90 style, user sitting). Wiring and the World::scout save/hash stay
a baseline change that needs approval.

## NEXT SESSION START (written 2026-12-05, session 89, after probe 90): BA30 confirmed on manipulated inputs; stop for review

Probe 90 is done (FINDINGS "Probe 90"). The saves are restored and MD5-verified; zombie PES2021 processes remain on the VM, as before.
The game's BA30 equals scout::scout_upkeep byte for byte on 9 manipulated cases over 3 days, with no generator use. The negotiation
branch is not captured (deferred to A7). scout_upkeep_test U3 replays the capture. BA30 is still unwired.
Next, after the user's review: Step mode 1, then the CallerB wiring with its gate (scene_active, +0x1789488 from EditData), then
World::scout save and hash. The wiring is a baseline change that needs user approval.

## NEXT SESSION START (written 2026-12-05, session 89, end): B3 BA30 at its verification boundary; stop for review

Master: A6 (5c29f75), then the session-89 B3 merge (see git log). FINDINGS "session 89" (two entries).
- A6 closed. Searcher::build_index runs at the career-load boundary, ml::career_loaded. The host must call it when a loaded World becomes
  the active career, before any menu action. run_day calls it as the fallback (no menu gap there). agents_snapshot_test checks 4-8.
  Gates s89a6 and s89lh: SAME as C23. Agents-on audit5_ag_s89a6 is identical to s88ix.
- Still open in T7, tracked: the club lists (Layer_BuildClubList) after a load. The ctor does not build them, so our first-window-day
  build is a shortcut, not verified game behaviour. Also open: A3 late July, A7 user branches, A8. T7 is not promoted.
- B3 BA30 = ScoutComponent_Upkeep. Read in full, callees included (b3/notes.md "session 89"). Ported as scout::scout_upkeep, not
  wired. The negotiation input is empty in the host (A7 shortcut). scout_upkeep_test: U1 (leg A, the no-change path) and U2
  (constructed wipe cases).
- Verification boundary (stop): no capture has BA30 change anything. Confirming the wiping paths needs a VM probe: a scout record
  holding a player who then changes club, or one with 8 or more slots. That needs the user at the VM. Then: Step mode 1, the
  CallerB wiring with its gate (scene_active, +0x1789488 loaded from EditData), World::scout save and hash (baseline change, user
  approval).

## Session 88 end handoff (kept): T7 A6 plan

Master bf66466 (probe 89 result; docs only, baseline C23 unchanged). private-reference b631496 (local). Probe 89 done, live saves
restored and MD5-verified. A zombie PES2021 process (no window, one thread) remains on the VM, as after earlier probes.

**Task: T7 A6, build the agents' search state at load** (FINDINGS "Probe 89"; assessment A6). The game constructs
ComAgentComponent at every career load; its ctor (0x140F267D0) calls PlayerSearch_BuildLayers (0x140F9BC70) twice, each followed by
PlayerSearch_Index_Rebuild (0x140F98FD0), using the ratings at load time; afterwards the index is rebuilt only on 1 July (probe 89)
and 1 January (probe 51 evidence). Ours builds layers and index lazily at the first agent pass (Search::start_pass, run_agents_day).

Plan agreed with the user (amends GPT's brief):
1. First read the ctor and BuildLayers for generator use (decompile, grep; notes in private-reference/b3 or t7). If either build
   draws from a generator, port both builds in the ctor's order (exact draw order is kept). If neither draws, one build is enough;
   state the evidence in FINDINGS ("why twice" then answered by reading: the two calls' arguments).
2. Acceptance (write before coding, in the test header): with agent_transfers on, the layers and index are built at the first step
   after a load or a new run (the faithful equivalent of the ctor: same load-day ratings, before that day's processing), never lazily
   at the first pass. A run started from a game dump counts as a load. A session snapshot already carries the built index and is not
   rebuilt (index.built). Agents off: nothing is built, the "agents" hash component stays absent, gates SAME as C23.
3. Tests: extend agents_snapshot_test / layer_pass_test rather than duplicate. New: (a) index built right after load, before any
   pass; (b) a player's rating changed between the load day and the first pass is filed under his load-day rating (fails today);
   (c) two loads give fresh, independent indexes (one small check); (d) rebuild on 1 July and 1 January only, not adjacent days;
   (e) snapshot restore keeps stale entries and marks (existing check); (f) agents off unchanged.
4. Gates: full ctest, five-season audit, idle audit (agents off: SAME as C23). Agents on: no byte equality required; find the first
   divergence against the pre-change agents-on run and show it follows from the build timing.
5. Update FINDINGS, docs/t7-promotion-assessment-2026-12-05.md (A6 row, verdict) and this handoff; commit, merge, push (verify
   ls-remote; run rebuild_names.sh after branch switch/merge). Reassess T7 readiness; do not promote. Stop for user review before B3.

Then B3 (section "session 88" below and private-reference/b3/notes.md): BA30 first, its acceptance written in b3/notes.md.

## NEXT SESSION START (written 2026-12-05, session 88, later)

T7 January done (FINDINGS "session 88" second entry): the game's youth signings come from its stale player-search index (rebuilt only
on 1 January / 1 July, before the resets); ported as World::agents.index (session snapshot v10). January from edit51_1: free 75 vs game
72, loan 202 vs 205, perm 219 vs 244 (perm gap open). Gates s88ix SAME as C23; agents-on audit exit 0 (summer moves +13-18 %).
Open: permanent deals 219 vs 244 in January; the audit's winter free-signing metric (19-35) vs the --ml-days sum (75): check its window.
Next: item 3 (B3) below; T7 promotion stays a user decision.
T7 promotion checks (later, FINDINGS "T7 promotion checks"): "agents" hash component + agents_snapshot_test (gates s88h SAME, ctest
129/129); assessment docs/t7-promotion-assessment-2026-12-05.md (not ready; A1-A8 proposed for user approval). Probe 89 (index build on
load) done (FINDINGS "Probe 89"; saves restored, MD5-verified): the game builds layers + index at every career load (ctor, twice) and
rebuilds only on 1 July; ours builds at the first agent pass. Open T7 item: build at load (A6).

## NEXT SESSION START (written 2026-12-05, session 88)

Exit 4 done (FINDINGS "session 88"): the flush re-checks each deal (Pass::flush); agents-on audit exits 0; baseline C23 unchanged
(gates s88fr SAME). Open: VM breakpoint on ComAgent_AnswerOffer 0x140F2E780 during a window flush to confirm the re-check path.
Next: items 2 (T7 January) and 3 (B3) below.

## NEXT SESSION START (written 2026-12-05, session 87)

State: master 5176745 = merge of s87-process23 (user approved 2026-12-05): process 23 port + World stored
bytes + ml::record_value. Gates s87p23 = C22 (agents off); ctest 128/128 after 71c5f41. Agents-on audit changes a lot (FINDINGS
"session 87" second entry), accepted. **Baseline C23** (d85a179: state component player_stored_bytes;
user approved 2026-12-05); gates.sh default c23. check_names 0 gaps.
Next, in order:
1. Exit 4 (agents on): read TransferManager_ExecuteDeal_Mode0 (0x140F15770, private-reference/t7/decomp7/0x140f15770.json) and
   ComAgent_PostDealMessage / ExecuteDealList for a squad-room guard (40) or a queued-deal count in the offer check; then fix
   execute_deals / the check as the game does (FINDINGS "session 87", exit-4 cause). Acceptance first: 0 dup12c on the agents-on audit.
2. T7 January: free signings 35 vs game 72 (permanent 211 vs 244 after the value fix); continue plan_t7d.md (process 10/12 youth gate).
3. B3: BA30 (FUN_140F1BA30, 396 lines, b3/dec2), Step mode 1, wiring CallerB with the gate (scene_active and +0x1789488, which the
   World must load: b3/notes.md "session 87"), B8A0 (read), World::scout save + hash = baseline change. Plan cache: explicit residual.
User guidance for these items (2026-12-05, after session 87):
- Exit 4: establish the game's capacity check and deal-execution semantics first (TransferManager_ExecuteDeal_Mode0, the deal message
  path, a queued-deal count in the offer check). Do not suppress the invariant or repair orphans afterwards. The game may avoid the
  overflow upstream rather than reject at execution: read first, then set what the regression test asserts. Regression test: several
  accepted offers into a nearly full squad; a refused or avoided deal leaves the player at his original club with his state intact.
  Acceptance: the agents-on audit exits 0 with no new invariant failure; a failure that appears once the cap is fixed is reported with
  its cause (agents-on is still a research mode), not hidden.
- T7 January: use the game's selection and execution logic; compare the same age band (15-19) on both sides (session 87 compared our
  under-18 count with the game's 15-19); no probabilities fitted to aggregate counts; remaining discrepancies documented.
- B3: daily integration, persistence and verification; load +0x1789488 from EditData (no hardcoded value); the plan cache stays a
  documented residual unless evidence shows player-facing consequences.
Done in session 87 (later): CMake timeout loop last (129/129 bounded); sc23_value repaired; C23 (state component player_stored_bytes).

## NEXT SESSION START (written 2026-12-04, session 86)

State: master 36fada4 (hook pushes). Baseline C22 unchanged (no code change this session). check_names 0 gaps (1458 cited).
private-reference: probe85 outputs + j2_85 tool + owner164 series committed locally (Gitea at the 03:30 backup).

Session 86 (FINDINGS "2026-12-04 (session 86)" x2):
- Probe 85 done (user signed Juan Bernat). J1-J3 pass: the join is delivered synchronously on the deal day (30 June, day 180) from
  TransferManager_RunDueDeals inside MLMode_DailyComponentsStep; training_init replay equals the game's entry and generator
  (private-reference/probe85/j2_85.cpp). Game kind 17 observed (unsupported, not fitted). Save restored, MD5-verified.
- owner_field_not_current_club: counts non-loaned players only; +0x164 = club_at_reset, stale by design. Ours tracks the game's dumps
  within 18 at five of eight later points; one +154 excess from the 2021-22 winter window, gone by autumn 2022 (not volume; not
  attributed). Static writers not read. No change.

Integration requirement (user, 2026-12-04, from probe 85): the future user-transfer path must call training_init where the deal is
executed (TransferManager_RunDueDeals inside the daily components step, same day, same generator position), not at the join record's
nominal date.

Later in session 86 (FINDINGS "session 86" entries for B3, mode 2, toolchain):
- B3 leg A: A2 (CallerB schedule) confirmed; A3 failed until probe 86 (leg A's save again with the Step instrumentation) showed the
  cause: in kind 9 the user club's plan is built from a Team_AutoSelectLineup mode-2 lineup (ComAgent_ClubPlan_CollectStarters).
  Mode 2 ported (match_day.cpp), build_club_plan uses it for the user club; tests/game/user_plan_test (L1-L3) passes. Merged 5c9a32a;
  gates s86m2 = C22 (audit and idle audit SAME), no baseline change. Residual: the game's plan cache (rebuilt on squad change only).
- Toolchain: Ghidra 12.2 + JDK 25 + pyghidra 3.2.0 (user decision). af29bf7. Ghidra project upgraded; names 0 gaps.
- B3 remaining: A1 (D080 port: rating array +0xE8 from the mode-2 XI; lineup now available), BA30/B8A0/gate ports, then wiring
  (World::scout, save, hash, CallerB) = baseline change. Probe 86 also holds the tracked-table refs (C8 lines).

- B3 A1 done (2026-12-05): scout::scout_update_ratings (FUN_140F1D080 = ScoutComponent_UpdateRatings) = leg A's E8 arrays 15/15
  on three days (user_plan_test L4). Not wired. The B3 audit start from leg A (A1-A3) is complete.
- Process 23 lead (t7/plan_t7d.md "session 86"): SC score = Finance_Player_Value at map-fill time (14 of 30 day-181 scores equal
  the value from the day-179 dump; misses ~ the 1 July switch). probable. Tool t7/sc23_value.cpp.

### Next actions, in order
1. Process 23: read the writer of the score map (object +0x78 sub-map read by FUN_140F59F40) and when it fills; score the day-181 SC
   lines against a day-181 world (our switch from edit81b_4_out with leg B's generator); then port process 23 (acceptance first).
2. B3 rest (not blocking): BA30 needs a capture where slots go stale (leg A: no change); B8A0, gate 0x141571900, then wiring CallerB
   (World::scout, save, hash) = baseline change, approval.
3. (old 2) Process 23 port (PlayerSearch_SaleObject_Score 0x140F56320) against the SC oracle.
3. T7 reassessment under the approved roadmap.
4. Optional: replay probe 85's 20 day-181 youth INITs (second live sample of E1).
5. Training kind (+0xF8): mandatory before playable ML; only via DefaultKind's body if classify_relocated.py lists it.

## Session 85 handoff (kept)

State: master (merge of s85-reg97-supercup, pushed by the hook). **Baseline C22** (user-approved 2026-12-04) = gates s85r97: build 0,
ctest 126/126, CPU audit exit 0 (was 4), first divergence from C21 step 189 (2022-02-01, reg 97 super cup), idle audit = C21.
gates.sh defaults to c22; C21 files kept. check_names 0 gaps (1457 cited).
private-reference: commits for b10 session 85 and probe85 (local; Gitea at the 03:30 backup).

Session 85 (FINDINGS "2026-12-04 (session 85)" x3, b10/notes.md "session 85"):
- Finance_UserClubSetup runs only on the manager's job change (SdComponent_HandleMessage 0x140EFAA10, message 0x10C0018 from
  EventContractListener_ManagerJoins/Moves). It clears the training table and re-inits every squad player. Not in creation up to S0
  (probe 65b C2/C3). Nothing to port until a job-change path exists.
- Training kind +0xF8: one gameplay reader (PlayerDev_TrainingAmount) plus five UI readers. Kind 0 is a real kind (25 rows). Forcing
  kind 0 on probe 81: 26 ability points on 19 players after 30 days, 123 on 49 of 76 players after 180 (kind0_impact.cpp).
- CPU audit exit 4 = reg 97 self-paired super cup (record 9914, 1 Feb 2022). The oracle run of PickPair
  (spec_supercup_pickpair.py) showed the game takes the cup runner-up; the C29 table rebuild had misread that row. Fixed -> C22.
  owner_field_not_current_club grows 1750 -> 4330 (not attributed; guess loans).
- B10 marked "implemented, behavioural, with residuals" (docs/ml-career-lifecycle-plan.md section 5).
- **Probe 85 RUNNING** (task pesprobe85, started 2026-12-04; private-reference/probe85/README85.md, acceptance J1-J3 written).
  The user loads slot 2 (Liverpool 26/6/2022), signs one player, proceeds until he joins + 2 days. Then: st85.ps1. Only after PES
  and cdb close: copy run85.log, tt85_*.bin, edit85_d*.bin into probe85/out (one file per scp). Then restore85.ps1. Then check J1-J3.

### Review decisions (user, 2026-12-04, after session 85)
- C22 stays the accepted baseline. Origin verified at 47669fa (ls-remote = local master).
- Training kind (+0xF8) drift is player-facing: a **mandatory acceptance item before playable Master League**, but it does not block
  other roadmap work. The only route is the body of `MLUser_Training_DefaultKind` (0x144AE14D0), fail-closed unless
  `classify_relocated.py` lists it as ordinary. If it is refused, the kind stays unsupported and is reported as blocked. No kinds
  are derived from captures (fitting).
- owner_field_not_current_club: establish the field's semantics first (contractual owner vs current registration during loans).
  A mismatch is not by itself a defect (the game's own start dump has 1,750). Do not modify the field to lower the count.
- `Finance_UserClubSetup`: tracked under the future club-change (job-change) implementation, not B10.
- Do not reopen completed batches without evidence of a material defect.

### Next actions, in order
1. Probe 85 (the user completes it when available): collect, restore, verify J1-J3 (training_init on tt85_<n>_in with the logged
   generator), then finish the mid-season training lifecycle; record the delivery timing.
2. owner_field_not_current_club: read the writers of +0x164 (loan start, loan return, transfers), state its semantics, and compare
   our counts with the game's dumps at the same dates. Report; no change to the field for the diagnostic's sake.
3. B3 audit start from leg A (edit81a_1; replay CallerB days 75-77, compare D080 and the Step).
4. Process 23 port (PlayerSearch_SaleObject_Score 0x140F56320) against the SC oracle.
5. T7 reassessment under the approved roadmap.
(Done this session: all ten C29 super cup rows checked by the oracle, equal to the port.)

## Session 84 handoff (kept)

State: master 7823f97 (pushed, verified with ls-remote; merge of s84-creation-training, branch not deleted). Baseline C21 unchanged
(gates s84ct: metrics, log, state, steps SAME; CPU audit exit 4 as C21). private-reference 3c75390 (local; Gitea at the 03:30 backup).
gates.sh now also runs the idle-user audit (reference audit5i_c21, 61 s, deterministic). check_names 0 gaps.

Session 84 (FINDINGS "2026-12-04 (session 84)", b10/notes.md "session 84"):
- The audit's 0 youth picks = audit configuration (PES_AUDIT_USER=cpu clears Team::user). Idle audit: 20 picks per switch, exit 0.
- creation_training (career_growth.cpp) stores the creation entries through training_init; the loan returns' leave/join handlers
  remove / init entries (construct_world.cpp). Probe 65b C1 (66/66 entries) and C2 (63/63) exact; generators unchanged.

### Next actions, in order (reviewed with the user 2026-12-04)
1. Finance_UserClubSetup 0x140EF9580 (virtual): read where it runs relative to S0 first; port its InitTraining calls only if the read
   settles it, else leave it open and say so.
2. DefaultKind: consumer analysis only (who reads +0xF8; training_amount uses the entry's kind when called with 0x1E). Measure the
   impact offline on probe 81/48 days: how far a new entry left at kind 0 grows differently. Kind stays unsupported; no fitting from
   observed kinds (style-key correlation is not evidence).
3. Mid-season joiners: stage a small VM capture and start it (user is usually at the VM; do not block other work while waiting). One
   signing day: breakpoint log of MLUser_OnPlayerJoins 0x140EF3DC0 and MLUser_Player_InitTraining 0x1415305F0 timing within the day,
   the generator at each draw, training table before/after. Note: in the host nobody signs for the user club mid-season (idle audit
   joiners are loan returns that already hold entries), so this serves the future UI/agent signing path.
4. CPU audit exit 4 (pre-existing, also C21): mandatory acceptance work, tracked. List the failing invariants and counts, attribute
   each, file it. Does not block B10.
5. Mark B10 "implemented, behavioural, with residuals" (not exact/verified). Residuals: entry kind, mid-season joiners, match term
   (no match engine), unported DailyStep helpers / kind-10 / param 3-4 sets, growth after creation verified only against captures held.
6. Session 81's next actions 2-4 as written there: B3 audit start from leg A (edit81a_1; replay CallerB days 75-77, compare D080 and
   the Step), process 23 port, S1d. Not a wider "scouting integration".
Branches b10c-training-life and s84-creation-training are merged; leave them if deletion is blocked.

## Session 83 handoff (kept)

State: master 018f993 (pushed, verified with ls-remote; merge 9adbe71 of b10c-training-life). **Baseline C21** (user-approved
2026-12-04) = gates tlife3; C20 files kept (`*_c20.*`); gates.sh defaults to c21. check_names 0 gaps (1444 cited).
private-reference 327c7fb (local; Gitea at the 03:30 backup). Worktree clean except the user's untracked mod folders and Ghidra
project churn. Branch b10c-training-life is merged but not deleted (local and origin; the auto-mode check refused the delete: the
user may delete it). No approval needed until the next behavioural baseline change, a genuine blocker or a VM capture.

Session 83 (B10c, FINDINGS "2026-12-04 (session 83)", b10/notes.md "session 83"): training_init / training_remove /
training_evict_slot (ml/user_training), wired into the switch (retirees removed before the youth picks, picks get entries), loan
returns and player_leaves / contract_expires from the manager's club; Player_GetField 0x3C..0x3F loaded (dump and Player.bin bits
489/531/526/510). E1 exact on probe 48 (regen_test). Gates tlife3: ctest 126/126, metrics and steps = C20, state differs (dev,
training), remediation/tlife_gate_diff.md.

### Next actions, in order
1. The audit's five switches make 0 youth picks ("[switch] ... youth picks 0" in audit5_c21.log; pre-existing: C20 has the same
   draws). run_season_switch from probe38/edit38_1, probe40/edit40_19 and probe48/edit48_5 gives 20 picks each, also with
   pre(agents) + post (tool private-reference/b10/tools/switch_training.cpp; build line in its header pattern: c++ -std=c++20 -O2
   -Isrc/engine -Isrc/game -Isrc/platform <cpp> src/platform/pc/editdata.cpp src/platform/pc/exe_tables.cpp
   build-opt/libpes_game.a build-opt/libpes_engine.a -lz). So the difference arises in the audit's run up to the switch: check
   youth_path (season_switch.cpp ~245) in the audit world: `ut` (tm.user team), the youth list size (keep fills 40?), d / c lists.
   Acceptance first; a fix changes draws (baseline change -> approval). Establish which it is: audit configuration, missing
   lifecycle integration, wrong eligibility, or a simulation defect. Do NOT alter the youth-selection rules or force picks to
   reproduce captured counts; find the actual cause with the existing evidence and targeted diagnostics.
2. Finish the remaining training-lifecycle work:
   - Mid-season arrivals: MLUser_OnPlayerJoins 0x140EF3E38 -> InitTraining (draws). The message delivery timing is unknown; if no
     static read settles where in the day the draws fall, it needs a VM capture (user at the VM). Say so; do not guess the timing.
   - Finance_UserClubSetup's InitTraining calls.
   - DefaultKind stays unsupported unless classify_relocated.py positively lists its body (0x144AE14D0 and the helper 0x144AE1BB0);
     consumer analysis only (who reads +0xF8 and with what effect); no reconstruction from captured kinds (that is fitting).
   - Growth and persistence of new entries are already implemented (B10b daily growth reads acc; save v8 holds it): what is missing
     is verification against a capture (a youth pick's or signing's entry over following days), not implementation.
3. Continuous multi-season coverage that actually exercises entry creation and removal (the audit currently creates none; see 1).
   Keep the exact regression tests (regen_test E1 etc.) and the baseline approval procedure.
4. Then continue the approved roadmap: session 81's next actions 2-4 (B3 audit start from leg A, process 23 port, S1d), without
   expanding into unrelated development internals.
Leave the merged branch b10c-training-life alone if deletion is blocked by permissions.

## Session 82 handoff (kept)

State: master 95cb1dc (pushed, verified with ls-remote); private-reference 64da359 (committed locally; Gitea at the 03:30 backup).
Worktree clean except the user's untracked mod folders and Ghidra project churn. Branches b10b-growth / b10b-wire merged and deleted.
**Baseline C20** (user-approved 2026-12-04): gates c20 = build 0, ctest 125/125, audit files identical to b10b2 (determinism).
Divergence from C19 is caused only by the B10b growth's state writes (no draws): first rng difference step 56 (2021-07-07); details
private-reference/remediation/b10b_gate_diff.md. gates.sh defaults to c20; C19 files kept (`*_c19.*`). check_names 0 gaps.

User decisions in force: 2026-12-04 review (shared match-result record = Match::result; T7 no fitting; S1d lifecycle split; leg C
dropped); C20 approved. No approval needed until the next behavioural baseline change, a genuine blocker or a VM capture.

Known residuals (logged as `unsupported: user growth: ...` in the audit log):
- 230 user-match days with no result record: the host's match paths do not fill Match::result (needs the match engine); match term off.
- 1-20 manager-club members without a training entry per day: entry creation (MLUser_Player_InitTraining) not ported.
- Not ported: kind-10 path, param-3/param-4 table sets, DailyStep helpers FUN_1415315C0 / FUN_1412E0540 / FUN_1412E1590 /
  FUN_1412DC210 (no effect in probe 81); Player_IsInUserClub's kind-10 key and FUN_140B388C0 (guess: ML only).

Tooling notes: decompile with `<pesrecomp>/.venv/bin/python src/tools/ghidra_batch.py <pesrecomp> <out> <va>...` (pesrecomp =
/Users/Adam/Documents/deepseek-harness/default-workspace/pesrecomp; output is .json, extract `decompiled`); disassembly
`src/tools/pe_dis.py <va hex> [n] [--stop-ret]`. B10b tests need `PES_DATA=".../eFootball PES 2021/Data" PES_PRIVATE=$PWD/private-reference`.
After any branch checkout, run src/tools/rebuild_names.sh before committing (the pre-commit check rejects a db older than the seeds).

### Done in session 82
- B10b read in full (b10/notes.md "session 82"), ported as ml/user_growth.{h,cpp}: FUN_141535AE0 (+ its fifth argument 0x1E),
  FUN_1415358D0, FUN_1412DB3A0, FUN_14153C6B0, FUN_141538430, FUN_141538720, Player_IsInUserClub, the league rounds.
  World::TrainingEntry::acc, Match::result (the per-match result record of the 2026-12-04 decision; loaded, not hashed), save v8.
- Acceptance (written first): probe 81 pairs 1-4 exact (2,128 of 2,128 accumulators and abilities each, members = GROW_IN refs,
  progress equal), tests user_growth_probe and user_growth_unit. Seeds b10b.tsv (+ data, ports); WeeklyStep renamed ML_UserClub_DailyStep.

### Next actions, in order
1. **Entry creation** (MLUser_Player_InitTraining 0x1415305F0): scope read in private-reference/b10/notes.md "session 82, end".
   The youth intake (season_switch.cpp:292) already draws its Below(10000) values and discards them; storing them in a new entry
   changes no draw. Before porting, read FUN_141535470, FUN_141534940 (kind defaults) and FUN_14152FE10 (the second table at
   +0x72B24). Write acceptance first (probe 48 youth entries). It is a baseline change (training component).
2. Session 81's next actions 2-4 below (B3 audit start from leg A, process 23 port, S1d).

### Session 81 handoff (kept for its details; its next actions 1 and 5 are done)

State: master 24448dd (parent, pushed by the hook); private-reference fc62868 (local; Gitea at the 03:30 backup). Worktree clean except the
user's untracked mod folders and the Ghidra project churn. Branch s1d-n3-stop-purge is merged (225e752) and can be deleted.
**Baseline C19** (user-approved 2026-12-04; = gates s1dn3: build 0, ctest 123/123, audit 0, metrics/log/steps equal to C18, state
differs only in `messages` (+ `all`) on 19 rows, cause: the S1d stop purge). C18 files kept (`private-reference/remediation/*_c18.*`);
gates.sh defaults to c19. `check_names` 0 gaps (1434 cited).

User decisions in force: 2026-12-04 review (B10b shared match-result record; T7 no fitting, keep process 12's 65 floor; S1d
lifecycle split into automatic expiry / calendar purges / UI acknowledgement; leg C dropped, do not rebuild a career unless proven
necessary); C19 approved; no further approval needed until another behavioural baseline change, a genuine blocker, or a capture that
needs the user. VM rules: zombie PES2021 processes (no window, one thread) are harmless and ignored by the probe scripts; close a live
game only after its outputs are copied; stage81/restore81.ps1 are the template for MD5-verified backup and restore (do not name a
PowerShell function `H`: it is the Get-History alias).

#### Done in session 81 (details in the notes named)
- **Session 81 captured** (private-reference/probe81/out, README81.md; saves restored and MD5-verified).
  - Leg A (B3, b3/notes.md): 16-18 March 2021, three gated CallerB calls. The +0xE8 rating array is runtime state, zero after
    load and rebuilt by D080 from the auto-selected XI (no offers in March). Step ran on 18 March per the 14-day rule.
  - Leg B (B10b, b10/notes.md): ML_UserClub_WeeklyStep runs DAILY (days = 1; the name is wrong). FUN_141535AE0 growth accumulates in
    the training table entries +0x32..+0x69 (28 int16 per entry, not modelled yet). An ability byte moves +-1 when a counter crosses
    a bound (92 of 2,099 calls). AddProgress(+2) 10 times. Last-match id = today's prepared user match (ML_UserMatch_Prepare
    0x1415251E0 -> 0x141550090 -> setter 0x1414509B0; block constructor 0x1414C1450), else 0xFFFF.
  - Process 23: 3,855 (player key, entry kind, score) triples from PlayerSearch_SaleObject_Score (t7/plan_t7d.md).
- **S1d N3 stop purge ported** (ml/messages.{h,cpp}; tests messages_unit, messages_stop_purge_probe: 70 one-day pairs, 0 failures).
  FUN_140AC6EA0's 15 callers classified (s1d/notes.md); none is UI.
- **T7** (t7/plan_t7d.md, bounded stop): the game's January free signings are 70 of 72 club-less 15-19 youths, layer-3 clubs, mostly
  0xD 51-64. Ours signs youths only via process 12 (floor 65) and exhausts them by 13 January. In July the game's youth signers are
  processes 12/9/10/8 via kind 3 (probe 73 R lines). 8-9 are gated off in January in the game too. Remaining lead: our process 10's
  kind-1 try always fills its quota on layer-3 clubs, so it rarely reaches kind 3. Deciding needs a January capture (no save:
  user time) or a new offline hypothesis. T7 not promoted.
- pes_host research output: per-step `layers:` line; club-less 15-19 rating bands and `PES_ML_SIGNED_FROM` in the PES_ML_DIFF block.

#### Session 81 next actions
1. **B10b port.** Read FUN_1415358D0 (the apply of the growth sum: scale, bounds, carry into the 28 accumulators and the ability
   bytes) and the accumulator layout; add the 28 values to World::training (loader, save, state hash -> baseline change needs
   approval); port FUN_141535AE0 + the daily step. Acceptance first: the 4 pairs edit81b_<n>_in/out (days 176-179) exact for
   accumulators and abilities, and the 30-day GROW_IN/GROW_OUT log. The match term needs the shared match-result record (user
   decision); on non-match days it is zero.
2. **B3 audit start** from leg A (edit81a_1 + comp/recs81a_1, array rule above): replay CallerB days 75-77 and compare D080 (from the
   logged lineup table) and the Step.
3. **Process 23 port** (PlayerSearch_SaleObject_Score 0x140F56320, FUN_140C78C90's object list) against the SC oracle.
4. **S1d**: the event-0x19 keep purge (needs ML_DayDriver's r13d and cStack_7c7) and 0x1B's own free stay OUTSTANDING; do not infer
   them from the stop purge. Then N2 posters with acceptance written first.
5. Rename ML_UserClub_WeeklyStep (daily) in the seeds when B10b is ported.
