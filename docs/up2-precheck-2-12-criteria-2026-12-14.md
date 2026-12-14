# UP2: UI pre-check for commands 2 and 0x12, and run_validated_command (session 128, 2026-12-14)

Track B (reads) and C (port). Static reading only (Windows decompile with assembly checks at the call sites; no capture). Notes:
`private-reference/t7/up1/notes.md` "Session 128 reads (continued)". Builds on UP1 (`docs/up1-offer-precheck-criteria-2026-12-14.md`).

## Reading (probable unless stated)

1. **The UI argument (UI object +0xA8).** sub_140CC5260 fills the negotiation screen through sub_140CC4730(obj, list, &+0xA0,
   &+0xA8, &+0xC0, &+0xC8): for the screen mode +0x98 = 8 list 0, 10 list 1, 7 list 1 (and list 2 into +0xD8). sub_140CC4730 walks the
   list's slots, takes the first slot whose subject (0x140EE39F0) is the object's player (+0x100), and copies that **whole tracker slot**
   (its vector of 56-byte negotiations) into +0xA8, its index into +0xA0, the slot's TeamContract (0x140EE2A50 kind 1, back 0) into
   +0xC0 and PlayerContract (kind 0, back 0) into +0xC8. 0x140CC6E80 passes +0xA8 as the pre-check's fourth argument for command 2
   (0x140CC71E7) and command 3 (0x140CC76E5). So the pre-check's contract argument for 2 and 3 is the tracker slot, not a list of contract
   ids; the pre-check itself derives the TeamContract and PlayerContract from it (0x140EE44E0 lines 264-272: kind 1 / kind 0, back 0,
   `xor r9d, r9d` at both call sites). Command 0x12 passes an empty vector (session 128 start).
2. **0x140EE3CE0 (slot, kind, back)** (UserClubTracker_SlotContract): kind != 0: the first negotiation in slot order whose round at index
   count - 1 - back (Negotiation_RoundRecordBack 0x140EE3B40) holds a live contract of that kind. kind 0: the same search gives a player
   P (0x140EE3840), then the first negotiation whose round at back is a PlayerContract of P: the same negotiation. back >= count: empty.
   0x140EE2A50 forwards its arguments unchanged (assembly; Hex-Rays drops them).
3. **UserClub_TrackerHoldsPlayer (ref, flag, back)** (0x140EE9BB0; the third argument is the round offset, not a list): the list is 0
   when the user squad holds the player (UserClub_SquadHoldsPlayer(ref, 0, 0)), else 1. For each slot of that list in order, the slot's
   TeamContract at `back` (0x140EE2A50(slot, 1, back)); when that contract's ref vector (payload +0x18, the exchange players;
   TeamContract_IncludesPlayer 0x140F41B40) holds the player, the answer is 1 (flag 0) or status in {4, 5} (flag != 0) and the walk
   stops; otherwise the next slot. The pre-check calls (ref, 0, 0) then (ref, 0, 1). **Code 9 therefore means: the player is already
   an exchange player in a live TeamContract of the list matching his side** (last or previous round). A plain incoming offer does not
   give 9.
4. **Command 2 branch** (0x140EE44E0 lines 588-600, 1014-1083), last true wins: 19 / 21 only with EditData +0x1795DBC != 0 (unsupported,
   as UP1); 18 when the player belongs to the user club (Player_BelongsToUserClub: state nibble 3; the reserve-link branch is invalid
   on vanilla teams) and list 0 holds five slots (UserClubTracker_FreePurchaseSlots == 0); 9 as above. Then, for a player of the user
   club (LABEL_235): when the slot's TeamContract has a valid loan date, 5 when UserFinance_WageHeadroomAfter(0, empty, player) < 0
   (headroom - (state 6 ? record +0x15C : MLSetup_PlayerWage(player, user club))), then 3 when the user club's squad + 1 > 40 or
   Team_SquadCountWithLoans(user, 0, 1) + 1 > 40. A player not of the user club (every squad player whose state nibble is not 3)
   takes LABEL_230: unless the slot's TeamContract pays the fee cap (Contract_TeamPaysFeeCap 0x140EE8A50, decompile: live, no loan
   date, fee >= UserOffer_FeeCap(player, seller) > 0) or holds exchange players, 2 when the user club's squad - 1 < 11 or
   Team_SquadCountWithLoans(user, 1, 0) - 1 < 11. (Session 128 correction during implementation: the first port treated this branch as
   unreachable; the IA2 boundary scenario hit it with an ordinary squad player.)
5. **Command 0x12 branch** (lines 955-967): 4 when UserFinance_BudgetAfterBuyOut(0, player) (0x140EECBD0) < 0: budget (EditData
   +0x16ECBF4) - v, v = the BuyOutOption (option 6) value of the last live loaned-in TeamContract (tracker +0x80, in order) whose
   player is the player; 0 when none (a later contract without the option keeps the earlier value). Then 5 when
   UserFinance_WageHeadroomAfter(0, empty, player) < 0 (as in 4). No other code.

## Acceptance

- `offer_precheck(w, t, command, player, slot)` takes the UI's slot instead of contract ids. New offers: a non-empty slot fails
  closed (as before with contracts). Command 3: TeamContract / PlayerContract from the slot (kind 1 / 0, back 0). Command 2 and 0x12
  as in the reading; tested at each boundary: 18 with five list-0 slots, 9 for an exchange player in the last and in the previous round
  and not for a plain incoming offer, 5 / 3 for a loan offer at the boundary, 0x12 4 / 5 at the boundary with the last-match rule.
- Shared helpers in ml/user_tracker: `slot_round_contract` (0x140EE3CE0) and the pre-check's `tracker_holds_player` uses it. The
  existing shortcut copies of `slot_team_contract` (identity round, user_answer.cpp, player_event_pick.cpp) are not changed in this
  step (their callers pass other arguments; recorded as an obligation).
- Fail closed (Unsupported): command 2 with exchange players or an undecidable fee cap (unknown tracker entries); 0x12 with a non-empty slot, with unknown tracker entries
  (`entries_known` false) or no user club; every other command id.
- `run_validated_command(w, t, cmd, r, rng)` (handoff section 6 conditions): builds the UI argument (offers: the command's player, empty
  slot; 3: list 0 slot `cmd.slot`; 2: list 1 slot `cmd.slot`; player = the slot's subject; 0x12: the player of `contract_a`, empty
  slot), asks offer_precheck and returns Validated (then `run_user_command` runs, unchanged), Rejected (a code other than 1, including
  0: nothing runs) or Unsupported (no UI argument or an uncovered branch: nothing runs). Tested: a rejected and an unsupported command
  leave the World byte-identical (save image) and draw nothing from the generator.
- The IA2 script calls run_validated_command for every dispatcher command.
- Gates: gates.sh default and off SAME vs c27f / c27foff (the pre-check is never called by the simulation).
