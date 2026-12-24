// Master League daily player-event roll: PlayerEvent_DailyStep_ML (game 0x140F2F350, kind 9) calling PlayerEvent_Roll
// (0x140F62770) per player. Pure logic on plain data; the platform layer supplies the exe tables.
//
// Per player, in record order (candidate gates, see PlayerEventCandidate): walk the 21 type objects in their static
// array order; for each type whose condition holds (state-3 players only for types whose row allows it) draw
// Below(10000) and stop at the first value below int(p * 10000.0f); a hit draws Below(hi - lo) and posts the event.
//
// Verified on probe 45 (tests/game/player_event_test.cpp, 1303 logged draws, 68 days): the walk order, the hit stop,
// the player order, the gates, and the conditions of types 18 and 19 and the date windows of 8, 9, 10, 13 and 16.
// Pending events (probe 46, tests/game/player_event_test.cpp): the mode object keeps a vector of 0x2C-byte records at
// +0xC0 of the object at mode+0x230. With PlayerEventHooks::state set the port keeps that list itself: a hit adds
// {type, Below(hi - lo) + lo, date}, a player with a record is not rolled, a record whose param days have passed draws
// the maturity roll (0x140F62B15: Below(10000) < int(row.p_mature * 10000)), a hit flags it (it stays and blocks rolls)
// and a miss removes it. Cleared the day after a calendar event 5 or 8 (0x140F2D6F0). Without `state` the old
// shortcut applies: hooks.pending says who has a record.
// Manager lists of types 8, 9 and 13 (build_manager_lists, below): ported from BuildLists 0x140F64D90 and TopRated
// 0x140F649C0, fed with the user club's recorded match records; hooks.manager may still supply them (tests).
// Type 16 (probe 49, synthetic_type16 in tests/game/player_event_test.cpp; probe 49 days 216..272: 68 of 68 draws match and no eligible roll candidate missed): window 3..8 and |days(contract end, today)| < 366; the user
// club's tracker entry date is the EditData contract end. Tracker membership is taken to be the candidate list (probable).
// NOT derivable from EditData (hooks): the tracker slots behind type 10 (UserClub_TrackerSlots 0x140EEE6A0: the user
// club's per-player negotiation state, written by user actions; dump script tests/behaviour/cdb/mlswap/ds49.txt), the user
// lineup test 0x140EE9BB0, the map that keeps a matured record alive (mode+0x250) and the validity test 0x140F65FD0.
// Conditions read from code 2026-11-14 (0x140F5EBB0..0x140F5FA90; array index -> function from the vtables, see kOrder): 3 =
// transfer-listed, 15 = league complete and meter byte > 99, 21 = never in a 2021+ calendar; the rest combine a tracker slot
// flag or a manager list with listed bits and stay on the `manager` hook. No capture has a listed player, so 1-6, 11, 12, 14, 17, 20 and 21 are
// never drawn in the 1303 + 312 logged draws and are untested against the game.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <vector>


