# T7 promotion assessment (rewritten 2026-12-07, session 94; first version 2026-12-05, session 88)

Question: can `MlOptions::agent_transfers` (the ported CPU agents: ComAgent club and layer passes, offer checks, deal execution)
become the default in place of the behaviour model? Policy: guide 18.5, dimension D (background CPU transfers may end at validated
behavioural equivalence), amendments 1-4. Promotion changes the baseline: the current development baseline is **C26b** (agents off; C25, then C26a and C26do,
until 2026-12-07; C26b promoted session 97), with **c26boff** its scouting-off reference; both must stay byte-identical with the agents off until promotion is approved.

**Verdict: not ready.** Criteria approved by the user on 2026-12-07 (section 1). Passing: A4 (CPU and idle, no new category), A5, A6 (index). Open: A2
(probe 73 behavioural only, capture dependency), A3 (provisional: our seed spread covers the game's single run), A6 club lists, A7 (user club: required for playable
ML), A8 (FL27 fixture). Promotion needs the final agents-on gate comparison, a recommendation and user approval.

The previous version (session-88 proposal, evidence table, residual classification, sections 6-7 of 2026-12-07) is in git history:
`git show d80a918:docs/t7-promotion-assessment-2026-12-05.md`.

## 1. Approved behavioural acceptance (user decision 2026-12-07)

- **A1 Mechanism.** Every implemented rule derives from executable evidence. Unsupported paths are reported, classified and tracked. No
  fitted constants or invented transfer rules.
- **A2 Per-pass equivalence.** Exact replay and behavioural replay are separate. Where the complete relevant state and generator state are
  available: identical decisions (player, club, process, deal type, execution order). Otherwise behavioural agreement, reported apart;
  similar aggregate counts never support an exact claim. Probe 69 stays exact; probe 73 stays behavioural (its generator state at pass
  entry was not captured: a capture dependency, no further offline attempts).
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

Integration: C26a / c26aoff equivalence (C25 results are not current; re-establish after C26b) with agents off; the club-less retiree release becomes a general switch rule only after a gate
comparison with agents off; final agents-on gate comparison and promotion recommendation; stop for approval before enabling T7 by
default or setting a new baseline.

## 2. Status (2026-12-07)

| Item | Status | Evidence | Residuals / dependencies |
|---|---|---|---|
| A1 | partial | Processes 1-24 ported; process 23 partial (302/413 SC lines, session 87); flagged club-less release (session 94) | User branches (A7); YouthPath refused-offer path; Retirement_PostPlayerLeaves countdown; FUN_140F5D270 default entry; the age-20 youth-list records' pre-build release (test condition probable, code not read) |
| A2 | probe 69 exact; probe 73 behavioural | layer_pass_test check 6: 29/29 deals equal edit69_181; probe 73 seeded per pass: same clubs and processes, accepted 45/47/51/44/45/38/36/39 vs 45/41/46/49/46/38/36/40 | Probe 73 generator state not captured (VM) |
| A3 | provisional (reconstruction spread measured; no independent game runs) | Late July from edit69_180, 18-26 July, 10 seeds (`private-reference/t7/seeds/`): free 90-115 (mean 104.6, median 106, sd 9.2; default seed 127, above all ten), loan 66-90 (80.5), perm 179-205 (187.7); 27 July club-less under 18 257-285 (276.3); 15-19 bands <60 / 60-64 / >=65 means 107.5 / 107.8 / 71.2. Game (one run): free 113, under 18 293, bands 106 / 120 / 78. The spread is ours, not the game's variability. January from 19 Dec: free/loan/perm 75/202/219 vs 72/205/244 | Independent game runs (VM, consolidated with the T7 captures); January permanent deals (bounded, only with a concrete lead) |
| A4 | passing (no new category) | CPU: audit5_ag_s94fix exit 0, only owner_field_not_current_club (pre-existing). Idle (`t7/audit5i_ag_s94.log`): exit 0; club_roster_below_11/18 (1 club, the idle user club, from 2023-10-03) and played sides below 11 (9; agents-off C25 idle: 13): the same categories as the C25 idle baseline (pre-existing idle-user obligation). No A7 issue is raised in the idle run (the agents skip the user club) | The idle user club is never replenished: an A7 consequence |
| A5 | passing | agents_snapshot_test (January and July splits byte-identical); "agents" hash component | Extend with A7 state |
| A6 | index passing; club lists open | probe 89: index built at every career load; ours at load (ml::career_loaded) | Club-list lifecycle after a load (shortcut kept; VM) |
| A7 | open (skip-and-report) | Issues: FUN_140F2C750's user branch, ContractLength's user rule (event 8), MLTransfer_PostUserMove | Scope document (next) |
| A8 | open | FL27 inventory starting | Fixture build, vanilla-assumption audit, five-season run |

## 3. History

- 2026-12-05 (session 88): first version; A3 late July failed (63 vs 113).
- 2026-12-07 (session 94): residuals re-established on C25 (every agents-on run byte-identical to sessions 88-89); late-July cause found
  and fixed (flagged club-less records freed at the switch; FINDINGS "session 94: T7 late-July"); criteria approved with amendments.
