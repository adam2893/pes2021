#include "match/keeper_place.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "match/action_groups.h"
#include "match/body_height.h"
#include "match/high_ball.h"
#include "match/match_state.h"
#include "match/next_play.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::ramp_down;
using math::ramp_up;

constexpr int32_t kRuns = 2, kWatches = 3;                       // KeeperPlaceOrder::action
constexpr int32_t kTraps = 7, kShoots = 10, kBlocksKick = 14, kSkill = 18, kTakesPenalty = 54;   // BoardPlayer::action
constexpr int32_t kHead = 10;                                    // BoardPlayer::limb
constexpr int32_t kNear = 10;                                    // PlaceMemory::mode
constexpr int32_t kOpponentHas = 1, kOwnSideHas = 2, kAlone = 3, kPenalty = 6;   // PlaceMemory::rule
constexpr float kNever = 250.0f;                                 // a time of arrival
constexpr float kBallBehindLine = kBallRadius * 3.0f;

constexpr bool passes(int32_t kind) { return (kind >= 1 && kind <= 3) || kind == 16; }
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
float off(float from, float to) { return std::fabs(turn_between(from, to)); }
constexpr Vec3 on_ground(const Vec3& place) { return {place.x, 0.0f, place.z}; }

class Placing {
 public:
  Placing(const KeeperPlaceView& view, KeeperRuns& runs, PlaceMemory& memory, MatchRandom& random)
      : v(view), b(view.board), he(b.players.at(static_cast<size_t>(view.player))), pitch(b.pitch), runs_(runs), m(memory), random_(random), side(view.attack_side), attack(side > 0.0f ? 90.0f : 270.0f), rate(b.rate),
        frames(static_cast<int32_t>(b.rate)) {}

  KeeperPlaceOrder frame();                     // 0x1409E2A80

 private:
  const Vec3& ball(int32_t n = 0) const { return b.ball.point(n).position; }
  Vec3 ball_step() const { return b.ball.step(0, rate); }
  float ball_kmh() const { return kmh_from(math::length(ball_step()), rate); }
  float ball_way() const { return math::direction_degrees(ball_step()); }
  float own_kmh() const { return kmh_from(math::length(he.expected), rate); }
  float own_way() const { return math::direction_degrees(he.expected); }
  float from_ball_squared() const { return b.kept.squared[static_cast<size_t>(v.player)]; }
  float kept_to_ball() const { return b.kept.to_ball(v.player); }
  const KeptDistances::Goal& kept_goal() const { return b.kept.goal(-side); }   // his own
  float from_goal(const Vec3& place) const { return level_squared(place, goal()); }
  Vec3 goal() const { return {-side * pitch.goal.line, 0.0f, 0.0f}; }
  bool in_play() const { return b.phase == 1; }
  bool against_penalty() const { return b.staged || (!in_play() && b.restart.side != side_of(v.player) && b.restart.kind == kPenaltyRestart); }   // it is still to be taken
  bool own_side(int32_t player) const { return side_of(player) == side_of(v.player); }
  const BoardPlayer& player(int32_t p) const { return b.players[static_cast<size_t>(p)]; }
  const Arrival& first() const { return b.arrivals[static_cast<size_t>(side_of(v.player))][0]; }
  const Arrival& first_other() const { return b.others_of(v.player)[0]; }
  float others_frames() const { return v.beaten ? static_cast<float>(v.beaten_from) : first_other().frames; }
  int32_t owner_or_next() const { return is_player(b.owner) ? b.owner : b.next; }
  float skill() const { return ramp_up(static_cast<float>(v.gk_awareness), 40.0f, 99.0f); }
  bool outside_area() const { return pitch.penalty_area_x - 1.0f > std::fabs(he.place.x) || std::fabs(he.place.z) > pitch.penalty_area_half_width + 1.0f; }
  // The ball crosses before him: neither towards his goal nor away from it.
  bool ball_crosses(const Vec3& from) const {
    const float turned = off(direction(from, ball()), ball_way());
    return turned > 45.0f && turned < 135.0f;
  }
  void keep_before_line(Vec3& place, float metres) const {
    if (std::fabs(place.x) > pitch.goal.line - metres) place.x = sign(place.x) * (pitch.goal.line - metres);
  }

  bool high_ball() const { return match::high_ball(b, v.player); }
  bool cross_reaches_him(const Vec3& there, float closer) const;

  bool guards_against_next(const Vec3& soon);
  void danger();

  void begin_rule(int32_t rule) { if (m.rule != rule) m.rule = rule, m.stage = 0; }
  void keep(const Vec3& place, int32_t stage) {
    if (level(he.place, place) > 0.2f) m.stage = stage, m.kept = place, m.kept_frame = b.frame;
  }
  Vec3 on_the_line();
  bool covers_shot(Vec3& place) const;
  int32_t closed_by(const Vec3& from, float way, float width, float metres, int32_t later) const;
  bool covers_open_side(int32_t opponent, Vec3& place, float way);
  Vec3 covers_corner(const Vec3& place, float way, float length, float amount, float far_share) const;
  float corner_share(float side_way, float from, float to, float far) const;
  std::optional<Vec3> on_goal_line(float far);
  Vec3 opponent_has();
  std::optional<Vec3> waits_on_line(const Vec3& place, float far);
  bool may_go_out(int32_t opponent) const;
  Vec3 alone();
  Vec3 own_side_has();
  Vec3 after_save(Vec3 place);
  Vec3 place();

  int32_t pace_near(const Vec3& target) const;
  int32_t pace_far(const Vec3& target) const;
  int32_t pace(const Vec3& target);
  int32_t chosen_action(const Vec3& target, int32_t pace);
  int32_t action(const Vec3& target, int32_t pace);
  void finish(KeeperPlaceOrder& o) const;
  void bend(KeeperPlaceOrder& o) const;
  Vec3 looks_at(const Vec3& target) const;

  const KeeperPlaceView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const PitchMeasures& pitch;
  KeeperRuns& runs_;
  PlaceMemory& m;
  MatchRandom& random_;
  const float side, attack;                     // the way his side attacks: 1 or -1, and in degrees
  const float rate;
  const int32_t frames;                         // match frames in a second
  const Vec3 behind{-(pitch.goal.line + 1.0f) * side, 0.0f, 0.0f};   // his goal: a metre behind the middle of its line. All lines begin here
};

// A pass that crosses before the goal and that he is at before the first opponent.
bool Placing::cross_reaches_him(const Vec3& there, float closer) const {
  const Vec3 flies = ball_step();
  return !is_player(b.owner) && std::fabs(flies.z) > std::fabs(flies.x) && square(pitch.goal.line - pitch.penalty_mark_x - closer) > level_squared(behind, there);
}

