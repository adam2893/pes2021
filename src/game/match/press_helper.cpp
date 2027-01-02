#include "match/press_helper.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/holder_sight.h"
#include "match/marking_rules.h"
#include "match/match_board.h"
#include "match/shape_helpers.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using forming::ahead_of;
using math::turn;

namespace {

constexpr int32_t kKick = 10, kToHim = 53;                                 // a kind of action, and of work (the name is a guess)
constexpr int32_t kTold = 36;                                             // WalkMan::kind: the team names his place
constexpr int32_t kForwards = 2, kAnyRow = 3, kBestTier = 6;
constexpr int32_t kCoach = 13, kMarksHim = 14, kStaysOut = 15;              // advanced instructions, as in pass_lanes.cpp (guesses)

struct Helping : Marking {
  const PressSight& h;
  const CloserSight& c;
  const MarkerSight& now;
  const HelperMemory& kept;
  const TeamOrders& orders;
  const int32_t sent_before;                 // who had been sent in the frame before, 0 to 21
  const bool all;                            // all of them go forward
  const bool high;                           // the ball is over everybody's knees, or will be

  Helping(const PressSight& sight, MarkMemory& follows, const HelperMemory& memory, const TeamOrders& told)
      : Marking(sight.closer->marks(), follows), h(sight), c(*sight.closer), now(*sight.now), kept(memory), orders(told), sent_before(first_sent()), all(t.told(kCoach)),
        high(sight.peak_height > 1.5f || (t.ball_height > 0.0f ? t.ball_height : t.real_ball.y) > 1.5f) {}

  int32_t first_sent() const {
    const auto he = std::ranges::find(t.men, static_cast<int32_t>(Task::to_ball), &ShapeMan::task);
    return he == t.men.end() ? kNone : mine(static_cast<int>(he - t.men.begin()));
  }
  static int man(int32_t player) { return static_cast<int>(player % kShapeMen); }
  int32_t row_now(int n) const { return now.men[i(n)].row; }
  bool alone_now(int n) const { return (*h.markers)[i(n)].alone != 0; }
  bool busy(int32_t player) const { const int32_t action = w.walker(player).action; return lies_or_falls(action) || action == 20; }
  float squared(int32_t a, int32_t b) const { return w.pitch->distance_squared(a, b); }
  float bearing(int32_t a, int32_t b) const { return w.pitch->bearing[i(a)][i(b)]; }
  // Seen from `whom`, between the man who has been sent and this one.
  float apart(int32_t whom, int32_t sent, int32_t player) const { return std::fabs(turn(direction(place(whom), place(sent)), direction(place(whom), place(player)))); }
  bool early() const { return t.since_kick_off < 4 * static_cast<uint32_t>(t.rate) && now.flag_5320; }
  float speed(int32_t player) const {
    const Vec3 v = w.expected(player);
    return kmh_from(std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z), t.rate);
  }

  int32_t whom() const { return is_player(t.holder) ? t.holder : is_player(t.other_nearest) && !busy(t.other_nearest) ? t.other_nearest : kNone; }
  int32_t beside() const;
  bool near_line(int32_t whom) const;
  bool played_forward(int32_t whom) const;
  int32_t occasion(int32_t whom) const;
  bool close_enough(int32_t whom, int32_t sent) const;
  bool may_press(int32_t whom, int32_t sent, int32_t occasion) const;
  bool must_stay(int32_t player, int32_t occasion) const;
  bool is_over(int32_t helper) const;
  bool leaves_way(int32_t helper) const;
  bool is_urgent(int32_t whom) const;
  int32_t choose(int32_t whom, int32_t sent, int32_t occasion, bool urgent, int32_t& shuts) const;
};

// Somebody of this team who is beside the one with the ball already, and free. 0x1406324A0
int32_t Helping::beside() const {
  const int32_t with_ball = ball_man();
  if (!is_player(with_ball) || (high && is_player(h.first_at_ball))) return kNone;
  const auto& near = w.pitch->near[i(with_ball)][i(t.side)];
  const int32_t he = near[0].player == sent_before ? near[1].player : near[0].player;
  if (!is_player(he) || he == sent_before || c.helped(2) || alone_now(man(he))) return kNone;
  const bool kicks = w.walker(with_ball).action == kKick;
  if (row_now(man(he)) == 0 && !kicks) return kNone;
  const float metres = is_player(t.holder) ? level(place(he), t.ball) : w.kept->metres(he);
  return !busy(he) && (kicks ? 5.0f : 3.0f) > metres ? he : kNone;
}

