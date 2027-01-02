#include "match/attack_chance.h"

#include <bit>
#include <cmath>
#include <cstdlib>

#include "match/ball_frame.h"
#include "match/pitch_lines.h"
#include "match/shape_helpers.h"
#include "match/team_memory.h"
#include "match/team_play.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using math::turn;

constexpr int32_t kAroundMidfield = 3;       // ShapeSight::ball_zone: the ball is between the last two rows of who defends; 4 is behind both

struct AttackChance : RunRules {
  AttackChance(const RunSight& sight, const AttackSight& more) : RunRules(sight), a(more), own(t.lines[i(t.side)]), theirs(t.lines[i(1 - t.side)]), seconds(static_cast<int32_t>(t.rate)) {}

  bool ahead(float x, float other, float metres) const { return forming::ahead_of(x, other, metres, up); }
  // The man whom most questions are about: who has the ball, who gets it, or who of the team is nearest to it.
  int32_t ball_man_or_nearest() const { return is_player(ball_man()) ? ball_man() : t.nearest_to_ball; }

  bool attacks() const;                      // 0x1405807D0
  bool too_early() const;                    // 0x140580A50
  bool faces_goal(int32_t player) const;     // 0x1405806C0
  bool outnumbers() const;                   // 0x140581610: the ball is through the midfield, and the others are far from it
  bool played_forward() const;               // 0x1405A4B90: a long pass through the midfield, straight forward
  bool last_row_torn() const;                // 0x140581370: the last row of the others is not where it should be
  bool holder_at_last_row() const;           // 0x140581770
  bool past_last_row() const;                // 0x140580EF0
  bool mates_before_him() const;             // 0x140581460
  bool before_goal() const;                  // 0x140581190
  bool few_before_ball() const;              // 0x140580C10
  bool told_to_go() const;                   // 0x1405A58B0
  bool is_good() const { return outnumbers() || played_forward() || last_row_torn() || holder_at_last_row() || past_last_row() || mates_before_him() || before_goal() || few_before_ball() || told_to_go(); }

  const AttackSight& a;
  const TeamLines &own, &theirs;
  const int32_t seconds;                     // frames of one
};

bool AttackChance::attacks() const {
  constexpr int32_t kOpenPlay = 1, kFreeKick = 2, kPutDown = 40;
  if (t.part != kOpenPlay && (t.restart_detail != kFreeKick || !is_player(w.at_ball) || w.walker(w.at_ball).action != kPutDown)) return false;
  if (!s.has_ball) return false;
  if (is_player(t.holder) || !is_player(t.receiver)) return true;
  const float x = w.place(t.receiver).x;
  return std::fabs(x - t.real_ball.x) <= 15.0f || up * x > up * t.real_ball.x;
}

bool AttackChance::too_early() const {
  if (t.since_kick_off < static_cast<uint32_t>(5 * seconds)) return true;
  const int32_t by = t.holder;
  if (is_player(by) && before.roles[i(by % kShapeMen)] == Role::none) return true;      // the goalkeeper; of an opponent the original asks whoever has his number here
  const bool far_up = up * t.real_ball.x >= 22.0f, bold = t.instructions[1] == 0;
  if (!(far_up && is_player(by)) && std::fabs(t.ball.x - theirs.back) > (bold ? 24.0f : 18.0f)) return true;
  return !far_up && !ahead(theirs.middle, t.ball.x, bold ? -10.0f : -5.0f);
}

bool AttackChance::faces_goal(int32_t player) const {
  const float his_up = player / kShapeMen == t.side ? up : -up;
  const PitchMeasures& pitch = t.pitch;
  const float way = std::fabs(t.ball.x) > pitch.penalty_area_x - 10.0f ? direction(t.ball, Vec3{his_up * pitch.goal.line, 0.0f, 0.0f}) : his_up > 0.0f ? 90.0f : 270.0f;
  return std::fabs(turn(w.on_pitch(player).facing, way)) <= 45.0f;
}

bool AttackChance::outnumbers() const {
  if (static_cast<uint32_t>(w.play_frames) > static_cast<uint32_t>(3 * seconds) || (s.their_ball_zone != 3 && s.their_ball_zone != 4)) return false;
  const int32_t by = ball_man_or_nearest();
  return is_player(by) && ball_up() >= 0.0f && w.kept->metres(by) + 30.0f <= w.kept->metres(w.kept->nearest(t.side == 0));
}

bool AttackChance::played_forward() const {
  constexpr int32_t kKick = 1, kTakesPass = 9;         // a kind of touch and one of actions (open)
  const int32_t by = ball_man_or_nearest();
  if (!is_player(by)) return false;
  const auto good = [&](const Vec3& from, const Vec3& to) { return level_squared(to, from) >= 49.0f && std::fabs(turn(w.up_way(), direction(from, to))) <= 50.0f; };
  const float wide = t.pitch.penalty_area_x - 5.0f;    // the original compares z with that measure of x
  if (s.their_ball_zone == 3 || s.their_ball_zone == 4) {
    if (std::fabs(t.ball.z) > wide || ball_up() < 0.0f) return false;
    const AttackSight::Touch& kick = a.touches[a.touches[0].player == by];
    return kick.kind == kKick && std::abs(m.frame - kick.frame) <= 2 * seconds && good(kick.place, t.ball);
  }
  if (w.walker(by).action != kTakesPass) return false;
  const int32_t whom = m.players[i(by)].kicks_to;
  if (!is_player(whom)) return false;
  const Vec3& to = w.place(whom);
  return ball_zone_of(t, to, before.seats[0], s.their_ball_zone) == kAroundMidfield && std::fabs(to.z) <= wide && up * to.x >= 0.0f && good(t.real_ball, to);
}