// Nobody has the ball: he looks to where it is played next. False when he already knows better than high_ball(). 0x1409E2A80, its middle
bool Placing::guards_against_next(const Vec3& soon) {
  const float metres = level(he.place, b.next_place), to_next = direction(he.place, b.next_place);
  m.danger = he.place;
  go_on(m.danger, turned_towards(to_next, direction(he.place, soon), 8.0f), metres);
  if (!is_player(b.next) || own_side(b.next)) return true;
  const BoardPlayer& o = player(b.next);
  const auto mine = static_cast<int32_t>(b.frames_of(v.player));
  auto his = static_cast<int32_t>(b.frames_of(b.next));
  if (o.action == kShoots && o.touch != 0 && o.before_touch()) {
    // Not included: he sees a shot whose way has changed since the frame before as soon as anybody could. The original keeps both ways, but has made them equal again by the time he looks.
    const auto most = static_cast<int32_t>(between(0.0f, rate / 3.0f, skill() * 100.0f));
    his = o.touch - o.played;
    if (his <= most) m.shot_way = o.ball_way;
  }
  if (mine <= his || his >= static_cast<int32_t>(kNever)) {
    m.danger = b.next_place;
    return true;
  }
  const float to_goal = direction(ball(), behind);
  if (off(to_goal, direction(ball(), {behind.x, 0.0f, pitch.goal.half_width})) + 5.0f > off(to_goal, ball_way())) {
    m.danger = ball(his);
    return true;
  }
  if (his >= 2 * frames / 3) return true;
  const auto after = static_cast<float>(his);
  const Vec3 then{after * o.step.x + o.place.x, after * o.step.y + o.place.y, after * o.step.z + o.place.z};
  if (o.action == 4 || o.action == kTraps) {
    m.danger = then;
    return true;
  }
  if (o.action != kShoots) return true;
  m.danger = o.limb == kHead || m.shot_way >= 0.0f ? ball(his) : then;
  return false;
}

void Placing::danger() {
  const Vec3 before = m.danger;
  const Vec3& soon = ball(std::min(static_cast<int32_t>(rate / 1.5f), static_cast<int32_t>(rate * 0.21f)));
  m.danger = soon, m.shot_way = -1.0f;
  if ((is_player(b.owner) || guards_against_next(soon)) && high_ball()) m.danger = level(before, b.next_place) <= 0.6f ? before : b.next_place;

  if (const float x = std::fabs(m.danger.x); x > pitch.goal.line) {
    if (x <= pitch.goal.line + 3.0f) {
      m.danger.x = sign(m.danger.x) * pitch.goal.line;
    } else if (const float along = m.danger.x - ball().x; std::fabs(along) > 0.00000011920929f) {   // where the way to it crosses the goal line
      const float share = (sign(ball().x) * pitch.goal.line - ball().x) / along;
      m.danger = {along * share + ball().x, (m.danger.y - ball().y) * share + ball().y, (m.danger.z - ball().z) * share + ball().z};
    } else {
      m.danger = foot_on(ball(), m.danger, behind).value_or(Vec3{0.0f, -1.0f, 0.0f});
    }
  }
  if (m.begun == 0) m.begun = b.frame;
  m.nearest = foot_on(m.danger, behind, he.place).value_or(m.danger);
}

// The best place against a shot: on the line between the danger and his goal, farther out the farther everything is away. 0x1409E0390
Vec3 Placing::on_the_line() {
  const float way = direction(behind, m.danger), far = level(behind, m.danger), aside = ramp_up(off(way, attack), 0.0f, 50.0f);
  const float least = (pitch.goal.half_width + 0.5f) * aside + ((1.0f - aside) + (1.0f - aside));
  float last = side * v.last_line;
  if (std::fabs(v.defence_line - last) > 10.0f) last = sign(last - v.defence_line) * 10.0f + v.defence_line;
  float out = std::max(-pitch.goal_area_x, (last + v.defence_line) * 0.5f - 25.0f) + pitch.goal.line;
  out = std::max(std::min(v.stays_near ? 4.0f : v.goes_out ? 20.0f : 15.0f, out), least);
  if (!v.side_has) out = std::min(ramp_up(std::fabs(m.danger.x - he.place.x), 40.0f, 70.0f) * 9.0f + 4.0f, out);
  out = std::min(15.0f, std::min(far, out));
  Vec3 place = behind;
  go_on(place, off(attack, way) > 70.0f ? turned_towards(attack, way, 70.0f) : way, out);
  if (-(pitch.goal.line - 0.8f) > side * place.x) place.x = -(side * (pitch.goal.line - 0.8f));
  m.kept = place;
  if (std::abs(m.side_step_frame - b.frame) > 2 * frames) {
    m.side_step = std::fabs(static_cast<float>(random_.share_of(6)) * 0.1f * (1.0f - skill()));
    if (off(own_way(), way + 90.0f) >= 90.0f) m.side_step = -m.side_step;
    m.side_step_frame = b.frame;
  }
  go_on(place, way + 90.0f, m.side_step);
  return place;
}

// Onto the way of a shot that he sees coming, if it would pass him there. 0x1409DA470
bool Placing::covers_shot(Vec3& place) const {
  const float to_him = direction(m.danger, he.place), metres = level(m.danger, place);
  if (turn_between(to_him, m.shot_way) * turn_between(to_him, direction(m.danger, place)) >= 0.0f) return false;
  place = m.danger;
  go_on(place, m.shot_way, metres);
  return true;
}

// How many of his team-mates in the field stand within so many metres and degrees. `later`: where all will be in so many frames. 0x140A4FEA0, 0x140A4E720
int32_t Placing::closed_by(const Vec3& from, float way, float width, float metres, int32_t later) const {
  int32_t count = 0;
  const auto after = static_cast<float>(later);
  const auto team = static_cast<size_t>(side_of(v.player)) * 11;
  for (size_t p = team; p < team + 11; ++p) {
    if (!v.in_field[p] || (later == 0 && !v.plays[p])) continue;   // later on, somebody who has left the pitch counts too: as in the original
    const BoardPlayer& o = b.players[p];
    const Vec3 there{after * o.step.x + o.place.x, 0.0f, after * o.step.z + o.place.z};
    const float far = level_squared(from, there), aside = angle(direction(from, there), way);
    count += far > 0.0f && far < metres * metres && (later ? aside <= width * 0.5f : aside < width * 0.5f);
  }
  return count;
}

