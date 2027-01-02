// Whether somebody else of the team already runs where a man would run, and where the runs lead. Source: PES2021.exe 1.01.00, the addresses are in run_rules.h; the names are probable.
#include <cmath>
#include <cstring>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/run_rules.h"
#include "match/shape_helpers.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
// Two words of the 32 bytes of a task's manner (TaskManner) that only these rules read; the names are guesses.
int32_t word(const ManOrders& man, size_t at) {
  int32_t v;
  std::memcpy(&v, man.manner.data() + at, sizeof v);
  return v;
}
constexpr size_t kHow = 4, kWay = 8;
}  // namespace

void RunRules::to_goal(int man, const Vec3& from, const Vec3& to, float& way) const {
  const PitchMeasures& pitch = t.pitch;
  if (!t.men[i(man)].has_style(2) || std::fabs(his(man).z) > pitch.goal_area_half_width || std::fabs(to.z) > pitch.goal_area_half_width + 3.0f) return;
  const Vec3 left{up * pitch.goal.line, 0.0f, pitch.goal.half_width}, right{left.x, 0.0f, -pitch.goal.half_width};
  const float a = direction(from, left), b = direction(from, right), c_ = direction(from, to);
  if (c_ >= std::fmin(a, b) && !(std::fmax(a, b) < c_)) return;       // it goes between the posts already
  const Vec3& post = std::fabs(turn(c_, b)) <= std::fabs(turn(c_, a)) ? right : left;
  const float there = direction(to, post);
  if (std::fabs(from.z) <= std::fabs(to.z) || std::fabs(turn(wrapped_degrees(w.up_way()), there)) <= angle(w.up_way(), way)) way = there;
}

std::optional<Vec3> RunRules::past_line(int man, const Vec3& from, const Vec3& to, float way, float metres) const {
  if ((to.x - from.x) * up < 1.0f) return {};
  const PitchMeasures& pitch = t.pitch;
  const float toward = direction(from, to), attack = w.up_way();
  const ManOrders& orders = (*s.before)[i(man)];
  float share = 0.0f;
  if (way == attack) {
    const Vec3& p = his(man);
    const auto before_goal = [&] {          // 0x1405AC500
      return std::fabs(p.z) <= pitch.goal_area_half_width + 2.0f && std::fabs(p.z - t.ball.z) <= 6.0f && std::fabs(turn(attack, direction(t.ball, p))) <= 30.0f;
    };
    const auto from_wing = [&] {            // 0x14059FC10
      const int32_t how = word(orders, kHow);
      const float wide = std::fabs(from.z), ball = std::fabs(t.ball.z);
      return how != 2 && how != 4 && pitch.goal_area_half_width <= wide && pitch.penalty_area_half_width <= ball && wide <= ball && std::fabs(turn(attack, toward)) >= 32.0f;
    };
    if (word(orders, kWay) != 2) {
      if (past_ball(man, to) || before_goal()) share = 0.3f + 0.7f;
      else share = from_wing() ? ramp_down(std::fabs(t.ball.z - from.z), 7.0f, 18.0f) * 0.3f + 0.7f : 0.0f + 0.7f;
    }
  } else if (past_ball(man, to) || angle(attack, way) > std::fabs(turn(wrapped_degrees(attack), toward))) {
    share = 1.0f;
  }
  float goes = wrapped_degrees(turned_towards(toward, way, std::fabs(turn(toward, way)) * share));
  to_goal(man, from, to, goes);
  Vec3 out = to;
  go(out, goes, 1000.0f);
  const float x = up * metres + line;
  if (std::fabs(out.x - to.x) >= 0.00000011920929f) {
    const float part = (x - to.x) / (out.x - to.x);
    out = {to.x + (out.x - to.x) * part, to.y + (out.y - to.y) * part, to.z + (out.z - to.z) * part};
  } else {
    out.x = x, out.z = to.z;
  }
  return within(out, pitch, 0.0f);
}