// He is near the touch line, and somebody of this team is between him and it or behind his back. Without the instruction the original asks the opposite, whether he is five metres or more inside that width:
// probably a fault, kept. 0x140632850
bool Helping::near_line(int32_t whom) const {
  const Vec3& p = place(whom);
  const float aside_by = std::fabs(p.z), width = t.pitch.penalty_area_half_width;
  if (t.instructions[5] == 1 ? width > aside_by : aside_by > width - 5.0f) return false;
  if (!is_player(sent_before) || row_now(man(sent_before)) == kForwards) return false;
  const float aside = p.z > 0.0f ? 180.0f : 0.0f;
  for (int n = 0; n < kShapeMen; ++n)
    if (t.men[i(n)].on_pitch && (in_fan(place(mine(n)), p, aside, 100.0f, 10.0f, 0.0f) || in_fan(place(mine(n)), p, w.up_way(), 90.0f, 15.0f, 0.0f))) return true;
  return false;
}

// The others have just passed the ball forward. 0x140632320
bool Helping::played_forward(int32_t whom) const {
  constexpr int32_t kPass = 1;
  if (is_player(t.who_has_ball) || w.touch_kind != kPass || t.since_touch > 2 * static_cast<int32_t>(t.rate) || !is_player(s.touched_by)) return false;
  return std::fabs(turn(direction(place(s.touched_by), place(whom)), w.home_way())) <= 70.0f;
}

// 0x140632AE0
int32_t Helping::occasion(int32_t whom) const {
  if (is_player(beside())) return PressOccasion::beside_him;
  if (all) return PressOccasion::usual;
  if (near_line(whom)) return PressOccasion::at_touch_line;
  if (h.goes_in) return PressOccasion::goes_in;
  return played_forward(whom) ? PressOccasion::forward_pass : PressOccasion::usual;
}

// The first man is near, or stands where he holds him up. 0x140632C70
bool Helping::close_enough(int32_t whom, int32_t sent) const {
  const float metres = is_player(sent) ? std::sqrt(squared(whom, sent)) : 0.0f;
  if (metres < 2.5f) return true;
  if (metres > 14.0f) return false;
  float way = w.home_way();
  if (c.closed_side == 0) way = up > 0.0f ? 180.0f : 0.0f;
  else if (c.closed_side == 1) way = up > 0.0f ? 0.0f : 180.0f;
  else if (400.0f > w.kept->goal_squared(whom, -up)) way = w.kept->to_goal(whom, -up);
  return in_fan(place(sent), place(whom), way, 140.0f, 11.0f, 0.0f);
}

// 0x140632780
bool Helping::may_press(int32_t whom, int32_t sent, int32_t occasion) const {
  if (t.ball_height > 1.5f || is_player(h.first_at_ball)) return false;
  if (now.presses || all || now.attack_level >= 3 || occasion == PressOccasion::beside_him || close_enough(whom, sent)) return true;
  return std::fabs(turn(w.on_pitch(whom).facing, w.up_way())) <= 60.0f;
}

// He cannot leave the opponent whom he looks after. 0x140633350
bool Helping::must_stay(int32_t player, int32_t occasion) const {
  const int32_t follows = m.follows[i(man(player))];
  if (!is_player(follows) || all || occasion == PressOccasion::beside_him || occasion == PressOccasion::goes_in) return false;
  const bool told = t.told(kMarksHim, follows);
  if (occasion == PressOccasion::forward_pass || occasion == PressOccasion::at_touch_line) return told || alone_now(man(player));
  if (told) return true;
  if (16.0f > level_squared(place(player), t.ball_soon)) return false;
  if (alone_now(man(player))) return true;
  const float line = t.own_lines().back, his_x = place(follows).x;
  if (!ahead_of(line, his_x, 6.0f, up)) return true;
  if (up * his_x > up * line + 20.0f || ahead_of(t.ball_soon.x, his_x, 10.0f, up)) return false;
  for (int n = 0; n < kShapeMen; ++n) {      // another one is there for him
    const int32_t other = mine(n);
    if (other == player || other == sent_before || !t.men[i(n)].on_pitch || h.shape->roles[i(n)] == Role::none || orders[i(n)].task != Task::none || busy(other)) continue;
    if (in_fan(place(other), place(follows), w.home_way(), 50.0f, std::fabs(line - his_x) + 5.0f, 0.0f)) return false;
  }
  return true;
}