namespace pes::ml {

struct PlayerEventTables {
  // table 0x1427F5D00 (0x24 bytes): float +4 (roll), float +8 (maturity, 0x140F62B15), byte +0xC (clubs), bytes +0x1C, +0x1D, +0x1F
  struct Row { float p = 0; int lo = 0, hi = 0; bool allow_state3 = false; float p_mature = 0; int clubs = 0;  // clubs: byte +0xC, how many clubs PlayerEvent_PickClubs (0x140F66610) writes into the record (at most 5)
    // A7 I2a (session 121, ml/player_event_pick.h): float +0x10 (the valuation's factor), float +0x14 (the bigger-club rule and the valuation's
    // draw gate; 0 for most types), int +0x18 (the plan-flag mask is bits 0..mask_width), byte +0x1E (the fee argument: 1 for types 4 and 20).
    float value_factor = 1.0f, gate = 0.0f; int mask_width = 0; bool fee_arg = false;
    // A7 I2b: byte +0x20 (sub_140F64690): the generator's queue-entry flag (+0x18), FlushDeals' agent +0xAE8. Byte +0x1E (`fee_arg`) is also
    // PlayerEvent_OnMatured's loan-type test.
    int offer_flag = 0; };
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
  bool listed = false;       // +0x14A bit 1 (dword +0x148 bit 17): transfer-listed. Types 1, 3, 5, 6 (first object) read it
  bool loan_listed = false;  // +0x14A bit 2 (dword +0x148 bit 18): loan-listed. Types 4 and 20 read it
  int meter = -1;            // EditData +0x1674D98 table byte +8 of the player (-1 = not in the table); type 15 needs more than 99
  uint32_t contract_end = 0;  // date word of the contract end (year | month << 16 | last day of the month << 24), 0 = none; type 16
};

struct PlayerEventDay {
  uint32_t today = 0;                     // date word y | m << 16 | d << 24 the roll sees (the step's end date)
  std::map<int, uint32_t> event_date;     // calendar event type -> date of its first table entry (Date_FromMonthDay)
  bool today_has_event_5_or_8 = false;    // FUN_141577aa0
  bool yesterday_has_event_5_or_8 = false;  // FUN_140f2d6f0: clears the whole pending list
  bool user_league_complete = false;      // Competition_Regulation_IsComplete(FUN_140f65af0): type 15 (and 14, 17) need it; which regulation that is stays a hook (see player_event.cpp)
  int deadline_hours = 0;                 // World::deadline_hours; read only when today has event 5 or 8 (PlayerEvent_RollHelper 0x140F62A00)
};

// One record of the pending-event vector (0x2C bytes in the game: ref +0, 5 team handles +8, type +0x1C, days +0x1D,
// date +0x20, a value +0x24 that nothing here reads, matured flag +0x28).
// club0 = the first of the record's five team handles (+8), 0xFFFFFFFF = none; PlayerEvent_PickClubs fills them (A7 I2a, the `pick` hook). A flip to matured
// posts a type 0x2e message into the EditData message list (200 entries of 0x38 bytes at +0x1819548: type +0, player index u16 +4, club0 +0x1C,
// date +0x34); see the test (8 of 8 flips). Nothing here writes that list yet.
struct PendingEvent {
  uint32_t player = 0;
  int type = 0;
  int param = 0;
  uint32_t date = 0;
  bool matured = false;
  std::array<uint32_t, 5> clubs{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};  // +8..+24, PlayerEvent_PickClubs (A7 I2a)
  int32_t value = 0;  // +0x24: UserOffer_FeeCap(player, manager club) at the hit (A7 I2a)
  uint32_t club0() const { return clubs[0]; }
};
struct PlayerEventState {
  std::vector<PendingEvent> pending;
  PendingEvent* find(uint32_t player) { for (auto& e : pending) if (e.player == player) return &e; return nullptr; }
};

// ---- PlayerEvent_Manager lists (types 8, 9, 13). Player refs are keys: record index | id dword << 16, 0 = null.
// One lineup entry of a recorded user match (16 bytes at record +0x24 + 16 * k, 2 x 17): the player, and his match
// rating (7 bits of the flags at +0xC, bits 7..13) when the flags' bit 22 (played) is set and the rating is not 0, else 0.
struct ManagerLineupSlot { uint64_t ref = 0; int rating = 0; };
struct ManagerMatch { std::array<ManagerLineupSlot, 34> lineup{}; };  // a record with +4 bit 30 set that has the user club as a side
struct ManagerInput {
  std::vector<ManagerMatch> matches;            // user's recorded matches (order does not matter)
  std::vector<uint64_t> squad_by_slot;          // squad refs in formation-slot order (slot map +0x220 of the formation record)
  std::vector<std::pair<uint32_t, int>> roster_rating;  // squad in team order: player index, Player_GetPositionRating(0xD, cond 2) byte
};
struct ManagerLists {
  std::vector<uint32_t> top_rated;  // TopRated: whole squad by rating, descending (the game's std::sort, ties as it leaves them)
  std::vector<uint32_t> ranked;     // list at manager +0x30: squad slots with count * 2 > matches, by average rating, descending
  std::vector<uint32_t> low;        // list at manager +0x48: found players with count < 6 (only with 10 or more matches)
  // The conditions of FUN_140f5ee20 (type 8: first 3 of top_rated), FUN_140f5eee0 (type 9: first 5 of ranked), FUN_140f5f300 (13).
  bool member(int type, uint32_t player) const;
};
ManagerLists build_manager_lists(const ManagerInput& in);

struct PlayerEventHooks {
  PlayerEventState* state = nullptr;                           // set: the port keeps the pending list (see above)
  std::function<bool(uint32_t player)> pending;                // used only without `state`: the player has a pending event
  std::function<bool(int type, uint32_t player)> manager;      // mode-object state for types 8, 9, 10, 13, 16; null = false
  // Rest of the state mode, all null = the default in brackets.
  std::function<bool(uint32_t player)> in_scope;               // still user club or state 3 at cleanup [true]
  std::function<bool(uint32_t player)> matured_gone;           // matured record dropped at cleanup (mode+0x250 map) [false]
  std::function<bool(uint32_t player)> in_lineup;              // 0x140EE9BB0: a pending record is cancelled without a draw [false]
  std::function<bool(uint32_t player, int type)> valid_hit;    // 0x140F65FD0, after a hit and after a maturity draw [true]
  // Roll's hit order after the param draw (0x140F62770; A7 I2a): the record value, PlayerEvent_PickClubs, the picked clubs appended to the
  // manager's excluded list, then the drop when club0 is invalid or the validity test fails. Set: replaces valid_hit at the hit (the
  // record is passed with player, type, param and date filled); returns false to drop it.
  std::function<bool(PendingEvent& record)> pick;
  // A7 I2b: the generator of PlayerEvent_DailyStep_ML on a maturity hit (after the draw and the validity test). Returns false to drop the
  // record (an offer refused); true flags it (`matured`). Null: every hit is flagged (the behaviour before I2b).
  std::function<bool(PendingEvent& record)> on_matured;
  std::function<void(const PendingEvent& record)> on_lapsed;   // a due record whose maturity draw or validity test failed (0x140F62A00's post)
  std::function<int(uint32_t player)> tracker_gate;            // 0x140F2F5A8, code only: 1 = skip the player, 2 = also cancel his unmatured record [0]
  // Called before each Below(10000): the type for a roll draw, 0 for a maturity draw (tests).
  std::function<void(uint32_t player, int type)> on_draw;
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
