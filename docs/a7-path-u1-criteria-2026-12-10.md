# A7 item 4, path U1: the user's offer to a CPU club, draft and submit (criteria draft, 2026-12-10, session 107)

Plan: `docs/a7-item4-plan-2026-12-09.md`. User decision (2026-12-10, session 107): path U is staged. **U1** = the offer is built and
submitted (this document); the CPU club's answer is reported as unsupported. **U2** = the answer, probability and counter-offer code
(127 functions, about 8,500 decompile lines; `private-reference/t7/a7/scope_s107.txt`), ported once as a shared module used by path U
and later by the T7 agents. Reading: `private-reference/t7/a7/notes.md` "Session 107" and "Session 99" (commit). Evidence classes stay
apart: **static** (decompile reading), **internal test**, **runtime** (VM capture). Nothing here is runtime-observed. Everything in
section 1 is one IDA reading (static, probable-pending) until corroborated by the assembly or Ghidra where noted.

Status: **fixed** (session 107, after the section-4 reads; FINDINGS "session 107", seeds `db/seeds/a7s107.tsv`). Section 1 is static,
probable where the assembly corroborates it (marked asm), guess otherwise.

## 1. Ordered effects of the game (static)

Entry: the user command dispatcher (`UserClub_DispatchCommand` 0x140EE13C0) with command ids 0xB / 0x13 (transfer, a5 = 0), 0xD (a5 = 1)
and 0xC (a5 = 2); fields +4 player, +12 buyer, +16 seller. The cases run only when the dispatcher's second argument is non-zero. The UI
path `sub_140C77C70` calls the same builder after a UI pre-check (`sub_140EE44E0`, 1,271 lines, not read); `sub_140CC45D0` calls it with
the user club as the buyer and no pre-check in that function.

1. **Draft (sub_140EFEDB0), no draw:**
   - Fee waived (Transfer_FeeWaived) -> no TeamContract.
   - Else a TeamContract: buyer, seller, player, fee at +0xC and +0x10 = sub_140EEDDD0 (section 1.3), loan date +0x14 (a5 = 0: invalid;
     a5 = 1 / 2: Calendar_LoanEndDate 0x14156D830(a5, Calendar_NextContractWindowEnd(today - 1 day)); asm). LoanEndDate: A, B = the
     next event 24 / 25 dates on or after the date; odd n -> the earlier, even n -> the later a year back; then + n >> 1 years (asm).
   - a5 != 0: a BuyOutOption (value = fee without loan - fee with loan) holding a PlayerContract (buyer, player, end, wage, offer value).
   - a5 = 0: a ResellOption {player, buyer, seller} on the TeamContract, then a PlayerContract (buyer, player, end = event 5's date in
     today's season (0x14156CCD0 = the contract_offer rule) plus 0x140EE7740(player, 0) years (state nibble 3: 2; age <= 23: 1, <= 29: 2,
     else 1), wage 0x140EEDD80, offer value Finance_Player_OfferValue under three conditions) with four bonus options (appearance, goal,
     win, clean sheet) holding only the player, value 0.
   - The draft (contract handles in that order) is pushed to the tracker's pending vector.
2. **Submit (sub_140F0B060(tracker, 0)), no draw:** pops the last draft; list = the first contract's verdict (TeamContract: buyer = team
   kind 0 -> list 0, else 1; PlayerContract: invalid buyer -> 1, tracker entry -> 2, fee waived -> 0); each contract registered at the
   station (status 1) and given its own negotiation with one round {kind 1 or 2, today, UserOffer_RoundDeadline(today)}; the negotiations form one
   slot of that list; 0x10C0005 (list 2: 0x10C0006) posted per contract (reported, not posted); list 0: the five-entry table gets
   {player, cap sub_140EEBDC0, flag sub_140EE9800} (sub_140EF4280).
3. **Fee (UserOffer_TransferFee 0x140EEDDD0, asm):** 0 for invalid refs or a waived fee; else trunc(float(Finance_Player_Value) *
   LeagueFeeFactor(buyer)) in float; capped at trunc(0.9f * cap) when cap = UserOffer_FeeCap > 0 and the fee is above it; loan * 0.3
   (a5 = 2) or 0.2 (a5 = 1); * 0.7 when the player is scouted (a slot of `World::scout.records[*].slots`, else the five-entry table's
   flag); * 1.3 on a Date_HasCalendarEvent day (these four in double); capped again; unsigned ceiling 99,999,900.
   Cap (UserOffer_FeeCap 0x140EEBDC0, guess): user-squad player not on loan with a tracker entry -> its asking price; else the five-entry
   table's +8; else nibble != 3 and (record +324 bit 30 or 0x1415717F0) -> Finance_Player_OfferValue; else 0.
   Offer value (asm): single precision; m = (x > 2 ? 2 : max(1, x)) only when 0x141566D30 > 0 and the player is not in the user squad.
3a. **Round deadline (UserOffer_RoundDeadline 0x140F02110):** date + 3 days; when not after Calendar_SeasonEndOf(date) (=
   `DayCalendar::season_of().second`): window open on the date -> at most Calendar_NextContractWindowEnd(date - 1 day) (the walk on
   EditData +0x1789480 > 1 is reported unsupported: 0 in every dump); window closed -> forward day by day to the first day whose
   Calendar_TransferWindowStatus is 2 (bounded at 366 in the port, reported when not found).
