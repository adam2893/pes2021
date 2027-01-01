#include "match/mark_place.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/first_defender.h"
#include "match/marking_rules.h"
#include "match/pitch_lines.h"
#include "match/shape_helpers.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down;
using math::turn;

namespace {
constexpr int32_t kPassTouch = 3, kThrowsIn = 28, kKeeps = 7;                // kinds of the last touch, of action and of work
constexpr int32_t kPeriod = 4;                                              // the original thinks every man out in each fourth frame at the latest

// A number that goes with the level at which the computer plays, one for each hundred of it. 0x140A603C0
float by_level(const std::array<float, 7>& row, int32_t level) {
  const int32_t tier = level / 100, rest = level - 100 * tier;
  if (tier >= 6) return row[6];
  if (tier <= 0) return row[0];
  const float low = row[static_cast<size_t>(tier)], high = row[static_cast<size_t>(tier + 1)];
  return rest == 0 ? low : ((high - low) * (static_cast<float>(rest) / 100.0f * 100.0f)) / 100.0f + low;
}
constexpr std::array<float, 7> kFramesBetween{60, 40, 20, 12, 12, 0, 0}, kMetresMore{4, 3, 2, 1.5f, 1, 0, 0}, kMattersMost{30, 50, 85, 90, 95, 100, 100};

// 0 up to a, 1 from b to c, and 0 again from d on.
float hump(float v, float a, float b, float c, float d) { return v < b ? ramp(v, a, b) : ramp_down(v, c, d); }

struct Place {
  Vec3 at;
  float matters = 0;
  bool alone = false, cuts_off = false;
};

struct MarkPlace : Marking {
  MarkPlace(const MarkerSight& sight, MarkMemory& memory) : Marking(*sight.marks, memory), now(sight), goal{-up * t.pitch.goal.line, 0.0f, 0.0f}, with_ball(ball_man()) {
    measure_line();
    std::vector<Keyed> own;
    const KeptDistances::Goal& from = w.kept->goal(-up);
    for (int n = 0; n < kShapeMen; ++n) own.push_back({n, from.along[i(mine(n))]});
    sort_by_key(own);
    const auto there = [&](size_t n) { return from.along[i(mine(own[n].man))] < KeptDistances::kNowhere ? mine(own[n].man) : kNone; };
    second = there(1), third = there(2);
    soon_line = line_soon();
  }

  bool sees(int man, int opponent) const;
  Place place_of(int man, int opponent) const;
  void remember(MarkerMemory& it, int opponent, const Vec3& stood) const;
  void go_by_memory(MarkerMemory& it) const;

 private:
  float line_soon() const;
  bool about_to_kick(int32_t player) const {
    return (sends_ball(w.walker(player).action) && s.players[i(player)].played < s.players[i(player)].touch) || w.walker(player).work == kKeeps;
  }
  bool from_kick() const { return w.touch_kind == kPassTouch && (w.touch_detail == 4 || w.touch_detail == 5); }
  bool thrown_kind() const { return w.touch_kind == kPassTouch && (s.touch_64 == 3 || s.touch_64 == 4); }
  float off_goal(const Vec3& then) const { return angle(direction(t.ball, then), direction(t.ball, goal)); }
  float matters(int man, int opponent, int32_t frames, bool is_alone) const;
  float hold_line(int man) const;
  float along(int man, int opponent, const Vec3& then, float percent, bool before_line, float x) const;
  void aside(int man, int opponent, float percent, bool is_alone, float& x, float& z) const;
  Vec3 past_keeper(const Vec3& at) const;

