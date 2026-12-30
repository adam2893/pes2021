# A7: the user's menu contract renewal (acceptance criteria, session 143, 2026-12-21)

Status: written before implementation. User decision "Session 142 renewal" (`docs/user-decisions.md`): S1b mandatory (M); scope is
the simulation command and the contract lifecycle, not the renewal menu or UI. Evidence: FINDINGS "Session 142" (probes 106, 109, 110,
111) and "Session 143" (static reads). Obligation: `docs/s1b-obligations.md` A, "User renewal via ComAgent_AnswerOffer".

Labels: [game] runtime capture, [static] decompile or assembly reading, [port] existing port code reused.

## What the port must do

1. **Submit (the menu's offer) [static + game].** A new user command builds the renewal draft with the existing creator
   (`create_renewal`, a3 = 0: no draw, the UI option set, base + 10) and commits it with the existing U1 commit (0x140F0B060 with
   0: registration with status 1, list 2, round {kind 1, today, today + 3} [game: probes 109-111], post 0x10C0005).
   - A draft that is never submitted changes nothing (the creator does not register) [static; game: nothing logged in probes 110 / 111].
   - The negotiation is a renewal negotiation (word +0 = 1 [game: probes 106, 109-111]): answer kind 2.
2. **The player's answer on the round's date [game + static].** ComAgent_AnswerOffer through the existing path with answer kind 2:
   - Offer_Check and AnswerAgreesNibble3 as today.
   - AnswerGuard kind 2: today has calendar event 6 or 3 and the player's tracker entry state is 1 -> 3 (no draw); then the shared
     +24 test.
   - The rounds index rule as for kind 0.
   - The chance: the renewal variant of ComAgent_PlayerAcceptChance (sub_140F80B60 true): base ComAgent_RenewalAcceptBase
     (100 when a previous round with a different contract id exists; else score s = UserClub_RenewalScore(player, buyer): s > 20 ->
     100, -20 < s <= 20 -> 80, else 50); ComAgent_RenewalWageTerm; the years term with kind 2 (min 1, max = preferred = renewal_term);
     the four option terms and the offer value term as today; no ComAgent_PlayerSquadTrait12Term; clamp 0..100.
   - One Below(100); AnswerFromChance kind 2: threshold 80 (70 when the score < -20): at or above, hit -> 3 and miss -> the counter
     step; below, hit -> 1 (counter) and miss -> 2 (refused).
   - Game checks: Gomez chance 0 -> 2; Van Dijk chance 80 (score 131) hit -> 3; Salah chance 70 (score 126) hit -> 1; probe 106
     chance 90 hit -> 3, chance 72 hit -> 1.
3. **The counter [static + game].** ComAgent_BuildCounterOffer for answer kind 2 (assembly, session 143), (lo, hi, flag, lo2, hi2):
   score >= 21: chance >= 80 {1.0, 1.0, 1, 1.05, 1.15}, else {1.3, 1.7, 1, 1.15, 1.4}; -20 <= score <= 20: chance >= 80
   {1.0, 1.0, 1, 1.05, 1.15}, else {1.3, 1.7, 1, 1.3, 2.0}; score < -20: chance >= 70 {1.0, 1.0, 1, 1.15, 1.4}, else {1.3, 1.7, 1,
   1.3, 2.0}. Then the existing bonus choice and wage draw (sub_140F31280) and the previous-contract cap. Posted as status 1 with round
   {kind 2, today, the next contract window end} [game: probe 111, 29/6 -> 31/8].
   - Game check: Salah's counter wage = trunc(119,195 x 1.3) and an added kind-0 option of 238 = cvtt(119,195 x 0.002).
4. **The user's accept [game + port].** Accepting an agreed renewal or the counter (the menu calls UserClub_AnswerNegotiation(id,
   list 2, a4 0) directly [game]) runs the automatic acceptance's per-slot code: status 4, the entry reset, UserFinance_CommitAnswer,
   and the same-day record writes (end, wage, +0x144 bit 30) [game: probe 111, end 31/8/2027 and wage 200,576 on the accept day].
5. **End negotiations** on a renewal slot: the existing CloseSlot (list 2).
6. **Re-offer after the player's counter** (session 144): UserClubTracker_BuildReOfferDraft 0x140F006C0 and SubmitReOffer 0x140F0B960
   on list 2 (round kind 1, {today, offer_round_deadline}) [static: session 114 reading]; the counter copied with the user's terms,
   pruned, registered at status 1 and delivered; the answer's `prev` is the counter, so the base is 100 [static]. After the player's
   refusal a new offer and a re-offer are Invalid [game: probe 110, the menu offers none].

## Explicitly unsupported (fail closed, before any change or draw)

- A second first offer (command 0x14) while the player's list-2 negotiation is held, other than after a refusal (Invalid, above); a
  re-offer of an agreed renewal (possible since 31 December 2026, stage UI-4). The refusal lockout's length is not read: the port keeps it while the negotiation is held.
- A miss at chance >= 80 goes to the counter step: established by the assembly of 0x140F2C2C0 (session 144), not observed.
- Bonus payments (the option values' consumers): residual O, values stay on the contract.

## Verification

- Unit tests: the chance variant terms, AnswerFromChance kind 2, the counter factor table, and the guard, each against the readings.
  Scenario tests reproduce the probe outcomes where the World holds their inputs; where it does not, the comparison is by rule.
- Full gates on the branch and after the merge. The default path makes no renewal command, so the references should be SAME; any
  difference is investigated, not re-baselined.
- An IA2 scenario using the command needs a new reference, which needs the user's approval.
