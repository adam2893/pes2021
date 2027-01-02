#include "ml/shirt_numbers.h"

#include <algorithm>
#include <bitset>
#include <initializer_list>

namespace pes::ml {
namespace {
constexpr int kGoalkeeper = 0, kCentreBack = 1, kLastDefender = 4, kLastMidfielder = 8;   // registered positions, 0 to 12

int position_of(const World& w, uint32_t player) { return player < w.dev.size() ? w.dev[player].f[0] : kGoalkeeper; }

// The third goalkeeper's number: 16 in a club, 23 in a national team.
uint16_t third_keeper(const Team& team) { return team.national ? 23 : 16; }

std::initializer_list<uint16_t> usual_numbers(const Team& team, int position) {
  static constexpr std::initializer_list<uint16_t> keeper{1, 12, 16}, nation_keeper{1, 12, 23}, centre_back{2, 3, 4}, defender{5, 6, 7, 8}, midfielder{7, 8, 9, 10, 22},
      forward{9, 10, 11, 18, 20, 21};
  if (position < kCentreBack || position > 12) return team.national ? nation_keeper : keeper;
  if (position == kCentreBack) return centre_back;
  if (position <= kLastDefender) return defender;
  return position <= kLastMidfielder ? midfielder : forward;
}

// The number a player of `team` has in it, and the one he wants.
uint16_t Player::*number_in(const Team& team) { return team.national ? &Player::nation_shirt : &Player::shirt; }
uint16_t Player::*wanted_in(const Team& team) { return team.national ? &Player::nation_shirt_wanted : &Player::shirt_wanted; }
}  // namespace

uint16_t shirt_for(const World& w, const Team& team, uint32_t player) {
  std::bitset<kNoShirtLeft + 1> taken;
  taken.set(0);
  for (uint32_t p : team.roster)
    if (p != player && p < w.players.size()) taken.set(std::min(w.players[p].*number_in(team), kNoShirtLeft));
  if (const uint16_t wanted = w.players[player].*wanted_in(team); wanted <= kHighestShirt && !taken[wanted]) return wanted;
  const int position = position_of(w, player);
  for (uint16_t n : usual_numbers(team, position))
    if (!taken[n]) return n;
  const bool keeper = position < kCentreBack || position > 12;
  for (uint16_t n = keeper ? 12 : 1; n <= kHighestShirt; ++n) {
    if (taken[n]) continue;
    if (!keeper && (n == 1 || n == 12 || n == third_keeper(team))) continue;                       // the goalkeepers'
    if (!keeper && position > kLastDefender && (n == 2 || n == 3)) continue;       // the defenders'
    return n;
  }
  return kNoShirtLeft;
}

void give_shirt(World& w, const Team& team, uint32_t player) {
  if ((is_club_team(team) || team.national) && player < w.players.size()) w.players[player].*number_in(team) = shirt_for(w, team, player);
}

void creation_shirts(World& w, const std::map<std::pair<uint32_t, uint32_t>, uint16_t>& file_numbers) {
  // The national squads themselves are named later, so their rows are looked up by the players.
  std::map<uint32_t, uint16_t> in_nation;
  for (const Team& t : w.teams)
    if (const uint32_t id = t.handle >> 14; t.national)
      for (auto n = file_numbers.lower_bound({id, 0}); n != file_numbers.end() && n->first.first == id; ++n) in_nation[n->first.second] = n->second;
  for (Player& p : w.players)
    if (const auto n = in_nation.find(p.id30); n != in_nation.end()) p.nation_shirt_wanted = n->second;
  for (const Team& t : w.teams) {
    if (!is_club_team(t)) continue;
    for (uint32_t p : t.roster) {
      const auto n = file_numbers.find({t.handle >> 14, w.players[p].id30});
      w.players[p].shirt = n != file_numbers.end() ? n->second : 0;
    }
    for (uint32_t p : t.roster) {
      if (w.players[p].shirt == 0) give_shirt(w, t, p);
      w.players[p].shirt_wanted = w.players[p].shirt;
      w.players[p].nation_shirt_wanted = 0;   // only who has no club keeps his
    }
  }
}

void complete_shirts(World& w) {
  for (Player& p : w.players) p.shirt = 0;
  for (const Team& t : w.teams)
    if (!t.national)
      for (uint32_t p : t.roster) give_shirt(w, t, p);
}

void complete_nation_shirts(World& w) {
  for (Player& p : w.players) p.nation_shirt = 0;
  for (const Team& t : w.teams)
    if (t.national)
      for (uint32_t p : t.roster) give_shirt(w, t, p);
}

bool change_shirt(World& w, const Team& team, uint32_t player, uint16_t number) {
  if (number == 0 || number > kNoShirtLeft || std::find(team.roster.begin(), team.roster.end(), player) == team.roster.end()) return false;
  const auto shirt = number_in(team);
  const uint16_t old = w.players[player].*shirt;
  for (uint32_t p : team.roster)
    if (p != player && w.players[p].*shirt == number) { w.players[p].*shirt = old; break; }
  w.players[player].*shirt = number;
  return true;
}

}  // namespace pes::ml
