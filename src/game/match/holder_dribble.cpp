#include "match/holder_dribble.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "match/action_groups.h"
#include "match/kick_buttons.h"

namespace pes::match {
namespace {
using Does = HolderAnswer::Does;
constexpr int32_t kLooksForPass = 72;                           // a kind of action; the name is a guess
constexpr int32_t kTrick = 17, kTurnPast = 12, kNarrowTurn = 11, kStepOver = 9, kOtherStepOver = 8;   // numbers of feints; the names are guesses
constexpr int32_t kTouchOfTrick = 6;                            // kind and detail of a touch
constexpr int32_t kTrickSkill = 37;                           // a bit of MateAbilities::skills
constexpr float kLeast = 0.00000011920929f;

float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
float off(float a, float b) { return std::fabs(math::turn(a, math::wrapped_degrees(b))); }
// Percent of so much, in the original's order.
float share_of(float share, float much) { return ((share * 100.0f) * much) / 100.0f; }

struct Dribbler {
  DribbleMemory& memory;
  const HolderView& v;
  const AttackImage& image;
  const NearMen& near;
  const DribbleTouches& touches;
  const HolderSight& s = v.sight;
  const WalkSight& around = *s.around;
  const Holder& he = v.he;
  const HolderMoment& m = v.moment;
  const PitchMeasures& pitch = s.team().pitch;
  const float rate = s.team().rate;
  const int32_t others = 1 - he.side;
  const PitchPlayer& body = s.body();

  // Who is ahead of him.
  struct Ahead {
    Vec3 from;                                 // the ball, or he himself
    struct Man {
      int32_t player = kNobodyInShape;
      float moves = 0, distance = 0;
      Vec3 place, soon;
      float radius = 0;                        // within which he is in the way
    };
    std::array<Man, kShapeMen> men;
    int32_t count = 0;
    struct {
      int32_t player = kNobodyInShape;
      float distance = 0;
      std::array<Vec3, 2> beside;              // the two ways past him touch there
    } nearest;                                 // on the way
  };
  Ahead ahead{};

  int32_t whole(float seconds) const { return static_cast<int32_t>(rate * seconds + 0.5f); }
  float kmh(int32_t player) const {            // 0x140477130
    const Vec3 step = around.expected(player);
    return ((rate * 60.0f) * 60.0f) / 1000.0f * std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z);
  }
  bool keeps_goal(int32_t player) const { return player != kNobodyInShape && (player == around.keeper || player == around.their_keeper); }
  bool goes_through() const { return image.plan >= AttackPlan::breakthrough && image.plan <= AttackPlan::curve_shot; }

  static HolderAnswer runs(DribbleHow how, float way) { return {.does = Does::dribble, .how = static_cast<int32_t>(how), .way = way}; }
  static HolderAnswer feints(int32_t which, float way, bool goes_on) { return {.does = Does::feint, .how = which, .way = way, .goes_on = goes_on}; }

  // Where his next touch and the one after it will be, if he goes that way and as fast as that. 0x14063D3C0
  std::pair<Vec3, Vec3> touches_to_come(DribbleHow how, float way) const {
    const int32_t after = how == DribbleHow::knocks_on ? 5 : how == DribbleHow::sprints ? 4 : 2;   // kinds of speed of a touch
    Vec3 start = s.team().ball;
    float goes = math::wrapped_degrees(math::direction_degrees(s.touch.velocity)), speed = 0.0f;
    int32_t before = 0;
    if (m.has_ball) {
      start = s.touch.place, before = s.touch.detail;
      speed = std::sqrt(square(s.touch.velocity.z) + square(s.touch.velocity.x)) * 3.6f;
      if (s.touch.kind == kTouchOfTrick && s.touch.detail == kTouchOfTrick) goes = math::wrapped_degrees(body.facing);
    }
    const DribbleTouches::Touch& touch = touches.at(before, after, math::turn(goes, math::wrapped_degrees(way)));
    const float factor = touch.kmh > 0.0f ? speed / touch.kmh : 1.0f;
    Vec3 first, run;
    go(first, goes, std::max(touch.metres, level(start, s.ball->point(0).position)));
    first = {start.x + first.x * factor, start.y + first.y * factor, start.z + first.z * factor};
    go(run, math::wrapped_degrees(goes + touch.turn), touch.run);
    return {first, {run.x + first.x, run.y + first.y, run.z + first.z}};
  }

