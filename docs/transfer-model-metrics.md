# CPU transfers: the game's observed distributions (targets for the behavioural model)

Track C. Aggregates only, measured from the game's own EditData dumps with `src/tools/transfer_metrics.cpp` (library `src/game/ml/transfer_metrics.{h,cpp}`, which the model's test uses too, so game and model are measured the same way). No names, no records. Label `confirmed` = a count read from dumps; model parameters fitted to them are `probable`.

Run (paths relative to `PES_PRIVATE`; a dump pair gives one interval, `daily:label:d1:d2:...` one row per day):

    PES_DATA=... PES_PRIVATE=... build/transfer_metrics sum21.july:probe42/edit42_8.bin:probe42/edit42_39.bin \
        win21.jan:probe45/edit45_20.bin:probe45/edit45_se8.bin ...

A record that moves is classified from the two dumps: permanent (club to club, no loan), new loan (loan end set, new or changed), loan return (loan end cleared, back at the club in the loan-owner field), free signing (no club to a club, record not reset), release (club to none), regen (age fell: a retiree's record reset to age 16; "at a club" if rostered after). Rating gaps use the registered-position rating of the player after, and the team rating (top-eleven average, `Team_GetRatingValue` type 6) of the buyer before.

**Lineage caveat.** Probe 43 (2 August to 26 September 2021) is a different playthrough from probe 42 (30 June to 1 August 2021): 968 club changes between 42's last dump (1 August) and 43's first (2 August), against 7 to 70 a day inside one lineage. The audit report's "1,794 club changes (527 new loans)" for summer 2021 compares across the two and is not a single window; below, 2021 is the sum of 42's July and 43's August and September (no overlap in dates). 47 to 49 (2022) are one lineage (about 25 changes a day over the 12 days between 47's last and 49's first dump).

## Moves per window (confirmed, counts)

The free-signing column counts from the game's 1 July dump (after the switch); a record reset at the switch and signed later is a regen (the metric tool's `reset_at_club`), not a free signing. From 30 June to 26 September the same pair of dumps gives 64 free signings and 690 regens at a club.

| window (game dumps) | permanent | new loans | loan returns | free signings | released to free | regens (at club / all) |
|---|---|---|---|---|---|---|
| 2021 switch, 30 Jun to 1 Jul (42) | 28 | 6 | 396 | 9 | 20 | 465 / 758 |
| 2021 July, 1 Jul to 1 Aug (42) | 487 | 238 | 0 | 159 | 0 | 0 |
| 2021 August and September, 2 Aug to 26 Sep (43) | 542 | 345 | 0 | 86 | 151 (1 Sep expiry) | 0 |
| **2021 summer total** | **1,057** | **589** | **396** | **254** | **171** | **758** |
| 2022 switch, 30 Jun to 1 Jul (47) | 31 | 7 | 404 | 11 | 21 | 496 / 816 |
| 2022 30 Jun to 21 Sep (47, 49) | 1,134 | 427 | 404 | 390 | 92 | 816 |
| 1 January step, 30 Dec to 1 Jan (45) | 16 | 7 | 477 | 7 | 566 (winter flag) | 0 |
| 1 Jan to 21 Feb 2022 (45, 46) | 193 | 192 | 0 | 0 | 62 | 474 / 581 |

Notes (confirmed unless stated): the 1 January step is mostly loan returns (477 of the 478 loans ending 31 December); the other changes between 1 January and 21 February happen after the three dumps of 1 January (se8, se9, se15 are identical in club membership), so their dates are not known (the model puts them on 1 February, a guess). The 581 regens between 1 January and 21 February are the winter retirements: the 566 players released on 1 January are the pool the game retires and replaces (474 of the new records are placed at a club); the model has no such step (see "free pool"). Mean per-day deals in July 2021 (probe 42): permanent 5 to 14 a day for the first 16 days, 26 to 40 near the end of the month; loans 2 to 17; free signings from 10 July, 4 to 19 a day. August 2021 (probe 43): permanent 25 falling to 9, loans 12 falling to 5, free signings 7 falling to 0; nothing from 1 September except the release of 151 expired contracts. 2022 is front-loaded: 297 permanent moves in 1 to 14 July.

## Who buys and what (summer, 2021 and 2022 windows pooled)