// A little to the side that his team-mates leave open. 0x1409D9B40
bool Placing::covers_open_side(int32_t opponent, Vec3& place, float way) {
  if (own_side(opponent)) return false;
  const BoardPlayer& o = player(opponent);
  const float metres = level(behind, place), to_goal = direction(o.place, behind);
  const int32_t since = std::abs(b.frame - m.shift_frame);
  const auto shifted = [&](float to) {
    place = behind;
    go_on(place, off(attack, to) > 70.0f ? turned_towards(attack, to, 70.0f) : to, metres);
    return true;
  };
  if (since < frames / 10) return shifted(way + m.shift);

  const float left = since >= frames / 2 ? 0.0f : m.shift >= 0.0f ? -6.0f : 6.0f, right = -left;   // he does not change his mind at once
  const int32_t soon = frames / 5;
  const bool touches = o.touch != 0 && o.touch > o.played && o.touch - o.played < soon;
  Vec3 from = touches ? ball(o.touch - o.played) : o.place;
  if (!touches) from = {static_cast<float>(soon) * o.step.x + from.x, 0.0f, static_cast<float>(soon) * o.step.z + from.z};
  const auto count = [&](float aside, float width, float far) { return closed_by(from, math::wrapped_degrees(to_goal + aside), width, far, touches ? 0 : soon); };
  int32_t far_left = count(-15.0f, left + 30.0f, 5.5f), far_right = count(15.0f, right + 30.0f, 5.5f), near_left = count(-30.0f, left + 60.0f, 3.0f), near_right = count(30.0f, right + 60.0f, 3.0f);
  const auto keep_larger = [](int32_t& a, int32_t& c) { if (a != 0 && c != 0) (a >= c ? c : a) = 0; };
  keep_larger(far_left, far_right), keep_larger(near_left, near_right);
  if (far_left == 0 && far_right == 0) return false;
  const bool to_left = far_left != 0;
  const float aside = off(to_goal, attack + 180.0f);
  const float degrees = (((to_left ? near_left : near_right) != 0 ? 5.0f : 3.0f) + ramp_down(aside, 20.0f, 60.0f) * 3.0f) * (1.0f - ramp_up(off(attack, way), 45.0f, 60.0f));
  m.shift_frame = b.frame, m.shift = to_left ? -degrees : degrees;
  return shifted(way + m.shift);
}

// Beside his post against a danger from the side: turned towards the near post, and measured from the line instead of behind it. `way`, `length`: of the line from his goal to the place.
Vec3 Placing::covers_corner(const Vec3& place, float way, float length, float amount, float far_share) const {
  Vec3 out{sign(behind.x) * pitch.goal.line * far_share + (1.0f - far_share) * behind.x, 0.0f, 0.0f};
  length -= std::fabs(out.x - behind.x);
  go_on(out, amount * 7.0f * sign(sign(ball().x) * ball().z) + way, length);
  const float metres = level(he.place, out), now = direction(he.place, out);
  if (off(attack, way) < 50.0f && metres > 0.25f && off(direction(he.place, place), now) < 45.0f) out = he.place, go_on(out, now, metres + 0.1f);
  return out;
}
// How much of that: with the angle to the way his side attacks (none again between the two), less when the danger is far.
float Placing::corner_share(float side_way, float from, float to, float far) const {
  return (side_way > 35.0f ? 1.0f - ramp_up(side_way, from, to) : ramp_up(side_way, 0.0f, 40.0f)) * (1.0f - ramp_up(far, 17.0f, 27.0f));
}

// Against a cross: he waits between the posts. 0x1409DE8C0, its first half
std::optional<Vec3> Placing::on_goal_line(float far) {
  bool waits = high_ball() && far < 18.0f;
  if (const float frames_left = others_frames(); !waits && frames_left < kNever && passes(v.touch.kind)) {
    const Vec3& there = ball(static_cast<int32_t>(frames_left));
    waits = cross_reaches_him(there, 0.0f) && pitch.goal.half_width > std::fabs(there.z) && rate / 12.0f + runs_.frames_to(there) > frames_left;
  }
  if (!waits) return {};
  if (v.goes_out && v.touch.side != 0 && passes(v.touch.kind) && v.touch.place.z * m.danger.z < 0.0f && first_other().frames > rate * 0.4f && static_cast<float>(b.frame - v.touch.frame) < rate * 0.6f) return m.danger;
  const float way = direction(behind, m.danger), metres = std::min(pitch.goal.half_width, std::fabs(m.danger.z)) * 0.5f;
  float x = math::table_sine(way, metres);
  if (x * side < 1.5f) x = side * 1.5f;
  Vec3 place{behind.x + x, 0.0f, math::table_sine(way + 90.0f, metres) + 0.0f};
  if (m.shot_way >= 0.0f) covers_shot(place);
  return place;
}

// 0x1409DE8C0
Vec3 Placing::opponent_has() {
  begin_rule(kOpponentHas);
  if (8.0f - pitch.penalty_area_x > side * m.danger.x) m.stage = 0;
  if (m.stage != 0) {
    const Vec3 kept = m.kept;
    const int32_t since = b.frame - m.kept_frame;
    if (since > frames / 6 || (pitch.penalty_area_x > std::fabs(he.place.x) && since > frames / 24)) m.stage = 0;
    return kept;
  }
  const float far = level(behind, m.danger);
  if (const auto line = on_goal_line(far)) {
    keep(*line, 2);
    return *line;
  }

  Vec3 place = on_the_line();
  int32_t who = b.owner;
  if (!is_player(who) && first().player != v.player && first().frames > first_other().frames - static_cast<float>(frames / 5)) who = first_other().player;
  const bool waits = is_player(who) || first().player == v.player;
  const float own = level(behind, he.place), way = direction(behind, place);
  float length = level(behind, place);
  if (waits && own > length && own - length < 2.0f && off(way, attack) < 60.0f && std::fabs(m.danger.x) > pitch.penalty_area_x && pitch.penalty_area_half_width > std::fabs(m.danger.z)) {
    place = behind, go_on(place, way, own - 0.1f);   // he does not go back for so little
    length = own;
  }
  bool settled = false;
  if (is_player(who)) {
    const BoardPlayer& o = player(who);
    const float z = std::fabs(o.place.z), step_to = sign(he.place.z - m.danger.z);
    const float forward = own_side(who) ? attack : math::wrapped_degrees(attack + 180.0f), sees = direction(o.place, o.looks_at);
    const bool wide = z > pitch.penalty_area_half_width + 3.0f;
    if (wide && std::fabs(o.place.x) > (pitch.goal_area_x + pitch.penalty_area_x) * 0.5f) {
      place.z += step_to * 1.3f, settled = true;
    } else if ((wide || (z > pitch.goal_area_half_width && (off(sees, forward) < 22.5f || off(sees, forward + 180.0f) < 22.5f || std::fabs(o.place.x) > pitch.goal_area_x))) && (o.action == 8 || o.action == 9)) {
      place.z += step_to * 0.8f, settled = true;
    }
  } else {
    who = b.next;
  }
  if (!settled && !(m.shot_way >= 0.0f && covers_shot(place)) && !(is_player(who) && covers_open_side(who, place, way)) && std::fabs(m.danger.z) > pitch.goal.half_width * 0.5f) {
    const float aside = off(attack, way);
    if (aside > 35.0f) length += ramp_up(aside, 55.0f, 80.0f) * 0.1f;
    place = covers_corner(place, way, length, corner_share(aside, 35.0f, 55.0f, far), ramp_up(far, 22.0f, 30.0f));
  }
  keep(place, 2);
  return place;
}

