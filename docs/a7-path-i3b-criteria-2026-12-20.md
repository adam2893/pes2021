# A7 I3b: the incoming offer's PlayerContract and the accepted incoming offer (criteria, session 138, 2026-12-20)

Queue item 1 of the session 138 handoff (runtime programme approved 2026-12-20; S1b acceptance paused). Written before code.
Evidence: probe 104 run 3 (`private-reference/t7/i3b/notes.md` "Probe 104 run 3"; FINDINGS "Session 137"), Windows IDA decompiles of
the pinned 1.01.00 exe and PS4 EBOOT pseudocode (enriched reference, read-only). Readings: `private-reference/t7/i3b/notes.md`
"Session 138".

## 1. Readings (static, probable unless stated)

1. **ComAgent_RoundDeadline 0x140F93B00** (seed): date invalid -> today; a day with calendar event 5 or 8 -> that day; else
   ComAgent_RoundUsesWindowEnd(agent, round kind, contract) ? Calendar_NextContractWindowEnd(date) : date.
2. **ComAgent_RoundUsesWindowEnd 0x140F93DA0** (decompile; PS4 twin 0x1226570, same branches): 0 outside game kinds 9 / 10. Round kind 1:
   contract kind (vtable +0x50) 1 (TeamContract) -> the kind-9 component's vtable +0x58 on the TeamContract's seller; kind 0
   (PlayerContract) -> a test only in game kind 10, so 0 in Master League. Round kind 2: vtable +0x58 on the contract's buyer. Other
   round kinds: 0. The vtable +0x58 answer is taken as "the team is the user club": it fits every observation (probe 101 / 104: incoming
   TC kind 1, seller user, due at the window end; probes 96 / 97 / 100: kind-2 answers to the user club as buyer, due at the window end;
   probe 104: the incoming PC's kind-2 round, buyer a CPU club, due the same day). The function body behind +0x58 is not read.
3. **ComAgent_OnRoundKind1 0x140F95DB0** (decompile): contract kind 0 / 1 only; last contract status 1, 2 or 4: the round's date B ==
   today ? ComAgent_SendNegotiation(agent, kind, neg, 0) : park in agent list `kind`; status 3: EvaluateNegotiation (list 4) and, when
   it collects anything, ComAgent_ProcessDeal.
4. **ComAgent_AnswerOffer 0x140F2E780** (decompile; PS4 0x1218810): Offer_Check -> 2; AnswerAgreesNibble3 -> 3; ComAgent_AnswerGuard ->
   3; rounds limit -> 2; else ComAgent_AcceptChance and one Below(100).
5. **ComAgent_AnswerGuard 0x140F2D830** (decompile; PS4 twin 0x12169F0, same order: agent flag, user-buyer nibble, list scan): agent
   +0xAE8 == 2 -> yes; buyer = user club and nibble 3 / 6 -> yes; answer kind <= 1 and a PlayerContract -> the user tracker list
   (k == 0 ? 1 : 0) slots whose round TeamContract passes **TeamContract_HasPlayer 0x140F41B40** (PS4 twin 0x12ABEE0): the TeamContract
   payload's +0x18 ref vector only (the exchange players; the deal's own player at payload +4 is not compared). The generator's
   TeamContract (sub_140F2A2B0) leaves that vector empty, so the incoming PC never passes the guard.
6. **The generator's queue flag** (table 0x1427F5D00 byte +0x20, read from the pinned exe, 22 rows): 0 for types 0..20, 1 for type 21.
   FlushDeals copies it to agent +0xAE8, so the +0xAE8 == 2 branch never applies to player-event offers.
7. Consequence: ComAgent_FlushDeals posts the TeamContract (kind 1, due at the window end: parked, as before) and then the PlayerContract
   (kind 1, due **today**) -> OnRoundKind1 -> SendNegotiation -> AnswerOffer: Offer_Check (user branch), nibble 3, the guard (fails),
   then one Below(100) against the player's accept chance. Answer 3 -> PostNegotiationToStation(3): status 3, round {PC, kind 2, today,
   RoundDeadline(kind 2, PC) = today}. This is probe 104's state for all 11 offers (PC status 3 from the offer day, rounds kind 1 and kind 2
   both dated the offer day; the TC status 1, round B = window end).
8. **The posted kind-2 PC round** reaches the user receiver sub_140FAB0D0 (kind 2 PlayerContract -> list 0) and AddNegotiation list 0:
   the buyer is not the user club and no list-0 TeamContract lists the player: nothing is added (the port's add_negotiation gives the same
   NoSlot). The CPU side: RunDealStep (kind 2, status 3) -> ProcessDeal: the TeamContract is at status 1, so nothing happens.
9. **The user's accept** (dispatcher case 2, ported): TC status 3, activation date, CommitAnswer, round {TC, kind 2, today, today + 1},
   0x10C0005 -> ComAgent_RunDealStep (kind 2, status 3, no collected status-2 negotiation of another subject) -> ComAgent_ProcessDeal
   0x140F92090 (PS4 0x122A210): EvaluateNegotiation over list 4 collects the group (the TC and its PC); every collected negotiation with a
   live last contract must be at status 3 (else nothing); negotiation word +0 == 0 -> **ComAgent_PostDeal_B 0x140F92850**: each part's
   last contract status 4; the deal date = the TeamContract's status date when valid (the activation date), else today; a BuyOut option
   on any part posts 0x10C0009 instead of 0x10C0007; every part's status date = the deal date; then ProcessDeal purges each posted
   negotiation from the agent lists. TransferManager_ExecuteDealList: Mode0 now when the deal date is today or earlier, else the mode-0
   queue (probe 103 V6 / probe 104: van Dijk accepted 29/8, status date 30/8, Mode0 on 30/8).

