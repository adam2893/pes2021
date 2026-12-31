#include "match/save_start.h"

#include <algorithm>
#include <cmath>

#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::turn;
using math::turned;
using math::wrapped_degrees;
using enum SaveFlag;

constexpr float kLess = 0.10868593f, kMore = 0.3260578f;   // metres by which his hands may be led up or down
constexpr float sign(float v) { return 0.0f > v ? -1.0f : 1.0f; }
float ability_share(int32_t ability) { return math::ramp_up(static_cast<float>(ability), 40.0f, 99.0f); }

class Start {
 public:
  Start(const SaveSituation& situation, const SaveChoice& choice)
      : s(situation), c(choice), data_(s.animation), left_(has(c.flags, mirrored)), steps_(c.step.frames > 0), facing_(steps_ ? c.step.facing : s.begins_facing),
        from_(steps_ ? s.begins + c.step.way : s.begins), meets_(c.manner == 8 ? c.target : s.meets),
        ball_from_start_(ball_from_start(data_, c.clip, left_, 0, s.body)), ball_from_body_(ball_from_body(data_, c.clip, left_, 0, s.body)) {}

  SaveStart run();

 private:
  bool is(SaveKind kind) const { return s.kind == kind; }
  int32_t rate() const { return static_cast<int32_t>(s.rate); }
  float height(int32_t part) const { return kBodyHeights[static_cast<size_t>(part)] * s.body; }

  bool turns_to_wanted() const;
  float wanted_turn(float to_ball) const;
  float most_turn(float wanted) const;
  void give_speeds(BallReach& reach) const;
  float height_led() const;

  const SaveSituation& s;
  const SaveChoice& c;
  const anim::AnimationData& data_;
  const bool left_, steps_;
  const float facing_;                          // when the movement begins
  const Vec3 from_, meets_;
  const Vec3 ball_from_start_, ball_from_body_;  // at the touch, in the axes he has at the beginning: from where he began, and from where he is then
};

// Whether he turns to where the search wants him to face. Otherwise he only brings his hands into line with the ball.
bool Start::turns_to_wanted() const {
  bool free = !is(SaveKind::punches) && (c.wanted.reach <= 1 || (c.wanted.reach == 2 && is(SaveKind::deflects) && (c.manner == 4 || c.manner == 1))) && c.wanted.depth <= 1 &&
              !has(c.flags, from_ground) && !has(c.flags, close);
  if (s.late_block) free = true;
  bool wanted = c.third != 2 || free || is(SaveKind::snaps_under) || is(SaveKind::blocks) || (has(c.flags, from_ground) && c.clip == 1636);
  if (steps_ && has(c.flags, turns_first) && c.wanted.reach != 0 && c.third == 2 && !is(SaveKind::snaps_under)) wanted = false;
  return wanted && s.clip != 2013;
}

float Start::wanted_turn(float to_ball) const {
  if (is(SaveKind::blocks) && s.attacker) {
    // If he comes from about there: he faces the attacker.
    const float along = direction(meets_, *s.attacker), turns = turn(facing_, along);
    if (turn(facing_, to_ball) * turns > 0.0f && 30.0f > std::fabs(turn(direction(s.place, meets_), along))) return turns;
  }
  if (!turns_to_wanted()) return turn(wrapped_sum(facing_, math::direction_degrees(ball_from_start_)), to_ball);
  if (c.clip == 1626) {
    // He ends at most 110 degrees away from the other goal.
    if (const float turns = turn(facing_, wrapped_degrees(s.from_other_goal + 180.0f)); std::fabs(turns) > 110.0f) return turns - sign(turns) * 110.0f;
  }
  // As the original has it: the way of the step is turned by his facing twice.
  const float unturned = wrapped_degrees(wrapped_sum(wrapped_degrees(wrapped_degrees(s.begins_facing) * -1.0f), c.step.facing) - s.begins_facing);
  const float hands = math::direction_degrees(turned(c.step.way, unturned) + ball_from_start_);
  float share = 0.4f;
  if (c.wanted.reach == 0 && c.wanted.depth < 2) share = 0.0f;
  if (c.wanted.reach == 1) share = 0.2f;
  if (c.wanted.reach == 2) share = 0.3f;
  if (has(c.flags, from_ground)) share = 0.8f;
  return (1.0f - share) * turn(facing_, c.wanted_facing) + turn(wrapped_sum(facing_, hands), to_ball) * share;
}

