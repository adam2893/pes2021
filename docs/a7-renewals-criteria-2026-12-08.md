# A7 stage 2b: user-club renewal requests (acceptance criteria, rewritten 2026-12-08, session 101)

**Status: APPROVED FOR IMPLEMENTATION (user instruction of session 101: rewrite the contradicted criteria, then implement).** The
session-100 draft described a lapse model ("nothing answers, every request lapses, no contract changes"). Probes 51, 95, 96 and 97
disproved it. This version replaces sections 1.6, 2(a), 2(b), 4 and 5 of that draft. The other sections were kept and corrected.
Earlier text: `git show 28a4a0c:docs/a7-renewals-criteria-2026-12-08.md`.

Track B/C, stage S1b, T7 A7. Baseline: C26b (c26b / c26boff). This stage changes the RNG stream and the user squad's contracts, so it
is a baseline change: **stop for approval** before promotion. T7 stays disabled and unpromoted.

Evidence classes used below:
- **[game]**: observed in an original-game run (probes 51, 95, 96, 97; logs and dumps under `private-reference/probeNN`).
- **[static]**: decompile or assembly reading (IDA native.i64 copy; notes `private-reference/t7/a7/notes.md`, sections "Session 100
  reads" to "Session 101: probe 97").
- **[test]**: internal tests only.

## 1. The lifecycle (what the game does)

1. **Trigger [static, game].** `UserClubTracker_DailyStepFirst` (0x140F05E60) runs first in `MLMode_DailyComponentsStep` block 1,
   only on a day with calendar event 6 (1 January). It walks the user squad's in-force contracts (tracker write copy +0x68). A
   player is a candidate when `Date_DaysBetween(contract end, today) < 365` (unsigned: past ends excluded) [game: probes 51 and 95
   candidate counts 5 and 7 match].
2. **Skips and counts [static].** Per candidate, in order:
   - no tracker entry (40 slots at tracker data +0xB0, 16 bytes) -> skip;
   - entry state (+8) != 0 -> skip;
   - record +0x13C bit 26 -> skip;
   - list 2 holds the player (`HasPlayerWithStatus(.., 2, ..)` with the status set of count B) -> count B;
   - list 2 holds the player with the status set of count A -> count A;
   - otherwise, when the user club's team rating (+1060 bits 16-22) <= 11 or the score 0x140F7F230 > -20: entry state = 1, handle
     set add, creator (a3 = 1), commit (a2 = 1), count A;
   - else entry state = 2, handle set add, count B.

   After the walk, manager message 101 with (A, B) when either is nonzero [game: probe 51 message 101 on 2023-01-01 with counts 2
   and 3].
3. **Score 0x140F7F230(player, club) [static], no draws.** It is the sum of:
   - 0x140F7C240: the record +0x13C bits 18-24 (morale) minus the player's squad-meter byte (World::squad_meter), else the meter
     value;
   - 0x140F7CC70: the plan-flag weights of `ComAgent_PlanFlagsOfPlayer` (2 -> 30, 4 +20, 8 +10, 0x10 -10, 0x20 +10, 0x40 -20, bit 7
     -30; team invalid -> flags 0x80, or 8 when nibble == 1);
   - -20 x EditData byte +0x1789486 (a career setting, written with +0x1789485 / +0x1789487 by sub_140B47580; 2 in every dump);
   - 2 x (age + 5 x (club ranking byte +14 - 0x14156FC10(player) - 1)).

   0x14156FC10 = clamp(0, 9, (ClassCapped + 1) / 2 + (c - 3) / 2 + (registered-position rating - 55) / 10), with c = 1 (nibble 2),
   5 (nibble 1), else the player's team's ranking byte +14 (0 without a team); nibble 6 -> 0.
4. **Creator 0x140EFFCD0 (tracker, player, a3) [static; game for the end date and draw counts].** A PlayerContract for the user club:
   - wage = 0x140EEDD80 (record nibble 6 -> the stored wage +0x15C, else `MLSetup_PlayerWage(player, club)`);
   - end date = the event-5 month/day placed in today's ML season, year + term, + 1 when event 5 has passed this season. Term
     0x140EE7740(p, 2): nibble 3 -> 2; age <= 23 -> 3, 24-31 -> 5, 32-34 -> 2, >= 35 -> 1 [game: probe 51 p302 2028-08-31, p14051
     2024-08-31; probe 97 p302 2028-08-31, p296 2025-08-31];
   - offer value = `Finance_Player_OfferValue`, floored at the current contract's value.

   Four options, in the order kind 0, 2, 1, 3:
   - a3 = 1 (automatic): one `Below(100)` each, **unconditional**. Hit when p >= draw, with p = max(0, 5 x (18 - rA - rB)). rA and rB
     are the player's 1-based ranks in the user squad (the player appended when absent). rA: kind 0 age ascending; kind 1 age
     descending; kind 2 Finishing ascending; kind 3 GK Awareness (members at position 0) or Defensive Awareness ascending, and p = 0
     unless the player's registered position <= 3; kind 2 (Finishing) has p = 0 unless the player's line (sub_141513910 ->
     sub_141513880: position 1-3 -> 0, 4-8 -> 1, 9-12 -> 2, else 3) is 1 or 2 (session 101: missed by the first reading, found when
     the probe 95 p296 vector failed; the game's four probability functions run under pesemu on the dump give p296 0 / 0 / 50 / 0).
     The draw is always taken. rB: registered-position rating (condition 2) descending. Both orders come from
     MSVC `std::sort`.
   - On a hit: value = trunc(base / 10000.0f x wage) in float, base = 10 / 20 / 30 / 30 for kinds 0 to 3, plus `1 + Below(10)` on
     the automatic path (**conditional on the hit**), clamped to +-99,999,999, then `Finance_Clamp`. A miss gives 0.
   - a3 = 0 (UI): no draws, base + 10, hit = the existing contract has that option.

   [game: draws per request 5, 4, 4, 4 (probe 95) and 4, 4, 4, 5 (probe 97) = 4 + hits; the draw values are test vectors.]
5. **Commit 0x140F0B060 (a2 = 1) [static, game].** The request goes to list 2. Round {kind 1, A = B = today}. 0x10C0006 is posted to
   the sale object and dispatched **synchronously inside the commit** [game: probe 97].
6. **The player's answer [game + assembly].** `ComAgent_AnswerOffer` (0x140F2E780) runs for each request. On a day with calendar
   event 6 or 3, the player's tracker entry state is 1 (just set in 2), so `sub_140F2D830` returns nonzero. AnswerOffer then
   returns **3** (assembly 0x140F2E8CA -> 0x140F2EAAD; Hex-Rays showed 2). **No draw is taken** [game: probe 97, xorshift state
   equal at AnswerOffer entry and at the next append].
   `ComAgent_PostNegotiationToStation` stores status 3 on the contract and appends round {kind 2, A = today, B =
   Calendar_NextContractWindowEnd(today) = 31 January} [game: probes 96 and 97]. The acceptance-probability model (sub_140F7DE50 and
   its terms) is not on this path. It is read and recorded in the notes, and not ported.
7. **No lapse before the window end [game, static].** The tracker step's lapse test D uses the last round's B = 31 January, so
   nothing closes in January [game: probe 95/96 no CloseSlot on list 2].
8. **Automatic acceptance on 31 January [game, static].** `sub_140F04540` runs on a calendar event-5 or event-8 day. It requires
   EditData +0x1795DBC == 0 and byte +0x181ED29 == 0; both were 0 every day of probes 95 to 97, and their meaning is unread. It walks
   list-2 slots from last to first. For each negotiation it reads the last round: kind 1 -> skipped; contract status 2 / 4 / 5 ->
   skipped; otherwise the contract id is collected. When any id is collected and the player has a tracker entry:
   - `UserClub_AnswerNegotiation(id, list 2)` for each id: status 3 (unless 4); status date = today, + 1 day when sub_141571A90(today)
     == 0, or the next window start when the window is closed;
   - then `SdComponent_PostDeal_B(2, slot, Date_Invalid)`: status 4, then the deal is posted. In the same call PostDeal_B resets the
     player's tracker entry state to 0 (line 929, list 2).
9. **Application, the same day [game].** The deal goes to `TransferManager_ExecuteDeal` (0x140F13A40) synchronously on 31 January:
   - record +0x138 (contract end) = the creator's end date [game: probe 97 watchpoints, p302 -> 2028-08-31, p296 -> 2025-08-31;
     probe 51 by 1 February];
   - record +0x15C (wage) = the creator's wage [static];
   - record +0x144 bit 30 = (offer value > 0) [static].

   Options are not written to the record.
10. **In force [static].** `ContractStation_DailyActivate`: status 4 -> 5 when today >= the status date. The PlayerContract apply
    (0x140F56C20) keeps the contract registered while today <= its end, else it is unregistered. The tracker step then sees status 5
    on the slot (R) and empties it without a message.
11. **Requests that do not reach acceptance [static].** The entry state stays 1 or 2 until the player leaves (`MLUser_OnPlayerLeaves`
    resets it). So a player is asked at most once until an accepted renewal or a departure. The handle set (EditData +0x1675D34, 100
    entries) is cleared on calendar event-31 days. Its readers are not established.

## 2. Settled questions from the earlier draft

- (a) The automatic path is not a request the user must answer. In a headless or idle run every request is answered 3 and accepted
  on 31 January, unless the gate fields are set or a guard intervenes. Renewals change contract ends and wages, so the idle-audit
  roster changes (expiries avoided) are game behaviour, attributable to this stage.
- (b) Activation is needed. It is the ExecuteDeal write (1.9), not the station apply.
- (c) Message 101 (A, B) is reported, not rendered (S1d). Message 118 is not expected for renewals (no lapse).
- (d) Game evidence exists for the trigger, counts, candidates, draw counts and values, answer, round dates, acceptance date and
  end dates. Wage and +0x144 bit 30 are static only.

## 3. Starting-state differences: probe 51 vs probes 95 / 96 / 97 (not a defect)

Same user club (index 10, handle 0x19C00A), different lineages:

| | Probe 51 | Probes 95 / 96 / 97 |
|---|---|---|
| Roster | 32 (adds p7427, p10772, p14055, p17199, p17212, p17213; lacks p1024) | 27 |
| Team rating byte | 32 | 27 |
| p296 contract end | 2027-08-31 | 2023-08-31 |
| p303 contract end | 2028-08-31 | 2023-08-31 |
| Candidates | 5 | 7 |
| Requests (A / B) | 2 / 3 | 4 / 3 |

Both runs skip the same three young candidates (p17200 23, p960 26, p12430 18). Files: `private-reference/t7/a7/s101_cands51.txt`,
`s101_cands95.txt`.

## 4. Implementation scope (stage 2b)

In scope:
- Tracker entries: the 40-slot per-player state (0 / 1 / 2) for the user squad, created at career setup and on joins as the squad
  entries are, reset on leaves and by an accepted renewal. Persistent (save and state hash).
- `daily_step_first` on event-6 days before `tracker_daily_step`: candidates, skips, score, creator (one function for both a3 modes),
  commit to list 2 with the two rounds and status 3 (the answer of 1.6, as the guarded deterministic branch only), report message
  101.
- `add_negotiation` list 2 (today `Unsupported`): read the list-2 insertion branch of `UserClubTracker_AddNegotiation` first; append a
  slot otherwise, and record the reading.
- Automatic acceptance on event-5 and event-8 days, with the two gate fields held as World state (default 0; loaded from EditData
  when a dump is the source), the status-4 transition, the entry reset and the record writes of 1.9 (end, wage) through the existing
  player contract fields. Record +0x144 bit 30 is not held by the World: it is reported, and noted as a residual (no consumer read).
- Reuse: the MSVC sort replicas, `ComAgent_PlanFlagsOfPlayer` (scout/club_plan), `Player_ClassCapped`, the registered-position rating,
  `MLSetup_PlayerWage`, World::squad_meter, the club ranking, the contract-end season anchoring (ml/contract_offer), the existing
  tracker / station / transaction code. No duplicate rules.
- The setting byte +0x1789486 is World state next to the other settings bytes, loaded like +0x1789485 / +0x1789487.
- Save and load: every new field is part of the save (version bump to 17) and the state hash.

Explicitly unsupported (fail closed, documented):
- The UI renewal command (a3 = 0, `sub_140EE13C0` case 0x14) and user answers (accept, decline). The a3 = 0 creator runs in unit
  tests only.
- The acceptance-probability path of `ComAgent_AnswerOffer` (any request whose entry state is not 1 on an event-6 or event-3 day).
  Such a request cannot be produced in this stage. If the guard does not fire, fail closed with an assertion, never with a guess.
- Offer value (`Finance_Player_OfferValue`): its only consumers on this path are record +0x144 bit 30 and the value term of the
  probability model. It is reported as unknown. It is not computed, and it is not invented.
- Option consumers (whether options pay anything) are not read. The values are kept on the contract.

## 5. Acceptance tests

Game vectors first:
- **Creator draws [game].** From the probe 95 dump `edit95_create.bin` (1 January 2023, taken at the first creator entry) and the
  logged xorshift states (`run95.log` B95_RNG_CREATE / COMMIT), the creator for p296, p302, p303 and p14051 (in that order) must take
  exactly 5, 4, 4 and 4 draws and reproduce each COMMIT state exactly.
- **Score and selection [game].** On `edit95_create.bin`: the 7 candidates are found; the score is > -20 for p296, p302, p303 and
  p14051 and <= -20 for p17200, p960 and p12430 (rating byte 27 > 11), giving counts (4, 3). On probe 51 dump 2 (`edit51_2.bin`):
  5 candidates and counts (2, 3) with p302 and p14051 requested. The two runs give six independent selection checks. Report the
  computed score values.
- **End dates [game].** p302 -> 2028-08-31, p14051 -> 2024-08-31 (probe 51); p296 -> 2025-08-31 (probe 97).
- **Lifecycle [game + test].** For a request on 1 January:
  - rounds {1, 1 Jan, 1 Jan} and {2, 1 Jan, 31 Jan}, status 3, no extra draw;
  - no close on 2 January to 30 January;
  - on 31 January status 4, the record end and wage written, entry state 0;
  - from the activation, status 5, then the slot emptied by the tracker step.

Internal tests:
- Option rank ties at <= 32 and > 32 squad sizes (MSVC sort replica).
- The hit boundary (p == draw hits).
- Kind 3 with position > 3: p = 0 and the draw is still taken.
- a3 = 0: zero draws.
- Option value rounding and clamp.
- The term table at ages 23 / 24, 31 / 32, 34 / 35 and nibble 3.
- End date with event 5 passed and not passed.
- Candidate window: 364 / 365 days, and a past end.
- Each skip branch.
- Message 101 only when a count is nonzero.
- Gate fields nonzero: no acceptance, and the request then lapses on 1 February through D (status 2, message 118).
- Entry state 1 / 2 persists, so no second request next season until the player leaves.
- Persistence: save and resume on 1 January after the requests, on 15 January and on 31 January before the acceptance. Each resumed
  run must be identical to an uninterrupted run (state hash, steps).

Gates against c26b / c26boff:
- Report the first divergence: expected on the first 1 January with a request (STEP, draws attributed to the creator).
- Run the standard and idle five-season audits, scouting on and off.
- Report requests per season, hits per option kind, accepted renewals, end-date and wage changes, contracts no longer expiring,
  squad retention, and new invariant failures separately.
- Keep game evidence and internal tests apart.
- No suppression of game draws and no fitting. C26b stays authoritative until approval.

## 6. Residuals (tracked)

- The meaning and writers of the gate fields EditData +0x1795DBC and +0x181ED29.
- The writer of entry state 3 (tested by 0x140F03F20).
- The readers of the handle set.
- Record +0x144 bit 30's consumers.
- The offer value.
- Option consumers.
- The acceptance-probability model (read, not ported).
- The UI path.
- The tracker step entry did not run on every calendar day in probes 96 / 97. The stage-2a port runs it once per date; this matters
  only for dates the game skips (not 1 January or 31 January, both observed).