4. **CPU answer:** the seller's agent receives the round on its date (status 1 -> ComAgent_SendNegotiation -> ComAgent_AnswerOffer).
   **U2, unsupported in U1.**

## 2. Port design (reuse; no parallel implementation)

- Command entry: `ml::run_user_command` gains the cases 0xB / 0x13 / 0xC / 0xD (the dispatcher's case ids). Command 0x14 stays
  Unsupported (path L).
- Draft and submit in `ml/user_commands.cpp` (or a sibling `ml/user_offer.*` if it grows past one responsibility). Contracts, station,
  rounds and lists reuse `ml/user_tracker.*`; `Contract` gains only the fields the draft writes and a later reader needs (offer value,
  options as typed entries); no layout mirroring.
- Shared rules move, not copy: Transfer_FeeWaived from `scout/club_pass.cpp` to a shared `ml` function used by both; Finance_Player_Value
  (`ml::record_value`), the wage (`ml::setup_player_wage` / 0x140EEDD80 in user_renewal.cpp), LeagueFeeFactor (the existing shortcut, value
  1 on vanilla data, kept as one function).
- The answer is reported: `CommandReport.issues` names "CPU answer (U2) not ported" and the round stays at status 1. No invented answer.
- Persistence: the pending vector is empty after every command (draft and submit run in one call). The five-entry offer table is
  written by a list-0 submit and read by later fees, so it joins the World and the save (save v20, v19 refused, P98-style test).

## 3. Acceptance criteria (fixed, session 107)

- U1-1 (static): done in session 107 except the guess rows (fee cap, offer-value bonus branch, wage 0x140EEDD80, buy-out value): each
  read to probable (asm or a second reading) before its code lands; seeds for every address cited.
- U1-2 (internal test): a scripted transfer offer for a CPU player creates exactly: one slot in list 0 with two negotiations (TeamContract
  then PlayerContract), statuses 1, ids from the station, rounds {kind, today, sub_140F02110(today)}, the fee by section 1.3, the
  PlayerContract's end, wage and offer value, the options; the reported messages; nothing else in the World changes (world diff).
- U1-3 (internal test): fee-waived player -> PlayerContract only, list 0; loans (0xD, 0xC) -> loan date and BuyOutOption values; an
  invalid player or team -> no change; each RNG stream untouched (no draw).
- U1-4 (internal test): the fee rule's branches (cap, loan factors, 0.7, 1.3, ceiling) each by a fixture.
- U1-5 (persistence): a submitted offer survives save / load (P98 pattern) and its round still waits for U2.
- U1-6 (runtime, VM): one captured user offer (station contracts, round dates, fee) matches U1-2 (VM queue row to add; the UI pre-check
  observed at the same time).
- U1-7 (gates): c27c / c27coff SAME (no gate configuration sends a user offer).

## 4. Reads before the criteria were fixed (all done, session 107; notes "U1 reads")

- Finance_Player_OfferValue 0x141566BB0 (and FUN_141566D30), sub_1415717F0, sub_1415717A0 (record field 45 <= 24), league regulations 19 / 80.
- sub_140EEBDC0's lookups: sub_140F02600 (five-entry table), UserClub_SquadHoldsPlayer, the user asking price at the tracker entry.
- sub_140EE9800's PlayerEvent query (sub_140EE6FB0, sub_140BA4BB0, sub_140EE7950) against `ml/player_event.*`.
- Dates: sub_140F02110 (today + 3 with the window rules, EditData +0x1789480 / +0x1789474), the builder's one-day step and window end,
  sub_14156D830, sub_14156CCD0, sub_140EE7740 / 0x140EE7870 / 0x140EE77D0 (a2 = 0 and 1).
- sub_140F41B40 (round kind 2 when the player is in the contract's handle range).
- Whether bonus options carry values in the draft (their constructors' payload defaults).

## 5. Implementation status (session 107, branch `a7-path-u1`)

- Port: `src/game/ml/user_offer.{h,cpp}` (run_user_command routes 0xB / 0x13 / 0xC / 0xD), `UserDeals::offers`, Contract offer terms,
  `Player::f147`; save v20 (v19 refused); state components `user_offer_terms`, `user_offers` (only when set) and `player_147`.
- Five-entry table: layout, init, add (first empty only), find, clears (CloseSlot list 0, PostDeal_B list 0, event-31 day) and
  persistence: FINDINGS "session 107 (continued)".
- UI pre-check 0x140EE44E0: read and classified as UI-side eligibility (presentation codes and messages); the dispatcher does not run
  it, so the command path does not either. Its rule list is in the notes for the UI stage.
- Tests (`tests/game/user_offer_test.cpp`, needs PES_DATA / PES_PRIVATE): U1-2 on the probe 98 Davies vector (runtime capture, equal);
  repeated offers; table capacity; close-slot and event-31 clears; scouted vs unscouted (x 0.7); fee waived (PlayerContract only; a waived
  loan submits nothing); loans 0xC / 0xD (loan date, buy-out value, buy-out contract end); invalid and unsupported commands change
  nothing; deadline window boundaries (open, capped at the window end, closed -> first status-2 day); the x 1.3 day; no generator draw;
  save / resume equal, then the tracker's date-B rule.
- U1-1 done (all rows probable or better except the 0x140EE3CE0 first lookup, noted as a shortcut). U1-5 done (save / load test). U1-6
  staged: `docs/a7-u1-probe100-plan-2026-12-10.md`. U1-7: gates below (handoff).
