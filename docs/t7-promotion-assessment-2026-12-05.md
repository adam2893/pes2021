# T7 promotion assessment (2026-12-05, session 88)

Question: can `MlOptions::agent_transfers` (the ported CPU agents: ComAgent club and layer passes, offer checks, deal execution)
become the default in place of the behaviour model? Policy: guide 18.5, dimension D (background CPU transfers may end at validated
behavioural equivalence), amendments 1-4; engineering audit 2026-12-01 row B4/T7 (behavioural acceptance first, then the gate diff and
user approval). Promotion changes the baseline (agents-off is C23).

**Verdict: not ready.** No written T7 behavioural acceptance exists yet (amendment 3); section 1 proposes one for approval. Against it,
the mechanism, invariants and persistence pass; January volumes pass; the summer free-signing volume (63 vs the game's 113 over
18-26 July) and the user-club branches do not.

## 1. Proposed behavioural acceptance (for approval; no fitted constants, no universal percentage tolerance)

Each item names its evidence. "Within capture noise" means: the difference is no larger than the spread of the game's own day-to-day
values in the same capture, stated per item, not a global percentage.

- A1 Mechanism: every function on the agents' path is ported by reading, or fails closed with a named issue. No issue on a CPU-only
  run except those listed in section 3 as accepted residuals.
- A2 Per pass, seeded from the game's state: on the captured passes (probe 69 1 July, probe 73 18-26 July) the planned and executed
  deals per pass equal the game's in count, club and process; the deals executed on probe 69 equal the next dump's records.
- A3 Window volumes from a game state before the window: free signings, loans and permanent deals per window against the game's dumps
  of the same lineage (January: probe 51; late July: probe 73), and the club-less 15-19 pool by rating band at the window's end,
  each within capture noise.
- A4 Invariants: the five-season agents-on audit exits 0; no squad above 40; no player in two squads; no slot-0 orphan.
- A5 Determinism: session-snapshot continuation across the index rebuild days is byte-identical (agents_snapshot_test); agents state in
  the state hash when agents are on.
- A6 Load semantics: what a career load does to the agents' state matches the game (probe 89).
- A7 User club: offers to and from the user's club follow the game's user branches (player-facing, dimension C), or the option stays
  off for user-club deals.
- A8 Modded inputs: a modded database (custom teams, leagues and players) runs five seasons with no new invariant failure.

## 2. Evidence against the proposal