// He waits near his line when he is alone with a high ball or a cross. 0x1409DD470, its first half
std::optional<Vec3> Placing::waits_on_line(const Vec3& place, float far) {
  const bool waited = m.on_line != 0;
  m.on_line = 0;
  const float way = direction(behind, place);
  if (way < 40.0f || (way > 140.0f && way < 220.0f) || way > 320.0f || std::fabs(m.danger.z) > pitch.goal.half_width) return {};
  if (high_ball() && (waited ? 20.0f : 18.0f) > far) {
    m.on_line = 1;
  } else if (const float frames_left = others_frames(); frames_left < kNever && passes(v.touch.kind) && cross_reaches_him(ball(static_cast<int32_t>(frames_left)), 1.0f)) {
    m.on_line = frames_left > rate / 12.0f + runs_.frames_to(place);
  }
  if (m.on_line == 0) return {};
  Vec3 out = behind;
  go_on(out, way, std::max(1.7f, std::min(std::fabs(place.z), pitch.goal.half_width - 1.0f)));
  out.x = (sign(out.x) * pitch.goal.line + out.x) * 0.5f;
  return out;
}

// Whether he may still move to a side: not when the opponent runs past his goal or is about to kick.
bool Placing::may_go_out(int32_t opponent) const {
  const BoardPlayer& o = player(opponent);
  if (on_his_feet(o.action)) {
    const float aside = turn_between(direction(m.danger, behind), direction(o.place, o.aim));
    return !((side > 0.0f && m.danger.z < 0.0f) || (side < 0.0f && m.danger.z > 0.0f) ? aside > 0.0f : aside < 0.0f);
  }
  if ((o.action != 8 && o.action != 9) || o.touch == 0 || !o.before_touch()) return true;
  const float percent = skill() * 100.0f;
  const auto whole = [](float value) { return static_cast<int32_t>(value) & 0xFFFF; };
  return !(o.rest() <= whole(between(0.0f, rate * 0.25f, percent)) && o.played > whole(between(rate * 0.5f, rate * 0.17f, percent)) && off(o.ball_way, b.kept.from_ball[static_cast<size_t>(v.player)]) > 40.0f);
}

// He comes towards an opponent whom nobody else can stop. 0x1409DD470
Vec3 Placing::alone() {
  begin_rule(kAlone);
  const float far = level(behind, m.danger);
  Vec3 place = on_the_line();
  if (const auto line = waits_on_line(place, far)) return *line;

  const float ahead = level(m.danger, place), own = level(behind, he.place), out = level(behind, place);
  float forward = v.stays_near ? ahead / 6.0f * 0.25f : v.goes_out ? ahead / 6.0f + 1.1f : ahead / 6.0f * 0.6f;
  const float most = v.stays_near ? 0.0f : v.goes_out ? 2.5f : 1.5f;
  if (level(he.place, m.nearest) < 1.0f && own > out && ahead > own) forward = std::max(own - out, forward);
  const float half = pitch.goal.half_width;
  forward *= 1.0f - ramp_up(std::fabs(place.z), half - 0.6f, half + 0.4f) / 1.5f;
  go_on(place, direction(place, m.danger), std::min((1.0f - ramp_up(std::fabs(m.danger.x), pitch.goal.line * 0.5f, pitch.penalty_mark_x) * 0.8f) * most, forward));

  const float way = direction(behind, place);
  float length = level(behind, place);
  bool corner = true;
  if (const int32_t who = owner_or_next(); is_player(who)) {
    const bool closed = covers_open_side(who, place, way);
    corner = may_go_out(who) && !closed;
  }
  if (corner && std::fabs(m.danger.z) > half * 0.5f) {
    const float aside = off(attack, way);
    if (aside > 35.0f) length += ramp_up(aside, 55.0f, 80.0f) * 0.1f;
    place = covers_corner(place, way, length, corner_share(aside, 50.0f, 55.0f, far), ramp_up(far, 15.0f, 30.0f));
  }
  return place;
}

// 0x1409DF7D0
Vec3 Placing::own_side_has() {
  begin_rule(kOwnSideHas);
  const float way = direction(behind, m.danger), depth = side * m.danger.x, last = std::fabs(v.last_line);
  if (m.stage == 0) {
    if (last > pitch.penalty_area_x && pitch.goal.line > last) {
      Vec3 place = behind;
      go_on(place, way, (pitch.goal.line - last) * 0.5f);
      return place;
    }
    const float half = pitch.goal.line * 0.5f;
    m.ahead = 3.0f - pitch.penalty_area_x > depth ? 6.0f
              : -half > depth                     ? between(6.0f, 9.0f, ramp_up(depth, -pitch.penalty_area_x, -half) * 100.0f)
              : depth < 0.0f                      ? between(9.0f, 13.0f, ramp_up(depth, -half, 0.0f) * 100.0f)
                                                  : between(13.0f, 20.0f, ramp_up(depth, 0.0f, half) * 100.0f);
    m.ahead = std::min(std::max(pitch.goal.line + (v.defence_line - 25.0f), m.ahead), v.stays_near ? 13.0f : v.goes_out ? 17.0f : 15.0f);
    m.stage = 1;
  } else if (m.stage != 1) {
    if (b.frame - m.kept_frame > frames / 6) m.stage = 0;
    return m.kept;
  }
  float x = math::table_sine(way, m.ahead);
  if (x * side < 3.0f) x = side * 3.0f;
  Vec3 place{behind.x + x, 0.0f, math::table_sine(way + 90.0f, m.ahead) + 0.0f};
  const int32_t who = owner_or_next();
  if (is_player(who) && who != v.player && own_side(who) && -(side * m.danger.x) > pitch.penalty_area_x - 20.0f && first_other().frames > rate * 3.0f) {
    // Out of the way of a ball played back to him.
    const Vec3& from = ball();
    const Vec3 beyond{-(side * pitch.goal.line), 0.0f, -(pitch.goal.half_width * sign(from.z))}, near{beyond.x, 0.0f, pitch.goal.half_width * sign(from.z)};
    const float faces = player(who).facing, to_goal = direction(from, behind);
    const Vec3& post = off(faces, direction(from, near)) <= off(faces, direction(from, beyond)) ? near : beyond;
    if (off(to_goal, direction(from, post)) > off(to_goal, direction(from, place))) {
      const Vec3 on_way = foot_on(from, post, place).value_or(Vec3{0.0f, -1.0f, 0.0f});
      const float aside = direction(place, on_way);
      place = on_way, go_on(place, aside, 2.0f);
    }
  }
  if (level(he.place, place) > 0.2f) keep(place, m.stage + 1);
  return place;
}

