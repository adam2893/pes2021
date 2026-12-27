#include "match/stand_in.h"

#include <algorithm>
#include <stdexcept>

#include "match/match_day.h"

namespace pes::match {
namespace {

SimTeam team_of(const SetupSide& side) {
  SimTeam t;
  for (const SetupPlayer& p : side.squad) {
    SimPlayer s;
    std::copy_n(p.fields.begin(), s.g.size(), s.g.begin());
    s.cond = p.form;
    s.stamina = p.fitness;
    s.available = p.available;
    t.roster.push_back(s);
  }
  t.pos = side.formation;
  for (size_t k = 0; k < t.slots.size(); ++k) t.slots[k] = side.places[k] < 0 ? 0xFF : uint8_t(side.places[k]);
  t.cpu = false;  // both elevens stand in the setup
  return t;
}

// The setup's seed gives the generator's four words (splitmix64, the usual way to spread one number).
pes::competition::Xorshift128 generator(uint64_t seed) {
  pes::competition::Xorshift128 rng;
  for (uint32_t& word : rng.s) {
    uint64_t z = (seed += 0x9E3779B97F4A7C15);
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9;
    z = (z ^ z >> 27) * 0x94D049BB133111EB;
    word = uint32_t((z ^ z >> 31) >> 32) | 1u;  // never all four 0
  }
  return rng;
}

}  // namespace

Report stand_in_match(const Setup& setup, const pes::team::RatingTables& ratings) {
  const SimTeam home = team_of(setup.sides[0]), away = team_of(setup.sides[1]);
  auto rng = generator(setup.seed);
  const MatchGoalsOut out = sim_cpu_match(home, away, setup.rules, ratings, rng, setup.extra_time_away_goals);
  Report r;
  r.match = setup.match;
  r.goals = out.goals;
  const auto side = [](const SetupSide& s, const std::vector<int>& eleven, const std::vector<EntryStats>& stats) {
    std::vector<ReportPlayer> all;
    for (size_t k = 0; k < eleven.size(); ++k)
      all.push_back({.player = s.squad[size_t(eleven[k])].player, .played = true, .minutes = 90, .goals = stats[k].goals, .assists = stats[k].assists, .rating = stats[k].rating, .role = stats[k].role});
    return all;
  };
  r.players = {side(setup.sides[0], out.xi_home, out.stats_home), side(setup.sides[1], out.xi_away, out.stats_away)};
  return r;
}

}  // namespace pes::match
