# Proposal: renewal option prune correction and baseline C27e (2026-12-12, session 118; awaiting user approval)

Branch `a7-renewal-prune` (686a66f, on master c4b2ab6). Not merged, not promoted.

## Change
`create_renewal` still draws the four bonus options (the generator use is unchanged), but the registered renewal PlayerContract holds
none: the game submits the creator's draft through `UserClubTracker_SubmitDraft`, whose `UserClubTracker_PruneDraftOptions`
(0x140F07DB0) removes every never-registered option whose status byte +2 is clear; the creator never sets that byte (static, U2e
criteria 2.6). Evidence: probe 102 (VM, one user-played run, 1 January 2023): four renewal PlayerContracts created by the daily step,
0 options each after the submit (`private-reference/probe102/`, notes "Session 117"). Before: the port kept the creator's options
(`shortcut:` comment removed in `user_renewal.cpp`).

## Gates (one set at a time, vs C27d / c27doff; `private-reference/remediation/gates_s119rp{,off}.out`)
- s119rp vs c27d: build, ctest 143/143 (0 skipped), METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG SAME; IDLE STATE differs.
- s119rpoff vs c27doff: the same, IDLE STATE differs.

## Every difference explained
- c27d idle run: components `user_station` and `all` (the roll-up of every component) differ at 12 checkpoints, earliest S2022.feb;
  no other component differs at any checkpoint.
- c27doff idle run: `user_station` and `all` at 16 checkpoints, earliest S2021.feb; nothing else.
- Earliest divergence: the first checkpoint after the first automatic renewal requests (1 January of the run's first renewal year) in
  each run. Cause: `user_station` hashes the station's contracts including the option values; the registered renewal contracts now
  hold zeros. Nothing in the idle path reads them (the automatic acceptance writes end and wage only; the options feed the
  acceptance chances only for answers to the user's own offers, `accept_chance.cpp`), so no draw, metric, log line or other state
  changes: the step traces are identical.
- The standard (agents-on user) audits change nothing: no renewal contract holds options there either way at the hashed checkpoints
  (STATE SAME).

## Proposal
Promote as C27e: references = the s119rp / s119rpoff runs (state5i_s119rp*.tsv and the unchanged METRICS / LOG / STEPS files), gates.sh
default c27e with c27eoff as the scouting-off reference; C27d / c27doff stay historical. Then merge `a7-renewal-prune`, post-merge gates
vs c27e / c27eoff, REFERENCE_PROVENANCE entry, FINDINGS, handoff. Fidelity: behavioural, static rule with outcome agreement on one
captured run (probe 102), not universal.
