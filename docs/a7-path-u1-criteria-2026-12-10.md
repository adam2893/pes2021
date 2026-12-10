# A7 item 4, path U1: the user's offer to a CPU club, draft and submit (criteria draft, 2026-12-10, session 107)

Plan: `docs/a7-item4-plan-2026-12-09.md`. User decision (2026-12-10, session 107): path U is staged. **U1** = the offer is built and
submitted (this document); the CPU club's answer is reported as unsupported. **U2** = the answer, probability and counter-offer code
(127 functions, about 8,500 decompile lines; `private-reference/t7/a7/scope_s107.txt`), ported once as a shared module used by path U
and later by the T7 agents. Reading: `private-reference/t7/a7/notes.md` "Session 107" and "Session 99" (commit). Evidence classes stay
apart: **static** (decompile reading), **internal test**, **runtime** (VM capture). Nothing here is runtime-observed. Everything in
section 1 is one IDA reading (static, probable-pending) until corroborated by the assembly or Ghidra where noted.

Status: **draft**. Section 4 lists the reads that must be done before the criteria are fixed and code starts.

## 1. Ordered effects of the game (static)

Entry: the user command dispatcher (`UserClub_DispatchCommand` 0x140EE13C0) with command ids 0xB / 0x13 (transfer, a5 = 0), 0xD (a5 = 1)
and 0xC (a5 = 2); fields +4 player, +12 buyer, +16 seller. The cases run only when the dispatcher's second argument is non-zero. The UI
path `sub_140C77C70` calls the same builder after a UI pre-check (`sub_140EE44E0`, 1,271 lines, not read); `sub_140CC45D0` calls it with
the user club as the buyer and no pre-check in that function.

1. **Draft (sub_140EFEDB0), no draw:**
   - Fee waived (Transfer_FeeWaived) -> no TeamContract.
   - Else a TeamContract: buyer, seller, player, fee at +0xC and +0x10 = sub_140EEDDD0 (section 1.3), loan date +0x14 (a5 = 0: invalid;
     a5 = 1 / 2: sub_14156D830(a5, window end after tomorrow)).
   - a5 != 0: a BuyOutOption (value = fee without loan - fee with loan) holding a PlayerContract (buyer, player, end, wage, offer value).
   - a5 = 0: a ResellOption {player, buyer, seller} on the TeamContract, then a PlayerContract (buyer, player, end from the season's
     event-5 date plus the preferred years, wage 0x140EEDD80, offer value under three conditions) with four bonus options (appearance,
     goal, win, clean sheet) holding only the player.
   - The draft (contract handles in that order) is pushed to the tracker's pending vector.
2. **Submit (sub_140F0B060(tracker, 0)), no draw:** pops the last draft; list = the first contract's verdict (TeamContract: buyer = team
   kind 0 -> list 0, else 1; PlayerContract: invalid buyer -> 1, tracker entry -> 2, fee waived -> 0); each contract registered at the
   station (status 1) and given its own negotiation with one round {kind 1 or 2, today, sub_140F02110(today)}; the negotiations form one
   slot of that list; 0x10C0005 (list 2: 0x10C0006) posted per contract (reported, not posted); list 0: the five-entry table gets
   {player, cap sub_140EEBDC0, flag sub_140EE9800} (sub_140EF4280).
3. **Fee (sub_140EEDDD0):** 0 for invalid refs or a waived fee; else trunc(float(Finance_Player_Value) * LeagueFeeFactor(buyer)); capped
   at trunc(0.9f * cap) when cap = sub_140EEBDC0 > 0 and the fee is above it; loan * 0.3 (a5 = 2) or 0.2 (a5 = 1); * 0.7 when
   sub_140EE9800; * 1.3 on a day with calendar event 5 or 8; capped again; at most 99,999,900.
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
- Persistence: the pending vector is empty after every command (draft and submit run in one call), so no save change unless the
  five-entry table is added (then save v20, v19 refused, with a P98-style test).

## 3. Acceptance criteria (to be fixed after section 4)

- U1-1 (static): every function in section 1 read to probable, Hex-Rays dropped arguments checked in the assembly (Calendar_NextContractWindowEnd
  in the builder, sub_140F7CD30 is U2), seeds for each address cited.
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

## 4. Reads before the criteria are fixed

- Finance_Player_OfferValue 0x141566BB0 (and FUN_141566D30), sub_1415717F0, sub_1415717A0 (record field 45 <= 24), league regulations 19 / 80.
- sub_140EEBDC0's lookups: sub_140F02600 (five-entry table), UserClub_SquadHoldsPlayer, the user asking price at the tracker entry.
- sub_140EE9800's PlayerEvent query (sub_140EE6FB0, sub_140BA4BB0, sub_140EE7950) against `ml/player_event.*`.
- Dates: sub_140F02110 (today + 3 with the window rules, EditData +0x1789480 / +0x1789474), the builder's one-day step and window end,
  sub_14156D830, sub_14156CCD0, sub_140EE7740 / 0x140EE7870 / 0x140EE77D0 (a2 = 0 and 1).
- sub_140F41B40 (round kind 2 when the player is in the contract's handle range).
- Whether bonus options carry values in the draft (their constructors' payload defaults).