float Start::most_turn(float wanted) const {
  float most = 0;
  switch (s.kind) {
    case SaveKind::blocks: most = s.constants.turn_reacts; break;
    case SaveKind::catches: most = s.constants.turn_catches; break;
    case SaveKind::punches: most = s.constants.turn_runs_out; break;
    case SaveKind::snaps_under: most = s.constants.turn_falls; break;
    case SaveKind::scoops_out: most = c.wanted.reach > 2 || c.wanted.depth > 1 ? s.constants.turn_parries : s.constants.turn_parries_near; break;
    case SaveKind::deflects:
      most = s.constants.turn_dives;
      if (c.manner == 4) most = 90.0f;
      if (c.manner == 0 && c.wanted.reach == 2) most *= 0.8f;
      if (c.manner == 1 && 0.0f > c.ball_from_start.z && c.wanted.reach >= 3) most = 45.0f;
      break;
  }
  if (s.more_ways) most = 90.0f;
  if (is_down_clip(s.clip) || has(c.flags, from_ground)) {
    most = c.clip == 1392 ? 30.0f : c.clip == 2025 ? 45.0f : one_of(c.clip, {1393, 2026}) ? 60.0f : 120.0f;
    if (c.step.clip >= 1928 && c.step.clip <= 1931) most = std::min(most, 60.0f);
  }
  if (s.late_block && c.wanted.reach == 0 && c.wanted.depth == 1) most = std::max(most, 90.0f);
  if (!has(c.flags, from_ground)) {
    const float trunk = turn(facing_, s.body_facing);
    if (sign(wanted) == sign(trunk)) {
      if (std::fabs(trunk) > std::fabs(most)) most += std::fabs(trunk);
    } else if (!steps_ && most > std::fabs(turn(wrapped_sum(facing_, wanted), s.body_facing))) {
      most = 180.0f;
    }
  }
  if (steps_ && has(c.flags, turns_first)) most = std::min(most, 45.0f);
  return most;
}

// By how much he may speed up, slow down or drift for the ball, km/h. The better he is, the more.
void Start::give_speeds(BallReach& r) const {
  const float good = ability_share(save_skill(s, c.manner));
  const int32_t reach = c.wanted.reach;
  const bool quick_rate = rate() > 30;
  r.faster = 3.0f, r.backwards = 3.0f, r.slower = 8.0f, r.to_left = r.to_right = r.sideways_slower = 7.0f;

  float side;
  if ((is(SaveKind::catches) || is(SaveKind::deflects)) && reach >= 4) {
    side = reach >= 5 ? good * 0.7f + 0.5f : good * 0.5f + 0.7f;
  } else {
    if (is(SaveKind::catches) && steps_) r.backwards *= 1.1f;
    side = good * (reach < 4 ? 0.4f : 0.3f) + 0.8f;
  }
  if (has(c.flags, from_ground)) {
    if (is(SaveKind::blocks)) side = good * 0.4f + 0.7f;
    else side = good * 0.3f + (reach >= 4 ? 0.5f : 0.8f);
  }
  float ahead = good * 0.5f + 0.7f;
  if (has(c.flags, slanting)) ahead += 0.2f;
  if (is(SaveKind::blocks)) is_down_clip(s.clip) ? ahead *= 0.8f : side += 0.2f;

  const bool near_ahead = s.close && c.wanted.depth >= 2, across = has(c.flags, runs_across);
  r.faster *= near_ahead ? ahead : ahead * 1.4f;
  if (c.clip == 1390) {
    r.backwards *= side * 1.5f;
  } else {
    if (std::fabs(c.turn) > 45.0f) r.backwards *= side * (quick_rate ? 1.1f : 1.3f);
    else if (is(SaveKind::catches) && steps_) r.backwards *= quick_rate ? 1.1f : 1.3f;
    else if (!quick_rate) r.backwards *= 1.2f;
    r.sideways_slower *= near_ahead ? ahead * 0.8f : side * (across ? 1.5f : 1.1f);
  }
  const float drifts = side * (c.third != 2 ? 1.5f : across ? 1.3f : 1.1f);
  r.to_right = r.to_right * drifts * side, r.to_left = r.to_left * drifts * side;
  if (steps_ && c.step.clip == 1907) r.slower *= 1.2f;
  if ((reach < 5 || has(c.flags, from_ground)) && s.other_close && c.wanted.depth >= 2) r.to_left *= 0.5f, r.to_right *= 0.5f, r.backwards *= 1.5f;
}

