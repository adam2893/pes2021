#include "match/holder_passes.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "match/action_groups.h"

namespace pes::match {
namespace {
using Does = HolderAnswer::Does;
constexpr int32_t kTraps = 7;                                       // a kind of action
constexpr int32_t kFirstRun = 29, kBehindRun = 30, kLastRun = 31, kPassAndGo = 37;   // kinds of work: the runs into space, and the one after a pass
constexpr int32_t kShortPasses = 6;                                 // ShapeSight::told (a guess)
constexpr int32_t kOneTouchPass = 12, kLongShots = 39;              // bits of Abilities::skills (probable)
constexpr int32_t kOffersHimself = 8;                               // a playing style: such a man gets the ball forwards before anybody else (a guess)
constexpr int32_t kSentLong = 7;                                    // HolderSight::sent

float off(float a, float b) { return std::fabs(math::turn(a, b)); }
float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }

struct Passer {
  const HolderView& v;
  const AttackImage& image;
  PassMemory& memory;
  const HolderSight& s = v.sight;
  const WalkSight& around = *s.around;
  const ShapeSight& team = s.team();
  const Holder& he = v.he;
  const HolderMoment& m = v.moment;
  const PitchMeasures& pitch = team.pitch;
  const float rate = team.rate;
  const int32_t whole_rate = static_cast<int32_t>(rate);
  const int32_t others = 1 - he.side;

  static HolderAnswer to(int32_t player, PassHow how) { return {.does = Does::pass, .how = static_cast<int32_t>(how), .whom = player}; }

  // The 22.
  const PitchPlayer& body(int32_t player) const { return around.on_pitch(player); }
  Vec3 soon(int32_t player, int32_t frames) const { return plus(body(player).position, static_cast<float>(frames), body(player).velocity); }
  Vec3 expected(int32_t player, int32_t frames) const { return plus(body(player).position, static_cast<float>(frames), around.expected(player)); }
  float along(const Vec3& p) const { return he.up * p.x; }
  bool is_free(int32_t man) const { return v.mates.is[static_cast<size_t>(man)] == MateIs::free; }
  bool keeps_goal(int32_t player) const { return around.shape().roles[static_cast<size_t>(player % kShapeMen)] == Role::none; }   // of his own team
  const PassWay& to_him(int32_t man) const { return v.mates.to_him[static_cast<size_t>(man)]; }
  const PassWay& into_space(int32_t man) const { return v.mates.into_space[static_cast<size_t>(man)]; }
  const Surroundings& room(int32_t man) const { return v.space.men[static_cast<size_t>(man)]; }
  float bearing(int32_t from, int32_t other) const { return around.pitch->bearing[static_cast<size_t>(from)][static_cast<size_t>(other)]; }
  const Neighbour& nearest(int32_t player, int32_t side) const { return around.pitch->near[static_cast<size_t>(player)][static_cast<size_t>(side)][0]; }
  float from_own_goal(int32_t player) const { return around.kept->goal_squared(player, -he.up); }   // squared
  float from_goal(int32_t player) const { return around.kept->goal_squared(player, he.up); }
  float to_goal(int32_t player) const { return around.kept->to_goal(player, he.up); }
  float past_line_by(int32_t player) const { return along(body(player).position) - he.up * v.line.along(body(player).position.z); }
  bool is_past_line(int32_t player) const { return past_line_by(player) >= 0.0f; }   // 0x1421225E0
  // He is good enough at low passes; one skill helps.
  int32_t low_pass() const { return s.his().low_pass + (s.his().skill(kOneTouchPass) ? 20 : 0); }
  // The one of a side who is nearest to a place now. 0x140A4EE40
  int32_t nearest_to(const Vec3& place, int32_t side) const {
    int32_t best = side * kShapeMen;
    float least = 1e9f;
    for (int32_t player = side * kShapeMen; player < (side + 1) * kShapeMen; ++player) {
      const float metres = body(player).takes_part ? level(body(player).position, place) : 10000.0f;
      if (least > metres) least = metres, best = player;
    }
    return best;
  }
  // How many of the others will be so near to there. Also those who are not on the pitch any more, a fault of the original. 0x140A4E250, 0x140A4F720
  int32_t others_within(const Vec3& place, float metres, int32_t frames) const {
    int32_t count = 0;
    for (int32_t player = others * kShapeMen; player < (others + 1) * kShapeMen; ++player) count += level_squared(place, expected(player, frames)) < metres * metres;
    return count;
  }
  // And how many around himself on one side. Who of the others keeps the goal is asked of the own team's roles, which makes no difference as long as both have him first. 0x140A4E720
  int32_t others_before_him(float way, float width, float metres, int32_t frames, bool keeper) const {
    const Vec3 here = soon(he.player, frames);
    int32_t count = 0;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      if (!keeper && around.shape().plan_roles[static_cast<size_t>(n)] == Role::none) continue;
      const Vec3 there = soon(others * kShapeMen + n, frames);
      const float squared = level_squared(here, there);
      count += 0.0f < squared && squared < metres * metres && off(way, direction(here, there)) <= width / 2.0f;
    }
    return count;
  }
  MenInFan men(int32_t side, const Fan& fan, int32_t frames) const { return men_in_fan(s, side, fan, false, static_cast<float>(frames)); }
  bool nobody(const Fan& fan, int32_t frames) const { return men(others, fan, frames).count == 0; }

