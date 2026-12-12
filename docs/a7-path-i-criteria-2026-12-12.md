# A7 path I: CPU offers for the user club's players (criteria, 2026-12-12, session 119)

Scope (user directive 2026-12-12): CPU offer generation for the user club's players; the eight seller-is-user functions deferred from
U2a; incoming offer registration, notification, deadlines and tracker lifecycle; the user's acceptance, refusal and counter-offers;
the CPU's responses and later rounds; transfer and loan execution, finance and squad updates; exact RNG consumption and save / resume.
Reuse: the station, tracker, answers, finance and execution code of paths E, U, L (`ml/user_tracker`, `ml/user_commands`,
`ml/user_answer`, `ml/accept_chance`, `ml/user_finance`, `ml/player_moves`). Baseline C27e / c27eoff; T7 off.

Reading: `private-reference/t7/a7/notes.md` "Session 119"; FINDINGS "2026-12-12 session 119". Static sources are the Windows
decompiles (IDA, native.i64 copy) unless a line names PS4; runtime evidence is probe 101's existing dumps (one run).

## 1. The game's mechanism (what is read)

1. **Generation (static, probable).** PlayerEvent_DailyStep_ML (0x140F2F350, game kind 9, every day the agents' gate allows): a user
   player's pending player event that matures (PlayerEvent_RollHelper hit, the user tracker not holding the player in list 0 or 1)
   becomes a CPU offer: PlayerEvent_OnMatured (buyer club, loan date; unread), the valuation sub_140F646B0 (may draw one Below(10000)),
   the fee builder sub_140F2A2B0 with that value, ComAgent_Offer_Check on the TeamContract, and for a transfer
   ComAgent_BuildContractOffer (draws the contract length) plus Offer_Check on the PlayerContract. Both pass: both registered, queued on
   the agent's deal queue, record byte +40 = 1. Either refused: the record is dropped (sub_140EE8300). The two Become-a-Legend posters
   (0x140F2FD00, 0x140F2E2B0) are game kind 10 and out of scope.
2. **Posting (static, probable; runtime: probe 101).** ComAgent_FlushDeals posts each queued contract with the round {kind 1, today,
   ComAgent_RoundDeadline}. The deadline is NextContractWindowEnd(today), or today on a calendar event-5/8 day (probe 101: 11 offers
   created 16/2 to 31/8/2022, all due 31/8/2022). The user club's receiver (sub_140FAB0D0, PS4 0x132FE90, routing identical) sends a
   kind-1 TeamContract to list 1. UserClubTracker_AddNegotiation inserts only a TeamContract into list 1 (new slot, manager message 46,
   messages 82 / 83 under unread conditions); the PlayerContract is dropped from the tracker but stays registered.
3. **No CPU answer (runtime, probe 101, one run).** On 1/9/2022, before the tracker step closed them, all 11 offers still had status 1
   and only their kind-1 round, including one created on its due date. The CPU agent does not answer its own offer.
4. **Lapse (static, ported in stage 1).** The tracker step closes a list-1 slot once today > B (flag D): CloseSlot (status 2, 0x10C000E,
   unregistration the next day), manager message 118 with list 1; probe 101 saw CloseSlot on list 1, indexes 0..0xA, on 1/9.
5. **Refusal (static, probable).** UI 0x140CC34B0(list, slot) calls UserClubTracker_CloseSlot(list, slot, 0). It is owned by the same UI
   (0x140CC19D0) as the list-1 accept; probe 101 saw it for list 0.
6. **Acceptance (static, probable).** UserClub_DispatchCommand case 2 (UI 0x140CC37C0): UserClub_AnswerNegotiation(id, list 1, a4 1)
   for contract_a, then contract_b. Per answer: IsOwnProposal (a kind-1 round whose buyer is the user club) skips; status 3 unless 4;
   status date = the activation date; UserFinance_CommitAnswer; with a4 the round {same contract, kind 2, today, today + 1} is appended
   and 0x10C0005 posted (only when the PlayerSearch sale object exists) to the CPU agent. CommitAnswer for a TeamContract whose buyer is
   not the user club: last fee = +fee, transfer budget += fee, a ledger entry (player, seller, buyer, fee, kind 1, 2 with a loan date,
   8 with exchange players). The CPU agent's handling of that round (ComAgent_RunDealStep, ComAgent_ProcessDeal, execution) is unread.
7. **Counter-offers and the CPU's later answers (static, partly read).** The user's counter = UserClubTracker_BuildReOfferDraft on
   list 1 + UserClubTracker_SubmitReOffer; the CPU answers it with ComAgent_AnswerOffer, whose chance takes the seller-is-user branch
   (sign -1; t2's reference = the player's pending record through sub_140EE2100 and the valuation). Unread in full.

## 2. Stages

- **I1 (this session): the tracker side.** Posting a CPU deal whose seller is the user club (registration, round, list-1 insertion with
  message 46, the PlayerContract dropped from the tracker), no CPU answer, lapse, refusal, the user's acceptance up to the posted round
  (finance included), save / resume. The deal terms come from the caller (tests, later I2). The add_negotiation correction (list 1:
  TeamContracts only).
- **I2: generation.** PlayerEvent_OnMatured, the valuation and its helpers (the eight functions), sub_140F2A2B0 with a value,
  BuildContractOffer on the player-event path, Offer_Check's seller branch, the drop path, the agent queue, FlushDeals. Runs where the
  port's player-event step runs (replay tests with hooks; the audit supplies none, so gates do not run it). PS4 twins of the valuation.
- **I3: the CPU's response to an acceptance, and execution** (RunDealStep, ProcessDeal, PostDeal, TransferManager mode 0 with the user
  as seller: squad removal, the buyer's records, the user finance already committed at the answer, loans).
- **I4: counter-offers and later rounds** (re-offer on list 1, AnswerOffer's seller-is-user chance, t2, RNG).

## 3. I1 port changes

1. `add_negotiation` (user_tracker): list 1 appends only when the last round's contract is a TeamContract, reporting manager message 46
   with the contract id; anything else with no same-subject negotiation is dropped (`NoSlot`). Messages 82 / 83 are not reported (their
   conditions sub_140EE8A50 / sub_140EE8770 are unread; nothing is posted anyway, S1d).
2. New `ml/user_incoming.{h,cpp}`: `post_incoming_offer(World&, const scout::PassDeal&, today, DealsReport*, issues)`: the FlushDeals post
   of one CPU deal whose seller is the user club. Invalid (nothing changes) unless the seller is the manager's club, the buyer another
   club, the player held. TeamContract {subject seller, player, buyer, fee = fee_first, loan date} registered with status 1; a transfer
   also registers the PlayerContract {player, buyer, end, wage, offer value} with status 1. Each gets the negotiation {Round{id, 1, today,
   B}} with B = `answer_round_deadline`; both are reported as 0x10C0005 and given to `add_negotiation(list 1)`. Nothing is queued on
   the port's agent lists, nothing is drawn.
3. Command 2 (`kCmdAcceptOffer`, user_commands): AnswerNegotiation(list 1, a4 1) on contract_a then contract_b, with the existing
   IsOwnProposal gate, activation date and `commit_answer`; then the round {same contract, kind 2, today, today + 1} appended to the
   negotiation and 0x10C0005 reported when the sale object exists. The CPU's handling is not ported: the command returns Done, reports an
   issue and sets `UserDeals::first_unsupported` (the World's negotiation state is no longer the game's from there). An id that is not in a
   list-1 slot is skipped (the game's search finds nothing; the UI passes the PlayerContract id too); none found: Invalid, nothing changes.
4. `commit_answer`: the TeamContract branch with the buyer not the user club (credit). The existing branches unchanged.
5. Refusal: `close_slot(d, 1, slot, false, today, r)` (existing). No new state; save format unchanged (v23).

## 4. I1 acceptance criteria (tests in `tests/game/user_incoming_test.cpp` unless named)

- I1-A1 (static + probe 101): an offer posted on 16/2/2022 is due 31/8/2022; one posted on an event-5/8 day is due that day. Both
  contracts registered with status 1, the TeamContract fee in `fee` and `fee_first`; one list-1 slot holding the TeamContract's
  negotiation only; manager message 46 with its id; the PlayerContract registered and in no tracker list; a loan registers no
  PlayerContract.
- I1-A2: the generator is not drawn (state unchanged) and the port's agent lists stay empty; `send_due_negotiations` on the due date
  answers nothing; the statuses stay 1 (probe 101's 1/9 dump).
- I1-A3: the tracker step on the due date keeps the slot; the next day closes it: status 2, 0x10C000E, manager message 118 with list 1,
  the unregistration deferred to the following day (stage 1 rules, now on an incoming offer).
- I1-A4: refusal: `close_slot` on list 1 before the due date: status 2, the slot emptied and compacted on the next step.
- I1-A5: acceptance: status 3 and the activation date on the TeamContract; transfer budget + fee, last fee = fee, one ledger entry of
  + fee (`ledger_append` stores kind 5 for the selling side; 2 for a loan); the PlayerContract id given with it is skipped; the round {kind 2, today, today + 1}; `first_unsupported` set to (today, id); nothing executed, the player still
  in the user squad.
- I1-A6 (fail closed): a deal whose seller is not the user club, whose buyer is the user club, a player not of the user club, or command 2
  with no id in a list-1 slot: nothing posted / Invalid, World unchanged (snapshot).
- I1-A7 (persistence): a World with posted offers saved and loaded before the due date runs to the day after it with the same hash as the
  uninterrupted run.
- I1-A8 (`user_tracker_unit`): list 1 drops a PlayerContract with no same-subject negotiation; a TeamContract appends and reports 46.
  The stage-1 tests that used list 1 as a generic list now register TeamContracts there (expectation change backed by the read of
  0x140F093E0's list-1 branch, notes "Session 119"; their rule assertions are unchanged). The two E-rule tests that pin the handle-set
  removal (read for PlayerContract subjects only) build their PlayerContract slot directly instead of through add_negotiation.
- I1-A9 (gates): C27e / c27eoff all SAME (no path I code runs in the audits: no CPU deal has the user club as seller there, and command 2
  is never issued).

## 5. Deviations and limits (I1)

- The PlayerContract of an incoming transfer stays registered with status 1 until a later stage reads the CPU agent's store (+0x128
  +0x60) and its cleanup; the game's own release of it is unread.
- Messages 82 / 83 are not reported; the follow-up sub_140F06470(tracker, 1, index, flag) after an insertion is unread.
- List 0's "buyer is the user club -> nothing" branch of AddNegotiation is not added (no port producer reaches it; noted).
- The CPU's processing of an accepted offer is I3: until then an accepted offer marks the World unsupported instead of executing.
- Command 2 searches list 1 only (the game's search continues into lists 0..2; `shortcut:` comment in user_commands.cpp).
- The tracker step's handle-set removal (flag E) stays PlayerContract-only; for a TeamContract slot the handle is unread.

## 6. I2 scope and prerequisites (session 120; criteria before code)

Reads so far (notes "Session 120"): PlayerEvent_OnMatured = the loan end date (one Below(100) < 70 at most; non-loan types give
Date_Invalid; asm confirms the today - 1 argument). The generator flags the record (byte +40 = the port's `matured`) only when both
offers pass Offer_Check; a refusal drops the record; a tracker hold voids the hit and leaves the record unflagged. The port's
`roll_player_events` flags `matured` on the hit itself: I2 corrects that (the probe 46 / 47 flips stay the reference: every logged flip
was a registered offer or must be explained).

Prerequisites found in session 120 (each a read and port of its own, before the offer generator):
1. **PlayerEvent_PickClubs** 0x140F66610 (read 2026-11-14, not ported) with PickClubs_Candidates 0x140F635B0 (unread) and
   PickClubs_Finish 0x140F66D30: the record's clubs (the offer's buyer is sub_140F16C40 / sub_140EE22F0 of the record), its own
   Below(n) draws on every roll hit, and the drop of a hit without a club (today the `valid_hit` hook). Without it no buyer exists and
   the generator stream leaves the game's after the first hit.
2. **The valuation** sub_140F646B0 helpers: 0x1415394A0 (106 lines), 0x140F65E70 (37), 0x141540B00, 0x141536DC0, sub_140F46460(71)
   (the object read at +12 / +28), and the record value +0x24 (`PendingEvent` holds no field for it yet: its writer must be found).
   Existing port pieces reused: `offer_fee` (Transfer_OfferFee), `player_value` (Finance_Player_Value), `fee_cap` (sub_140EEBDC0),
   `ComAgent_BuildContractOffer` (club pass / user_incoming), Offer_Check's user branch (user_offer), `post_incoming_offer` (I1).
3. **The fee builder** sub_140F2A2B0 with a value (85 lines) and sub_140F64690 (the type flag).

Order: (1) PickClubs (its own criteria: draws and club lists against probe 46 / 47 records, which hold club0), then (2)-(3) and the
generator, then the agent queue and FlushDeals into `post_incoming_offer`. The integrated audit (IA1) is the integration check; the
gates stay unaffected (no player-event step there).
