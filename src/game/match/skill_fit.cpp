// Whether the movement of a skill move meets the ball: its row and column in the clip table, the directions it can lead to, the frames left out at its
// beginning and how much his speed may be changed for it.
#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/skill_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

// 0x1425EC850 to 0x1425EC88F: rows of the step-overs by how fast the ball is (four steps), for the one foot and the other; the second table for those that
// only one player has.
constexpr std::array<int16_t, 8> kStepOver = {1183, 1182, 1195, 1194, 1197, 1196, 1185, 1184}, kOwnStepOver = {1187, 1186, 1191, 1190, 1193, 1192, 1189, 1188};

float with_sign(float v, float size) { return v >= 0.0f ? size : -size; }
float at_most(float v, float size) { return std::fabs(v) <= size ? v : with_sign(v, size); }
float at_least(float v, float size) { return std::fabs(v) >= size ? v : with_sign(v, size); }

}  // namespace

SkillPace SkillRules::carried(int32_t trick, SkillPace at, float slack) const {
  if (at == SkillPace::turning || trick_row(trick, at) == kNoTrickRow) return at;
  const auto clip_at = [&](int32_t of) { return animation.choices.at(trick_row(trick, static_cast<SkillPace>(of)), column).clip; };
  if (const int32_t clip = clip_at(static_cast<int32_t>(at)); clip < 0 || !animation.info.ends.at(clip).derived) return at;
  for (int32_t of = static_cast<int32_t>(at); of > 0; --of) {
    const int32_t clip = clip_at(of);
    const Vec3 way = whole_way(animation, clip, false, 1.0f);   // his size does not count here, in the original either
    const int32_t end = anim::match_frames(animation.info.ends.at(clip).blend_out, 1.0f, rate());
    if (level(p.position, ball_in(end)) + slack > std::sqrt(way.z * way.z + way.x * way.x)) return static_cast<SkillPace>(of);
  }
  return SkillPace::standing;
}

int32_t SkillRules::scissors_row(int32_t trick, SkillPace at, size_t side) const {
  const auto& rows = trick >= 75 && trick <= 78 ? kOwnStepOver : kStepOver;
  const float kmh = ball_kmh();
  size_t step = kmh > 2.5f && at != SkillPace::standing ? kmh > 5.0f ? kmh > 11.0f ? 3 : 2 : 1 : 0;
  for (; step > 0; --step) {   // not one that carries him past the ball
    const int32_t clip = animation.choices.at(rows[side + 2 * step], 9).clip;
    const Vec3 way = whole_way(animation, clip, false, 1.0f);
    const int32_t end = anim::match_frames(animation.info.ends.at(clip).blend_out, 1.0f, rate());
    if (level(ball_in(end), ball_in(1)) > std::sqrt(way.z * way.z + way.x * way.x)) break;
  }
  return rows[side + 2 * step];
}

int32_t SkillRules::stepping_row(int32_t trick) const {
  constexpr std::array<int16_t, 6> kStepOverMen = {1199, 1198, 1207, 1206, 1203, 1203};   // the last pair is the same twice in the original too
  constexpr std::array<int16_t, 8> kOthers = {1201, 1200, 1211, 1210, 1209, 1208, 1205, 1204};
  const size_t other = trick == 70 ? 1 : 0;
  return listed(kStepOvers) ? kStepOverMen[2 * static_cast<size_t>(random.below(3)) + other] : kOthers[2 * static_cast<size_t>(random.below(4)) + other];
}

int32_t SkillRules::row_for(int32_t trick, SkillPace at) const {
  switch (trick) {
    case 22: case 23:
      if (at == SkillPace::turning && view.column >= 3 && view.column <= 14) return kNoTrickRow;
      return has(Skill::StepOnSkillControl) ? 1131 : trick_row(trick, at);
    case 53: case 54: case 73: case 74: case 75: case 76: case 77: case 78: return at == SkillPace::turning ? trick_row(trick, at) : scissors_row(trick, at, one_of(trick, {54, 74, 76, 78}) ? 1 : 0);
    case 55: case 56: case 57: case 58:
      if (at != SkillPace::turning) {
        if (ball_kmh() <= 5.0f) at = SkillPace::standing;
        else if (at == SkillPace::standing) at = SkillPace::running;
      }
      return trick_row(trick, carried(trick, at, trick <= 56 ? 0.0f : 0.1f));
    case 69: case 70: return stepping_row(trick);
    default: return trick_row(trick, carried(trick, at, 0.1f));
  }
}

