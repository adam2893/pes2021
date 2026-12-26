// A player who is about to take the ball changes his mind, or the ball comes to him in another way than he thought: another movement for the rest of the time.
#include <algorithm>
#include <cmath>

#include "match/player_trap.h"
#include "match/trap_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
// The leg of a clip's touch: 1 or 2, 0 for the rest of the body. 0x1406B0180
int32_t leg_of(const anim::AnimationData& animation, anim::Choice clip) {
  const int32_t part = animation.info.touches.at(clip.clip).part;
  if (one_of(clip.clip, {3650, 3964}) || part < 1 || part > 6) return 0;
  return (part <= 3) != clip.mirrored ? 1 : 2;
}
}  // namespace

bool TrapRules::allowed_again(const TrapChoice& c, anim::Choice clip) const {
  if (one_of(c.row, {2622, 2653}) || (c.row == 2628 && p.clip == 3613) || (c.row == 2630 && p.clip == 3614)) return false;
  if (one_of(clip.clip, {3559, 3580, 3587, 3597, 3871, 3872, 3873}) && one_of(p.clip, {3869, 3870})) return false;
  if (one_of(clip.clip, {3869, 3870}) && !one_of(p.clip, {3557, 3599, 3606}) && !is_trap_clip(p.clip, TrapClipFlag::stands)) return false;
  if (one_of(p.clip, {3495, 3613, 3614})) return false;
  // Not to the other side any more when he has begun to turn. 0x140850E50
  const float turns = turn_angle({p.clip, p.mirrored});
  if (s.clip_frames < anim::match_frames(animation.info.turns.at(p.clip).from, 1.0f, rate()) || std::fabs(turns) < 5.0f) return true;
  return angle(view.facing_before, p.facing) < 11.25f || turn_angle(clip) * turns >= 0.0f;
}

// What he has turned already has to agree with what the new clip has turned at the place where he comes into it. 0x140847520
bool TrapRules::turned_as_far(const TrapChoice& c, anim::Choice clip) const {
  const anim::BodyTurn turn = animation.info.turns.at(clip.clip);
  const int32_t from = anim::match_frames(turn.from, 1.0f, rate()), to = anim::match_frames(turn.to, 1.0f, rate());
  if (from >= c.skipped) return true;
  const float then = turn_angle(clip) / static_cast<float>(to - from) * static_cast<float>(std::min(c.skipped, to) - from);
  return angle(math::turn(math::wrapped_degrees(view.facing_before), p.facing), then) <= 45.0f;
}

TrapRules::Skips TrapRules::skips_again(const TrapChoice& c, anim::Choice clip) const {
  Skips out = skips(c, clip, 1.5f);
  const auto seconds = [&](int32_t of, size_t touch) { return static_cast<float>(animation.info.touches.at(of, touch).frame) / 30.0f; };
  const float rest = seconds(p.clip, static_cast<size_t>(view.touch)) - view.clip_seconds;
  const int32_t same = std::max(1 - static_cast<int32_t>((seconds(clip.clip, 0) - rest) * -60.0f), 0);  // as much of it as has passed already
  const int32_t now = leg_of(animation, {p.clip, p.mirrored}), then = leg_of(animation, clip);
  const bool other_leg = now != 0 && then != 0 && now != then;
  const int32_t earlier = other_leg || one_of(clip.clip, {1231, 1232}) ? 0 : static_cast<int32_t>(std::max(c.again->off - 22.5f, 0.0f) / 157.5f * 20.0f);
  out.first = std::max(out.first, std::max(same - earlier, 0)), out.last = std::max(out.last, same);
  return out;
}

// The choice he is in, with what he wants now.
TrapChoice TrapRules::fill_again(const TrapMemory& m, const TrapAround& around, float aim, float off, const Vec3& ball) const {
  const TrapOrder& order = around.order;
  TrapChoice c;
  c.kind = 0, c.row = m.row, c.column = m.column, c.mirrored = c.left = m.left != 0;
  c.pace = m.pace, c.pace_after = trap_pace(order.pace_after), c.asked_after = m.asked_after, c.runs_on = c.pace_after == 2;
  c.comes = m.comes, c.contact = m.contact, c.turn = m.turn, c.play_speed = m.play_speed, c.faster = play_speed_extra(), c.way_after = m.way_after, c.step = m.step;
  c.stops = around.next.manner == 1, c.settled = order.settled, c.steady = order.steady, c.aim = aim;
  c.again = TrapChoice::Again{.facing = m.facing, .off = off};
  c.ball_position = ball_position(frames(20.0f, 1.0f)), c.height = std::min(height_class(ball.y), 5), c.opponent = opponent(ball);
  look_at_ball(c);
  const float ball_from = wrapped_sum(s.match.ball_way, 180.0f);
  // The column is that of the turn from his front at the beginning; the turn itself counts from where he looks now.
  c.facing = m.facing, c.ball_side = math::turn(m.facing, ball_from), c.wanted_turn = math::turn(m.facing, aim);
  c.turn_through = turn_through(c, aim), c.column = column_of(c);
  c.facing = p.facing, c.ball_side = math::turn(p.facing, ball_from), c.wanted_turn = math::turn(p.facing, aim);
  adjust(c);
  return c;
}

