# S1b closure checklist (2026-12-22, session 145)

The finite list between today and the S1b acceptance request. It replaces sections 3 and 4 of `docs/s1b-acceptance-matrix-2026-12-20.md`; the
matrix keeps the requirement table and the obligations register keeps the evidence. **Scope rule:** a new discovery is recorded for its
own milestone. It joins this list only if it breaks a requirement of the matrix, and then the user is told.

## 1. Runtime captures still mandatory

Speed measured without a debugger: just under 6 minutes per game month (probe 114: ten months of simulation in 58 minutes, waiting time excluded).

| Run | Rows | What | VM time |
|---|---|---|---|
| V-A (probe 115, staged) | 30, 29, 5 | New career, first window enabled: from 1 July 2020 to September at the default settings; then three branches from one checkpoint (transfer frequency lowest with stops Every 5 days; highest with Every day; stops Never). No debugger | about 50 min of simulation (four times two game months), plus creating the career by hand |
| V-B (probe 115, same sitting) | 29 | New career, first window Disabled, to September. No debugger | about 15 min plus creation |
| V-D (probe 116, prepared) | 29 | Negotiation difficulty Easy and Hard: the two renewal offers of probe 110 repeated on the 26/6/2022 save, with the debugger | about 20 to 30 min (estimate) |
| V-C | 13 | January passes of the CPU agents: from the 7/3/2023 save to 31 December (about 55 min), checkpoint save, January with breakpoints | about 1 h plus January under the debugger (no precedent, unknown). **Only if T7 stays in S1b (decision D3)** |

No longer needed on the VM: row 28 (answered by probe 47, see FINDINGS), T7 A8 (its approved criteria run it offline on the Mac), row 27 (answered
statically, session 140), row 26 if D5 is accepted.

## 2. Implementation and offline work still mandatory

| # | Item | Size |
|---|---|---|
| I1 | Wage value: scaling of the stored wage (D1) | small; new references need approval |
| I2 | S131-2r: ScoutComponent_CallerA (scouting with stops "Never") | bounded read and port |
| I3 | B3 scouting: season-start writer, gate date branch, scout state at career load | bounded read and port |
| I4 | IA2 loan-then-buy scenario (approved; its new reference needs approval) | small |
| I5 | Player record initialisation audit (PlayerRecord_Init / Unpack / Copy) | read; port only what differs |
| I6 | D2b gates 1, 2, 18-21 assessed; idle-user audit categories explained or fixed | assessment |
| I7 | The `spec_transfersteps` emulation check runs again, or its dependent results are stated as static | bounded, one attempt |
| I8 | T7, only if it stays in S1b (D3): A3 January (one time-boxed attempt), A4 rerun, A6 club lists after a load, A8 five-season FL27 run offline, IA4, agents-on gate comparison, recommendation | the only item with no known bound |

## 3. Decisions for the user

- **D1, stored-wage scaling. Recommended: port it in S1b.** The game scales the stored wage of 29 players by (rating / stored rating) to the power of the
  years since; the port pays it unscaled. In probe 114, 15 of 16 wage changes of these players equal the scaled value to the unit and none
  equals the unscaled wage. Effect: 25 of the 29 are more than 10 % off by February 2024; two of them, already replaced by 17-year-olds, would earn 35,000 and
  23,000 instead of 6,904 and 3,853. All other players are unaffected directly; the references change.
- **D2, star-player wage term. Recommended: defer as an explicit limit.** The game adds 5 % steps for players in season award lists (Van Dijk's reference wage: 250,734
  against 237,672, renewal chance 80 against 85). It needs the season awards, a system that is not reconstructed (S1d / S1e). Star renewals and star wages stay slightly low.
- **D3, T7 (computer clubs' original transfer search). Recommended: one time-boxed attempt at the January shortfall, then close S1b with T7 off and make T7 its own
  milestone.** Cost of splitting: the default transfer model stays, with fewer club-less youngsters than the game (ages 16-19 in February 2024: 76 / 92 / 33 / 19 against
  114 / 170 / 103 / 72).
- **D4, later milestones. Recommended:** management lifecycle to S1d / S1e; save-file handling, restart behaviour and save migration to the host stage before the UI.
- **D5, row 26 (user wake date). Recommended: accept.** Probe 105's values follow the port's rule day by day; the scout-list variant was not observed.

## 4. Deferrable without weakening S1b

Rows 3, 5, 6 remainder, 7, 8, 14, 15, 20, 21, 27, 31; S145-1 (1 January development before the builds) and S145-2 (knockouts of the national tournaments); A1-V2, A1-V3, A1-V4,
T7-A8-1-V1; the objective classes without capture; exchange-player terms in commands 2 / 3. Each stays listed as a limit.
S145-1 is a known order difference in the default simulation: it is small, but it changes the references, so it is best taken together with I1 if the user wants it.

## 5. Acceptance request

1. Sections 1 and 2 done, or moved by a decision in section 3.
2. Full gates on one unchanged tree: main and scouting-off, fresh career with save / resume, IA2 default and retry, agents-on audit; tests reported as
   passed, failed and skipped.
3. The consolidated report: every matrix requirement with status, evidence level (runtime, static, regression only) and confidence; the baseline history with its
   approvals; every explicit limit with its milestone; no claim beyond the captures.
4. Dashboard and handoff updated, then the user's formal approval.
