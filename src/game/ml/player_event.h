// Master League daily player-event roll: PlayerEvent_DailyStep_ML (game 0x140F2F350, kind 9) calling PlayerEvent_Roll
// (0x140F62770) per player. Pure logic on plain data; the platform layer supplies the exe tables.
//
// Per player, in record order (candidate gates, see PlayerEventCandidate): walk the 21 type objects in their static
// array order; for each type whose condition holds (state-3 players only for types whose row allows it) draw
// Below(10000) and stop at the first value below int(p * 10000.0f); a hit draws Below(hi - lo) and posts the event.
//
// Verified on probe 45 (tests/game/player_event_test.cpp, 1303 logged draws, 68 days): the walk order, the hit stop,
// the player order, the gates, and the conditions of types 18 and 19 and the date windows of 8, 9, 10, 13 and 16.
// NOT modelled (shortcut): the game keeps a mode-object list of pending events per player (a player with one is not
// rolled) and per-type lists of the PlayerEvent_Manager (types 8, 9, 10, 13, 16 read them); they are not in EditData,
// so the caller supplies them through PlayerEventHooks. Types 1-6, 11, 12, 14, 15, 17, 20, 21 are never eligible here
// (not one of 1303 logged draws is of those types). The pending events' own daily draws (0x140F62B15) are not drawn.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <vector>


namespace pes::ml {

struct PlayerEventTables {
  struct Row { float p = 0; int lo = 0, hi = 0; bool allow_state3 = false; };  // table 0x1427F5D00 (0x24 bytes): float +4, bytes +0x1C, +0x1D, +0x1F
  std::array<Row, 22> rows{};                  // by type id 0..21
  std::vector<std::array<int, 26>> curves;     // 13 rows at 0x142981FA0 (position byte + 26 ints): growth by age index
  std::vector<int> curve_pos;                  // their position bytes
  bool complete() const { return curves.size() == 13 && curve_pos.size() == 13; }
};

// A player that reached PlayerEvent_Roll's gates: team slot 0 is the user's club or state == 3, +0x14A bit 0 clear,
// +0x13C bits 4, 5 and 26 clear, age < 45. `index` is the record index (the loop order).
struct PlayerEventCandidate {
  uint32_t index = 0;
  int state = 0;      // +0x13C & 0xF
  int age = 0;        // Player_GetField 0x2D
  int position = 0;   // Player_GetField 0
  int age_adj = 0;    // signed 4 bits, EditData +0x1676324 + 4 * index, bits 24..27
};

struct PlayerEventDay {
  uint32_t today = 0;                     // date word y | m << 16 | d << 24 the roll sees (the step's end date)
  std::map<int, uint32_t> event_date;     // calendar event type -> date of its first table entry (Date_FromMonthDay)
  bool today_has_event_5_or_8 = false;    // FUN_141577aa0
};

struct PlayerEventHooks {
  std::function<bool(uint32_t player)> pending;                // the player has a pending event: no roll
  std::function<bool(int type, uint32_t player)> manager;      // mode-object state for types 8, 9, 10, 13, 16; null = false
  std::function<void(uint32_t player, int type)> on_draw;      // called before each Below(10000) (tests)
};

struct PlayerEventPost { uint32_t player = 0; int type = 0; int param = 0; };  // param = lo + Below(hi - lo)

// Age curve class of PlayerEvent type 18 (FUN_141531ab0 == 2): the player is past the table's first zero.
int age_curve_class(const PlayerEventTables& t, int position, int age, int age_adj);
// FUN_140f66170: inclusive month/day window, years ignored; wraps when the end month is before the start month.
bool in_window(uint32_t start, uint32_t end, uint32_t today);

// Rolls every candidate in order (the candidates must be in ascending record order). `below(n)` is the game's
// Random_Xorshift128_Below.
std::vector<PlayerEventPost> roll_player_events(const std::vector<PlayerEventCandidate>& cands, const PlayerEventTables& t,
                                                const PlayerEventDay& day, const PlayerEventHooks& hooks,
                                                const std::function<uint32_t(uint32_t)>& below);

}  // namespace pes::ml