// In a save, or in the middle of getting up from it. Nothing: he goes to his place. 0x1409DC040, its second half
Vec3 Placing::after_save(Vec3 place) {
  const float metres = level(he.place, place);
  const float way = direction(he.place, place);
  const auto from_here = [&](float to, float far) { Vec3 there = he.place; go_on(there, to, far); return there; };
  if (high_ball() && off(he.facing, way) > 135.0f && !v.other_way) {
    const float to_goal = turn_between(he.facing, b.kept.from_goal(v.player, side) + 180.0f);
    if (std::fabs(to_goal) > 45.0f) {
      return from_here(turned_round(he.facing, way, to_goal >= 0.0f ? 120.0f : -120.0f), metres);
    }
  }
  if (std::fabs(he.place.x) > pitch.goal.line && std::fabs(he.place.z - pitch.goal.half_width) < 0.5f) return go_on(place, attack, 5.0f), place;
  const float to_ball = kept_to_ball();
  if (saves_or_picks_up(he.action)) {
    const float aside = direction(he.place, place);
    if (he.touch == 0 && he.played > 2) {
      m.turned = 0;
      return from_here(turned_towards(to_ball, aside, 90.0f), 5.0f);
    }
    if (m.turned != 0 || level_squared(he.place, place) <= 2.25f) return he.place;
    if (angle(to_ball, aside) > 135.0f) m.turned = 1;
    if (v.touch.his && static_cast<float>(b.frame - v.touch.frame) < static_cast<float>(frames) * 0.1f) m.turned = 0;
    if (v.touch.restart == kPenaltyRestart && v.touch.side != 2) m.turned = 1;
    if (he.touch != 0 && he.played < he.touch) m.turned = 0;
    const bool beside_post = std::fabs(he.place.x) > pitch.goal.line && std::fabs(std::fabs(he.place.z) - pitch.goal.half_width) < 1.0f;
    return from_here(beside_post || !in_play() ? attack : aside, 5.0f);
  }
  const auto finished = [&] { m.turned = 0, keep_before_line(place, 0.5f); return place; };
  if (he.action == 71) {   // he stays, or meets the ball
    place = he.place;
    const auto foot = foot_on(ball(), ball(static_cast<int32_t>(rate * 0.7f)), he.place);
    bool kicked = false;
    for (size_t i = 0; i < 3; ++i) if (const int32_t p = b.others_of(v.player)[i].player; is_player(p)) kicked |= kicks_in_play(player(p).action);
    if (!kicked && foot && foot->y > 0.0f && level(he.place, *foot) > 2.0f && off(to_ball, ball_way()) > 150.0f) return *foot;
    return finished();
  }
  if (!(ball_kmh() < 16.0f) && ball_crosses(goal()) && !(own_kmh() <= 8.0f) && metres < 0.3f) {
    float more = (1.0f - ramp_up(off(way, own_way()), 0.0f, 90.0f)) * 0.2f;
    if (more + metres > 0.3f) more = 0.3f - metres;
    go_on(place, way, more);
    keep_before_line(place, 0.7f);
  }
  return finished();
}

Vec3 Placing::place() {
  const Vec3 on_line{sign(ball().x) * pitch.goal.line, 0.0f, 0.0f};
  if (!in_play() && b.restart.side != side_of(v.player)) {   // shortcut: only a penalty of the restarts, or a scene, where he stays (the others with slice E)
    if (b.staged) return he.place;
    if (b.restart.kind == kPenaltyRestart) return m.rule = kPenalty, on_line;
  }
  if (b.restart.side != side_of(v.player) && (v.touch.restart == kPenaltyRestart || b.staged)) {
    Vec3 out = on_line;
    keep_before_line(out, 0.5f);
    return b.staged ? out : after_save(out);
  }
  Vec3 out = v.alone ? alone() : v.side_has ? own_side_has() : opponent_has();
  keep_before_line(out, 0.5f);
  return after_save(out);
}

// The ball is near, or he is alone. 0x1409E1760
int32_t Placing::pace_near(const Vec3& target) const {
  float sprint = 1.8f, run = 1.5f, jog = 0.93f;
  const float kmh = kmh_from(level({}, he.expected), rate), goes = own_way(), metres = level(he.place, target), way = direction(he.place, target), to_goal = b.kept.to_goal(v.player, -side);
  if (level(he.place, b.next_place) > 15.0f) {
    sprint = 4.0f, run = 2.5f, jog = 1.0f;
    if (he.place.z >= 0.0f ? goes > 270.0f || goes < 90.0f : goes > 90.0f && goes < 270.0f) jog = 1.5f, run = 3.0f;
  }
  if (kmh < 13.5f) run = std::max(2.0f, run);
  int32_t now = v.way.pace_now();
  if (now == 0) now = kmh < 5.0f ? 1 : kmh < 11.0f ? 2 : kmh < 16.0f ? 3 : 4;
  float far = !(kmh > 13.5f) ? 1.1f : high_ball() ? 1.6f : 1.2f;
  int32_t who = b.owner;
  if (off(way, to_goal) < 45.0f && (off(to_goal, he.facing) > 170.0f || off(direction(he.place, v.looks_at), to_goal) > 170.0f)) {   // he goes backwards
    sprint = 4.0f;
    if (!is_player(who)) who = first_other().player;
    if (is_player(who) && (kicks_in_play(player(who).action) || rate * 0.5f >= first_other().frames)) sprint = 60.0f;
    far = 3.0f, jog = 2.0f, run = 3.0f;
  }
  const float speed = ball_kmh();
  if (speed >= 16.0f && ball_crosses(goal())) jog = 0.7f;
  const bool beyond = metres > far;
  if (now == 1) run = beyond ? far : run + 0.3f, sprint += 0.3f;
  else if (now == 3) jog -= 0.2f, sprint += 0.2f, run = beyond ? far : run - 0.3f;
  else if (now == 4) jog -= 0.5f, sprint -= 0.5f, run -= 0.5f;
  else {
    jog -= 0.2f, sprint += 0.3f;
    if (beyond) run = far;
    else if (speed < 15.0f) run += 1.3f;
  }
  const float from_ball = b.kept.from_ball[static_cast<size_t>(v.player)];
  const bool may_sprint = is_player(who) ? !(off(way, he.facing) > 155.0f && angle(ball_way(), from_ball) < 23.0f) : !(off(from_ball, ball_way()) < 10.0f);
  const Vec3 rest = v.stops + he.place;
  if (level(target, rest) < 0.25f) return 0;
  return metres > sprint && may_sprint ? 4 : metres > run ? 3 : metres > jog ? 2 : 1;
}

