#include "ml/career_budgets.h"

#include "ml/career_values.h"

namespace pes::ml {

std::vector<uint32_t> budget_squad(const World& w, uint32_t team_handle) {
  std::vector<uint32_t> out;
  const Team* t = w.team_of(team_handle);
  if (t)
    for (uint32_t pi : t->roster)
      if (pi < w.players.size() && w.players[pi].post_draw) out.push_back(w.players[pi].id30);
  for (const Player& p : w.players)
    if (!p.post_draw && p.loan_owner == team_handle) out.push_back(p.id30);
  return out;
}

InitialBudgets career_starting_budgets(const std::map<uint32_t, CareerPlayer>& players, const std::map<uint32_t, CareerClub>& clubs,
                                       uint32_t team_id, const std::vector<uint32_t>& squad, float level_factor) {
  const CareerClub& club = clubs.at(team_id);
  std::vector<uint32_t> values, wages;
  for (uint32_t id : squad) {
    const auto pit = players.find(id);
    if (pit == players.end()) continue;
    const CareerPlayer* p = &pit->second;
    const auto fc = clubs.find(p->file_club);
    const bool has_club = p->file_club != 0 && fc != clubs.end();
    // Fame and wage are set before the setup's loan and transfer steps, at the club the files assign the player to.
    const int fame = creation_fame(p->rating, p->cls, fame_rank_term(0, has_club, has_club ? fc->second.rank_byte : 0));
    WageInput w;
    w.rating = p->rating;
    w.f13c = uint32_t(fame);
    w.f30 = p->cls;
    w.f149 = p->value_bonus;
    if (has_club) { w.team_valid = true; w.rank_byte = fc->second.rank_byte; w.tier = fc->second.tier; }
    wages.push_back(uint32_t(creation_wage(p->stored_wage, w)));
    ValueInput v;
    v.rating = p->rating;
    v.age = p->age;
    v.position = p->position;
    v.fame = uint32_t(fame);
    v.cls = p->cls;
    v.value_bonus = p->value_bonus;
    v.team_valid = true;
    v.rank_byte = club.rank_byte;
    v.tier = club.tier;
    v.stored_value = int32_t(p->stored_value);
    v.stored_age = p->age;        // Player_LoadDerivedFields: +0x178 = age, +0x179 = rating at load
    v.stored_rating = p->rating;
    values.push_back(uint32_t(finance_player_value(v)));
  }
  return initial_budgets(std::move(values), std::move(wages), int32_t(club.preset), uint32_t(club.tier), level_factor);
}

}  // namespace pes::ml
