#include "ml/shirt_numbers.h"

#include <algorithm>
#include <bitset>
#include <initializer_list>

namespace pes::ml {
namespace {
constexpr int kGoalkeeper = 0, kCentreBack = 1, kLastDefender = 4, kLastMidfielder = 8;   // registered positions, 0 to 12

int position_of(const World& w, uint32_t player) { return player < w.dev.size() ? w.dev[player].f[0] : kGoalkeeper; }

std::initializer_list<uint16_t> usual_numbers(int position) {
  static constexpr std::initializer_list<uint16_t> keeper{1, 12, 16}, centre_back{2, 3, 4}, defender{5, 6, 7, 8}, midfielder{7, 8, 9, 10, 22},
      forward{9, 10, 11, 18, 20, 21};
  if (position < kCentreBack || position > 12) return keeper;
  if (position == kCentreBack) return centre_back;
  if (position <= kLastDefender) return defender;
  return position <= kLastMidfielder ? midfielder : forward;
}
}  // namespace

uint16_t shirt_for(const World& w, const Team& team, uint32_t player) {
  std::bitset<kNoShirtLeft + 1> taken;
  taken.set(0);
  for (uint32_t p : team.roster)
    if (p != player && p < w.players.size()) taken.set(std::min(w.players[p].shirt, kNoShirtLeft));
  if (const uint16_t wanted = w.players[player].shirt_wanted; wanted <= kHighestShirt && !taken[wanted]) return wanted;
  const int position = position_of(w, player);
  for (uint16_t n : usual_numbers(position))
    if (!taken[n]) return n;
  const bool keeper = position < kCentreBack || position > 12;
  for (uint16_t n = keeper ? 12 : 1; n <= kHighestShirt; ++n) {
    if (taken[n]) continue;
    if (!keeper && (n == 1 || n == 12 || n == 16)) continue;                       // the goalkeepers'
    if (!keeper && position > kLastDefender && (n == 2 || n == 3)) continue;       // the defenders'
    return n;
  }
  return kNoShirtLeft;
}

void give_shirt(World& w, const Team& team, uint32_t player) {
  if (is_club_team(team) && player < w.players.size()) w.players[player].shirt = shirt_for(w, team, player);
}

void creation_shirts(World& w, const std::map<std::pair<uint32_t, uint32_t>, uint16_t>& file_numbers) {
  for (const Team& t : w.teams) {
    if (!is_club_team(t)) continue;
    for (uint32_t p : t.roster) {
      const auto n = file_numbers.find({t.handle >> 14, w.players[p].id30});
      w.players[p].shirt = n != file_numbers.end() ? n->second : 0;
    }
    for (uint32_t p : t.roster) {
      if (w.players[p].shirt == 0) give_shirt(w, t, p);
      w.players[p].shirt_wanted = w.players[p].shirt;
    }
  }
}

void complete_shirts(World& w) {
  for (Player& p : w.players) p.shirt = 0;
  for (const Team& t : w.teams)
    for (uint32_t p : t.roster) give_shirt(w, t, p);
}

bool change_shirt(World& w, uint32_t player, uint16_t number) {
  if (number == 0 || number > kNoShirtLeft || player >= w.players.size()) return false;
  const Team* t = w.team_of(w.players[player].team0);
  if (!t || std::find(t->roster.begin(), t->roster.end(), player) == t->roster.end()) return false;
  const uint16_t old = w.players[player].shirt;
  for (uint32_t p : t->roster)
    if (p != player && w.players[p].shirt == number) { w.players[p].shirt = old; break; }
  w.players[player].shirt = number;
  return true;
}

}  // namespace pes::ml
