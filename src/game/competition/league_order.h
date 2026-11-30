// User-league ordering: where the user's club and its rival land in the league list.
// Port of Competition_Season_OrderUserLeague (+ Random_ShuffleTeams, Random_Xorshift128_Below).
// fidelity: exact for the xorshift path, checked by replaying one runtime capture
// (tests/behaviour/competition/shuffle_2026-11-04.txt). Team handles are u32 = team_id << 14 | low14,
// equality compares the whole value; 0xFFFFFFFF is invalid.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace pes::competition {

constexpr uint32_t kInvalidTeamHandle = 0xFFFFFFFFu;

// xorshift128 on {x,y,z,w}; below(n) returns w % n, 0 when n == 0.
struct Xorshift128 {
  std::array<uint32_t, 4> s{};
  std::vector<uint32_t>* trace = nullptr;  // when set, below() appends each bound (tests compare with probe logs)
  uint32_t below(uint32_t n);
  uint32_t next() { below(0); return s[3]; }  // Random_Xorshift128_Next: one step, the new state word
};

// Random_ShuffleMsvc (MSVC std::shuffle over Random_Xorshift128_Next): for k = 1..n-1, i = k + 1, redraw while
// 0xFFFFFFFF / i <= r / i and 0xFFFFFFFF % i != i - 1, then swap a[k] with a[r % i].
// fidelity: exact, modelled by src/tools/analysis/contdraw24.py on probe 24 (regs 8, 15, 9).
// Std_ShuffleU64 (0x140F19F60) is the same loop over 8-byte elements, so one template serves both.
template <class T>
void shuffle_msvc(std::vector<T>& a, Xorshift128& rng) {
  for (size_t k = 1; k < a.size(); ++k) {
    const uint32_t i = uint32_t(k + 1);
    uint32_t r;
    do r = rng.next();
    while (0xFFFFFFFFu / i <= r / i && 0xFFFFFFFFu % i != i - 1);
    std::swap(a[k], a[r % i]);
  }
}

// Competition_Season_DrawRegulation69Pool (confidence probable, read 2026-11-06; address in db/seeds). `pool` is
// the club list of reg 105's competition (CompetitionEntry order) as handles. The user's club (same team id),
// when in the pool, leads the output and is removed by swap-with-last; the pool is shuffled (shuffle_teams); pool
// clubs not yet in the output are appended until it holds n (reg 105 + reg 107 team counts); the output is
// shuffled. Returns fewer than n when the pool runs out (the season routine then calls fill_short_list, mode 1).
// `eligible` (FUN_1415773E0, optional): a shuffled pool club is appended only when it passes; the shuffle still covers the whole pool
// (probe 58: 10 clubs shuffled, club 127 without a league skipped in the fill).
// `records` (optional; the team records' handles in record order, 0 to +0xD0BCEC): the game's record walk (read 2026-11-29): for each
// shuffled pool club, the first record with its team id that passes `eligible` and is not listed yet is appended (a listed one does not
// stop the walk). Without `records` the pool handle itself is appended (the same whenever each id has one record).
std::vector<uint32_t> draw_reg69_pool(std::vector<uint32_t> pool, uint32_t user, size_t n, Xorshift128& rng,
                                      const std::function<bool(uint32_t)>& eligible = {}, const std::vector<uint32_t>* records = nullptr);

// FUN_1413624C0 (read 2026-11-29), the season routines' short-list filler: `candidates` are the teams of the qualifying league
// regulations (caller: Competition_LeagueRegulationList in table order, each regulation's live list) joined in order; duplicates (same
// handle) are dropped, the rest sorted by Competition_Season_SortRelatedByValue (relocated ordinary body 0x144ADF700, read: an exchange
// sort swapping when value(i) < value(j), value = the club-ranking entry +4, i.e. the position, 1 = best, 0xFFFFFFFF without an entry),
// then taken from the back (best ranked first) and appended when not in `out`, until `out` holds n or the candidates run out. Returns
// whether `out` holds n. No draw.
bool fill_short_list(std::vector<uint32_t>& out, size_t n, const std::vector<uint32_t>& candidates,
                     const std::function<uint32_t(uint32_t)>& value);

