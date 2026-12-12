# A7 path U2e: option presence on the user's offers and the counter's bonus option (criteria, 2026-12-12, session 116)

Written before code. Reads: FINDINGS "2026-12-12 session 116", `private-reference/t7/a7/notes.md` "Session 116" (caches
`ida/s116/{win,ps4}`). Builds on U1 (`docs/a7-path-u1-criteria-2026-12-10.md`), U2a / U2c / U2d criteria and probe 101 (session 115).
Baseline C27d / c27doff; T7 off; no promotion.

Static sources: Windows decompile (authority) of the UI submit 0x140B9E680, UserClubTracker_SubmitDraft 0x140F0B060,
UserClubTracker_SubmitReOffer 0x140F0B960, the option pass 0x140F07DB0 (new name UserClubTracker_PruneDraftOptions), the draft source
0x140F01C90, the option clear 0x140EF6A00, the option base constructor 0x140F77460, the option copy 0x140EF89D0 / 0x140EF8BF0, the re-offer
draft builder 0x140F006C0, the offer draft builder 0x140EFEDB0, the renewal creator 0x140EFFCD0 and the player counter draw 0x140F31280
(read in session 113, re-read here for the add branch). PS4: 0x121C440 (twin of 0x140F31280, read: identical add branch and constants)
and 0x1273F70 (twin of 0x140F07DB0, probable by structure, called by 0x1277620 = SubmitReOffer twin). Runtime: probe 101 (committed
option vectors: first offer PC capacity 4 / size 0, TC capacity 1 / size 0, re-offer PC one AppearanceBonus of 40).

## 1. Ordered effects of the game (static, probable unless marked)

### 1.1 Option status and the prune at submit

1. Every contract option (ContractOptionBase 0x140F77460) is created with a 4-byte status member {u16 id = 0xFFFF, byte +2 = 0}.
   The copy (0x140EF89D0 -> 0x140EF8BF0, then the payload copy through vtable +0x50) copies byte +2 and the payload, not the id.
