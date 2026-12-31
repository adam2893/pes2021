// Squad changes that keep a club's formation slot map (Team::slots, formation record +0x220: roster index per slot, first 11 start) in step with
// its roster. Every roster mutation of the ML driver goes through these two, by way of the World overloads at the end (which also keep
// the player's club slot).
//
// Removal, verified game algorithm (read, Ghidra 2026-11-18): Team_Squad_RemovePlayer 0x1415720D0 first calls 0x141268AE0, which finds the player's
// squad index k, shifts every later squad entry down one and decrements the count; then, called with the transfer flag set (as
// MLTransfer_Player_RemoveFromTeam 0x140F142B0 does), it walks the 40 slot bytes: the slot holding k becomes 0xFF, every entry above k loses one.
// With more than 10 players left it then calls Team_AutoSelectLineup (0x1414FF0E0) in its repair mode (context mode 1, read 2026-11-23 and
// ported as match::repair_lineup_slots): the World overload below (remove_and_repair) does exactly that. The Team-only overload is the old
// renumber, close and first-bench refill, kept for its unit test; no game path uses it.
// Addition, read: Team_Squad_AddPlayer 0x141571EC0 appends the ref at index count and increments it, touches no slot byte, then calls
// Team_AutoSelectLineup (mode 1 for the user's team, mode 3, the full rebuild match_day.h ports, otherwise; the mode source is read, the rebuild's
// non-XI output is not).
//
// matches observed game behaviour (dumps, daily July 2021 probe 42, 38 consecutive pairs): of the clubs that only lost players, 456 of 459
// with all starters kept equal the renumbered map with slots 11..39 closed up (the compaction is not in the code read above; it is the lineup
// finaliser's); 262 of 264 with one starter gone equal it with one bench entry moved into the vacated starting slot (the entry chosen is not
// the first bench entry: 49 of 314 over both probes; which one is the unread scoring). Every player added is present in the slot list afterwards
// (913 of 913), but 0 of 860 clubs that only gained players keep their map: the full rebuild reorders it.
// ours: the refill picks the first bench entry (else the lowest roster index not in the map) and the add puts the new player in the first free
// slot after the bench; neither reproduces the game's choice, they keep the map valid until the club's next CPU match rewrites it.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

#include "ml/dev_phase.h"
#include "ml/shirt_numbers.h"
#include "ml/user_precheck.h"
#include "ml_day.h"

