#include "ml/national_knockouts.h"

#include <algorithm>
#include <map>
#include <span>
#include <string>
#include <string_view>

#include "ml/standings_world.h"

namespace pes::ml {
namespace {

// A place of the fixed bracket: group letter and position; group 0 is the next third-placed team of the matching row below.
struct Place { char group; int position; };

// 0x14155A940: a row per set of groups whose third-placed teams qualify, in the order of the bracket's open places (against 1D, 1B, 1C, 1A).
constexpr Place kEurope[] = {{'A', 2}, {'C', 2}, {'D', 1}, {0, 3}, {'B', 1}, {0, 3}, {'F', 1}, {'E', 2},
                             {'C', 1}, {0, 3}, {'E', 1}, {'D', 2}, {'A', 1}, {0, 3}, {'B', 2}, {'F', 2}};
constexpr std::string_view kEuropeThirds[] = {"BDAC", "EABC", "FABC", "EABD", "FABD", "FABE", "EDAC", "FDAC",
                                              "EAFC", "EAFD", "EDBC", "FDBC", "FCBE", "FDBE", "EDFC"};
// 0x141559F30 (against 1A, 1C).
constexpr Place kAsia[] = {{'A', 1}, {0, 3}, {'B', 1}, {'A', 2}, {'C', 1}, {0, 3}, {'C', 2}, {'B', 2}};
constexpr std::string_view kAsiaThirds[] = {"BA", "CB", "CA"};

using Tables = std::map<char, std::vector<uint32_t>>;  // group letter -> its table, best first

std::vector<uint32_t> fixed_bracket(const Tables& tables, std::span<const Place> places, std::span<const std::string_view> rows, const std::string& thirds) {
  const auto row = std::find_if(rows.begin(), rows.end(), [&](std::string_view r) { return std::is_permutation(r.begin(), r.end(), thirds.begin(), thirds.end()); });
  if (row == rows.end()) return {};
  std::vector<uint32_t> out;
  size_t open = 0;
  for (const Place& p : places) out.push_back(tables.at(p.group ? p.group : (*row)[open++])[size_t(p.position - 1)]);
  return out;
}

}  // namespace

std::vector<uint32_t> national_knockout_entrants(const World& w, int groups) {
  const auto master = w.reg_words.find(groups);
  if (master == w.reg_words.end() || (groups != 34 && groups != 41 && groups != 44 && groups != 104)) return {};
  const auto knockout = w.reg_words.find(master->second.next);
  if (knockout == w.reg_words.end()) return {};
  Tables tables;
  for (const auto& [id, r] : w.reg_words)
    if (r.w76 == groups) {
      auto& table = tables[char('A' + (r.w30c >> 13 & 0xF))];
      for (const auto& row : standings_table(w, id)) table.push_back(row.team);
      if (table.size() < 3) return {};
    }

  const size_t n = tables.size();
  if (n == 0 || tables.rbegin()->first != char('A' + n - 1)) return {};
  if (groups == 34 || groups == 44) {  // 0x14152D080: 1A 2B 1C 2D ..., then 1B 2A 1D 2C ...
    if (n % 2 != 0) return {};
    std::vector<uint32_t> out;
    for (size_t half = 0; half < 2; ++half)
      for (size_t g = 0; g < n; ++g) out.push_back(tables.at(char('A' + (g ^ half)))[g % 2]);
    return out;
  }

  if (n != (groups == 41 ? 6u : 3u)) return {};
  // The third-placed teams by the table over all groups, as many as the knockout has places left.
  const size_t size = knockout->second.w30c & 0x7F;
  std::string thirds;
  for (const auto& row : standings_table(w, groups))
    for (const auto& [group, table] : tables)
      if (table[2] == row.team && 2 * n + thirds.size() < size) thirds += group;
  auto out = groups == 41 ? fixed_bracket(tables, kEurope, kEuropeThirds, thirds) : fixed_bracket(tables, kAsia, kAsiaThirds, thirds);
  return out.size() == size ? out : std::vector<uint32_t>{};
}

}  // namespace pes::ml