  const MarkerSight& now;
  const Vec3 goal;                           // the own one
  const int32_t with_ball;                   // or who of the others goes for it; 255: nobody
  int32_t second = kNone, third = kNone;     // the men of this team from the own goal line on: the first one is the goalkeeper as a rule
  float soon_line = 0;                       // the offside line of this team in a moment, on the pitch
};

// 0x140625A70
float MarkPlace::line_soon() const {
  if (second == kNone) return limit_line();
  const float x = static_cast<float>(w.frames(0.2f)) * step(second).x + place(second).x;
  return up * limit_line() <= up * x ? limit_line() : x;
}

// 0x140625BF0
bool MarkPlace::sees(int man, int opponent) const {
  const Vec3 &own = place(mine(man)), &there = place(his(opponent));
  const float turned = std::fabs(turn(w.on_pitch(mine(man)).facing, direction(own, there)));
  if (!(now.men[i(man)].view < turned) || (level(own, there) < 2.5f && !(turned > 150.0f))) return true;
  return s.frame % static_cast<int32_t>(t.rate) != 0;
}

// How much somebody matters to the man who looks after him, 0 to 100. 0x1406216A0
float MarkPlace::matters(int man, int opponent, int32_t frames, bool is_alone) const {
  const int32_t p = his(opponent), me = mine(man), rate = static_cast<int32_t>(t.rate);
  const PitchMeasures& pitch = t.pitch;
  const Vec3& here = place(p);
  const Vec3 then = plus(here, static_cast<float>(frames), w.expected(p));
  const auto area = [&](const Vec3& at) { return pitch_area(pitch, at.x, at.z, static_cast<int>(up)); };
  if (s.last_restart == Restart::throw_in && is_player(s.takers[0]) && w.walker(s.takers[0]).action == kThrowsIn && (area(here) & kOtherPenaltyArea) != 0) return 100.0f;
  float v = danger(opponent) * 100.0f;
  const float metres = level(here, t.ball), ahead = up * here.x - up * limit_line();
  if (now.secures_result) v = v * 0.5f;
  if (t.told(13)) v = 100.0f;
  const uint32_t ball_area = area(t.ball);
  bool deep = (ball_area & kDeepWing) != 0 || ((ball_area & kMiddleWing) != 0 && is_alone) || ((ball_area & kOtherPenaltyArea) != 0 && std::fabs(turn(direction(t.ball, goal), their_way())) > 30.0f) ||
              thrown_kind() || from_kick();
  if (deep) {
    deep = pitch.penalty_area_half_width > std::fabs(then.z) && pitch.penalty_area_x - 15.0f > up * then.x;
    if (deep) v = 100.0f;
  }
  if (!(deep && t.told(11)) && is_player(t.secures_result ? t.holder : with_ball)) {
    const float aside = std::fabs(turn(w.on_pitch(with_ball).facing, direction(t.ball, then))), by_way = ramp_down(aside, 80.0f, 160.0f) * v, far = ramp(metres, 8.0f, 15.0f);
    if (v > by_way) v = v + ((by_way - v) * (far * 100.0f)) / 100.0f;
  }
  if (is_alone) {
    const bool kicks = is_player(with_ball) && about_to_kick(with_ball);
    const float share = kicks ? ramp_down(metres, 30.0f, 40.0f) * hump(ahead, -2.0f, 0.0f, 6.0f, 8.0f) : ramp_down(metres, 10.0f, 30.0f) * hump(ahead, -2.0f, 0.0f, 3.0f, 7.0f);
    const float fit = static_cast<float>(t.men[i(man)].condition) * 40.0f / 100.0f + 60.0f;
    v = std::max(v, (fit * (share * 100.0f - v)) / 100.0f + v);
  }
  if (now.presses) v = 100.0f;
  if (t.instructions[4] == 0 && !s.user_helps && t.attack_level >= 2) {
    if (w.play_frames < 5 * rate) {
      const auto& along = w.kept->goal(up).along;
      const auto nearer = std::count_if(along.begin() + kShapeMen * t.side, along.begin() + kShapeMen * (t.side + 1), [&](const float& other) { return other < along[i(me)] || (other == along[i(me)] && &other < &along[i(me)]); });
      if (nearer < 3) v = 100.0f;
    }
    if (t.since_kick_off < static_cast<uint32_t>(4 * rate)) v = 100.0f;
  }
  if (s.men[i(man)].plan_mark == opponent && v < 50.0f) v = 50.0f;
  if (t.told(14, p) && v < 100.0f) v = 100.0f;
  v = v + ((ramp(static_cast<float>(now.attack_level), 2.0f, 4.0f) * 100.0f) * (100.0f - v)) / 100.0f;
  if (now.set_on == p && v < 100.0f) v = 100.0f;
  if (t.told(12)) v = std::max(v, (is_alone ? 1.0f : hump(ahead, -2.0f, 0.0f, 15.0f, 17.0f)) * 100.0f);
  if (s.last_restart == Restart::throw_in) {
    const float deep_throw = ramp_down(t.restart_along, 2.0f - pitch.penalty_area_x, 13.0f - pitch.penalty_area_x), from_it = level({up * t.restart_along, 0.0f, t.restart_z}, here);
    v = std::max(v, deep_throw * 100.0f * ramp_down(from_it, 12.0f, 16.0f));
  } else if (s.last_restart == Restart::corner) {
    v = std::max(v, ramp_down(w.kept->metres(p), 18.0f, 35.0f) * 100.0f);
  } else if (s.last_restart == Restart::free_kick && !t.penalty_follows) {
    const float his_along = here.x * up, home = shape.places[i(man)].x, off = std::fabs(here.x - home);
    const float back = home * up > his_along && off > 0.0f ? off < 8.0f ? off * 0.125f : 1.0f : 0.0f;
    v = std::max(v, std::max(ramp_down(his_along, 10.0f - pitch.penalty_area_x, 20.0f - pitch.penalty_area_x), back) * 100.0f);
  }
  if ((s.last_restart & ~8) != 0 && now.others[i(opponent)].waited_for && v <= 80.0f) v = 80.0f;
  return std::min(std::min(v, by_level(kMattersMost, now.level)), 100.0f);
}

// The line behind which the defence stays, as x on the pitch. 0x140622A80
float MarkPlace::hold_line(int man) const {
  const PitchMeasures& pitch = t.pitch;
  const Vec3& ball = t.ball;
  const int32_t me = mine(man), whom = m.follows[i(man)], moment = w.frames(0.1f);
  const float ball_along = up * ball.x, last = defence().back, line_now = up * limit_line(), line_then = soon_line * up;
  const bool stays = t.told(11), goes = t.told(12), push = t.line_pushes, free_kick = s.last_restart == Restart::free_kick;
  const float mean = second == kNone ? t.own_lines().back : static_cast<float>(moment) * step(second).x + place(second).x;
  const float back = !stays && !push ? std::min(up * mean, last) : last;
  float x = (back - ((free_kick ? 0.0f : 4.0f) + (goes || stays || t.told(14, whom) ? 5.0f : 0.0f))) * up;

  // The man with the ball is near the line, and nobody stands in his way.
  bool runs_free = false;
  if (is_player(with_ball)) {
    const Vec3 then = soon(with_ball, moment);
    runs_free = up * then.x > line_now - 5.0f;
    if (runs_free)
      for (const Neighbour& he : w.pitch->near[i(with_ball)][i(t.side)]) {
        if (!is_player(he.player) || !t.men[i(he.player % kShapeMen)].on_pitch) continue;
        if (he.distance_squared > 36.0f) break;
        if (std::fabs(turn(direction(then, soon(he.player, moment)), their_way())) < 60.0f) {
          runs_free = false;
          break;
        }
      }
  }
  // The last man is not out of the play.
  bool calm = true;
  if (second != kNone && -pitch.penalty_area_x > line_now) {
    const int32_t action = w.walker(second).action;
    const MarkPlayer& he = s.players[i(second)];
    const bool busy_then = he.busy_until != 0 && he.busy_until > moment + he.played;
    calm = !(busy_then && (lies_or_falls(action) || (at_the_ball(action) && he.played > he.touch)));
  }
  const bool before = ball_along - 5.0f > up * line;
  if (before && calm && -pitch.penalty_area_x > up * x) {
    float more = 0.0f;
    if (is_player(with_ball)) {
      const bool kicks = !push && about_to_kick(with_ball);
      if (now.others[i(whom % kShapeMen)].steered && s.last_restart == Restart::throw_in) more = 8.0f;
      else if (stays) more = kicks ? runs_free ? 12.0f : 9.0f : 6.0f;
      else if (kicks) more = runs_free ? 8.0f : 5.0f;
      if (goes) more = more + 2.0f;
    }
    if (last - more > up * x) {
      const float low = -pitch.penalty_area_x - more, near_ball = ramp_down(ball_along, line_then + 15.0f + more, line_then + 30.0f + more) * 100.0f, between = last - more - low;
      const float there = (low <= last ? between * (100.0f - near_ball) : between * near_ball) / 100.0f + low;
      if (line_then > there || push || line_then > up * place(whom).x || there > up * place(me).x) x = up * there;
    }
  }
  if (t.restart_side != t.side && free_kick && last > up * x) x = up * last;
  if (before || (!runs_free && -pitch.penalty_mark_x > ball_along)) {
    const float middle = ramp_down(std::fabs(ball.z), pitch.goal_area_half_width + 5.0f, pitch.penalty_area_half_width + 5.0f);
    const float there = -pitch.penalty_mark_x - ((pitch.goal_area_x - pitch.penalty_mark_x) * (middle * 100.0f)) / 100.0f;
    if ((line_then > there || push) && there > up * x) x = up * there;
  }
  if (line_then <= ball_along && row(man) != 0) return x;
  const float behind = ramp(ball_along, -pitch.penalty_mark_x, 10.0f - pitch.penalty_area_x) * 5.0f;
  return up * x <= ball_along - behind ? x : ball.x - up * behind;
}

// How far forward he goes, as x on the pitch: `x` as far as his row lets him. 0x140625E00
float MarkPlace::along(int man, int opponent, const Vec3& then, float percent, bool before_line, float x) const {
  const PitchMeasures& pitch = t.pitch;
  const Vec3 &ball = t.ball, &own = place(mine(man)), &home = shape.places[i(man)];
  const int32_t his_row = row(man);
  const bool centre = role(man) == Role::centre_back, to_him = t.told(14, his(opponent)), stays = t.told(11), all = t.told(13), push = t.line_pushes, set_on_him = now.set_on == his(opponent);
  const float ball_along = up * ball.x, line_then = soon_line * up;
  float from = 0.0f, to = 0.0f;
  const auto towards = [&](float value, float base) { return ((value - base) * percent) / 100.0f + base; };
  const auto further = [&](float a, float b) { return up * a > up * b; };
  if (before_line) {
    from = hold_line(man);
    if (his_row == 2) {
      to = towards(x, home.x), from = towards(from, home.x);
    } else {
      // How far before its line the row lets him go.
      const float gap = ball_along - line_then, far = ramp(gap, 25.0f, 50.0f);
      float reach = far * 4.0f;
      if (centre) {
        float most = 1.5f;
        if (t.instructions[6] == 0) {
          const float counts = ramp(gap, 10.0f, 15.0f) * ramp_down(off_goal(then), 20.0f, 50.0f);
          most = (counts + counts) + 1.5f;
        }
        reach = ((ramp_down(level(own, then), 10.0f, 15.0f) * 100.0f) * most) / 100.0f + 0.0f;
      } else if (his_row == 0 || shape.screening == mine(man)) {
        if (sign(ball.z) == sign(home.z) && std::fabs(home.z) > pitch.penalty_area_half_width) reach = std::min(6.0f, reach);
        else if (t.instructions[6] != 0) reach = 3.0f;
        else reach = ramp_down(up * then.x - line_then, 2.0f, 5.0f) * ramp_down(off_goal(then), 40.0f, 90.0f) + 2.0f;
      }
      reach = std::min(t.told(12) ? 5.0f : 10.0f, reach);
      if (s.men[i(man)].plan_mark < kShapeMen) reach = 15.0f;
      if (now.presses && his_row != 0 && ball_along > up * own.x + 2.0f) {
        float pressed = ramp(static_cast<float>(now.press_frames), static_cast<float>(w.frames(4.0f)), static_cast<float>(w.frames(10.0f))), open = ramp(gap, 20.0f, 35.0f);
        if (now.attack_level == 4) pressed = 1.0f, open = ramp(gap, 10.0f, 30.0f);
        reach = std::max((pressed * open) * 20.0f, reach);
      }
      if (t.attack_level >= 3) {
        if (his_row != 0) reach = reach + (ramp(static_cast<float>(now.attack_level), 2.0f, 4.0f) * far) * 4.0f;
        else if (role(man) == Role::full_back) reach = reach + far * 6.0f;
      }
      if (all) reach = his_row != 0 ? 20.0f : centre ? 3.0f : 6.0f;
      if (set_on_him) reach = his_row != 0 ? 20.0f : reach + (centre ? 1.0f : 2.0f);
      if (to_him) reach = his_row != 0 ? 30.0f : reach + (centre ? 3.0f : 6.0f);
      else if (stays) reach = 10.0f;
      // The line he starts from.
      float base = home.x;
      if (his_row == 0) {
        base = soon_line;
        const float near_ball = std::min(ball_along - 4.0f, -pitch.penalty_area_x), out = ramp(ball_along, -pitch.penalty_mark_x, -pitch.penalty_area_x);
        if (push && near_ball > soon_line * up) base = near_ball * up;
        if (!push && base * up > (ball_along - 2.0f) - out * 5.0f) base = (ball.x - 2.0f) - (out * up) * 5.0f;      // the two metres do not turn with the team, as in the original
      } else if (now.level / 100 > 2 && second != mine(man) && !push) {
        base = home.x - (defence().back - std::min(ball_along - 5.0f, line_then)) * up;
      }
      to = reach * up + base;
      // Nobody goes past the ball, if he is not told to.
      float limit = ball.x - up * (his_row == 0 ? 8.0f : 5.0f);
      const float metres = level(ball, own);
      if (to_him || all || set_on_him) {
        const float beside = to_him ? his_row != 0 ? ball.x - up : ball.x - up * 3.0f : his_row != 0 ? (up + up) + ball.x : ball.x - (up + up);
        float share = (to_him ? his_row != 0 ? ramp(metres, 3.0f, 10.0f) : ramp(metres, 5.0f, 15.0f) : his_row != 0 ? ramp(metres, 10.0f, 15.0f) : ramp(metres, 20.0f, 40.0f)) * 100.0f;
        if (set_on_him) share = 100.0f;
        if (has_open_way(w, now.ball_in_tenth)) share = 0.0f;
        if (!to_him || further(beside, limit)) limit = limit + ((beside - limit) * share) / 100.0f;
      } else if (now.presses) {
        limit = ball.x;
      }
      if (stays && std::fabs(ball.z) > pitch.penalty_area_half_width - 2.0f && -pitch.penalty_mark_x > limit * up && ball_along + 2.0f > limit * up) limit = (up + up) + ball.x;
      if (further(base, limit)) limit = base;
      if (further(to, limit)) to = limit;
      if (push && further(base, from) && !(his_row != 0 && w.men[i(man)].marks_closely)) from = base;
      if (centre && up * to > 5.0f && (!all || up * own.x < 5.0f)) to = up * 5.0f;
      from = towards(from, base);
    }
  } else {
    if (w.touch_detail == 4) return x;
    from = hold_line(man), to = further(from, x) ? from : x;
    const bool waits = now.others[i(opponent)].waited_for;
    if (his_row == 0) {
      float back = defence().back * up;
      if (defence().back > line_then) back = soon_line;
      const float least = (pitch.penalty_mark_x + pitch.goal_area_x) * -0.5f;
      if (least > back * up) back = least * up;
      float near_ball = ball.x - up * (to_him || t.attack_level >= 3 ? 3.0f : 7.0f);
      if (further(back, near_ball)) near_ball = back;
      to = back + up * (waits ? 8.0f : 3.0f);
      if (further(to, near_ball)) to = near_ball;
    } else if (his_row == 1 && !waits && up * to > up * home.x + 3.0f) {
      to = up * 3.0f + home.x;
    }
  }
  return x <= std::max(from, to) ? std::max(std::min(from, to), x) : std::max(from, to);
}

// How far he leaves his place to the side for it; then he also stands a little deeper. In: where he would stand, out: where he does. 0x1406276B0
void MarkPlace::aside(int man, int opponent, float percent, bool is_alone, float& x, float& z) const {
  const PitchMeasures& pitch = t.pitch;
  const int32_t p = his(opponent);
  const Vec3 &ball = t.ball, &own = place(mine(man)), then = soon(p, w.frames(0.1f));
  const float ball_along = up * ball.x, home = shape.places[i(man)].z;
  bool goes = true, kicks = false;
  if (pitch.penalty_area_half_width > std::fabs(then.z) && -pitch.penalty_area_x > up * then.x) {
    kicks = (pitch_area(pitch, ball.x, ball.z, static_cast<int>(up)) & kDeepWing) != 0 && !t.line_pushes && is_player(with_ball) && about_to_kick(with_ball);
    goes = !kicks && !thrown_kind() && !from_kick();
  }
  if ((t.since_kick_off < static_cast<uint32_t>(4 * static_cast<int32_t>(t.rate)) && now.men[i(man)].row == 2) || s.men[i(man)].plan_mark == opponent) goes = false;
  if (goes) {
    const float near_goal = ramp(ball_along, 5.0f - pitch.penalty_area_x, 13.0f - pitch.penalty_area_x), near_ball = ramp_down(level(ball, then), 45.0f, 55.0f), line_now = up * limit_line();
    const bool set_on_him = now.set_on == p, to_him = t.told(14, p);
    float width = set_on_him ? 4.0f : 2.0f;
    const float high = t.told(12) ? ramp_down(ball_along, line_now + 5.0f, line_now + 15.0f) : ramp_down(ball_along, line_now + 15.0f, line_now + 30.0f);
    const float outside = ramp(std::fabs(then.z), pitch.penalty_area_half_width - high * 5.0f, (pitch.penalty_area_half_width + 5.0f) - high * 5.0f);
    const float out = outside + (((1.0f - high) * 100.0f) * (1.0f - outside)) / 100.0f;
    if (!is_alone) {
      if (to_him) width = width + (near_goal * 3.0f) * 4.0f;
    } else if (!kicks) {
      width = width + (((1.0f - high) * 12.0f) * near_ball) * out;
    }
    if (second == mine(man) && ball_along > up * own.x && third != kNone) width = width + (ramp(std::fabs(own.x - place(third).x), 2.0f, 5.0f) * 6.0f) * near_ball;
    if (2.0f - pitch.penalty_area_x > up * own.x && near_goal == 0.0f) width = width + (1.0f - out) * (ramp(std::fabs(ball.z), pitch.goal_area_half_width, pitch.penalty_area_half_width) * 5.0f);
    width = width + ((2.0f - width) * (ramp(up * then.x - up * x, 6.0f, 10.0f) * 100.0f)) / 100.0f;
    if (after_corner(opponent)) width = 30.0f;
    const float level_with = ramp_down(up * then.x, up * own.x + 5.0f, up * own.x + 10.0f), counts = to_him || set_on_him ? std::max(near_goal, level_with) : level_with;
    const float there = (((sign(z - home) * std::min(width, std::fabs(z - home)) + home) - home) * (counts * 100.0f)) / 100.0f + home;
    const float off = std::fabs(there - z);
    z = there;
    x = x - (((ramp(off, 2.0f, 5.0f) * 6.0f) * ramp(ball_along, -pitch.penalty_mark_x, 30.0f - pitch.penalty_area_x)) * level_with) * up;
    if (const float held = hold_line(man); up * held > up * x) x = held;
  }
  const float poor = ramp_down(static_cast<float>(t.men[i(man)].defending), 50.0f, 75.0f);
  z = (((1.0f - poor * 0.25f) * percent) * (z - home)) / 100.0f + home;
  if (is_alone) x = x - (up * ramp(std::fabs(own.z - z), 4.0f, 10.0f)) * 3.0f;
}

// Not within six metres of the own goalkeeper: then on the way from there to the middle, where it leaves that circle.
Vec3 MarkPlace::past_keeper(const Vec3& at) const {
  const PitchMeasures& pitch = t.pitch;
  if (!is_player(w.keeper) || from_kick()) return at;
  const Vec3& keeper = place(w.keeper);
  if (!(-pitch.goal_area_x > keeper.x * up) || !(pitch.goal_area_half_width > std::fabs(keeper.z)) || !(level_squared(keeper, at) < 36.0f)) return at;
  const Vec3 middle{0.0f, 0.0f, at.z};
  const auto cuts = circle_crossings(at, middle, keeper, 6.0f);
  if (!cuts) return at;
  const auto on_way = [&](float share) { return Vec3{share * (middle.x - at.x) + at.x, at.y, share * (middle.z - at.z) + at.z}; };
  const Vec3 first = on_way(cuts->first), last = on_way(cuts->second);
  return last.x * up <= first.x * up ? first : last;
}

// 0x140623750
Place MarkPlace::place_of(int man, int opponent) const {
  const PitchMeasures& pitch = t.pitch;
  const int32_t p = his(opponent), me = mine(man), frames = w.frames(0.2f), his_row = row(man), pace = w.walker(p).pace;
  const Vec3 &here = place(p), &own = place(me), &ball = t.ball, &home = shape.places[i(man)];
  const MarkerOther& other = now.others[i(opponent)];
  const float ball_along = up * ball.x, rate = static_cast<float>(static_cast<int32_t>(t.rate));
  const bool before_line = ball_along > defence().back && !(soon_line * up > ball_along);
  const Vec3 moves = step_if_moves(step(p), w.on_pitch(p).gait, t.rate);
  Vec3 then = plus(here, static_cast<float>(frames), moves);

  Place answer;
  answer.alone = alone(man, opponent);
  answer.matters = matters(man, opponent, frames, answer.alone);

  // How many frames he is ahead of him.
  const float some = rate / 24.0f;
  float less = (t.told(14, p) ? 1.0f : ramp_down(up * own.x, -pitch.penalty_area_x - 5.0f, 15.0f - pitch.penalty_area_x)) * some;
  if (his_row == 0) less = std::max(answer.matters / 100.0f * some, less);
  const float ahead = rate * 0.5f - std::max(ramp(up * line - up * own.x, 0.0f, 3.0f) * some, less);

  float way_x = moves.x, way_z = moves.z;
  const bool stays = t.told(11), all = t.told(13), set_on_him = t.told(14, p) || (now.set_on == p && !answer.alone);
  const float wants = s.players[i(p)].wants_to;
  if (std::fabs(turn(wants, math::direction_degrees(moves))) > 45.0f) then = here, way_x = math::table_sine(wants, 0.1f);
  const bool kicks = is_player(with_ball) && !t.line_pushes && sends_ball(w.walker(with_ball).action);
  if (pace == 4 && !other.flag_3) {
    if (angle(wants, their_way()) < 60.0f) {
      if (up * way_x > -0.1f && up * then.x - up * own.x < 3.5f && std::fabs(way_x) <= 0.1f) way_x = up * -0.1f;
      if (std::fabs(way_z) < 0.05f && std::fabs(then.z - own.z) > 2.0f) way_z = way_z + moves.z;
    }
    if ((set_on_him || kicks) && std::fabs(way_z) < 0.05f) way_z = math::table_sine(wants + 90.0f, 0.1f);
  }
  const bool running = runs(opponent);
  if (after_corner(opponent)) {
    float x = up * 3.0f + then.x, z = then.z;
    if (pitch.penalty_mark_x > std::fabs(x)) x = sign(then.x) * pitch.penalty_mark_x;
    if (std::fabs(z) > pitch.penalty_area_half_width + 3.5f) z = (pitch.penalty_area_half_width + 3.5f) * sign(z);
    answer.at = {x, 0.0f, z};
    return answer;
  }
  // The way from him to the goal, and how far he goes on it.
  float way = math::wrapped_degrees(direction(then, goal)), metres = 0.0f;
  const float along_now = up * then.x;
  const auto leaves = [&] { return pace >= 3 && std::fabs(turn(direction(then, w.walker(p).way_end), their_way())) < 90.0f; };
  Vec3 at;
  if (now.after_set_piece && from_kick() && std::abs(s.frame - s.touch_frame) <= w.frames(1.0f)) {
    if (sign(t.restart_z) == sign(then.z) && std::fabs(then.z) < 5.0f) way = math::wrapped_degrees(w.home_way() + up * (t.restart_z <= 0.0f ? -8.0f : 8.0f));
    metres = ramp(along_now, 6.0f - pitch.goal.line, -pitch.penalty_area_x) * 1.75f + 0.65f;
    if (leaves()) metres = std::max(metres, 2.2f);
    at = {math::table_sine(way, metres) + then.x, 0.0f, math::table_sine(way + 90.0f, metres) + then.z};
    if (std::fabs(at.x) > pitch.goal.line) at.x = sign(at.x) * pitch.goal.line;
    if (std::fabs(at.z) > pitch.half_width) at.z = sign(at.z) * pitch.half_width;
  } else {
    float close = ramp_down(along_now, 20.0f - pitch.penalty_area_x, 20.0f);
    if (now.presses) close = std::max(ramp(static_cast<float>(now.press_frames), static_cast<float>(w.frames(4.0f)), static_cast<float>(w.frames(10.0f))), close);
    if (t.since_kick_off < static_cast<uint32_t>(4 * static_cast<int32_t>(t.rate)) && now.flag_5320) close = 1.0f;
    metres = 6.0f - close * 4.0f;
    if (second == me && up * limit_line() >= up * own.x && third != kNone) {
      const float apart = ramp(std::fabs(limit_line() - place(third).x), 1.0f, 3.0f);
      if (!t.told(12)) metres = metres + ((0.8f - metres) * (apart * 100.0f)) / 100.0f;
    }
    const auto from_his_way = [&] { return std::fabs(turn(w.on_pitch(with_ball).facing, direction(place(with_ball), then))); };
    if (stays && !kicks) {
      if (is_player(with_ball)) metres = metres + ((ramp_down(from_his_way(), 90.0f, 150.0f) * 100.0f) * (1.0f - metres)) / 100.0f;
    } else if (t.told(12) && answer.alone) {
      if (is_player(with_ball))
        metres = metres + ((ramp(ball_along, -pitch.penalty_area_x - 5.0f, 10.0f - pitch.penalty_area_x) * ramp(level(then, place(with_ball)), 8.0f, 15.0f)) * ramp_down(from_his_way(), 60.0f, 120.0f)) * 3.0f;
    } else if (all) {
      metres = 1.0f;
    } else if (t.instructions[6] != 0) {
      metres = metres + 2.0f;
    }
    metres = metres + by_level(kMetresMore, now.level);
    if (set_on_him && (!answer.alone || ball_along > along_now + 15.0f || !running)) metres = 1.2f;
    if (s.last_restart == Restart::goal_kick && t.restart_kind == 1) metres = 1.2f;
    if (leaves()) {
      const float v = ramp(along_now, -pitch.penalty_area_x - 10.0f, -pitch.penalty_area_x);
      metres = std::max((v + v) + 1.0f, metres);
    }
    if (answer.alone) {
      const float v = ramp(up * here.x, -pitch.penalty_area_x, -pitch.penalty_mark_x) * ramp(static_cast<float>(other.speed - now.men[i(man)].speed), 0.0f, 20.0f);
      metres = metres + (v + v);
    }
    at = {math::table_sine(way, metres) + then.x, 0.0f, math::table_sine(way + 90.0f, metres) + then.z};
    if (!((his_row == 0 && !all) || answer.alone || stays || set_on_him)) {
      // A man of the other rows steps between the ball and him where that way crosses his own line.
      float gap = defence().back - soon_line * up, past = ball_along - shape.rows[0][1].back;
      if (gap > 0.0f && (now.attack_level >= 3 || all)) {
        const float fresh = ramp_down(static_cast<float>(t.since_kick_off), static_cast<float>(w.frames(2.0f)), static_cast<float>(w.frames(3.0f)));
        past = past + fresh * 10.0f, gap = std::max(0.0f, gap - fresh * 20.0f);
      }
      float x = home.x - up * gap;
      if ((now.attack_level >= 3 || now.set_on == p || all) && up * x + 5.0f > along_now) x = (up + up) + then.x;
      const auto cut = crossing({x, 0.0f, pitch.half_width}, {x, 0.0f, -pitch.half_width}, ball, then);
      if (up * x > along_now && cut && (ramp(past, 4.0f, 8.0f) != 0.0f || his_row == 2) && std::fabs(cut->z - home.z) < 8.0f && ball_along + 5.0f > along_now) at = *cut, answer.cuts_off = true;
    }
  }

  // And what he knows of where he goes.
  if (w.on_pitch(p).gait != kGaitStands && !answer.cuts_off && running && !(up * way_x >= 0.0f && along_now - (static_cast<float>(frames) * step(me).x + own.x) * up <= 2.0f))
    at.x = at.x + (way_x * ahead) * ramp(up * here.x, -pitch.goal.line, -pitch.penalty_area_x);
  float x = along(man, opponent, then, answer.matters, before_line, at.x), z = at.z + (way_z * ahead) * 0.8f;
  aside(man, opponent, answer.matters, answer.alone, x, z);
  if (-up * x > pitch.goal.line + 0.62f) x = -up * (pitch.goal.line + 0.62f);
  if (std::fabs(z) > pitch.half_width - 0.62f) z = sign(z) * (pitch.half_width - 0.62f);
  answer.at = past_keeper({x, 0.0f, z});
  return answer;
}

// 0x1406291F0
void MarkPlace::remember(MarkerMemory& it, int opponent, const Vec3& stood) const {
  const int32_t p = his(opponent), pace = w.walker(p).pace;
  const float metres = pace == 1 ? w.metres_at(72.0f) : pace == 2 ? w.metres_at(32.7f) : pace == 3 ? w.metres_at(22.5f) : pace == 4 ? w.metres_at(12.9f) : 0.0f;
  it.saw = p, it.went = {}, it.stood = stood;
  go(it.went, math::wrapped_degrees(w.moves_to(p)), metres);
}

// 0x140628980
void MarkPlace::go_by_memory(MarkerMemory& it) const {
  Vec3 went = it.went;
  const float way = math::direction_degrees(went), off = turn(w.home_way(), way);
  if (std::fabs(off) > 90.0f) went = math::turned(went, math::wrapped_degrees(sign(off) * -1.0f * (std::fabs(off) - 90.0f)));   // he never runs away from the own goal
  if (w.metres_at(72.0f) * 0.5f <= std::sqrt((went.y * went.y + went.x * went.x) + went.z * went.z)) it.place = it.place + went;
  const float limit = std::min(defence().back, up * it.stood.x) - 2.0f;
  if (limit > up * it.place.x) it.place.x = limit * up;
}
}  // namespace