  // 0x14212DC80
  void look_ahead(const Vec3& from, int32_t frames) {
    ahead.from = from;
    float tight = 3.0f;                        // the farther he has come, the closer he goes past them
    if (v.stage == AttackStage::keeps_ball) tight = 1.0f;
    else if (v.stage <= AttackStage::goes_forward) tight = 3.0f - 2.0f * ramp_down(he.along.x, middle_third() * -0.5f, middle_third() * 0.5f);
    else if (v.stage == AttackStage::near_goal) tight = 2.5f;
    float first = 1.0f;
    for (int32_t n = 0; n < near.count; ++n) {
      const NearMan& other = near.men[static_cast<size_t>(n)];
      const PitchPlayer& p = around.on_pitch(other.player);
      const Walker& w = around.walker(other.player);
      float radius = 10.0f / tight;
      if (w.stumbles || w.is_down || (w.action >= 15 && w.action <= 17)) radius = 1.0f;
      if (keeps_goal(other.player)) radius = 5.0f;
      if (other.distance > radius + 10.0f) return;
      const float metres = level(from, p.position);
      const auto later = static_cast<float>(static_cast<int32_t>(static_cast<float>(frames) * ramp(metres, 0.0f, 10.0f)));
      const Vec3 soon = plus(p.position, later, p.velocity);
      ahead.men[static_cast<size_t>(ahead.count++)] = {other.player, level(p.position, soon), metres, p.position, soon, radius};
      if (!(off(image.way, direction(from, p.position)) < 90.0f)) continue;
      Vec3 end = from;
      go(end, image.way, 10.0f);
      const float round = std::max(metres * 0.4f, 2.0f);
      const auto meets = crossings(from, end, soon, round);
      if (!meets || !(meets->first > -0.3f && first > meets->first)) continue;
      first = meets->first;
      if (meets->first < 0.0f && (meets->second >= 1.0f || meets->second <= 0.0f)) continue;
      ahead.nearest = {other.player, metres, {from, from}};
      if (const auto beside = tangents(from, soon, round)) {
        ahead.nearest.beside = *beside;
      } else {
        const float way = direction(from, end);
        go(ahead.nearest.beside[0], math::wrapped_degrees(way + 90.0f), 1.0f);
        go(ahead.nearest.beside[1], math::wrapped_degrees(way - 90.0f), 1.0f);
      }
    }
  }
  static float ramp_down(float at, float from, float to) { return at <= from ? 1.0f : at >= to ? 0.0f : (at - to) / (from - to); }
  float middle_third() const { return (pitch.goal.line + pitch.goal.line) / 3.0f; }
  // The shares of the way from a to b at which it enters and leaves the circle; may lie outside of it. 0x140A907C0
  static std::optional<std::pair<float, float>> crossings(const Vec3& a, const Vec3& b, const Vec3& centre, float radius) {
    const float squared = square(a.z - b.z) + square(a.x - b.x);
    if (squared == 0.0f) return {};
    const Vec3 from = a - centre;
    const float along = ((b.y - a.y) * from.y + (b.x - a.x) * from.x) + (b.z - a.z) * from.z;
    const float inside = along * along - (((from.y * from.y + from.x * from.x) + from.z * from.z) - radius * radius) * squared;
    if (std::fabs(inside) < kLeast) return std::pair{-(along / squared), -(along / squared)};
    if (inside <= 0.0f) return {};
    const float root = std::sqrt(inside);
    return std::pair{(-along - root) / squared, (root - along) / squared};
  }

