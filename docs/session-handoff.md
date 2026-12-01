# Session handoff (start a fresh session from this file)

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v4.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default). Then resume at the "Next" item in the handoff.

Continue on your own through the approved roadmap: B4, B3, B7, B1, B2, B5, B6, B10, then S1c, S1d, S2, UI and ME. Keep strict fidelity: behaviour taken from the executable, no fitted rules, persistent state, shared implementations.

Use the optimised verification workflow: build-opt, focused tests while working, and the full gates.sh run at each integration. Give me short progress summaries (stage, what's done, what's next) and keep working. Stop only for blockers, VM interaction, significant regressions or baseline approvals.
```

Last updated: 2026-12-01, latest (B7a steps 3-4 in part: daily order, club job, 5 condition classes exact on probe 74; next: ICCWin and id 6, per private-reference/b7/notes.md "ICCWin inputs"). Read this, then `CLAUDE.md`, then only the docs a task needs.

## State
- Stage: **S1b** (daily and seasonal simulation). The following stages are S1c, S1d, S2, UI and ME (plan section 38). Batches B1-B10 are in `docs/s1b-triage-2026-11-29.md`, and the inventory is `docs/s1b-inventory-2026-11-28.md`.
- Baseline: **C7** (2026-11-30, user approved: C6 + summer regens kept at +0x164, master ed4e2e5, gate diff `t7d5s_gate_diff.md`). Before it C6 (C5 + T10; `private-reference/remediation/*_c6*`, provenance in `PROVENANCE.txt`). Changes that move C7 need user approval, with a gate diff and earliest-divergence attribution.
- Gates: `sh private-reference/remediation/gates.sh <tag> [tree] [build-dir] [baseline]`. It defaults to the main tree, `build-opt` (-O2 -g, asserts on, ccache) and baseline c7 (`BASE=${4:-c7}`). It builds, runs the full ctest without `audit_five_seasons` (the audit below is the same binary), runs the audit with the step trace (`steps5_<tag>.txt`) and compares metrics, log, state and steps. It prints the first diverging step.
- Throughput (2026-11-30):
  - build-opt is byte-identical to Debug on C4 and C5. The audit takes 34 s (Debug: about 427 s); the full ctest takes 235 s (Debug: 2,022 s).
  - ccache is shared across worktrees (`base_dir` = repo root).
  - Debug `build/` stays for debugging.
  - Worktrees: `rebuild_names.sh` step 4 (Ghidra) fails on the `.claude` path. Run steps 1-3 plus `check_names.py` there, and the full script in the main tree after merging.
  - Merge `origin/<branch>`, never the stale local `s1b-wip-*` ref (memory `merge-pushed-ref-not-local`).
- master: pushed to `github.com/adam2893/pes2021` (verify with `git ls-remote origin master`).

## Work in progress (branches on the private remote)
- `s1b-wip-scout` (B3): `src/tools/oracle/spec_scout_step.py`. ScoutComponent_Step is exact under emulation on all three probe 66f steps (FINDINGS 2026-11-29).
  - Next: the host port. It needs about ten helpers and two World additions: the scout block (3 records plus the 32-entry tracked table at +0x5AC) and the user club's Agent plan.
- `s1b-wip-d4` (B4): the retirement roll (draw-exact on probe 40), with a free-pool regression (the IccEligible gate for free records).
  - Newer B4 work, an unbuilt `winter_switch.cpp` edit, is on branch `s1b-wip-b4` (057308c), worktree `.claude/worktrees/agent-a8e57708e582e52ce`.
  - B4 numbers to beat:
    - With the roll ported, retirements are 607-744 per summer, against the game's 746-775 and C3's 734-809.
    - The free pool grows 1,187 to 1,560 over five seasons.
    - Suspected cause (not confirmed): Competition_Team_IccEligible for a free record (slot 0 invalid) falls back to the user club and evaluates false in the audit world; probe 42's dump gives true.
    - Read the gate in Retirement_RollFlags 0x140FD0550 and Retirement_PostPlayerLeaves; compare with probe 42/45 dumps.
- B7 (owner objectives): worktree `.claude/worktrees/agent-a4b0037659e412d5f` has no code yet, and its reading was not written to disk.
  - Known: 121 condition classes; the daily activation touches only flag-0 records 55..88 (the reward ids).
  - Start from the FINDINGS entries on MLObjectives_DayStep (0x14132DC10) and the OwnerObjective records (0x1434C4630).

## UI (parallel research track; the stage itself comes after S2)
- Reports: `private-reference/ui/day3_2026-11-29/`, `day4_...`, `day5_.../report.md`.
- Reference screenshots of the main menu and Choose Lineup Type: `private-reference/ui/shots/`.
- Done:
  - the AFP placement model, the frame-label table and the label-stop rule;
  - the slot-origin fix and the WFNT text blitter;
  - the compositor (`src/engine/ui`, `src/tools/afp_render`).
- Next:
  - the runtime scroll layout of `_page` / `uirScroll` (the main-menu screenshot shows the resting grid: 4 + 3 tiles in the upper left);
  - the per-tile icon index and text binding;
  - the AS3 frame-script layer.
- `s1b-wip-ms67`: merged (user-match lineup flag).

## Open tooling items
- `spec_transfersteps` (probe 65) spins at 0x1414BB790, a team-table scan. This predates the page-slack fix and is not traced.

## VM
- The probe VM is the **Unraid** Windows VM, reached with `src/tools/vm.sh` (ssh). Never use the local Parallels VM.
- Probes run through scheduled tasks `pesprobeNN`, which can be recovered remotely (see memory `probe-vm-is-unraid`). The session starts and copies probes itself; the user only drives the game UI.
- Queue: `docs/vm-capture-queue.md`. One combined session is planned at the end of the S1b offline reads.

## In flight (2026-11-30, later)
- **Merged:** D4 (C5) and T10 (C6, master 6946718 + docs). D5 is closed. FINDINGS 2026-11-30 has two entries. The triage marks D4, D5 and T10 resolved.
- **T10:** `ml::add_and_rebuild` is the one Team_Squad_AddPlayer behind every add. Probe 47 matches 254 of 254 (`squad_add_capture`).
  - Open: the manager-club mode 1 path in season, +0x257 taken as 0, and clubs of 10 or fewer. The takers +0x248..+0x24D are not modelled (ME).
- **D6 (read 2026-11-30):**
  - The deals' contract month comes from the game's offer in the K9 club pass (exact). The `club_contract_month` proxy is used only by the T7 behaviour-model deals (`player_moves.cpp:137`), so it goes away with T7.
  - Still open: the regens' contract month (`winter_switch.cpp:247`, `season_switch.cpp:428/472`). Its writer is not read.
  - `Calendar_NextContractWindowEnd` 0x14156F080 has 21 direct callers (`python -I src/tools/pe_dis.py 14156f080 --callers`); most are unnamed. Start from the ones near Retirement_YouthPath and PlayerEvent_OnMatured.
- **Done 2026-11-30 (later):** T12 closed (career loader already exact, 6f24ef5); T9 verified (`loan_return_test`, 4a2048a); D6 for the deals and kept switch regens (`ml::contract_offer_end` = ComAgent_ContractLength, shared with K9; `World::season_month`; a31bf8c). Gates d6b: 105/105, metrics/log/state/steps equal C6.
  - Open from D6: `dev.f[0x2D]` is not reset with a regen (only `Player::age`), read by dev_sample and the search (S2 duplication item); the winter regens and re-signed summer regens (`winter_switch.cpp` three-random-clubs model, `season_switch.cpp` Below(467) years) belong to T7; the kept regens' wage (MLSetup_PlayerWage) and offer check are not applied.
  - T9 residuals for T7: same-day relisting of returnees (bits 1/2) and one loan extension (probe 45 player 7602); 32-49 summer owners reorder their other players on the switch day (step not identified).
- **Done 2026-11-30 (T7a, 4400990, eaa558c):**
  - T7 split: T7a window-open day, T7b layer passes, T7c negotiations, T7d integration (changes C6, needs approval). See `private-reference/t7/notes.md`.
  - `scout::run_daily_club_pass` (ComAgent_DailyWork's SearchPassClubs in season, the season's calendar slots).
  - `ml::player_leaves` (TransferManager_OnPlayerLeaves, read) and `scout::search_pool` (BuildPool for a logged context).
  - `daily_club_pass` ctest: probe 48's 1 July 2022 club pass is draw-exact, 1,238 of 1,238.
  - Probe 68 (VM; 26 June 2022 save, pools logged at 0x140F9866F; `private-reference/probe68/`) explained every pool difference:
    - flagged free agents leave under the user club's gate;
    - age-20 youth-list records are freed (code unread, probable);
    - renewal tiers (the agent's club-plan cache);
    - earlier marks.
  - Gates t7a2: 106/106, metrics/log/state/steps equal C6.
  - The user's save was restored after the probe. The probe-state save is in `C:\games\PES2021\probe6\save-backup-post-probe68`.
- **Open from T7a (for T7d):**
  - The switch's departure step still only removes. Moving it to `player_leaves` (plus the no-club and youth-20 rules, and the bit 4-5 clear at step start) needs the post-build retirement decision moved off bit 26.
  - The 1 January pass is unchecked (no draw log).
- **Next in B4:** T7b, the layer passes (`ComAgent_SearchPassLayers` 0x140F28240: NextClubBatch, PlanKind, the layer processes' criteria and quotas). Ground truth: probe 48 day-180 draws 3,486..148,662 and probe 68's 84 layer pools. Then T7c, T7d (approval), B3, B7.
- **Tools:**
  - `src/tools/pe_dis.py <va> [n] [--stop-ret|--callers]` reads `.trace` only.
  - Worktrees use `build-opt` with ccache: a full build takes about 1 min.
- **Unraid:** `/mnt/cache/pes2021-verify` (empty) is the only footprint. No offload is set up.

## T7b state (2026-11-30, later; master cd907ce, pushed)
- Read: all 24 layer processes, the plan lists, the helpers. The rules are in `private-reference/t7/notes_t7b.md` (the spec), the porter brief is `private-reference/t7/brief_t7b_port.md`, and the decompiles are in `t7/decomp2-3` (`t7/scripts/body.py <va>`).
- Probe 69 (VM, done; your saves restored; probe-state saves in `probe6\save-backup-post-probe69`). Its layer objects, plans, results, pools and generator checkpoints are in `private-reference/probe69/out/`, with the analyser in `t7/scripts/an69.py`.
- The `layer_pass` ctest asserts:
  - check 1, NextClubBatch: 30 of 30;
  - check 2, plans: 30 of 30 (the plan's +0x14 cover-position fix);
  - check 3, sets 2-3 draw-exact per club: 27 of 27.
- Gates t7b2: 107 of 107, the audit equal to C6.
- T7b stage 4 done (2026-11-30): set 4 and try kinds 11-13; layer_pass checks 1-5 all pass (30/30 per club, whole pass, listing bits 25/25); gates t7b3 equal C6. Open: process 23 (fails closed), the 1 January window and the list-wrap shuffle (read, not replayed).
- T7c done (2026-11-30, master 9896748): `scout::flush_deals` (shared `execute_deals` with the creation pass). In season the queued deals are flushed by ComAgent_DailyClubPass, the last daily component; the negotiation chain draws nothing (probe 48 days 180-182) and every accepted layer deal executed the same step (layer_pass check 6: 29/29 records equal edit69_181). Behavioural: the chain's refusal/counter-offer branches are unread. Gates t7c1: 107/107, equal C6. Notes `private-reference/t7/notes_t7c.md`.
  - Open for T7d: user-club deals (7 user players sold on 1 July outside the CPU plans: parked negotiations at agent +0x128 or the user agent), the message-queue delivery point in the step, probe 69 club-pass entry 14081 not executed.
- T7d plan: `private-reference/t7/plan_t7d.md` (steps, facts, status).
  - T7d-1 done (7e1c6c7): the agents' inputs and the 4 search layers live in the World (Team::search, Player::stored_wage/value, World::agents); ClubPassInput removed. Gates t7d1 equal C6.
  - T7d-2 partial (fa23ab2): `scout::run_agents_day`, `MlOptions::agent_transfers` (default off) at 1 July (switch pre step 7), 1 January, 2-31 January and 2 July-31 August; audit `PES_AUDIT_AGENTS=1`. Option off: gates t7d2off equal C6.
  - With the option on (five seasons, `private-reference/t7/audit5_agents1.raw`): 0 free signings in every window, free pool 1,428 to 2,716, one roster above 40 (2021-10-03, exit 4). Cause: only `ml::player_leaves` clears slot 0; contract expiry, switch departures and winter leavers keep the old club in slot 0, so the search sees free records as club players (the game: slot 0 none on every club-less record).
  - Regens zero +0x174 (stored value) in the game (probe 48, 816 of 816): the port's regen path must do the same under the option.
- T7d-2b done (2026-11-30, gates t7d2b2 equal C6; FINDINGS "T7d-2b"; plan_t7d.md status): the slot-0 diagnosis was wrong. Causes: expiry kept
  state 0 (now contract_expires, state 2); scout compared against user_team() (none under policy cpu, so every club-less record was excluded and
  every free offer refused; now manager_team); scout age read the stale dev.f[0x2D] (now Player::age). Departures go through player_leaves under the
  option. Team_Squad_AddPlayer's 40 cap ported. Option on: free signings summer 60-157 / winter 12-35, free pool 1,187 -> 1,437, no roster > 40.
- T7d-2c research (no code; plan_t7d.md "T7d-2c research"): game has 0 orphans in 318 dumps and does stack deals per club, but only for
  squads <= 35; no squad check on the CPU execution path. Leading hypothesis: our ClubPlan flags for squads >= 38 (process 3740 fires on a
  38-player club; probe 69 verified plans only up to 37). Next: read the ClubPlan build for entries past the slot table, or queue a VM capture of
  a 38+ club's plan. Then T7d-3 (gate diff vs C6, approval).
- T7d-2c read (5bab7a4): layer lists are built only at setup and on the manager's job change (message 0x10C0018); probe 69's lists follow
  post-26-June-2022 ranks with mid-list cursors (load-time rebuild with restored cursor/set suspected). Probe 70 queued (vm-capture-queue row 12):
  layer state across a save/load, plans and processes of 37-40 squads, Team_Squad_AddPlayer at 40.
- T7d-3 diagnostic (private-reference/t7/t7d3_report.md): earliest divergence STEP 50 = 2021-07-01 switch (expected). Option on vs game: summer
  2021 free signings 60 (game 64); winter under-signed (free 12-35 vs ~87, perm 177-214 vs ~258); state-2 free agents accumulate (188 -> 459 vs
  110-330). C6 stays the default (user 2026-11-30: no promotion). Next for T7d: the 1 January leavers' placement under the option (game 443 no-club
  deals on 1 January 2023), then summer loans. Pointer: ours resets the winter leavers on 2 January (run_winter_window_day), after the
  1 January agents pass (run_winter_switch step 4); probe 51 shows the reset done within the 1 January step (546 records reset between 19 Dec and
  1 Jan, 443 no-source deals on 1 Jan). Read the order inside the game's 1 January step (Retirement_PostPlayerLeaves(0) on 31 Dec, the reset
  writer, ComAgent_DailyWork's club pass on event 6) before moving anything; option-off must stay equal to C6.
- T7d-4 done (2026-11-30): Retirement_YouthPath read (FINDINGS "T7d-4"). Shared `detail::youth_path` (summer unchanged); under the option
  `winter_youth_path` runs on 1 January after the agents (probe 51 order: 27 agent deals, then 435 placements), keeper = +0x164 (418 of 418),
  count bits 29-30. Gates t7d4a option off: 107/107, equal C6. Option on (t7/audit5_t7d4a.tsv): winter free signings still 9-33 vs ~87,
  so the under-signing is not the reset day. Next for T7d: attribute the winter under-signing (the agents' 2-31 January passes vs probe 51's
  per-day deals: free signings 72 over 2-31 January, none on 2-6, 30, 31), then summer loans. Unread: count writer, refused-offer path.
- Probe 70 done (2026-11-30; private-reference/probe70/notes.md; saves restored): layer lists restored from the save (no rebuild at
  load); the game gives results to 37-40 squads but never adds at 40 (0 of 31 results) -> a squad check after PlanTransfer (offer check /
  Team_SquadChangeAllowed suspected; re-read). Summer regens also kept at +0x164 (probes 42/48: 38/54 at +0x164 != club left, 3/11 free
  records kept): correcting youth_path's summer keeper moves C6 -> ask the user (gate diff). Next: January run from edit51_2 vs run51.log.
- T7d-5 + probe 71 (2026-11-30, master 7012ad1; FINDINGS "T7d-5" and "probe 71"; plan_t7d.md):
  - A dumped World's layers start at cursor 0 / set 2 (run_agents_day shortcut, also the audit's start from probe38): this explains most
    of the volume gap (pes_host research switches PES_ML_AGENTS / PES_ML_LAYERS / PES_ML_LAYER_PASSES).
  - With the logged state the layer pass's volume equals the game's (src/tools/agents_diff on probe 71: accepted 37/35/20/45 vs 33/29/18/41).
  - No execution-time squad re-check for CPU deals (0x140F30FA0 posts regardless); the plan-time squad_ok is the game's check.
  - Open (next, in order): (1) the audit's layer start: the setup's layer construction at career creation (MLSetup_Scouting_BuildSearch,
    scout_test exact on probe 65b) is the game's; the audit starts from a dump, so either capture/derive the state or start the agents'
    audit from a constructed career; (2) the ~10% of moves outside the layer pass (user agent; free agents first rostered at team
    index >= 557); (3) why our seeded July drifts below the game after ~22 July; (4) pool differences per entry (agents_diff: same
    clubs/processes, different players; needs pass-entry dumps).
  - Probes 70 and 71 done; saves restored. Unread: countdown writer (Retirement_PostPlayerLeaves), refused-offer path in YouthPath.
- T7d-6 + probe 72 (2026-12-01; FINDINGS "T7d-6"):
  - Probe 72 (saves restored; probe-state save in probe6\save-backup-post-probe72) logged the audit start's layers (probe 38 career,
    day 75): `PES_AUDIT_LAYERS=private-reference/probe72/out/run72.log` (with PES_AUDIT_AGENTS=1). Parser shared: src/platform/pc/probe_layers.h.
  - Result: the layer start barely moves the five-season numbers (t7/audit5_t7d6l.tsv). Loans 21-24 decline follows the game's population.
    Game free signings are mostly youths (Jan 2023 70/72, Jul 2022 246/329); ours too, just fewer. Nothing runs outside the layer pass
    (probe 71). Seeded July 2022: ours drops to 13-28 moves/day after ~21 July (game avg 43); squads end equal. Needs probe 73.
  - Ported: manager club branch of player_leaves/contract_expires (squad meter erase). Process 23 read, still fails closed (map unread).
  - Probe 73 staged locally (private-reference/probe73: gen73.py, stage73.ps1, restore73.ps1, st73.ps1; not copied to the VM yet).
    VM queue row 13: late-July passes (days 198-206 from the 26 June 2022 save; user sims ~30 days), plus the scout block for B3.
  - T7 cannot be finished offline: the residuals need probe 73, and promotion of the option needs user approval (gate diff vs C7).

## Next actions, in order
- (2026-12-01, later; master 25605f8) Probe 73 done: seeded per pass from the game's dumps our layer pass gives the game's volume
  (accepted 36-51 vs 36-49): the late-July gap is state drift in our run (plan_t7d.md "Probe 73"). Probe 74 done (FINDINGS "B7 owner
  objectives" + "Probe 74"). B7 split: B7a (S1b: full objective records as their own World component, day cycle, Event19, assigner
  API, conditions class by class, dumps edit74_1..9 as ctest fixtures) and B7b (S1d: owner-meeting trigger/choice). Season ids 55..88
  still activate autonomously through the day step (ported in B7a); only the meeting is unsupported. Plan with acceptance:
  private-reference/b7/plan_b7a.md; per-class inputs b7/cond_inputs.tsv; notes b7/notes.md. Step 6 (wiring) moves C7: approval.
- (2026-12-01, latest; master 8127fc3) B7a step 1 done: `World::objectives` (src/game/ml/objectives.h, full records) replaces
  Finance::obj_state/obj_flag; gates b7a1 108/108, metrics/log/state/steps equal C7 (state hash keeps the old layout: shortcut until
  step 6). Next: step 2 (cycle in src/game/ml, option off). Read already: tier rule (b7/notes.md: FUN_140EC2530, FUN_140ED7B70 =
  reg +0x30C & 0x7F). Still unread for step 2: FUN_140ED6540's table (EditData +0x1819548, 200 x 0x38, value 0x2D), the Judge
  prep slot 3 (0x140EBFBE0) and Request slot 3 (0x140EBF490), OwnerObjective_Cond_AlwaysTrueScan's use in FUN_140EC27A0.
- (2026-12-01, latest; master f7bdf65) B7a step 2 done: src/game/ml/objectives_cycle.{h,cpp} (DayStep, EvaluateActive, Event19,
  EvaluateFlagged, reset, tier list; per-id class table, unported classes report unsupported; DummyJudge ported); World::objective_latch,
  World::scene_active (+0x178947C, loaded); unit test objectives_cycle_unit; gates b7a2 109/109 equal C7 (FINDINGS "B7a step 2").
  Next: step 3. Probe 74 day 222 shows CA 5 then EV 5 (achieved) in the same day: settle the DayStep vs ML_DayDriver order first;
  block fields in b7/notes.md. Then step 4 classes 4, 5, 6, 14 (cond_compact.txt lines 15-84, 830-1014).
- (2026-12-01, latest) B7a steps 3-4 (part), gates b7a4 110/110 equal C7 (FINDINGS "B7a steps 3-4"):
  - order settled: DayStep, then Event19 + EvaluateFlagged, same date (probe 74). World::club_job (+0x1798AB0) = the managed club
    (FindTeamByKind kind 0); ObjectiveContext::club. Gate E (guide 18) now lists the management lifecycle (club change, national job,
    both) as acceptance; only the club job is modelled.
  - ported and exact on probe 74 (ctest objectives_probe74, 10 cases): ScDomestic, ScUefa, LgScWin, UefaScWin, ICCStart; plus
    knockout_winner, regulation_kind_of, is_super_cup.
  - Next: ICCWin (port Competition_Regulation_IsComplete + GetLeaderOrWinnerTeam; reading in b7/notes.md), then id 6 (Lg1stFixture
    pair), then the block builder from the World's fixtures, then step 6 (wiring + hash latch/scene_active/club_job: moves the state
    file layout -> user approval with the gate diff). Not complete: ~114 classes unported (report unsupported); MatchTasks caller and
    CounterRewrite unread.
0. (2026-12-01) B3 done offline: scout::scout_step exact on probe 66f (master f6713e3, gates b3 108/108 equal C7; FINDINGS "B3").
   Wiring it into run_day needs the scout block + Agent plan at the audit start (probe 73 row 13) and user approval (moves C7).
   Notes: private-reference/b3/{brief,notes}.md, porter scratch b3/porter/. Then: probe 73 at the VM; B7 (owner objectives) offline.
1. B4: resume from its worktree (fix the free-pool drift from the exe, then T10).
2. B3: the scout host port.
3. B7: the owner objectives.
4. B1, B2, B5, B6, B10, per the triage.

Follow the efficiency rules in `CLAUDE.md` (one primary session, no forks, local scripts for bulk work).

## Supplement (end of session 2026-11-29)

### 1. Commits, worktrees, unpushed work
- master `8c34eb5` (this file's commit follows it), pushed. The main tree has no tracked changes; the untracked folders are third-party mods, never committed.
- Active branches on origin:
  - `s1b-wip-scout` 5c20c0c (B3, worktree `.claude/worktrees/agent-a063898532623c88a`);
  - `s1b-wip-d4` 94bdc18 (D4: roll port plus the uncommitted edits saved at session end, not built; worktree `agent-ad764885393983d37`);
  - `s1b-wip-b4` = `b4` 057308c (B4: merged master plus a `winter_switch.cpp` edit, not built; worktree `agent-a8e57708e582e52ce`);
  - `s1b-wip-ms67` cced278 (merged; dc5d37c is the merged head).
- Every agent worktree is clean and pushed (`private-reference/usage/worktree_state.sh` prints the state).
- The agents' gitignored scratch (scripts, gate diffs, notes) was copied to `private-reference/agent-scratch/<worktree>/` (4.3 MB). Nothing was deleted.
- `private-reference/wt/old` is an older detached worktree with one modified test file; it was left as is.
- The `s1b-pending-*` and `worktree-agent-*` branches on origin are already merged, or have been superseded by the branches above.

### 2. Last verification
- Gates on merged master (`ms67`, 2026-11-29): ctest **103/103 passed**, none skipped in the main tree; ml_audit exit 0; metrics, log and state byte-identical to **C4**; `check_names` 1141 cited, 0 gaps (after the skip row for 0x1414BB790).
- Worktree builds skip `pesemu_relocated` and `names_cover_findings` without the main tree's `db/functions.sqlite`; agents copied it in.
- Open failure: `spec_transfersteps` (below). No failing ctest.

### 3. spec_transfersteps diagnostic plan (root cause unknown; do not assume one)
- Symptom: on probe 65 `ts65b.dmp` it reaches the 3e9 instruction limit at rip 0x1414BB790, inside a team-table scan (the handle compare). The generator differs from the capture. It is identical with the pesemu from before the page-slack fix, so it is older than that fix.
- Plan:
  1. Bisect pesemu.py, state.py and prod_driver/`oracle_prod` history for the last commit where the spec returned.
  2. At that commit and at HEAD, trace the call stack at the first entry of the 0x1414BB72F function and its loop bound (team count +0xD0BCEC) and targets (r12/r15).
  3. Compare the two runs' first diverging call or read.
- Keep fail-closed handling: never default an unknown read to make it pass.
- Results that rest on this spec stay unconfirmed until it runs again (FINDINGS 2026-11-29, re-check entry).

### 4. Persistent World state and save/load obligations
- The World does not yet carry these runtime components, which the game keeps outside EditData:
  - the scout block (3 records plus the 32-entry tracked table at +0x5AC);
  - the Agent club plans;
  - the user player table (EditData +0x1676324, D2b);
  - the duty and status date (+0x1789474, now loaded).
  - Each needs a World field, an initialiser from creation (for example ScoutComponent_InitBlock 0x140F1C8F0), the in-season writers ported, and a dump loader for tests.
- Save/load:
  - No host save format exists yet. `tests/game/world_state.h` serialises the World for state hashes only, so it is the starting point.
  - Obligation from 2026-11-18: `run_audit()` holds process-wide state and can run once per process. Fix it before repeated new-career tests, save/load tests or restarting careers in the app (`docs/engineering-audit-2026-11-18.md` sections 6-7; `docs/state-duplication-findings-2026-11-18.md` for the club-membership representations).
- Audit item for S2: every World component must have one owner and one writer path.

### 5. UI: scope the AS3 runtime early, work sequentially
- The frame scripts are AVM2 bytecode. Two builtins are used (0x440, read as stop; 0x442, read as goto-label). Interpreter dispatch is at 0x1429BEA60 (UI day 4 and day 5 reports).
- Scope the AS3 runtime early, before more screens: which opcodes, classes and natives the menus use; interpreter versus reimplementation. A playable-UI estimate is not possible until this is done.
- Do UI research by switching tasks sequentially in the main session between batch integrations, not with parallel agents (CLAUDE.md efficiency rules).

### 6. S2 items from the external review
- Reference: `docs/engineering-audit-2026-11-18.md` sections 10.2-10.4; the step 8 split of `run_day` is done (section "Where the code is now").
- Still to verify or do in S2:
  - audit exit codes on aborted or stalled runs (6.4);
  - ctest labels `unit` / `game` / `audit` and correct 77 skips (6.2);
  - every generator use inside a block (3.2);
  - club-membership single storage (5.1);
  - a `RelWithDebInfo` build directory (not present in CMakeLists.txt);
  - one read-only player view and match-result type before ME (10.4);
  - `MlTables` split for match constants;
  - the `run_audit()` process state;
  - competing agent conventions (fork-era code) to review in S2.
- Status of each step is in git history and is not re-verified here; S2 starts by checking them.

### 7. Approvals, hypotheses, workarounds, obligations
- **Pending user approvals:** none. U3 and C21 were approved and merged as C4. B4 will need approval (it moves C4).
- **Unresolved hypotheses:**
  - B4's free-pool drift comes from IccEligible for free records (not confirmed);
  - probe 40 span 1 (the CL final from the match screen) may involve the live-object path;
  - how the scout tracked table gains entries over time (not read);
  - C21 key 12 stays **probable** (VM queue item 11).
- **Temporary workarounds in research code (not production):**
  - 66f's tracked table is rebuilt from logged IsTracked results;
  - the scout spec reused 66c's plan for 66e;
  - user matches are exercised by quick-sim only.
- **Verification obligations:**
  - inventory S1b-O1..O5 (O6 closed);
  - the VM queue (`docs/vm-capture-queue.md`);
  - the dashboard (`docs/build_data.py`) has not been regenerated since C4. Regenerate at the next commit that changes status.

### 8. Autonomous continuation
Proceed through the batches in `docs/s1b-triage-2026-11-29.md` (B4, B3, B7, then B1, B2, B5, B6, B10) without stopping for confirmation between them.
- Stop only for:
  - a change that moves C4 (present the gate diff and attribution, then continue with independent work while it waits);
  - a genuine blocker;
  - a VM capture (stage it, start it when the user is at the VM).
- Keep the fidelity rules: no fitted rules, no premature closure, executable-derived and verified.
- Follow the efficiency rules: one primary session, sequential, local scripts, summaries only.
- Commit research and production separately, push and verify with `git ls-remote`.
