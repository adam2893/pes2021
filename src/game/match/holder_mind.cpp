#include "match/holder_mind.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/holder_eyes.h"
#include "match/holder_keeper.h"
#include "match/holder_shot.h"

namespace pes::match {
namespace {
using Does = HolderAnswer::Does;
using Unit = HolderMind::Unit;
enum Work : int32_t { kDribbles = 3, kStopsFront = 9, kStopsToGoal = 10, kLongPass = 18, kCross = 19, kClears = 21, kShortPass = 22, kThroughPass = 24, kShoots = 25, kFeints = 27, kPicksUp = 87 };
constexpr int32_t kTraps = 7, kPasses = 8, kFeintAction = 18, kTurnsWithBall = 13, kThrows = 27, kThrowsFar = 28, kWaitsForShot = 68, kGetsUp = 14;   // kinds of action; the names of the last four are guesses
constexpr int32_t kAirShots = 11, kOneTouchPass = 12, kCrosses = 14;                                        // bits of Abilities::skills (probable)
constexpr int32_t kShootOut = 9;                                                                            // HolderSight::period (probable)
constexpr int32_t kOneStep = 12, kFirstRunOn = 14, kLastRunOn = 16;                                         // numbers of feints: 14 to 16 are runs past somebody

size_t index(HolderUnit unit) { return static_cast<size_t>(unit); }
bool is_pass(HolderUnit u) { return (u >= HolderUnit::pass_before_goal && u <= HolderUnit::pass_to_target) || u == HolderUnit::pass_at_random || u == HolderUnit::keeper_passes || u == HolderUnit::keeper_passes_long; }   // 0x14063C9C0
bool is_clearance(HolderUnit u) { return u == HolderUnit::clear || u == HolderUnit::keeper_clears; }     // 0x14063C990
bool by_foot_from_play(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }               // kinds of touch: a pass or the like (probable)

struct Chooser : HolderEyes {
  HolderMind& mind;
  const DribbleTouches& touches;
  std::array<HolderUnit, kHolderUnits> listed{};
  size_t count = 0;

  Unit& unit(HolderUnit u) { return mind.units[index(u)]; }
  const HolderAnswer& answer(HolderUnit u) const { return mind.answers[index(u)]; }
  const PassWay& to_him(int32_t player) const { return v.mates.to_him[static_cast<size_t>(player % kShapeMen)]; }

