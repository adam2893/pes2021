# Order of the 1 July and 1 January transitions: game against model (2026-11-19)

Read-only investigation before the `ml_day.cpp` decomposition (engineering audit step 8). No simulation code was changed. Tracks B
(evidence) and C (model comparison). Scratch tools and outputs: `private-reference/remediation/order_investigation/` (`blocks.py`,
`sites.py`, `jan_order.cpp`, `jan_order.txt`, `jul_order.txt`).

Evidence levels used below: **recovered** = read in the executable; **observed** = measured on game dumps or draw logs; **hypothesis**
= consistent with the evidence but not tested.

## 1. A discriminator for "which squad did the renewal see?"

`ComAgent_RenewContracts` (0x140F283B0) recomputes the wage of every player it renews (recovered, FINDINGS 2026-11-14). The model's
wage rule (`renewal.cpp` `wage_of` over `player_value`) depends on the club through its rank byte and tier. For a loanee whose loan
ends on the transition day, the wage the game wrote after the step therefore tells at which club the renewal met him: the borrower
(before the loan return) or the owner (after it).

Controls, on the same dumps:
- renewed players who did not move: the rule gives the game's wage for 3,807 of 3,842 on 1 January (probe 45) and 3,607 of 5,223 on
  1 July (probe 48; the summer has more unmodelled inputs, but no case below depends on that rate);
- loanees who stay on loan and were renewed: the game's wage is the **borrower's** in every case where the two differ (1 January:
  129 borrower only, 0 owner only, 8 both, 7 neither; 1 July: 34, 0, 7, 7). So the renewal prices a player at the club whose squad
  it is walking, and the test discriminates.

## 2. 1 January (probe 45, dump 20 -> edit45_se8)

| Question | Evidence | Level |
|---|---|---|
| Loan returns before renewals? | 122 returnees renewed: game wage equals the owner's only 109, the borrower's only 0, both 10, neither 3 | observed |
| Leavers before or after renewals? | Flagged players are skipped by the renewal in either order; 0 flagged loanees returned that day, so the +0x160 test (the leave writes the team left) has no case | not determinable from these dumps |
| Draw order | probe 45 logged breakpoints only, not every draw | no evidence |

Model (`run_winter_switch`): loan returns, then leavers, then renewals. **The observed part agrees; no correction proposed.** The
leavers' position stays unresolved. Its only effect on others would run through the club plan the tier reads, which is cached at
runtime (FINDINGS 2026-11-14).

## 3. 1 July (probe 48, the day-180 step; dumps 5 -> 6)

### 3.1 The game's order of the drawing parts (observed; 519,009 draws of the step in log order)

| Draws | Part | Evidence |
|---|---|---|
| 0 - 635 | daily blocks (dev sample, condition boost, scout, player events) | sites as in earlier steps |
| 636 - 2,247 | CPU renewals: 1,612 `Below(3)` at 0x140F28759 | recovered site (`ComAgent_RenewContracts`) |
| ~2,248 - 148,662 | CPU agents' player search and transfer planning | FINDINGS 2026-11-13, probable |
| 148,663 - 148,664 | finance season figures, two `Below(21)` (0x14133D717, 0x14133D778) | recovered |
| 148,665 - 161,405 | the season build: `Random_ShuffleTeams` (0x14152CD70) and the fixture filing | recovered sites |
| 161,406 - 516,190 | season development, 354,785 `Below(1000)` at 0x1412DD6E6 | recovered and replayed exactly |
| 516,191 - 518,939 | retiree reset and youth path (`Player_ResetToYouth` 0x141534CC0, `Retirement_YouthPath`) | recovered, replayed |
| 518,940 - 519,008 | about 70 single draws | not identified |

No block of the step draws the 30 June winter retirement flags (no `Below(1000)` site other than the development).

### 3.2 Non-drawing parts (observed)

Loan returns come before the renewals: 124 returnees renewed, game wage equals the owner's only 90, the borrower's only 0, both 11,
neither 23 (controls in section 1). No flagged loanee returned, so the retirement-versus-return order is not tested.

### 3.3 The model's order (`run_season_switch`, then `run_season_build`, then the 1 July window day)

0 renewals (exact rule), 1 loan returns, 2 retirement, 3 development, 4 winter flag roll (draws), 5 fallback renewals (tables
missing only), 6 regens (reset and youth path), 7 switch-day deals, then finance; then the build, with team keys taken before the
switch; then the day-181 window deals.

### 3.4 Confirmed differences

| | Game | Model | Level |
|---|---|---|---|
| D1 | loan returns, then renewals | renewals, then loan returns | observed (section 3.2) |
| D2 | build, then development, then retiree reset and youth path | development and regens before the build | observed (draw log) |
| D3 | CPU transfers right after the renewals, before finance and the build | switch-day deals after development and regens | observed for the search block; the model's deals are a behaviour model, so only their position compares |
| D4 | build keys from the squads after the step's transfers, ratings before development | keys from the squads before the switch | hypothesis: the keys `ml_consistency`'s 1 July build check uses (`build_time_keys`), not tested on its own here |
| D5 | no winter-flag draws on this step | the flag roll draws inside the switch | observed absence; where the game sets the month-1 flags is unresolved |

Not affected: renewals first among the switch's drawing parts (model step 0, game draw 636), and finance before the build (both).

## 4. Proposed corrections (smallest supported by the evidence)

Status (2026-11-19, later): C1 and C2 are applied, with D4 confirmed by the probe 48 cup lists before the build keys moved; between them the
transfer model's 40-player limit was corrected to count players on loan elsewhere. See the three FINDINGS entries of 2026-11-19 after this one.

1. **C1 (D1):** in `run_season_switch`, run the loan returns before the renewals. A move of an existing block. Renewals then see
   returnees at their owners; the renewal draws keep their count rule but follow the new roster order.
2. **C2 (D2, D3, D4):** reorder the 1 July sequence to: loan returns, renewals, switch-day deals, finance, **build** (keys taken from
   the world at that point: post-transfer squads, pre-development ratings), then development, retirement and the regen reset. This
   means splitting `run_season_switch` into a part before the build and a part after it, called by `run_until` around
   `run_season_build`. No algorithm changes, only the order of existing blocks. `run_until`, `ml_consistency`'s switch pairs and the
   season and regen tests would need to follow.
3. **D5:** no change until the place where the game sets the month-1 flags is read. Moving the roll without that evidence would be a
   guess.

Every correction changes the generator stream from the first switch on, so all baselines after 1 July 2021 change. That is an
intentional behaviour change needing its own approval and its own new baseline, kept apart from the step 8 refactor. A suggested
order: do C1 and C2 before step 8 (they move the code step 8 would extract), each with the replay tests (season development, regen,
renewal, the probe 48 build replay in `ml_consistency`) as the fidelity check and the free-run audit only as a regression report.

## 5. Still unresolved

- 1 January: leavers relative to renewals; the static caller of the January loan returns (data references only).
- 1 July: retirement relative to loan returns; the about 70 final draws; where the winter flags are set.
- The FINDINGS 2026-11-13 note that the development's skip set depends on "club membership before the day's transfers" needs
  rechecking against D3 (it may mean the next day's window deals).