## 2. Port changes

- `round_deadline(w, today, round kind, contract)`: RoundDeadline with reading 2's Master League rule (one shared function).
  `answer_round_deadline` stays the kind-2 / user-buyer case; ComAgent_PostNegotiationToStation (`post`) uses `round_deadline` for the
  round it appends (unchanged result for every existing producer: user-buyer kind-2 rounds and kind-1 rounds on a TeamContract the user sells).
- `post_incoming_offer` (FlushDeals' post of a user-seller deal): the TeamContract round B = `round_deadline(kind 1, TC)` (the window end,
  as before); the PlayerContract round B = `round_deadline(kind 1, PC)` = today; after the posts the PC's round goes through the shared
  `deliver_negotiation` (answered at once). Needs the tables and the day's generator (signature change; callers pass them).
- `answer_offer`: the incoming PlayerContract (buyer a CPU club, the player a held record of the user club) is covered with the
  existing steps (Offer_Check user branch, nibble 3, AnswerGuard, rounds limit, `player_accept_chance`, one Below(100)).
- `send`: the incoming PC answered 3 is posted (reading 7), then the CPU's ProcessDeal runs (nothing: TC status 1). Answered 1 (counter)
  or 2 (refusal): **fail closed** after the draw (the follow-on CPU handling, OnCounterOffer / the player's counter to the buyer, is not
  read): `first_unsupported`, nothing posted.
- New shared `agent_process_deal` (RunDealStep's status-3 branch -> ProcessDeal -> ComAgent_PostDeal_B -> ExecuteDealList mode 0, the
  existing `execute_deal` / `queued` / `run_due_user_deals`), called by `run_accept_offer` for each answered list-1 negotiation instead
  of marking `first_unsupported`. Fail closed (boundary, nothing changes) for a collected negotiation word +0 other than 0, a BuyOut
  option on a part (mode 1 from this path is not read), or a group not held in list 4.
- Not changed: I4 / I4b's agreed incoming re-offer keeps its I3b boundary (its last contracts are not in the posted list-4 copies; the
  list-4 upsert of later rounds is still a shortcut, user_tracker.h). The CPU's own TeamContract parked until the window end is still not
  queued (probe 101: unanswered on 1/9; the reason is not read).

## 3. Acceptance criteria (tests in `tests/game/user_incoming_test.cpp` and `user_commands_unit` unless named)

- I3b-1 Round dates: incoming TC round {kind 1, today, window end}; incoming PC round {kind 1, today, today}; on a day with event 5 / 8
  both today. `round_deadline` unit cases for the four (round kind, contract kind, side) combinations.
- I3b-2 The flush answers the PC at once: exactly one Below(100) (draw count asserted by generator state), chance from
  `player_accept_chance`; on a hit with chance >= 70 the PC is status 3 with rounds {kind 1, today, today} and {kind 2, today, today};
  the TC unchanged (status 1, one round); nothing added to the user tracker beyond the list-1 TC slot (manager message 46 once).
- I3b-3 Counter / refusal of the incoming PC: `first_unsupported` set on that contract, nothing posted, draws taken as the game takes them
  (one Below(100), no counter draw).
- I3b-4 Accept with the PC at status 3: the TC and PC status 4, both status dates = the TC's activation date; 0x10C0007 reported; when
  the activation date is tomorrow the deal is in the mode-0 queue and runs on that day (the player moves to the buyer, the move record's
  wage / end from the PC); when it is today it executes in the accept; the agent's list-4 entries of both are purged; no
  `first_unsupported`.
- I3b-5 Accept with the PC not at status 3 (constructed): nothing executes, no boundary from ProcessDeal (the game does nothing).
- I3b-6 Save / resume between the flush and the accept, and between the accept and the queued execution, equals the uninterrupted run.
- I3b-7 Existing tests: unchanged expectations except the ones that encode the old I1 statement "nothing answers the PC" (each change
  cites reading 7 and probe 104).
- I3b-8 Gates: c27i / c27ioff SAME (incoming offers are off in the default gates), fc1h SAME, ctest all pass, 0 skipped.
- I3b-9 IA2 (default and PES_IA2_RETRY=1): the first unsupported boundary 2020-07-16 (accept offer) is gone; the new first boundary (if
  any) is reported with its cause; the reference change goes to the user for approval (ia2s136 kept).

## 4. Limits (stay explicit)

- vtable +0x58 identity (reading 2) is inferred from observations, not read; the timing of the 0x10C0005 dispatch relative to the rest
  of the flush is taken as synchronous (as every existing port path does).
- One save, 11 offers, all answered 3 (probe 104): the draw's outcome distribution is not runtime-verified; counter and refusal stay
  unsupported.
- Existing port detail found in this read, not changed here: `agent_on_unregistered`'s LABEL_32 test compares the TeamContract's own
  player, while TeamContract_HasPlayer reads the ref vector (reading 5). Recorded as an obligation for the I3 release path.