  void forget(HolderUnit u) {
    if (u == HolderUnit::dribble) mind.dribbling = {};
    if (u == HolderUnit::pass_long) mind.passing.long_to = kNobodyInShape;
    if (u == HolderUnit::keeper_passes_long) mind.passing.keeper_to = kNobodyInShape;
  }
  HolderAnswer ask(HolderUnit u) {
    switch (u) {
      case HolderUnit::shoot: return shot(v, mind.image);
      case HolderUnit::clear: return v.pressed ? HolderAnswer{.does = Does::clear, .way = s.clears_to} : HolderAnswer{};   // 0x142109EB0
      case HolderUnit::dribble: return dribble(mind.dribbling, v, mind.image, near_men(*around.pitch, others, he.place), touches);
      case HolderUnit::keeper_clears: case HolderUnit::keeper_dribbles: case HolderUnit::keeper_passes: case HolderUnit::keeper_passes_long: return keeper_answer(u, mind.passing.keeper_to, v);
      // placeholder PH-14: these never answer
      case HolderUnit::pass_on_request: case HolderUnit::pass_at_random: case HolderUnit::feint: case HolderUnit::keeper_directs: case HolderUnit::one_pattern: case HolderUnit::set_play: case HolderUnit::none: return {};
      default: return pass(u, mind.passing, v, mind.image);
    }
  }
  void run(HolderUnit u) {
    Unit& n = unit(u);
    if (n.is == Unit::Is::ready) n = {Unit::Is::has_run, s.frame, ask(u)};
  }
  // The answer, if he has thought about it for long enough: then the unit is ready for another. 0x142110AC0
  std::optional<HolderAnswer> due(HolderUnit u) {
    Unit& n = unit(u);
    if (n.is != Unit::Is::has_run || !is_due(u, n)) return {};
    const HolderAnswer answer = n.answer;
    n = {};
    return answer;
  }
  bool is_due(HolderUnit u, const Unit& n) const {
    if (u == HolderUnit::pass_high_ball || u == HolderUnit::keeper_clears || u >= HolderUnit::keeper_directs) return true;
    static constexpr std::array<int32_t, 7> kPassWaits{60, 40, 30, 20, 10, 0, 0}, kDribbleWaits{40, 30, 20, 10, 5, 0, 0};   // in sixtieths of a second, by the team's level. 0x142BEF098, 0x142BEF0B8
    const Does does = n.answer.does;
    const int32_t sixtieths = does == Does::pass || does == Does::clear ? kPassWaits[static_cast<size_t>(team.front_tier)] : does == Does::dribble ? kDribbleWaits[static_cast<size_t>(team.front_tier)] : 0;
    const auto wait = static_cast<int32_t>(rate * static_cast<float>(sixtieths) / 60.0f);
    if (wait == 0 || s.frame - n.frame >= wait || mind.moment.steady > whole_rate) return true;
    return does == Does::dribble && (mind.dribble.does == Does::nothing || std::fabs(m.ball.x) >= pitch.goal.line - 3.0f || std::fabs(m.ball.z) >= pitch.half_width - 3.0f);
  }

  // 0x1421111B0, 0x1421112C0
  bool lists(HolderUnit u) const { return std::find(listed.begin(), listed.begin() + static_cast<ptrdiff_t>(count), u) != listed.begin() + static_cast<ptrdiff_t>(count); }
  void add(std::initializer_list<HolderUnit> units) {
    for (const HolderUnit u : units)
      if (!lists(u)) listed[count++] = u;
  }
  void list() {
    using enum HolderUnit;
    if (team.holder != kNobodyInShape && team.holder != he.player) return;
    if (around.shape().roles[static_cast<size_t>(he.man)] == Role::none) return add({pass_on_request, keeper_passes, keeper_passes_long, keeper_clears});
    add({one_pattern, keeper_directs, shoot, clear, feint, pass_on_request, pass_high_ball, pass_special});
    const AttackImage& image = mind.image;
    const ShotZones& zones = v.zones;
    const bool shoots = zones.can_shoot();
    switch (image.plan) {
      case AttackPlan::breakthrough: case AttackPlan::middle_shot: case AttackPlan::curve_shot:
        if (zones.straight_on() && shoots) break;
        add({pass_before_goal});
        if (image.free) break;
        if (!(zones.straight_on() && zones.near_enough()) && !shoots) add({pass_behind});
        if (zones.aside == Range::out) add({cross});
        add({pass_forward, pass_one_two});
        break;
      case AttackPlan::pass_through:
        add({pass_behind, pass_before_goal});
        if (!image.through_clear || !image.free) add({pass_forward, pass_one_two});
        break;
      case AttackPlan::cross:
        if (pitch.penalty_area_x - 3.0f > he.up * m.ball.x) add({pass_behind});
        add({cross, early_cross});
        break;
      case AttackPlan::long_ball: add({pass_long}); break;
      case AttackPlan::side_change: add({pass_to_side}); break;
      case AttackPlan::pass_from_goal: break;
      case AttackPlan::behind_line: add({pass_to_target}); break;
      case AttackPlan::basic:
        if (m.way_to_goal || shoots) break;
        add({pass_before_goal, pass_behind, pass_one_two});
        if (v.stage != AttackStage::before_goal) add({pass_forward});
        break;
    }
    if (s.haste == 3 && m.has_ball) add({pass_long});
    if (image.blocked || image.route == Route::to_side) add({cross, pass_safely});
  }