Vec3 RunRules::on_from(int man, const Vec3& to, float way) const {
  const float attack = w.up_way();
  float goes = direction(his(man), to);
  if (way < 0.0f || way == attack) {
    const float off = std::fabs(turn(goes, attack));
    if (off > 18.0f) {
      if (past_ball(man, to)) goes = wrapped_degrees(sign(turn(attack, goes)) * 18.0f + attack);
      else goes = turned_towards(attack, goes, off * 0.4f);
    }
  } else if (past_ball(man, to) || std::fabs(turn(attack, wrapped_degrees(way))) > std::fabs(turn(attack, goes))) {
    goes = wrapped_degrees(way);
  }
  Vec3 out = to;
  go(out, goes, 7.0f);
  return within(out, t.pitch, 0.0f);
}

bool RunRules::crosses_run(int man, const Vec3& to, int other) const {
  const Vec3 &p = his(man), &o = his(other), &end = w.walker(mine(other)).way_end;
  const float attack = w.up_way();
  const Vec3 target = runs(man) ? past_line(man, p, to, attack, 10.0f).value_or(on_from(man, to, -1.0f)) : run_end(man);
  if (beyond(man, 0.0f) || beyond(other, 0.0f)) return false;
  const float a = direction(p, target), b = direction(o, end);
  if (sign(turn(attack, wrapped_degrees(a))) == sign(turn(attack, wrapped_degrees(b))) || std::fabs(turn(a, b)) < 20.0f) return false;
  const auto sooner = [&](float mine_, float others) {       // the other one is there first
    if (runs(man)) mine_ += -5.0f;
    if (runs(other)) others += -5.0f;
    return mine_ > others;
  };
  const float theirs = w.their_line();
  if (const auto met = ways_cross(p, target, o, end)) {
    if (ahead_of(theirs, met->x, 7.0f, up) || level_squared(p, *met) > 144.0f) return false;
    const float far = level(p, *met), his_far = level(o, *met), pace = w.metres_at(12.9f);
    return std::fabs(far / pace - his_far / pace) <= t.rate / 3.0f && sooner(far, his_far);
  }
  Vec3 on = p, his_on = o;
  go(on, wrapped_degrees(a), 100.0f);
  go(his_on, wrapped_degrees(b), 100.0f);
  const auto met = ways_cross(p, on, o, his_on);
  if (!met || ahead_of(theirs, met->x, 7.0f, up)) return false;
  const float far = level(p, *met), his_far = level(o, *met);
  return far <= level(p, target) + 8.0f && his_far <= level(o, end) + 8.0f && sooner(far, his_far);
}

