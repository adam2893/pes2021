# A7 item 4, path E: execution of an agreed user purchase (criteria, 2026-12-09, session 104)

Plan: `docs/a7-item4-plan-2026-12-09.md`. Reading: `private-reference/t7/a7/notes.md` "Session 104" (static, IDA, one reading; addresses
there). Evidence classes are kept apart: **static** (decompile reading), **internal test** (port tests), **runtime** (VM capture).
Nothing below is runtime-observed yet. Gates C27a / c27aoff must stay SAME (no gate configuration makes a user deal).

## 1. Ordered effects of the game (static, probable unless marked)

The user accepts an agreed purchase (tracker list 0 slot: one PlayerContract and one TeamContract) through the user command dispatcher
case 3. In order:

1. **Answer, PlayerContract** (UserClub_AnswerNegotiation, list 0): skipped when the round is the user's own proposal (gate). Status 3
   unless already 4; status date = activation date (D below). **Finance, kind 0:** the new wage is reserved: player not yet at the user
   club (or on loan) -> pending-signings entry {player, wage} (first free of 34; silently dropped when full) and the wage-commitment
   field (+0x16ECC0C) += headroom change; player already ours -> commitment += old wage - new wage. Slot updated. No new round (a4 0).
2. **Answer, TeamContract:** the same status / date. **Finance, kind 1, user buyer:** last-fee field (+0x16ECBF8) = clamp(-fee);
   transfer budget += clamp(-fee) (saturating at +-99,999,999); each exchange player's wage into the pending signings and commitment;
   ledger entry {ref, -fee, kind 1 / 2 loan / 8 exchange}. **No funds check:** the budget may go negative.
3. **PostDeal_B (list 0, date invalid):** every negotiation of the slot: last-round contract status 4 with date D; other negotiations on
   the same subject: status 2 and slot-closed message 0x10C000E each. D = today; + 1 day when sub_141571A90(today) is false (meaning
   not read); the next window start when the window is closed. The five-entry list-0 table entry for the subject is cleared. Message
   0x10C0007 to the station (0x10C0009 in an unread sub-case, see 3.).
4. **Station relay (PostDeal_C):** keeps the status-4 contracts only; forwards them to the TransferManager.
5. **ExecuteDealList, mode 0:** any contract dated on or before today -> execute now; else queued and executed by RunDueDeals on its
   date (daily components step, fifth block).
6. **ExecuteDeal_Mode0:** all removals (MLTransfer_Player_RemoveFromTeam), then all additions (AddToTeam: state 0, wage and contract
   end from the PlayerContract, team slot 0; Team_Squad_AddPlayer does not append to a squad of 40, the record still points at the
   club). Loan history for a loan. Manager message 28 for each move into the user club. 0x10C0015 (deferred) for moves out of, then
   into, the user club: SdComponent sets status 7 on the player's held contract; the user handlers value the joiner in the squad meter.
   Development phase reset (PhaseAfterMove); loan terms for a loan.
7. **Station activation (daily, after the execution):** status 4 with today >= D -> 5; apply by kind writes no player field; status-5
   or status-7 contracts are unregistered by the apply result or in the same pass.

No squad-size, funds, eligibility or registration check exists on steps 1-7. Any such check is on the offer side (path U, unread) or
in the UI (not read).

## 2. Port design (reuse; no parallel implementation)

- **Command entry:** a platform-independent `ml::run_user_command(World&, const UserCommand&, ...)` mirroring the game's dispatcher
  (`sub_140EE13C0`) with its case ids. This stage implements case 3 (accept purchase) and routes case 4 (accept renewal) through the same
  shared steps; other ids return `Unsupported`. UI, scripted tests and headless runs call the same function. (Decision point, see 5.)
- **Shared steps** (ml/user_tracker / ml/user_renewal): `answer_negotiation` and `post_deal_b` become functions used by both the
  automatic renewal acceptance (stage 2b, unchanged results) and the command.
- **Finance:** `World::finance` gains the two display fields (+0x16ECBF8, +0x16ECC0C) and the ledger (100 x {ref, amount, kind});
  pending signings reuse `finance.pending`; budget changes reuse the existing clamp. Save version bump (v19) for the new fields.
- **Execution:** the Mode0 move (remove, add, phase, loan) moves from `scout/club_pass.cpp execute_deal` to one shared function in
  `ml/player_moves` used by the club pass and the user deal (same code path, gates SAME). User-club handlers reuse
  `update_meter_after_returns`'s joiner valuation and the leaver handler.