  // Whether he may think of it at all in this frame. 0x142111610
  bool may(HolderUnit u) const {
    using enum HolderUnit;
    bool may = (u != feint && u != pass_behind) || team.front_tier >= 2;
    const bool passes = is_pass(u);
    if (!m.has_ball) {
      // He needs a moment to take in that somebody else has touched it.
      const int32_t kind = s.touch.kind;
      const int32_t rest = around.frames(kind == 6 || kind == 7 || (kind >= 9 && kind <= 14) ? 0.4f : 0.2f);
      if (s.touch.by != he.player && s.frame - s.touch.frame < rest && u != pass_to_target && u != keeper_directs && (u == shoot || passes || is_clearance(u) || u == feint)) may = false;
    }
    if (u != pass_to_target && u != keeper_directs && waits_for_ball(u) && (m.soon > (m.has_ball ? around.frames(1.0f) : around.frames(0.5f)) || level_squared(m.ball, s.body().position) > 25.0f)) may = false;
    if (passes && m.has_ball) {
      if (!v.pressed && !mind.image.blocked && s.me().way.count != 0 && off(s.body().facing, s.asked) > 60.0f) may = false;
      if (s.touch_at != 0 && s.touch_at > s.played && s.touch_at - s.played <= around.frames(0.15f)) may = false;
    }
    if (passes && !team.has_ball && team.nearest_to_ball != he.player) may = false;
    if (passes && m.has_ball && u != pass_behind && !somebody_comes() && static_cast<float>(s.his().height) / 200.0f <= m.ball.y && s.event_8.known && s.event_8.his && s.event_8.count == 0) may = false;
    if (passes && lies(s.me())) may = false;
    return may || mind.moment.steady > whole_rate;
  }
  // For a shot or a clearance he does not wait if the ball comes high, or after a pass with one of two feints.
  bool waits_for_ball(HolderUnit u) const {
    if (u > HolderUnit::clear) return true;
    if (!m.has_ball && by_foot_from_play(s.touch.kind)) {
      if (s.touch.lifted) return false;
      if (s.touch.feint >= 3 && s.touch.feint <= 4) return false;
    }
    return !m.comes_high;
  }
  // One of the others runs to him and the ball from the side on which the ball is.
  bool somebody_comes() const {
    const int32_t other = around.kept->nearest(others == 1);
    if (const float squared = around.kept->squared[static_cast<size_t>(other)]; squared <= 9.0f || squared >= KeptDistances::kNowhere) return false;
    return off(around.kept->to_ball(he.player), math::wrapped_degrees(bearing(other, he.player) + 180.0f)) < 120.0f && s.kmh(other) > 10.0f && off(bearing(other, he.player), around.moves_to(other)) < 60.0f;
  }

  // 0x142110370
  void run_listed() {
    mind.answers = {};
    for (size_t i = 0; i < count; ++i) {
      const HolderUnit u = listed[i];
      Unit& n = unit(u);
      if (const bool may_now = may(u); !may_now && n.is == Unit::Is::ready) n = {.is = Unit::Is::off};
      else if (may_now && n.is == Unit::Is::off) n = {};
      if (n.is == Unit::Is::off) {
        forget(u);
        continue;
      }
      run(u);
      if (const auto answer = due(u)) mind.answers[index(u)] = *answer;
    }
  }

  // The choice. 0x14210F110
  bool before(HolderUnit a, HolderUnit b) const {
    const auto rank = [&](HolderUnit u) { return std::find(listed.begin(), listed.begin() + static_cast<ptrdiff_t>(count), u) - listed.begin(); };
    return rank(a) < rank(b);
  }
  // `other` has an answer, and would be asked later.
  bool follows(HolderUnit u, HolderUnit other) const { return answer(other).does != Does::nothing && before(u, other); }
  // 0x140A4C820
  bool in_own_area() const {
    const Vec3& p = he.place;
    return std::fabs(p.z) <= pitch.penalty_area_half_width && std::fabs(p.x) >= pitch.penalty_area_x && std::fabs(p.x) <= pitch.goal.line && (he.up > 0.0f ? p.x < 0.0f : p.x >= 0.0f);
  }

