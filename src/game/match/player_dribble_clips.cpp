// Which clip a step with the ball is taken from: the row of the clip table, by pace, foot, turn, the ball and opponents beside him.
#include <cmath>

#include "match/player_dribble_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using Rows = std::array<std::array<int32_t, 2>, 3>;  // by pace; the second for the other foot

// 0x1425EB970 to 0x1425EBAD0. The names say when a set is used.
constexpr Rows kStart = {{{794, 793}, {794, 793}, {812, 811}}}, kStartTurned = {{{796, 795}, {796, 795}, {816, 815}}}, kStartAcross = {{{798, 797}, {798, 797}, {818, 817}}};
constexpr Rows kStartFar = {{{806, 805}, {806, 805}, {806, 805}}}, kStartBeside = {{{800, 799}, {800, 799}, {800, 799}}};
constexpr Rows kFaster = {{{826, 825}, {839, 838}, {839, 838}}}, kFasterTurned = {{{830, 829}, {843, 842}, {843, 842}}}, kFasterAtOpponent = {{{1141, 1140}, {1141, 1140}, {1141, 1140}}};
constexpr Rows kStep = {{{851, 850}, {851, 850}, {897, 896}}}, kStepTurned = {{{865, 864}, {865, 864}, {899, 898}}};
constexpr Rows kStepAside = {{{863, 862}, {863, 862}, {897, 896}}};
constexpr Rows kStepBeside = {{{923, 922}, {923, 922}, {899, 898}}}, kStepBesideBack = {{{925, 924}, {925, 924}, {899, 898}}};
constexpr Rows kTouchBeside = {{{923, 922}, {923, 922}, {897, 896}}}, kTouchBesideBack = {{{925, 924}, {925, 924}, {897, 896}}};
constexpr Rows kTouch = {{{875, 874}, {875, 874}, {901, 900}}}, kTouchTurned = {{{877, 876}, {877, 876}, {903, 902}}};
constexpr Rows kTouchTwice = {{{871, 870}, {871, 870}, {893, 892}}}, kTouchTwiceTurned = {{{871, 870}, {871, 870}, {895, 894}}};
// Steps that differ in nothing but their look, and the ones for a ball that runs ahead and in front of the goal.
constexpr Rows kTouch2 = {{{853, 852}, {853, 852}, {897, 896}}}, kTouch3 = {{{855, 854}, {855, 854}, {897, 896}}};
constexpr Rows kTouchFast = {{{857, 856}, {857, 856}, {897, 896}}}, kTouchFast2 = {{{859, 858}, {859, 858}, {897, 896}}}, kTouchAtGoal = {{{861, 860}, {861, 860}, {897, 896}}};

int32_t row(const Rows& rows, int32_t pace, bool swapped) { return rows[static_cast<size_t>(pace)][swapped]; }
bool to_the_other_side(bool swapped, float turn, float least) { return !(swapped ? turn >= -least : turn <= least); }
}  // namespace

bool DribbleRules::swapped_for(int32_t turn_class, const Vec3& ball, Foot by) const {
  if (d.step == DribbleStep::step_14) return !p.mirrored;
  if (by == Foot::natural) return s.abilities.left_footed;
  const auto seen_from = [&](const Vec3& foot) { return math::turned(ball - foot, p.facing * -1.0f).x; };
  const float left = seen_from(s.around.left_foot), right = seen_from(s.around.right_foot);
  const float one_sided = math::ramp_down(static_cast<float>(s.abilities.weak_foot_use), 0.0f, 3.0f);
  if (by == Foot::near_ball) {   // the natural one unless the ball lies far to the other side
    static constexpr float kTurn[18] = {-180.0f, -157.5f, -135.0f, -112.5f, -90.0f, -67.5f, -45.0f, -22.5f, 0.0f, 0.0f, 22.5f, 45.0f, 67.5f, 90.0f, 112.5f, 135.0f, 157.5f, 180.0f};
    const Vec3 seen = from_body(ball);
    const float most = one_sided * 0.2f + 0.65f, turn = kTurn[turn_class];
    if (right < -0.03f && left < -0.03f && (seen.z < 0.2f || turn > 0.0f)) return false;
    if (right > 0.03f && left > 0.03f && (seen.z < 0.2f || turn < 0.0f)) return true;
    return s.abilities.left_footed ? -most <= seen.x : seen.x > most;
  }
  const float least = one_sided * 0.15f + 0.15f;
  if (right < -0.03f && left < -0.03f) return false;
  if (right > 0.03f && left > 0.03f) return true;
  const float off_right = std::fabs(right), off_left = std::fabs(left);
  if (s.abilities.left_footed) return off_left > least && off_left > off_right ? left >= 0.0f : true;
  if (off_right <= least || off_right <= off_left) return false;
  return !(right <= 0.0f);
}

