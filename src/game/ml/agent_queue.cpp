#include "ml/agent_queue.h"

#include <algorithm>

#include "ml/user_incoming.h"
#include "scout/club_pass.h"

namespace pes::ml {

void queue_deal(World& w, const PassDeal& d) { w.agents.deal_queue.push_back(d); }

FlushReport flush_agent_deals(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128* rng, DealsReport* r) {
  FlushReport rep;
  if (w.agents.deal_queue.empty()) return rep;
  // The queue is taken whole first: a post may not queue again (FlushDeals walks a fixed count, then clears the vector).
  std::vector<PassDeal> q;
  q.swap(w.agents.deal_queue);
  const uint32_t user = w.manager_club;
  auto add_issue = [&](const std::string& s) { if (std::find(rep.issues.begin(), rep.issues.end(), s) == rep.issues.end()) rep.issues.push_back(s); };
  for (size_t i = 0; i < q.size();) {
    if (user != 0xFFFFFFFFu && q[i].seller == user) {
      const IncomingReport in = post_incoming_offer(w, t, q[i], today, rng, r);
      if (in.posted) ++rep.posted_incoming;
      for (const std::string& s : in.issues) add_issue(s);
      ++i;
      continue;
    }
    // A run of consecutive CPU deals: T7's execution in queue order (each re-checked on the World the earlier ones left).
    size_t j = i;
    while (j < q.size() && !(user != 0xFFFFFFFFu && q[j].seller == user)) ++j;
    const std::vector<PassDeal> run(q.begin() + std::ptrdiff_t(i), q.begin() + std::ptrdiff_t(j));
    const uint32_t saved_date = w.date;
    const int saved_day = w.day;
    w.date = today;
    w.day = day_of_year(today);
    scout::ClubPassReport f = scout::flush_deals(w, t, run);
    w.date = saved_date;
    w.day = saved_day;
    rep.executed.insert(rep.executed.end(), f.deals.begin(), f.deals.end());
    rep.refused += f.refused;
    for (const std::string& s : f.issues) add_issue(s);
    i = j;
  }
  return rep;
}

}  // namespace pes::ml