  // What he does instead of clearing the ball; `clear` itself if there is nothing better, and `none` if he need not. `worst` is set if it is good only for want of anything else.
  HolderUnit instead_of_clearing(HolderUnit u, HolderUnit& last_resort) const {
    using enum HolderUnit;
    const Surroundings& room = v.room();
    const int32_t nearest_other = nearest(he.player, others).player;
    const bool own_touch = by_foot_from_play(s.touch.kind) && s.touch.side == he.side;
    if ((room.within[0] == 0 || room.within[1] <= 1) && (m.has_ball || !by_foot_from_play(s.touch.kind) || s.touch.side == he.side) && v.stage != AttackStage::keeps_ball && mind.dribble.does == Does::dribble &&
        mind.dribble.how > static_cast<int32_t>(DribbleHow::stands) && off(mind.image.way, mind.dribble.way) < 60.0f)
      return none;
    if (nearest_other >= kPlayersOnPitch) return none;
    const bool own_area = in_own_area();
    const float wide = own_area ? 90.0f : 135.0f;
    int32_t best = 0;
    for (size_t n = 0; n < kShapeMen; ++n)
      for (const PassWay* w : {&v.mates.to_him[n], &v.mates.into_space[n]})
        if (const auto lane = static_cast<int32_t>(w->lane); lane > best && (wide > w->from_sight || off(w->way, room.others[static_cast<size_t>(nearest_other % kShapeMen)].way) > wide)) best = lane;
    // How much room there is towards where the ball is expected.
    const float way = direction(he.place, team.ball);
    int32_t free = 3;
    for (size_t k = 0; k < kShapeMen; ++k) {
      const Walker& w = around.walker(others * kShapeMen + static_cast<int32_t>(k));
      const Surroundings::Other& o = room.others[k];
      if (is_busy(w) || (o.distance > 1.5f && w.action == kTurnsWithBall) || !(off(o.way, way) < 90.0f)) continue;
      const auto wider = [&](size_t circle, int32_t room_left) { return room.circles[circle] > o.distance && free > room_left; };
      if (const int32_t mine = static_cast<int32_t>(room.room); wider(0, mine)) free = own_area ? 0 : 1;
      else if (wider(1, mine)) free = own_area ? 1 : 2;
      else if (wider(2, mine) && own_area) free = 2;
    }
    if (s.ball->point(0).position.y < 1.0f || team.ball.y < 1.0f || own_touch || free >= 3 || best > 4) {
      const bool away = best >= 4 || free >= 3 || off(bearing(he.player, nearest_other), way) >= 90.0f || room.others[static_cast<size_t>(nearest_other % kShapeMen)].distance - level(he.place, team.ball) >= 2.0f;
      if (away && (!own_area || best >= 4 || free >= 3 || room.within[0] < 2)) {
        for (const HolderUnit other : {pass_behind, pass_forward, pass_long})
          if (follows(u, other)) return other;
        if (follows(u, pass_safely) && (m.has_ball || !around_keeps_goal(answer(pass_safely).whom) || off(s.body().facing, bearing(he.player, answer(pass_safely).whom)) <= 90.0f)) return pass_safely;
      } else {
        last_resort = u;
      }
    }
    return u;
  }
  bool around_keeps_goal(int32_t player) const { return player == around.keeper || player == around.their_keeper; }   // 0x140A638C0