2. Both submits (SubmitDraft 0x140F0B060 for first offers and renewals, SubmitReOffer 0x140F0B960 for re-offers) call 0x140F07DB0 on the
   tracker's pending draft before anything is registered. For each draft contract, for each option in vector order, `drop` starts as
   (byte +2 == 0), then by option kind (vtable +0x70):
   - kinds 0..3 (bonuses: 0 appearance, 1 win, 2 goal, 3 clean sheet): drop also when the payload value (+0) is 0 or the payload player
     (+4) is the invalid squad ref;
   - kind 5 (ResellOption): drop also when payload byte +0xC is 0, the player is invalid, or either team handle (buyer / seller) is
     invalid;
   - kind 6 (BuyOutOption): drop also when the payload value is 0 or the held PlayerContract handle is dead; a dropped BuyOutOption's
     held PlayerContract is collected and later destroyed and erased from the draft;
   - kind 4 and any other kind: drop.
   An option is removed only when `drop` and its status id is 0xFFFF (never registered). Removed options are destroyed; the contract's
   option vector is cleared (capacity kept: probe 101's capacity 4 / size 0 and capacity 1 / size 0) and the kept options are pushed
   back in their order.
3. Nothing in the offer builder (0x140EFEDB0), the re-offer builder (0x140F006C0) or the renewal creator (0x140EFFCD0) writes byte +2.
   The re-offer builder re-creates all four bonus options (copies of the last round's option of that kind, else defaults) and a
   ResellOption (copy or defaults). So byte +2 is set only by the UI editor (not read) or copied from a previous option that had it.
   Probe 101: the first offer's four bonus options and the ResellOption were removed; the re-offer's user-added AppearanceBonus (40)
   was kept (runtime, one run).

Consequence for the user's transfer offers (port scope): a bonus option is present on the committed contract iff the user gave it a
value (value != 0; UI flag implied); a previously present option survives a re-offer unless the user sets it to 0; the default
ResellOption (byte +0xC = 0) is always removed, so `ComAgent_ResellTerm` adds nothing to the club chance.

### 1.2 The counter's bonus option (sub_140F31280, flag != 0; PS4 0x121C440 identical)

1. Candidates in order: (kind 0, renewal chance kind 0), (kind 1, chance kind 1), then (kind 3, chance kind 3) when the player's
   registered position (field 0) <= 3, else (kind 2, chance kind 2). The chances are the renewal option probability functions
   (0x14156BFD0 / 0x141571050 / 0x14156C620 / 0x14156D1D0; ranked inside the user club, the player appended when absent; no draw).
2. The first candidate with the lowest chance is taken (strict comparison; PS4 keeps the earlier on ties too).
3. The contract (the counter copy) has an option of that kind (0x140F21930): the wage draw uses (lo2, hi2). No option of that kind: a
   new option is added (value = max(5, cvtt(float(wage) * c)) with c = 0.002f / 0.003f / 0.004f / 0.004f for kinds 0 / 1 / 2 / 3,
   wage = the offer's wage before the draw, payload player = the contract's, payload byte +12 = 1, status byte +2 = 1) and the wage
   draw uses (lo, hi). Flag 0: no option work, (lo, hi). The draw itself is unchanged (U2c). Constants: Windows .rdata is protected on
   disk; the values are corroborated by the PS4 twin's decompile (0.002f / 0.003f / 0.004f / 0.004f).
4. Payload byte +12 is what `Contract_OptionIsFixed` (0x140EE9560) tests: an option the counter added is fixed. In the player chance
   option term (0x140F7C8C0), an offer without option k against a previous contract whose option k is fixed gives -100000.

### 1.3 Response order, "End negotiations", fee fields (directive items 5-7)

- Order: the port already answers day-step offers by agent list (player before club in probe 101) and submit-time answers in draft order
  (club before player). Documented only; no change.
- "End negotiations" = UserClubTracker_CloseSlot(list 0, index, flag 0) called directly by the UI (probe 101). Its side effects are not
  read in this session (status 2, message 0x10C000E, list-0 clear are the candidates); the port command is deferred to a later session.
  Explicit limitation.
- TeamContract payload +0xC / +0x10: equal in every probe 101 contract; the "first fee" reading of +0xC stays a guess.

## 2. Port changes (behaviour)

1. `Contract::option_fixed` (payload byte +12 of bonus option k); save version 22. Options stay values by kind with 0 = absent (every
   kept option has a non-zero value: the prune for user drafts, max(5, ..) for the counter). Written in a separate state component only
   when any flag is set, so idle and renewal state are unchanged.
2. `prune_draft_options(Contract&)` in `ml/user_offer` (the prune's port scope): bonus options with value 0 are absent (and not fixed);
   a ResellOption is kept only when byte_c != 0. Called on every draft contract in `run_user_offer` and `run_user_reoffer` before
   registration. Shortcut (explicit): the BuyOutOption's UI enable flag is not read, so loan drafts keep their BuyOutOption (path L).
3. The U1 draft PlayerContract keeps four value-0 options before the prune (= the builder); after it, none.
4. `build_counter` player branch: the candidate choice and add as in 1.2 (shared `renewal_option_chance` extracted from
   `create_renewal`; same club, ranking and kind-2 / kind-3 gates; the renewal creator unchanged in behaviour).
5. `option_term`: v == 0 and the previous contract's option k present and fixed -> -100000 (before the -10 case).
6. Renewals: the creator's options are submitted through SubmitDraft in the game, so by 1.1 they would all be removed (byte +2 = 0).
   Static evidence only; the idle audit's renewal state would change (baseline change). Not changed: explicit shortcut comment at the
   renewal registration, FINDINGS discrepancy candidate, runtime check proposed (dump a list-2 renewal contract's option vector).

## 3. Acceptance criteria (tests in `tests/game/user_answer_test.cpp` / `user_offer` coverage)

1. First offer (transfer): the registered PlayerContract has all four options 0 and none fixed; the registered TeamContract has no
   ResellOption. Its club chance has no resell term (equal to t1 + t2 + buy-out term, clamped).
2. Re-offer with one bonus given (40 on kind 0): registered with only that option; a re-offer that keeps it (no options given) still has
   it; a re-offer that sets it to 0 has none.
3. Counter with flag != 0 and the lowest-chance kind absent: the counter holds the new option with the computed value and fixed = true,
   and the wage draw uses (lo, hi); with that kind present on the offer, no option is added and (lo2, hi2) is used. A hand-computed
   case checks the value formula (including the minimum of 5) and the tie rule.
4. Option term: an offer that drops a fixed option of the previous contract gets -100000 (refusal); a non-fixed one -10.
5. Save / load round trip keeps `option_fixed` (version 22); a version-21 save is refused (the house rule: no migration).
6. Probe 100 / 101 tests unchanged in outcome (their answers stay admitted by the port's chances with the logged draws); any expectation
   change is reported with its cause.
7. Gates: full ctest (0 failures, 0 unexpected skips), both five-season audits SAME against C27d / c27doff (no user commands in the idle
   audit; renewals unchanged).
8. Seeds for every cited address (UserClubTracker_PruneDraftOptions 0x140F07DB0, ContractOptionBase_Construct 0x140F77460,
   ContractOption_CopyFlag 0x140EF8BF0, ContractOption_Copy 0x140EF89D0, Contract_ClearWriteOptions 0x140EF6A00, the PS4 twins);
   rebuild_names 0 gaps; FINDINGS, provenance, handoff, `docs/public-progress.json`.