- **Contract payload (settled 2026-12-09, session 105):** TeamContract 48-byte payload: +0 seller team handle, +4 subject player ref
  (8 bytes: u16 record index, u32 player id), +0xC unread (equal to +0x10 in all six logged team contracts), +0x10 fee, +0x14 loan date,
  +0x18 player-ref vector (TeamContract_IncludesPlayer; CommitAnswer treats its entries as exchange players). The buyer is not in the
  payload: it is the negotiation's offer data +8 (Offer_Buyer 0x140ADF6C0). PlayerContract: +0 player ref, +8 end date, +0xC wage,
  +0x10 offer value. Evidence: probe 98 `run98a.log` lines 2961-2964: each `SCP` line is the payload of the `SC` line above it. The
  session-104 note paired contract 0x21 with the `0000014a ...` line, which belongs to contract 0x24; that pairing was wrong, and there
  was no contradiction. Contract 0x20 (TeamContract) `001fc1e7 000036e7 0001fba9 00052a26 00052a26` and 0x21 (PlayerContract)
  `000036e7 0001fba9 1f0807e7 0000ab29 000a08bf` carry the same ref (index 0x36E7, id 0x1FBA9). Same pattern for 0x19 / 0x1E and
  0x1C / 0x1F. +0 = seller: Offer_Seller (0x140B510B0) reads +0 and IsOwnProposal compares it with the user club (decompile); in
  `edit98a_d1.bin`, team record 487 (handle 0x1FC1E7) holds Davies in its roster and record 10 (0x19C00A) holds player 0x12C (dump,
  one capture). Fee at +0x10: 338,470 for Davies (not cross-checked against the UI). Confidence: probable (static plus one dump).
- Manager messages 28 / 66 and 0x10C000E are reported in `DealsReport` (posting is S1d), as the tracker already does.

## 3. Unsupported (explicit, never substituted)

Commands 5 / 0x11 (sub_140F034D0), 0x12, the 0x10C0009 / ExecuteDeal_B sub-case (v105), user loans' ApplyLoanTerms, the UserAgent
0x10C0015 handler, refunds on later failure (sub_140EFDA70), the meaning of sub_141571A90. A command reaching one of them returns
`Unsupported` with no state change.

## 4. Acceptance criteria (fixed before code)

- **E1 (static):** section 1 in notes and seeds (`db/seeds/a7s104.tsv`), with confidences. Done at "probable" for steps 1-7 except the
  listed unreads.
- **E2 (internal test, success):** a fixture with an agreed list-0 slot (PlayerContract + TeamContract, user buyer, dated today); the
  command produces exactly section 1's effects in that order: statuses 3 then 4 then 5 / unregistered on activation; pending signing;
  budget -fee; +0x16ECBF8 = -fee; ledger entry; seller squad loses, user squad gains the player; record team slot, state 0, wage, contract
  end; phase reset; squad meter entry; competing negotiation closed (status 2, 0x10C000E reported); manager message 28 reported. A
  World diff shows no other change. RNG: no draw (none on the path; asserted by generator state equality).
- **E3 (internal test, boundaries):** (a) D in the future (window closed): no move today, executed by the daily step on D; (b) fee larger
  than the budget: executed, budget negative (no check, as read); (c) the fee amount clamped to +-99,999,999 (session 105: the budget itself is an int32 sum and
  does not saturate there; corrected from "budget saturation"); (d) pending table full (34):
  entry dropped, rest unchanged; (e) user squad of 40: player removed from the seller, not appended, record points at the user club,
  issue reported (as read; no substitute); (f) unsupported sub-case: `Unsupported`, no change.
- **E4 (invalid / repeated):** (a) unknown slot or contract ids: no change; (b) the user's own proposal (gate): that answer is skipped, but the dispatcher still runs PostDeal_B, so the deal executes without
  that answer's finance step (session 105 reading of case 3; corrected from "no change"); (c) the same
  command again after execution: the reading gives no guard (answer -> status 3 unless 4, PostDeal_B -> 4, PostDeal_C keeps it), so
  a same-day repeat charges and moves again; recorded as "static, unverified" (the UI may prevent it; session 105, corrected from
  "no second move"); (d) a contract with status 2 / 3 (lapsed or refused): the
  reading gives answer -> 3 then PostDeal_B -> 4, i.e. the game would execute it; the test records that reading and is marked
  "static, unverified" until E5 or a probe confirms it.
