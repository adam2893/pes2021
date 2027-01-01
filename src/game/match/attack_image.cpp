#include "match/attack_image.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/game_sort.h"
#include "match/match_random.h"

namespace pes::match {
namespace {
constexpr int32_t kLooksForPass = 72;                           // a kind of action; the name is a guess
constexpr int32_t kPassAndGo = 36, kPassAndGoToo = 37;          // kinds of work
constexpr int32_t kFirstRun = 29, kLastRun = 31;                // those of a run into space
constexpr int32_t kTaller = 70;                                 // from here on an ability counts for a plan

int32_t whole(float seconds, float rate) { return static_cast<int32_t>(rate * seconds + 0.5f); }
float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }

// Those who come into question for a pass, and the best of them. 0x14063E9D0, 0x14063EA30
struct Choice {
  struct Man {
    int32_t player = kNobodyInShape;
    float worth = 0;
  };
  std::array<Man, kShapeMen> men;
  int32_t count = 0;
  void add(int32_t player, float worth) { men[static_cast<size_t>(count++)] = {player, worth}; }
  int32_t best() {
    game_sort(men.data(), count, [](const Man& a, const Man& b) { return a.worth < b.worth; });
    return men[0].player;
  }
};

struct Painter {
  AttackImage& image;
  const HolderView& v;
  const HolderSight& s = v.sight;
  const Holder& he = v.he;
  const HolderMoment& m = v.moment;
  const PitchMeasures& pitch = s.team().pitch;
  const float rate = s.team().rate;
  const MateAbilities& his = s.his();
  const int32_t others = 1 - he.side;

  float along(const Vec3& p) const { return he.up * p.x; }
  bool near_goal() const { return v.stage >= AttackStage::near_goal; }
  // He wants it: a number drawn from the one that the match gave him when he got the ball. Each plan has its own, and it stays the same as long as he has the ball.
  bool wants(float plan, int32_t percent) const {
    MatchRandom random{static_cast<uint32_t>(static_cast<int32_t>(m.luck * plan))};
    return percent >= random.share_of(100);
  }
  // What an ability adds to it.
  static int32_t added(int32_t percent, int32_t ability, float width, float most) {
    return ability < kTaller ? percent : static_cast<int32_t>(ramp(static_cast<float>(ability - kTaller), 0.0f, width) * most + static_cast<float>(percent));
  }
  PitchZone crossing_zone() const { return corner_zone(pitch, he.up, sign(m.ball.z) != sign(-he.up)); }