void SkillRules::aim_movement(int32_t trick, int32_t row) {
  const auto straight_on = [&] { column = 9, turn = 0.0f; };
  const auto diagonal = [&] { turn = at_least(at_most(turn, 50.625f), 39.375f); };
  switch (trick) {
    case 22: case 23:
      if (column >= 0 && column <= 3) column = 4, turn = std::max(-112.5f, turn);
      else if (column >= 14 && column <= 17) column = 13, turn = std::min(112.5f, turn);
      break;
    case 45: case 46: case 47: case 48: case 61: case 62:
      if (column == 2 || column == 3) column = 3, turn = at_most(turn, 112.5f);
      else if (column == 14 || column == 15) column = 14, turn = at_most(turn, 112.5f);
      break;
    case 53: case 54: case 73: case 74:
      if (has(Skill::ScissorsFeint)) speed = play_speed(trick);
      break;
    case 59: case 60: speed = play_speed(trick); break;
    case 67: case 68: {
      column = 9;
      const anim::Choice clip = animation.choices.at(row, column);
      const uint8_t part = animation.info.touches.at(clip.clip).part;
      if (!stands() || std::fabs(turn) >= 90.0f) turn = (clip.mirrored ? anim::mirrored_part(part) : part) == 6 ? 90.0f : -90.0f;
      break;
    }
    case 109: case 110: speed = play_speed(trick); [[fallthrough]];
    case 69: case 70: case 105: case 106: case 107: case 108: straight_on(); break;
    case 71: case 72: {
      if (has_clip(row, column) && !one_of(row, {1105, 1106, 1109, 1110})) break;
      const bool sprints = pace == SkillPace::sprinting;
      if ((column == 4 || column == 5) && sprints) column = 6, turn = column_angle(6);
      else if (column == 4) column = 5, turn = column_angle(5) - 11.25f;
      else if ((column == 12 || column == 13) && sprints) column = 11, turn = column_angle(11);
      else if (column == 13) column = 12, turn = column_angle(12) + 11.25f;
      break;
    }
    case 97: case 98:
      if (trick == 97 && (column == 13 || column == 14)) column = 12, diagonal();
      else if (trick == 98 && (column == 3 || column == 4)) column = 5, diagonal();
      else if (one_of(column, {5, 6, 11, 12})) diagonal();
      else if ((column == 7 || column == 10) && std::fabs(turn) > 22.5f) column = column == 10 ? 11 : 6, diagonal();
      else if (column >= 7 && column <= 10) turn = at_most(turn, 5.625f);
      else turn = at_least(at_most(turn, 95.625f), 84.375f);
      break;
    case 111: case 112:
      if (is_open_play_kick(s.action) && view.kick_technique == 11) turn = turn_between(p.facing, o.aim), column = turn_class(turn);
      break;
    case 149: case 150:
      if (column == 4 || column == 13) turn = at_most(turn, 90.0f);
      else if (column == 6 || column == 11) turn = at_least(turn, 45.0f);
      break;
    default: break;
  }
}

bool SkillRules::leaves_kick(int32_t trick) const {
  if (!out_of_kick(trick) || !is_open_play_kick(s.action)) return true;
  const auto cancels = animation.info.cancels.of(p.clip);
  if (cancels.empty() || anim::match_frames(cancels.front().frame, 1.0f, rate()) <= 0) return true;
  return view.touch - s.clip_frames >= frames_of(6.0f, rate());
}

bool SkillRules::ball_too_high(int32_t touch) const {
  const float later = level_squared(p.position, ball_in(touch / 2 + 1));
  for (int32_t in = 1; in <= touch / 2; ++in) {
    const Vec3 ball = ball_in(in);
    const int32_t part = body_part(ball.y, body());
    if (part > 2 && later > level_squared(p.position, ball) && (angle(p.facing, direction(p.position, ball)) < 45.0f || part > 4)) return true;
  }
  return false;
}