  // Questions that several units ask.
  // The pass does not go too far from where he wants to attack. 0x142124CC0
  bool may_reach(int32_t man, bool ahead) const {
    const Vec3& there = (ahead ? into_space(man) : to_him(man)).to;
    const float least = team.told(kShortPasses) ? 3.0f : 6.0f, squared = level_squared(m.ball, there);
    if (least * least > squared || squared > 2025.0f) return false;
    const float way = direction(m.ball, there);
    if (math::turn(he.attack, way) > 115.0f) return false;   // to the other side this is not asked: a fault of the original
    const float wants = math::turn(he.attack, ahead ? he.attack : image.way);
    const float turned = wants <= 90.0f ? std::max(0.0f, wants) : 90.0f;   // and there he sees no way but that of the attack
    return off(math::wrapped_degrees(he.attack + turned * sign(wants)), way) <= 30.0f;
  }
  // A mate can play the ball back to him. 0x142124950
  bool suits_one_two(int32_t player) const {
    if (player == he.player || player >= kPlayersOnPitch) return false;
    const int32_t man = player % kShapeMen;
    const PassWay& w = to_him(man);
    if (!is_free(man) || around.shape().plan_roles[static_cast<size_t>(man)] == Role::none || around.walker(player).work == kPassAndGo) return false;
    if (w.trouble > (w.metres >= 15.0f || w.from_sight >= 110.0f ? 1.0f : 2.0f)) return false;
    const bool at_once = !m.has_ball && v.stage >= AttackStage::near_goal && team.instructions[1] == 1 && around.pitch->distance_squared(he.player, player) < 36.0f;
    if (!at_once && off(m.looks, bearing(he.player, player)) > (s.kmh(he.player) > 15.0f ? 80.0f : 120.0f)) return false;
    const float before = w.from_sight <= 60.0f ? 1.0f : w.from_sight < 130.0f ? (w.from_sight - 130.0f) / -70.0f : 0.0f;
    const float reach = (w.from_attack < 120.0f ? 10.0f : 5.0f) + before * 10.0f;
    if (!(w.metres >= std::min(3.0f, reach) && std::max(reach, 3.0f) >= w.metres)) return false;
    return off(body(player).facing, bearing(player, he.player)) < 120.0f && off(he.attack, bearing(he.player, player)) > 20.0f && w.lane >= Lane::open;
  }
  // He may run on after the pass, to get the ball back. 0x142128C10
  bool may_give_and_go() const {
    const float mine = along(he.place);
    if (he.up * team.own_lines().middle > mine || mine > pitch.penalty_area_x + 2.0f || team.front_tier < 2) return false;
    if (v.stage != AttackStage::near_goal && v.stage != AttackStage::before_goal && static_cast<int32_t>(around.shape().roles[static_cast<size_t>(he.man)]) < 4) return false;
    if (from_own_goal(he.player) < 1600.0f || v.zones.can_shoot()) return false;
    if (!m.has_ball && s.touch.kind == 1 && s.touch.side == he.side && on_pitch(s.touch.by) && around.walker(s.touch.by).work == kPassAndGo) return false;
    int32_t going = 0;
    for (int32_t n = 0; n < kShapeMen; ++n) going += n != he.man && team.men[static_cast<size_t>(n)].task == kPassAndGo;
    int32_t most = team.front_tier == 6 || team.front_tier == 5 ? 2 : team.front_tier == 4 ? 1 : 0;
    if (team.attack_level >= 3 || v.stage == AttackStage::goes_forward || v.stage == AttackStage::near_goal) ++most;
    if (going >= std::min(most, 2)) return false;
    if (image.route == Route::none || image.route == Route::to_goal_line || image.route > Route::to_right_corner) return false;
    if (s.kmh(he.player) >= 15.0f && s.me().pace > 3 && off(image.way, around.moves_to(he.player)) > 100.0f) return false;
    if (nobody({he.place, image.way, 15.0f, 60.0f, 2.0f}, 0)) return false;
    const float past = past_line_by(he.player);
    return past < 0.0f && past >= -10.0f;
  }
  HolderAnswer short_pass(int32_t player) const {
    HolderAnswer answer = to(player, PassHow::short_pass);
    answer.gives_and_goes = may_give_and_go() && suits_one_two(player);
    return answer;
  }
  // A mate can run behind the defence, or a part of the way. 0x1421226C0
  bool may_run_on(int32_t player) const {
    const int32_t man = player % kShapeMen;
    const Vec3& there = body(player).position;
    const PassWay& w = into_space(man);
    if (!is_free(man) || along(there) > around.their_line() * he.up) return false;
    if (along(w.to) > pitch.penalty_mark_x || (!v.pressed && w.trouble > 1.0f)) return false;
    if (v.worth[static_cast<size_t>(he.man)].all > v.worth[static_cast<size_t>(man)].all) return false;
    if (image.route == Route::to_goal && (v.zones.away <= Range::middle || along(m.ball) > pitch.penalty_area_x - 5.0f)) {
      const ShotZones his = shot_zones_of(s, player, around.frames(0.3f));
      if (his.aside > v.zones.aside || v.chance || (his.aside == v.zones.aside && his.metres - v.zones.metres > 0.0f)) return false;
    }
    const float metres = level(m.ball, w.to), ahead = std::fabs(m.ball.x - there.x), aside = std::fabs(m.ball.z - there.z);
    if (metres < 6.0f) return false;
    // 8 is a distance, and compared with a square: a fault of the original.
    if (around.pitch->distance_squared(he.player, player) < 8.0f && off(around.moves_to(he.player), around.moves_to(player)) < 45.0f) return false;
    if (ahead > 20.0f || aside + ahead > 40.0f || w.trouble > 1.0f) return false;
    if ((metres >= 20.0f || w.lane < Lane::wide) && off(m.looks, direction(he.place, w.to)) >= (m.has_ball && metres < 20.0f ? 120.0f : 90.0f)) return false;
    Vec3 from = m.ball;
    go(from, w.way, 1.0f);
    if (!nobody({from, w.way, 5.0f, 30.0f, 2.0f}, 0)) return false;

    // Whoever of the others stands before him there, runs with him, or is nearer to the goal.
    const float turned = math::turn(he.attack, direction(there, w.to)) * 2.0f;
    const float way = math::wrapped_degrees((turned <= 20.0f ? std::max(-20.0f, turned) : 20.0f) + he.attack);
    const float length = std::max(3.0f, std::min(std::fabs(he.place.z - there.z), ramp(std::fabs(he.place.x - there.x), 3.0f, 15.0f) * 4.0f + 6.0f) + 2.0f);
    const MenInFan before = men(others, {soon(player, around.frames(0.3f)), way, length, 140.0f, 0.0f}, around.frames(0.3f));
    for (int32_t n = 0; n < before.count; ++n) {
      const int32_t other = before.men[static_cast<size_t>(n)].first;
      const PitchPlayer& p = body(other);
      if (level_squared(m.ball, soon(other, whole_rate / 6)) > 100.0f && std::fabs(he.place.x - there.x) * 0.5f > std::fabs(there.x - p.position.x)) return false;
      const float his_side = std::fabs(m.ball.z - there.z), other_side = std::fabs(m.ball.z - p.position.z);
      if (other_side <= his_side + 1.0f && off(body(player).facing, p.facing) < 90.0f && off(around.moves_to(player), around.moves_to(other)) < 30.0f) return false;
      if (nearest(other, he.side).player == player && along(soon(other, whole_rate / 3)) > (other_side > his_side ? 1.0f : 0.0f) + along(soon(player, whole_rate / 3))) return false;
    }
    return true;
  }
  bool is_near_goal_or_past_line(int32_t player) const { return !(level_squared(into_space(player % kShapeMen).to, m.goal) > 225.0f) || is_past_line(player); }