// 0x1409E2370
int32_t Placing::pace_far(const Vec3& target) const {
  float sprint = 15.0f, run = 10.0f, jog = 2.5f;
  const int32_t now = v.way.pace_now();
  const float metres = level(he.place, target), way = direction(he.place, target), to_goal = b.kept.to_goal(v.player, -side), from_ball = from_ball_squared();
  const bool out_of_place = off(to_goal, kept_goal().ball_way) > (now >= 3 ? 10.0f : 15.0f) || level(he.place, m.nearest) > 1.5f;
  const bool hurries = in_play() && (out_of_place || off(to_goal, way) < 45.0f);
  if (hurries) sprint = 6.0f, run = 3.0f, jog = 1.5f;
  if (now == 1) sprint += 0.3f, run += 0.3f, jog += 0.3f;
  else if (now == 3) sprint += 0.3f, run -= 1.0f, jog -= 1.0f;
  else if (now == 4) sprint -= 1.0f, run -= 1.0f, jog -= 1.0f;
  else sprint += 0.3f, run += 0.3f, jog -= 0.7f;
  bool may_sprint = false;
  if (!v.side_has) {
    may_sprint = hurries && metres > 8.0f && from_ball < 2500.0f;
    if (const float back = off(way, kept_to_ball()); back > 135.0f) {
      if (from_ball > 400.0f) sprint = 7.0f;
      if (back > 160.0f) may_sprint = false;
    }
    if (outside_area() && from_ball < 2500.0f) may_sprint = true;
    if (const int32_t who = is_player(b.owner) ? b.owner : first_other().player; is_player(who) && kicks_in_play(player(who).action) && metres < 7.0f) may_sprint = false;
  } else if (from_ball > 625.0f) {
    jog = now == 2 || now == 3 || now == 4 ? 2.0f : 6.5f;
    run = now == 3 || now == 4 ? 7.0f : 15.0f;
    sprint = now == 4 ? 12.0f : 18.0f;
  }
  if (outside_area() && !v.side_has) run = 1.0f;
  return metres > sprint && may_sprint ? 4 : metres > run ? 3 : metres > jog ? 2 : 1;
}

// 0x1409E1500
int32_t Placing::pace(const Vec3& target) {
  if (b.phase == 2) return 1;
  const bool near = !v.side_has && (v.alone || b.staged || (from_ball_squared() < 400.0f && std::sqrt(b.kept.goal_squared(v.player, -side)) < 20.0f));
  if (near) m.mode = kNear;
  if (near) return std::max(pace_near(target), 1);
  int32_t out = pace_far(target);
  const int32_t now = v.way.pace_now(), since = b.frame - m.gait_frame;
  const float after = level(plus(he.place, 4.0f, he.expected), target);
  if (now == 0 && out <= 1 && after < 0.24f) out = 0;
  if (now == 0) {
    if (since < frames / 10 || after < 0.2f) return m.gait = 0, 1;
    if (out != 0 && since < frames / 20) out = m.gait;
    else m.gait_frame = b.frame, m.gait = out;
  } else {
    m.gait_frame = b.frame, m.gait = out;
  }
  return out == 0 ? 1 : out;
}

// 0x1409DB680
int32_t Placing::chosen_action(const Vec3& target, int32_t pace) {
  const float metres = level(he.place, target), way = direction(he.place, target), turned = angle(he.facing, way), far = from_ball_squared(), ball_far = kept_goal().ball_squared;
  if (!v.way.watching() && turned < 45.0f) {
    for (int32_t n = 0; n < frames / 4; ++n) if (std::fabs(ball(n).x) > pitch.goal.line + kBallBehindLine) return kRuns;
  }
  if (pace <= 2 && metres > 4.0f && (far <= 900.0f || !v.side_has)) return kRuns;
  if (metres > 5.0f && ((outside_area() && far < 900.0f) || (ball_far > 900.0f && far > 625.0f && far < 900.0f && (pitch.penalty_area_x + 5.0f > std::fabs(he.place.x) || metres > 10.0f)))) return m.mode = 3, kRuns;
  if (b.kept.goal_squared(v.player, -side) > ball_far && (he.action == kRuns || angle(he.facing, b.kept.to_goal(v.player, -side)) < 20.0f)) return m.mode = 2, kRuns;
  if (in_play() && v.side_has && v.phase_frames < frames) return kWatches;
  if (in_play() && turned < 45.0f) {
    for (int32_t n = 0; n < 20 && !is_player(b.owner); ++n) if (std::fabs(ball(n).x) > pitch.goal.line + kBallBehindLine && std::fabs(ball(n).z) > pitch.goal.half_width + 5.0f) return kRuns;
    if (std::fabs(ball().x) > pitch.goal.line + 0.5f) return kRuns;
  }
  if (pace == 4 && he.action == kWatches && v.way.pace_now() == 4 && off(he.facing, way) > 45.0f) return kWatches;
  const int32_t who = owner_or_next();
  const float beside = level(he.place, m.nearest);
  if (is_player(who) && !v.side_has && beside < 1.1f && kicks_in_play(player(who).action) && far < 225.0f) return kWatches;
  if (!is_player(who) || own_side(who)) {
    if (beside > (v.side_has ? 6.0f : 5.0f) && pace >= 3) return kRuns;
  } else if ((beside > 3.5f || metres > 5.5f) && pace >= 4 && (beside >= 3.5f || off(he.facing, way) <= 150.0f)) {
    return kRuns;
  }
  if (pace != 3) return kWatches;
  const float to_ball = kept_to_ball(), back = off(way, to_ball);
  if (he.action == kRuns) return angle(he.facing, to_ball) <= 135.0f && (far >= 49.0f || back <= 90.0f) && metres > 3.0f && turned < 50.0f ? kRuns : kWatches;
  if (std::abs(b.frame - v.touch.frame) < 10 && metres > (back > 135.0f || far > 225.0f ? 100.0f : 3.0f)) return kRuns;
  return kWatches;
}

// 0x1409E4230: with his eyes on the ball he goes for a quarter of a second at least.
int32_t Placing::action(const Vec3& target, int32_t pace) {
  int32_t out = chosen_action(target, pace);
  if (out == kWatches) {
    if (m.faces_frame == 0) m.faces_frame = b.frame;
  } else if (std::abs(m.faces_frame - b.frame) >= frames / 4) {
    m.faces_frame = 0;
  } else {
    out = kWatches;
  }
  if (v.work_before == 62 && frames / 2 + m.begun > b.frame && level(he.place, m.nearest) < 3.0f) out = kWatches;
  return out;
}