SkillRules::Skipped SkillRules::skipped_frames(int32_t trick, int32_t clip) const {
  const float v = static_cast<float>(view.tight_possession), ramp = v > 40.0f ? v < 100.0f ? (v - 40.0f) / 60.0f : 1.0f : 0.0f;
  const int32_t skilled = std::min(static_cast<int32_t>((ramp * ramp) * 4.0f), 2);
  Skipped can{0, frames(static_cast<float>((with_long_start(trick) ? 0 : 4) + skilled), 1.0f)};
  if (pace == SkillPace::sprinting) can.most = skilled;
  else if (pace == SkillPace::turning && touch_frame(p.clip) < frames(20, 1.0f)) can.most = frames(6, 1.0f);
  if (!out_of_kick(trick)) return can;
  can.most = 0;
  const int32_t present = touch_frame(p.clip);
  if (is_open_play_kick(s.action) && (view.kick_technique == 11 || (trick != 111 && trick != 112)) && present > s.clip_frames) {
    const int32_t touch = touch_frame(clip);
    can.most = std::max(0, touch - (present - s.clip_frames) - 1);
    if (touch - can.most < 3) can.most = touch - 3;
  }
  return can;
}

float skill_touch_facing(const anim::AnimationData& animation, int32_t trick, SkillPace pace, int32_t clip, bool mirrored, float turn, float facing) {
  bool any_side = false;
  if (is_scissors(trick)) {
    if (pace == SkillPace::turning) return facing;
    any_side = pace == SkillPace::standing;
  } else if (trick == 59 || trick == 60) {
    if (pace != SkillPace::standing) return facing;
  } else if (trick >= 133 && trick <= 142) {
    return facing;
  } else {
    any_side = (trick >= 67 && trick <= 70) || (trick >= 107 && trick <= 110);
  }
  const float to = rest_of_turn(static_cast<float>(animation.info.turns.at(clip).angle) * (mirrored ? -1.0f : 1.0f), turn, any_side) + facing;
  return to > 360.0f ? to - 360.0f : to < -360.0f ? to + 360.0f : to;
}

