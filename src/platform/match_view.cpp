#include "match_view.h"

#include <algorithm>
#include <stdexcept>

#include "match/pitch_math.h"
#include "match/setup_traits.h"

namespace pes::platform {
namespace {

// Where a place of the coach's first formation stands, seen by a team that plays towards +x; its left is -z. In the files the goalkeeper has x 3 and the
// foremost striker 43, y runs from 8 on the left over 52 in the middle to 92.
// shortcut: how the original turns them into metres has not been read, so both teams are drawn out over the pitch, for looking at only (PH-5, match engine D4).
Vec3 stand(const std::array<uint8_t, 2>& place, float way) {
  constexpr float kGoalkeeper = -49, kDepth = 1.9f, kWidth = 0.6f;
  return {way * (kGoalkeeper + (static_cast<float>(place[0]) - 3) * kDepth), 0, way * (static_cast<float>(place[1]) - 52) * kWidth};
}
constexpr float kAhead = 90.0f;    // direction towards +x

}  // namespace

size_t ViewedMatch::first() const {
  const auto& all = eleven();
  return static_cast<size_t>(std::max_element(all.begin(), all.end(), [](const ViewedPlayer& a, const ViewedPlayer& b) { return a.place.x < b.place.x; }) - all.begin());
}

ViewedMatch viewed_match(const Setup& setup, const std::function<std::string(const SetupSide&)>& team_name, const std::function<std::string(const SetupPlayer&)>& player_name) {
  ViewedMatch v;
  v.user = setup.sides[1].managed && !setup.sides[0].managed ? 1 : 0;
  for (size_t side = 0; side < 2; ++side) {
    const SetupSide& s = setup.sides[side];
    v.teams[side] = team_name(s);
    for (size_t k = 0; k < s.formation.size(); ++k) {
      const uint8_t position = s.formation[k];
      if (s.places[k] < 0) continue;
      const SetupPlayer& p = s.squad.at(static_cast<size_t>(s.places[k]));
      if (traits_of(p).height == 0) throw std::runtime_error("the height of " + player_name(p) + " is not known: the player data of the game does not fit this career");
      const float way = side == v.user ? 1.0f : -1.0f;
      v.sides[side].push_back({.player = p.player, .position = position, .name = player_name(p), .traits = traits_of(p),
                               .place = stand(s.tactics[0].place(0, k), way), .facing = way * kAhead});
    }
    for (ViewedPlayer& p : v.sides[side]) p.traits.help = {.by_user = true, .level = kFullHelp}, p.traits.skill_controls = 0;   // the settings of the V1 demonstration
  }
  if (v.eleven().empty()) throw std::runtime_error("your eleven comes on the day of the match");
  return v;
}

void take_over(Practice& practice, const ViewedPlayer& player) {
  practice.set_player(player.traits);
  practice.place_player(player.place, player.facing);
  practice.place_ball({player.place.x + 0.5f, kBallRadius, player.place.z}, true);
}

Report left_match(const Setup& setup, double seconds) {
  Report r;
  r.match = setup.match, r.finished = false;
  for (size_t side = 0; side < 2; ++side)
    for (size_t k = 0; k < setup.sides[side].formation.size(); ++k)
      if (const int at = setup.sides[side].places[k]; at >= 0)
        r.players[side].push_back({.player = setup.sides[side].squad.at(static_cast<size_t>(at)).player, .played = true, .minutes = static_cast<int>(seconds / 60)});
  return r;
}

std::vector<float> sprint_of_each(Practice& practice, const ViewedMatch& match, int frames) {
  std::vector<float> metres;
  for (const ViewedPlayer& p : match.eleven()) {
    practice.set_player(p.traits);
    practice.place_player({-45, 0, 0}, kAhead);
    practice.place_ball({0, kBallRadius, 30});
    for (int n = 0; n < frames; ++n) practice.frame({Pad::sprint, {Stick{kAhead, 1.0f}, Stick{}}});
    metres.push_back(practice.state().motion[Practice::kPlayer].position.x + 45);
  }
  return metres;
}

}  // namespace pes::platform
