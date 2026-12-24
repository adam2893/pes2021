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

## 7. I2a: the club pick, the valuation and the record value (session 121; criteria written before code)

Reads (session 121; notes `t7/a7/notes.md` "Session 121"; Windows decompile, asm where stated; PS4 twins mapped): PlayerEvent_Roll's
hit order, PlayerEvent_PickClubs and its Candidates / Finish, the manager's two per-step club lists (all clubs, excluded clubs), the
validity test sub_140F65FD0, the valuation sub_140F646B0 with sub_140F65E70 and the trait factor sub_1415394A0, the type table's
remaining fields. Static sources: Windows primary (decompiles unambiguous; the plan's tier offset from the asm); PS4 twins Roll 0x12425F0,
PickClubs 0x1242C30, validity 0x1243A30, valuation 0x1243F10, 0x1244230 (sub_140F65E70) confirm the hit order and call structure.

### 7.1 Prerequisite I2a-0: the user squad's entry contracts (A7 ownership lifecycle)

The fee cap of a user-squad player not on loan (UserOffer_FeeCap's first branch) is the offer value (+0x10) of his tracker-entry
PlayerContract. It is the record value +0x24 written at every roll hit and the valuation's cap. The World does not hold it. I2a-0 adds it
as persistent state (`UserDeals`, save version bump), with every writer read first:
1. creation: the setup pass 0x140F0A230 (read): an entry PlayerContract for every user-squad player and every player the user club has
   loaned out; +0x10 = Finance_Player_OfferValue(player, user club) when record +0x144 bit 30 is set, else the constructor's value
   (to confirm: 0);
2. the mid-career creator sub_140F087B0 (caller sub_140AF22F0; unread), the renewal's execution (does the renewal PlayerContract become
   the entry?), joins through paths U / E / L / I3 (the moved PlayerContract?), departures and loan returns (unread);
3. a World loaded from a dump without the entries: the values are unknown; every reader reports an unsupported boundary (no invented
   value). The port's own creation and later writers make them known.
Acceptance: each writer cited with its address and confidence; tests: creation values for a created career (bit 30 set and clear),
renewal and join updates, save / load round trip, unknown-value reporting; probe 46's eleven hit records: record +0x24 equals the port's
cap wherever the entry value is known (the dump-loaded fixture supplies it from the log, stated as such).

### 7.1a I2a-0 reads, decisions and acceptance criteria (session 122; written before code)

Reads (notes `t7/a7/notes.md` "Session 122"; Windows decompile, asm where stated; PS4 setup-pass twin 0x1285A20 read): handles are
weak (count block {count, object, dead byte}; `ContractStation_Unregister` 0x140F58730 sets the dead byte through vtable +32
0x140EDF920), so every tracker reference to a contract dies when the station unregisters it. The tracker's held-contract object has
three vectors: +0x68 entries (PlayerContracts), +0x80 loaned-in TeamContracts, +0x98 loaned-out TeamContracts. Every contract they hold
is registered at the station (the setup pass and the top-up register theirs with status 5 through 0x10C0004; the deal handlers take the
deal's registered contracts). **Decision:** the port holds references (station id plus a registration serial, the weak handle's
identity), never copies; the contract's own fields (offer value, end) stay the only authoritative state.

Writers (all probable, decompile; confidences per FINDINGS "session 122"):
1. Setup pass 0x140F0A230 (creation: MLSetup_TransferSteps_Run 0x140F68300 right after the loan returns; PS4 0x1285A20 identical
   fields and order): the user squad in roster order, players without a live entry: on loan -> a loaned-in TeamContract {buyer = user
   club, seller = record +0x160, player, loan date = +0x16C, status date = +0x168} (or the station's existing loan TC); else an entry
   PlayerContract {buyer = user club, player, end = +0x138, wage = +0x15C, offer value = bit 30 ? Finance_Player_OfferValue(player, user
   club) : 0, status date = +0x168}; then every record on loan whose slot-0 club is not the user club and +0x160 is: a loaned-out TC
   {buyer = slot-0 club, seller = user club, player, loan date, status date} and an entry PC {buyer = user club, end = +0x138, or
   Calendar_NextContractWindowEnd(+0x16C) when +0x138 is earlier than +0x16C (asm 0x140F0AD51..0x140F0AD9A), wage, offer value, status
   date}. Each new contract registered with status 5 at once (synchronous post), in that order.
2. Record +0x168 (MLSetup_RemapContracts 0x14156B980): 2020-07-01 when the slot-0 club's calendar type is 0 or 3 and the setup setting
   is 0 or 3, else 2020-01-01. Not held by the World: the setup pass computes it from the same inputs (one shared helper with the remap).
3. 0x10C0016 (`SdComponent_OnDealExecuted` 0x140EFAB50, TransferManager_ExecuteDeal with the user club buying, incl. renewals): the
   first live entry with the deal PC's player -> status 7, replaced in place by the deal PC; none -> appended.
4. 0x10C0015 (`SdComponent_OnUserMove` 0x140EFC120): leave: the move's PC live -> the entry with its player: status 7, erased; type 1
   (loan out) -> the station's loan TC appended to loaned-out; type 2 (loan return) -> erased from loaned-in; types 0, 4, 5, 6 -> the
   entry with the move's player erased and its contract unregistered. Join: the move's PC live -> appended, or replaces another handle
   (old status 7); type 1 -> loan TC appended to loaned-in; type 2 -> erased from loaned-out.
5. 0x10C0017 (`SdComponent_OnMessage17` 0x140EFB430, the buy-out): from the user: the entry with the player status 7 and erased,
   loaned-out TCs of that player and buyer status 7 and erased; to the user: loaned-in TCs of that player and seller status 7 and erased,
   then the move's PC appended.
6. `ContractStation_DailyActivate` 0x140F566E0 apply step (replaces the port's shortcut): status 4 with date <= today -> 5 and apply;
   status 5 -> apply; status 7 -> unregister. PC (0x140F56C20): kept while today < status date, or while the player's live entry has
   today <= its end; else unregistered. TC (0x140F56F30): kept while today < status date; kept while a ResellOption is held (status byte
   +2 set: only enabled options survive the prune) and today <= Calendar_NextContractWindowEnd(status date + 3 years); unregistered when
   the loan date is invalid; kept while held by loaned-in / loaned-out and today <= the loan date; else unregistered. Unregistrations in
   scan order after the scan.
7. Not modelled (explicit): the top-up `UserClub_Tracker_CreateSquadEntries` 0x140F087B0 (session start; the port saves its own state),
   AddSlot's 40-slot table (entry_state keeps only non-zero states), ContractOption_LoadFromSave, the job change (0x10C0018), kinds 2 / 3.

Acceptance (tests `tests/game/user_entries_test.cpp` unless named; written before code):
1. Creation on the probe 64 / gate fixture: one entry per user-squad player not on loan in roster order, loaned-in / loaned-out TCs and
   their entry PCs as above, ids in post order from 0, status 5; offer value = OfferValue where bit 30 is set, else 0; status date per 2.
2. Weak references: an unregistered contract's references are dead at once, also after its id is reused; readers skip them.
3. Apply step: synthetic cases per branch (PC status date, entry end inclusive, no entry; TC resell window, invalid loan date, loan
   lists, loan date inclusive; status 7), including 4 -> 5 on the activation day.
4. Handlers: renewal execution replaces the entry (old status 7, unregistered the next day); a user purchase appends; a sale erases
   (status 7); a release / expiry erases and unregisters; loan out / loan return / buy-out update the TC lists as in 4 and 5.
5. `offer_fee_cap` for a squad player not on loan: the live entry's offer value; no live entry -> the value branch; entries unknown
   (dump-loaded World) -> unsupported (nullopt), reported. The renewal creator uses the entry's value as read (max(OfferValue, value)
   when the value > 0).
6. Save / load round trip (save v25) including serials; deterministic resume.
7. Gates: the created career now registers the entries, so `user_station` appears from day 1 and later station states differ. Every
   difference is documented by component and attributed to 1-6; baseline approval is requested, nothing excluded from the hash.

### 7.2 I2a port (after I2a-0)

1. `PendingEvent` holds the five clubs (+8..+24) and the value (+0x24) instead of club0 only (save version bump; club0 stays an accessor).
2. Roll hit order (0x140F62770): value = fee cap(player, manager club); param = lo + Below(hi - lo); date; PickClubs; each valid picked
   club appended to the manager's excluded list; drop when club0 is invalid or the validity test fails. Replaces the `valid_hit` hook.
3. PickClubs: passes A-D (league-handle slots +0x678 holding the manager club; the manager club's +0x658 slots holding the candidate; the
   candidate's +0x66C values equal to the manager club's league regulation kind; the candidate's mix regions equal to the player's region),
   one Below(100) < 20 per candidate that passes the test, the need check after each slot, the random fill Below(|C|), Finish (sort by
   team index with the MSVC sort, unique on the handle, shuffle_msvc only when more than `need`, copy at most min(need, 5)).
4. Candidates: the all-clubs list (built when empty), the excluded list (built when empty: list-0 sellers, list-1 buyers, every pending
   record's five clubs, then the clubs appended by hits), plan flags (`plan_flags_of`'s FUN_140F5D270 branch) against the row's mask, the
   tier tolerance (2 on a window-end day or for types 10, 13, 18), the bigger-club rule when row +0x14 > 0, the fee limit (+0x648 <= 0 or
   >= value). Both lists reset at the step start (ResetStep 0x140F622A0).
5. Valuation (0x140F646B0) as read, including its Below(10000) only when sub_140F65E70 holds (short-circuit on row +0x14).
6. Not ported, explicit: game kind 10 filters (Become a Legend); the owner +0x78 table entry 71 (+12 / +28), which is
   story scene 71 and ported since 2026-12-24 (a World without scene records reads it as not shown, the issue recorded); the tracker slot byte +12 of the validity test (no port command writes it: valid).

### 7.3 I2a acceptance criteria (tests in `tests/game/player_event_test.cpp` unless named)

1. Synthetic PickClubs cases: each pass reached alone, the need check after each slot, duplicates across passes removed by Finish, the
   shuffle only above `need`, the fill's Below(|C|), the draw count equal to the number of candidates passing each test (exact sequence of
   `below` arguments).
2. Candidates on a dump-loaded World (probe 46 step worlds): every club of every new logged record (probe 46: 11 hits) lies in the port's
   candidate list C for that hit (the draws themselves are not replayable: the log holds no RNG state); a hit the log drops (probe 46: one
   type 19) has an empty C or fails validity.
3. Probe 47 record-days: every logged club of a record created in the window lies in C for its creation day (where the creation-day
   world is available), and the club count equals min(row clubs, distinct picks) wherever |C| >= row clubs.
4. Valuation: synthetic cases for each branch (object 71 not set, sub_140F65E70 false / true with the draw, the trait-13 factor, the 0.9
   cap rule); the draw happens only when row +0x14 >= 0.0001 and the other conditions hold.
5. Save / load: records with clubs and value round-trip; the manager lists are per step (not saved).
6. RNG: the probe 45 / 46 roll draw sequences stay equal where no hit occurs before them; after a hit the extra Below(100) draws move the
   chained stream (explained per hit, never fitted).
7. Gates unaffected (no player-event step there); the integrated audit against `ia1`: every difference explained (new references, not
   promoted).

## 8. I2b: the generator (session 122; reads and open questions, criteria to be completed before code)

Reads (notes "Session 120", "Session 122"; Windows decompile):
- `PlayerEvent_DailyStep_ML` 0x140F2F350's maturity tail: hit = the maturity roll; voided (record untouched, unflagged) when
  UserClub_TrackerHoldsPlayer (0x140EE9BB0) holds the player (modes 0 and 1). Hit: club = record club0; date = PlayerEvent_OnMatured
  0x140F63EE0 (the loan end, at most one Below(100) < 70; Date_Invalid for non-loan types or when the entry's contract ends before
  the window); value = the valuation 0x140F646B0 (may draw); flag = row byte +0x20 (0x140F64690). TC = 0x140F2A2B0(agent, player, club,
  user club, date, value): fee = value, or Transfer_OfferFee(player, club, user club, loan = date valid, check 1) when the value is 0;
  payload +0 the user club (seller), +4 the player, +0xC / +0x10 the fee, +0x14 the date; header +8 the club. Offer_Check; with an
  invalid date also PC = ComAgent_BuildContractOffer(agent, player, club, Date_Invalid, 0) and Offer_Check. Either refused: both built
  contracts destroyed, the record dropped. Both passed: registered on the global queues (0x140EEF320, 0x140EEF1C0 links the PC to the
  TC), pushed on the agent's deal queue (+0x250, 0x140F344C0), and only then the record's byte +40 (`matured`) = 1. Step end:
  sub_140F62520 -> sub_140F665A0 (manager finish; unread).
- OnMatured needs the player's tracker entry contract end (now held: I2a-0) - undecidable on dump-loaded Worlds.
- The queued deal is posted by `ComAgent_FlushDeals` (0x140F30BF0) inside `ComAgent_DailyClubPass` (the CPU agents' daily pass, T7) to
  the user club's receiver; the port's receiver side is `post_incoming_offer` (I1).

Open questions (user decision before code):
1. The CPU agents' daily pass (T7) is off by default and unpromoted. Should the port flush the generator's queued deals with a minimal
   FlushDeals of its own (the deal queue and the post only, as I1 already models the post) when T7 is off, or run I2b only with T7 on?
   Either way the queue is persistent state (save version bump).
2. Draw counts of ComAgent_BuildContractOffer and Offer_Check on this path (both ported for the club pass; confirm the user-seller branch
   draws) - read before code.
3. (Resolved, session 122) sub_140F665A0 deletes the per-step PlayerEvent_Manager (sub_140F62540 its destructor, 0xE0 bytes): no
   persistent effect; the port's per-step PickManagerLists already end with the step.

### 8.1 I2b decisions, reads and acceptance criteria (session 123; written before code)

User decision 2026-12-13: one shared agent deal queue and one flush, used by the player-event generator and (when enabled) the CPU
agents' day (T7); I2b may run without T7 through an explicit opt-in configuration; no second offer-delivery implementation; no double
flush when both run; T7 stays off by default and unpromoted. Independent scheduling assumptions are provisional and named below.

Reads (notes "Session 123"; Windows decompile; FINDINGS 2026-12-13 session 123):
- ComAgent_DailyClubPass 0x140F2EAF0 (the last component of block 3): FlushDeals when the queue is non-empty; on window status 2 also
  SearchPassClubs and a second flush. Block 3 order: SendDueNegotiations, PostsSingleDeal_B, **PlayerEvent_DailyStep_ML**, K10,
  **ComAgent_DailyWork** (club pass, layer passes: they queue too), sub_140F95930, **DailyClubPass**.
- ComAgent_FlushDeals 0x140F30BF0: every entry in queue order is posted (round {kind 1, today, deadline}, agent +0xAE8 = entry +0x18),
  then the queue is cleared; nothing happens (queue kept) while the PlayerSearch sale object is dead. The clear is the game's own
  guarantee that an entry is posted once.
- Generator (0x140F2F350 lines 157-322): two entries for a transfer (TC then PC), one for a loan; the record's `matured` = 1 only after
  both checks pass and both are queued; either refusal drops the record. RollHelper 0x140F62A00 already drops a record the tracker holds
  (lists 0 / 1) before its draw, so the generator's second hold test after a hit cannot fire (same calls, no state change between).
- Draws on the path: RollHelper's Below(10000); the valuation's Below(10000) when its gate holds (I2a `event_valuation`); OnMatured's
  Below(100) for a loan type (at most one); ComAgent_ContractLength's Below for a transfer's PC (`contract_offer_end`). Offer_Check (user
  branch) draws nothing. Order: OnMatured, valuation, flag, TC (fee: the value, else Transfer_OfferFee with check 1 and loan = date
  valid), Offer_Check(TC), then for a transfer BuildContractOffer (ContractLength draws) and Offer_Check(PC).

Port changes:
1. `ml::PassDeal` (moved from `scout`, alias kept) and `World::agents.deal_queue` (persistent; save v27; hashed only when non-empty):
   the agent queue in order, one PassDeal per deal (the game's two entries of a transfer are posted back to back by the flush, and the
   port's post of one deal posts its TC then its PC: same order).
2. `ml/agent_queue.{h,cpp}`: `flush_agent_deals(World&, const MlTables&, uint32_t today, DealsReport*, issues)` = ComAgent_FlushDeals:
   walks the queue in order; a deal whose seller is the manager's club goes to `post_incoming_offer` (I1); a run of consecutive CPU
   deals goes to `scout::flush_deals` (T7's existing execution, unchanged); then the queue is cleared. The sale object is taken as alive
   (no port state models its death; stated).
3. T7 (`scout::run_agents_day`): its planned deals are pushed onto `World::agents.deal_queue` after whatever the player event queued that
   day, and the day ends with `flush_agent_deals` (one flush, the game's order). Behaviour for CPU-only queues unchanged.
4. Generator: `PlayerEventHooks::on_matured(PendingEvent&) -> {Flag, Drop}` called on a maturity hit (after the draw and the validity
   test); without it the record is flagged as before. `MlOptions::player_event_offers` (default false; requires `player_event_step`)
   sets it: OnMatured (`event_offer_date`), the valuation, the flag (row byte +0x20), the fee, Offer_Check's user branch (one shared
   function with `user_answer.cpp` step a), BuildContractOffer for a transfer, then either drop or queue + Flag.
5. Independent scheduler (provisional): with `player_event_offers` on, `run_day` flushes the queue right after the player-event block
   (DailyClubPass's place in block 3, before TransferManager_RunDueDeals) unless T7 is on and the date is a T7 agents day
   (`scout::transfer_window_date`), in which case `run_agents_day` flushes after DailyWork's plans. Provisional: the port runs T7's day
   after `run_day` for the same date, so on those days the station block (blocks 5 / 6) runs before the flush (the game: after).
6. Integrated audit `PES_AUDIT_OFFERS=1` (with the integrated / fresh policies): turns `player_event_offers` on. Gates unaffected.

Acceptance (tests in `tests/game/user_incoming_test.cpp` and `player_event_test.cpp` unless named):
- I2b-1 (queue/flush, unit): two queued deals (user seller, CPU seller) flush in order: the first posted to list 1 (I1 effects), the second
  executed; the queue is empty after; a second flush the same day changes nothing (no double post); the World hash after a second flush
  equals the hash after the first.
- I2b-2 (T7 sharing): `run_agents_day` on a window day with an entry already queued by the generator posts it before executing the day's
  CPU deals, and `run_day` does not flush that day (T7 on); with T7 off `run_day` flushes it. Either way it is posted once.
  (Session 123 note: covered by construction and by the T7 tests, not by a dedicated test: run_agents_day appends to the same queue and
  calls the same flush, and daily_club_pass / layer_pass pass unchanged; a dedicated T7-on test needs a window-day World fixture: open.)
- I2b-3 (generator, unit on a constructed World): a maturity hit with a transfer type queues one PassDeal {buyer club0, seller user club,
  fee = valuation or Transfer_OfferFee, PC end from ContractLength, wage, offer value} and flags the record; a loan type queues a loan
  with OnMatured's date and no PC; an unsignable player drops the record; the draw bounds in order equal the reads above (rng.trace).
- I2b-4 (persistence): a World saved with a non-empty queue (between generator and flush is not reachable in `run_day`; the test saves
  one built directly) round-trips (save v27; v26 refused).
- I2b-5 (gates): c27e / c27eoff all SAME; integrated vs its reference SAME (the option is off there); FC with `PES_AUDIT_OFFERS=1` records
  its own reference and lists posted offers per season.

Deviations (stated): the generator's second tracker-hold test is not ported (unreachable); the sale object is always alive; the contract
groups (qword_1436FCC88) are not modelled beyond the TC-PC pairing of one PassDeal; manager message 63 (RollHelper's miss) is not posted.