ReachResult SkillRules::fits(int32_t trick, anim::Choice clip, const Vec3& ball, float facing, int32_t in) const {
  const PitchMeasures& pitch = s.match.pitch;
  const bool in_area = std::fabs(ball.x) > pitch.penalty_area_x - kBallRadius && pitch.penalty_area_half_width + kBallRadius > std::fabs(ball.z);
  if (s.match.phase != 1 && s.match.restart == 3 && in_area) return {.reason = kSkillUntried};   // a goal kick has to leave the area first (probable)
  const float touch = static_cast<float>(touch_frame(clip.clip)), beside = ball_from_body(animation, clip.clip, clip.mirrored, 0, body()).x;
  const float own = std::fabs(kmh_from((ball_from_start(animation, clip.clip, clip.mirrored, 0, body()).x - beside) / touch, rate()));  // to the side, of the clip itself
  const bool stood = stands(), mine = owns_ball(), wide = column < 4 || column > 13, bent = column < 6 || column > 11;
  float sides = s.kmh < 5.0f ? std::max(8.0f, own + 5.5f) : own + 5.5f, faster = 7.0f, backwards = 7.0f, slower = 10.0f;
  float more_left = 0, more_right = 0;
  switch (trick) {
    case 22: case 23: sides = backwards = 8.0f; break;
    case 45: case 46: case 47: case 48: case 61: case 62: case 123: case 124: case 125: case 126: sides = 7.0f; break;
    case 49: case 50: case 71: case 72: case 93: case 94: case 103: case 104: case 107: case 108: case 109: case 110:
      if (mine) sides = 10.0f, backwards = stood ? 12.0f : 7.0f;
      else sides = stood ? 9.0f : 4.0f, faster = 2.0f, slower = 7.0f;
      break;
    case 53: case 54: case 55: case 56: case 57: case 58: case 73: case 74: case 75: case 76: case 77: case 78: case 145: case 146:
      if (s.action == 18) sides = 12.0f, faster = wide ? 14.0f : 11.0f;
      if (stood) faster = 8.0f;
      else if (s.kmh > 22.0f) faster = (s.kmh < 28.0f ? (s.kmh - 28.0f) / -6.0f : 0.0f) * faster + 1.0f;
      backwards = faster;
      break;
    case 59: case 60: {
      const float kmh = kmh_from(beside / touch, rate());
      (kmh <= 0.0f ? more_right : more_left) = std::fabs(kmh);
      break;
    }
    case 63: case 64: case 129: case 130: case 131: case 132:
      faster = mine ? 5.0f : 4.0f;
      if (!mine) sides = std::min(6.0f, sides);
      if (wide) sides += 2.0f;
      backwards = faster;
      break;
    case 67: case 68:
      if (mine) sides = 13.0f;
      backwards = 12.0f;
      break;
    case 69: case 70: case 89: case 90: faster = backwards = 7.5f; break;
    case 95: case 96: case 97: case 98: case 99: case 100: case 105: case 106: sides = bent ? 7.0f : 6.0f, backwards = 13.0f; break;
    case 101: case 102: sides = own + 8.0f; break;
    default:
      if (bent) sides += 2.0f;
      if (trick == 133 || trick == 135) more_right = 2.0f;
      if (trick == 134 || trick == 136) more_left = 2.0f;
  }
  if (one_of(clip.clip, {936, 938, 988})) faster = std::max(12.0f, faster);
  if (clip.clip == 971) sides = std::max(12.0f, sides), faster = std::max(9.0f, faster), more_left = more_right = 0.0f;
  const bool turning = pace == SkillPace::turning;
  if (turning || (!stood && s.action == 5)) faster = backwards = 7.0f;

  BallReach reach;
  reach.clip = clip.clip, reach.mirrored = clip.mirrored, reach.ball = ball, reach.frames = in, reach.play_speed = speed;
  reach.turn = math::turn(p.facing, math::wrapped_degrees(facing));
  reach.faster = faster, reach.backwards = backwards, reach.slower = slower, reach.to_left = sides + more_left, reach.to_right = sides + more_right, reach.sideways_slower = sides;
  if (turning) {
    reach.faster = reach.backwards = reach.slower = reach.to_left = reach.to_right = 6.0f, reach.sideways_slower = 8.0f;
    reach.along_way = true;
  }
  return reach_ball(reach, {p.position, p.facing, p.position - p.position_before - view.glide_extra.value_or(Vec3{}), body(), rate()}, animation);
}

