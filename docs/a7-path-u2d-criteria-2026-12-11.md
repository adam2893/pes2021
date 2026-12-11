# A7 path U2d: the user's reply to a CPU counter-offer, and later rounds (criteria, 2026-12-11, session 114)

Written before code. Reads: FINDINGS "2026-12-11 session 114", `private-reference/t7/a7/notes.md` "Session 114" (caches
`ida/s114/{win,ps4}`, decompile extracts `u2/s114_*.txt`). Builds on U2a (`docs/a7-path-u2a-criteria-2026-12-11.md`), U2c
(`docs/a7-path-u2c-criteria-2026-12-11.md`) and path E (`docs/a7-path-e-criteria-2026-12-09.md`). Baseline C27d / c27doff; T7 off.

Static sources: Windows decompile (authority) of UserClub_AnswerNegotiation 0x140EF4550, its three UI callers (0x140CC30D0,
0x140CC37C0, 0x140CC4270), the re-offer draft builder 0x140F006C0 and its UI caller 0x140CC3700, the re-offer submit 0x140F0B960 and its
UI caller 0x140B9E680, ComAgent_AnswerOffer 0x140F2E780, ComAgent_AcceptChance 0x140F7DE50, ComAgent_PlayerAcceptChance 0x140F7E040; PS4
decompile of the counter builder twin 0x1219700 (previous-contract rules) and of 0x1277620 (twin of 0x140F0B960, probable by shape). No
capture of a reply to a counter or of a second user round exists (probe 100 stopped at the counters).

## 1. Ordered effects of the game (static, probable)

### 1.1 The user accepts a counter (user club buying, list 0)

The UI confirm for list 0 is 0x140CC30D0 (the path E confirm of probe 99b): UserClub_AnswerNegotiation(TeamContract id, list 0, a4 0),
then (unless the TeamContract carries a loan date) AnswerNegotiation(PlayerContract id, list 0, a4 0), then SdComponent_PostDeal_B(list
0, slot, Date_Invalid). No other list-0 answer site exists (0x140CC37C0 answers list 1 with a4 1: path I; 0x140CC4270 is a generic
answer of list a2 with PostDeal_B). So accepting a counter is the path E acceptance applied to the negotiation's current round:

1. AnswerNegotiation finds the negotiation holding the given id in any round (sub_140F779B0 collects every round's contract id; list a3
   first, then lists 0..2) and works on that negotiation's **last round's contract** (sub_140ADF6F0), not on the given id: gate
   UserClubTracker_IsOwnProposal on the last round, status 3 unless 4, status date D (path E rule), UserFinance_CommitAnswer, the slot
   updated (sub_140F77CE0). With a4 = 0 no round is appended and nothing is posted: the CPU agent does not see the acceptance.
2. PostDeal_B: every negotiation of the slot, last-round contract -> status 4, date D; the deal executes on D (path E, unchanged).