  // How he does, by what he can, and by what he is told.
  // 0x14211A800
  bool may_break_through() const {
    if (!near_goal() || (!v.zones.near_enough() && along(he.place) <= pitch.penalty_area_x) || (v.zones.straight_on() && !v.zones.can_shoot()) || s.all_forward) return false;
    if (std::fabs(math::turn(direction(he.place, m.goal), m.looks)) > 60.0f) return false;
    int32_t percent = 0;
    if (s.wishes[0] == 1) percent = 40;
    else if (his.computer(1) || his.computer(4)) percent = 20;
    else if (his.computer(2)) percent = 20;
    else if (s.wishes[0] == 2 || his.skill(37)) percent = 70;
    for (const int32_t ability : {his.dribbling, his.speed, his.physical})
      if (ability >= kTaller) percent += static_cast<int32_t>(ramp(static_cast<float>(ability), 70.0f, 90.0f) * 15.0f);
    return wants(1100.0f, std::min(percent, 70));
  }
  // 0x14211B460
  bool may_shoot_from_far() const {
    if (near_goal() || (v.zones.aside == Range::out ? along(he.place) < pitch.penalty_area_x : !v.zones.near_enough()) || m.way_to_goal) return false;
    if (std::fabs(math::turn(direction(he.place, m.goal), m.looks)) > 60.0f) return false;
    int32_t percent = his.skill(39) || his.computer(5) || his.skill(8) || his.skill(33) || his.skill(34) ? 70 : 0;
    if (v.stage == AttackStage::goes_forward || s.all_forward) percent += 40;
    for (const int32_t ability : {his.kicking_power, his.finishing})
      if (ability >= kTaller) percent += static_cast<int32_t>(ramp(static_cast<float>(ability - kTaller), 0.0f, 29.0f) * 15.0f);
    return wants(1200.0f, std::clamp(percent, 5, 80));
  }
  // 0x14211AF20
  bool may_curve() const {
    if (!near_goal() || v.zones.angle > 0.0f || s.all_forward) return false;
    if (sign(he.place.z) != sign(his.left_footed ? he.up : -he.up)) return false;
    int32_t percent = (his.computer(4) ? 30 : 0) + (his.skill(7) ? 30 : 0);
    for (const int32_t ability : {his.kicking_power, his.finishing}) percent = added(percent, ability, 29.0f, 10.0f);
    return wants(1300.0f, std::clamp(percent, 5, 70)) && (his.skill(7) || his.computer(4));
  }
  // 0x14211A030: a mate has sent him the ball back from before the goal.
  bool gets_it_from_goal() const {
    const HolderSight::Touch& touch = s.touch;
    if (m.has_ball || !((touch.kind >= 1 && touch.kind <= 3) || touch.kind == 16) || touch.side != he.side || touch.by == he.player) return false;
    if (v.zones.straight_on() ? !(v.zones.near_enough() && v.zones.metres > 15.0f) : !(v.zones.can_shoot() && 20.0f > v.zones.metres && 60.0f > std::fabs(v.zones.angle))) return false;
    if (level_squared(touch.place, m.goal) > 289.0f) return false;
    const float to_goal = direction(m.ball, m.goal);
    if (std::fabs(math::turn(to_goal, m.looks)) > 80.0f || std::fabs(math::turn(to_goal, direction(m.ball, touch.place))) > 60.0f || 15.0f > s.ball_kmh()) return false;
    return std::fabs(math::turn(direction(touch.place, he.place), math::direction_degrees({s.ball->velocity.x / rate, s.ball->velocity.y / rate, s.ball->velocity.z / rate}))) <= 45.0f;
  }
  // 0x14211AB10
  bool may_cross() const {
    if (!crossing_zone().holds(m.ball)) return false;
    const bool told = s.crosser == he.player;
    const bool wide_game = s.team().instructions[1] == 0;
    if (!told && !s.all_forward) {
      int32_t percent = s.wishes[2] == 1 ? 50 : s.wishes[2] == 2 ? 70 : 0;
      if (s.wishes[2] <= 0) percent = wide_game || his.plays(7) || his.computer(3) || his.skill(14) ? 50 : 0;
      for (const int32_t ability : {his.kicking_power, his.finishing}) percent = added(percent, ability, 29.0f, 20.0f);
      if (!wants(1500.0f, std::clamp(percent, 40, 80))) return false;
    }
    return told || wide_game || s.crosses_early || s.all_forward || his.skill(14) || (v.zones.away == Range::near && v.zones.aside != Range::near) ||
           (pitch.penalty_area_half_width > std::fabs(he.place.z) && v.zones.aside != Range::out) || s.attack_frames[1] > whole(5.0f, rate) || s.attack_frames[0] > whole(10.0f, rate) || his.computer(3) || m.beside_area;
  }
  // 0x14211A340
  bool ends_cross() const {
    const PitchZone near = crossing_zone();
    const float length = near.length + 8.0f, width = std::fabs(pitch.half_width - pitch.penalty_area_half_width);
    const PitchZone zone{near.x - std::fabs(length - near.length) * he.up * 0.5f, sign(near.z) * std::fabs(width - near.width) * 0.5f + near.z, length, width};
    return !zone.holds(m.ball) || m.way_to_goal;
  }
  // 0x14211BFF0
  bool cross_is_clear() const {
    Vec3 from = s.ball->point(m.soon).position;
    const float way = direction(m.ball, {(pitch.penalty_mark_x + 5.0f) * he.up, 0.0f, 0.0f});
    go(from, way, 3.0f);
    return men_in_fan(s, others, {from, way, 6.0f, 60.0f, 6.0f}, false, static_cast<float>(whole(0.5f, rate))).count == 0;
  }

