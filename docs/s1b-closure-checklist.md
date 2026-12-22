# S1b closure checklist (2026-12-22, session 145)

The finite list between today and the S1b acceptance request. It replaces sections 3 and 4 of `docs/s1b-acceptance-matrix-2026-12-20.md`; the
matrix keeps the requirement table and the obligations register keeps the evidence. **Scope rule:** a new discovery is recorded for its
own milestone. It joins this list only if it breaks a requirement of the matrix, and then the user is told.

## 1. Runtime captures still mandatory

Speed measured without a debugger: just under 6 minutes per game month (probe 114: ten months of simulation in 58 minutes, waiting time excluded).

| Run | Rows | What | VM time |
|---|---|---|---|
| V-A (probe 115, first career **done** 2026-12-22) | 30, 5, part of 29 | Default settings from 1 July 2020, then stops Never to 19 September. Rows 30 and 5 answered exactly; the default and Never parts of row 29 recorded | done |
| V-A2 (probe 115, second career **done** 2026-12-23) | 29 | Frequency and negotiation at both ends, stops Every day and Every 5 days: all 11 stops as the port's rule | done |
| V-B (probe 115, third career **done** 2026-12-23) | 29 | First window Disabled: all 6 stops as the rule; the port's handling of the setting corrected (R29) | done |
| V-D (probe 116, prepared) | 29 | Negotiation difficulty Easy and Hard. **Done by emulation** of the game's own functions for every setting value (`spec_ml_settings.py`, session 145; evidence class: oracle equivalence). The probe is not needed | 0 |
| V-C | 13 | January passes of the CPU agents: from the 7/3/2023 save to 31 December (about 55 min), checkpoint save, January with breakpoints | about 1 h plus January under the debugger (no precedent, unknown). **Only if T7 stays in S1b (decision D3)** |

No longer needed on the VM: row 28 (answered by probe 47, see FINDINGS), T7 A8 (its approved criteria run it offline on the Mac), row 27 (answered
statically, session 140), row 26 if D5 is accepted.

## 1a. Execution plan (2026-12-22, user request to consolidate)

- **Packages.** A: I1 and S145-1 (separate commits and traces, one set of new references). B: I2 and I3 (one component, one set of port files). C: I4.
  D: I5, I6, I7, each on its own (they share neither code nor evidence). E: the time-boxed T7 January attempt (D3). F: probe 115.
- **Order.** B, C and D run while the user plays F. Then one integration of A to D and F's results: focused tests and a five-season trace per
  commit, then one full gate chain, one name rebuild and one approval of the new references. The gates after the merge, with the agents-on audit added, are
  the acceptance gates of section 5 if the tree does not change afterwards. E is off by default and blocks nothing.
- **Not combined.** The traces of A's two changes: a joint trace would hide which change moved the references.

## 2. Implementation and offline work still mandatory

| # | Item | Size |
|---|---|---|
| I1 | Wage value: scaling of the stored wage (D1) | **done** (6e5afe8); references approved 2026-12-23 |
| S145-1 | 1 January: builds before the development | **done on `s1b-close`** (98f3336); same new references |
| I2 | S131-2r: ScoutComponent_CallerA (scouting with stops "Never") | **done** (package B); references approved 2026-12-23 |
| I3 | B3 scouting: season-start writer, gate date branch, scout state at career load | **done on `s1b-close`** (package B); same new references |
| I4 | IA2 loan-then-buy scenario | **done on `s1b-close`** (scenario `loan_buy`); its first reference approved 2026-12-23 |
| I5 | Player record initialisation audit (PlayerRecord_Init / Unpack / Copy) | **done**: read, no draws, no ported reader of the missing fields; nothing to port |
| I6 | D2b gates 1, 2, 18-21 assessed; idle-user audit categories explained or fixed | **done**: gates read and decided where the data allows it; both idle categories explained |
| I7 | The `spec_transfersteps` emulation check runs again, or its dependent results are stated as static | **done**: it runs to its end, generator equal to the capture; the limit was too low |
| R30 | Capture row 30: the computer clubs' moves of 1 August in an August-start career | **done on `s1b-close`** (session 145, probe 115; exact); same new references |
| R5 | Capture row 5: all lists of 5 August drawn before any fixture is filed | **done on `s1b-close`** (exact); same new references |
| R29 | Capture row 29: "1st window transfers" Disabled in the default model, the player events and the club pass | **done on `s1b-close`** (session 145, probe 115); no reference changes |
| I8 | T7, only if it stays in S1b (D3): A3 January (one time-boxed attempt), A4 rerun, A6 club lists after a load, A8 five-season FL27 run offline, IA4, agents-on gate comparison, recommendation | the time-boxed January attempt is **done** (session 145, FINDINGS closure package E): no cause found, so T7 stays off and becomes its own milestone (D3); nothing of I8 is left in S1b |