  // 0x14212EC20. `courage`: from 0 to 1, how much his attack matters beside the others.
  void find_way(float courage) {
    const float way = image.way;
    if (!memory.rounds) {
      memory.wanted = way;
      if (ahead.nearest.player != kNobodyInShape && m.has_ball && kmh(ahead.nearest.player) > 15.0f && off(body.facing, way) < 60.0f) {
        const PitchPlayer& other = around.on_pitch(ahead.nearest.player);
        Vec3 end = ahead.from;
        go(end, math::wrapped_degrees(way), 5.0f);
        const Vec3 soon = plus(other.position, static_cast<float>(whole(0.5f)), other.velocity);
        if (cross(ahead.from, end, other.position, soon)) {
          const float crosses = math::turn(direction(ahead.from, end), direction(other.position, soon));
          if (std::fabs(crosses) > 30.0f && std::fabs(crosses) < 150.0f) {
            const float aside = math::turn(math::wrapped_degrees(way), direction(ahead.from, ahead.nearest.beside[crosses >= 0.0f]));
            memory.wanted = math::wrapped_degrees((aside + aside) / 3.0f + memory.wanted), memory.rounds = true;
          }
        }
      }
    }
    memory.best = -1.0f;
    const float falls = (courage <= 0.5f ? 0.0f : courage >= 1.0f ? 1.0f : (courage - 0.5f) + (courage - 0.5f)) * 3.0f + 3.0f;
    float least = std::numeric_limits<float>::max();
    for (int32_t n = 0; n < 72; ++n) {
      const float there = static_cast<float>(n) * 360.0f / 72.0f;
      float sum = 0.0f;
      for (int32_t step = 1; step <= 15; ++step) {
        const float metres = static_cast<float>(step) * 0.6666667f;
        Vec3 place = ahead.from;
        go(place, there, metres);
        const float edge = std::min(pitch.goal.line - std::fabs(place.x), pitch.half_width - std::fabs(place.z)) <= 0.5f ? 100.0f : 0.0f;
        float turned = 0.0f;
        if (courage != 0.0f) turned = courage * 0.6f + math::table_sine(math::turn(math::wrapped_degrees(memory.wanted), there) + 90.0f, metres) * (courage * 0.6f) / -10.0f;
        sum += std::max(edge, crowd(place) + turned) * power((10.0f - (metres - 0.6666667f)) / 10.0f, falls);
      }
      if (least > sum) memory.best = there, least = sum;
    }
  }
  // How much the others are in the way there. 0x14212E490
  float crowd(const Vec3& place) const {
    const float way = direction(ahead.from, place);
    float sum = 0.0f;
    for (int32_t n = 0; n < ahead.count; ++n) {
      const Ahead::Man& other = ahead.men[static_cast<size_t>(n)];
      if (level_squared(place, other.place) > square(std::max(5.0f, other.radius + other.radius))) continue;
      Vec3 at = other.place;
      if (other.moves > kLeast)
        if (const auto share = foot_share(other.place, other.soon, place)) at = plus_share(other.place, other.soon, std::clamp(*share, 0.0f, 1.0f));
      if ((square(at.y - ahead.from.y) + square(at.x - ahead.from.x)) + square(at.z - ahead.from.z) < 0.44444448f) {
        const float to_him = direction(ahead.from, at);
        at = ahead.from;
        go(at, to_him, 0.6666667f);
      }
      const float close = other.distance <= 1.0f ? 1.0f : other.distance >= 5.0f ? 0.0f : (other.distance - 5.0f) * -0.25f;
      const float worth = power(std::max(other.radius - level(place, at), 0.0f) / other.radius, close + 1.0f);
      float counts = 1.0f;
      if (m.has_ball) {                        // not those behind him
        const float to_him = direction(ahead.from, other.place);
        const float wide = share_of(ramp_down(off(body.facing, to_him), 80.0f, 135.0f), 60.0f) + 100.0f;
        counts = ramp_down(std::fabs(math::turn(way, to_him)), 90.0f, wide);
      }
      sum += (counts * worth) * (keeps_goal(other.player) ? 2.0f : 1.0f);
    }
    return sum;
  }
  static Vec3 plus_share(const Vec3& a, const Vec3& b, float share) { return {(b.x - a.x) * share + a.x, (b.y - a.y) * share + a.y, (b.z - a.z) * share + a.z}; }