// Whoever has helped so far stops with it. 0x140632E70
bool Helping::is_over(int32_t helper) const {
  const int he = man(helper);
  const int32_t why = kept.presses[i(he)];
  if (t.part != 1 || orders[i(he)].task != Task::presses || t.in_hands || whom() != kept.whom) return true;
  if (why == PressOccasion::beside_him && beside() != helper) return true;
  if (high ? is_player(h.first_at_ball) : is_player(h.first_at_ball) && sent_before != h.first_at_ball) return true;
  if (must_stay(helper, why)) return true;
  if (why == PressOccasion::beside_him && (!is_player(ball_man()) || level_squared(place(helper), place(ball_man())) >= 9.0f)) return true;
  if (is_player(kept.sent) && is_player(kept.whom)) {
    if (!is_player(t.holder) && level(place(kept.whom), t.ball) > level(place(kept.sent), t.ball)) return true;
    if ((why == PressOccasion::at_touch_line || why == PressOccasion::usual) && !now.presses) {
      if (!all && 45.0f > apart(kept.whom, kept.sent, helper)) return true;
      if (row_now(he) == 0) return true;
    }
  }
  const ManOrders::Entry& last = orders[i(he)].written[i(orders[i(he)].newest)];
  return static_cast<uint32_t>(last.until - last.since) > 2 * static_cast<uint32_t>(t.rate) && is_player(kept.sent) && squared(kept.sent, helper) > 25.0f;
}

// The way that he keeps closed while he presses does not matter any more, or he is out of it. 0x140633710
bool Helping::leaves_way(int32_t helper) const {
  const int32_t shuts = kept.shuts[i(man(helper))], from = kept.whom;
  if (!is_player(shuts) || !is_player(from)) return false;
  if (3.0f > std::sqrt(squared(helper, from))) return true;
  const float way = bearing(from, shuts);
  return 50.0f > std::fabs(turn(way, w.home_way())) || std::fabs(turn(way, bearing(from, helper))) > 55.0f;
}

// Without one of these nobody helps on no particular occasion.
bool Helping::is_urgent(int32_t whom) const {
  if (t.instructions[4] == 0 && up * t.ball_soon.x > 0.0f) return true;
  if (10.0f - t.pitch.penalty_area_x > up * t.ball.x && t.pitch.goal_area_half_width > std::fabs(t.ball.z)) return true;
  return now.presses || h.line_mode || all || t.told(kMarksHim, whom) || now.attack_level >= 3 || now.level / 100 == kBestTier || early();
}

// 0x140633940
int32_t Helping::choose(int32_t whom, int32_t sent, int32_t occasion, bool urgent, int32_t& shuts) const {
  const int32_t his_row = row_now(man(sent)), wanted = his_row == 1 || (his_row == kForwards && urgent) ? kForwards : his_row == 0 ? 1 : kAnyRow, tier = now.level / 100;
  const bool close = t.told(kMarksHim, whom) || (now.attack_level >= 3 && !c.helped(2));
  const bool pressed_long = now.presses && static_cast<uint32_t>(now.press_frames) > static_cast<uint32_t>(w.frames(5.0f));
  const Vec3& from = place(whom);
  if (all && up * from.x > up * w.their_line()) return kNone;
  bool rushes = all;
  for (const Neighbour& near : w.pitch->near[i(whom)][i(t.side)]) {
    const int32_t player = near.player;
    if (!is_player(player) || !t.men[i(man(player))].on_pitch || player == sent || (rushes && steered(man(player)))) continue;
    const int he = man(player);
    const Vec3& p = place(player);
    const bool present = player == kept.helper;
    if (busy(player) || h.shape->roles[i(he)] == Role::none || t.told(kStaysOut, player) || now.men[i(he)].kind == kTold) continue;
    rushes |= early();
    if (occasion == PressOccasion::at_touch_line) {
      if (tier == kBestTier || rushes || h.line_mode || row_now(he) != kForwards) {
        if (row_now(he) == 0) continue;
      } else if (!t.men[i(he)].switches_at_once && now.attack_level <= kForwards) {
        continue;
      }
    }
    const float metres = std::sqrt(near.distance_squared);
    float reach = (now.presses || rushes ? 22.0f : close ? 15.0f : h.line_mode ? 13.0f : 10.0f) + (present ? 3.0f : 0.0f);
    const bool catches = tier == kBestTier && !has_open_way(w, c.defenders->ball_in_tenth) && speed(whom) > 5.0f && angle(w.moves_to(whom), direction(from, p)) < 60.0f;
    if (metres > reach || (!rushes && !pressed_long && !ahead_of(from.x, p.x, 0.0f, up))) continue;
    if (now.attack_level >= 3) reach = std::max(12.0f, reach);
    else if (occasion != PressOccasion::at_touch_line) reach = tier == kBestTier || h.line_mode ? 12.0f : 6.0f;
    if ((metres > reach && !catches && !rushes && !pressed_long) || must_stay(player, occasion)) continue;

    const int32_t task = orders[i(he)].task;
    if (occasion == PressOccasion::usual) {
      if ((row_now(he) != wanted && !rushes) || row_now(he) == 0 || task == Task::guards_goal || (present ? 40.0f : 50.0f) > apart(whom, sent, player)) continue;
    } else if (occasion == PressOccasion::at_touch_line) {
      if (!present && 100.0f > apart(whom, sent, player)) continue;
      if (up * p.x - 10.0f > up * h.shape->places[i(he)].x + (present ? 5.0f : 0.0f)) continue;
    } else if (occasion == PressOccasion::forward_pass) {
      shuts = task == Task::marks ? m.follows[i(he)] : task == Task::shuts_out ? (*h.shuts_out)[i(he)] : kNone;
      const int32_t passer = s.touched_by;
      const bool passed = (w.touch_kind >= 1 && w.touch_kind <= 3) || w.touch_kind == 16;
      if (!is_player(shuts) && is_player(passer) && passer / kShapeMen != t.side && passed && 30.25f > squared(player, passer)) shuts = passer;
    }
    return player;
  }
  return kNone;
}

}  // namespace