  // The pass through the line of the defence.
  // 0x14063DEE0, 0x14063E010, 0x14063E270
  ShotZones zones_of(int32_t man) const {
    Holder mate = he;
    mate.man = man, mate.player = s.team().player(man);
    return shot_zones(s, mate, s.around->place(mate.player));
  }
  bool gains_by(int32_t man) const { return !(v.worth[static_cast<size_t>(he.man)].all - v.worth[static_cast<size_t>(man)].all > 0.0f); }
  // 0x14211BB90
  bool may_get_through_ball(int32_t man) const {
    const int32_t player = s.team().player(man);
    const PitchPlayer& p = s.around->on_pitch(player);
    const Walker& w = s.around->walker(player);
    if (!p.takes_part || along(he.place) > along(p.position)) return false;
    const ShotZones zones = zones_of(man);
    if (along(p.position) > pitch.penalty_area_x && !zones.in_range()) return false;
    const float ahead = std::fabs(he.place.x - p.position.x), aside = std::fabs(he.place.z - p.position.z);
    const bool farther = s.wishes[1] > 0 || his.skill(40);
    if (ahead > (farther ? 30.0f : 20.0f) || aside > (farther ? 35.0f : 25.0f) || aside + ahead > (farther ? 45.0f : 35.0f)) return false;
    if (along(p.position) - v.line.along(p.position.z) * he.up < -5.0f || !gains_by(man)) return false;
    const Vec3 step = s.around->expected(player);
    const float kmh = kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate);
    if ((kmh > 20.0f || w.pace == 4) && std::fabs(math::turn(he.attack, s.around->moves_to(player))) < 80.0f) return true;
    const bool runs = (w.work >= kFirstRun && w.work <= kLastRun) || w.work == kPassAndGo || w.work == kPassAndGoToo;
    return (runs && (kmh > 10.0f || w.pace == 4)) || (zones.straight_on() && zones.can_shoot());
  }
  // 0x14211B960
  bool may_still_get_it(int32_t player) const {
    const int32_t man = player % kShapeMen;
    const PitchPlayer& p = s.around->on_pitch(player);
    if (!p.takes_part || along(he.place) > along(p.position)) return false;
    const float ahead = std::fabs(he.place.x - p.position.x), aside = std::fabs(he.place.z - p.position.z);
    if (ahead > 30.0f || aside > 25.0f || aside + ahead > 30.0f || v.mates.to_him[static_cast<size_t>(man)].from_sight > 90.0f) return false;
    return !(along(p.position) - v.line.along(p.position.z) * he.up < -5.0f) && gains_by(man);
  }
  // 0x14211D120
  void look_for_run() {
    int32_t& target = image.through_to;
    if (target < kPlayersOnPitch && !may_still_get_it(target)) target = kNobodyInShape, image.through_clear = image.through_behind = false;
    Choice choice;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = s.team().player(n);
      if (player == he.player || !may_get_through_ball(n)) continue;
      float worth = v.worth[static_cast<size_t>(n)].all;
      if (player == target) worth += 0.2f;
      if (const int32_t work = s.around->walker(player).work; work == kPassAndGo || work == kPassAndGoToo) worth += 0.2f;
      choice.add(player, worth);
    }
    if (choice.count != 0) target = choice.best();
  }
  bool may_pass_through() const {   // 0x14211B7B0
    return image.through_to < kPlayersOnPitch && !v.zones.near_enough() && along(he.place) <= pitch.penalty_area_x - 3.0f && !attacking_third(pitch, he.up).holds(m.ball);
  }
  bool ends_pass_through() const { return image.through_to >= kPlayersOnPitch || v.zones.near_enough() || along(he.place) > pitch.penalty_area_x - 3.0f; }   // 0x14211A670
  // 0x14211C1A0
  void judge_through_ball() {
    const PitchPlayer& me = s.body();
    const float far = level(me.position, plus(me.position, static_cast<float>(whole(1.0f, rate)), me.velocity));
    image.through_clear = men_in_fan(s, others, {me.position, me.facing, far + 3.0f, 180.0f, 1.0f}, false, static_cast<float>(whole(0.5f, rate))).count == 0;
    if (image.through_to >= kPlayersOnPitch) return;
    const Vec3& there = s.around->place(image.through_to);
    image.through_behind = along(there) > he.up * v.line.along(there.z);
  }

  // The long ball.
  // 0x14211CBD0
  void look_for_tall_man() {
    const bool counts_room = s.team().instructions[1] == 1 || s.wishes[2] >= 1;
    Choice choice;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = s.team().player(n);
      const auto role = static_cast<int32_t>(s.around->shape().roles[static_cast<size_t>(n)]);
      if (player == he.player || !s.around->on_pitch(player).takes_part || role < 4 || role > 9 || v.mates.to_him[static_cast<size_t>(n)].from_attack > 60.0f) continue;
      const MateAbilities& mate = s.men[static_cast<size_t>(n)];
      const auto height = static_cast<float>(mate.height);
      const float tall = ramp(height, 180.0f, 195.0f) * 0.5f;
      float worth = 0.0f;
      if (counts_room) {
        static constexpr std::array<float, 6> kOfRole{0.1f, 0.6f, 0.5f, 1.0f, 1.2f, 1.0f};
        const auto room = static_cast<float>(static_cast<uint8_t>(static_cast<int32_t>(std::sqrt(s.around->pitch->near[static_cast<size_t>(player)][static_cast<size_t>(others)][0].distance_squared))));
        if (15.0f > room) continue;
        worth = ((kOfRole[static_cast<size_t>(role - 4)] + ramp(room, 3.0f, 20.0f)) + tall) + ramp(static_cast<float>(mate.speed), 70.0f, 99.0f) * 0.5f;
      } else {
        static constexpr std::array<float, 6> kOfRole{0.1f, 0.2f, 0.6f, 1.0f, 0.8f, 1.0f};
        // The last of them is the height once more, as if it were one of his abilities: everybody has all of it.
        worth = ((kOfRole[static_cast<size_t>(role - 4)] + tall) + ramp(static_cast<float>(mate.jump), 70.0f, 99.0f) * 0.2f) + ramp(height, 70.0f, 99.0f) * 0.2f;
      }
      choice.add(player, worth);
    }
    if (choice.count != 0) image.long_to = choice.best();
  }
  // 0x14211A570
  bool ends_long_ball() const {
    return near_goal() || he.up * m.ball.x > he.up * s.team().own_lines().middle || v.room().room < Room::little || image.long_to >= kPlayersOnPitch;
  }
  // 0x14211B1D0
  bool may_play_long() const {
    if (ends_long_ball()) return false;
    if (s.haste == 3 || s.long_passer == he.player || s.all_forward) return true;
    const bool far = his.skill(13), low = his.skill(17);   // two kinds of long passes (a guess)
    int32_t percent = 0;
    if (s.team().instructions[1] != 0) {
      percent = (low ? 10 : 0) + (far ? 10 : 0);
    } else {
      percent = v.room().room >= Room::plenty ? 80 : v.room().room >= Room::some ? 60 : 30;
      percent += (his.computer(6) ? 50 : 0) + (far ? 50 : 0) + (low ? 50 : 0) + std::clamp(s.wishes[2], 0, 2) * 20;
    }
    return wants(1600.0f, added(percent, his.lofted_pass, 29.0f, 10.0f));
  }

  // The ball to the other side.
  bool is_wide(float z) const { return !(pitch.half_width / 3.0f > std::fabs(z)); }
  // So near to him is the first of the others; nothing when there is none.
  std::optional<float> nearest_squared(int32_t player) const {
    const auto& near = s.around->pitch->near[static_cast<size_t>(player)][static_cast<size_t>(others)];
    return near[0].player < kPlayersOnPitch ? std::optional(near[0].distance_squared) : std::nullopt;
  }
  // 0x14211D2B0
  void look_across() {
    int32_t& target = image.side_to;
    if (!is_wide(he.place.z)) {
      target = kNobodyInShape;
      return;
    }
    if (s.side_settled) return;
    float side = -sign(he.place.z);
    if (s.wishes[2] < 1) {
      side = s.open_side == 1 ? sign(-he.up) : sign(he.up);
      if (s.open_side == 0 || sign(he.place.z) == side) {
        target = kNobodyInShape;
        return;
      }
    }
    if (target < kPlayersOnPitch) {
      const std::optional<float> near = nearest_squared(target);
      if (v.mates.is[static_cast<size_t>(target % kShapeMen)] != MateIs::free || !near || 100.0f > *near || !is_wide(s.around->place(target).z)) target = kNobodyInShape;
    }
    if (target < kPlayersOnPitch) return;
    const TeamLines& lines = s.team().own_lines();
    // The middle of his team's block. It is a place on the pitch, and compared as if it were a way forward: a fault of the original.
    const float middle = std::fabs(lines.front - lines.back) * 0.5f * he.up + lines.back;
    float outermost = 0.0f;
    for (int32_t n = 0; n < kShapeMen; ++n) {
      const int32_t player = s.team().player(n);
      if (player == he.player || s.to_goal_line[static_cast<size_t>(n)] > pitch.goal.line - (along(he.place) + 5.0f) || v.mates.is[static_cast<size_t>(n)] != MateIs::free) continue;
      const Vec3& there = s.around->place(player);
      const std::optional<float> near = nearest_squared(player);
      if (middle > along(there) || !near || 225.0f > *near || !(there.z * side > outermost * side)) continue;
      outermost = there.z, target = player;
    }
  }
  // 0x14211A700; 0x14211B870 is the opposite
  bool ends_side_change() const {
    if (image.side_to >= kPlayersOnPitch || he.along.x > pitch.penalty_area_x - 5.0f) return true;
    return is_ball_wide() && sign(s.around->place(image.side_to).z) == sign(m.ball.z);
  }
  bool is_ball_wide() const { return std::fabs(m.ball.z) > pitch.half_width / 3.0f; }

  // What the plan is now.
  void leave() {
    switch (image.plan) {
      case AttackPlan::basic: image.basic_route = Route::forwards; break;
      case AttackPlan::curve_shot: image.curve_route = Route::forwards; break;
      case AttackPlan::pass_through: image.through_to = kNobodyInShape, image.through_clear = image.through_behind = false; break;
      case AttackPlan::cross: image.cross_clear = false; break;
      case AttackPlan::long_ball: image.long_to = kNobodyInShape; break;
      case AttackPlan::side_change: image.side_to = kNobodyInShape; break;
      case AttackPlan::behind_line: image.behind_to = kNobodyInShape; break;
      default: break;
    }
    image.plan = AttackPlan::basic;
  }
  bool ends() const {
    switch (image.plan) {
      case AttackPlan::breakthrough:
      case AttackPlan::curve_shot: return !near_goal();
      case AttackPlan::middle_shot: return v.zones.can_shoot() || m.way_to_goal;
      case AttackPlan::pass_through: return ends_pass_through();
      case AttackPlan::cross: return ends_cross();
      case AttackPlan::long_ball: return ends_long_ball();
      case AttackPlan::side_change: return ends_side_change();
      case AttackPlan::pass_from_goal: return !gets_it_from_goal();
      case AttackPlan::behind_line: return image.behind_to >= kPlayersOnPitch;
      default: return false;
    }
  }
  bool may(AttackPlan plan) const {
    switch (plan) {
      case AttackPlan::breakthrough: return may_break_through();
      case AttackPlan::middle_shot: return may_shoot_from_far();
      case AttackPlan::curve_shot: return may_curve();
      case AttackPlan::pass_through: return may_pass_through();
      case AttackPlan::cross: return may_cross();
      case AttackPlan::long_ball: return may_play_long();
      case AttackPlan::side_change: return !ends_side_change();
      case AttackPlan::pass_from_goal: return gets_it_from_goal();
      case AttackPlan::behind_line: return image.behind_to < kPlayersOnPitch;
      default: return true;
    }
  }
  // 0x14211E2D0
  void choose() {
    if (s.team().part == 2 && s.restart_waits) {
      if (image.plan != AttackPlan::basic) leave();
      return;
    }
    image.behind_to = s.behind_line && s.runs_behind < kPlayersOnPitch && s.runs_behind != he.player ? s.runs_behind : kNobodyInShape;   // 0x14211CB90
    look_for_run();
    look_for_tall_man();
    look_across();
    if (image.plan != AttackPlan::basic && ends()) leave();
    if (image.plan == AttackPlan::basic) {
      for (const AttackPlan plan : {AttackPlan::behind_line, AttackPlan::pass_from_goal, AttackPlan::middle_shot, AttackPlan::curve_shot, AttackPlan::breakthrough, AttackPlan::pass_through, AttackPlan::cross, AttackPlan::long_ball, AttackPlan::side_change}) {
        if (!may(plan)) continue;
        image.plan = plan;
        break;
      }
    }
    if (image.plan == AttackPlan::pass_through) judge_through_ball();
    if (image.plan == AttackPlan::cross) image.cross_clear = cross_is_clear();
    image.mate = image.plan == AttackPlan::pass_through ? image.through_to : image.plan == AttackPlan::long_ball ? image.long_to : image.plan == AttackPlan::side_change ? image.side_to : image.plan == AttackPlan::behind_line ? image.behind_to : kNobodyInShape;
  }

  // The route.
  // More of his own team than of the others are out at his side, and nobody comes at him.
  bool side_is_open() const {
    const PitchZone middle = middle_lane(pitch);
    int32_t own = 0, theirs = 0;
    for (int32_t player = 0; player < kPlayersOnPitch; ++player) {
      const PitchPlayer& p = s.around->on_pitch(player);
      const Walker& w = s.around->walker(player);
      if (player == he.player || !p.takes_part || (w.action >= 15 && w.action <= 17) || w.stumbles || w.is_down || he.along.x > along(p.position) || sign(p.position.z) != sign(he.place.z) || middle.holds(p.position) ||
          pitch.penalty_area_half_width > std::fabs(p.position.z)) continue;
      ++(team_of(player) == he.side ? own : theirs);
    }
    if (theirs > own + 2) return false;
    const Surroundings& room = v.room();
    const auto other = static_cast<size_t>(others);
    for (int32_t n = 0; n < v.space.near_count[other]; ++n) {
      const PassWay::Near& near = v.space.near[other][static_cast<size_t>(n)];
      if (near.distance > room.circles[1] * room.circles[1]) break;
      if (std::fabs(math::turn(he.attack, room.others[static_cast<size_t>(near.player % kShapeMen)].way)) <= 60.0f) return false;
    }
    return room.within[1] < 2;
  }
  // 0x14211DC00
  Route basic_route() {
    const bool shoots = v.stage == AttackStage::before_goal;
    const float to_line = pitch.goal.line - along(he.place);
    const auto route = [&] {
      if (!(pitch.goal_area_half_width <= v.zones.metres && to_line > 7.0f)) return Route::to_goal;
      const float to_middle = direction(he.place, {he.place.x, 0.0f, 0.0f});
      if (image.basic_route == Route::forwards && pitch.penalty_area_x > to_line && std::fabs(math::turn(s.around->moves_to(he.player), to_middle)) < 40.0f) return Route::to_goal;
      if ((pitch.half_width > to_line && v.zones.straight_on()) || m.way_to_goal || shoots) return Route::to_goal;
      if (!m.way_forward && !middle_lane(pitch).holds(he.place) && !side_is_open()) {
        if (v.stage == AttackStage::near_goal) return Route::to_goal;
        return image.basic_route == Route::to_goal ? Route::to_goal : Route::to_side;
      }
      return image.basic_route == Route::to_goal ? Route::to_goal : Route::forwards;
    }();
    return image.basic_route = route;
  }
  Route route() {
    switch (image.plan) {
      case AttackPlan::basic: return basic_route();
      case AttackPlan::curve_shot:   // 0x14211E0F0
        if (m.way_to_goal || he.along.x > pitch.goal.line * 0.5f) image.curve_route = Route::to_goal;
        return image.curve_route;
      case AttackPlan::pass_through: return m.way_to_goal || near_goal() || v.room().within[1] != 0 ? Route::to_goal : Route::forwards;   // 0x14211E160
      case AttackPlan::cross: return Route::to_goal_line;
      case AttackPlan::long_ball: return image.long_to < kPlayersOnPitch ? Route::to_mate : Route::forwards;
      case AttackPlan::side_change: return image.side_to < kPlayersOnPitch ? Route::to_mate : Route::forwards;
      case AttackPlan::behind_line: return Route::forwards;
      default: return Route::to_goal;
    }
  }
  // 0x14211E210
  void follow() {
    const Route next = route();
    ++image.frames;
    if (next == image.route) return;
    image.began = he.place, image.before = image.route, image.route = next, image.frames = 0;
  }

  // Where it leads.
  // A place beside the goal, the farther out the farther he is, so that he comes before it with his better foot. 0x14211C610
  Vec3 before_goal() const {
    const Vec3& p = he.place;
    const float aside = std::fabs(p.z), half = pitch.goal.half_width;
    const Vec3 post{he.up * pitch.goal.line, 0.0f, half * sign(p.z)};
    const float off = aside <= half ? 0.0f : std::fabs(math::turn(math::wrapped_degrees(he.attack + 180.0f), direction(post, p)));
    const float near = ramp(along(p), pitch.goal.line * 0.5f, pitch.penalty_area_x - 5.0f);
    const float far = level(p, m.goal), round = std::min(((ramp(off, 0.0f, 40.0f) * 6.0f + ramp(aside, half, pitch.penalty_area_half_width) * 10.0f) + half) * near, far * 0.8f);
    if (!(round > 0.0f) || round > far) return m.goal;
    // The two points where a way from him touches the circle round the middle of the goal. 0x140A902D0
    std::array<Vec3, 2> touches{p, p};
    if (far != round) {
      const float half_angle = math::rough_atan2(std::sqrt(far * far - round * round), round) * kDegrees, to_him = direction(m.goal, p);
      touches = {m.goal, m.goal};
      go(touches[0], math::wrapped_degrees(to_him - half_angle), round);
      go(touches[1], math::wrapped_degrees(to_him + half_angle), round);
    }
    const float first = direction(m.goal, touches[sign(p.z) == sign(-he.up)]);
    const float second = direction(m.goal, touches[!his.left_footed]);
    Vec3 place = m.goal;
    go(place, math::wrapped_degrees(first + math::turn(first, second) * (off >= 15.0f ? 0.0f : off <= 0.0f ? 1.0f : (off - 15.0f) / -15.0f)), round);
    return place;
  }
  // On the way from a to b he turns towards c; the smaller `bend`, the later. 0x14211C380
  float bends(const Vec3& a, const Vec3& b, const Vec3& c, float bend) const {
    float share = std::clamp(foot_share(a, b, he.place).value_or(0.0f), 0.0f, 2.0f);
    const Vec3 at{a.x + (b.x - a.x) * share, a.y + (b.y - a.y) * share, a.z + (b.z - a.z) * share};
    const float whole_way = level_squared(b, a);
    if (whole_way > level_squared(at, b)) {
      share = std::sqrt(level_squared(at, a)) / std::sqrt(whole_way);
      if (share > 1.0f) share = 1.0f - (share - 1.0f);
    }
    const float e = std::max(bend, 0.0f), on = power(1.0f - power(std::fabs(1.0f - share), 1.0f / e), e);
    return direction(at, {(c.x - b.x) * on + b.x, (c.y - b.y) * on + b.y, (c.z - b.z) * on + b.z});
  }
  // 0x14211E650
  void lead() {
    const Vec3& p = he.place;
    const float last = (pitch.goal.line - 2.0f) * he.up, third = pitch.goal.line / 3.0f * he.up;
    const Vec3 goal_line{last, 0.0f, 0.0f};
    Vec3 a, b, c = goal_line;
    float bend = 0.0f;
    image.aim = goal_line;
    const auto to = [&](const Vec3& aim) { image.aim = c = aim, b = {aim.x, 0.0f, p.z}; };
    switch (image.route) {
      case Route::to_goal:
      case Route::to_goal_too: a = {0.0f, 0.0f, p.z}, to(before_goal()); break;
      case Route::forwards: a = {last - third, 0.0f, p.z}, b = {last, 0.0f, p.z}, bend = ramp(std::fabs(p.z), pitch.goal_area_half_width, pitch.half_width) * 2.0f; break;
      case Route::to_side:
        image.aim = c = {he.up * 20.0f + p.x, 0.0f, 0.0f};
        a = {p.x, 0.0f, sign(p.z) * pitch.half_width}, b = {(c.x - p.x) * 0.1f + p.x, 0.0f, 0.0f}, bend = 2.0f;
        break;
      case Route::to_goal_line:
        a = {last - third, 0.0f, p.z}, b = {((pitch.goal.line - pitch.goal_area_x) * 0.5f + pitch.goal_area_x) * he.up, 0.0f, p.z};
        bend = image.plan == AttackPlan::cross && !image.cross_clear ? 2.0f : 0.3f;
        break;
      case Route::to_left_corner:
      case Route::to_right_corner: {
        const bool right = image.route == Route::to_right_corner;
        const PitchZone zone = corner_zone(pitch, he.up, right);
        to({zone.x, 0.0f, zone.z});
        a = {p.x, 0.0f, sign(right ? -he.up : he.up) * pitch.half_width}, b = {p.x, 0.0f, image.aim.z}, bend = 0.5f;
        break;
      }
      case Route::to_mate: a = p, to(image.mate < kPlayersOnPitch ? s.around->place(image.mate) : goal_line); break;
      default: break;
    }
    image.way = math::wrapped_degrees(bends(a, b, c, bend));
    if (!std::isfinite(image.way)) image.way = direction(p, goal_line);
  }

  // 0x14211D9C0
  void judge_dribble(std::optional<float> dribbles) {
    image.turn = dribbles ? std::fabs(math::turn(math::wrapped_degrees(*dribbles), image.way)) : 0.0f;
    image.turn_from_attack = dribbles ? std::fabs(math::turn(math::wrapped_degrees(*dribbles), he.attack)) : 0.0f;
    const std::array<int32_t, 3>& within = v.room().within;
    const bool has = m.has_ball;
    const float off = image.turn;
    bool blocked = v.pressed;
    switch (v.stage) {
      case AttackStage::keeps_ball: blocked |= off > 30.0f; break;
      case AttackStage::near_goal: blocked |= within[1] != 0 && off > (has ? 90.0f : 120.0f); break;
      case AttackStage::before_goal: blocked |= has && ((within[0] != 0 && off > 120.0f) || (within[0] >= 2 && off > 90.0f)); break;
      default:
        blocked |= (within[2] != 0 && off > 120.0f) || (within[1] != 0 && off > (has ? 30.0f : 60.0f)) || within[0] != 0 || s.me().action == kLooksForPass || (he.along.x <= 0.0f && off > 30.0f);
    }
    image.blocked = blocked;
  }
  // 0x14211D710
  void judge_way() {
    const Fan fan{he.place, direction(he.place, image.aim), std::clamp(level(he.place, image.aim) / 3.0f, 6.0f, 15.0f), 60.0f, 1.0f};
    image.on_way = men_in_fan(s, others, fan, false, 0.0f).count;
    image.free = image.on_way < 2 && v.room().within[0] < 2 && s.me().action != kLooksForPass && !(image.plan == AttackPlan::middle_shot && v.zones.near_enough() && v.zones.straight_on());
  }
};
}  // namespace

PitchZone middle_lane(const PitchMeasures& pitch) { return {0.0f, 0.0f, pitch.goal.line + pitch.goal.line, (pitch.half_width + pitch.half_width) / 3.0f}; }
PitchZone attacking_third(const PitchMeasures& pitch, float up) {
  const float third = (pitch.goal.line + pitch.goal.line) / 3.0f;
  return {third * up, 0.0f, third, pitch.half_width + pitch.half_width};
}
PitchZone corner_zone(const PitchMeasures& pitch, float up, bool right) {
  const float length = pitch.goal.line - (pitch.penalty_area_x - 3.0f), width = pitch.half_width - (pitch.penalty_area_half_width - 3.0f);
  return {up * (pitch.goal.line - length * 0.5f), sign(right ? up : -up) * (pitch.half_width - width * 0.5f), length, width};
}

void renew_image(AttackImage& image, const HolderView& view, std::optional<float> dribbles) {
  Painter painter{image, view};
  painter.judge_dribble(dribbles);
  painter.choose();
  painter.follow();
  painter.lead();
  painter.judge_way();
}

}  // namespace pes::match
