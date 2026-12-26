#include "ml/manager_automation.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "ml/manager_offers.h"
#include "ml/manager_posts.h"
#include "ml/ml_day.h"

namespace pes::ml {

ManagerPolicy job_changes() { return job_changes({}); }

ManagerPolicy job_changes(std::map<uint32_t, uint32_t> team_by_date) {
  return {true, [script = std::move(team_by_date)](World& w) {
            if (const auto it = script.find(w.date); it != script.end()) {
              if (it->second == 0xFFFFFFFFu) drop_choice(w, false);
              else if (!choose_offer(w, it->second)) throw std::invalid_argument("job changes: team " + std::to_string(it->second) + " makes no offer on that day");
            }
            if (must_choose_club(w) && !w.manager_offers.clubs.empty()) choose_offer(w, w.manager_offers.clubs.front().team);
          }};
}

ManagerPolicy every_offer() {
  return {true, [](World& w) {
            const ManagerOffers& o = w.manager_offers;
            const auto other = std::find_if(o.clubs.begin(), o.clubs.end(), [&](const PostOffer& x) { return x.team != w.manager_club; });
            if (other != o.clubs.end()) choose_offer(w, other->team);
            else if (must_choose_club(w) && !o.clubs.empty()) choose_offer(w, o.clubs.front().team);
            if (!o.nations.empty() && (w.date & 0xFFFF) % 3) choose_offer(w, o.nations.front().team);
          }};
}

}  // namespace pes::ml
