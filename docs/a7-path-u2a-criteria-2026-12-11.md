# A7 path U2a: the CPU's answers to a user offer (criteria, 2026-12-11, session 111)

Scope: the CPU club's answer (TeamContract) and the player's answer (PlayerContract) to an offer that path U1 submitted, from the
round's delivery to the posted answer. Plan: `docs/a7-path-u2-plan-2026-12-11.md` (stage U2a, with the U2b step folded in because it
was read in session 111 and has no RNG). Static sources: FINDINGS "session 109", "session 110", "session 111"; notes
`private-reference/t7/a7/notes.md` sections "Session 109" to "Session 111". Windows `PES2021.exe` 1.01.00 is the authority; PS4 twins
corroborate (db/seeds/ps4). Fidelity target: behavioural, static (probable), with probe 100 as the runtime check.

## 1. Ordered effects of the game (static)

1. **Delivery (U1 submit, today = D):** each registered contract's negotiation (one round {kind 1, D, B}) is posted in draft order
   (transfer: TeamContract, then PlayerContract; loan: the TeamContract only). `ComAgent_OnRoundKind1` per message, status 1: B == D ->
   answered at once (step 3); else queued on the agent list of its contract kind (0 PlayerContract, 1 TeamContract), in post order.
   The queued entry is a copy of the negotiation (its rounds as posted).
2. **Daily (`ComAgent_SendDueNegotiations`, inside MLMode_DailyComponentsStep after the user tracker block and scouting, before
   `PlayerEvent_DailyStep_ML`):** lists 0..3 in order; each list in queue order; an entry whose last round's date B is invalid or
   <= today is sent (step 3) and erased in place. A shared deadline day: every PlayerContract before every TeamContract.
3. **Send (`ComAgent_SendNegotiation`):** the last round's contract must be registered (else nothing). v = its current status; v == 1
   -> v = `ComAgent_AnswerOffer` (step 4). Then v == 2 -> Post(2); v == 3 or 4 -> Post(3) (the exclusions apply to stages 2..3 or to
   a round of kind 2 only); v == 1 -> counter (unsupported, step 6); other values -> nothing. Before posting, the exchange-player
   reservation lists are adjusted; they are empty for U1 drafts (any exchange ref: Unsupported, fail closed).
4. **Answer (`ComAgent_AnswerOffer`, PS4 0x1218810):** in this order, stopping at the first that applies:
   a. `ComAgent_Offer_Check`, user branch (game kind 9): player unsignable (`ComAgent_Player_Unsignable`), an exchange member
      unsignable, or a BuyOutOption with age + 1 >= 45 -> 2;
   b. `ComAgent_AnswerAgreesNibble3`: buyer = user club and the player's state nibble 3 -> 3;
   c. answer kind k: negotiation +0 == 1 -> 2, != 0 -> 3, else last round kind == 1 -> 0, else 1 (user offers: k = 0);
   d. `ComAgent_AnswerGuard`: agent +0xAE8 == 2; nibble 3 or 6 with the user club buying; PlayerContract: a slot of tracker list
      (k == 0 ? 1 : 0) whose TeamContract lists the player among its exchange refs; TeamContract: a loan date and a BuyOutOption with
      payload byte +0x10 != 0 -> 3;
   e. rounds index (`sub_140EE6B30`) > 3 -> 2;
   f. p = `ComAgent_AcceptChance`(contract, previous) (TeamContract: `ComAgent_ClubAcceptChance`; PlayerContract:
      `ComAgent_PlayerAcceptChance`, transfer variant), integer clamp 0..100, no draw inside;
   g. hit = Below(100) < p: **exactly one draw** per call that reaches this step;
   h. r = `ComAgent_AnswerFromChance`(k = 0): p >= 70 -> hit ? 0 : 1; 50..69 -> (!hit and rounds > 2) ? 2 : 1; p < 50 -> hit ? 1 : 2;
   i. r == 1 -> `ComAgent_AnswerStepCounterOrDecide` (no draw): TeamContract with exchange refs -> 2, else 1; PlayerContract whose
      list-0 slot holds a loan TeamContract -> hit ? 0 : 2, else 1;
   j. r == 0 -> 3; r == 2 -> 2; else counter (1).
