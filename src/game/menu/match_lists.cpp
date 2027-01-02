#include "menu/match_lists.h"

#include <algorithm>
#include <map>
#include <utility>

#include "ml/venue_table.h"

namespace pes::menu {
namespace {

uint16_t word(const Table& t, size_t at) { return uint16_t(t[at] | t[at + 1] << 8); }

// The numbers of rows with a place each, by that.
std::vector<uint16_t> in_order(std::vector<std::pair<uint16_t, uint16_t>> rows) {
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  std::vector<uint16_t> out;
  for (const auto& r : rows) out.push_back(r.second);
  return out;
}

}  // namespace

namespace {
// Pesdb_LoadStadiums (0x1414F4A80). The flags are four groups of four bits above a ground's number: the second one is a roof, the third one snow.
std::vector<Ground> grounds(const std::vector<uint16_t>& ids, const Table& stadium, const Table& list) {
  std::map<uint16_t, uint16_t> flags;
  for (size_t o = 0; o + 4 <= list.size(); o += 4) flags[word(list, o)] = word(list, o + 2);
  const auto names = ml::ground_names(stadium);
  std::vector<Ground> out;
  for (const uint16_t id : ids) {
    const auto name = names.find(id);
    const auto f = flags.find(id);
    if (name == names.end() || f == flags.end()) continue;
    const bool roofed = f->second >> 4 & 15;
    out.push_back({id, name->second, roofed, !roofed && (f->second >> 8 & 15)});
  }
  return out;
}
}  // namespace

std::vector<Ground> all_grounds(const Table& stadium, const Table& list) {
  std::vector<uint16_t> ids;
  for (const auto& [id, name] : ml::ground_names(stadium)) ids.push_back(uint16_t(id));
  return grounds(ids, stadium, list);
}

std::vector<Ground> friendly_grounds(const Table& stadium, const Table& order, const Table& list) {   // the page's list 0x140AA6860
  std::vector<std::pair<uint16_t, uint16_t>> rows;
  for (size_t o = 0; o + 8 <= order.size(); o += 8)
    if (!(word(order, o + 4) >> 7 & 3)) rows.push_back({word(order, o), word(order, o + 2)});   // the others are the orders of other machines
  std::vector<uint16_t> ids = in_order(std::move(rows));
  for (const uint16_t own : {uint16_t(60), kFixedGrassGround}) ids.push_back(own);
  return grounds(ids, stadium, list);
}

std::vector<Ground> european_grounds(const Table& stadium, const Table& list) { return grounds({31, 83, 6, 84, 70, 60}, stadium, list); }   // 0x140AA6430

std::vector<Ball> friendly_balls(const Table& ball, const Table& condition, uint8_t of) {   // Pesdb_LoadBalls (0x1414F0710), the page's list 0x140EA8DC0
  constexpr size_t kBall = 140, kName = 4;
  std::map<uint16_t, size_t> at;
  for (size_t o = 0; o + kBall <= ball.size(); o += kBall) at[word(ball, o)] = o;
  std::vector<std::pair<uint16_t, uint16_t>> rows;
  for (size_t o = 0; o + 8 <= condition.size(); o += 8)
    if (const auto b = at.find(word(condition, o)); b != at.end() && (condition[o + 4] & 0x3F) == of) rows.push_back({word(ball, b->second + 2), b->first});
  std::vector<Ball> out;
  for (const uint16_t id : in_order(std::move(rows))) {
    const auto name = ball.begin() + std::ptrdiff_t(at[id] + kName);
    out.push_back({id, std::string(name, std::find(name, name + kBall - kName, uint8_t(0)))});
  }
  return out;
}

}  // namespace pes::menu