- **E5 (persistence):** save immediately before the command and after it (before and after the activation day); load and continue:
  identical World (P98 pattern), including the queued deal of E3(a).
- **E6 (runtime, VM):** one completed user purchase captured (VM queue row to add): budgets, pending signings, +0x16ECBF8, ledger, contract
  statuses and dates, squads, record fields, in order; compared with E2. Variants not captured (loans, exchanges, future-dated, full
  squad) stay "static" in the report.
- **E7 (gates):** full gates.sh before merge; C27a / c27aoff SAME; the renewal path's results unchanged.

## 5. Decision (user, 2026-12-09, session 104)

Mirror the dispatcher: new `ml/user_commands.{h,cpp}`, `ml::run_user_command(World&, const UserCommand&)` with the game's case ids;
cases 3 and 4 through shared `answer_negotiation` / `post_deal_b`; other ids `Unsupported` with no state change.

## 6. Session 105 status

Implemented on branch `a7-path-e`: step 2 (74bc50f, Mode0 moves shared), step 3 (1693a61, finance writers, ledger, save v19), step 4
(0fdeb2d, `ml/user_commands`), step 6 (fb98d06, the renewal answer's finance step). Tests: `user_finance_unit`, `user_commands_unit`
(E2-E5), `user_renewal_unit` U5. Reading additions (activation date rule, the v105 condition, RunDueDeals order, the 0x10C0015 join
handler) are in FINDINGS "session 105". E6 is VM queue row 24 (probe 99, designed, not staged).

## 7. Session 106 status (2026-12-10)

C27b / c27boff are the authoritative references (user, session 106); C27a / c27aoff stay historical. Path E: implementation merged,
runtime verification pending.

- Gates at master 5dc59e2, main tree with the sqlite db: s106 against C27b and s106off against c27boff, 138 of 138 passed, 0 skipped,
  everything SAME.
- E6: probe 99 (VM row 24) phase 1 staged 2026-12-10 (slot ML00000001 = the 26 June 2022 save, backup save-backup-pre-probe99). The
  user plays phase 1 without the debugger up to the final confirmation, saves; stage99b.ps1 then keeps that save and creates the task.
  Scripts: private-reference/probe99.
- Finance fields (branch a7-finance-fields, one commit per effect; measured in FINDINGS "session 106"): creation clear, monthly zeroing,
  the 1 July ledger clear, the dump load, and (pre-existing gap) the 1 July pending-signings clear.
- Repeated acceptance (E4(c)) stays unverified. Command eligibility and upstream restrictions are investigated in path U; no low-level
  execution guard is added.

Open queue (research and implementation; none substituted, a command reaching one returns `Unsupported`):
- Section 3 items: commands 5 / 0x11 (sub_140F034D0), 0x12 (sub_140EFDCA0), the 0x10C0009 / ExecuteDeal_B sub-case (v105), user loans
  and TransferManager_ApplyLoanTerms, exchange players, a user seller, refunds on a later failure (sub_140EFDA70, also the only writer of
  +0x16ECC00 other than zero).
- Move-message side effects not ported (reported per deal by `run_user_command`): the SdComponent 0x10C0015 handler 0x140EFC120 (joiner:
  MLUser_OnPlayerJoins, the held-contract map with old contract status 7, manager messages 65 and 28, message 54, the handle-set add, the
  +0x1719B94 scan, lines 600-751 unread; leaver: MLUser_OnPlayerLeaves, status 7, messages 31 / 35), the UserAgent 0x10C0015 handler,
  UserPlayerTransferMessage (kind 10), message 66 for moves touching neither club.
- Finance: whether the game removes each pending signing with its move or clears the table on 1 July; the ledger's 1 July clearing site;
  the 40-entry array at block +0x1C60 and the 10-entry array at +0x248C; +0x16ECBFC (only ever set to 0 in the code read).
- E6 result (probe 99, FINDINGS "session 106"): save-level only (the UI confirm did not call the dispatcher). Budget, ledger and rosters
  agree with the port; the pending entry is freed by the move (port changed, c5bbb49); last fee and wage commitment are reset by the coach
  consumer at an unread trigger (not ported). Acceptance-time state and the execution date remain uncaptured: probe 99b.
- E6 complete (probes 99b / 99c): the UI confirm calls AnswerNegotiation x2 and PostDeal_B directly; order, statuses, D, finance and the
  move agree with the port; the join's InitTraining (23 draws) is now ported (720647d). Residual: last fee / wage commitment reset during
  the next day step (coach consumer, trigger unread; not ported).