bool DribbleRules::ahead_of_opponent(int32_t turn_class) const {
  const int32_t other = opponent(0.0f, 0.0f, 90.0f);
  if (other > 21) return false;
  const float ahead = static_cast<float>(clip_frames(10, d.play_speed));
  const MoveNeighbour& me = s.around.players[static_cast<size_t>(s.around.player)];
  const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
  const Vec3 mine{ahead * me.step.x + me.position.x, 0.0f, ahead * me.step.z + me.position.z}, his{ahead * him.step.x + him.position.x, 0.0f, ahead * him.step.z + him.position.z};
  if (level(mine, his) >= 2.5f) return false;
  return std::fabs(math::turn(math::wrapped_degrees(p.facing), direction(mine, his))) < 16.875f && turn_class >= 5 && turn_class <= 12;
}

// An opponent very close in front of him, and the step goes to the side away from him.
bool DribbleRules::shields_from_opponent(int32_t pace, int32_t turn_class, bool same_side) const {
  if (pace != 2) return false;
  const int32_t other = opponent(0.0f, 0.0f, 30.0f);
  if (other > 21) return false;
  const float ahead = static_cast<float>(clip_frames(20, d.play_speed));
  const MoveNeighbour& me = s.around.players[static_cast<size_t>(s.around.player)];
  const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
  const Vec3 mine{ahead * me.step.x + me.position.x, 0.0f, ahead * me.step.z + me.position.z}, his{ahead * him.step.x + him.position.x, 0.0f, ahead * him.step.z + him.position.z};
  if (!(level(mine, his) < 1.0f)) return false;
  if (turn_class >= 5 && turn_class <= 7) return !same_side || !p.mirrored;
  return turn_class >= 10 && turn_class <= 12 && (!same_side || p.mirrored);
}

int32_t DribbleRules::speeding_row(int32_t from, bool swapped, int32_t turn_class, float turn, bool from_side, bool at_opponent) const {
  if (at_opponent) return row(kFasterAtOpponent, from, swapped);
  if (from_side) return 837;
  int32_t clips = row(kFaster, from, swapped);
  if (ahead_kmh() > 8.0f && s.abilities.style == 1) clips = from == 0 ? 828 - swapped : from == 1 ? 841 - swapped : clips;
  if (!straight(turn_class)) return clips;
  return to_the_other_side(swapped, turn, 5.625f) ? row(kFasterTurned, from, swapped) : clips;
}

std::optional<int32_t> DribbleRules::beside_opponent(bool swapped) const {
  const int32_t other = opponent(1.75f, 22.5f, 180.0f);
  if (other > 21) return {};
  const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
  const float ahead = static_cast<float>(frames(6));
  const Vec3 step = s.mean_steps[0];
  const Vec3 mine{ahead * step.x + p.position.x, 0.0f, ahead * step.z + p.position.z}, his{ahead * him.step.x + him.position.x, 0.0f, ahead * him.step.z + him.position.z};
  const float side = math::turn(math::wrapped_degrees(p.facing), direction(mine, his));
  if (!(level(mine, his) < 1.25f) || !(swapped ? side < 0.0f : side > 0.0f)) return {};
  return static_cast<int32_t>(std::fabs(side));
}

int32_t DribbleRules::running_row(int32_t pace, bool swapped, int32_t turn_class, float turn, bool dodges) const {
  int32_t clips = row(kStep, pace, swapped);
  if (straight(turn_class) && to_the_other_side(swapped, turn, 5.625f)) clips = row(kStepTurned, pace, swapped);
  if (pace == 2 && s.around.kmh < 22.0f) clips = speeding_row(1, swapped, turn_class, turn, false, false);
  if (dodges) {
    const int32_t other = opponent(1.75f, 22.5f, 180.0f);
    if (other <= 21) {
      const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
      const float ahead = static_cast<float>(frames(6));
      const Vec3 step = s.mean_steps[0];
      const Vec3 mine{ahead * step.x + p.position.x, 0.0f, ahead * step.z + p.position.z}, his{ahead * him.step.x + him.position.x, 0.0f, ahead * him.step.z + him.position.z};
      const float side = math::turn(math::wrapped_degrees(p.facing), direction(mine, his)), wide = std::fabs(side);
      if (level(mine, his) < 1.25f) {
        const bool away = swapped ? side < 0.0f : side > 0.0f;
        if (away && (straight(turn_class) || turn_class == (swapped ? 7 : 10))) clips = row(wide > 135.0f && straight(turn_class) ? kStepBesideBack : kStepBeside, pace, swapped);
        else if ((swapped ? side > 0.0f : side < 0.0f) && wide > 45.0f && wide < 135.0f && (swapped ? turn_class == 6 || turn_class == 7 : turn_class == 10 || turn_class == 11)) clips = row(kStepAside, pace, swapped);
      }
    }
  }
  if ((turn_class >= 0 && turn_class <= 2) || (turn_class >= 15 && turn_class <= 17)) {   // almost back: steps of their own
    if (clips == 851 || clips == 897) return 839;
    if (clips == 850 || clips == 896) return 838;
    if (clips == 865 || clips == 899) return 843;
    if (clips == 864 || clips == 898) return 842;
  }
  return clips;
}