void send_helper(const PressSight& sight, HelperMemory& memory, TeamOrders& orders) {
  constexpr int32_t kLeastTier = 3;          // row 5 of 0x142645A40, which has no values between its hundreds
  MarkMemory follows = *sight.marks;
  const Helping of(sight, follows, memory, orders);
  const ShapeSight& t = of.t;
  const int32_t frame = of.s.frame;
  if (of.now.level / 100 < kLeastTier || !marks_at_all(of.s)) return;
  const auto man = [](int32_t player) { return static_cast<size_t>(player % kShapeMen); };
  for (size_t n = 0; n < kShapeMen; ++n)
    if (!is_player(memory.helper) || n != man(memory.helper)) memory.presses[n] = PressOccasion::none;
  if (is_player(memory.helper)) {
    const size_t he = man(memory.helper);
    if (of.is_over(memory.helper)) {
      if (orders[he].task != Task::to_ball) orders[he].clear(frame);
      memory.shuts[he] = kNobodyInShape, memory.presses[he] = PressOccasion::none, memory.helper = kNobodyInShape;
    } else {
      orders[he].give(Task::presses, frame);
      if (of.leaves_way(memory.helper)) memory.shuts[he] = kNobodyInShape;
    }
  }
  const int32_t whom = memory.whom = of.whom();
  if (!is_player(whom)) return;
  const int32_t sent = memory.sent = sight.sent;
  if (t.part != 1 || t.in_hands) return;
  const int32_t why = of.occasion(whom);
  if ((why != PressOccasion::beside_him && !is_player(sent)) || !of.may_press(whom, sent, why) || of.high) return;
  if (is_player(sight.first_at_ball) && is_player(of.sent_before) && of.sent_before != sight.first_at_ball) return;
  const auto give = [&](size_t n, int32_t task) { orders[n].give(task, frame), memory.presses[n] = why; };
  if (why == PressOccasion::beside_him) {
    const int32_t he = of.beside();
    give(man(he), Task::presses), memory.helper = he;
  } else if (why == PressOccasion::goes_in) {
    for (size_t n = 0; n < kShapeMen; ++n)
      if (sight.given[n] == kToHim) give(n, kToHim);
  } else if (const bool urgent = of.is_urgent(whom); why != PressOccasion::usual || urgent) {
    int32_t shuts = kNobodyInShape;
    memory.helper = of.choose(whom, sent, why, urgent, shuts);
    if (!is_player(memory.helper)) return;
    give(man(memory.helper), Task::presses);
    if (is_player(shuts)) memory.shuts[man(memory.helper)] = shuts;
  }
}

}  // namespace pes::match