  // 0x14212F1C0. `first`: where he would go without the others.
  DribbleHow how_fast(float first, float way, float courage) const {
    const float speed = kmh(he.player);
    if (off(he.attack, way) < 30.0f && std::fabs(math::turn(math::wrapped_degrees(first), math::wrapped_degrees(way))) < 30.0f && he.up * body.position.x > 0.0f && may_knock_on(way)) return DribbleHow::knocks_on;
    const bool through = goes_through() || s.me().action == kLooksForPass;
    if (v.stage == AttackStage::builds_up && he.along.x < 0.0f) {
      const TeamLines& lines = s.team().own_lines();
      if (((std::fabs(lines.front - lines.back) * 0.5f) * he.up + lines.back) * he.up > he.along.x) return DribbleHow::runs;
    }
    if (off(through ? math::wrapped_degrees(first) : he.attack, way) > (through ? 60.0f : share_of(courage, 20.0f) + 40.0f)) return DribbleHow::runs;
    if (v.zones.near_metres > v.zones.metres && v.zones.aside == Range::near) return DribbleHow::runs;
    const float moves = around.moves_to(he.player);
    if (v.stage < AttackStage::goes_forward && speed > 10.0f && off(moves, way) > 40.0f) return DribbleHow::runs;
    if ((speed > 15.0f && off(moves, way) > 60.0f) || metres_to_edge(pitch, m.ball, way) < 12.0f) return DribbleHow::runs;

    Vec3 from = he.place;
    go(from, math::wrapped_degrees(way), 1.0f);
    const float metres = level(from, touches_to_come(DribbleHow::sprints, way).second);
    if (metres * 1.2f > metres_to_edge(pitch, from, way)) return DribbleHow::runs;
    const float ball = m.has_ball ? math::direction_degrees(s.ball->velocity) : direction(from, s.ball->point(0).position);
    const float aside = math::turn(ball, math::wrapped_degrees(way));
    float reach = std::max(10.0f, metres), width = 60.0f;
    if (!through) {
      const float turns = ramp(std::fabs(aside), 10.0f, 60.0f);
      const float slow = ramp_down(math::table_sine(std::fabs(math::turn(math::wrapped_degrees(way), moves)) + 90.0f, 1.0f) * speed, 15.0f, 30.0f);
      const bool own_half = !attacking_half().holds(m.ball) || 0.0f > m.ball.x * he.up;
      reach = std::max(10.0f, ((turns * 6.0f + metres) + slow * 6.0f) + (own_half ? 1.0f : 0.0f) * 5.0f);
      width = std::clamp(slow * 90.0f + turns * 60.0f, 0.0f, 180.0f) + 50.0f;
    }
    float left = width * 0.5f, right = left;
    (aside >= 0.0f ? left : right) = std::max(left, std::fabs(aside));
    const float begins = math::wrapped_degrees(way - left), span = math::wrapped_degrees(math::wrapped_degrees(way + right) - begins);
    Vec3 end = from;
    go(end, math::wrapped_degrees(begins + math::wrapped_degrees(span / 2.0f)), reach);
    const float back = span <= 0.0f ? 1.0f : span >= 90.0f ? 0.0f : (span - 90.0f) / -90.0f;
    const Fan fan{from, direction(from, end), level(from, end), span, back + back};
    const MenInFan there = men_in_fan(s, others, fan, true, static_cast<float>(whole(0.3f)));
    for (int32_t n = 0; n < there.count; ++n)
      if (in_fan(around.place(there.men[static_cast<size_t>(n)].first), from, fan.way, span + 40.0f, fan.length, 0.0f)) return DribbleHow::runs;
    return DribbleHow::sprints;
  }
  PitchZone attacking_half() const { return {he.up * pitch.goal.line * 0.5f, 0.0f, pitch.goal.line, pitch.half_width + pitch.half_width}; }
  // He can play the ball far ahead and run after it: nobody gets there before him. 0x14212E970
  bool may_knock_on(float way) const {
    if (kmh(he.player) > 15.0f && s.me().pace >= 3 && off(around.moves_to(he.player), way) > 30.0f) return false;
    if (!m.has_ball && m.soon > whole(0.5f)) return false;
    const auto [first, second] = touches_to_come(DribbleHow::knocks_on, way);
    const float reach = std::max(15.0f, level(first, second)) * 1.2f;
    if (reach > metres_to_edge(pitch, first, way)) return false;
    for (int32_t player = others * kShapeMen; player < (others + 1) * kShapeMen; ++player) {
      const PitchPlayer& p = around.on_pitch(player);
      if (p.takes_part && reach > level(second, plus(p.position, static_cast<float>(m.soon), p.velocity))) return false;
    }
    return true;
  }