int32_t DribbleRules::touching_row(int32_t pace, bool swapped, int32_t touches, int32_t turn_class, float turn) const {
  const float kmh = ahead_kmh();
  int32_t clips;
  if (touches == 0) {
    clips = row(kTouch, pace, swapped);
  } else if (touches != 1) {
    clips = row(kTouchTwice, pace, swapped);
  } else if (pace == 2) {
    clips = kmh >= 22.0f ? row(kStep, 2, swapped) : speeding_row(1, swapped, turn_class, turn, false, false);
  } else {
    const int32_t draw = random.below(100);
    const bool runs_ahead = ball_kmh() > 20.0f && level(p.position, ball_in(static_cast<int32_t>(rate()) + 1)) < 5.5555558f;
    if (s.to_goal < 40.0f && std::fabs(math::turn(math::wrapped_degrees(p.facing), s.around.to_line)) < 45.0f && opponent(12.0f, 0.0f, 45.0f) <= 21) {
      clips = row(!runs_ahead ? kTouchAtGoal : draw >= 50 ? kTouchFast2 : kTouchFast, pace, swapped);
    } else {
      clips = row(runs_ahead ? kTouchFast : draw < 25 ? kStep : draw < 50 ? kTouch : draw < 75 ? kTouch2 : kTouch3, pace, swapped);
    }
  }
  if (straight(turn_class) && to_the_other_side(swapped, turn, 5.625f)) {
    if (touches == 0) clips = row(kTouchTurned, pace, swapped);
    else if (touches != 1) clips = row(kTouchTwiceTurned, pace, swapped);
    else clips = pace == 2 && kmh < 22.0f ? speeding_row(1, swapped, turn_class, turn, false, false) : row(kStepTurned, pace, swapped);
  }
  if (touches == 2) return clips;
  const auto beside = beside_opponent(swapped);
  if (!beside || !(straight(turn_class) || turn_class == (swapped ? 7 : 10))) return clips;
  return row(*beside >= 135 && straight(turn_class) ? kTouchBesideBack : kTouchBeside, pace, swapped);
}

int32_t DribbleRules::starting_row(int32_t pace, bool swapped, float turn, const Vec3& ball, bool long_touch) const {
  int32_t clips = row(kStart, pace, swapped);
  const bool alone = opponent(8.0f, 0.0f, 180.0f) > 21;
  if (pace >= 2 || !alone) {
    if (pace == 2 && s.abilities.style == 1) clips = 814 - swapped;
  } else {
    clips = 792 - swapped;
  }
  const float to_ball = math::turn(math::wrapped_degrees(p.facing), direction(p.position, ball)), distance = level(ball, p.position);
  const Vec3 seen = from_body(ball);
  const bool close = (seen.z < 0.6f && std::fabs(seen.x) < 0.25f) || std::fabs(to_ball) > 90.0f;
  bool beside = false;
  if (const int32_t other = opponent(1.5f, 0.0f, 135.0f); other <= 21) {
    const float side = math::turn(math::wrapped_degrees(p.facing), direction(p.position, s.around.players[static_cast<size_t>(other)].position));
    beside = swapped ? side < 0.0f : side > 0.0f;
  }
  const bool behind = distance > 0.6f && opponent(1.0f, 112.5f, 180.0f) <= 21;
  const int32_t soon = frames(10);
  const float height = ball_in(soon + 1).y;
  const float rise = kmh_from(ball_in(soon + 1).y - ball_in(soon).y, rate());
  if (!long_touch && !(rise <= -5.0f && height >= 0.2f)) {
    const float wide = std::fabs(turn);
    if (wide < 22.5f && close && pace < 2 && !(swapped ? turn > 0.0f : turn < 0.0f)) clips = row(kStartAcross, pace, swapped);
    else if (wide > 112.5f && !close && (swapped ? seen.x > 0.0f : seen.x < 0.0f)) clips = row(kStartAcross, pace, swapped);
    else if (wide < 22.5f && to_the_other_side(swapped, turn, 7.5f)) clips = row(kStartTurned, pace, swapped);
  } else if (std::fabs(turn) < 22.5f && to_the_other_side(swapped, turn, 7.5f)) {
    clips = row(kStartTurned, pace, swapped);
  }
  if (behind) clips = row(kStartFar, pace, swapped);
  return beside ? row(kStartBeside, pace, swapped) : clips;
}

