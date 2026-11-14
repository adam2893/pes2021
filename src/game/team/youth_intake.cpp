#include "team/youth_intake.h"
#include <algorithm>

namespace pes::team {

YouthIntake youth_intake(std::vector<IntakePlayer> youth, std::vector<IntakePlayer> retired, int user_rating,
                         competition::Xorshift128& rng) {
  constexpr size_t kCapacity = 40, kMinKept = 20;
  auto best_first = [](const IntakePlayer& a, const IntakePlayer& b) { return a.rating != b.rating ? a.rating > b.rating : a.id < b.id; };
  auto worst_first = [](const IntakePlayer& a, const IntakePlayer& b) { return a.rating != b.rating ? a.rating < b.rating : a.id < b.id; };
  std::vector<IntakePlayer> d, c;
  bool star = false;
  for (const IntakePlayer& p : retired) {
    const bool in_d = p.user_loan || (p.cls < 6 && !p.flag19 && (p.same_region || (p.rating <= user_rating + 1 && user_rating - 5 <= p.rating)));
    (in_d ? d : c).push_back(p);
    star = star || (!in_d && p.cls > 5);
  }
  if (star) rng.below(100);
  std::sort(youth.begin(), youth.end(), best_first);
  std::sort(d.begin(), d.end(), best_first);
  std::sort(c.begin(), c.end(), worst_first);
  YouthIntake out;
  const size_t keep_n = d.size() + kMinKept < kCapacity ? kCapacity - d.size() : kMinKept;
  for (size_t i = 0; i < youth.size(); ++i) (i < keep_n ? out.keep : out.release).push_back(youth[i].id);
  size_t count = out.keep.size();
  const size_t free_slots = kCapacity - count;
  if (free_slots != 0 && free_slots <= d.size()) {
    const size_t step = d.size() / free_slots;
    for (size_t i = 0; i < d.size(); i += step) {
      if (count < kCapacity) out.pick.push_back(d[i].id);
      ++count;
    }
  }
  for (size_t i = 0; i < c.size() && count < kCapacity; ++i, ++count) out.pick.push_back(c[i].id);
  return out;
}

std::vector<int> youth_potential_ids(const SeasonDevTables& t, bool gk_skills) {
  std::vector<int> ids;
  for (int id : t.ids) if (gk_skills || !(id == 0x10 || (id >= 0x1C && id <= 0x1F))) ids.push_back(id);
  for (int id : {0x20, 0x28, 0x29}) ids.push_back(id);
  return ids;
}

}  // namespace pes::team