  // 0x142130EE0
  HolderAnswer gets_past() {
    const float way = image.way;
    const auto straight = [&](float courage) { return runs(how_fast(way, way, courage), way); };
    if (s.touch.kind == kTouchOfTrick && s.touch.detail == kTouchOfTrick && s.touch.feint == kTrick && !s.touch.again) return runs(how_fast(way, way, 0.9f), memory.after_trick);
    if (ahead.nearest.player == kNobodyInShape) return straight(0.9f);
    const int32_t player = ahead.nearest.player;
    const PitchPlayer& other = around.on_pitch(player);
    const Vec3 soon = plus(other.position, static_cast<float>(m.soon), other.velocity), ball_soon = s.ball->point(m.soon).position;
    if ((square(soon.y - ball_soon.y) + square(soon.x - ball_soon.x)) + square(soon.z - ball_soon.z) > 16.0f) return straight(1.0f);
    const auto& to_ball = around.kept->squared;
    const float mine = to_ball[static_cast<size_t>(he.player)];
    if (mine > 6.25f || mine > to_ball[static_cast<size_t>(player)]) return straight(0.9f);

    const Vec3 ball = s.ball->point(0).position, later = plus(other.position, static_cast<float>(whole(0.5f)), other.velocity);
    Vec3 end = ball;
    go(end, way, 5.0f);
    bool left = math::turn(math::wrapped_degrees(way), direction(ball, other.position)) >= 0.0f, crosses = false;
    std::array<float, 2> sides{};
    if (cross(ball, end, other.position, later)) {
      const float share = *meeting(ball, end, other.position, later);
      const float squared = level_squared({(end.x - ball.x) * share + ball.x, 0.0f, (end.z - ball.z) * share + ball.z}, ball);
      crosses = squared > 4.0f && squared < 25.0f;
    }
    if (crosses) {                             // behind his back
      left = !left, sides = {80.0f, -80.0f};
    } else {
      const auto past = [&](size_t side) { return std::clamp(off(math::wrapped_degrees(way), direction(ball, ahead.nearest.beside[side])), 60.0f, 90.0f); };
      sides = {past(0), -past(1)};
    }
    const float side = sides[left];
    if (memory.tricked == 0 && s.his().skill(kTrickSkill)) {
      memory.after_trick = way;
      HolderAnswer trick = feints(kTrick, side * 0.5f + way, false);
      trick.side = left ? -1 : 1;
      return trick;
    }
    if (s.touch.detail != 3 && s.touch.detail != 7 && s.wishes[0] >= 2 && crosses && off(body.facing, memory.best) < 60.0f) return runs(DribbleHow::turns, way + side);
    const float there = (side + side) / 3.0f + way;
    return runs(how_fast(way, there, 0.9f), there);
  }