| metric | permanent | new loans | free signings |
|---|---|---|---|
| age under 21 / 21 to 24 / 25 to 29 / 30 plus (July 2021) | 130 / 177 / 105 / 75 | 79 / 97 / 52 / 10 | 150 / 6 / 2 / 1 |
| age mix August and September 2021 | 90 / 218 / 147 / 87 | 117 / 137 / 64 / 27 | 65 / 10 / 8 / 3 |
| player rating minus buyer team rating, p10 / p50 / p90 | -12 / -7 / -2 | -10 / -7 / -2 | -16 / -10 / -7 (July), -13 / -8 / -1 later |
| buyer team rating minus seller team rating, p50 | 0 | -2 (loans go to lower-rated clubs) | none |
| distinct buyers / sellers (July 2021) | 268 / 288 | 178 / 171 | 103 / none |

Free signings are mostly the age-16 records the switch left free (the 3 % of retirees not placed, FINDINGS 2026-11-15); the free players aged 25 plus (about 1,000 in the pool, median rating 67) are almost never signed (3 of 159 aged 25 or more in July 2021).

Buyer tier (club record +0x63C bits 5 to 8; 0 = no tier, 1 = the largest squads), deals per club in July 2021: permanent 0.7 / 1.5 / 1.8 / 2.1 / 1.2 / 1.8 / 1.3 / 1.0 / 0.8 / 0.6 / 0.5 for tiers 0 to 10; loans 0.1 / 0 / 0.25 / 0.7 / 0.2 / 0.65 / 0.3 / 0.5 / 0.5 / 0.7 / 0.4. Clubs per tier: 71, 6, 8, 13, 16, 40, 41, 70, 118, 85, 54 (522 in all).

## Squad sizes and composition (confirmed)

| | 30 Jun 2021 | 1 Aug 2021 | 26 Sep 2021 | 21 Feb 2022 | 21 Sep 2022 |
|---|---|---|---|---|---|
| competing clubs | 522 | 518 | 521 | 521 | 520 |
| squad size min / p10 / median / p90 / max | 18 / 24 / 29 / 35 / 39 | 19 / 23 / 29 / 35 / 40 | 20 / 24 / 28 / 34 / 40 | 20 / 24 / 28 / 35 / 40 | 20 / 24 / 29 / 34 / 40 |
| clubs under 18 / under 23 / over 34 | 0 / 23 / 71 | 0 / 25 / 76 | 0 / 17 / 51 | 0 / 15 / 54 | 0 / 20 / 44 |
| clubs with no goalkeeper / under 3 | 0 / 92 | 0 / 66 | 0 / 80 | 0 / 60 | 0 / 68 |
| clubs under 4 defenders / 5 midfielders / 3 forwards | 0 / 0 / 0 | 0 / 0 / 1 | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 |
| median goalkeepers / defenders / midfielders / forwards | 3 / 9 / 9 / 7 | same | same | same | 3 / 9 / 9 / 6 |
| free pool (not youth) | 1,187 | 1,181 | 1,212 | 1,358 | 1,211 |
| free pool age under 21 / 21 to 24 / 25 to 29 / 30 plus | 66 / 150 / 450 / 521 | 195 / 144 / 414 / 428 | 118 / 234 / 419 / 441 | 202 / 238 / 385 / 533 | 214 / 221 / 356 / 420 |
| players on loan | 565 | 407 | 773 | 505 | 526 |

Median squad size by club tier (30 Jun 2021): tier 0 26; 1 34; 2 33; 3 35; 4 33; 5 32; 6 32; 7 30; 8 28; 9 27; 10 29. The pool stays near 1,200 to 1,400 all year (1,771 on 1 January after the winter releases) and its free players are mostly 25 plus with a median rating of 66 to 67 (p90 74 to 75).

## Which rules are the game's and which are ours

Game-evidenced (probable: read from decompiles, FINDINGS 2026-11-14 and 2026-11-15, db/seeds/transfer_search1.tsv; consistent with the table above):
- A squad under 18 gets a total quota of 18 minus its size (`PlayerSearch_Quota_FillSquadTo18` 0x140FB2870). Dumps: no club under 18 at any date.
- `ComAgent_TopUpPositions` (0x140FB28A0) counts the squad by registered position (0 goalkeeper, 1 to 3 defenders, 4 to 8 midfielders, 9 to 12 forwards): no goalkeeper adds a quota of 1; under 4 defenders, 5 midfielders or 3 forwards adds one quota unit per missing player at a position drawn in the group. Dumps: 0 clubs without a goalkeeper, 0 under 4 defenders, at most 1 under 5 midfielders or 3 forwards.
- `PlayerSearch_Quota_GoalkeeperMin3` (0x140FB2AF0, guess that the list is the goalkeepers): the dumps show 60 to 92 clubs under 3 goalkeepers, so it is no hard floor.
- Rating windows of the search are relative to the club's starters (average plus or minus 3, weakest starter minus 5 or 10) or to a tier band; the club plan's tier (+4) is in the club record. The dumps agree: signings are depth players, median 7 below the buyer's team rating.
- Deals are spread over the transfer window: 504 deals on the switch day, then 7 to 70 a day (FINDINGS 2026-11-07, probe 42).

