// Squad changes that keep a club's formation slot map (Team::slots, formation record +0x220: roster index per slot, first 11 start) in step with
// its roster. Every roster mutation of the ML driver goes through these two.
//
// Removal, verified game algorithm (read, Ghidra 2026-11-18): Team_Squad_RemovePlayer 0x1415720D0 first calls 0x141268AE0, which finds the player's
// squad index k, shifts every later squad entry down one and decrements the count; then, called with the transfer flag set (as
// MLTransfer_Player_RemoveFromTeam 0x140F142B0 does), it walks the 40 slot bytes: the slot holding k becomes 0xFF, every entry above k loses one.
// With more than 10 players left it then calls Team_AutoSelectLineup (0x1414FF0E0) in its repair mode (context mode 1: keep the valid
// entries, refill the empty ones; the candidate scoring is not read).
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
#include <cstdint>

#include "ml_day.h"

namespace pes::ml {

namespace squad_detail {
inline constexpr uint8_t kEmpty = 0xFF;
inline void close_bench(Team& t) {  // slots 11..39: entries in order, empty ones last
  std::stable_partition(t.slots.begin() + 11, t.slots.end(), [](uint8_t s) { return s != kEmpty; });
}
inline void refill_starters(Team& t) {  // ours (see above); only with more than 10 players, like the game's call
  if (t.roster.size() <= 10) return;
  for (size_t h = 0; h < 11; ++h) {
    if (t.slots[h] != kEmpty) continue;
    if (t.slots[11] != kEmpty) {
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
  for (uint8_t& s : t.slots) {
    if (s == squad_detail::kEmpty) continue;
    if (s == k) s = squad_detail::kEmpty;
    else if (s > k) --s;
  }
  squad_detail::close_bench(t);
  squad_detail::refill_starters(t);
  return true;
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

}  // namespace pes::ml
