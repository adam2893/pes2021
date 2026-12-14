# UP1: the UI offer pre-check (criteria, 2026-12-14, session 127)

Source: Windows `sub_140EE44E0` (UI_TransferOffer_PreCheck, probable), IDA decompile with assembly checks; notes
`private-reference/t7/up1/notes.md` ("Session 127 reads"). PS4: no ps4ref pair for the function or its neighbours (session 126 note);
Windows is the source. Track C (port), static, probable.

## What the game does

The UI calls the pre-check before it lets the user start a command (UI_TransferOffer_Begin 0x140C77C70 for the offer commands: it builds
the draft only when the result is 1; otherwise it shows the message of the returned code). Arguments: the dispatcher command id, a message
string (out), the player, and the deal's contract vector (empty for a new offer). Result 1 = allowed, 0 = no tracker / no player record,
else a message code. The code is a variable written by a sequence of tests: the last true test wins.

## Port (src/game/ml/user_precheck.h)

`offer_precheck(const World&, int command, uint32_t player, const std::vector<uint16_t>& contracts)` returns `{Allowed | Code | Unsupported,
code, reason}`. It reads only; the dispatcher never calls it (the UI and the scripted user do). Decided paths, in the game's order:

1. EditData +0x1795DBC (`World::renewal_gate_word`) != 0: Unsupported (codes 19 and 21 and the command table 0x14298A7B0 depend on it;
   its meaning is unread; 0 in every probe).
2. Player index outside the World: code 0.
3. Commands 0xB, 0x13, 0xC, 0xD with no contracts (a new offer):
   - 18 when tracker list 0 holds exactly 5 negotiations (sub_140EE72F0 = 5 - |list 0|, equality test);
   - 0xB: the player's slot-0 team is valid and equals the user club's parent (team +0x628) -> 10; 0x13 / 0xC / 0xD: the same comparison
     without the validity test (assembly 0x140EE5671.., 0x140EE56F7.., 0x140EE57C2..: a club-less player matches the invalid parent);
   - 0xC: Date_DaysBetween(contract end, today) < 365 -> 14 (a player without a contract: Unsupported, the stored end word is not known);
   - 0xD: contract end before sub_1415708D0(kind 1, sub_14156ED10()) -> 15 (the dates below);
   - player +0x13C bit 26 -> 12 (after 10 / 14 / 15).
   With contracts: Unsupported.
4. Command 3 (accept an agreed purchase) with the slot's contracts (TeamContract and / or PlayerContract):
   - exchange players (TeamContract members): Unsupported;
   - user club squad: stored count + 1 > 40, or Team_SquadCountWithLoans(user club, 0, 1) + 1 > 40 -> 3;
   - transfer budget minus the TeamContract fee (0 without one) < 0 -> 4 (sub_140EECA00 mode 0);
   - wage headroom (Finance_WageHeadroom) minus the PlayerContract wage < 0 and the TeamContract has no loan date -> 5 (sub_140EEC4F0
     mode 0 without exchange players; a loan's buy-out PlayerContract replaces the wage only on loans, where 5 is not tested);
   - player +0x13C bit 26 -> 12;
   - the player has a slot-0 team: Team_SquadCountWithLoans(that team, 1, 0) - 1 < 11 or its stored count - 1 < 11 -> 2.
5. Every other command: Unsupported.

Team_SquadCountWithLoans (0x140EE2AA0), one shared implementation (`squad_count_with_loans`, ml/squad.h) also used by
`squad_change_allowed`: the roster count; for the user club the TransferManager mode-0 queue (`UserDeals::queued`) per deal (contracts up
to the first whose status is not 4): TeamContract dated before today -> skipped; exchange players n > 0: buyer not the user club -> +n - 1
(+n with keep_loaned_in), buyer the user club -> -n + 1 (-n with no_loaned_out); no exchange: buyer the user club -> +1 unless
(no_loaned_out and a loan date); else seller the user club -> -1 unless (keep_loaned_in and a loan date). PlayerContract only: dated before
today -> skipped; buyer the user club and !no_loaned_out -> +1. Then + loaned-out records unless no_loaned_out, - roster loaned-in unless
keep_loaned_in. Game kind 10 (Become a Legend) term: not ML, omitted.

sub_14156ED10: d = today if today has calendar event 5 or 8, else today + 1; while d has no event 9: stop if d - 1 has event 25, else
d + 1. (More than 366 steps or no calendar: Unsupported.) sub_1415708D0 kind 1 on date (y, m): m 6..9 -> (y+1, 1, 1); m 1, 2, 12 ->
(y, 7, 1); m 3..5 -> (y+1, 1, 1); m 10, 11 -> (y, 7, 1).

## Acceptance

- Unit tests per code: 18 at 5 / not at 4 or 6; 10 for 0x13 on a club-less player and not for 0xB; 12; 14 at 364 / 365 days; 15 on both
  sides of the date; 3 with a queued purchase making the 41st player; 4 / 5 at -1 / 0; 2 at a 12 / 11 seller; Unsupported for the gate
  word, exchange players, unknown commands. Last-true-wins order (10 then 12 gives 12).
- `squad_change_allowed` unchanged for every CPU club (no user term) and for the user club with an empty queue: gates SAME vs c27f / c27foff.
- Not claimed: the message strings, the UI's argument for command 3 (the slot's contracts: guess), commands 2 / 0x12 / others.