Ours (calibrated to the dumps above, not read from the game): the target squad size by tier; which clubs buy (tier weights, deficit first); who may sell (size above the tier's target minus 5 and above 20, group minimums kept); free signings choose from the pool by rating and age; the per-day counts; loan end months; the winter window on 1 February.

Fees are not visible in any dump (only the user's budget moves), so the model has no fees.

## Winter window, probe 51 (season 2 lineage, 29 August 2022 to 24 February 2023; `src/tools/analysis/winter51.py`)

Ground truth: `MLTransfer_Player_AddToTeam` / `RemoveFromTeam` records with the ML date, the `TransferManager_HandleMessage` ids, and 12 dumps (19 December 2022; 1, 2, 8, 15, 22, 29 January; 1, 4, 11, 16, 24 February 2023). Kinds from the move record (source and destination club) and the dump after the move (loan end set and the parent is the seller = loan; no source club and the record's age fell to 16 = regen). A signed record is at its destination club in the next dump: 1,100 of 1,100 (confirmed). Counts (confirmed):

| ML day | messages | adds by kind |
|---|---|---|
| 31 Dec 2022 | 324 x 0x10C000D (moves) + 531 x 0x10C0010 (leaves) | 324 loan returns |
| 1 Jan 2023 | 462 x 0x10C0007 | 443 with no source club, 14 permanent, 5 loans |
| 2 to 31 Jan | 8 to 32 x 0x10C0007 a day | 244 permanent, 205 loans, 72 free signings (from 7 January; none on 30 and 31 January) |
| 31 Jan | 41 x 0x10C000F (contract expired) | |
| after 31 Jan | nothing (one message on 21 February) | |
| 31 Aug 2022 | 96 x 0x10C0007 + 70 x 0x10C000F | 71 permanent, 20 loans, 5 free |

What the messages are (probable, from where they fall): 0x10C000D is a loan return (31 December: 324 loans ending that day), 0x10C0010 is `Retirement_PostPlayerLeaves` for the flagged players (531 on 31 December, the same set of 546 records the dumps show reset to age 16 between 19 December and 1 January), 0x10C000F is `TransferManager_OnContractExpired`, the contract expiry on the last day of the window (31 January for month-1 contracts, 31 August for month-8). The winter window is daily from 1 to 31 January; there is no 1 February batch.

The 531 leavers are reset in place the same day: 384 stay at their club (72 percent), 35 go to another club, 104 are free (states 1 and 2), 8 are not reset; the placements are the 443 deals of 1 January with no source club (the dump of 1 January has 8 free records in state 4, 22 on 19 December; the 586 state-4 records of probe 45's mid-step dump `se8` are this same step caught half way). Per-day counts of January 2 to 31 are printed by the script as the arrays the model uses.

Follow-ups on probe 51 (2026-11-18):
- Contract expiry: the 41 players of the 0x10C000F messages dated 31 January 2023 all hold a month-1 contract in the 29 January dump (43 club players had one ending 2023-01) and are clubless with the contract cleared in the dump of 1 February (1 still at a club): the message date is the day processed and the next dump is the state after it, so the removal is the step 31 January to 1 February, the model's month-turn step (same for 31 August and the dump of 1 September in probe 43).
- Contract months: club players with a month-1 contract (31 January) are about 40 percent of all, stable: 6,356 on 30 June 2021, 6,319 in July 2022, 6,442 on 1 January 2023. New contracts follow the club's calendar: movers 147 of 487 permanent, 75 of 238 loans, 64 of 159 free signings (July and August 2021) have month 1; the regens placed at a club 30 of 496 on 1 July 2022 and 406 of 435 on 1 January 2023 (contract years 2024 to 2026 = year + 1 + Below(3), 118 / 147 / 141). The winter flags (about 560 a year: 562 in July 2021, 531 in July 2022) are rolled on that population.
- The 96 deals dated 31 August 2022 are not a deadline day: the log holds six passes of MatchSim_RunDay on that date (the DAY lines repeat day 242 five times; the 25 deals of the pass before and the 23, 14, 8, 11 and 15 of the five repeats, each about a normal day's 15), so the daily deal step runs once per RunDay pass, not once per date. Probe 43 (2021) has one pass a day and no deals on 31 August. The January 2023 log has one pass per day. Not modelled.