  // A long pass for him that nobody else gets: he runs beside it. 0x142131810
  bool lets_it_run() const {
    if (s.team().front_tier < 5 || s.touch.kind != 1 || s.touch.side != he.side || m.has_ball) return false;
    const float forwards = he.up * body.position.x, speed = s.ball_kmh();
    if (!(forwards >= 0.0f && forwards <= pitch.goal.line - 20.0f) || !(speed >= 40.0f && speed <= 60.0f)) return false;
    const float way = math::direction_degrees(s.ball->step(0, rate));
    if (off(he.attack, way) > 20.0f || metres_to_edge(pitch, m.ball, way) < 15.0f || level_squared(body.position, m.ball) > 12.25f) return false;
    const auto frames = static_cast<float>(whole(0.2f));
    const MenInFan beside = men_in_fan(s, others, {body.position, math::wrapped_degrees(way), 5.0f, 180.0f, 0.0f}, true, frames);
    if (beside.nearest == kNobodyInShape) return false;
    float squared = std::numeric_limits<float>::max();
    for (int32_t n = 0; n < beside.count; ++n) squared = std::min(squared, beside.men[static_cast<size_t>(n)].second);
    const float fast = ramp(std::sqrt(static_cast<float>(static_cast<uint32_t>(squared))), 0.0f, 5.0f) * 20.0f;
    if (!(kmh(beside.nearest) > fast)) return false;
    if (off(around.moves_to(beside.nearest), direction(around.place(beside.nearest), body.position)) > ramp_down(fast, 0.0f, 60.0f) * 90.0f) return false;

    // The others by how near they are to the goal line that he attacks. The original asks for the role of the man with the number of the place in this row, where his own would be meant; the first is left out so.
    const auto& along = around.kept->goal(he.up).along;
    std::array<int32_t, kShapeMen> row{};
    for (int32_t n = 0; n < kShapeMen; ++n) row[static_cast<size_t>(n)] = others * kShapeMen + n;
    std::ranges::stable_sort(row, {}, [&](int32_t player) { return along[static_cast<size_t>(player)]; });
    for (size_t n = 0; n < row.size(); ++n) {
      if (along[static_cast<size_t>(row[n])] >= KeptDistances::kNowhere) return false;
      const PitchPlayer& p = around.on_pitch(row[n]);
      if (!p.takes_part || s.team().other_roles[n] == Role::none) continue;
      if (std::fabs(body.position.z - p.position.z) > 8.0f || forwards > he.up * p.position.x) continue;
      if (!(std::fabs(p.position.x - body.position.x) < 5.0f)) return false;
      const MenInFan there = men_in_fan(s, others, {body.position, math::wrapped_degrees(way), 20.0f, 120.0f, 3.0f}, true, frames);
      for (int32_t k = 0; k < there.count; ++k)
        if (there.men[static_cast<size_t>(k)].first != beside.nearest) return false;
      return true;
    }
    return false;
  }