void place_markers(const MarkerSight& now, MarkMemory& marks, MarkerMemories& memory, TeamOrders& orders) {
  const MarkSight& s = *now.marks;
  const ShapeSight& t = *s.around->team;
  if (s.has_ball) return;                    // then nobody looks after anybody, and what the original does at a restart is slice E
  const MarkPlace rules(now, marks);
  const bool told_to = t.told(12) || t.told(11);
  int32_t period = kPeriod;                  // 1 as soon as one man has to begin anew: then all after him are thought out, too, as in the original
  for (size_t n = 0; n < kShapeMen; ++n) {
    const int32_t whom = marks.follows[n];
    if (whom == kNobodyInShape) continue;
    MarkerMemory& it = memory[n];
    const int opponent = whom % kShapeMen;
    it.sees = false;
    if (whom != it.saw || now.followed[n] != whom || now.thinks_since <= period || orders[n].task != t.men[n].task) it.saw = kNobodyInShape, it.went = it.stood = {}, period = 1;
    const int32_t defends = t.men[n].defending;
    int32_t every = defends > 95 || now.men[n].marks_strictly ? 1 : defends > 90 ? 2 : defends > 80 ? 4 : defends > 70 ? 6 : 8;
    if (told_to) every = std::min(every, 2);
    every += static_cast<int32_t>(kFramesBetween[static_cast<size_t>(std::clamp(now.level / 100, 0, 6))]);
    if (now.men[n].kind == 43) continue;
    it.sees = rules.sees(static_cast<int>(n), opponent);
    if (it.sees != 0 || period == 1) {
      const Place next = rules.place_of(static_cast<int>(n), opponent);
      it.place = s.frame % every == 0 || period == 1 ? next.at : s.around->men[n].told;
      it.alone = next.alone, it.matters = next.matters, it.cuts_off = next.cuts_off;
      rules.remember(it, opponent, next.at);
    } else if (it.saw == whom) {
      rules.go_by_memory(it);
    }
    if (const int32_t task = orders[n].task; task == Task::marks || task == Task::covers || task == Task::none) orders[n].place = it.place;
  }
}

}  // namespace pes::match
