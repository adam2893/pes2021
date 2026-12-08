# A7 stage 2b: user-club renewal requests (acceptance criteria, 2026-12-08, session 100)

**Status: DRAFT, BLOCKED. Do not implement yet.** Game evidence found after this draft contradicts section 1.6 and caveat (a).
Probe 51 (game, season 2 lineage) shows manager message 101 on 2023-01-01 with counts 2 and 3. Exactly 5 user players had
contracts ending within 365 days. Two of them were renewed between 2023-01-29 and 2023-02-01, with end dates that match the
creator rule exactly (p302 2028-08-31, +5; p14051 2024-08-31, +1). So opened requests reached status 4 and activated. They did
not lapse. Open question: did the VM user accept in the UI, or did a CPU-side writer accept automatically? The coach-path
status-4 writers (0x140F9EC10 / 0x140F9F2D0, `ComCoachAgentComponent`) are excluded. Notes: `private-reference/t7/a7/notes.md`
"Session 100: game evidence from probe 51". This run corroborates the trigger date, the candidate window, the term table and
the end date (one run, two renewals). It does not check the options, the draws or the score.

**Update (probes 95 and 96, same session, game runs from the 29/8/2022 save):** the lifecycle is now observed:
- 1 January: 4 requests (older players only). Draws per request are 5, 4, 4 and 4, which is 4 plus hits as in section 1.4.
  The draw values are logged as test vectors.
- Each request arrives at the tracker with a second round {kind 2, date A = 1 Jan, date B = 31 Jan}, added by an unidentified
  0x10C0006 listener. So the lapse rule D cannot close it before 1 February.
- 31 January (event 8): `sub_140F04540` accepts all four automatically (`SdComponent_PostDeal_B`). The gate fields
  (EditData +0x1795DBC, +0x181ED29) were 0 in this career.
- Probe 51 shows the activation: end dates changed by 1 February.

Sections 1.6, 2(a), 2(b), 4 and 5 below still describe the disproved lapse model. They must be rewritten from this lifecycle
before implementation. Activation (the PlayerContract apply) is required. Still open: the writer of the kind-2 round, the
gate fields' meaning, and the apply function. Notes: "Session 100: probes 95 and 96".

Track B/C, stage S1b, T7 A7. Written before implementation (CLAUDE.md "State acceptance criteria before changing anything").
Evidence: static reads only (IDA native.i64 copy, with assembly where Hex-Rays failed); notes
`private-reference/t7/a7/notes.md` "Session 99 (end)" and "Session 100 reads". No game capture covers these paths yet.
Baseline: C26b (c26b / c26boff). This stage changes the RNG stream, so it is a baseline change: **stop for approval** before
promoting it.

## 1. What the game does (static reading, probable unless stated)

1. **Trigger.** `UserClubTracker_DailyStepFirst` (0x140F05E60) runs first in `MLMode_DailyComponentsStep` block 1, only on a
   day with calendar event 6 (1 January). It walks the user squad's contracts (tracker write copy +0x68). A player is a candidate
   when `Date_DaysBetween(contract end, today) < 365`.
2. **Skips and counts, per candidate, in this order:** no 40-slot entry -> skip. Entry +8 != 0 -> skip. Record +0x13C bit 26 ->
   skip. List 2 holds the player with status 1 or 2 -> count B. List 2 holds the player with status 3 -> count A. Otherwise the
   user club's team rating (+1060 bits 16-22) <= 11, or score 0x140F7F230(player, club) > -20 -> open a request: entry +8 = 1,
   handle set 100 add, creator with a3 = 1, commit with a2 = 1, count A. Else entry +8 = 2, handle set 100 add, count B.
   After the walk, manager message 101 with (A, B) when either count is nonzero.
3. **Score 0x140F7F230** (no draws): 0x140F7C240 + 0x140F7CC70 - 20 x byte EditData +0x1789486 + 2 x (age + 5 x (club ranking
   byte +14 - 0x14156FC10(player) - 1)). Parts in the notes.
4. **Creator 0x140EFFCD0 (tracker, player, a3).** A PlayerContract for the user club. Wage = 0x140EEDD80 (stored +348 for
   record nibble 6, else `MLSetup_PlayerWage`). End date = event-5 month/day placed in today's ML season, year + term
   (0x140EE7740: nibble 3 -> 2; age <= 23 -> 3, 24-31 -> 5, 32-34 -> 2, >= 35 -> 1), plus 1 when event 5 already passed this
   season. Offer value = `Finance_Player_OfferValue`, floored at the current contract's value.
   Four options in the order kind 0, 2, 1, 3.
   - a3 != 0 (automatic): one `Below(100)` each, **unconditional**. Hit when p >= draw, with
     p = max(0, 5 x (18 - rA - rB)). rA and rB are the player's 1-based ranks in the user squad (plus the player if absent).
     rA: kind 0 age ascending; kind 1 age descending; kind 2 Finishing ascending; kind 3 GK Awareness (GK) or Defensive
     Awareness ascending, and p = 0 unless the player's registered position <= 3. rB: registered-position rating (condition 2)
     descending. Both orders come from MSVC `std::sort` (insertion sort at <= 32 elements, introsort above).
   - Hit: value = 0x141567D90(wage, kind, a3 == 0). Base 10, 20, 30 or 30 for kinds 0 to 3. On the automatic path add
     `1 + Below(10)`: this draw is **conditional on the hit**. value = trunc(base / 10000.0f x wage) in float, clamped to
     +-99,999,999, then `Finance_Clamp`. Miss -> 0.
   - a3 == 0 (UI, sub_140CC4450): no draws. Base + 10. Hit = the existing contract has that option.