For a TeamContract counter the last round is {counter, kind 2}: not the user's own proposal (kind 2 with the user as seller only), so the
counter gets status 3 and the counter's fee is charged. The original offer (round 1, status 1) is not written; it stays registered until
the slot closes (ContractStation_OnSlotClosed unregisters every round's contract).

### 1.2 The user offers again in the same negotiation (second user round, kind 1)

1. Draft (0x140F006C0(tracker, list, slot), UI 0x140CC3700): for each negotiation of the slot, in order, a new contract of the same
   class is copied from the negotiation's last-round contract (sub_140EF8950: status, buyer, status date and payload). Options:
   TeamContract: a BuyOutOption when the copy has a loan date (copied from the latest round that has one, else built as in the U1 draft),
   a ResellOption copied from the last contract's (new defaults when it has none); PlayerContract: all four bonus options, each copied
   from the last contract's option of that kind or new with defaults. A negotiation without a valid last contract, or of another class,
   aborts the draft. On success the draft (pairs {new contract, the last-round contract as identity}) is pushed onto the pending vector
   and the tracker's selected list / slot (+0x18 / +0x1C) are set.
2. The user's edits to the draft terms are UI code, not read: the port takes them as input (section 2).
3. Submit (0x140F0B960 = PS4 0x1277620, UI 0x140B9E680 mode 1 with the re-offer flag): sale object present (else nothing), the
   pending draft popped. For each draft entry whose identity equals a negotiation's last-round contract in the selected slot: the new
   contract goes to the station queue (registered with status 1 by ContractStation_Step), the round {new contract, kind, today,
   UserOffer_RoundDeadline(today)} is appended to that negotiation, the slot updated in place; kind = 1 for a TeamContract, 1 + (the
   player is among the slot TeamContract's exchange members) for a PlayerContract in list 0 (PS4 0x1277620 case 0: `v28 = v34 + 1`;
   Hex-Rays on Windows prints the same test). An entry with no matching negotiation opens a new negotiation in the slot (not reachable
   from the 0x140F006C0 draft). Then each updated negotiation is posted with 0x10C0005 (list 2: 0x10C0006) in draft order, and the
   selected list / slot are reset to 3 / -1. No draw.
4. The CPU side is U2a's delivery: ComAgent_OnRoundKind1 queues the round until its date B (or answers it at once when B is today).

### 1.3 The CPU's answer to a later round (ComAgent_AnswerOffer, U2a order unchanged)

- prev = the contract of the round one before the last (sub_140EE2A00(neg, any kind, back 1) -> sub_140EE3B40); for a second user round
  this is the CPU's counter (TeamContract) or the PlayerContract the CPU answered (its answer round names the same contract).
- k = 0 (last round kind 1); many = rounds > 2 (true from the second user round on); rounds index (rounds - 1) >> 1 > 3 -> refused (2),
  no draw (U2a, unchanged): a negotiation is refused without a draw from its ninth round.
- Chance (ComAgent_AcceptChance 0x140F7DE50(contract, prev)): TeamContract -> ComAgent_ClubAcceptChance(contract) **without prev**
  (the club's chance has no previous-contract term). PlayerContract -> ComAgent_PlayerAcceptChance(contract, prev when prev is a
  PlayerContract, else none): prev enters only the four option terms (ComAgent_PlayerOptionTerm 0x140F7C8C0 = PS4 0x12EC650): v = the
  offer's option-k value, u = prev's; v == 0 and prev present and prev's option k is fixed (sub_140EE9560: present and payload byte +12
  != 0) -> -100000; else v > 0 and u == 0 -> f x (base + 10) / 10; v == 0 and u > 0 -> -10; else 0.
- One Below(100); AnswerFromChance with many; for 1, ComAgent_AnswerStepCounterOrDecide (no draw; it takes five arguments, the rounds
  index is not one of them).
- Counter (sub_140F289E0, U2c) with prev valid (PS4 0x1219700 confirms each rule): TeamContract k 0: offer.fee_first < prev.fee_first and
  prev.fee_first < counter.fee_first -> the counter's fee_first = fee = prev.fee_first, then fee = prev.fee; PlayerContract (k 0):
  offer.wage < prev.wage and prev.wage < counter.wage -> counter.wage = prev.wage. Applied after the draw and the cap (the cap is not
  re-applied). (TeamContract k 1, prev.fee_first > counter.fee_first -> the same copy: not reachable from path U, k is always 0.)

