#include "ml/creation_job.h"

#include "competition/club_ranking.h"
#include "ml/finance.h"

namespace pes::ml {

CreationJob run_creation_job(const CoachPool& pool, uint32_t user_coach, int rank_pos, uint32_t fans, pes::competition::Xorshift128& rng) {
  CreationJob out;
  // 1. Finance_InitClub: season_a varied by one Below(21) (the draw is made before the figure is computed), season_b unvaried.
  const int draw = int(rng.below(21));
  out.season_a = season_vary(season_a(rank_pos), draw);
  out.season_b = season_b(fans, rank_pos);

  // 2. FUN_140FA9350.
  std::vector<Coach> list;
  for (const Coach& c : pool.records)
    if (c.id != user_coach && !pool.legends.count(c.id)) list.push_back(c);
  const size_t need = 3 + (user_coach == 0 ? 1 : 0);
  if (list.size() < need) return out;
  pes::competition::msvc_sort(list, [](const Coach& x, const Coach& y) { return x.age > y.age; });  // FUN_140FA91A0: oldest first
  if (user_coach != 0) { out.picks.a[0] = user_coach; out.picks.b[0] = user_coach; }
  size_t left = need;  // the count the second table's picks need (one less after each of them)
  auto take = [&](uint32_t& slot) { slot = list.front().id; list.erase(list.begin()); };
  take(out.picks.a[2]);
  if (left <= list.size()) { take(out.picks.b[2]); --left; }
  take(out.picks.a[5]);
  if (left <= list.size()) { take(out.picks.b[5]); --left; }
  // FUN_140FA8EA0: std::shuffle over the records with the generator as a 32-bit engine: Random_ShuffleMsvc's rule on the same order.
  std::vector<uint32_t> ids;
  for (const Coach& c : list) ids.push_back(c.id);
  out.shuffled = ids.size();
  pes::competition::shuffle_msvc(ids, rng);
  if (!ids.empty()) {
    out.picks.a[6] = ids.front();
    ids.erase(ids.begin());
    if (left <= ids.size() && !ids.empty()) out.picks.b[6] = ids.front();
  }
  return out;
}

}  // namespace pes::ml