// How far his hands may be led up or down from where the movement has them.
float Start::height_led() const {
  const float reaching = ability_share(s.ability_44) * 0.4f + 0.8f, ball = meets_.y;
  float most = (kBodyHeights[5] * s.body - kBodyHeights[2] * s.body) * s.body * 0.5f + kLess;
  if (most + ball > height(10) && c.wanted.height >= 10 && ball > height(10)) most = reaching * kMore;
  if (has(c.flags, from_ground) && !has(c.flags, turns_away) && c.wanted.height >= 4 && ball > height(4)) most = reaching * kLess;
  if (has(c.flags, close) && c.wanted.depth >= 2 && is(SaveKind::catches) && ball > height(c.second == 1 ? 5 : 6)) most = reaching * kLess;
  if (is(SaveKind::scoops_out) && has(c.flags, parries_low)) most = kLess;
  return most;
}

SaveStart Start::run() {
  const SavePace pace = save_pace(s, c);
  SaveStart r{.clip = c.clip, .mirrored = left_, .play_speed = pace.wanted > pace.most ? pace.most : std::max(pace.least, pace.wanted)};
  const anim::Touch touched = data_.info.touches.at(c.clip);
  const anim::Jump jump = data_.info.jumps.at(c.clip);
  const auto frames = [&](int32_t clip_frames) { return anim::match_frames(clip_frames, 1.0f, s.rate); };
  r.touch = anim::match_frames(touched.frame, r.play_speed, s.rate);
  r.whole = r.touch + c.step.frames + 1;
  r.jumps_from = static_cast<int32_t>(static_cast<float>(frames(jump.from)) / r.play_speed);
  r.lands = std::max(0, r.touch + frames(jump.to) - frames(touched.frame));

  const float wanted = wanted_turn(direction(from_, meets_)), most = most_turn(wanted);
  r.turn = wanted > most ? most : std::max(-most, wanted);
  r.facing_before = facing_;
  const float facing = wrapped_sum(facing_, r.turn);
  const Vec3 ball = turned(ball_from_body_, facing);
  r.last_step = step_at_touch(data_, c.clip, left_, 0, 1.0f, s.body, s.rate);
  r.last_step = scaled(r.last_step, r.play_speed);

  BallReach reach{.clip = c.clip, .mirrored = left_, .ball = meets_, .turn = r.turn, .frames = r.touch, .slack = {.to_ball = kLess * 0.5f}, .play_speed = r.play_speed};
  give_speeds(reach);
  const Vec3 way = ball_from_start_ - ball_from_body_;   // of the movement until the touch
  const Vec3 end = place_by_way(way, reach, {from_, facing_, s.step, s.body, s.rate}, data_);
  reach.places = {.end = end, .need = {meets_.x - ball.x, 0.0f, meets_.z - ball.z}};
  const ReachResult reached = reach_ball(reach, {from_, steps_ && has(c.flags, turns_first) ? c.step.facing : s.begins_facing, s.step, s.body, s.rate}, data_);
  r.own_place = turned(way, facing) + s.begins + c.step.way;

  r.place = reached.place, r.reason = reached.reason, r.reaches = reached.reaches;
  if (s.late_block && c.wanted.height >= 3 && c.wanted.reach >= 1) {
    const Vec3 to = turned({ball_from_body_.x, 0.0f, ball_from_body_.z}, facing_);
    const float far = std::sqrt(to.x * to.x + 0.0f + to.z * to.z);
    if (far != 0.0f) r.place.x += to.x / far * 0.054342967f, r.place.z += to.z / far * 0.054342967f;
  }
  float up = meets_.y - ball_from_body_.y;
  if (c.clip == 1465) up += 0.086948745f;
  if (one_of(c.clip, {1524, 1525})) up += -kLess;
  r.place.y = up;
  const float led = height_led();
  if (std::fabs(up) > led) r.reaches = false, r.place.y = up > led ? led : -led > up ? -led : up;
  if (!r.reaches) {
    // Too high counts only when it is more than he would have to change his speed for.
    const float metres = 1000.0f / (s.rate * 3600.0f), n = static_cast<float>(r.whole);
    const auto far = [&](float kmh) { return kmh * metres * n; };
    const float level = far(reached.change.x) * far(reached.change.x) + far(reached.change.z) * far(reached.change.z);
    if (r.reason == 0 || up * up > level) r.reason = 8;
  }
  if (has(c.flags, out_of_run) && !has(c.flags, runs_across) && !has(c.flags, at_feet)) r.place = end, r.reaches = false, r.reason = 3;
  r.hands = ball + r.place;
  return r;
}

}  // namespace