// ContinentalGroups_DealByAssociation (confidence probable; address in db/seeds): shuffle_msvc, then group the
// clubs by association in first-seen order, then deal club i to group i % groups. Returns the groups joined,
// group 0 first. fidelity: exact on probe 24 (reg 8, Python) and probe 28 (the reg 105/107 deal).
std::vector<uint32_t> deal_by_association(std::vector<uint32_t> teams, unsigned groups,
                                          const std::function<int32_t(uint32_t)>& association, Xorshift128& rng);

// The season-year routine stores the 2-group deal as reg 107 = group 0 reversed and reg 105 = group 1 reversed
// (confidence probable, one capture: probe 28).
void store_reg69_groups(const std::vector<uint32_t>& dealt, std::vector<uint32_t>& reg105, std::vector<uint32_t>& reg107);

// shortcut: only the xorshift path. The game uses another RNG when the edit-data mode field is 0 or 1;
// port that path when a capture in that mode exists.
void shuffle_teams(std::vector<uint32_t>& teams, Xorshift128& rng);

// Competition_Season_DrawPots (confidence probable; address in db/seeds). `teams` is the already-sorted
// entrant list; it is cut into consecutive pots of 4 (the last holds the remainder), each pot is shuffled in
// order with shuffle_teams, and result[i] = concat[slot_table[i] - 1] (1-based table for this n, passed in by
// the caller). The game only builds a table for n in {4,6,8,10,12,14,16,18,20,24,32,39..48}; any other n is a
// no-op there, so the caller passes no table. Returns false (teams untouched) if the table size differs from n
// or an entry is outside 1..n.
// fidelity: exact for the xorshift path, replayed against probe 18 captures.
// shortcut: the pre-sorts are not ported (regulation 0x30 takes another path without a pot shuffle; game mode 9
// sorts by value descending; else the regulation's pot_sort_kind picks one of two unread sorts, see FINDINGS
// 2026-11-05). Port them when a capture needs the unsorted input.
bool draw_pots(std::vector<uint32_t>& teams, std::span<const int32_t> slot_table, Xorshift128& rng);

// Competition_TeamList_SortByValueDesc (confidence probable; address in db/seeds). One key byte per team, then an
// exchange sort: for i, for j > i, if key[i] < key[j] swap both the teams and the keys. Ties never swap, so the
// order is not stable. Game kind 9 uses it before draw_pots.
// fidelity: exact, replayed against probe 19/20 captures (14 draws).
// shortcut: the game's key is a team-rating function that is not ported; the caller supplies the key lookup.
// Port the rating when a capture needs keys for teams that were not logged.
void sort_by_key_desc(std::vector<uint32_t>& teams, const std::function<uint8_t(uint32_t)>& key);

// Game-side answers the ordering needs. The relation data (Team_GetRelation, the rival pair table
// behind the eligibility check, the comparator of the sort over the related list) is not ported.
struct LeagueOrderQueries {
  std::function<bool(uint32_t)> is_cpu;                          // Team_IsCpuControlled
  std::function<bool(uint32_t user, uint32_t t)> related;       // relation found and kind not 2 or 3
  std::function<void(std::vector<uint32_t>&)> sort_related;     // optional; unported comparator
  std::function<bool(uint32_t user, uint32_t t)> rival_eligible; // rival pair table check
};

// Reorders `teams` in place: user first, the rival at the drawn slot, others from the shuffled pool.
// No user club in the list: unchanged. Result is kept only if it has the input length.
void order_user_league(std::vector<uint32_t>& teams, const LeagueOrderQueries& q, Xorshift128& rng);

}  // namespace pes::competition