  bool passes_over(HolderUnit u, const HolderAnswer& a) const {
    using enum HolderUnit;
    if (u == pass_safely) {
      if (v.zones.can_shoot()) return true;
      if (v.stage == AttackStage::before_goal) {
        if (a.does != Does::pass || a.whom >= kPlayersOnPitch) return true;
        const bool looks_there = off(s.body().facing, mind.image.way) <= 100.0f;
        if (to_him(a.whom).from_attack >= 110.0f) return mind.dribble.does == Does::nothing || off(mind.dribble.way, mind.image.way) <= 90.0f || looks_there;
        return looks_there;
      }
    }
    // Not straight back to where the ball has just come from.
    if (u == pass_forward) return s.last_pass.known && 2 * whole_rate > s.frame - s.last_pass.frame && s.last_pass.from == a.whom && s.last_pass.to == he.player;
    return false;
  }

  // The original has rules here for the dribble, too, but that is never on the list.
  HolderUnit choose() const {
    using enum HolderUnit;
    HolderUnit last_resort = none;
    for (size_t i = 0; i < count; ++i) {
      const HolderUnit u = listed[i];
      const HolderAnswer& a = answer(u);
      if (a.does == Does::nothing) continue;
      if (u == keeper_directs) return u;
      if (!m.has_ball && team.front_tier < 2) {       // a poor side does not play a high ball at once without the skill for it
        const bool low = static_cast<float>(s.his().height) / 100.0f <= m.ball.y;
        if (!(low || ((a.does != Does::shot || s.his().skill(kAirShots)) && a.does != Does::clear)) || (a.does == Does::pass && !s.his().skill(kOneTouchPass))) continue;
      }
      if (a.does == Does::shot && !v.zones.can_shoot() && follows(u, pass_behind)) return pass_behind;
      if (a.does == Does::clear) {
        const HolderUnit other = instead_of_clearing(u, last_resort);
        if (other == none) continue;
        if (other != u) return other;
      }
      if (passes_over(u, a)) continue;
      if (s.his().skill(kCrosses) && u != cross && u != early_cross && u != one_pattern && (a.does == Does::pass || a.does == Does::dribble) && follows(u, cross)) return cross;
      if (team.holder == kNobodyInShape || team_of(team.holder) == he.side || a.does == Does::dribble) return u;
    }
    return last_resort;
  }

  // The order. 0x14210E790
  void command(const HolderAnswer& a) {
    HolderOrder& o = mind.order;
    switch (a.does) {
      case Does::shot: o.work = kShoots, o.shot = a.how, o.at = a.at; break;                                      // 0x14210F090
      case Does::pass: command_pass(a); break;
      case Does::dribble: command_dribble(static_cast<DribbleHow>(a.how), a.way, a.goes_on); break;
      case Does::feint: {                                                                                         // 0x14210ECA0
        const bool feints = (s.me().action == kFeintAction && s.touch_at >= s.played) || s.next_action == kFeintAction;
        if (!feints) o.work = kFeints, o.feint = a.how, o.feint_way = a.way, o.feint_side = a.side, o.feint_goes_on = a.goes_on != 0;
        else command_dribble(a.how == kOneStep ? DribbleHow::stops_to_goal : a.how >= kFirstRunOn && a.how <= kLastRunOn ? DribbleHow::sprints : DribbleHow::runs, a.way, false);
        break;
      }
      case Does::clear: o.work = kClears, o.clears = a.way; break;
      case Does::picks_up: o.work = kPicksUp; break;
      case Does::nothing: break;
    }
  }
  // 0x14210EE00
  void command_pass(const HolderAnswer& a) {
    HolderOrder& o = mind.order;
    const int32_t action = s.me().action;
    if (sends_ball(action) && action != kThrows && action != kThrowsFar) return;
    o.gives_and_goes = a.gives_and_goes, o.outjumps = a.outjumps, o.ahead = a.ahead, o.over_them = a.over_them, o.whom = a.whom;
    static constexpr std::array<int32_t, 4> kWorks{kShortPass, kLongPass, kCross, kThroughPass};   // PassHow
    o.work = kWorks[static_cast<size_t>(a.how)];
  }
  // 0x14210E880
  void command_dribble(DribbleHow how, float way, int32_t goes_on) {
    HolderOrder& o = mind.order;
    o.to = s.body().position;
    if (how != DribbleHow::stands) go(o.to, math::wrapped_degrees(way), 10.0f);
    o.goes_on = m.has_ball ? false : goes_on;
    switch (how) {
      case DribbleHow::stops_front: case DribbleHow::stops_to_goal: o.work = how == DribbleHow::stops_front ? kStopsFront : kStopsToGoal, o.pace = 0, o.looks_up = o.turns = true; break;
      case DribbleHow::stands: o.work = 0, o.pace = 0; break;
      case DribbleHow::turns: o.work = kDribbles, o.pace = 3, o.looks_up = o.turns = true, o.flag_58 = s.asks_58 && s.next_action != 5; break;
      case DribbleHow::runs: o.work = kDribbles, o.pace = 3, o.looks_up = true; break;
      case DribbleHow::sprints: o.work = kDribbles, o.pace = 4, o.looks_up = true; break;
      case DribbleHow::knocks_on: o.work = kFeints, o.feint = kFirstRunOn, o.feint_way = way; break;
    }
  }
  void drop(HolderUnit u) {
    if (u == HolderUnit::none) return;
    forget(u), unit(u) = {}, mind.answers[index(u)] = {};
  }