// Small corrections of what he has decided to do.
void Placing::finish(KeeperPlaceOrder& o) const {
  const float metres = level(he.place, o.target);
  const auto from_here = [&](float way, float far) { Vec3 there = he.place; go_on(there, way, far); return there; };
  if (o.action == kWatches) {
    if (he.gait == 4 && own_kmh() > 13.5f && o.pace <= 1) o.target = from_here(direction(he.place, o.target), 0.5f);
    keep_before_line(o.target, 0.5f);
  }
  if (!(metres > 0.3f && metres < 1.3f && o.pace >= 3 && own_kmh() > 8.0f) || gait_stands(he.gait)) return;
  const float way = direction(he.place, o.target), goes = own_way(), aside = off(goes, way);
  if (!(aside < 90.0f)) return;
  Vec3 on = o.target;
  go_on(on, turned_towards(goes, way, aside * 0.5f), std::min(0.3f, 2.0f - metres));
  if (!(pitch.goal.line > std::fabs(on.x))) return;
  o.target = on;
  if (metres > (off(attack, way) <= off(attack, direction(he.place, on)) ? 1.0f : 0.7f)) o.pace = 3;
}

// His way there is not always straight: with his eyes on the ball he goes in an arc before the danger, running he comes back onto the line first. 0x1409E0BF0
void Placing::bend(KeeperPlaceOrder& o) const {
  const float metres = level(he.place, o.target), from_ball = from_ball_squared();
  if (metres < 0.5f || saves_or_picks_up(he.action) || !in_play() || std::fabs(he.place.x) > pitch.goal.line || (v.side_has && from_ball > 400.0f) || metres <= 1.0f) return;
  const Vec3 line = goal();
  Vec3 middle;
  if (o.action == kWatches) {
    float half = metres * 0.5f, heading = direction(o.target, m.danger);
    if (level(o.target, line) > level(he.place, line)) heading += 180.0f;
    if (!is_player(b.owner)) half *= 0.5f;
    middle = o.target, go_on(middle, heading, half);
    const float step = he.step.x * he.step.x + he.step.z * he.step.z;
    if (step > square(per_frame(11.0f, rate))) {
      const float goes = own_way(), aside = off(goes, direction(he.place, middle)), most = step <= square(per_frame(16.0f, rate)) ? 90.0f : 50.0f, there = level(he.place, middle);
      if (aside > most && aside < 150.0f && there < 3.0f) heading = turned_towards(goes, direction(he.place, middle), most), middle = he.place, go_on(middle, heading, there);
    }
    if (half < 0.1f || angle(he.facing, direction(he.place, middle)) > angle(he.facing, direction(he.place, o.target))) return;
  } else {
    const float back = direction(m.danger, line), aside = turn_between(back, direction(m.danger, he.place)), beside = std::fabs(math::table_sine(aside, level(m.danger, he.place)));
    Vec3 foot = he.place;
    go_on(foot, back - sign(aside) * 90.0f, beside);
    const float near = std::min(level(m.danger, line), std::max(1.0f, level(line, foot))), end = level(o.target, line);
    middle = line, go_on(middle, back + 180.0f, is_player(b.owner) ? ((near + near) + end) / 3.0f : (near + end) * 0.5f);
    keep_before_line(middle, 1.0f);
    if (beside < 1.0f) return;
  }
  keep_before_line(middle, 0.5f);
  o.corner[0] = on_ground(he.place), o.corners = 1;
  if (o.target.x != middle.x || o.target.z != middle.z) o.corner[static_cast<size_t>(o.corners++)] = on_ground(middle);
  o.corner[static_cast<size_t>(o.corners++)] = on_ground(o.target);
}

// 0x1409DA6C0
Vec3 Placing::looks_at(const Vec3& target) const {
  const auto ahead = [&](float way) { Vec3 out = he.place; go_on(out, way, 10.0f); return out; };
  const float to_ball = direction(he.place, ball()), from_ball = b.kept.metres(v.player);
  const int32_t own = side_of(v.player);
  if ((b.staged && b.restart.side != own) || (v.touch.restart == kPenaltyRestart && v.touch.side != own)) {
    const Vec3 mark{sign(he.place.x) * pitch.penalty_mark_x, 0.0f, 0.0f};
    return saves_or_picks_up(he.action) && own_kmh() < 5.0f && level(he.place, target) > 1.0f ? ahead(turned_towards(he.facing, direction(he.place, target), 20.0f)) : mark;
  }
  if (saves_or_picks_up(he.action)) {
    if (is_player(b.next)) return b.next_place;
    const Vec3& later = ball(frames / 2);
    return from_ball < 2.0f ? ahead(turned_towards(to_ball, direction(he.place, later), 60.0f)) : later;
  }
  if (ball().y <= 2.0f && is_player(b.owner)) {
    if (m.mode == kNear || kicks_in_play(player(b.owner).action) || angle(attack, kept_goal().ball_way) >= 135.0f) return ball();
    const float up = direction(he.place, {side * pitch.penalty_area_x, 0.0f, 0.0f});
    return ahead(turned_towards(to_ball, up, off(to_ball, up) / 3.0f));
  }
  const float to_next = direction(he.place, b.next_place), most = off(ball_way(), b.kept.from_ball[static_cast<size_t>(v.player)]) < 15.0f || from_ball >= 2.0f ? 45.0f : 90.0f;
  float way;
  if (off(to_ball, to_next) > 120.0f && std::fabs(he.place.x) > pitch.goal.line - 4.0f) {
    way = turned_round(to_ball, to_next, turn_between(to_ball, attack) >= 0.0f ? most : -most);
  } else {
    if (const int32_t who = owner_or_next(); is_player(who) && !own_side(who)) {
      const BoardPlayer& o = player(who);
      if ((o.action == kTraps || runs_with_ball(o.action) || o.action == kSkill) && o.touch != 0 && o.before_touch() && o.rest() <= frames / 6) {
        Vec3 there = o.place;
        go_on(there, o.action == kSkill ? o.way : o.ball_way, per_frame(o.kmh, rate) * rate * 0.5f);
        if (off(he.facing, direction(he.place, there)) < 150.0f) return there;
      }
    }
    way = turned_towards(to_ball, to_next, most);
    way = turned_towards(way, attack, ramp_up(from_ball, 5.0f, 20.0f) * (1.0f - ramp_up(off(to_next, attack), 45.0f, 70.0f)) * 20.0f);
  }
  if (he.clip == 1762) way = turned_towards(way, he.facing, 20.0f);
  return ahead(way);
}

KeeperPlaceOrder Placing::frame() {
  danger();
  m.mode = 1;
  KeeperPlaceOrder o;
  o.target = place();
  if (against_penalty()) {
    o.pace = pace(o.target), o.action = kWatches, o.look_at = looks_at(o.target);
    return o;
  }
  if (level(o.target, behind) > level(ball(), behind)) {
    const float way = direction(behind, o.target), metres = level(ball(), behind);
    o.target = behind, go_on(o.target, way, metres);
  }
  o.pace = pace(o.target);
  o.action = action(o.target, o.pace);
  finish(o);
  bend(o);
  o.look_at = looks_at(o.target);
  return o;
}

}  // namespace