namespace pes::ml {

namespace squad_detail {
inline constexpr uint8_t kEmpty = 0xFF;
// Team_Squad_RemovePlayer's slot walk with the transfer flag (disassembly 0x141572200-0x1415722E9, 2026-11-26): over the 40 slot bytes,
// the slot holding the removed index k becomes 0xFF; an entry v above k becomes v - 1, and the captain byte (+0x251) equal to v is lowered
// with it, once. A captain equal to k is left as it is (it then names the next player; the repair's Lineup_FinaliseA decides). The six
// set-piece takers (+0x248) and those who join the attack (+0x24E) are renumbered the same way.
inline void renumber_after_removal(Team& t, size_t k) {
  bool captain_done = false;
  std::array<bool, pes::team::kTakers> taker_done{};
  std::array<bool, 3> join_done{};
  for (uint8_t& s : t.slots) {
    if (s == kEmpty) continue;
    if (s == k) { s = kEmpty; continue; }
    if (s < k) continue;
    if (!captain_done && t.captain == s) { t.captain = uint8_t(s - 1); captain_done = true; }
    for (size_t i = 0; i < taker_done.size(); ++i)
      if (uint8_t& taker = t.tactics.takers[i]; !taker_done[i] && taker == s) { taker = uint8_t(s - 1); taker_done[i] = true; }
    for (size_t i = 0; i < join_done.size(); ++i)
      if (uint8_t& join = t.tactics.joins[i]; !join_done[i] && join == s) { join = uint8_t(s - 1); join_done[i] = true; }
    --s;
  }
}
inline void close_bench(Team& t) {  // slots 11..39: entries in order, empty ones last
  std::stable_partition(t.slots.begin() + 11, t.slots.end(), [](uint8_t s) { return s != kEmpty; });
}
inline void refill_starters(Team& t) {  // ours (see above); only with more than 10 players, like the game's call
  if (t.roster.size() <= 10) return;
  for (size_t h = 0; h < 11; ++h) {
    if (t.slots[h] != kEmpty) continue;
    if (t.slots[11] != kEmpty && std::find(t.slots.begin(), t.slots.begin() + 11, t.slots[11]) == t.slots.begin() + 11) {
      t.slots[h] = t.slots[11];
      t.slots[11] = kEmpty;
      close_bench(t);
      continue;
    }
    for (size_t k = 0; k < t.roster.size() && k < kEmpty; ++k)
      if (std::find(t.slots.begin(), t.slots.end(), uint8_t(k)) == t.slots.end()) { t.slots[h] = uint8_t(k); break; }
  }
}
}  // namespace squad_detail

// Removes `player` from the club's roster and renumbers the slot map as the game does. False when he is not in the roster.
inline bool roster_remove(Team& t, uint32_t player) {
  const auto it = std::find(t.roster.begin(), t.roster.end(), player);
  if (it == t.roster.end()) return false;
  const size_t k = size_t(it - t.roster.begin());
  t.roster.erase(it);
  squad_detail::renumber_after_removal(t, k);
  squad_detail::close_bench(t);
  squad_detail::refill_starters(t);
  return true;
}

// Writes a CPU match's starters (roster index per slot, -1 = none) into slots 0..10 the way the game's map stays: the dumps hold a map that is a
// permutation of the roster in every club (1,110 of 1,110, probes 42 and 51), so the old bench order is kept minus the new starters, then the
// players the map did not hold. ours: the game's finaliser decides the bench order (unread); the XI itself is the ported auto lineup.
inline void set_starters(Team& t, const std::array<int, 11>& xi) {
  std::array<uint8_t, 40> next;
  next.fill(squad_detail::kEmpty);
  std::array<bool, 256> used{};
  size_t n = 0;
  for (size_t k = 0; k < 11; ++k) {
    next[k] = xi[k] >= 0 && size_t(xi[k]) < t.roster.size() && !used[size_t(xi[k])] ? uint8_t(xi[k]) : squad_detail::kEmpty;
    if (next[k] != squad_detail::kEmpty) used[next[k]] = true;
  }
  n = 11;
  for (uint8_t s : t.slots)
    if (s < t.roster.size() && s < 255 && !used[s] && n < 40) { used[s] = true; next[n++] = s; }
  for (size_t k = 0; k < t.roster.size() && k < 255 && n < 40; ++k)
    if (!used[k]) { used[k] = true; next[n++] = uint8_t(k); }
  t.slots = next;
  squad_detail::refill_starters(t);
}

// Appends `player` to the roster (index = old count, as the game's add does) and gives him a slot.
inline void roster_add(Team& t, uint32_t player) {
  t.roster.push_back(player);
  if (t.roster.size() > squad_detail::kEmpty) return;
  const uint8_t idx = uint8_t(t.roster.size() - 1);
  if (std::find(t.slots.begin(), t.slots.end(), idx) == t.slots.end()) {
    const auto free_slot = std::find(t.slots.begin() + 11, t.slots.end(), squad_detail::kEmpty);
    if (free_slot != t.slots.end()) *free_slot = idx;
  }
  squad_detail::refill_starters(t);
}

// The ML driver's entry points: the list edit above plus the player's team slot 0 (PlayerRecord +0x12C, Player::team0), as
// MLTransfer_Player_AddToTeam (0x140F13E90) and MLTransfer_Player_RemoveFromTeam (0x140F142B0) do (read 2026-11-18; Player_SetTeamSlot 0x1414C04D0):
// joining a club sets slot 0 to it (a loan: the holding club), leaving one sets it invalid. Only club teams own slot 0: the national squads use
// slot 1 and the exhibition sides keep their players' clubs (dumps: 0 exceptions in six). Every roster change of src/game/ml goes through these.
// Team_Squad_RemovePlayer (0x1415720D0) with the transfer flag: removes `player` (a record index) from the roster,
// renumbers the slot map (slot k becomes empty, entries above k lose one), then, with more than 10 players left (team +0x424 bits 16-22
// above 10), Team_AutoSelectLineup in context mode 1 with cap 0x17 (match::repair_lineup_slots). With 10 or fewer the map keeps its hole
// and its order. False when the player is not in the roster.
bool remove_and_repair(const World& w, Team& t, uint32_t player, const pes::team::RatingTables& rating);

inline constexpr uint32_t kNoTeamSlot = 0xFFFFFFFFu;  // Team_InvalidHandle as the dumps hold it

// Team_SquadCountWithLoans (0x140EE2AA0; docs/up1-offer-precheck-criteria-2026-12-14.md): the roster count; for the user club plus its
// agreed deals waiting in the TransferManager mode-0 queue (UserDeals::queued, dated today or later); plus the club's loaned-out records
// (+0x14A bit 0, +0x160 the club) unless `no_loaned_out`; minus the roster's loaned-in players unless `keep_loaned_in`. The game's int
// result, returned as its unsigned word (callers compare it unsigned). The Become a Legend term (game kind 10) is not ML and is omitted.
uint32_t squad_count_with_loans(const World& w, const Team& tm, bool no_loaned_out, bool keep_loaned_in);

// Team_SquadChangeAllowed (0x140EE8380) through Team_SquadCountWithLoans: the squad + delta must stay within 11 (delta < 0) and 40
// (delta > 0), both as the roster count and as squad_count_with_loans (a loss: (1, 0); a gain: (0, 1)). No team -> allowed.
inline bool squad_change_allowed(const World& w, const Team* tm, int delta) {
  if (!tm) return true;
  const uint32_t n = uint32_t(tm->roster.size());
  if ((delta < 0 && n + uint32_t(delta) < 11) || (delta > 0 && n + uint32_t(delta) > 40)) return false;
  if (delta < 0 && squad_count_with_loans(w, *tm, true, false) + uint32_t(delta) < 11) return false;
  if (delta > 0 && squad_count_with_loans(w, *tm, false, true) + uint32_t(delta) > 40) return false;
  return true;
}
// MLTransfer_Player_RemoveFromTeam (0x140F142B0): Team_Squad_RemovePlayer with the transfer flag (remove_and_repair, the mode 1 repair), then
// slot 0 cleared. Its callers are the transfer manager's events, which are every in-season removal of src/game/ml: the deals
// (TransferManager_ExecuteDeal_Mode0 / _B), contract expiry (TransferManager_OnContractExpired), departures and retirements
// (TransferManager_OnPlayerLeaves) and loan returns (MLTransfer_Player_Move) (xrefs and disassembly 2026-11-23: all pass flag 1).
// Diagnostic hook, null unless a harness sets it (the audit's PES_AUDIT_REMOVALS): called by the World overload below with the team as it
// was and as it is after the removal. No game logic reads it.
inline void (*g_remove_observer)(const World& w, const Team& before, const Team& after, uint32_t player) = nullptr;
inline bool roster_remove(World& w, Team& t, uint32_t player, const pes::team::RatingTables& rating) {
  const Team before = g_remove_observer ? t : Team{};
  if (!remove_and_repair(w, t, player, rating)) return false;
  if (g_remove_observer) g_remove_observer(w, before, t, player);
  if (is_club_team(t) && player < w.players.size()) { w.players[player].team0 = kNoTeamSlot; w.players[player].shirt = 0; }
  if (player < w.dev.size()) phase_after_move(w.dev[player]);  // every caller is a transfer-manager move or departure (ml/dev_phase.h)
  return true;
}
// Team_Squad_AddPlayer (0x141571EC0, disassembly read 2026-11-30) as MLTransfer_Player_AddToTeam calls it (flag 0): appends `player` (not when the squad holds 40),
// clears formation +0x248..+0x24D, then with more than 10 players Team_AutoSelectLineup with match id 0xFFFF (Lineup_IsTodaysUserMatch is
// false for it in Master League) and cap 0x17: context mode 3 (the full rebuild, rebuild_team_lineup) for every team but the manager's
// club (EditData_FindTeamByKind kind 3, detail::manager_team), whose mode is formation +0x257 (1 when 0: the mode 1 repair of its kept map).
void add_and_rebuild(const World& w, Team& t, uint32_t player, const pes::team::RatingTables& rating);

inline void roster_add(World& w, Team& t, uint32_t player, const pes::team::RatingTables& rating) {
  add_and_rebuild(w, t, player, rating);
  give_shirt(w, t, player);
  if (is_club_team(t) && player < w.players.size()) w.players[player].team0 = t.handle;
}

// Retirement_SignKeptRegens (0x140F302D0) for one kept regen: the club's offer passes ComAgent_Offer_Check (0x140F2C750) only when
// ComAgent_Offer_SquadBlocked (0x140F2CFA0) passes: the club can take one more (squad_change_allowed +1) and the user club's tracker does not
// hold the player (UserClub_TrackerHoldsPlayer with round offsets 0 and 1). The rest of SquadBlocked and of Offer_Check cannot refuse a
// kept regen (IDA decompiles, session 136): the seller (ComAgent_OfferSeller) is invalid, as the leave operation cleared slot 0, so the
// seller's -1 test passes (Team_SquadChangeAllowed of an invalid team is 1) and Offer_Check accepts before its seller tests; and
// ComAgent_Player_Unsignable (bit 26, age 45, state 4) is false after the reset. No draw. Then MLTransfer_Player_AddToTeam (roster_add)
// and +0x164 = the club.
// Returns false (nothing changed) when refused. The game checks every kept regen's offer first, then checks each again when it executes it,
// against the squad as the earlier signings left it (probe 113: the second pass's club counts rise by one per check, 142 of 142 clubs), so a
// club of 39 takes one of two, as here. The refused record is freed by the youth path (probe 113, 5 forced refusals).
// `offer_value`: the offer's PlayerContract value (ComAgent_BuildContractOffer: Finance_Player_OfferValue(player, club)); AddToTeam writes
// record +0x144 bit 30 = (value > 0). The game builds every kept regen's offer after all the resets; the caller computes it at the signing,
// so only the club-importance term can see a different squad, which changes the bit only for a record value of 1 or less.
inline bool sign_kept_regen(World& w, Team& club, uint32_t player, const pes::team::RatingTables& rating, int32_t offer_value) {
  if (!squad_change_allowed(w, &club, 1) || tracker_holds_player(w, player, 0) || tracker_holds_player(w, player, 1)) return false;
  roster_add(w, club, player, rating);
  if (player < w.players.size()) {
    w.players[player].club164 = club.handle;
    w.players[player].loan_owner = pes::competition::kInvalidTeamHandle;  // the signing clears it (1,902 of 1,902 on four captured switches)
    set_offer_value_flag(w.players[player], offer_value);
  }
  return true;
}

}  // namespace pes::ml