std::optional<TrapChoice> TrapRules::choose_again(TrapMemory& m, const TrapAround& around, float aim, bool& missing) const {
  constexpr int32_t kStays = 0, kGoesOn = 1, kRuns = 2;
  const TrapOrder& order = around.order;
  const DribbleOrder& next = around.next;
  const int32_t played = s.clip_frames, jumps = anim::match_frames(animation.info.jumps.at(p.clip).from, 1.0f, rate());
  if (jumps != 0 && played >= jumps) return {};
  m.aim = aim;
  const int32_t touch_60 = anim::match_frames(animation.info.touches.at(p.clip).frame, 1.0f, 60.0f), wants = trap_pace(order.pace_after);
  const int32_t limit = std::min(frames(static_cast<float>(touch_60 - 4), 1.0f), m.height == 5 ? jumps + 2 : BallPath::kPoints);  // 0x1407982E0

  // What he wants otherwise now.
  bool starts = m.pace_after == kStays && played <= limit && next.speed > 0.0f, turns = false;
  bool changes = (m.pace_after <= kGoesOn && wants == kRuns) || (m.pace_after == kRuns && wants == kGoesOn) || (m.runs_on && wants == kGoesOn);
  const bool halts = m.pace_after != kStays && wants == kStays;
  const int32_t column_now = turn_class(math::turn(m.facing, aim));
  int32_t column = column_now;
  float off = 0;
  if (m.column != column_now) {
    off = std::fabs(math::turn(aim, m.aim_at_begin));
    turns = off >= 22.5f;
    if (!turns) column = m.column;
  }
  if (next.long_touch || order.kind == 3 || order.kind == 4) {
    missing = next.long_touch || !next.chases;
    return {};
  }
  if ((next.speed <= 0.0f && !halts && next.looks != 2) || !(turns || changes || starts || halts)) return {};
  const auto may_turn = [&] {
    if (static_cast<int32_t>(m.comes) == 5) return m.height == 1 && ((m.column < 8 && column_now < 8) || (m.column > 9 && column_now > 9));
    return !one_of(static_cast<int32_t>(m.comes), {3, 4, 6, 13, 14, 16, 17});
  };
  if (next.chases || !may_turn() || (!m.undecided && order.keeps)) return {};
  if (changes) m.runs_on = wants == kRuns ? m.runs_on || off < 22.5f : 0;
  if (played > limit) return {};

  const int32_t left = frames(static_cast<float>(touch_60), 1.0f) - std::min(limit, played);
  const Vec3 ball = ball_at(static_cast<int32_t>(static_cast<float>(left) / (play_speed_extra() + kUsualSpeed) + 0.5f) + 1);
  if (static_cast<int32_t>(m.comes) == 12 && changes && m.column == column && m.pace_after == kGoesOn && wants == kRuns) return {};
  TrapChoice c = fill_again(m, around, aim, off, ball);
  if (1.5f > std::fabs(c.wanted_turn - m.wanted_turn)) turns = false;
  if (m.pace_after == c.pace_after) changes = starts = false;
  if (!turns && !changes && !starts && !(halts && c.pace_after == kStays)) return {};
  const bool swings_over = m.pace_after != kStays && ((m.column <= 3 && c.column >= 14) || (m.column >= 14 && c.column <= 3));
  if (swings_over && played > frames(6.0f, 1.0f)) return {};

  const Search how{.sets = {true, true, true}, .any_side = true, .until_later = c.steady, .other_foot = !stretched(p.clip) || m.height <= 1};
  TrapFit fit;
  const auto found = [&] { return search(c, how, fit); };
  const auto later = [&] { return fit.verdict == TrapVerdict::later; };
  const auto look = [&] {
    if (found()) return true;
    if (later()) return false;
    const float turn = c.wanted_turn, through = c.turn_through, other_way = turn > 0.0f ? turn - 360.0f : turn + 360.0f;
    if (std::fabs(half_turn(turn - c.ball_side)) > 157.5f && std::fabs(math::turn(m.way_after, aim)) > std::fabs(math::turn(wrapped_sum(m.facing, other_way), aim))) {
      const int32_t was = c.column;
      if (std::fabs(std::fabs(half_turn(turn - c.ball_side)) - 180.0f) <= 45.0f)  // 0x140847170: straight away from the ball
        c.wanted_turn = c.turn_through = c.ball_side <= 0.0f ? c.ball_side + 180.0f : c.ball_side - 180.0f, c.column = column_of(c);
      if (found()) return true;
      if (starts && c.pace_after == kRuns) {
        c.pace_after = kGoesOn;
        if (found()) return true;
        c.pace_after = kRuns;
      }
      c.wanted_turn = turn, c.turn_through = through, c.column = was;
    }
    bool slower = starts && c.pace_after == kRuns, fits = false;
    if (starts && !slower) return false;
    if (!starts) {
      if (turns) {
        if ((m.pace_after == kStays || (m.pace_after == kGoesOn && off > 67.5f)) && c.pace_after == kGoesOn && m.comes != BallComes::slow) {
          c.pace_after = kStays;
          if (c.column == 0 || c.column == 1) c.wanted_turn = -135.0f, c.column = 2;
          else if (c.column == 16 || c.column == 17) c.wanted_turn = 135.0f, c.column = 15;
          fits = found();
        }
        slower = off > 30.0f && c.pace_after == kRuns;
      }
      slower = slower || (halts && m.pace_after == kRuns && c.pace_after == kStays);
    }
    if (!slower) return fits;
    c.pace_after = kGoesOn;
    return found();
  };
  if (!look()) return {};
  const anim::Choice clip = clip_of(c);
  return clip.clip == p.clip && clip.mirrored == p.mirrored ? std::nullopt : std::optional(c);
}

}  // namespace pes::match