KeeperPlaceOrder keep_place(const KeeperPlaceView& v, KeeperRuns& runs, PlaceMemory& m, MatchRandom& random) { return Placing(v, runs, m, random).frame(); }

int32_t keeper_bearing(const KeeperPlaceView& v, const Vec3& target, bool saving_run) {
  const MatchBoard& b = v.board;
  const BoardPlayer& he = b.players[static_cast<size_t>(v.player)];
  const Vec3& ball = b.ball.point(0).position;
  const bool owned = is_player(b.owner), own = owned && side_of(b.owner) == side_of(v.player);
  const float up = v.attack_side * he.place.x;
  float far = level_squared(he.place, ball);
  const bool taken = is_player(b.restart.taker), theirs = taken && side_of(b.restart.taker) != side_of(v.player);
  const BoardPlayer& taker = b.players[taken ? static_cast<size_t>(b.restart.taker) : 0];
  if (b.penalty_to_come()) return (taken ? side_of(b.restart.taker) : 0) == side_of(v.player) ? 6 : taken && taker.action == kTakesPenalty ? 4 : 5;   // nobody counts for the first team
  bool as_own = false;   // as if his side had had the ball for long
  if (b.restart.kind != 0) {
    const int32_t a = taker.action;
    const bool kicks = a == 31 || a == 32 || a == 33 || a == 35 || a == 36 || a == 50;
    if (!taken || (theirs && b.restart.kind != 3 && !(kicks && static_cast<float>(taker.played) + b.rate > static_cast<float>(taker.touch)))) return 2;
    as_own = !theirs || b.restart.kind == 3;
  } else if (saving_run && angle(math::direction_degrees(he.expected), he.facing) > 150.0f) {
    return 6;   // he goes backwards
  }
  if (!as_own && (b.restart.kind != 0 || !v.side_has || static_cast<float>(v.side_frames) <= b.rate)) {
    if (b.ball.point(static_cast<int32_t>(b.rate) / 8).position.y > 3.0f || up > -b.pitch.penalty_area_x || std::fabs(he.place.z) > b.pitch.penalty_area_half_width || !v.hands || ball.y > 4.0f) return 2;
    if (v.alone && ((owned && far <= 225.0f) || far <= 49.0f)) return 4;
    if (far <= 64.0f) {
      float nearest = 1000000.0f;
      for (size_t p = side_of(v.player) ? 0 : 11, end = p + 11; p < end; ++p) nearest = std::min(nearest, b.kept.squared[p]);
      return nearest > 100.0f ? 6 : 4;
    }
    return v.alone && !owned && far < 400.0f ? 4 : far <= 1225.0f || v.alone ? 5 : 6;
  }
  if (own) {
    far = b.owner == v.player ? 900.0f : far + 25.0f;
  } else if (!owned && b.frame - v.touch.frame > static_cast<int32_t>(b.rate * 0.2f + 0.5f)) {
    if (level_squared(he.place, b.next_place) > 49.0f || b.ball.point(1).position.y > 3.0f) far += 64.0f;
    const float back = v.attack_side > 0.0f ? 270.0f : 90.0f;
    if (off(direction(he.place, target), back) < 45.0f && off(direction(he.place, b.next_place), back) < 45.0f) far += 25.0f;
  }
  const float nearer = -(b.pitch.penalty_area_x - 3.0f) > up ? 25.0f : 0.0f, first = (v.style >= 2 ? 16.0f : 36.0f) + nearer, second = (v.style < 3 ? 81.0f : 49.0f) + nearer;
  const int32_t out = first < far ? (second < far ? 3 : 2) : 1;
  return v.held ? std::max(out, 3) : out;
}

bool left_alone(const KeeperPlaceView& v, const NextPlay& next, const Vec3& next_dribble) {
  const MatchBoard& b = v.board;
  if (b.phase != 1) return false;
  const int32_t who = is_player(b.owner) ? b.owner : b.next;
  const Vec3& place = is_player(b.owner) && (!is_player(next.player) || b.owner == next.player) ? next_dribble : b.next_place;
  const auto team = static_cast<size_t>(side_of(v.player)) * 11;
  const Vec3 goal{-(v.attack_side * b.pitch.goal.line), 0.0f, 0.0f}, &ball = b.ball.point(0).position;
  if (!is_player(who) || side_of(who) == side_of(v.player) || place.x * v.attack_side > 0.0f) return false;
  const float way = direction(place, goal), metres = level(place, goal);
  std::array<std::pair<float, size_t>, 11> near;   // his side, the nearest to the ball first
  for (size_t i = 0; i < 11; ++i) {
    const BoardPlayer& o = b.players[team + i];
    near[i] = {b.kept.squared[team + i], team + i};
    const float there = level_squared(place, o.place);
    if (v.plays[team + i] && v.in_field[team + i] && there > 0.0f && there < metres * metres && angle(direction(place, o.place), way) < 5.0f) return false;
  }
  std::stable_sort(near.begin(), near.end(), [](const auto& a, const auto& c) { return a.first < c.first; });
  if (near[0].second == static_cast<size_t>(v.player)) return true;
  const Vec3& his = b.players[static_cast<size_t>(v.player)].place;
  const float x = std::fabs(place.x), z = std::fabs(place.z);
  for (const auto& [distance, p] : near) {
    const BoardPlayer& o = b.players[p];
    if (p == static_cast<size_t>(v.player) || !v.plays[p] || level_squared(o.place, goal) > level_squared(ball, goal) || !(on_his_feet(o.action) || o.action == kBlocksKick)) continue;
    if (level_squared(o.place, b.next_place) > 400.0f) return true;
    const float beside = std::fabs(b.next_place.z - o.place.z), out = std::fabs(o.place.x);
    if (std::fabs(b.next_place.z - his.z) > beside || beside < 1.2f || level(ball, place) > level(o.place, place) + 3.0f) return false;
    if (b.pitch.penalty_area_half_width > z && x < 25.0f && out > std::fabs(b.next_place.x)) return false;
    if (b.pitch.goal.half_width > z && x > 29.0f && x < 32.0f && out > x + 6.0f && std::fabs(o.place.z) < 6.0f) return false;
    if (b.pitch.goal.half_width > z && b.pitch.penalty_area_x - 4.0f > x && o.place.x * place.x >= 0.0f && out > x && std::fabs(o.place.x - ball.x) > std::fabs(o.place.z) + std::fabs(o.place.z)) return false;
  }
  return true;
}

}  // namespace pes::match