## 3. Decisions (D1 to D5 taken as recommended, 2026-12-22, `docs/user-decisions.md`; D3 confirmed and D6 decided 2026-12-23)

- **D1, stored-wage scaling. Recommended: port it in S1b.** The game scales the stored wage of 29 players by (rating / stored rating) to the power of the
  years since; the port pays it unscaled. In probe 114, 15 of 16 wage changes of these players equal the scaled value to the unit and none
  equals the unscaled wage. Effect: 25 of the 29 are more than 10 % off by February 2024; two of them, already replaced by 17-year-olds, would earn 35,000 and
  23,000 instead of 6,904 and 3,853. All other players are unaffected directly; the references change.
- **D2, star-player wage term. Recommended: defer as an explicit limit.** The game adds 5 % steps for players in season award lists (Van Dijk's reference wage: 250,734
  against 237,672, renewal chance 80 against 85). It needs the season awards, a system that is not reconstructed (S1d / S1e). Star renewals and star wages stay slightly low.
- **D3, T7 (computer clubs' original transfer search). Recommended: one time-boxed attempt at the January shortfall, then close S1b with T7 off and make T7 its own
  milestone.** Cost of splitting: the default transfer model stays, with fewer club-less youngsters than the game (ages 16-19 in February 2024: 76 / 92 / 33 / 19 against
  114 / 170 / 103 / 72).
  **New evidence after the decision (probe 115, FINDINGS):** in August 2020 and in summer 2023 the original search is much closer to the game than the default model (summer 2023: club-to-club 1,072 / 1,088
  against the game's 1,056); only January stays too low. To be confirmed or changed by the user together with the new references.
  Careers 2 and 3 add: the original search follows the transfer frequency setting closely at its lowest and highest value; the default model ignores it, so the setting would do
  nothing in S1b. In January the default model is nearer to the game in permanent moves and loans. Decided 2026-12-23: T7 stays off, own milestone (`docs/t7-promotion-assessment-2026-12-05.md`
  section 0); the setting without effect is a named limit.
- **D4, later milestones. Recommended:** management lifecycle to S1d / S1e; save-file handling, restart behaviour and save migration to the host stage before the UI.
- **D6, what a career has switched on. Decided 2026-12-23: on by default.** `ml::career_options` gives every career with a user club the scouting, the daily player events and the computer clubs' offers for
  the user's players; the program uses it (`src/platform/ml_cli.cpp`). The reference audits keep choosing their own configuration; `PES_AUDIT_DEFAULTS=1` audits the defaults.
- **D5, row 26 (user wake date). Recommended: accept.** Probe 105's values follow the port's rule day by day; the scout-list variant was not observed.

## 4. Deferrable without weakening S1b

Rows 3, 5, 6 remainder, 7, 8, 14, 15, 20, 21, 27, 31; S145-2 (knockouts of the national tournaments); A1-V2, A1-V3, A1-V4,
T7-A8-1-V1; the objective classes without capture; exchange-player terms in commands 2 / 3. Each stays listed as a limit.

## 5. Acceptance request

**Points 1 to 4 done on 2026-12-23 (session 145); the formal approval is requested.**

1. Sections 1 and 2 done, or moved by a decision in section 3.
2. Full gates on one unchanged tree: main and scouting-off, fresh career with save / resume, IA2 default and retry, agents-on audit; tests reported as
   passed, failed and skipped.
3. The consolidated report: every matrix requirement with status, evidence level (runtime, static, regression only) and confidence; the baseline history with its
   approvals; every explicit limit with its milestone; no claim beyond the captures.
4. Dashboard and handoff updated, then the user's formal approval.