5. **Commit 0x140F0B060 (a2 = 1).** The request goes to list 2 (buyer = user club, player on the tracker). Both round dates =
   today. Station message 0x10C0006 per round, so the contract is registered with status 1. No draws.
6. **Lapse.** Nothing on the CPU side answers a user-club renewal. On the next day the tracker step (block 1, already ported)
   sees list 2 status 1 with date_b < today and no status 4. It closes the slot: status 2, message 118, deferred
   unregistration. `UserAgentComponentBase`'s daily step (0x140F40860) would also lapse the same round. Its inbox is not ported
   (section 4). No contract is renewed: the contract still ends at expiry, as the port does today (`ml_day.cpp` contract expiry).

## 2. Caveats from the user's renewal instructions, settled or open

- (a) **Settled (static).** The automatic path is a request the user must answer. In an idle or headless run it lapses, and no
  contract changes. So no idle-audit roster change (the 11/18 invariant) can come from renewed contracts. Any such change comes
  through the RNG stream: 4 draws per request plus 1 per hit, on 1 January only.
- (b) **Not needed for this stage.** Activation apply functions (0x140F56C20 / F30 / 460 / 5A0) run only for status 4. No
  renewal reaches status 4 without a user answer. They stay unread until the scripted user command is in scope.
- (c) Message 101 (counts A and B) and message 118 are recorded in the tracker report. They are not rendered (S1d). The
  team-condition-fails branch (entry +8 = 2, count B) is ported.
- (d) Game evidence: a lookup of existing captures with the draw count on a 1 January is in progress. If none exists, a VM row is
  queued: draw count and message 101 on 1 January for a user club with expiring contracts. Until then the rule is static plus
  internal tests.

## 3. Reads still required before implementation (stop if any contradicts section 1)

1. The writer that resets 40-slot entry +8 to 0. Without one, a player asks only once per career. Also who fills the 40 slots
   and the +0x68 contracts for the user squad: `UserClub_Tracker_CreateSquadEntries` 0x140F087B0 / 0x140F0A230 (setup), and
   `MLUser_OnPlayerJoins` 0x140EF3DC0 (joins).
2. The direction of `Date_DaysBetween(a, b)`. An unsigned compare below 365 means past ends are excluded only when the result
   is end - today.
3. Consumers of handle set 100 (`MLOwner_HandleSet100_Update`, EditData owner +0x1674E90 +0xFA4) other than the tracker.
4. Kind 3's list membership: whether non-defenders enter list A (check line by line).
5. The table at EditData +0x1674D98 in 0x140F7C240 and the byte at +0x1789486 (World fields, or not yet held).

## 4. Implementation scope (stage 2b)

In scope:
- Tracker state: the 40-slot entries (player, +8 flag), the user squad's status-5 contracts with end dates, and handle set 100.
  Created at career setup and on joins as section 3.1 establishes. Removed on leaves.
- `daily_step_first` before `tracker_daily_step`, on event-6 days, with the score, the creator (both a3 modes as one function),
  the commit to list 2 and the report entries (message 101).
- Shared code: MSVC sort replicas, `ComAgent_PlanFlagsOfPlayer` (scout/club_plan), `Player_ClassCapped`, the registered-position
  rating, `MLSetup_PlayerWage`, `Finance_Player_OfferValue`, the season anchoring of `contract_offer_end`. No duplicate rules.
- Save/load: every new field is part of the save (version bump) and of the state hash.

Explicitly unsupported (fail closed, documented):
- The user's answer (accept, reject or counter: `UserClub_AnswerNegotiation`), activation of an accepted renewal, and
  contract options as stored contract state. a3 == 0 runs only in unit tests.
- `UserAgentComponentBase`'s inbox. This is safe only while no renewal is answered. The tracker closes the lapsed request
  first, in block order. Recorded as a residual.

## 5. Acceptance tests

- Unit: the creator's draw sequence for a fixed generator state. 4 x `Below(100)` in the order kind 0, 2, 1, 3, with
  `Below(10)` after each hit only. Hit and miss boundaries (p == draw hits). Kind 3 with position > 3: p = 0, draw still
  taken. a3 == 0: zero draws.
- Unit: rank with ties at <= 32 and at > 32 squad sizes, against the MSVC sort replica. Option value rounding (float trunc)
  and clamp.
- Unit: term table at ages 23/24, 31/32, 34/35 and nibble 3. End date when event 5 has and has not passed.
- Unit: candidate window (contract end 364 / 365 days ahead, past end). Each skip branch. Counts A and B. Message 101 only
  when nonzero.
- Unit: lapse. Request on 1 January. 2 January: the slot is closed (status 2), message 118, contract unregistered on the
  deferred date. Contract end and squad unchanged. Repeated rounds: none created automatically.
- Persistence: save and resume on 1 January after the request, and on 2 January. Results are identical to an uninterrupted
  run.
- Gates vs c26b / c26boff: the first divergence is on the first 1 January with a request (STEP and draw count attributed).
  Standard and idle five-season audits, scouting on and off. Report: requests per season, hits per option kind, messages
  101 / 118, lapsed = all, renewed = 0, expired contracts, squad retention. Report new invariant failures separately. Game
  evidence and internal tests are separated.
- No suppression of game draws, no fitting. C26b stays authoritative until approval.
