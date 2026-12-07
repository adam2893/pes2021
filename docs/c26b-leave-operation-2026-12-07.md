# C26b: the complete leave operation (session 96, 2026-12-07) — awaiting baseline approval

Track C (port correction). Branch `c26b-leave` (e584755 + report), on master 04af897 (C26do + f149). Static basis:
`private-reference/c26b/notes.md`, FINDINGS session 95. Nothing merged.

## What changed (and what did not)

Three parts, kept apart for attribution:

1. **Fields the leave operation clears (executable, TransferManager_OnPlayerLeaves 0x140F153B0, decompile):** `player_leaves` now also
   applies the development-phase step (+0x150: 1..2 -> 0, 18 -> 13). Already ported before C26b: state 4, bits 25-26, the bits 29-30
   rule, +0x149, contract, loan bit, loan end, +0x160 = the club left; days out since C26do. Not modelled (no World field): dword
   +0x158 and +0x140 bits 30-31.
2. **Who goes through it (executable):** every flagged summer departure in **both** agent modes, club-less flagged records included
   (Retirement_PostPlayerLeaves posts for every flagged record; its gate is the user club's IccEligible for a club-less one), and every
   winter leaver (was an inline partial copy that set no countdown). Before, with agents off, the summer departures only removed the
   player from the squad.
3. **Fields the youth step changes afterwards (the countdown, executable):** the summer decision runs Retirement_YouthPath 0x140FD1A30's
   two loops: lower every non-zero bits 29-30 count on every state-4 record, then reset every state-4 record whose count is 0. The
   signing reset (Player_SetSigningF13cAndTeam) clears bits 29-30. **Removed:** the fitted Below(1000) < 32 "left as free" draw, the
   rule "every flagged record retires", and the rule "every club-less state-4 record retires".

Not changed: the state-3 overage youth rule (age >= 20 retires; their leave goes through FUN_140F17080, not ported), the
synthetic-world age model, the youth intake, placement and regen reset.

## Acceptance criteria (written before the code) and results

Per-record test `c26b_release` (probe 47 dump 11 -> 12, the end state only; agents off and on):

| criterion | agents off | agents on |
|---|---|---|
| game's released set 815 = 792 regens + 23 unreplaced | 815 / 792 / 23 | same |
| regen status equal to the game | 815 / 815 | 815 / 815 |
| our regens with count 0 | 792 / 792 | 792 / 792 |
| unreplaced: state 4, count, f149, days out, contract, loan bit, phase all equal | 23 / 23 | 23 / 23 |
| resets outside the set (earlier state-4 records, overage youth) | 24 / 24 | 24 / 24 |

The last row was first 18 / 24: loop 2 must take the records loop 1 brought to 0 (a count-1 record from the previous year). That was
fixed, and the row was then added as a regression check.

Fields seen only in the dump (not read in the executable, not asserted): none of the seven compared fields; the regens' placement
draws (Below(10), contract Below(3), free state Below(2)) are the game's rule but not its generator state.

## Tests whose expectations changed (attribution)

- `ml_deals`: the departure count now compares with the game's full released set (815 = 670 at a club + 145 without; dump 12), not
  only the club players (670). Game evidence, C26b scope.
- `sale_value_test` (a measured guard, not a target): 302 -> 303 equal, 228 / 184 -> 233 / 185 unmoved. The switch's draw sequence
  changed (fitted draws removed, club-less departures added), so our development draws fall on other players; no value-rule change.

## Gates (2026-12-07): s96c26b vs c26do, s96c26boff vs c26dooff

ctest 133 / 133 each; audits exit 0. Every audit output differs. First divergence STEP 50, 2021-07-01, the first season switch.

| switch metric (standard audit, both modes identical) | c26do | C26b | game |
|---|---|---|---|
| 2021 left as free | 13 | 20 | probe 42: 20 of 628 |
| 2021 retired / regens placed | 762 / 476 | 755 / 505 | |
| 2022 left as free | 22 | 26 | probe 47: 23 (our world has diverged by then) |
| 2022 retired / regens placed | 815 / 541 | 823 / 547 | |

Downstream: about 2,800 metric lines differ per audit, from the changed squads after the first switch. They are not attributed
individually, which follows the C26a decision. Invariant families: the standard audit **loses** `club_roster_below_18` (both modes),
and nothing is added. The idle audits keep the same general families. Only the per-competition entries of the known idle-user-club
shortfall (`reg_N_*_side_below_11`) move to other competitions.

## Unverified / residual

- The state-3 overage youth leave (FUN_140F17080) is not ported; those records still retire by the age rule.
- dword +0x158 and +0x140 bits 30-31 are not modelled.
- The winter club-less gate (user club IccEligible == 0) is the summer reading of the same function applied to argument 0. The winter
  switch has no per-record game check in this change.
- Proposed references: c26b / c26boff = the s96c26b / s96c26boff files, with a reproduction run before promotion.
- T7: results must be re-established on the corrected baseline after approval.
