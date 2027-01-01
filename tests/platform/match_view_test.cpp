// The test view of a career's match (docs/md1-plan.md, part 6): whose abilities the steered player gets, who stands where, and that its report is refused.
#include "match_view.h"

#include <cstdio>
#include <set>
#include <stdexcept>
#include <string>

#include "match/setup_traits.h"

using namespace pes::platform;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {

// Every field has a value of its own, so that a value taken from a wrong one shows.
void abilities() {
  SetupPlayer p;
  p.id = 4522;
  for (size_t f = 0; f < p.fields.size(); ++f) p.fields[f] = f < 60 ? int(f) + 40 : 0;
  p.fields[46] = 189;
  p.fields[67] = p.fields[70] = p.fields[107] = 1;
  const PlayerTraits t = traits_of(p);
  CHECK(t.number == 4522 && t.height == 189.0f && t.runner.body == 189.0f / 180.0f);
  CHECK(t.with_ball.dribbling == 57 && t.with_ball.ball_control == 58 && t.with_ball.tight_possession == 59);   // 17, 18, 19
  CHECK(t.usual_dribbling == 57 && t.usual_control == 58);
  CHECK(t.kicking.finishing == 60 && t.kicking.low_pass == 61 && t.kicking.lofted_pass == 62 && t.kicking.heading == 63 && t.kicking.curl == 67 && t.kicking.kicking_power == 76);
  CHECK(t.runner.speed == 73 && t.with_ball.speed == 73 && t.runner.acceleration == 77 && t.with_ball.acceleration == 77 && t.runner.defence == 55);
  CHECK(t.with_ball.physical == 74 && t.kicking.strength == 74 && t.balance == 75 && t.jump == 78 && t.ball_winning == 64 && t.place_kicking == 66);
  CHECK(t.kicking.skills == (uint64_t{1} | uint64_t{1} << 3 | uint64_t{1} << 40) && t.with_ball.lifts && !t.trickster);
  CHECK(t.free_kick_style == 95 && t.penalty_style == 96 && t.running.trunk_with_ball == 91 && t.running.arms_with_ball == 92 && t.running.trunk == 93 && t.running.arms == 94);
  CHECK(!t.destroyer && !t.keeping.goes_out && !t.keeping.stays_near && !t.keeping.stops_penalties && t.keeping.left_handed);
  p.fields[43] = 0, p.fields[97] = 1;
  const auto playing = [&](int style) { return p.fields[59] = style, traits_of(p); };
  CHECK(playing(9).destroyer && playing(16).keeping.goes_out && playing(17).keeping.stays_near && !playing(17).keeping.goes_out && !playing(16).destroyer);
  CHECK(playing(0).keeping.stops_penalties && !playing(0).keeping.left_handed);
  p.fields[42] = 0, p.fields[60] = 1;
  CHECK(t.kicking.left_footed && t.with_ball.left_footed && !traits_of(p).kicking.left_footed && traits_of(p).trickster);
}

Setup two_teams(bool away_is_his) {
  Setup s;
  s.match = {7, 20210915};
  for (size_t side = 0; side < 2; ++side) {
    SetupSide& t = s.sides[side];
    t.team = uint32_t(side), t.managed = away_is_his == (side == 1);
    t.formation = {0, 1, 1, 2, 3, 5, 5, 8, 9, 10, 12};
    for (size_t k = 0; k < 11; ++k) t.tactics[0].set_slot(0, k, t.formation[k], uint8_t(3 + 4 * k), uint8_t(k == 0 ? 52 : k % 2 ? 20 : 84));
    t.places.fill(-1);
    for (int k = 0; k < 14; ++k) t.squad.push_back({.player = uint32_t(100 * side) + uint32_t(k)}), t.squad.back().fields[46] = 180;
    for (int k = 0; k < 11; ++k) t.places[size_t(k)] = 13 - k;   // not the squad's order
  }
  return s;
}
ViewedMatch view_of(const Setup& s) {
  return viewed_match(s, [](const SetupSide& t) { return "team " + std::to_string(t.team); }, [](const SetupPlayer& p) { return std::to_string(p.player); });
}

void elevens(bool away_is_his) {
  Setup s = two_teams(away_is_his);
  s.sides[0].places[4] = -1;   // an empty place
  const ViewedMatch v = view_of(s);
  CHECK(v.user == (away_is_his ? 1u : 0u) && v.sides[0].size() == 10 && v.sides[1].size() == 11 && v.teams[1] == "team 1");
  for (size_t side = 0; side < 2; ++side) {
    std::set<std::pair<float, float>> places;
    size_t n = 0;
    for (size_t k = 0; k < 11; ++k) {
      if (s.sides[side].places[k] < 0) continue;
      const ViewedPlayer& p = v.sides[side].at(n++);
      CHECK(p.player == s.sides[side].squad[size_t(s.sides[side].places[k])].player && p.position == s.sides[side].formation[k]);
      CHECK(std::abs(p.place.x) < kPitch.goal.line && std::abs(p.place.z) < kPitch.half_width);
      places.insert({p.place.x, p.place.z});
    }
    CHECK(places.size() == n);   // nobody stands on another
    CHECK((v.sides[side][0].place.x < 0) == (side == v.user));   // the user's goalkeeper at the left end
    CHECK((v.sides[side][1].place.z < 0) == (side == v.user));   // y below 52 is the team's left
  }
  CHECK(v.eleven()[v.first()].position == 12);
}

void report() {
  const Setup s = two_teams(false);
  const Report r = left_match(s, 185.0);
  CHECK(r.match == s.match && !r.finished && r.players[0].size() == 11 && r.players[1].size() == 11 && r.players[0][0].minutes == 3);
  CHECK(report_fault(s, r).find("broken off") != std::string::npos);
  Report as_finished = r;
  as_finished.finished = true;
  CHECK(report_fault(s, as_finished).find("broken off") == std::string::npos);   // refused for that reason
  Setup nobody = s;
  nobody.sides[0].places.fill(-1);
  bool refused = false;
  try { view_of(nobody); } catch (const std::runtime_error&) { refused = true; }
  CHECK(refused);
  Setup no_height = s;
  no_height.sides[0].squad[13].fields[46] = 0;
  refused = false;
  try { view_of(no_height); } catch (const std::runtime_error&) { refused = true; }
  CHECK(refused);
}

}  // namespace

int main() {
  abilities(), elevens(false), elevens(true), report();
  if (!fails) std::printf("match view: ok\n");
  return fails ? 1 : 0;
}