int32_t save_skill(const SaveSituation& s, int32_t manner) {
  const auto near_ninety = [](int32_t v, int32_t times, int32_t base) { return v >= 40 && v <= 90 ? times * (v - 40) / 3 + base : v; };
  int32_t skill = s.ability_34;
  if (s.kind == SaveKind::catches && ball_kmh(s, 0) < 50.0f) {
    skill = near_ninety(std::max({s.ability_34, s.sure, s.quick}), 1, 73);
  } else {
    switch (s.kind) {
      case SaveKind::punches: skill = s.ability_35; break;
      case SaveKind::blocks: skill = s.quick; break;
      case SaveKind::scoops_out: skill = near_ninety(s.quick, 2, 57); break;
      case SaveKind::deflects: skill = manner == 1 || manner == 4 || manner == 5 ? near_ninety(s.sure, 1, 73) : near_ninety(s.quick, 2, 57); break;
      case SaveKind::catches: case SaveKind::snaps_under: break;
    }
    if (skill < 90) skill = 98 * skill / 100;
    if (s.stops_penalties && s.restart == 6) skill += 15;
  }
  return std::clamp(skill, 40, 99);
}

SavePace save_pace(const SaveSituation& s, const SaveChoice& c) {
  const int32_t rate = static_cast<int32_t>(s.rate);
  const int32_t frames = std::max(1, c.until - c.step.frames);
  const float wanted = s.rate * static_cast<float>(anim::match_frames(s.animation.info.touches.at(c.clip).frame, 1.0f, 60.0f)) / static_cast<float>(60 * frames);
  const int32_t skill = std::min(90, save_skill(s, has(c.flags, SaveFlag::late_block) ? 1 : c.manner));
  float most = ability_share(skill) * ((s.kind == SaveKind::blocks) ? 0.4f : 0.3f) + ((s.kind == SaveKind::blocks) ? 1.0f : (s.kind == SaveKind::catches) ? 0.95f : 0.9f);
  float least = 0.85f;
  if ((s.kind == SaveKind::catches) || (s.kind == SaveKind::snaps_under)) least = 0.8f;
  if ((s.kind == SaveKind::deflects)) {
    if (0.0f > c.ball_after_step.z) least = 0.95f;
    if (c.step.frames > rate / 10 && c.step.frames == c.step.whole && c.wanted.reach >= 4) least += 0.1f;
  }
  if (one_of(c.clip, {1342, 1347, 1392, 1394, 1395, 1409, 1410, 1411, 1412, 1413, 1414, 1422, 1423, 1424, 1425, 1426, 1427})) most += 0.15f;
  if (one_of(c.clip, {1389, 1396})) most += 0.3f;
  if (one_of(c.clip, {1354, 1369, 1370, 1371, 1381, 1383, 1385, 1387, 1514, 1515, 1522, 1523, 1615, 1626, 1651, 1669})) least += 0.2f, most += 0.2f;
  if (one_of(c.clip, {1380, 1382, 1384, 1386}) && c.ahead_kmh > 16.0f) most += 0.2f;
  return {.wanted = wanted, .least = std::min(least, most - 0.1f), .most = most};
}