  // He does not turn round towards somebody who is close, but away from him; and far out at the side towards the middle. A part of 0x14212FE70
  void turn_away() {
    const float turns = math::turn(s.trunk, math::wrapped_degrees(memory.best)), much = std::fabs(turns);
    if (much <= 60.0f || v.space.near_count[static_cast<size_t>(others)] == 0) return;
    const PassWay::Near& other = v.space.near[static_cast<size_t>(others)][0];
    float back = 1.0f;
    if (v.stage == AttackStage::before_goal) back = 0.0f;
    else if (v.stage != AttackStage::keeps_ball) back = ramp_down(static_cast<float>(he.player) * body.position.x, 0.0f, pitch.penalty_area_x);   // his number, where up or down the pitch would be meant
    float side = 0.0f;
    if (square(share_of(back, 3.0f) + 3.0f) > other.distance) {
      const float to_him = math::turn(body.facing, direction(body.position, around.place(other.player)));
      if ((much <= 135.0f && sign(turns) != sign(to_him)) || much + 30.0f <= std::fabs(to_him)) return;
      side = to_him < 0.0f ? 1.0f : -1.0f;
    } else {
      if (much <= 100.0f) return;
      const Vec3 rest = s.me().way_end - body.position;
      if (square(rest.z) + square(rest.x) > 1.0f && off(body.facing, math::direction_degrees(rest)) > 30.0f) return;
      if (std::fabs(body.position.z) <= pitch.goal_area_half_width) return;
      const float to_mark = math::turn(body.facing, direction(body.position, {pitch.penalty_mark_x, 0.0f, 0.0f}));
      if (std::fabs(to_mark) <= 45.0f || (sign(turns) == sign(to_mark) && much <= 135.0f)) return;
      side = to_mark < 0.0f ? -1.0f : 1.0f;
    }
    const float way = math::wrapped_degrees(body.facing + side * 100.0f);
    if (metres_to_edge(pitch, ahead.from, way) > 5.0f) memory.best = way;
  }

  bool keeps_answer() const {
    if (memory.answer.does == Does::nothing || static_cast<uint32_t>(s.frame - memory.frame) >= static_cast<uint32_t>(whole(0.2f)) || s.me().action == kSkillMove || s.touch_at == 0) return false;
    if (s.touch_at > s.played) return (memory.played == 0 || s.played > memory.played) && s.touch_at - s.played <= whole(0.1f);
    return s.touch_at + whole(0.1f) >= s.played;
  }

  void decide() {
    if (s.way_kept) memory.rounds = false;
    const bool feints_now = s.me().action == kSkillMove || s.next_action == kSkillMove;
    if (feints_now) memory.feinted = 4;
    else if (memory.feinted != 0 && s.way_kept) --memory.feinted;
    if (memory.tricked != 0) memory.tricked -= s.way_kept;
    else if (s.touch.kind == kTouchOfTrick && s.touch.detail == kTouchOfTrick && s.touch.feint == kTrick) memory.tricked = 5;

    look_ahead(m.has_ball ? s.ball->point(0).position : body.position, s.touch_at != 0 && s.touch_at >= s.played ? s.touch_at - s.played : whole(0.3f));
    if (keeps_answer()) return;
    memory.played = s.played, memory.frame = s.frame;
    if (lets_it_run()) {
      memory.answer = runs(DribbleHow::sprints, math::direction_degrees(s.ball->step(0, rate)));
      memory.answer.goes_on = true;
      return;
    }
    float courage = 1.0f;
    if (m.comes_high) courage = 0.1f;
    else if (!goes_through()) courage = v.stage == AttackStage::keeps_ball ? 0.1f : v.stage == AttackStage::builds_up ? (m.has_ball ? 0.5f : 0.3f) : 1.0f;
    find_way(courage);
    if (!v.zones.straight_on() || !v.zones.can_shoot()) turn_away();
    if (memory.best < 0.0f) return;

    const Surroundings& room = v.room();
    if (memory.feinted == 0 && ahead.nearest.player != kNobodyInShape && !m.way_to_goal && m.controls && v.stage == AttackStage::near_goal && off(m.looks, image.way) < 45.0f && room.within[1] == 0) {
      const bool steps_over = room.within[2] == 0 && (s.his().skill(0) || s.his().computer(0));
      // For a man farther than 8 metres away the original writes down the feint 10 as well, but where its answer is written over after that.
      memory.answer = steps_over ? feints(m.luck < 0.7f ? kStepOver : kOtherStepOver, math::wrapped_degrees(memory.best), false) : feints(kNarrowTurn, math::wrapped_degrees(memory.best), true);
      memory.feinted = 4;
      return;
    }
    if (m.controls || memory.attacks) {
      if (feints_now || !image.free || keeps_goal(ahead.nearest.player)) {
        memory.attacks = false;
      } else if (memory.attacks || wants_past()) {
        memory.answer = gets_past(), memory.answer.by_image = true, memory.attacks = true;
        return;
      }
    }

    DribbleHow how = DribbleHow::runs;
    if (image.plan == AttackPlan::cross && m.ball.x * he.up > pitch.penalty_area_x - 3.0f) {
      const bool fast = kmh(he.player) > 20.0f;
      if (!image.cross_clear && fast) {
        memory.answer = feints(kTurnPast, direction(ahead.from, image.aim), true);
        return;
      }
    } else if (image.plan != AttackPlan::long_ball) {
      how = how_fast(image.way, memory.best, courage);   // a turn at speed that some would take here (the wish 2, the skill 32) asks for an angle that is above 60 degrees and not: nobody does
    }
    memory.answer = runs(how, math::wrapped_degrees(memory.best));
  }
  bool wants_past() const {
    if (!(off(image.way, body.facing) < 60.0f) || v.zones.away > Range::middle || v.stage < AttackStage::near_goal || s.me().action == kLooksForPass || image.plan == AttackPlan::cross) return false;
    const float metres = level(ahead.from, image.aim);
    const Fan fan{ahead.from, direction(ahead.from, image.aim), metres <= 15.0f ? std::max(5.0f, metres) : 15.0f, 60.0f, 1.0f};
    if (men_in_fan(s, others, fan, false, 0.0f).count > 2) return false;
    return goes_through() || (image.route == Route::to_goal && (s.his().skill(kTrickSkill) || s.wishes[0] >= 1 || s.his().computer(1)));
  }
};
}  // namespace