5. **Post (`ComAgent_PostNegotiationToStation`, v = 2 or 3):** requires the PlayerSearch sale object (else nothing at all). Writes v
   to the last round's contract, appends the round {same contract, kind 2, today, B'} with B' = `ComAgent_RoundDeadline`(kind 2):
   today when today has calendar event 5 or 8, else `Calendar_NextContractWindowEnd`(today) when `ComAgent_RoundUsesWindowEnd` holds
   (round kind 2: the user tracker object's vtable +0x58 on the buyer; probable true for the user club: probes 96 / 97), else today.
   The negotiation then reaches the user tracker, which replaces its copy in place (`UserClubTracker_AddNegotiation`, ported).
6. **Counter (v == 1 after step 4):** `sub_140F289E0` builds a counter round and draws (sub_140F31280, sub_140F31BD0). Not in U2a.

Consequences already ported: the tracker's daily step closes a slot the day after a refusal (status 2, date A passed) or after B'
without status 4 (manager message 118); the user's acceptance is the existing path E command (status 4, execution).

## 2. Port design (reuse; no parallel implementation)

- **State (persistent, save version bump):** `World::deals` gains the agent lists: `std::array<std::vector<Negotiation>, 4>`
  (contract kind index, queue order), saved and loaded with the tracker. No other new state.
- **Chance terms:** one shared module `ml/accept_chance.{h,cpp}` (club and player chances as separate functions, never combined),
  reusing `ml/user_offer` (fee cap, transfer fee, buy-out value, offer value, wage, scouted), `scout/club_plan` (plan flags, tier,
  ranking byte), `ml/squad_meter` (meter), `team/condition_boost` (phase traits), `ml/user_renewal` (next contract window end,
  contract-years rules), `scout/club_pass` (Unsignable; the league / related-club fields). Shared helpers that exist under another
  module move or are exposed, not copied. Port rows for every function implemented.
- **Answer and posting:** `ml/user_answer.{h,cpp}`: `deliver_rounds` (called by `run_user_offer` after the submit), `send_due_negotiations`
  (called by `run_day` at the stop date after the scouting block and before block 9, and on each passed date after `user_block`),
  `answer_offer`, `post_answer`. Draws go through the day's `Xorshift128` passed in; no other RNG.
- **Fail closed (Unsupported, no change, no draw):** a negotiation whose contracts the World does not hold, exchange refs, an input
  the World does not hold (the sale object holding the player, the buyer's league regulation, a calendar event lookup without the
  event table), path I (seller = user club), CPU buyers (T7). A counter (v == 1): the draw is taken, the negotiation stays as it is
  (status 1, no round, no post), and the report records "counter not ported; RNG out of step with the game from here".
- Fidelity: behavioural, static (probable). Exact only where a test against a capture shows it.

## 3. Acceptance criteria

Unit tests (`tests/game/user_answer_test.cpp`, `accept_chance_test.cpp`) on constructed worlds:

1. **Deadline day:** an offer submitted on D with B = D + 3 is not answered on D .. D + 2 and is answered on D + 3; no draw before.
2. **Immediate answer:** B == D answers inside the submit command, in post order (TeamContract, then PlayerContract), one draw each.
3. **Several offers / queue order:** two offers due the same day: both PlayerContracts draw before both TeamContracts; within a list,
   submit order; entries are erased after sending, the lists persist across days and saves.
4. **Eligibility failures, no draw:** unsignable player (Offer_Check) -> 2; nibble 3 -> 3; guard (exchange ref in another slot) -> 3;
   rounds index > 3 -> 2. Each leaves the RNG untouched.
5. **Probability boundaries:** p = 0 (a -100000 term) -> one draw, 2; p = 100 (fee at or above the cap, or the scouted floor) -> one
   draw, 3; p = 49 / 50 / 69 / 70 with forced draws on both sides of p: the AnswerFromChance table, including rounds > 2.
6. **Exact RNG consumption:** the RNG state after each test equals the state after the stated number of Below(100) calls.
7. **Terms (accept_chance_test):** each club and player term against hand-computed values from the reads, with the float terms in
   single precision (guide 18.14): base, plan-flag weights, contract years (both -100000 bounds and the factor per age class),
   option terms (added, removed, fixed), offer-value term (each branch and divisor), W, trait-12 term (several members, position
   equal / different, phases 0 / 23), t1, t2 (10000 short-circuit), buy-out, resell.
8. **Independent and mixed answers:** the club and player chances are computed and drawn separately; club 3 + player 2, club 2 +
   player 3, both 3: the statuses and appended rounds per contract; the next day's tracker step closes a slot with a refusal; a slot
   with both 3 stays until B' and closes after B' unless path E ran.
9. **Unsupported outcomes:** a counter is reported with the RNG warning, the contract stays at 1, nothing posted; path I / T7 /
   exchange refs return Unsupported before any draw.
10. **No premature execution:** no move, finance or status 4 / 5 from U2a alone; path E on a slot with both answers 3 executes it
    (integration test with the existing path E code).
11. **Save / resume:** saves happen between days, so both answers of one deadline day always fall in one run. Saving after the
    submit (queued entries present) and on B - 1, then resuming, gives the same answers, RNG state and statuses as an uninterrupted
    run; saving after a mixed day (one answer 3, the other 2) and resuming gives the same tracker closure the next day. Save version
    bumped; older saves load with empty agent lists.
12. **Probe 100 regression fixtures:** Davies' PlayerContract -> 3 and record 0xB6's PlayerContract -> 2 on 31 August (status
    outcome; the draw value is not captured, so the test fixes the chance's side of the boundary where the dump allows, else it
    records the computed p for review). Their TeamContracts were counters in the game: the port reports Unsupported.

Gates: focused tests while developing; at integration the full ctest (0 skipped) and gates.sh default / off: idle audits SAME (the
idle user makes no offers), state unchanged apart from the save version.

## 4. Open points (stated, not blocking)

- `ComAgent_RoundUsesWindowEnd`'s vtable +0x58 for the user tracker object is not read; B' = window end for a user-club buyer is
  probable from probes 96 / 97 (renewal answers) and consistent with probe 100's counters (31 August, the window end).
- `sub_140EE2A00` (the previous contract for AcceptChance) is not read; for U1 drafts every term that uses it gives 0 either way.
- The PlayerSearch sale object is assumed present in Master League (probe 100's answers were posted); absent -> nothing posted.
- The placement of SendDueNegotiations relative to run_day blocks 5..8 (morale, injury, ...) is probable (neighbours known:
  after scouting, before PlayerEvent_DailyStep_ML); an RNG-position probe settles it if a draw-order mismatch appears.
- Passed dates: run_day's per-date loop does not run scouting or the agents' other components; U2a adds SendDue there so deadlines on
  passed dates are answered, which keeps the interleaving shortcut already recorded in ml_day.cpp.
- The league-class rank mapping: the ranking entry's +4 is read as position + 1 (probable).
- The posted round date (`answer_round_deadline`) and the sale object (`sale_object_present`) are provisional (see above).
- Later rounds (a negotiation with an earlier round) fail closed: the previous contract (`sub_140EE2A00`) is not read.
- Probe 100 is outcome compatibility only: the computed chances admit the observed outcomes (Davies 3 / counter, 0xB6 2 / counter).
  The game's draws were not captured, so it is not an RNG or probability replay.
- Atomic processing boundary: a day's answers are processed in one pass (`send_due_negotiations` for that date); saves are between days.
  There is no mid-day save support, so no save can fall between two answers of the same day.
- Unsupported boundaries (user decision 2026-12-11, Option A): no suspended flag and no tracker change for an unsupported outcome. The
  entry is erased from the agent list (as the game erases it after sending), so it is never evaluated again, draws nothing more, posts
  no round and produces no deal. `first_unsupported` keeps the first boundary across save / reload; later unsupported events are
  reported but do not move it. The ordinary tracker expiry continues: after date B the slot closes, the contract goes to status 2 and
  manager message 118 is sent. These effects occur beyond the recorded equivalence boundary and are not claimed to reproduce the
  game's handling of that negotiation (the game would post a counter or answer the later round).

## 5. Implementation status (session 111, branch `a7-path-u2a`)

- Code: `src/game/ml/accept_chance.{h,cpp}`, `src/game/ml/user_answer.{h,cpp}`; wiring in `user_offer.cpp` (delivery after the
  submit), `user_commands.cpp` (the dispatcher's RNG), `ml_day.cpp` (block 8c at the stop date, and on each passed date after the user
  block); state `UserDeals::agent_lists`, `first_unsupported`, save v21 (older saves are refused, as for every version bump).
- Tests (`tests/game/user_answer_test.cpp`): criteria 1-12 covered as stated in its comments. Departures from the criteria text: 11's
  "between the player's and the club's answer" cannot occur inside one day (saves are between days; both answers of one offer share B);
  covered instead by saves after the submit, on B - 1, after a mixed day, and at the counter boundary. 12 checks the side of the
  boundary each outcome needs (the draw values are not captured).
- Departures from the design text in section 2: none of substance; the RNG-boundary record (first_unsupported) was added at the user's
  request (2026-12-11).
- Not verified: the RNG position of the daily send among run_day's blocks 5..8 (no capture with a draw counter); the posted round date
  and the sale object (provisional).
- Merge corrections (session 112): the path E integration scenario no longer skips silently. It is a controlled fixture (club and
  player chance 100, draw 99) asserting both statuses 3, the appended rounds, the path E command Done and executed on 31 August, status
  4, the fee in the budget, ledger and last fee, the wage, and the move between rosters. New save / reload scenarios for a counter and
  for an unevaluable negotiation check Option A's points (a) to (e) above; a mutation that lets a later event overwrite
  `first_unsupported` fails both.
