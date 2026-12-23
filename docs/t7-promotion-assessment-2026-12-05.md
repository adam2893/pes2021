# T7 promotion assessment (rewritten 2026-12-07, session 94; first version 2026-12-05, session 88)

**Outcome (2026-12-23): approved by the user; the search is the default of a career.** Final status per criterion, numbers and accepted limits: `docs/t7-checklist.md`. The text below is the history of the question.

Question: can `MlOptions::agent_transfers` (the ported CPU agents: ComAgent club and layer passes, offer checks, deal execution)
become the default in place of the behaviour model? Policy: guide 18.5, dimension D (background CPU transfers may end at validated
behavioural equivalence), amendments 1-4. Promotion changes the baseline: the current development baseline is **C26b** (agents off; C25, then C26a and C26do,
until 2026-12-07; C26b promoted session 97), with **c26boff** its scouting-off reference; both must stay byte-identical with the agents off until promotion is approved.

**Verdict: not ready.** Criteria approved by the user on 2026-12-07 (section 1). Passing: A4 (CPU and idle, no new category), A5, A6 (index). Open: A2
(probe 73 behavioural only, capture dependency), A3 (provisional: our seed spread covers the game's single run), A6 club lists, A7 (user club: required for playable
ML), A8 (FL27 fixture). Promotion needs the final agents-on gate comparison, a recommendation and user approval.

The previous version (session-88 proposal, evidence table, residual classification, sections 6-7 of 2026-12-07) is in git history:
`git show d80a918:docs/t7-promotion-assessment-2026-12-05.md`.

## 0. Follow-up milestone (user decision 2026-12-23)

T7 leaves S1b and is its own milestone, next after S1b. Code, tests, captures, findings and the criteria A1 to A8 below stay as they are; the option stays off until the user approves the promotion.
**While it is off, the game's "transfer frequency" setting has no effect: the default transfer model does not read it. No substitute rule is added.**

Entry state (session 145): the club pass of a career's first day is exact on three careers; the second club search of a day is exact on probe 48; August 2020 and summer 2023 volumes and the lowest and highest
transfer frequency are close to the game (FINDINGS, probe 115); the first window Disabled is respected; five seasons with the agents on end without a failure.

**Current plan and completion criteria: `docs/t7-checklist.md` (it replaces the order below).**

Open, in the proposed order:
1. A3, January: permanent moves 151 / 176 against 213, loans 148 / 123 against 217 (January 2024), mostly 17-year-olds. Excluded so far: order of 1 January, join-date rule, number of passes, loan length. It needs a
   capture of January passes with the agents' layer state (closure checklist run V-C, probe 116's plan), so a new hypothesis or that capture comes first.
2. ComAgent_DailyClubPass's second call of the day from the tracker step (not ported; acts only on clubs still short).
3. A6: the club lists after a load. A8: five seasons on the FL27 database, offline.
4. A1: process 23 partial; A1-V2, A1-V3, A1-V4. A2: probe 73 stays behavioural.
5. A4 rerun, the agents-on gate comparison with new references, the recommendation and the user's approval.

## 1. Approved behavioural acceptance (user decision 2026-12-07)

- **A1 Mechanism.** Every implemented rule derives from executable evidence. Unsupported paths are reported, classified and tracked. No
  fitted constants or invented transfer rules.
- **A2 Per-pass equivalence.** Exact replay and behavioural replay are separate. Where the complete relevant state and generator state are
  available: identical decisions (player, club, process, deal type, execution order). Otherwise behavioural agreement, reported apart;
  similar aggregate counts never support an exact claim. Probe 69 stays exact; probe 73 stays behavioural (its generator state at pass
  entry was not captured: a capture dependency, no further offline attempts).
- **A3 evidence, session 145 (probe 114, a second independent game season; port chained from the same March 2023 dump, fixed 1 January order, three
  seeds).** Summer 2023 permanent / new loans / free signings: game 888 / 332 / 85, port 854-885 / 279-308 / 74-86. January 2024 permanent / new loans: game
  213 / 217, port 147-170 / 124-131. With January 2023 this makes two game Januaries above the port's maximum: the January shortfall is
  systematic. It is concentrated in 17-year-olds. A3 stays open for January.
  Session 145, closure package E: measured again after the 1 January order correction, 164-173 / 117-143; join-date rule, number of passes and loan length excluded as causes. T7 leaves S1b (D3).
- **Session 145, probe 115 and the second club search.** The agents' day now searches the clubs again after its deals on days of window status 2 (exact on probe 48). The summer 2023 figures above started
  from a dump taken inside the game's 1 July step; from the 28 June dump to 15 September the port gives (two seeds) club to club 1,072 / 1,088 against 1,056, free adults 52 / 61 against 54, free youths
  124 / 108 against 99, loans 290 / 322 against 346. August 2020 (probe 115), players changing clubs per interval: game 30 / 204 / 199 / 222, T7 about 36 / 204 / 287 / 211, default model about 290 / 512 / 139 / 51.
  January 2024 stays low: 151 / 176 permanent and 148 / 123 loans against 213 and 217.
