#include "team/youth_intake.h"
#include <algorithm>

namespace pes::team {

YouthIntake youth_intake(std::vector<IntakePlayer> youth, std::vector<IntakePlayer> retired, int user_rating,
                         int rank_byte, competition::Xorshift128& rng, const std::function<int(uint32_t id)>& sign_star) {
  constexpr size_t kCapacity = 40, kMinKept = 20;
  auto best_first = [](const IntakePlayer& a, const IntakePlayer& b) { return a.rating != b.rating ? a.rating > b.rating : a.id < b.id; };
  auto worst_first = [](const IntakePlayer& a, const IntakePlayer& b) { return a.rating != b.rating ? a.rating < b.rating : a.id < b.id; };
  std::vector<IntakePlayer> d, c;
  std::vector<uint32_t> stars;
  for (const IntakePlayer& p : retired) {
    const bool in_d = p.user_loan || (p.cls < 6 && !p.flag19 && (p.same_region || (p.rating <= user_rating + 1 && user_rating - 5 <= p.rating)));
    (in_d ? d : c).push_back(p);
    if (!in_d && p.cls > 5) stars.push_back(p.id);
  }
  uint32_t star = UINT32_MAX;
  if (!stars.empty() && int(rng.below(100)) <= 2 * rank_byte + 2) {
    competition::shuffle_msvc(stars, rng);
    star = stars.front();
    std::find_if(c.begin(), c.end(), [&](const IntakePlayer& p) { return p.id == star; })->rating = sign_star(star);
  }
  std::sort(youth.begin(), youth.end(), best_first);
  std::sort(d.begin(), d.end(), best_first);
  std::sort(c.begin(), c.end(), worst_first);
  YouthIntake out;
  const size_t keep_n = d.size() + kMinKept < kCapacity ? kCapacity - d.size() : kMinKept;
  for (size_t i = 0; i < youth.size(); ++i) (i < keep_n ? out.keep : out.release).push_back(youth[i].id);
  size_t count = out.keep.size() + (star != UINT32_MAX);
  const size_t free_slots = kCapacity - count;
  if (free_slots != 0 && free_slots <= d.size()) {
    const size_t step = d.size() / free_slots;
    for (size_t i = 0; i < d.size(); i += step) {
      if (count < kCapacity) out.pick.push_back(d[i].id);
      ++count;
    }
  }
  for (size_t i = 0; i < c.size() && count < kCapacity; ++i, ++count)
    if (c[i].id != star) out.pick.push_back(c[i].id);
  return out;
}

std::vector<int> youth_potential_ids(const SeasonDevTables& t, bool gk_skills) {
  std::vector<int> ids;
  for (int id : t.ids) if (gk_skills || !(id == 0x10 || (id >= 0x1C && id <= 0x1F))) ids.push_back(id);
  for (int id : {0x20, 0x28, 0x29}) ids.push_back(id);
  return ids;
}

}  // namespace pes::team