  // While he kicks, or is about to, nothing new comes; but he may break it off, or play the ball behind the defence after all. 0x14210DD60
  void stay_with_kick() {
    HolderOrder& o = mind.order;
    o.cancels = false;
    if (mind.may_cancel && wants_to_cancel()) {
      mind.may_cancel = false;
      o = {.valid = true, .work = kDribbles, .to = m.ball, .pace = 0, .cancels = true};
      drop(mind.decided), mind.answer = {};
    }
    const bool crosses = mind.decided == HolderUnit::cross || mind.decided == HolderUnit::pass_long;
    if (he.along.x > 0.0f && crosses && (s.me().action == kPasses || s.next_action == kPasses)) {
      run(HolderUnit::pass_behind);
      if (const auto answer = due(HolderUnit::pass_behind); answer && answer->does == Does::pass) {
        drop(mind.decided);
        mind.answer = *answer, mind.decided = HolderUnit::pass_behind, o = {.valid = true};
        return command(*answer);
      }
    }
    if (!o.cancels) o = {.valid = true};
  }
  // 0x142110840
  bool wants_to_cancel() const {
    using enum HolderUnit;
    const HolderUnit u = mind.decided;
    if (team.front_tier < 2 || (m.comes_high && v.room().room != Room::none) || u == pass_high_ball || u == pass_to_target || (u >= keeper_directs && u <= set_play)) return false;
    const int32_t action = s.me().action;
    if (kicks_in_play(action) && !(s.touch_at != 0 && s.touch_at > s.played && s.touch_at - s.played > around.frames(0.15f))) return false;
    bool wants = false;
    if (kicks_in_play(s.next_action)) wants = level_squared(mind.decided_at, m.ball) > 9.0f || action == kGetsUp || (s.next_detail != 25 && s.touched_now);
    if (u == clear && !v.pressed) wants = true;
    if (u == none) return wants;
    const HolderAnswer& a = answer(u);
    if (a.does != Does::pass || a.whom >= kPlayersOnPitch || static_cast<PassHow>(a.how) != PassHow::short_pass) return wants;
    // The way to him is closed by now.
    if (v.mates.is[static_cast<size_t>(a.whom % kShapeMen)] != MateIs::free) return true;
    const auto lane = static_cast<int32_t>(to_him(a.whom).lane);
    return to_him(a.whom).trouble > 1.0f || wants || lane <= (u == pass_forward || u == pass_one_two || u == pass_safely ? 1 : 0);
  }
};
}  // namespace

bool is_ball_man(const HolderSight& s) {
  const ShapeSight& team = s.team();
  const Walker& me = s.me();
  if (!s.body().takes_part || s.waits_for_user || s.period == kShootOut || s.told_apart || (kicks_in_play(me.action) && s.played > s.touch_at) || team.part != 1) return false;
  const bool holds = team.holder == s.player;
  if (!holds && team.nearest_to_ball != s.player && me.action != kTraps) return false;
  if (s.around->shape().roles[static_cast<size_t>(s.player % kShapeMen)] != Role::none) return true;
  // The goalkeeper only with the ball at his feet, or outside of his area. That it is beside the area is asked on one side only, a fault of the original.
  if (s.in_his_hands) return false;
  const float margin = s.ball->point(0).position.y > 1.0f ? 0.0f : 2.0f;
  if (!holds && s.may_use_hands && !(team.pitch.penalty_area_half_width - margin <= team.ball.z || -(margin + team.pitch.penalty_area_x) <= team.ball.x * team.up)) return false;
  return on_his_feet(me.action) || me.action == kWaitsForShot;
}

const HolderOrder& think_at_ball(HolderMind& mind, const HolderSight& sight, const DribbleTouches& touches) {
  if (mind.order.work == kFeints && (mind.order.feint < kFirstRunOn || mind.order.feint > kLastRunOn)) mind.dribble = {};
  const bool decides = is_ball_man(sight);
  if (!decides) mind = {.image = {.way = mind.image.way}};   // this one the original leaves as it was
  if (sight.touches_ball && sends_ball(sight.me().action)) mind.last_kick = sight.frame;
  if (!decides) return mind.order;

  const Holder he = holder_of(sight);
  const HolderMoment moment = holder_moment(sight, he, mind.moment);
  // What he sees.
  HolderSpace space;
  for (size_t n = 0; n < kShapeMen; ++n) space.men[n].frames = mind.room_frames[n];
  look_around(space, sight, he, moment);
  for (size_t n = 0; n < kShapeMen; ++n) mind.room_frames[n] = space.men[n].frames;
  const ShotZones zones = shot_zones(sight, he, moment.ball);
  look_at_mates(mind.mates, sight, he, moment, true, true);
  const DefenceLine line = defence_line(*sight.around);
  mind.worth = places_worth(*sight.around, line, mind.worth);
  mind.stage = attack_stage(mind.stage, sight, he, moment, zones);
  const HolderView view{sight, he, moment, mind.mates, space, line, mind.worth, zones, is_pressed(sight, he, moment, space, mind.mates), mind.stage, has_chance(sight, he, moment, zones)};
  renew_image(mind.image, view, mind.dribble.does == Does::dribble ? std::optional(mind.dribble.way) : std::nullopt);

  Chooser chooser{{view}, mind, touches};
  if (sends_ball(sight.me().action) || sends_ball(sight.next_action)) {
    chooser.stay_with_kick();
    return mind.order;
  }
  mind.chosen = HolderUnit::none, mind.answer = {};
  const HolderUnit dribbles = sight.player == sight.around->keeper ? HolderUnit::keeper_dribbles : HolderUnit::dribble;
  chooser.run(dribbles);
  if (const auto answer = chooser.due(dribbles)) mind.dribble = *answer;
  mind.answer = mind.dribble, mind.chosen = HolderUnit::dribble;
  if (sight.frame - mind.last_kick > sight.around->frames(0.1f)) {
    chooser.list();
    chooser.run_listed();
    if (const HolderUnit unit = chooser.choose(); unit != HolderUnit::none) mind.chosen = unit, mind.answer = mind.answers[index(unit)];
  }
  mind.order = {.valid = true};
  chooser.command(mind.answer);
  mind.decided = mind.chosen, mind.decided_at = moment.ball;
  return mind.order;
}

}  // namespace pes::match
