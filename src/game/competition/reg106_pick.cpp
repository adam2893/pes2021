#include "competition/reg106_pick.h"

#include <algorithm>

namespace pes::competition {

namespace {
constexpr uint32_t kNone = 0xFFFFFFFFu;
bool has(const std::vector<uint32_t>& v, uint32_t t) { return std::find(v.begin(), v.end(), t) != v.end(); }
}  // namespace

std::vector<uint32_t> pick_reg106(const Reg106Input& in) {
  std::vector<uint32_t> out;
  auto eligible = [&](uint32_t t) { return !in.eligible || in.eligible(t); };
  if (in.user != kNone && eligible(in.user) && (in.user == in.cup_winner || in.user_is_league_champion)) out.push_back(in.user);
  if (in.cup_winner != kNone && eligible(in.cup_winner) && !has(out, in.cup_winner)) out.push_back(in.cup_winner);
  const int32_t a_cup = in.cup_winner != kNone ? in.association(in.cup_winner) : -1;
  const int32_t a_user = in.user != kNone ? in.association(in.user) : -1;
  std::vector<uint32_t> cand;
  for (uint32_t t : in.champions) {
    if (t == kNone || has(cand, t)) continue;
    const int32_t a = in.association(t);
    if (a != a_cup && a != a_user) cand.push_back(t);
  }
  // SortRelatedByValue: exchange sort, swap when rank(i) < rank(j), so the weakest club is first.
  for (size_t i = 0; i < cand.size(); ++i)
    for (size_t j = i + 1; j < cand.size(); ++j)
      if (in.rank(cand[i]) < in.rank(cand[j])) std::swap(cand[i], cand[j]);
  while (out.size() < in.count && !cand.empty()) {
    const uint32_t t = cand.back();
    cand.pop_back();
    if (!has(out, t)) out.push_back(t);
  }
  return out;
}

}  // namespace pes::competition