bool AttackChance::last_row_torn() const {
  if (std::fabs(theirs.back - -up * a.their_back) < 6.0f || a.their_midfield_home > 80.0f) return false;
  const int32_t by = ball_man_or_nearest();
  return is_player(by) && faces_goal(by);
}

bool AttackChance::holder_at_last_row() const {
  const PitchMeasures& pitch = t.pitch;
  const Vec3& ball = t.ball;
  const int32_t by = t.holder;
  if ((pitch.penalty_area_x - 7.5f > ball_up() && s.their_ball_zone != 3) || !is_player(by) || !faces_goal(by) || std::fabs(ball.x - theirs.back) > 9.0f) return false;
  const float way = std::fabs(ball.x) > pitch.penalty_area_x - 10.0f ? direction(ball, Vec3{up * pitch.goal.line, 0.0f, 0.0f}) : w.up_way();
  return !guarded(by, way, 140.0f, 3.0f, true) && !guarded(by, way, 110.0f, 5.0f, true) && ball_up() >= 0.0f;
}

bool AttackChance::past_last_row() const {
  const Vec3& ball = t.ball;
  const int32_t by = ball_man();
  if (!is_player(by) || (!is_player(t.holder) && w.kept->metres(by) + 60.0f > w.kept->metres(w.kept->nearest(t.side == 0)))) return false;
  if (ahead(theirs.back, ball.x, 1.0f)) return true;
  if (std::fabs(ball.x - theirs.back) > 8.0f || level_squared(w.place(by), ball) > 64.0f || w.side_within(1 - t.side, ball, 3.0f, 0) != 0) return false;
  if (t.pitch.penalty_area_x > std::fabs(ball.x) && std::fabs(turn(w.up_way(), w.on_pitch(by).facing)) > 100.0f) return false;
  return !guarded(by, w.up_way(), 160.0f, 6.0f, false) && !guarded(by, w.up_way(), 80.0f, 25.0f, false);
}

bool AttackChance::mates_before_him() const {
  const int32_t by = ball_man_or_nearest();
  if (!is_player(by) || !faces_goal(by) || !ahead(own.middle, t.ball.x, -3.0f) || guarded(by, w.up_way(), 120.0f, 3.0f, true)) return false;
  return w.count_in_fan(by / kShapeMen, w.place(by), w.up_way(), 90.0f, 25.0f, 0.0f, false) > guarded(by, w.up_way(), 90.0f, 25.0f, false);
}

bool AttackChance::before_goal() const {
  const Vec3& ball = t.ball;
  const float edge = t.pitch.penalty_area_x, far = std::fabs(ball.x);
  if (ball_up() < 0.0f || edge - 12.0f > far) return false;
  if (s.their_ball_zone != 3) {
    if (t.told(6) || !ahead(theirs.back, ball.x, -11.0f)) return false;
    if (edge - 8.0f > far && (!is_player(w.at_ball) || std::fabs(turn(w.up_way(), w.on_pitch(w.at_ball).facing)) > 100.0f)) return false;
  }
  return std::fabs(ball.z) <= 12.0f;
}

bool AttackChance::few_before_ball() const {
  const Vec3& ball = t.ball;
  const PitchMeasures& pitch = t.pitch;
  const int32_t by = w.at_ball;
  if (!is_player(by) || w.run_frames > w.frames(4.0f) || std::popcount(beside_ball_line(a.first_has_ball)) >= 4) return false;
  const auto& goal = w.kept->goal(up).along;
  const bool mine_has_it = by / kShapeMen == t.side;
  const bool foremost = mine_has_it ? rank(goal, by % kShapeMen) == 0 : ordered_others(goal)[0] == by;
  if (!foremost && !ahead(own.front, ball.x, -5.0f)) return false;
  if (std::fabs(ball.z) > pitch.penalty_area_half_width) return false;
  if (opponents_near(by, 3.0f) && std::fabs(turn(w.up_way(), w.on_pitch(by).facing)) > 100.0f) return false;
  if (ball_up() > pitch.penalty_area_x - 10.0f) return false;
  int men = 0;
  for (const int n : ordered(goal)) {
    if (n == kNone) break;
    if (mine_has_it && mine(n) == by) continue;
    if (up * his(n).x <= ball_up() && !ahead(own.front, his(n).x, -6.0f)) break;
    ++men;
  }
  return men <= 2;
}

bool AttackChance::told_to_go() const {
  return t.told(13) && static_cast<uint32_t>(w.play_frames) <= static_cast<uint32_t>(w.frames(4.0f)) && t.instructions[0] == 0 && t.attack_level >= 2 && ball_up() >= 0.0f && up * own.middle <= ball_up() &&
         ahead(w.their_line(), t.ball.x, -20.0f);
}

}  // namespace

int32_t chance_to_attack(const RunSight& sight, const AttackSight& more, int32_t& frames) {
  constexpr int32_t kStaysGood = 48;
  const AttackChance now(sight, more);
  if (!now.attacks()) {
    frames = 0;
    return 0;
  }
  const bool good = !now.too_early() && !now.t.secures_result && now.is_good();
  if (good) frames = kStaysGood;
  if (frames == 0) return 1;
  --frames;
  return 2;
}

}  // namespace pes::match
