# A7 I4b: the CPU buyer's answer to the user's re-offer on an incoming offer (criteria, session 126, 2026-12-14)

Correction of I4 (merged 6778b00) plus the CPU counter. Static, Windows decompile (probable); PS4 corroboration noted where taken.

## 1. Readings
1. **Round kind of the list-1 re-offer** (`UserClubTracker_SubmitReOffer` 0x140F0B960, i4/0x140f0b960.c): v14 = 2 before the list
   switch (line 191); list 0 sets 1 (2 for an exchange PlayerContract, sub_140F41B40); list 1 keeps 2 (1 for an exchange
   PlayerContract); list 2 sets 1. So the user's list-1 re-offer of the TeamContract is a **kind-2** round. I4 appended kind 1: wrong.
   Kind 1 = the buyer's proposal, kind 2 = the seller's, on both lists (list 0: user buyer kind 1, CPU seller answers kind 2; list 1:
   CPU buyer kind 1, user seller kind 2).
2. **Delivery** (I3b notes): 0x10C0005 -> ComAgent_OnMessage_Deal: last round kind 2 -> ComAgent_RunDealStep 0x140F95A80: status 1
   (no collected status-2 negotiation of another subject) -> round date == today ? SendNegotiation(agent, list, neg, 0) : park in agent
   list 2 (PlayerContract) / 3 (TeamContract); SendDueNegotiations sends parked entries on their date (lists 0..3 in order). So the
   **stage** is 3 for this TeamContract, not the contract kind.
3. **SendNegotiation** 0x140F94600 (decompile lines 221-436): v125 = the last round's kind; status 1 -> AnswerOffer; status 3/4 posted
   (3) unless (stage 2..3 and last kind 1) or (stage 0..1 and last kind 2): stage 3 with last kind 2 -> posted. Counter round kind
   = (last kind == 1) + 1 = 1.
4. **AnswerOffer** with last kind 2 -> k = 1: rounds limit (rounds >> 1) > 3 -> 2; counter factors team k = 1 (session 113:
   chance >= 50 (0.85, 0.95), 30..49 (0.7, 0.8), < 30 (0.6, 0.7)); fee cap = UserOffer_FeeCap(player, seller = user club) = the tracker
   entry's offer value (entries known; else fail closed as now); previous-round rule k = 1: prev.fee_first > counter.fee_first -> the
   previous terms (the CPU never counters below its own earlier offer). sub_140F289E0 has no seller-specific branch: the "seller-is-user
   branch not read" boundary of I4 is removed.
5. **Re-offer gating on list 1:** allowed when the last round is kind 1 (the CPU's offer, counter or refusal round); refused while the
   last round is kind 2 (the user's proposal waits for the CPU).

## 2. Changes
- run_user_reoffer list 1: round kind 2; gating by 1.5; list 0 unchanged.
- deliver_negotiation today returns at once for a last round of kind != 1 (user_answer.cpp:319): add the RunDealStep branch for kind 2
  (status 1 only; status 2 -> OnCounterOffer and 3/4 -> ProcessDeal stay out: fail closed / I3b), parking in agent list kind + 2;
  send_due_negotiations passes the list index as the stage.
- deliver_negotiation / send: a kind-2 round to the CPU uses stage = contract kind + 2 (park list 2 / 3, excluded test); kind-1 rounds
  unchanged.
- send(): seller_user counter -> build_counter (k = 1) and post(1) as path U; agreement -> post(3) then the I3b boundary (unchanged).
- Existing I4 test expectations that encode kind 1 / the counter boundary change, with this reading as evidence (decompile line 191).

## 3. Criteria
- I4b-1 Round kind 2, deadline UserOffer_RoundDeadline(today), posted once; no draw.
- I4b-2 Gating: allowed after kind-1 rounds (CPU offer / counter / refusal), refused (World unchanged) while kind 2 waits.
- I4b-3 Delivery: due today -> answered at once; later -> parked in agent list 3, sent on its date by send_due_negotiations; saved.
- I4b-4 Counter: one Below(100) then one Below(n) (n = cvtt(hi*100) - cvtt(lo*100)), hand-computed fee, cap by the entry's offer
  value, previous-round rule; the counter registered status 1 and appended as a kind-1 round; the user can re-offer again.
- I4b-5 Refusal and agreement: status 2 / 3 posted with a kind-1 round; agreement marks the I3b boundary, nothing executes.
- I4b-6 Rounds limit with k = 1 reached on list 1.
- I4b-7 Save / resume equals the uninterrupted run at each stage (parked, countered, re-offered).
- I4b-8 List 0 tests unmodified and passing; gates vs C27f / c27foff SAME; ctest all pass, 0 skipped.

## 4. Open (documented, not invented)
- RunDealStep's list-4 upsert of later rounds (shortcut already stated in user_tracker.h); ContractStation_Step's kind-2 side effects.
- I3b execution (probe 103 V6).