SaveStart start_save(const SaveSituation& s, const SaveChoice& c) { return Start(s, c).run(); }

std::optional<LiftOrder> lift_in_save(SaveKind kind, const SaveClass& wanted, const SaveStart& start, const anim::MotionInfo& info, float body, float rate) {
  constexpr float kMuch = 0.434743732f, kHalf = 0.217371866f;   // metres
  const int32_t clip = start.clip, touch = start.touch, soon = static_cast<int32_t>(rate) / 4;
  const auto touches = info.touches.of(clip);
  const int32_t part = touches.empty() ? 1 : touches[0].part;   // 1: as the original has it
  const bool foot = one_of(part, {2, 5}), arm = (part >= 12 && part <= 14) || (part >= 16 && part <= 18);
  const float up = start.place.y;
  bool special = false;   // a hand that could reach the ball anyway: only what the arm cannot do
  if (arm && start.hands.y < (kind == SaveKind::punches ? 0.0f : kBodyHeights[10] * body * body * 0.95f)) {   // his size counts twice in the original
    special = start.hands.y > kBodyHeights[7] * body * body || wanted.reach >= 4 || (wanted.height >= 6 && wanted.reach >= 3) || one_of(clip, {1455, 1487, 1665, 1490, 1612, 1648, 1604});
    if (!special) return std::nullopt;
  }
  LiftOrder lift{.from = start.jumps_from, .until = start.lands != 0 ? start.lands - 1 : 0, .top = touch + 2};
  if (start.jumps_from < touch && touch < start.lands) {
    if (special) {
      lift.height = wanted.height >= 8 ? limited(up, -0.1f, 0.15f) : limited(up, -0.05f, 0.1f);
    } else {
      lift.height = limited(up, clip == 1525 ? -0.2f : wanted.height >= 8 ? -0.15f : -0.1f, wanted.height >= 10 ? kMuch : kHalf);
      if (clip == 1325 && up > 0.0f) lift.height = up * 0.7f;
    }
    if (clip == 1595) lift.height += body * 0.03f;
    if (std::abs(lift.until - touch) > soon) lift.until = touch + soon;
    return lift;
  }
  if (start.reaches == 0 && wanted.height < 10 && !special) return std::nullopt;
  const SaveClip* const row = save_clip(clip);
  const float most = (wanted.height >= 10 && row != nullptr && row->height >= 10 ? kMuch : foot || clip == 1461 ? 0.2f : 0.15f) * body;
  lift.height = limited(up, -most, most);
  if (one_of(part, {1, 2, 4, 5})) lift.height -= body * 0.04f;
  if (clip == 1535 && wanted.height >= 10) lift.height += body * 0.05f;
  const auto cancels = info.cancels.of(clip);
  const auto frames = [&](int32_t of_clip) { return anim::match_frames(of_clip, 1.0f, rate); };
  const int32_t first = cancels.empty() ? 0 : frames(cancels[0].frame), out = frames(info.ends.at(clip).blend_out);
  if (one_of(save_ends(clip), {5, 8})) lift.until = touch + 2;
  else if (first != 0) lift.until = first - 1;
  else if (out != 0) lift.until = out - 1;
  lift.from = std::min(lift.from, touch - 2);
  if (std::abs(lift.until - touch) > soon) lift.until = touch + soon;
  if (lift.from == 0) lift.from = touch / 2;
  return lift;
}

std::optional<Vec3> could_go_elsewhere(const SaveMemory& save, int32_t frame, float rate) {
  if (save.step != 2 || save.out_of_run || save.wanted.reach == 0 || frame > static_cast<int32_t>(rate * 8.0f / 60.0f + 0.5f)) return {};
  return save.meets;
}

}  // namespace pes::match