- **A3 Window volumes.** Like-for-like windows and definitions: daily and cumulative volumes; free signings, loans, permanent deals; age
  and rating distributions; club-less pools; process-level activity; squad composition and replenishment. Day-to-day variation inside
  one game run is not run-to-run variation. Reconstruction: 10 seeds from the same start (individual results, min, max, mean, median,
  standard deviation), never presented as the game's variability. Independent game runs from the same state: approved in principle,
  to be consolidated with the other T7 VM captures. Without them the limitation is stated and acceptance is provisional; no invented
  confidence or universal tolerance. No tuning of remaining gaps (late July 127 vs 113 stays as measured).
- **A4 Invariants.** Standard and idle five-season agents-on audits: no new invariant violation, no duplicate squad membership, no slot-0
  orphan, no squad above the game's limits. Pre-existing exceptions documented apart; A7 unsupported reports kept apart from failures.
- **A5 Determinism.** Session-snapshot tests and state-hash coverage kept, extended for any new agent or negotiation state.
- **A6 Load semantics.** Search-index lifecycle: passing. Club-list lifecycle: open (does the game save, rebuild or lazily build the
  lists?); the shortcut stays explicit until verified.
- **A7 User club.** Silently skipping deals with the user's club is not acceptable for playable ML. The user-specific offer, contract
  and transfer branches are read and reconstructed: pending offers, acceptance, rejection, expiry, negotiation state, completed deals,
  their finance and squad consequences. Simulation independent of the UI; S1d messaging and S1e lifecycle are reused, not duplicated.
  Requirements for background CPU-agent promotion and for playable ML are stated separately. Skip-and-report is acceptable only
  temporarily during development. A scope document comes first and is reviewed before substantial architectural change.
- **A8 Modded inputs.** At least one substantially modified database for five seasons (fixture: SP Football Life 2027 on the VM),
  checking transfer activity, squad replenishment, eligibility, persistence and database-driven selection, and auditing hardcoded
  vanilla identifiers, counts and assumptions (kept only where they are properties of the original executable). The fixture tests FL27
  database compatibility under the reconstructed PES 2021 v1.01.00 rules, not FL27 executable behaviour. Secondary fixture; never a
  replacement for the authoritative baseline.

Integration: C26b / c26boff equivalence (rebased session 97, section 2) with agents off; the club-less retiree release becomes a general switch rule only after a gate
comparison with agents off; final agents-on gate comparison and promotion recommendation; stop for approval before enabling T7 by
default or setting a new baseline.

## 2. Status (2026-12-07; rows A1 and A8 updated 2026-12-20, session 136; S1b matrix `docs/s1b-acceptance-matrix-2026-12-20.md`)

