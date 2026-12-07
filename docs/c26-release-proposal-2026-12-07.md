# C26 proposal: OnPlayerLeaves record effects at the season switch (2026-12-07, session 95)

Status: **proposal, not approved, not merged.** C25 and c25off stay the gate baselines. Branch `s94-release-uncond` (cf35157) is
the starting point but is **not** proposed as is (section 4).

## 1. Question

Session 94 found that freeing flagged club-less records at the switch (the game's `TransferManager_OnPlayerLeaves` 0x140F153B0,
reached for every flagged record through `Retirement_PostPlayerLeaves` 0x140FD0F20) is not neutral with the agents off. The work
asked for: per-player attribution of the C25 divergence, the causal chain to the generator divergence at STEP 716, and a C26
proposal if the differences come from the corrected lifecycle rule.

## 2. Evidence, by type

### Static (decompile and assembly)
- `TransferManager_OnPlayerLeaves` frees the record whatever its club: its only early return is an invalid player ref; every other
  path reaches state 4, bit 26 cleared, +0x138 = Date_Invalid, bytes +0x148 and +0x149 cleared, bits 29/30 set by its field rule
  (FINDINGS session 94; our `ml::player_leaves`). The gate in `Retirement_PostPlayerLeaves` is the IccEligible of team slot 0; no
  agent code is on the path. **confirmed** (decompile).
- `Player_ResetToYouth` 0x141534CC0 (session 95, IDA): its direct stores are +0x150 (dword) and +0x154 (word); its Player_SetField
  calls write abilities and field 45 (age). It does not write +0x148 or +0x149. **confirmed** (decompile, one reading). So a regen's
  +0x149 is zero only if something before the reset cleared it.

### Runtime (the game's own dumps; independent of our code)
Probe 47 dump 11 (30 June 2022) against dump 12 (1 July 2022), records whose +0x13C bit 26 flag the game cleared
(`private-reference/t7/release_attr/f149_game.cpp`):

| group (dump 11) | records | f149 > 0 before | f149 > 0 after | bits 29-30 after |
|---|---|---|---|---|
| club, reset to a regen | 649 | 217 | 0 | 0 on 649 |
| club, not reset (left free) | 21 | 20 | 0 | bit 29 only (1) on 21 |
| no club, regen | 143 | 128 | 0 | 0 on 143 |
| no club, not reset | 2 | 2 | 0 | bit 29 only on 2 |

**confirmed** (runtime, one switch, 815 records): the game clears +0x149 on every record it lets go, at a club or not; every regen ends
with bits 29-30 clear; every freed non-regen ends with bit 29 set and bit 30 clear.

Indirect runtime evidence (session 94): from the late-July state the game signs 46 of 53 stale club-less records' regens, which
requires them to have been freed (state 4) first.

## 3. Attribution of the C25 / branch divergence (agents off; `private-reference/t7/release_attr/`)

Our runs: master (C25 code) against the branch, 4-season audit, per-stage and per-step player dumps (`PES_AUDIT_PLAYERS`,
`PES_AUDIT_STEPSTATE`, diagnostics added to `tests/game/audit_core.cpp`; no effect on a run without them).