DribbleRules::ClipSet DribbleRules::next_set(int32_t pace, float turn, bool same_side, std::optional<bool> swapped) const {
  ClipSet set{.row = 3045, .pace = pace};
  const int32_t column = turn_class(turn);
  set.swapped = swapped ? *swapped : swapped_for(column, ball_in(frames_to_touch(d.play_speed, 0, -1) + 1), Foot::natural);
  const float kmh = ahead_kmh();
  if (pace == 2 && (d.pace == 0 || d.pace == 1 || kmh < 22.0f)) {
    const bool at_opponent = ahead_of_opponent(column), beside = shields_from_opponent(pace, column, same_side);
    const int32_t from = d.pace == 1 ? kmh >= 14.75f : d.pace;
    set.row = speeding_row(from, set.swapped, column, turn, beside, at_opponent);
    set.series = beside ? DribbleSeries::from_side_speeding : from == 1 ? DribbleSeries::speeding_up_2 : DribbleSeries::speeding_up;
  }
  if (set.series == DribbleSeries::normal) set.row = straight(column) ? touching_row(pace, set.swapped, 1, column, turn) : running_row(pace, set.swapped, column, turn, true);
  return set;
}

DribbleRules::ClipSet DribbleRules::changed_set(int32_t pace, float turn, bool other_side) const {
  ClipSet set{.row = 3045, .series = d.series, .pace = pace};
  const int32_t column = turn_class(turn);
  const Vec3 ball = ball_in(frames_to_touch(d.play_speed, 0, -1) + 1);
  const bool swapped = set.swapped = other_side ? !d.swapped : d.swapped;
  const bool at_opponent = runs_at_opponent(pace, column);
  bool beside = false;
  if (pace == 2) {
    if (const int32_t other = opponent(0.0f, 0.0f, 30.0f); other <= 21) {
      // The original measures the distance after so many frames of either player's own speed.
      const float ahead = static_cast<float>(clip_frames(20, d.play_speed));
      const MoveNeighbour& me = s.around.players[static_cast<size_t>(s.around.player)];
      const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
      const Vec3 mine = plus(me.position, ahead, me.step), his = plus(him.position, ahead, him.step);
      if (level(mine, his) < 1.0f) beside = column >= 5 && column <= 7 ? !p.mirrored : column >= 10 && column <= 12 && p.mirrored;
    }
  }
  if (w.stops) {
    static constexpr Rows kHalt = {{{889, 888}, {889, 888}, {911, 910}}};
    set.series = DribbleSeries::halt;
    set.row = row(kHalt, d.pace == 1 ? ball_kmh() > 4.0f : d.pace, swapped);
    return set;
  }
  const auto close_steps = [&] {   // from a run back to the running steps
    set.series = DribbleSeries::normal, set.pace = 1;
    set.row = running_row(1, swapped, column, turn, false);
  };
  const auto speeding = [&](int32_t from, DribbleSeries at_side) {
    set.row = speeding_row(from, swapped, column, turn, beside, at_opponent);
    if (beside) set.series = at_side;
  };
  switch (d.series) {
    case DribbleSeries::start:
    case DribbleSeries::start_11:
      set.row = at_opponent ? 1139 - swapped : beside ? 819 : starting_row(pace, swapped, turn, ball, w.long_touch);
      if (pace == 2) set.series = beside ? DribbleSeries::from_side_start : DribbleSeries::start_fast;
      break;
    case DribbleSeries::start_fast:
    case DribbleSeries::start_12:
      set.row = starting_row(pace, swapped, turn, ball, w.long_touch);
      if ((d.next_pace == 1 && pace == 0) || (d.next_pace == 2 && pace == 1)) set.series = DribbleSeries::start;
      else if (at_opponent) set.row = 1139 - swapped;
      else if (beside) set.row = 819;
      break;
    case DribbleSeries::speeding_up:
    case DribbleSeries::speeding_up_2: {
      const bool slows = (d.next_pace == 1 && pace == 0) || (d.next_pace == 2 && pace == 1);
      if (slows) close_steps();
      else if (d.next_pace != 2 && pace == 1) return next_set(1, turn, true, swapped);
      else speeding(d.series == DribbleSeries::speeding_up ? 0 : 1, DribbleSeries::from_side_speeding);
      break;
    }
    case DribbleSeries::short_touches:
      if (pace == 2) set.series = DribbleSeries::speeding_up_2, speeding(1, DribbleSeries::from_side_speeding);
      else set.row = touching_row(pace, swapped, 2, column, turn);
      break;
    default: return next_set(pace, turn, true, swapped);
  }
  return set;
}

}  // namespace pes::match