| Item | Status | Evidence |
|---|---|---|
| A1 | partial | Processes 1-24 ported; flush re-check (session 88). Open: user branches (A7), process 23 valuation partial (302/413 SC lines), YouthPath refused-offer path and Retirement_PostPlayerLeaves countdown unread, FUN_140F5D270 default entry unread. |
| A2 | pass (probe 69); near (probe 73) | probe 69: 29/29 executed deals equal edit69_181 (layer_pass_test check 6). probe 73 seeded per pass: accepted 45/47/51/44/45/38/36/39 vs 45/41/46/49/46/38/36/40 (2026-12-01). |
| A3 January | pass | From 19 December: free / loan / permanent 75 / 202 / 219 vs 72 / 205 / 244; club-less 15-19 on 1 February <60 / 60-64 / >=65: 108 / 92 / 73 vs 112 / 95 / 70. Permanent gap not explained. |
| A3 late July | **fail** | From 30 June (probe 69 start, same 26 June save as probe 73; the runs' generators differ): 18-26 July free 63 vs 113, club changes 271 vs 302; ours falls to 2 free signings a day by 25 July while the game stays at 9-17; club-less under-18 on 27 July 341 vs 293 (<60 band 145 vs 106). The known late-July drift. |
| A4 | pass | audit5_ag_s88ix: exit 0; only owner_field_not_current_club above start (stale by design). |
| A5 | pass | agents_snapshot_test: January splits 31 Dec / 2 Jan, July splits 30 Jun / 2 Jul, saves byte-identical, snapshots equal; the carried index holds 8,043 stale and 1,846 marked entries. "agents" hash component, written only with the index built: agents-off gates s88h (see section 4). |
| A6 | pass (session 89) | probe 89: the game builds the index at every career load (ComAgentComponent ctor; BuildLayers twice, which draws nothing and builds the same twice) and rebuilds only on 1 July / 1 January. Ours now builds it at the first step of a run, from the World as loaded (run_day; FINDINGS "session 89"); agents_snapshot_test checks 4-7. Load boundary: ml::career_loaded (the host calls it at load, before menu actions; check 8; run_day keeps it as fallback). The club lists (Layer_BuildClubList) are not built by the ctor at load; their first-use build stays (issue kept). |
| A7 | fail | Issues "an offer the user club is party to: FUN_140F2C750's user branch not ported", "a contract offer from the user club: ContractLength's user rule (event 8) not applied"; MLTransfer_PostUserMove not ported (deals with the user club are skipped). |
| A8 | not run | |

## 3. Residuals and their classification (amendment 4)

- Summer free signings (A3 July): player-facing indirectly (who is available to sign), long-term simulation (youth distribution): worth
  one bounded investigation: the first day our late-July pool differs, per process and kind, as January was done.
- Permanent deals in January (219 vs 244): not chased (user guidance 2026-12-05); documented.
- The 1 January order of the agents against the second season development is ours (the step's draws are not logged): it decides whether
  January buckets hold pre- or post-development ratings for non-reset players. Unverified; a January capture would decide it.
- Agents-on run started from a dump or a career load: the index is now built at load (A6, session 89). The club lists are still built at
  the first window day of a World loaded from a dump; where the game gets them after a load (save or rebuild) is not established. Open, tracked: the shortcut is not verified game behaviour.

## 4. Gates for this change set

Agents off (gates s88h, with the "agents" hash component and agents_snapshot_test): build 0; ctest 129/129 (audit_five_seasons runs as
the gates' audit); audit and idle audit METRICS / LOG / STATE / STEPS SAME as C23.
A6 (gates s89a6): the same, SAME as C23; agents-on audit5_ag_s89a6 exit 0, metrics identical to audit5_ag_s88ix.

## 5. Recommendation

Approve or amend section 1. Then: the summer pool investigation (bounded), the user branches (A7, player-facing),
and a modded-input run (A8). Promotion waits for those and for the gate diff with the agents on.

## 6. Residuals re-established on C25 (2026-12-07, session 94; master d9f2d13)

Runs (`private-reference/t7/rebase_c25.sh`, outputs `t7/*_c25*`), same commands as sessions 88-89:
- Agents-on five-season audit (`PES_AUDIT_AGENTS=1`): exit 0; metrics and log byte-identical to `audit5_ag_s89a6`. Issues on the run:
  layers built at the first window day (World from a dump), the user-club offer branch (FUN_140F2C750) and ContractLength's user rule.
- January from 19 December, January from 1 January, late July from 30 June: byte-identical to `jan51_s88_dec`, `jan51_s88`, `jul_s88`
  except the block label `unmodelled` -> `userpoints` (U9 rename). So C24's scouting (host default off), C25's kind and U9 do not touch
  the agents' path, and every figure in sections 2-3 holds on C25.
- Agents-off: covered by the post-merge gates (ctest 131/131 including layer_pass_test and agents_snapshot_test; SAME as C25).

Classification:
- **Resolved / passing on C25:** A2 probe 69 (29/29, layer_pass_test check 6); A4 invariants (exit 0); A5 determinism
  (agents_snapshot_test); A6 index at load (session 89); A3 January loans and free signings (202 / 75 vs 205 / 72); process 23 no longer
  fails closed (session 87 port, partial match 302/413 SC lines).
- **Implementation gaps, offline:** A3 late July (free 63 vs 113 over 18-26 July; bounded investigation: first day and process/kind where
  our pool or signings diverge); A7 user branches (FUN_140F2C750 user branch, ContractLength event 8, MLTransfer_PostUserMove: static
  reads, player-facing); A1 unread paths (YouthPath refused-offer, Retirement_PostPlayerLeaves countdown, FUN_140F5D270 default entry);
  A8 modded-input run (not run); January permanent deals 219 vs 244 (documented, not chased by user guidance).
- **Blocked on VM captures:** where the game gets the club lists after a load (shortcut kept); the 1 January order of the agents
  against the second development; January process 10 tries (needs a late-December save of a career lineage: user time); probe 73
  per-pass player choice (same clubs and processes, players differ from entry 0).
- **User decision pending:** section 1's acceptance proposal (approve or amend). T7 stays off and unpromoted.

## 7. Late-July fix (2026-12-07, session 94; FINDINGS "session 94: T7 late-July")

A3 late July: the shortfall was flagged club-less records not freed at the switch (OnPlayerLeaves frees them in the game; decompile).
Fixed on the agents-on path: free signings 18-26 July 127 vs 113 (was 63); club-less under 18 on 27 July 279 vs 293 (was 341); 15-19
bands 102 / 109 / 78 vs 106 / 120 / 78. A3 late July moves from **fail** to near (within the game's day-to-day spread of 9-17 a day,
not yet stated per item as section 1 requires). Agents-off gates SAME as C25 / c25off. Remaining offline gaps: A7, A1 unread paths
(plus the age-20 youth-list records' pre-build release), A8; January permanent deals 219 vs 244.