1. **2021 switch (first change).** The branch frees 138 club-less retire-flagged records. 119 of them carry f149 > 0 in C25; the
   branch zeroes it. The regens built on those records keep f149 in C25 (our regen reset, like the game's, does not touch +0x149),
   so their wage from the wage rule (`finance.cpp` player_value: factor term f149 / 500) differs: 119 wages, every one lower in the
   branch (sum -8,971). No other record and no other field differs at that stage. Observed in the dumps (f149 and wage columns).
2. **2022 switch onwards.** The same per switch (233 records by the 2022 build, 449 by 2024), plus 3 regens per switch that keep
   bit 30 (0x40000000) from `player_leaves` through our regen reset (the mask does not clear bits 29-30). The game's regens have
   bits 29-30 clear (table above): **the branch adds this discrepancy.**
3. **The loan bit.** `player_leaves` clears all three copies of +0x14A bit 0 (`post_draw`, `f14a` bit 0, `f148` bit 16 via
   `set_loan_flag`). The deal path sets and clears the loan bit on `f14a` only (`src/game/ml/player_moves.cpp` lines 148 and 151),
   so `post_draw` (read by the match simulation: +0x14A bit 0 clear = MatchSim_PostMatch draws for the player) goes stale. In C25 at
   2024-08-22: 651 of 667 loan-flagged records have post_draw = 1 and 549 records without the flag have post_draw = 0.
   **Pre-existing C25 defect, independent of the release.** Record 10909 (a regen later loaned) has post_draw 0 in C25 (a stale value
   that happens to agree with its loan flag) and 1 in the branch.
4. **2024-08-22 (step 702).** The draw-bound trace of the step (`t702.tsv`) is equal in length in both runs; at draw 4,863 one
   bound is 100 in C25 and 99 in the branch. The generator state after the step is equal (same draw count), but match outcomes
   differ: the five reg-19 matches 1692-1696 (12 goals in each run, distributed differently), and with them fame (+0x13C bits 6-17)
   of their players. Rec 10909's club plays reg-82 record 1321 that day. Link from rec 10909's post_draw to the bound at draw 4,863:
   **probable** (the only record whose match inputs differ that day; the draw site was not attributed by call site).
5. **2024-09-12 (step 716).** The generator count first differs after the step from 9 to 12 September (reg 24 and reg 134
   matches), downstream of the different results and team states. Not attributed draw by draw.

Finance hashes never differ before the generator does.

## 4. Assessment

- The release itself is game behaviour in both modes (static: confirmed; runtime: f149 815 / 815).
- The branch fixes it only for club-less records. With the agents off our club retirees still keep +0x149 (196 regens per switch
  in our run keep a stale f149, so their wages are too high), and freed records' bits 29-30 do not match the game.
- Part of the observed divergence (step 702 onwards) runs through a separate pre-existing defect (the loan bit copies), not through
  the release.

## 5. Proposed C26 (for approval; nothing merged)

One correction, two separate commits, gates for each:

- **C26a, loan bit consistency (pre-existing defect):** the deal path sets and clears the loan bit through `set_loan_flag`, so
  `post_draw`, `f14a` and `f148` stay one bit. Expected: C25 changes from the first loan (2021 summer) onward. Evidence: probe 42/43
  (+0x14A bit 0 on every loanee) and the match simulation's reading of that bit (`match_day.h` SimPlayer::post_draw).
- **C26b, OnPlayerLeaves record effects for every flagged departure in both modes:** +0x148/+0x149 cleared, state 4, contract and
  loan cleared, as the game does, for club and club-less records; regens end with bits 29-30 clear; freed non-regens with bit 29
  only (the runtime table above; the rule in `player_leaves` that yields 0/2/3 needs re-reading before this is implemented). The
  agents-off post-build decision must then take its departures from the switch report (as the agents-on path does), not from bit 26.

Acceptance for each: build, ctest, standard and idle gates against C25 and c25off with every difference attributed to the commit's
rule (first changed record and field, as above); game-dump checks added as tests (probe 47 dumps 11/12: f149 and bits 29-30 of the
departed records after our switch equal the game's). C25 / c25off remain historical references.

Alternative (smaller): C26a alone now, C26b with T7 promotion. Not recommended: C25 keeps wages that the game's own dumps contradict.

## 6. Unverified / open

- One switch of game dumps (probe 47); other switches not checked.
- The draw site at step 702 draw 4,863 and the step-716 draw count difference are not attributed by call site.
- Bits 29-30 rule for freed non-regens (game: bit 29 only on 23 of 23) does not match our `player_leaves`; source not read.
- `player_leaves` clears f148's day byte but not the separate `days_out` field (harmless at the switch: the regen reset zeroes it).