| Item | Status | Evidence | Residuals / dependencies |
|---|---|---|---|
| A1 | partial | Processes 1-24 ported; process 23 partial (302/413 SC lines, session 87); flagged club-less release (session 94); session 136: A1 fee fix (FUN_140F5D270) and A1-1 merged e161f88, A1-2 merged 1d05836 and promoted C27h | User branches (A7); A1-V1 done (probe 113, forced), A1-V2 PS4 cross-check, A1-V3 overage youth with an ICC-ineligible manager club, A1-V4 agents-off winter state 0 (`docs/s1b-obligations.md`) |
| A2 | probe 69 exact; probe 73 behavioural | layer_pass_test check 6: 29/29 deals equal edit69_181; probe 73 seeded per pass: same clubs and processes, accepted 45/47/51/44/45/38/36/39 vs 45/41/46/49/46/38/36/40 | Probe 73 generator state not captured (VM) |
| A3 | provisional (reconstruction spread measured; no independent game runs) | **C26b (session 97, `t7/seeds/c26b_jul_seed*.txt`, `t7/scripts/a3_summary.py`):** late July free 90-122 (mean 104.6, median 105.5, sd 9.6; default seed 112), loan 65-89 (77.3), perm 180-205 (191.8); club-less under 18 263-288 (277.5); bands <60 102-108, 60-64 99-124, >=65 64-76 (means 105.0 / 112.4 / 70.6). Game inside the spread: free 113, <60 106, 60-64 120 (was outside, above 116); outside: under 18 293 (above 288, as on C25), >=65 78 (above 76; C25 max 78). January from 19 Dec (`scripts/jan_moves.py`): free/u18/loan/perm 62/58/191/201 (C26do+f149 72/72/177/197; C25 75/72/202/219; game 72/-/205/244); from 1 Jan unchanged (34/30/216/240). January 10 seeds from 19 Dec (session 98, `t7/jan_seeds_c26b.sh`, 2-31 Jan): free 58-68 (mean 62.4, sd 3.9), loan 169-195 (182.8, sd 7.6), perm 192-230 (213.8, sd 12.0); the game's single run (72 / 205 / 244) is above our maximum on all three: suspected systematic shortfall, not established (one game run). **C25 (session 94):** late July from edit69_180, 18-26 July, 10 seeds (`private-reference/t7/seeds/`): free 90-115 (mean 104.6, median 106, sd 9.2; default seed 127, above all ten), loan 66-90 (80.5), perm 179-205 (187.7); 27 July club-less under 18 257-285 (276.3); 15-19 bands <60 / 60-64 / >=65 means 107.5 / 107.8 / 71.2. Game (one run): free 113, under 18 293, bands 106 / 120 / 78. The spread is ours, not the game's variability. January from 19 Dec: free/loan/perm 75/202/219 vs 72/205/244 | Independent game runs (VM, consolidated with the T7 captures); January permanent deals (bounded, only with a concrete lead) |
| A4 | passing (no new category) | **Session 133 (2026-12-18, master 3f9a537, `private-reference/t7/a4_s133/`):** agents-on standard, idle and fresh five-season audits exit 0; standard only owner_field_not_current_club (1795, pre-existing); idle adds club_roster_below_18 / user_club_roster_below_18 on 2024-10-03 (1 each), the same as the agents-off idle reference c27g (the idle user club); fresh: 22 station checks with no orphan, duplicate, missing or wrong-kind entry. **C26b (session 97):** audit5_ag_c26b exit 0, only owner_field_not_current_club; idle audit5i_ag_c26b exit 0, the same idle-user-club categories (a different cup id, reg_7171, instead of reg_8195 / reg_86: the user club's entries move with the run). Free pool grows faster: end 2021-2024 1,299 / 1,316 / 1,417 / 1,498 (C25 1,284 / 1,258 / 1,343 / 1,399), almost all club-less under 21 (Oct 2024 684 vs 558); February state-4 records in the pool 38-52 (C25 1-2: winter leavers now wait for the summer countdown). Not verified against the game over five seasons. **C25:** CPU: audit5_ag_s94fix exit 0, only owner_field_not_current_club (pre-existing). Idle (`t7/audit5i_ag_s94.log`): exit 0; club_roster_below_11/18 (1 club, the idle user club, from 2023-10-03) and played sides below 11 (9; agents-off C25 idle: 13): the same categories as the C25 idle baseline (pre-existing idle-user obligation). No A7 issue is raised in the idle run (the agents skip the user club) | The idle user club is never replenished: an A7 consequence |
| A5 | passing | agents_snapshot_test (January and July splits byte-identical); "agents" hash component | Extend with A7 state |
| A6 | index passing; club lists open | probe 89: index built at every career load; ours at load (ml::career_loaded) | Club-list lifecycle after a load (shortcut kept; VM) |
| A7 | open (skip-and-report) | Issues: FUN_140F2C750's user branch, ContractLength's user rule (event 8), MLTransfer_PostUserMove | Scope document (next) |
| A8 | partial | FL27 inventory; literal classification done (session 135); T7-A8-1 merged c5d26cb (session 136: knockout target from regulation +0x78, C27i hash migration) | Fixture build, five-season run (VM); T7-A8-1-V1 PS4 cross-check |

## 3. History

- 2026-12-05 (session 88): first version; A3 late July failed (63 vs 113).
- 2026-12-07 (session 94): residuals re-established on C25 (every agents-on run byte-identical to sessions 88-89); late-July cause found
  and fixed (flagged club-less records freed at the switch; FINDINGS "session 94: T7 late-July"); criteria approved with amendments.
- 2026-12-07 (session 97): rebased on C26b (`private-reference/t7/rebase_c26b.sh`, notes `private-reference/t7/wattr/notes.md`). Attribution
  of the January change: first divergence at the 2022-12-31 winter switch; 8 winter departures (5 from clubs, 3 club-less state 2) now
  take the leave operation (state 4, countdown 1) and, probably, drop out of the later winter loops (8 x 3 = 24 fits; not traced per draw): winterswitch draws 91,567 -> 91,543 (-24),
  winterdev 354,105 -> 353,940 (-165); every later difference (youth picks, 397 under-18 contracts) is downstream draw order, not
  attributed per record. The master changes between 6aa2261 (C25 run) and 3bc1bdd (C26a, C26do, f149) also moved January (loan 202 -> 177, perm
  219 -> 197 before C26b; not attributed further): T7 had not been rebased on them. No tuning to the new distributions.