Reachability (the user directives' checks): answer kind 2 needs negotiation word +0 == 1 (not a list-0 purchase) and k 1 needs a last
round of kind 2 answered by the CPU (OnMessage_Deal sends kind-2 rounds to ComAgent_RunDealStep, not to AnswerOffer): neither is
reachable from path U, so later rounds keep k = 0. The four-bonus invariant holds: the re-offer draft always attaches all four bonus
options, and the port's counter never adds one (U2c shortcut).

Draws per later round: Below(100) per answered contract, plus one Below(n) per counter. Nothing at the user's acceptance or re-offer.

## 2. Port design (reuse; no parallel implementation)

- `ml/user_commands`: the acceptance (command 3) resolves each given id to its negotiation's last-round contract and applies the gate,
  status, date and finance to that contract (correction of the path E port, which wrote the given id's contract; identical whenever the
  given id is the last round's, as in every path E test).
- `ml/user_offer`: `run_user_reoffer(World&, MlTables, ReOffer, DealsReport*, rng)` for list 0: the draft as copies of the slot's
  last-round contracts with the user's terms applied (TeamContract: fee, written to fee_first and fee as every read producer does;
  PlayerContract: wage, end, the four option values, offer value), registration with status 1, the rounds appended in place with
  `offer_round_deadline` (U1), delivery through `deliver_negotiation` (U2a) in draft order. Reuse of U1's registration and deadline code.
- `ml/user_answer`: the "more than one round" refusal is removed; prev is looked up in the station (not registered -> fail closed before
  the draw); the counter applies the previous-contract rules.
- `ml/accept_chance`: `option_term` takes the previous PlayerContract (nullptr: none).
- No new persistent state (rounds and contracts are saved already); save version unchanged.

Fail closed, before any change or draw: a re-offer while any negotiation of the slot waits for the CPU (last round kind 1: the UI's
gating is not read, and the CPU's agent list would hold two copies); a slot that is not list 0 (path I, renewals); exchange players
or loans with a BuyOutOption that must be rebuilt from scratch (no BuyOutOption on the last contract); a negotiation whose last contract
is not registered or not of class 0 / 1 (the game aborts the draft: reported, nothing changed).

Shortcuts (stated in code): prev's option "fixed" byte (+12) is not held; every option a port producer makes has it 0 (U1 drafts:
session 107 defaults; copies keep it; the port's counter adds no option), so the -100000 branch is never taken. Upgrade with the
U2c bonus-kind shortcut. The user's edit of the fee writes fee_first and fee (UI not read; both producers read so far write both).

## 3. Acceptance criteria

1. Accept a counter: command 3 with the original offer's id and the PlayerContract id writes status 3 / D on the counter (the last-round
   contract), charges the counter's fee (transfer budget, last fee, ledger), sets status 4 on the counter and the PlayerContract, executes
   the deal on D; the original offer keeps status 1 and is not charged; no draw except path E's training draws.
2. Re-offer: the slot's negotiations each gain {new id, kind 1, today, offer_round_deadline}; the new contracts are copies of the
   last-round contracts (buyer, seller, player, loan date, options) with the given terms and status 1; nothing is drawn at the submit; the
   rounds are queued on the agent lists (B after today).
3. Answer with prev: on B, one Below(100) per contract; the club chance equals the first-round formula on the new fee; the player
   chance uses the option terms against prev (unchanged values -> 0 each; a bonus added -> f x (base + 10) / 10; a bonus removed -> -10);
   many = true (a 50..69 miss refuses).
4. Counter with prev: a second counter never exceeds the first counter's fee when the re-offer lies between the original offer and the
   first counter (team k 0); likewise the wage; a test vector checks the copy of both fee fields and the unchanged cap rule.
5. Rounds index: a negotiation with nine rounds is refused without a draw (U2a test kept).
6. Fail closed: a re-offer while a round waits for the CPU, for list 1 / 2, or for a missing contract changes nothing and reports why; a
   prev that is not registered fails closed before the draw.
7. Persistence: save / reload after a re-offer and after the second answer reproduces the World and the RNG (no new state).
8. Option A scenario keeps an unevaluable negotiation (now: exchange players), with the same (a) to (e) checks.
9. Gates vs c27d / c27doff all SAME (no ML baseline path produces user offers), ctest all pass, 0 skipped.

## 4. Open points (stated, not blocking)

- The UI's edit layer (which fields the user can change, and whether it can drop a bonus) is not read; the port takes the terms as
  input. A VM capture of one re-offer (probe 101 candidate: offer, counter, re-offer between the two, the second answer) would check the
  fee fields, the round dates and the previous-contract cap.
- The user's explicit rejection of a counter (a cancel in the UI) is not read; ignoring a counter leaves it to the tracker's ordinary
  expiry (U2a, unchanged).
- ContractStation_Step's per-kind side effects for a kind-2 round stay unread (U2c open point).