const DribbleTouches::Touch& DribbleTouches::at(int32_t before, int32_t after, float turn) const {
  constexpr std::array<size_t, 6> kBefore{4, 4, 0, 2, 1, 3};    // the rows of the table
  constexpr std::array<size_t, 6> kAfterwards{0, 0, 0, 2, 1, 3};
  const bool known = before >= 0 && before < 6 && after >= 2 && after < 6;
  const size_t row = known ? kBefore[static_cast<size_t>(before)] * kAfter + kAfterwards[static_cast<size_t>(after)] : 0;
  const auto hundredths = static_cast<int32_t>(math::wrapped_degrees(turn) * 100.0f);
  return touches[row][static_cast<size_t>((hundredths / 500 + (hundredths % 500 > 250)) % kWays)];
}

DribbleTouches decode_dribble_touches(std::span<const uint8_t> section) {
  constexpr size_t kNumbers = 13;
  uint32_t begin = 0;
  DribbleTouches table;
  if (section.size() < 8) throw std::runtime_error("ballplayer.o is too short");
  std::memcpy(&begin, section.data() + 4, sizeof begin);
  if (begin > section.size() || section.size() - begin < table.touches.size() * DribbleTouches::kWays * kNumbers * sizeof(float)) throw std::runtime_error("the touches of ballplayer.o have another size");
  const uint8_t* at = section.data() + begin;
  for (auto& row : table.touches)
    for (DribbleTouches::Touch& touch : row) {
      std::array<float, kNumbers> v;
      std::memcpy(v.data(), at, sizeof v), at += sizeof v;
      touch = {v[5], v[6], v[8], v[11]};
    }
  return table;
}

HolderAnswer dribble(DribbleMemory& memory, const HolderView& view, const AttackImage& image, const NearMen& near, const DribbleTouches& touches) {
  Dribbler{memory, view, image, near, touches}.decide();
  return memory.answer;
}

}  // namespace pes::match
