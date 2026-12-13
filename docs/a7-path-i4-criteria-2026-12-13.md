# A7 path I, stage I4: the user's counter-offers on incoming offers (criteria, session 125, 2026-12-13)

Reads: FINDINGS "session 125", `private-reference/t7/i4/notes.md` (reads 1-4), `private-reference/t7/a7/notes.md` "R3" (sessions
109-111), `private-reference/t7/i3b/notes.md` (the I3b boundary). Windows IDA decompile of the pinned 1.01.00 exe; static, probable.
Fidelity target: behavioural, static (probable). Nothing here changes the default simulation path (the incoming-offer generator stays
off by default, T7 stays off), so the C27f gates must stay SAME.

## 1. Mechanism (as read)

1. **Draft** (`0x140F006C0`, args tracker, list < 3, slot): list-agnostic; it copies each negotiation's last-round contract with buyer and
   seller from the contract. A list-1 slot (an incoming offer) holds only the TeamContract's negotiation (AddNegotiation drops the PC), so
   the draft is one TeamContract copy: seller = user club, buyer = the CPU club. A transfer copy without a ResellOption gets a new default
   one, as on list 0.
2. **Submit** (`UserClubTracker_SubmitReOffer` 0x140F0B960): works on the tracker's selection {list < 3, slot}: prune, register with
   status 1, append {copy, kind 1, today, UserOffer_RoundDeadline(today)} in place, post 0x10C0005. No draw. Same function as path U2d.
3. **CPU answer** (the buyer's ComAgent, `deliver_negotiation` / `ComAgent_AnswerOffer`): unchanged order: Offer_Check (user branch),
   AnswerAgreesNibble3, AnswerGuard (read 3: nothing seller-specific; a later-round TeamContract normally gives 0), the rounds limit, then
   the chance and one Below(100), AnswerFromChance, StepCounterOrDecide.
4. **Club chance, seller-is-user** (sellerUser = buyer != user club and seller == user club):
   - t1 = ClubAcceptBase = 100 (its `buyer != user club` return; port `club_accept_base` line 261);
   - t2 (sub_140F7D8A0, read 2): sign -1, no fee-cap short-circuit; total = fee (+ member score: exchange players fail closed);
     reference = the player's pending record (PlayerEvent_GetPendingRecord): when rec.ref == player, PlayerEvent_Manager_ResetStep, the
     valuation sub_140F646B0 (port `event_valuation`, which may draw one Below(10000) through its gate 0x140F65E70), sub_140F62520;
     else Transfer_OfferFee(player, buyer, seller, loan = loan date valid, 0) (port `ml::transfer_offer_fee`).
     t2 = ref ? trunc((((float)total / (float)ref) - 1.0f) * -1.0f * 100.0f) : 0 (float order as printed; asm check before code).
   - buy-out / loan term (sub_140F7CD30 with a2 != 0): only the loan term: the buyer team's bits 0x6000000 == 0x2000000 and a valid
     loan date -> -10 when DaysBetween(loan date, today) < 300, else 10; otherwise 0 (the field: asm `asm_140F7CD30.txt`).
   - resell term (sub_140F7D190): sign -1.
   - chance = clamp(t1 + t2 + term + resell, 0, 100). The valuation's draw (if any) comes before AnswerOffer's Below(100).
5. **Outcomes:** 2 = refused (status 2, kind-2 round, slot stays until the tracker closes it); 1 = CPU counter (sub_140F289E0): its
   seller-is-user branch is unread -> fail closed after the game's draws so far: `first_unsupported` set, nothing invented; 3 = agreed:
   PostNegotiationToStation(3) appends the kind-2 round and posts it to the CPU's RunDealStep -> ProcessDeal, which is the I3b execution
   step (blocked on probe 103 V6): the port stops there with `first_unsupported` (as `run_accept_offer` does), the contracts stay
   registered and owned (list 4 and list 1), never executed.
6. **Expiry and release:** unchanged I1 / I3 machinery: the list-1 slot lapses through the tracker step on its last round's date; the
   TeamContract's unregistration releases the PlayerContract (I3 `release_contract`). The superseded TeamContract of an earlier round stays
   registered exactly as on list 0 (path U2d behaviour; no new rule).

## 2. Acceptance criteria (tests before merge)

- I4-1 Draft: a re-offer on a list-1 slot copies the incoming TeamContract (seller user, buyer CPU), applies the fee, adds a default
  ResellOption for a transfer, registers status 1, appends a kind-1 round with UserOffer_RoundDeadline, posts once; no draw.
- I4-2 Gating: the re-offer is accepted when the slot's last round is the CPU's (one round, or the last round kind 2); refused (Invalid /
  Unsupported, World unchanged byte for byte) for a missing slot, a round waiting for the CPU, exchange players, a list other than 0 / 1.
- I4-3 Chance terms: t1 = 100; t2 with the pending record (value from `PendingEvent`) and without (Transfer_OfferFee); sign -1; no cap
  short-circuit; loan term both cases; resell sign -1; clamp. Hand-computed values.
- I4-4 RNG: one Below(100) per answered round; plus exactly the valuation's Below(10000) when its gate holds, before the answer draw.
  Draw counts asserted with a counting generator.
- I4-5 Refusal: status 2 and the kind-2 round on the copy; the slot then lapses at the tracker step; release of the PC (I3) runs; no
  orphan, no dangling list-4 entry.
- I4-6 Counter (answer 1): `first_unsupported` set once, issue text names sub_140F289E0 seller-is-user; nothing registered beyond the game's
  state at that point.
- I4-7 Agreed (answer 3): status 3, kind-2 round, the World marks the I3b boundary (`first_unsupported`), no execution, contracts owned.
- I4-8 Repeated rounds: a second re-offer after a refusal / answer; the rounds limit (rounds index > 3 -> 2) reached on list 1.
- I4-9 Save / resume: save after the re-offer (before the answer is due) and after the answer; resume equals the uninterrupted run (state
  bytes and RNG).
- I4-10 List 0 unchanged: every existing user_answer / user_offer test passes unmodified.
- Gates: C27f / c27foff SAME (default path untouched), run on an unchanged tree (worktree), ctest all pass, 0 skipped.
- Integrated audit (section 4 of the session plan): a deterministic policy re-offers on incoming offers; positive counts for re-offers,
  refusals, counters reaching the unsupported boundary, agreements reaching the I3b boundary (reported separately, never as transfers).

## 3. Not in I4 (explicit)

The CPU counter's seller-is-user terms (sub_140F289E0), execution of an agreed deal (I3b, probe 103 V6), the UI term-edit layer, exchange
players, a re-offer on list 2.