SkillDecision SkillRules::decide() {
  SkillDecision d;
  const auto none = [&](int32_t reason) { return d.reason = reason, d.play_speed = speed, d; };
  const auto ball_side = [&] { return facing_to(direction(ball_in(1), ball_in(2))); };
  speed = play_speed(o.number), pace = present_pace();
  const int32_t soon = o.touch > 0 ? o.touch - o.skip_least : frames(o.number == 12 && !o.undirected ? 28 : 20, speed);
  if (level_squared(p.position, ball_in(soon + 1)) > 16.0f) return none(kSkillNotNow);

  turn = math::turn(p.facing, o.aim), column = turn_class(turn);
  if (o.number == 26 || one_of(o.number, {91, 92, 127, 128})) {     // straight back with the sole
    const bool able = view.number == kDragsBack || view.number == kDragsBackToo || special() || (view.trickster && has(Skill::Sombrero) && has(Skill::NoLookPass));
    const bool back = able && stands() && std::fabs(turn) > 112.5f;
    column = back ? 17 : 9, turn = back ? 180.0f : 0.0f;
  } else if (o.number == 38) {
    column = 17, turn = 180.0f;
  }

  draw_combination();
  const int32_t asked = o.number;
  int32_t trick = trick_for();
  if (trick == 101 || trick == 102) pace = kmh_from(math::turned(p.position - p.position_before, p.facing * -1.0f).z, rate()) > 5.0f ? SkillPace::running : SkillPace::standing;
  if (!possible(trick)) return none(kSkillNotNow);
  if (trick == kNoTrick) return none(kSkillNoClip);
  if (is_scissors(trick) || trick == 145 || trick == 146) {
    if (pace == SkillPace::turning) {
      column = view.column;
      const float side = ball_side();
      if (std::fabs(side) > 22.5f && !same_side(side, column_angle(column))) column = turn_class(side);
    } else {
      column = 9, turn = stands() ? 0.0f : ball_side();
      if (trick >= 55 && trick <= 58) pace = ball_kmh() > 5.0f ? SkillPace::running : SkillPace::standing;
      else if (ball_kmh() <= 2.5f) pace = SkillPace::standing;
    }
    if (s.action == 18 && one_of(view.last_trick, {73, 74, 77, 78}) && view.step != 4) {
      d.goes_on = true;
      return none(kSkillFits);
    }
  }
  const int32_t row = row_for(trick, pace);
  if (row == kNoTrickRow) return none(kSkillNoClip);
  aim_movement(trick, row);
  if (!has_clip(row, column) || !leaves_kick(trick)) return none(kSkillNoClip);

  bool turned_over = false;
  if ((trick == 143 || trick == 144) && turn_between(p.facing, math::direction_degrees(p.position - p.position_before)) < 0.0f) {
    turned_over = true, column = 17 - column, trick = trick == 143 ? 144 : 143;
  }
  anim::Choice clip = animation.choices.at(row, column);
  clip.mirrored = clip.mirrored != turned_over;
  if (animation.info.ends.at(clip.clip).has_derivations) clip.clip = animation.personal.of_player(anim::PersonalClips::List::first, clip.clip, view.number);
  const int32_t touch = o.touch > 0 ? o.touch : touch_frame(clip.clip);
  if (!stands() && ball_too_high(touch)) return none(kSkillBlocked);

  Skipped can = o.skip_least != 0 || o.skip_most != 0 ? Skipped{o.skip_least, o.skip_most} : skipped_frames(trick, clip.clip);
  const bool out_of_steps = one_of(trick, {63, 64}) || (trick >= 97 && trick <= 100) || (trick >= 115 && trick <= 122) || (trick >= 129 && trick <= 132);
  if (view.constants.strict && out_of_steps && view.hand_over && s.action == 5) {
    if (const int32_t present = touch_frame(p.clip), played = s.clip_frames; present <= 0) {
      can = {0, static_cast<int32_t>(static_cast<float>(touch) * 0.2f)};
    } else {
      can.most = static_cast<int32_t>((static_cast<float>(played) / static_cast<float>(present)) * static_cast<float>(touch));
      if (view.frames_left > static_cast<int32_t>(rate() * 0.1f + 0.5f)) {
        if (played >= present - 4) return none(kSkillTooLate);
        can.least = std::max(0, can.most - 2);
      } else {
        can.least = view.hand_over->stands_still ? 0 : std::max(0, (can.most - 2) / 2);
      }
    }
  }
  d.reason = kSkillUntried;
  for (int32_t skipped = can.most, tried = 0; skipped >= can.least; --skipped) {
    const int32_t in = static_cast<int32_t>(static_cast<float>(touch - skipped) / speed + 0.5f);
    if (in < 1 || in == tried) continue;
    tried = in;
    const Vec3 ball = ball_in(in + 1);
    if (body_part(ball.y, body()) >= 2) {
      d.reason = kSkillBlocked;
      continue;
    }
    const float facing = skill_touch_facing(animation, trick, pace, clip.clip, clip.mirrored, turn, p.facing);
    const ReachResult r = fits(trick, clip, ball, facing, in);
    if (r.reason != kSkillUntried) d.reason = r.reason;
    if (!r.reaches) continue;
    d.choice = SkillChoice{trick, asked, turn, pace, row, column, skipped, math::wrapped_degrees(o.aim), clip.clip, clip.mirrored};
    break;
  }
  d.play_speed = speed;
  return d;
}

}  // namespace pes::match