  // Before the goal. 0x1421265C0
  HolderAnswer before_goal() const {
    if (v.zones.straight_on() || nobody({he.place, to_goal(he.player), 20.0f, 80.0f, 1.0f}, 0)) return {};
    int32_t best = kNobodyInShape;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      const PassWay& w = to_him(n);
      if (player == he.player || !is_free(n) || into_space(n).trouble > 1.0f) continue;
      if (w.metres >= 10.0f) {
        float widest = 90.0f;
        if (!m.has_ball) widest = low_pass() > 70 ? 116.99999f : 90.0f;
        else if (const auto side = static_cast<size_t>(others); v.space.near_count[side] != 0 && v.space.near[side][0].distance > 25.0f) widest = 140.0f;
        if (w.from_sight >= widest) continue;
      }
      if (w.metres <= 5.0f || w.metres >= 30.0f || w.lane <= Lane::narrow || (w.lane == Lane::half_open && w.metres >= 15.0f)) continue;
      const ShotZones his = shot_zones_of(s, player, around.frames(0.5f));
      if (!his.straight_on() || his.metres >= 15.0f || room(n).room == Room::none) continue;
      if (best == kNobodyInShape || w.openness > to_him(best % kShapeMen).openness) best = player;
    }
    return best == kNobodyInShape ? HolderAnswer{} : to(best, PassHow::short_pass);
  }

  // Behind the defence. 0x142125140
  int32_t best_behind() const {
    const float mine = std::sqrt(from_goal(he.player));
    int32_t best = kNobodyInShape;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      if (player == he.player || !may_run_on(player) || !is_near_goal_or_past_line(player)) continue;
      const Vec3& there = body(player).position;
      const Vec3& target = into_space(n).to;
      const int32_t quarter = whole_rate >> 2;
      const Vec3 there_soon = soon(player, quarter);
      const float metres = level(he.place, there), to_target = level(he.place, target), his = std::sqrt(from_goal(player)), kmh = s.kmh(player);
      const bool nobody_close = others_within(there_soon, 3.0f, quarter) == 0;
      const bool free_ahead = nobody({there_soon, he.attack, 20.0f, 90.0f, 3.0f}, quarter), free_to_goal = nobody({there_soon, to_goal(player), his, 90.0f, 3.0f}, quarter);
      const int32_t work = around.walker(player).work;
      bool good = work == kPassAndGo || work == kBehindRun;
      if (nobody_close || to_target < 15.0f || metres < 15.0f) {
        const float turned = off(he.attack, around.moves_to(player));
        if (to_target < 15.0f && kmh > 10.0f && turned < 70.0f) good = true;
        if ((kmh > 14.0f && turned < 70.0f) || free_to_goal) good = true;
        if (!v.chance && std::fabs(m.ball.z) <= std::fabs(target.z) && (kmh <= 0.0f || turned <= 100.0f) && pitch.penalty_area_x > along(target) && std::fabs(target.z) > pitch.goal_area_half_width && free_ahead) good = true;
      }
      const bool comes_before_goal = mine > his && !v.zones.straight_on() && shot_zones_of(s, player, whole_rate / 3).straight_on() && his < 20.0f;
      if (!comes_before_goal && !good) continue;
      if (best == kNobodyInShape) {
        best = player;
        continue;
      }
      const float aside = std::fabs(there.z), best_aside = std::fabs(body(best).position.z);
      if (v.zones.straight_on() && v.zones.near_enough() ? from_goal(best) > from_goal(player) : team.instructions[2] != 0 ? best_aside > aside : aside > best_aside) best = player;
    }
    return best;
  }
  HolderAnswer behind() const {
    if (v.zones.near_enough() && nobody({he.place, he.attack, 20.0f, 80.0f, 1.0f}, 0) && level_squared(soon(nearest_to(m.ball, others), whole_rate / 6), m.ball) > 36.0f) return {};
    if (m.way_to_goal || !(m.has_ball || s.ball->point(0).position.y <= 1.0f)) return {};
    if (image.plan == AttackPlan::pass_through) {
      const int32_t player = image.through_to;
      if (!on_pitch(player) || (image.through_clear && !image.through_behind) || !may_run_on(player) || !is_near_goal_or_past_line(player)) return {};
      return to(player, PassHow::through);
    }
    const int32_t player = best_behind();
    if (player == kNobodyInShape) return {};
    const int32_t man = player % kShapeMen;
    return to(player, shot_zones_of(s, player).can_shoot() && room(man).room >= Room::some && to_him(man).lane >= Lane::half_open ? PassHow::short_pass : PassHow::through);
  }

  // Forwards. 0x142125C80
  Lane least_lane_forwards(int32_t player, const PassWay& w) const {
    Lane least = Lane::open;
    if (v.stage == AttackStage::keeps_ball) least = w.from_attack > 60.0f ? Lane::wide : Lane::half_open;
    else if (v.stage >= AttackStage::near_goal) least = Lane::half_open;
    else if (w.from_attack > 120.0f) least = Lane::wide;
    else if (w.from_attack <= 60.0f && along(body(player).position) > 0.0f && w.from_attack < 30.0f) least = Lane::half_open;
    return level_squared(w.to, m.own_goal) < 900.0f ? Lane::wide : least;
  }
  // Nobody of the others comes between the ball and the last metres of its way.
  bool end_is_free(const PassWay& w, float length, int32_t frames) const {
    Vec3 end = m.ball;
    go(end, w.way, w.metres);
    return nobody({end, direction(end, m.ball), length, 220.0f, 0.0f}, frames);
  }
  bool suits_forwards(int32_t player) const {
    const int32_t man = player % kShapeMen;
    const PassWay& w = to_him(man);
    if (!is_free(man) || !may_reach(man, false)) return false;
    const ShotZones now = shot_zones_of(s, player);
    const bool before_goal = now.straight_on() && now.can_shoot();
    if (off(image.way, w.way) > 60.0f) {
      if (const auto side = static_cast<size_t>(others); v.space.near_count[side] != 0 && v.space.near[side][0].distance > 36.0f) return false;
      if (!m.has_ball && w.metres > 15.0f) return false;
    }
    if (!v.pressed && !(w.trouble <= 1.0f)) return false;
    if (least_lane_forwards(player, w) > w.lane) return false;
    const PitchPlayer& p = body(player);
    const bool far_forward = v.stage >= AttackStage::goes_forward && from_own_goal(player) >= 1225.0f && std::fabs(team.own_lines().back - p.position.x) >= 10.0f;
    const float fourth = w.metres * 0.25f;
    if (!far_forward && !end_is_free(w, fourth <= 6.0f ? std::max(1.5f, fourth) : 6.0f, around.frames(0.5f))) return false;
    if (const Neighbour& other = nearest(player, others); !before_goal && on_pitch(other.player)) {
      float apart = 1.5f;
      if (shot_zones_of(s, other.player).near_enough()) apart = 8.0f;   // he could shoot at once if he got it
      else if (v.stage == AttackStage::keeps_ball || (v.stage == AttackStage::builds_up && from_own_goal(player) < 1600.0f)) apart = 5.0f;
      if (apart * apart > other.distance_squared) return false;
    }
    if (std::fabs(m.ball.x - w.to.x) > 35.0f) return false;
    const int32_t frames = around.frames(0.3f);
    if (others_within(expected(player, frames), before_goal ? 3.0f : 7.0f, frames) >= (along(p.position) < 0.0f ? 2 : 3)) return false;
    const int32_t pace = around.walker(player).pace, work = around.walker(player).work;
    if (w.metres < 15.0f) {
      const float turned = off(p.facing, bearing(player, he.player));
      if ((turned > 135.0f && pace >= 3) || (turned > 80.0f && (s.kmh(player) >= 20.0f || pace == 4 || (work >= kFirstRun && work <= kLastRun)))) return false;
    }
    const bool passed = (s.touch.kind >= 1 && s.touch.kind <= 3) || s.touch.kind == 16;
    if (!m.has_ball && passed && s.touch.by == player) return false;
    if (s.his().skill(kOneTouchPass) && !m.has_ball && w.metres < 10.0f) return true;
    float widest = 80.0f;
    if (w.metres < 15.0f) {
      if (!m.has_ball) widest = low_pass() > 70 ? 104.0f : 80.0f;
      else if (v.room().room >= Room::some) widest = 140.0f;
    }
    return !(w.from_sight >= widest);
  }
  int32_t best_forwards() const {
    int32_t best = kNobodyInShape;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      if (!suits_forwards(player)) continue;
      if (team.of(player).has_style(kOffersHimself)) return player;
      if (best == kNobodyInShape || along(body(player).position) > along(body(best).position)) best = player;
    }
    return best;
  }
  // 0x142127FF0
  int32_t best_into_space() const {
    int32_t best = kNobodyInShape;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      const PassWay& w = into_space(n);
      if (!is_free(n) || !may_reach(n, true) || !(w.metres >= 5.0f) || !(w.metres <= (w.from_sight > 100.0f && w.lane <= Lane::open ? 15.0f : 20.0f))) continue;
      if (along(w.to) > he.up * v.mates.line || along(w.to) > pitch.penalty_area_x) continue;
      const float metres = level(he.place, w.to);
      float widest = 60.0f;
      if (s.kmh(he.player) <= 15.0f) widest = metres < 10.0f || (metres < 15.0f && !m.has_ball && low_pass() > 75) ? 135.0f : 80.0f;
      if (!(off(m.looks, direction(he.place, w.to)) < widest)) continue;
      const auto& near = w.near[static_cast<size_t>(others)];
      const int32_t count = w.near_count[static_cast<size_t>(others)];
      if (count != 0) {
        float his = 0.0f;
        for (const PassWay::Near& mate : w.near[static_cast<size_t>(he.side)])
          if (mate.player == player) his = mate.distance;
        if (!(near[0].distance >= 5.0f && his <= near[0].distance - 2.0f) || (count > 2 && !(near[2].distance > 10.0f))) continue;
      }
      // The widest was meant, probably. It is whoever comes last, unless two are exactly as wide: a fault of the original.
      if (best == kNobodyInShape || std::fabs(body(player).position.z) != std::fabs(body(best).position.z)) best = player;
    }
    return best;
  }
  HolderAnswer forwards() const {
    if ((!m.has_ball && v.room().room >= Room::some) || v.zones.can_shoot()) return {};   // with time enough he takes the ball first
    if (const int32_t player = best_forwards(); player != kNobodyInShape) return short_pass(player);
    if (!(from_own_goal(he.player) > 40.0f)) return {};
    if (const int32_t player = best_into_space(); player != kNobodyInShape) {
      HolderAnswer answer = to(player, PassHow::through);
      answer.ahead = true;
      return answer;
    }
    if (v.stage != AttackStage::builds_up && v.stage != AttackStage::goes_forward) return {};
    int32_t best = kNobodyInShape;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      const PassWay& w = to_him(n);
      const Vec3& there = body(player).position;
      if (!is_free(n) || !may_reach(n, false) || !(w.metres >= 15.0f && w.metres <= 25.0f) || w.turns != Turn::before_him || w.goes == Turn::backwards) continue;
      if (image.route == Route::to_side && std::fabs(there.z) > pitch.goal_area_half_width && sign(he.place.z) != sign(there.z)) continue;
      if (w.lane != Lane::closed || !room(n).others[0].counts) continue;
      // A distance is compared with a square, and it is that of the first on the team sheet: faults of the original.
      const float apart = ramp(w.metres, 15.0f, 25.0f) * 5.0f + 10.0f;
      if (!(room(n).others[0].distance > apart * apart) || room(n).room < Room::plenty) continue;
      if (best == kNobodyInShape || along(there) > along(body(best).position)) best = player;
    }
    if (best == kNobodyInShape) return {};
    HolderAnswer answer = to(best, PassHow::long_pass);
    answer.ahead = true;
    return answer;
  }

  // Safely: because somebody is at him, or the way to the goal is closed.
  // 0x142128490
  int32_t run_out_of_need() const {
    const float mine = along(he.place);
    const Neighbours& near = around.pitch->near[static_cast<size_t>(he.player)];
    if (v.room().frames[0] <= around.frames(3.0f) || v.space.near[static_cast<size_t>(others)][0].distance >= 9.0f) {
      if (from_own_goal(he.player) < 1600.0f || (mine < 0.0f && he.up * team.own_lines().middle > mine)) return kNobodyInShape;
    }
    for (const Neighbour& mate : near[static_cast<size_t>(he.side)]) {
      if (!on_pitch(mate.player) || mate.distance_squared > 900.0f) return kNobodyInShape;
      const int32_t man = mate.player % kShapeMen;
      if (keeps_goal(mate.player) || (!(s.kmh(mate.player) < 5.0f) && !(off(around.moves_to(mate.player), he.attack) <= 70.0f)) || !is_free(man)) continue;
      const PassWay& w = into_space(man);
      Vec3 target = w.to;
      go(target, he.attack, w.metres * 0.5f);
      if (!(off(he.attack, direction(m.ball, target)) < 135.0f) || w.lane < Lane::open || w.trouble > 1.0f || w.from_sight > 60.0f || along(m.ball) > along(target)) continue;
      const float squared = level_squared(m.ball, target);
      if (squared <= 900.0f && squared >= 100.0f && may_run_on(mate.player) && nobody({w.to, he.attack, 10.0f, 60.0f, 5.0f}, around.frames(1.0f))) return mate.player;
    }
    return kNobodyInShape;
  }
  // What he knows of himself when he looks for somebody safe.
  struct Need {
    float gap = 0;                           // squared: from him to the nearest of the others in half a second
    bool hemmed = false;
  };
  bool suits_safely(int32_t player, const Need& need) const {
    const int32_t man = player % kShapeMen;
    const PassWay& w = to_him(man);
    const PitchPlayer& p = body(player);
    const Surroundings& mine = v.room();
    const bool keeper = keeps_goal(player), back = w.from_attack > 110.0f, forth = w.from_attack < 80.0f;
    if (!is_free(man)) return false;
    if (!keeper) {
      if (!m.has_ball && from_own_goal(player) < 225.0f) return false;
    } else {
      if (!v.pressed && mine.within[0] == 0) return false;
      if (!m.has_ball && w.metres < 15.0f && (s.ball->drop_on_pitch || s.ball_kmh() > 60.0f)) return false;
      if (!m.has_ball && ((w.metres > 40.0f && along(he.place) > team.own_lines().back * he.up + 5.0f) || (m.comes_high && m.ball.y >= 1.5f) || mine.room != Room::none)) return false;
    }
    if (mine.within[0] < 2 || w.lane < Lane::empty || w.metres >= 10.0f) {
      const float kmh = s.kmh(he.player);
      const float slow = kmh <= 5.0f ? 1.0f : kmh >= 25.0f ? 0.0f : (kmh - 25.0f) / -20.0f, near = w.metres <= 10.0f ? 1.0f : w.metres >= 30.0f ? 0.0f : (w.metres - 30.0f) / -20.0f;
      float widest = (slow * 30.0f + 60.0f) + near * 30.0f;
      if (w.lane == Lane::wide) widest += 20.0f;
      else if (w.lane == Lane::empty) widest += 30.0f;
      if (v.pressed) widest = 120.0f;
      if (w.from_sight > (keeper ? 45.0f : std::clamp(widest, 45.0f, 135.0f))) return false;
      if (back && off(he.attack, s.asked) < 90.0f && off(m.looks, s.asked) > 45.0f) return false;
    }
    if ((keeper ? 10.0f : 5.0f) > w.metres) return false;
    float most = 40.0f;
    if (back) most = !(w.from_sight <= 100.0f || w.lane > Lane::open) || along(m.ball) > 0.0f ? 15.0f : keeper && w.lane >= Lane::empty ? 60.0f : 40.0f;
    if (v.stage >= AttackStage::near_goal) most = 15.0f;
    if (w.metres > most || w.trouble > 1.0f || (w.metres < 5.0f && s.kmh(player) > 20.0f)) return false;

    // How near the others are to him when the ball comes.
    const auto flies = static_cast<int32_t>(static_cast<uint32_t>(w.metres / per_frame(80.0f, rate)));
    const Vec3 then = soon(player, flies);
    if (!(need.hemmed && w.from_attack < 50.0f && w.metres > 15.0f)) {
      const Vec3 other = soon(nearest_to(then, others), flies);
      const bool deep = keeper || !(std::sqrt(from_own_goal(player)) >= 35.0f);
      if (deep || !(forth || shot_zones_of(s, player).near_enough())) {
        const float least = deep ? 10.0f : 3.0f, widest = deep ? 20.0f : 10.0f, part = w.metres * 0.4f, apart = part <= widest ? std::max(least, part) : widest;
        if (apart * apart >= level_squared(then, other)) return false;
      }
      const float more = std::sqrt(need.gap) + (along(p.position) <= 0.0f ? (keeper ? 5.0f : 3.0f) : back ? 2.0f : 0.0f);
      if (more * more > level_squared(then, other)) return false;
      const Room his = room(man).room;
      if (!forth && (mine.room >= his || (his <= Room::little && w.metres > 15.0f) || (!need.hemmed && back && his <= Room::little))) return false;
    }
    if ((keeper ? Lane::wide : need.hemmed && forth ? Lane::half_open : Lane::open) > w.lane) return false;
    const float fifth = w.metres / 5.0f;
    if (!forth && !end_is_free(w, fifth <= 12.0f ? std::max(4.0f, fifth) : 12.0f, whole_rate >> 2)) return false;
    if (keeper) {   // 0x140A4FEA0
      const Vec3 there = soon(player, whole_rate >> 2);
      const float way = direction(m.ball, there), metres = level(m.ball, there);
      for (int32_t other = others * kShapeMen; other < (others + 1) * kShapeMen; ++other) {
        if (!body(other).takes_part) continue;
        const float squared = level_squared(body(other).position, m.ball);
        if (squared < metres * metres && 1.0f < squared && off(way, direction(m.ball, body(other).position)) < 45.0f) return false;
      }
    }
    return true;
  }
  // 0x142126B70
  bool is_safer(int32_t player, int32_t than) const {
    const PassWay &w = to_him(player % kShapeMen), &old = to_him(than % kShapeMen);
    if (!(along(he.place) > 0.0f) && off(he.attack, m.looks) > 130.0f && around.kept->squared[static_cast<size_t>(around.kept->nearest(others == 1))] <= 9.0f) return old.from_sight > w.from_sight || than == around.keeper;
    if (keeps_goal(player)) return false;
    if (than == around.keeper) return true;
    const bool farther = along(body(player).position) > along(body(than).position);
    if (level_squared(m.ball, m.own_goal) >= 1600.0f) return farther;
    if (old.lane != w.lane) return old.lane < w.lane;
    const float his = std::sqrt(nearest(player, he.side).distance_squared), olds = std::sqrt(nearest(than, he.side).distance_squared);   // to the nearest of his own team
    return olds > his || (std::fabs(olds - his) < 5.0f && farther);
  }
  int32_t best_safely() const {
    const int32_t half = around.frames(0.5f);
    const Vec3 mine = soon(he.player, half);
    const Need need{level_squared(mine, soon(nearest_to(mine, others), half)), v.room().room == Room::none || (v.room().room == Room::little && v.room().within[1] >= 2)};
    int32_t best = kNobodyInShape;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      if (player != he.player && suits_safely(player, need) && (best == kNobodyInShape || is_safer(player, best))) best = player;
    }
    return best;
  }
  HolderAnswer safely() const {
    const Surroundings& mine = v.room();
    bool need = v.pressed;
    if (!need) {
      need = mine.within[0] != 0 || mine.within[1] > 1 || (mine.within[2] != 0 && off(image.way, m.looks) > 135.0f);
      if (nobody({he.place, to_goal(he.player), std::sqrt(from_goal(he.player)), 80.0f, 3.0f}, 0)) return {};
    }
    if (v.chance) return {};
    if (need) {
      if (const int32_t runs = run_out_of_need(); runs != kNobodyInShape) {
        HolderAnswer answer = to(runs, PassHow::through);
        answer.ahead = true;
        return answer;
      }
    }
    const int32_t player = best_safely();
    return player == kNobodyInShape ? HolderAnswer{} : short_pass(player);
  }

  // Crosses.
  // 0x142123290
  bool suits_cross(int32_t player) const {
    const int32_t man = player % kShapeMen;
    const Vec3& there = body(player).position;
    const float way = direction(m.ball, there);
    if (!is_free(man) || off(he.attack, way) < 60.0f || level_squared(m.ball, there) < 100.0f || to_him(man).trouble > 1.0f || off(m.looks, way) > 135.0f) return false;
    const ShotZones his = shot_zones_of(s, player);
    if ((his.metres >= 0.0f && (his.zones & 1) != 0) || (his.can_shoot() && his.straight_on())) return true;
    const Neighbour& other = nearest(player, others);
    if (!his.near_enough() || !his.straight_on() || !on_pitch(other.player) || other.distance_squared <= 100.0f) return false;
    // Men of his own team between him and the goal. Those of the other one were meant, probably.
    const MenInFan before = men(he.side, {there, direction(there, m.goal), level(there, m.goal), 40.0f, 5.0f}, around.frames(0.5f));
    if (before.count == 0) return true;
    float least = before.men[0].second;
    for (int32_t n = 1; n < before.count; ++n) least = std::min(least, before.men[static_cast<size_t>(n)].second);
    return static_cast<float>(static_cast<uint32_t>(least)) > 225.0f;
  }
  HolderAnswer crosses() const {
    if (!(along(s.ball->point(0).position) > 0.0f) || !m.beside_area) return {};
    if (off(m.looks, direction(he.place, {he.place.x, 0.0f, 0.0f})) > 130.0f) return {};
    const float way = direction(m.ball, {he.up * pitch.goal_area_x, 0.0f, 0.0f});
    Vec3 from = m.ball;
    go(from, way, 1.0f);
    if (!nobody({from, way, 5.0f, 30.0f, 2.0f}, 0)) return {};
    if (m.comes_high ? level_squared(m.ball, soon(nearest_to(m.ball, others), v.mates.frames)) >= 16.0f : !m.has_ball) return {};
    int32_t best = kNobodyInShape;   // the tallest
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      if (player != he.player && suits_cross(player) && (best == kNobodyInShape || height(best) < height(player))) best = player;
    }
    if (best == kNobodyInShape) return {};
    HolderAnswer answer = to(best, PassHow::cross);
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const Neighbour& other = around.pitch->near[static_cast<size_t>(best)][static_cast<size_t>(others)][static_cast<size_t>(n)];
      if (!on_pitch(other.player) || other.distance_squared > 100.0f) break;
      // Whom the n-th of the others looks after is asked, not whom this one does: a fault of the original.
      if (!body(other.player).takes_part || around.followed[static_cast<size_t>(n)] != best || height(best) < height(other.player) + 10) continue;
      answer.outjumps = true;
      break;
    }
    return answer;   // +18 would need a free way to himself, which there never is
  }
  int32_t height(int32_t player) const { return s.men[static_cast<size_t>(player)].height; }

  // Long.
  // 0x1421240B0
  bool suits_long(int32_t player, bool wide) const {
    const int32_t man = player % kShapeMen;
    const Vec3 there = soon(player, around.frames(1.0f));
    const float way = direction(m.ball, there), metres = level(m.ball, there), aside = std::fabs(there.z), mine = he.place.z;
    if (!is_free(man) || player == around.keeper) return false;
    if (std::fabs(mine) > pitch.goal.line * 0.5f && aside > pitch.goal_area_half_width && sign(mine) != sign(there.z)) return false;
    if (metres < 20.0f || std::fabs(m.ball.z - there.z) > pitch.half_width * 1.25f) return false;
    const float forward = along(body(player).position);
    if (v.pressed) {
      if ((pitch.half_width + pitch.half_width) / 3.0f > aside && he.up * team.lines[static_cast<size_t>(others)].middle >= forward) return false;
    } else if (off(m.looks, way) > 90.0f || along(he.place) + 15.0f > forward || from_own_goal(player) < 1600.0f) {
      return false;
    }
    const int32_t work = around.walker(player).work;
    if (!((work == kBehindRun || work == kLastRun) && s.sent[static_cast<size_t>(man)] == kSentLong) && !v.pressed && image.plan != AttackPlan::long_ball) {
      if (nearest(player, he.side).distance_squared > 400.0f || others_within(expected(player, whole_rate >> 2), 3.0f, whole_rate >> 2) > 1) return false;
    }
    if (wide) {
      const float half = pitch.half_width * 0.5f;
      if (team.instructions[2] == 1 ? aside > half : half > aside || (aside > half && std::fabs(mine) > aside)) return false;
    }
    return nobody({m.ball, math::wrapped_degrees(way), 6.0f, 20.0f, 1.0f}, around.frames(0.2f));
  }
  // 0x142128A20
  int32_t best_long() const {
    int32_t best = kNobodyInShape;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = team.player(n);
      if (!suits_long(player, !v.pressed && !s.all_forward)) continue;
      const float farther = best == kNobodyInShape ? 1000.0f : along(body(player).position) - along(body(best).position);
      if (farther > 10.0f || (std::fabs(farther) < 10.0f && height(player) - height(best) > 5)) best = player;
    }
    return best;
  }
  HolderAnswer long_ball() const {
    if (!m.has_ball && (!v.pressed || m.ball.y >= 1.5f)) return {};
    if (!on_pitch(memory.long_to)) {
      if (image.plan == AttackPlan::long_ball || image.plan == AttackPlan::side_change) {
        if (!m.has_ball) return {};
        if (on_pitch(image.mate) && suits_long(image.mate, false)) memory.long_to = image.mate;
      } else {
        memory.long_to = best_long();
      }
    }
    if (!on_pitch(memory.long_to)) return {};
    const bool closed = to_him(memory.long_to % kShapeMen).lane < (team.instructions[1] == 1 ? Lane::open : Lane::wide);
    HolderAnswer answer = to(memory.long_to, closed ? PassHow::long_pass : PassHow::short_pass);
    answer.over_them = closed;
    return answer;
  }

  HolderAnswer one_two() const {
    const int32_t before = others_before_him(he.attack, 180.0f, 6.0f, around.frames(0.3f), true);
    if ((!(off(he.attack, m.facing) <= 90.0f) && before == 0) || !may_give_and_go()) return {};
    // The farthest forward first. 0x142126A80
    std::array<int32_t, kShapeMen> order;
    for (int32_t n = 0; n < kShapeMen; ++n) order[static_cast<size_t>(n)] = team.player(n);
    const auto& from_line = around.kept->goal(he.up).along;
    std::stable_sort(order.begin(), order.end(), [&](int32_t a, int32_t b) { return from_line[static_cast<size_t>(a)] < from_line[static_cast<size_t>(b)]; });
    for (const int32_t player : order) {
      if (!suits_one_two(player)) continue;
      HolderAnswer answer = to(player, PassHow::short_pass);
      answer.gives_and_goes = true;
      return answer;
    }
    return {};
  }

  // A ball in the air that he plays on at once.
  HolderAnswer high_ball() const {
    if (s.me().action == kTraps || !m.comes_high) return {};
    if (m.ball.y <= static_cast<float>(s.his().height) / 100.0f + 0.1f) {
      const int32_t other = nearest_to(m.ball, others);
      const Walker& w = around.walker(other);
      const Vec3& end = w.way.count != 0 ? w.way.point[static_cast<size_t>(w.way.count - 1)] : w.way_end;
      if (level_squared(end, m.ball) > 25.0f || level_squared(body(other).position, m.ball) > 25.0f || v.zones.near_enough()) return {};
    }
    int32_t best = kNobodyInShape;
    float least = -1.0f;
    for (const Neighbour& mate : around.pitch->near[static_cast<size_t>(he.player)][static_cast<size_t>(he.side)]) {
      const int32_t player = mate.player, man = player % kShapeMen;
      if (!on_pitch(player) || player == he.player || keeps_goal(player) || !is_free(man) || to_him(man).lane < Lane::narrow) continue;
      const float home = from_own_goal(player);
      if (const Neighbour& other = nearest(player, others); home < 225.0f || (home < 900.0f && on_pitch(other.player) && other.distance_squared < 100.0f)) continue;
      if (level_squared(m.ball, soon(player, whole_rate / 6)) < 9.0f) continue;
      const float squared = level_squared(m.ball, soon(player, around.frames(0.5f)));
      if (best == kNobodyInShape || least > squared) best = player, least = squared;
    }
    if (best == kNobodyInShape) return {};
    if (off(he.attack, around.moves_to(best)) > 80.0f) return to(best, PassHow::short_pass);
    const int32_t pace = around.walker(best).pace;
    bool runs = (pace & ~2) != 0 && (pace == 4 || s.kmh(best) > 15.0f);
    if (!runs) {   // nobody before him, of his own team: another fault of the original
      Vec3 from = body(best).position;
      go(from, to_goal(best), 4.0f);
      runs = men(he.side, {from, to_goal(best), 15.0f, 60.0f, 5.0f}, whole_rate >> 2).count == 0;
    }
    HolderAnswer answer = short_pass(best);
    if (runs) answer.how = static_cast<int32_t>(PassHow::through);
    return answer;
  }

  // Before the goal with his back to it, and somebody behind him.
  HolderAnswer special() const {
    if (!v.zones.near_enough()) return {};
    const float way = to_goal(he.player);
    const Neighbour& other = nearest(he.player, others);
    if (!(off(m.looks, way) >= 100.0f) || others_before_him(way, 130.0f, 8.0f, 0, false) == 0 || !on_pitch(other.player) || other.distance_squared > 16.0f || along(he.place) > along(body(other.player).position)) return {};
    for (const Neighbour& mate : around.pitch->near[static_cast<size_t>(he.player)][static_cast<size_t>(he.side)]) {
      const int32_t player = mate.player, man = player % kShapeMen;
      if (!on_pitch(player)) return {};
      if (!is_free(man)) continue;
      const PassWay& w = into_space(man);
      const PitchPlayer& p = body(player);
      if (off(p.facing, bearing(player, he.player)) > 110.0f || off(p.facing, to_goal(player)) > 80.0f || !shot_zones_of(s, player, m.soon).straight_on()) continue;
      if (m.comes_high ? w.metres < 3.0f || !(w.metres <= 10.0f) : w.metres < 6.0f || !(w.metres <= 25.0f)) continue;
      const float far = v.zones.far_metres + 3.0f;
      if (!(from_goal(player) <= far * far) || !(m.comes_high || w.lane >= Lane::open) || !(w.trouble <= 1.0f) || !nobody({p.position, p.facing, 3.0f, 120.0f, 0.0f}, whole_rate >> 2)) continue;
      const bool shoots = !s.men[static_cast<size_t>(player)].skill(kLongShots) || shot_zones_of(s, player).can_shoot();
      return (s.kmh(player) > 15.0f && off(to_goal(player), around.moves_to(player)) < 45.0f) || shoots ? to(player, PassHow::through) : HolderAnswer{};
    }
    return {};
  }

  HolderAnswer to_side() const {
    if (image.plan != AttackPlan::side_change || !m.has_ball || !on_pitch(image.mate)) return {};
    const PassWay& w = to_him(image.mate % kShapeMen);
    return w.metres >= 20.0f && off(m.looks, w.way) <= 60.0f ? to(image.mate, PassHow::long_pass) : HolderAnswer{};
  }
  // To the man the team wants the ball for, or towards him.
  HolderAnswer to_target() const {
    if (image.plan != AttackPlan::behind_line || !on_pitch(image.mate) || image.mate == he.player) return {};
    if (m.has_ball && is_free(image.mate % kShapeMen)) return to(image.mate, PassHow::short_pass);
    return {.does = Does::dribble, .how = 4, .way = direction(m.ball, body(image.mate).position)};
  }
};
}  // namespace

HolderAnswer pass(HolderUnit unit, PassMemory& memory, const HolderView& view, const AttackImage& image) {
  const Passer he{view, image, memory};
  switch (unit) {
    case HolderUnit::pass_before_goal: return he.before_goal();
    case HolderUnit::pass_behind: return he.behind();
    case HolderUnit::pass_forward: return he.forwards();
    case HolderUnit::pass_to_side: return he.to_side();
    case HolderUnit::pass_safely: return he.safely();
    case HolderUnit::cross: return he.crosses();
    case HolderUnit::early_cross: return {};   // it asks whether he could pass to himself, and so never answers: a fault of the original
    case HolderUnit::pass_long: return he.long_ball();
    case HolderUnit::pass_one_two: return he.one_two();
    case HolderUnit::pass_high_ball: return he.high_ball();
    case HolderUnit::pass_special: return he.special();
    case HolderUnit::pass_to_target: return he.to_target();
    default: throw std::logic_error("not a unit of passes");
  }
}

}  // namespace pes::match