bool RunRules::is_taken(int man, const Vec3& to, bool others_too, bool settled) const {
  const PitchMeasures& pitch = t.pitch;
  const Vec3& p = his(man);
  const float far = level(p, to), attack = w.up_way();
  float deep = 0.0f;
  if (t.instructions[0] != 0 || !s.early_before)
    deep = std::fmax(ramp_up(std::fabs(to.z), pitch.goal_area_half_width + 2.0f, pitch.penalty_area_half_width + 2.0f), ramp_down(up * to.x, 0.0f, pitch.penalty_area_x));
  const float near = square(deep * 3.0f + 6.0f);
  const int32_t mine_ = task(man);
  const bool in_time = mine_ == Run::to_cross && (s.men[i(man)].stage >= 9 || s.men[i(man)].stage == 6), running = runs(man) || in_time;
  float extra = running ? 0.0f : 5.0f;
  const float off = std::fabs(turn(direction(p, to), attack));
  const bool straight = off < 40.0f;
  if (!straight && past_ball(man, to) && !beyond(man, -4.0f)) extra += ramp_up(off, 65.0f, 90.0f) * 5.5f;
  if (sends_ball(w.walker(mine(man)).action)) extra += 5.0f;
  const bool waits = role(man) == Role::centre_forward && mine_ == Run::to_cross;
  const Vec3 on = past_line(man, p, to, wrapped_degrees(attack), 10.0f).value_or(on_from(man, to, -1.0f));
  const bool other_way = !(running && std::fabs(run_end(man).z - to.z) < 5.0f);
  const float goal_way = direction(p, on);

  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || n == man || mine(n) == s.sent_to_goal) continue;
    const Vec3 &o = his(n), &way_end = w.walker(mine(n)).way_end;
    const int32_t his_task = task(n), stage = s.men[i(n)].stage;
    if (his_task == Task::base && w.men[i(n)].at_once && level_squared(to, way_end) < 64.0f) continue;
    if (his_task == Run::chance && stage == 4) continue;
    const bool goes = runs(n) || his_task == Run::to_cross;
    if (!goes && his_task != Run::overlap) continue;
    if (!settled) {
      if (mine_ == Run::to_cross && his_task == Run::to_cross) continue;
      if (static_cast<uint32_t>(way_lasts(n)) < static_cast<uint32_t>(w.frames(0.2f))) continue;
    }
    if (ahead_of(line, o.x, 5.0f, up) || (!settled && std::fabs(p.z - o.z) > 8.0f)) continue;
    if (running && !settled && crosses_run(man, to, n)) return true;
    const Vec3 end = run_end(n);
    float limit = near;
    const int32_t zone = pitch.half_width / 3.0f + 2.0f > std::fabs(o.z) ? 0 : sign(o.z) == up ? 2 : 1;
    if (w.men[i(n)].kind != 48 && w.men[i(man)].kind == 48 && s.idea_side == zone) limit = 144.0f;
    if (sign(to.z - t.ball.z) != sign(end.z - t.ball.z)) limit = std::fmin(limit, 25.0f);
    const bool under_way = (his_task >= Run::second_line && his_task <= Run::counter && stage != 1) || (his_task == Run::to_cross && stage < 9);
    if (!under_way && w.pitch->distance_squared(mine(man), mine(n)) < 144.0f) {
      const float side = sign(turn(attack, goal_way));
      if (side == sign(turn(attack, w.pitch->bearing[i(mine(man))][i(mine(n))])) && ahead_of(line, way_end.x, 1.0f, up)) {
        const float way = direction(o, way_end), turns = turn(attack, way);
        if ((sign(turns) != side && sign(end.z - p.z) == sign(to.z - p.z)) || std::fabs(turns) > 10.0f || std::fabs(turn(attack, goal_way)) > 10.0f)
          limit = std::fmax(square(ramp_up(std::fabs(turn(goal_way, way)), 24.0f, 70.0f) * 5.0f + 6.0f), limit);
      }
    }
    if (!(level_squared(end, to) <= limit)) continue;
    if (!others_too) return true;
    if (is_player(w.at_ball) && s.men[i(w.at_ball % kShapeMen)].kicks_how == 3 && s.men[i(w.at_ball % kShapeMen)].kicks_for == mine(n)) return true;
    // Who is sooner there.
    const float his_far = level(o, end);
    float more = goes ? 0.0f : 7.0f;
    if (sign(t.ball.z - o.z) != sign(to.z - o.z) && !beyond(n, -4.0f)) more += ramp_up(std::fabs(turn(direction(o, to), attack)), 65.0f, 90.0f) * 5.5f;
    if (running && straight && !ahead_of(p.x, o.x, -3.0f, up)) more += 3.0f;
    if (goes && std::fabs(turn(attack, direction(o, end))) < 45.0f && ahead_of(p.x, o.x, 3.0f, up)) more += -3.0f;
    if (!running && goes && std::fabs(end.z) > pitch.penalty_area_half_width && std::fabs(o.z) > std::fabs(p.z)) more += -7.0f;
    float less = 0.0f;
    if (settled && goes && other_way) {     // he gives way to somebody before him, unless it is his own side of the pitch. 0x140598350
      const bool stays = ahead_of(o.x, p.x, 1.0f, up) && role(man) >= role(n) && std::fabs(to.z - before.moved[0][i(man)].z) <= 10.0f;
      less = stays ? 0.0f : 5.0f;
    }
    if (waits && role(n) != Role::centre_forward && !beyond(n, -5.0f)) more += 7.0f;
    if (sends_ball(w.walker(mine(n)).action)) more += 5.0f;
    if ((far >= 2.5f || his_far <= far + 5.0f) && extra + far > (more + his_far) - less) return true;
  }
  return false;
}

bool RunRules::others_run_there(int man) const {
  const Vec3 to = beyond_now(man, -1.5f) ? Vec3{line, his(man).y, his(man).z} : run_end(man);
  return is_taken(man, to, true, false);
}

}  // namespace pes::match
