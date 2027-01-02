#include "match/delay.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/closing_in.h"
#include "match/holder_sight.h"
#include "match/level_rows.h"
#include "match/match_board.h"
#include "match/next_play.h"
#include "match/pitch_lines.h"
#include "match/walk_to_place.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_down;
using math::ramp_up;
using math::turn;
using math::wrapped_degrees;

namespace {
constexpr float kAtRest = 0.00000011920929f;
constexpr int32_t kCovers = 58, kShoots = 25;                               // a task; a kind of work
constexpr int32_t kFast = 4, kRuns = 2, kWatches = 3;                       // a pace; kinds of action
constexpr int32_t kTopTier = 6;
constexpr size_t i(int32_t n) { return static_cast<size_t>(n); }

float off(float a, float b) { return std::fabs(turn(a, b)); }
float sign_of(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
float metres_of(const Vec3& v) { return std::sqrt(v.z * v.z + v.x * v.x); }
// Within so many degrees of one way or its opposite. 0x140A92B90, 0x140A92C00
bool along_pitch(float way, float degrees) { const float w = wrapped_degrees(way); return off(w, 0.0f) < degrees || off(w, 180.0f) < degrees; }
bool across_pitch(float way, float degrees) { const float w = wrapped_degrees(way); return off(w, 90.0f) < degrees || off(w, 270.0f) < degrees; }

// The line from the ball to the own goal, on which he stands.
struct Line {
  Vec3 place, ball;
  float way = 0;
};

struct Delaying {
  const CloserSight& c;
  const DefenderSight& d;
  const MarkSight& marks;
  const WalkSight& w;
  const ShapeSight& t;
  const int man;
  const int32_t me, whom;
  const float up;
  const Vec3 &own, &ball;                    // ball: where everybody expects it
  const bool held;
  const float attack, home;                  // the way from the ball to the goal that his team attacks, and to his own
  const int32_t rate;
  DelayMemory& memory;
  float carrier_way = 0;
  Line line, far_line;                       // he stands on the first; the second: eight metres from the ball
  Vec3 near_place;
  bool first = false;                        // of his team at the ball, and not one of those who help him

  Delaying(const CloserSight& sight, int m, DelayMemory& kept) : Delaying(sight, m, kept, whom_to_close(sight)) {}
  Delaying(const CloserSight& sight, int m, DelayMemory& kept, int32_t other)
      : c(sight), d(*sight.defenders), marks(sight.marks()), w(sight.around()), t(sight.team()), man(m), me(t.player(m)), whom(other), up(t.up), own(w.place(me)), ball(t.ball),
        held(is_player(t.holder)), attack(w.kept->goal(up).ball_way), home(w.kept->goal(-up).ball_way), rate(static_cast<int32_t>(t.rate)), memory(kept) {}

  bool has_whom() const { return is_player(whom); }
  const MarkPlayer& he(int32_t p) const { return marks.players[i(p)]; }
  int32_t action(int32_t p) const { return w.walker(p).action; }
  int32_t gait(int32_t p) const { return w.on_pitch(p).gait; }
  float facing(int32_t p) const { return w.on_pitch(p).facing; }
  bool has_way(int32_t p) const { return w.walker(p).way.count != 0; }
  float speed(int32_t p) const { return kmh_from(metres_of(w.expected(p)), t.rate); }   // the one that the others count on
  bool keeps_ball(int32_t p) const { return runs_with_ball(action(p)) || action(p) == 7; }
  bool top_level() const { return d.level / 100 == kTopTier; }
  bool waits() const { return d.men[i(me)].waits; }
  bool outnumbered() const { return d.outnumbered; }
  Vec3 ball_in(int32_t frames) const { return c.path->point(frames).position; }
  float ball_kmh() const { return metres_of(t.ball_velocity) * 3.6f; }
  int32_t shut_out() const { return c.shuts_out[i(man)]; }
  // Somebody whom nobody leaves is his to shut out.
  bool shuts_out_chosen() const { return shut_out() == w.set_on && is_player(shut_out()) && has_whom(); }
  // He is not on the way of a pass to that one.
  bool pass_is_open() const {
    const std::optional<Vec3> foot = foot_on(w.place(whom), w.place(shut_out()), own);
    return !foot || level(own, *foot) > 1.0f;
  }
  bool about_to_shoot() const { return he(whom).next_kick == kShoots || action(whom) == 10; }

  float way_of_carrier() const;                                             // 0x140964BF0
  Line line_at(float metres) const;                                         // 0x140697560, 0x140697050
  Vec3 place();                                                             // 0x14096A4F0
  bool lay_way(CloserOrder& order) const;                                    // 0x140965CE0
  void rush(const Vec3& target, float way);
  bool may_stay(const Vec3& target, float to_end, float way) const;         // 0x140966400
  bool is_on_line(const Vec3& target, float way, bool still) const;
  void choose_manner(CloserOrder& order, bool meets);                        // 0x1409677C0
  bool sprints(const Vec3& target, float to_end, float way, int32_t at, bool open, bool quick) const;
  int32_t slower(int32_t pace, const Vec3& next, float to_end, float way, bool may, bool kicking) const;
  bool is_covered() const;                                                  // 0x1409649F0
  Vec3 looks();                                                             // 0x140964DB0
  int32_t style(int32_t pace) const;                                        // 0x140965AB0
};

float Delaying::way_of_carrier() const {
  if (!has_whom()) return c.ball_way;
  const MarkPlayer& does = he(whom);
  const float way = keeps_ball(whom) && does.played > 50 * does.touch / 100 ? c.players[i(whom)].sends_to : c.ball_way;
  const int32_t g = gait(whom);
  if (!gait_stands(g) && ((g != 0 && g != 3 && g != 4) || has_way(whom) || speed(whom) > 3.0f)) return way;
  return c.path->slow_frames != 0 ? facing(whom) : way;
}

Line Delaying::line_at(float metres) const {
  const bool kicked = marks.frame == marks.touch_frame && ((w.touch_kind >= 1 && w.touch_kind <= 3) || w.touch_kind == 16);
  Line out;
  if (held) out.ball = ClosingIn{closing_situation(c, man, t.holder)}.where_held_ball_goes();
  else out.ball = kicked || (is_player(t.nearest_to_ball) && t.nearest_to_ball == d.gets_ball) ? d.men[i(me)].meets_ball : ball;

  const float back = wrapped_degrees(w.up_way() + 180.0f);
  out.way = wrapped_degrees(((direction(out.ball, {-up * t.pitch.goal.line, 0.0f, 0.0f}) - back) * 100.0f) / 100.0f + back);
  if (w.runs_free) out.way = wrapped_degrees(w.up_way() - (up * sign_of(ball.z) >= 0.0f ? -1.0f : 1.0f) * 110.0f);
  metres = std::fmax(metres, 0.0f);
  if (metres < kAtRest) metres = 5.0f;
  const auto round = std::ranges::find(d.round_ball, me) - d.round_ball.begin();
  if (c.closes_round && round > 0 && round < 4) go(out.ball, c.round_ways[static_cast<size_t>(round)], 2.5f), metres = 1.0f;
  out.place = out.ball;
  go(out.place, out.way, metres);

  // Not farther out than the opponent, or than the ball.
  if (!has_whom() || kicked) return out;
  const float z = out.place.z, his = plus(w.place(whom), static_cast<float>(w.frames(0.1f)), w.on_pitch(whom).velocity).z;
  if (std::fabs(z) > std::fabs(his) && sign_of(his) == sign_of(z) && std::fabs(z) > std::fabs(ball.z) && sign_of(ball.z) == sign_of(z)) out.place.z = std::fabs(his - z) <= std::fabs(ball.z - z) ? his : ball.z;
  return out;
}

Vec3 Delaying::place() {
  constexpr LevelRow kMetresMore{2, 1.5f, 1, 0.5f, 0, 0, 0};
  const PitchMeasures& pitch = t.pitch;
  const float most = top_level() ? 3.0f : 5.0f, between_goals = off(wrapped_degrees(home), c.ball_way), toward_goal = direction(near_place, far_line.place);
  const float along = up * ball.x, offside = up * t.own_lines().offside;
  const bool goal_side = has_whom() && off(w.pitch->bearing[i(whom)][i(me)], wrapped_degrees(w.kept->from_goal(whom, -up) + 180.0f)) < 15.0f;
  float metres = most;
  if (first && d.round_ball[0] == me) {
    metres = 1.0f;
  } else if (first && held && has_whom() && !(along <= -pitch.penalty_area_x && (between_goals <= 45.0f || between_goals >= 135.0f)) && std::sqrt(w.pitch->distance_squared(me, whom)) < 4.0f && goal_side) {
    metres = 1.0f;
  } else if (first) {
    const float from_goal = level(ball, {-up * pitch.goal.line, 0.0f, 0.0f}), deep = ramp_up(along, offside + 10.0f, offside + 20.0f);
    const float wide = ramp_up(std::fabs(ball.z), pitch.penalty_area_half_width, pitch.penalty_area_half_width + 5.0f);
    float least = (((wide * 0.7f + deep * 0.3f) * 100.0f) * (most - 1.0f)) / 100.0f + 1.0f;
    if (has_whom() && (!c.helped(3) || waits())) least += ((ramp_up(up * memory.first_x - up * w.place(whom).x, 0.0f, 10.0f) * 100.0f) * (1.0f - least)) / 100.0f;
    metres = 1.0f;
    if (c.helped(2) && !waits()) metres = ((ramp_up(from_goal, 10.0f, 15.0f) * 100.0f) * 3.0f) / 100.0f + 1.0f;
    if (metres <= least) metres = std::min(8.0f, least);
    if (has_whom() && (!c.helped(2) || waits())) {   // he is beside the line already, and the opponent goes past him: nearer to him
      const float reach = ramp_down(std::sqrt(w.pitch->distance_squared(whom, me)), 3.0f, 8.0f) * 20.0f + 35.0f;
      if (reach > angle(w.pitch->bearing[i(whom)][i(me)], toward_goal) && up * line.ball.x > up * own.x) {
        const float aside = std::fabs(turn(toward_goal, t.holder == whom ? facing(whom) : wrapped_degrees(w.kept->to_ball(whom))));
        const float nearer = ((math::table_sine(ramp_down(aside, 80.0f, 135.0f) * 90.0f, 1.0f) * 100.0f) * (metres - 1.0f)) / 100.0f + 1.0f;
        metres += ((nearer - metres) * (ramp_up(angle(memory.line_way, carrier_way), 150.0f, 165.0f) * 100.0f)) / 100.0f;
      }
    }
  }
  if (!has_open_way(w, d.ball_in_tenth) && t.attack_level >= 3) metres += ((ramp_up(along, offside + 10.0f, offside + 15.0f) * 100.0f) * (1.0f - metres)) / 100.0f;
  metres = std::min(8.0f, metres);
  line = line_at(metres);
  if (outnumbered()) {
    const float box = -pitch.penalty_area_x, share = ramp_down(up * line.ball.x, box + 5.0f, box + 20.0f), home_place = std::min(8.0f, along - up * w.shape().places[i(man)].x);
    if (home_place > metres) metres += (((1.0f - share) * 100.0f) * (home_place - metres)) / 100.0f;
  }
  if (!held) metres += ramp_up(std::fabs(own.z - line.place.z), 3.0f, 8.0f) * 4.0f;
  line = line_at(metres + by_level(kMetresMore, d.level));
  memory.line_way = line.way;

  Vec3 target = w.runs_free ? near_place : line.place;
  if (std::fabs(target.x) > pitch.goal.line - 1.5f) target.x = sign_of(target.x) * (pitch.goal.line - 1.5f);
  if (std::fabs(target.z) > pitch.half_width - 1.5f) target.z = sign_of(target.z) * (pitch.half_width - 1.5f);
  const int32_t other = held ? t.holder : t.other_nearest;
  memory.side = is_player(other) ? ClosingIn{closing_situation(c, man, other)}.beside(target, memory.side, true) : 0.0f;
  return target;
}

// Whether he comes by a bend to the place where he meets the one with the ball.
bool Delaying::lay_way(CloserOrder& order) const {
  const auto by = [&](const std::optional<Vec3>& corner) {
    if (corner) order.corner = {own, *corner, order.target}, order.corners = 3;
    return corner.has_value();
  };
  if (w.runs_free || by(corner_on_way_back(w, man, order.target)) || c.helped(2)) return false;
  if (by(corner_for_presser(c, man, order.target))) return order.bends = true, false;
  return order.bends = has_open_way(w, d.ball_in_tenth) && by(corner_to_meet(c, man, order.target));
}

// Whether he begins with a sprint at the ball, and when that ends.
void Delaying::rush(const Vec3& target, float way) {
  const float away = angle(attack, direction(own, target));
  const auto calm_down = [&] { memory.rushes = false, memory.rush_room = 0.0f; };
  if (memory.frames != 0) {
    if (memory.rushes && (level_squared(ball, own) < 16.0f || (away > 75.0f && square(t.ball_velocity.z) + square(t.ball_velocity.x) > kAtRest))) calm_down();
    return;
  }
  const bool holds_back = t.instructions[6] != 0;
  const float along = up * ball.x, ahead = along - up * own.x, back = up * t.own_lines().back;
  if (away > 75.0f || c.path->drops.position[0].y >= 0.0f || ahead < (holds_back ? 3.5f : 12.0f) || along <= back + 10.0f || along <= t.pitch.goal.line * -0.45f) return;
  const int32_t frames = held ? 10 : frames_to_pass(*c.path, ball);
  Vec3 step;
  go(step, wrapped_degrees(way), per_frame(24.4f, t.rate));
  const float to_ball = sign_of(ball.x - own.x), rest = ball.x - ((std::fabs(step.x) * to_ball) * static_cast<float>(frames) + own.x);
  if (outnumbered()) {
    if (along <= back + 15.0f) return;
  } else {
    float most = holds_back ? 5.0f : 8.0f;
    if ((up * t.lines[i(1 - t.side)].back + 5.0f > along && ahead < 10.0f && square(holds_back ? 5.0f : 12.0f) > level_squared(own, ball)) || c.plays_at[i(man)] == whom) most += 3.0f;
    if (ahead <= most && (std::fabs(to_ball - sign_of(rest)) >= kAtRest || std::fabs(rest) < 6.5f)) return;
  }
  memory.rushes = true;
  if (static_cast<uint32_t>(w.restart_frames) <= static_cast<uint32_t>(t.rate * 10.0f) && !holds_back) memory.rush_room = 2.0f;
}

bool Delaying::is_on_line(const Vec3& target, float way, bool still) const {
  const float to_post = [&] {
    const PitchMeasures& pitch = t.pitch;
    const float x = (((pitch.goal.line - pitch.goal_area_x) * 50.0f) / 100.0f + pitch.goal_area_x) * sign_of(-up * pitch.goal.line);
    return direction(ball_in(0), {x, 0.0f, 0.0f});
  }();
  const float carried = way_of_carrier();
  const Line at = line_at(1.0f);
  const bool watching = watches(action(me));
  const float from_way = off(wrapped_degrees(way), carried), from_post = off(wrapped_degrees(to_post), carried);
  const float box = 5.0f - t.pitch.penalty_area_x;
  if (from_way < (box > up * ball.x ? 40.0f : 30.0f) && from_post > 60.0f && from_post < 100.0f) {   // he runs beside the ball: will it come near him?
    const int32_t half = rate >> 1;
    Vec3 end = own;
    go(end, wrapped_degrees(way), 20.0f);
    const std::optional<Vec3> now = foot_on(own, end, ball_in(0)), then = foot_on(own, end, ball_in(half));
    const float least = watching ? 2.4f : 1.2f;
    if (now && then && level_squared(own, *then) >= least * least && (!held || has_way(t.holder) || level_squared(own, *now) >= 4.0f)) {
      const float most = ((watching ? 1.75f : 1.0f) + per_frame(16.0f, t.rate) * static_cast<float>(half)) + (std::sqrt(w.pitch->distance_squared(whom, me)) >= 3.0f ? 1.2f : 0.0f);
      if (level_squared(own, *then) > most * most) return false;
    }
  }
  if (off(wrapped_degrees(attack), carried) < 40.0f && !(w.kept->metres(me) < 5.0f)) return false;
  Vec3 from = at.ball, to = at.ball;
  go(from, wrapped_degrees(wrapped_degrees(memory.line_way + 180.0f)), level(ball_in(0), at.ball) * 0.6f);
  go(to, wrapped_degrees(memory.line_way), 100.0f);
  const std::optional<Vec3> foot = foot_on(from, to, own);
  if (!foot) return false;
  const float aside = level(own, *foot);
  float along = level(at.ball, *foot), most = 3.0f;
  Vec3 end = ball_in(0);
  go(end, wrapped_degrees(memory.line_way), 100.0f);
  if (const std::optional<Vec3> on_it = foot_on(ball_in(0), end, own)) along = level(ball_in(0), *on_it), most = ramp_up(along, 4.5f, 7.0f) * 1.5f + 3.0f;
  const float share = -t.pitch.penalty_area_x > up * at.ball.x ? 0.0f : ramp_up(along, 1.0f, 6.5f);
  float least = (ramp_up(along, 1.75f, 4.0f) * 1.4f + 1.2f) + ramp_up(level(ball_in(0), at.ball), 1.4f, 3.5f);
  const float kmh = ball_kmh();
  if (still) least += ramp_down(kmh, 12.5f, 16.0f) * 1.4f;
  least += action(me) == kWatches ? 0.5f : 0.0f;
  float width = (most - least) * share + least;
  if ((!still || kmh > 11.0f) && !in_lane(own, ball_in(0), c.ball_way, 2.5f, 2.0f) && action(me) == kRuns && off(way, attack) > 100.0f && angle(way, c.ball_way) < 30.0f && angle(way, facing(me)) < 60.0f)
    width = std::min(3.0f, width);
  return aside <= width && (along <= (up * own.x > up * target.x ? 15.0f : 4.0f) || off(to_post, way) < 110.0f);
}

bool Delaying::may_stay(const Vec3& target, float to_end, float way) const {
  if (has_whom()) {
    const Vec3& his = w.place(whom);
    if (std::fabs(own.x - his.x) < 3.0f && off(direction(own, target), direction(his, target)) < 90.0f) return false;
    if (about_to_shoot()) return false;
  }
  if (shuts_out_chosen() && pass_is_open()) return false;
  if ((gait_stands(gait(me)) || speed(me) >= 6.8f) && level_squared(own, target) < 1.44f) return true;
  bool still = false;
  if (held) {
    const int32_t g = gait(t.holder);
    const bool runs = g == 3 || g == 4;
    still = gait_stands(g) || (runs && !has_way(t.holder) && ball_kmh() < 16.0f);
    if (keeps_ball(t.holder) && g != kGaitStands && !(runs && !has_way(t.holder) && speed(t.holder) < 5.0f) && to_end > 2.0f) {
      if (w.kept->metres(me) > 4.0f && angle(he(t.holder).wants_to, home) >= 90.0f && (off(way, home) >= 65.0f || off(w.pitch->bearing[i(me)][i(whom)], home) <= 90.0f)) return false;
      if (w.walker(whom).pace == kFast) return false;
    }
  } else if (!has_whom() || w.kept->metres(whom) >= 3.0f || angle(facing(whom), attack) < 60.0f) {
    return false;
  }
  if (is_on_line(target, way, still)) return true;
  const PitchMeasures& pitch = t.pitch;
  return off(way, home) < 75.0f && -pitch.penalty_area_x - ((pitch.goal.line - pitch.penalty_area_x) * (action(me) == kWatches ? 60.0f : 65.0f)) / 100.0f > up * own.x;
}

// He has to hurry. `at`: who has the ball, or is taken to have it.
bool Delaying::sprints(const Vec3& target, float to_end, float way, int32_t at, bool open, bool quick) const {
  const bool holds_back = t.instructions[6] != 0;
  const float dx = std::fabs(own.x - target.x), dz = std::fabs(own.z - target.z), room = memory.rush_room, along = up * ball.x;
  if (quick && to_end > 1.5f) return true;
  if (!is_player(at)) {
    const float box = t.pitch.penalty_area_x, most = holds_back ? ramp_up(along, -(box * 0.9f - 5.0f), -(box * 0.6f)) * 0.6f + 2.5f : 2.5f;
    if (dx > most + room || (dz >= 4.0f && dx < 3.0f)) return true;
    if (!(t.pitch.goal.line * (holds_back ? -0.25f : -0.1f) > along) || to_end <= 2.5f) return false;
    const float goes = angle(c.ball_way, home);
    return goes < 30.0f || (goes > 45.0f && goes < 135.0f && t.own_lines().middle > up * line.ball.x);
  }
  const bool he_sprints = has_whom() && w.walker(whom).pace == kFast;
  if (angle(c.ball_way, attack) <= 90.0f) {
    if (off(way, attack) <= 60.0f && dx > (he_sprints ? 2.0f : 3.0f) + room) return true;
    if (has_whom() && dz > 2.5f && angle(c.ball_way, way) < 100.0f) return true;
    return to_end > (he_sprints ? 3.0f : 4.0f);
  }
  if (!memory.rushes && along_pitch(way, 45.0f)) return dz >= (he_sprints ? 1.0f : 2.3f);
  if (off(way, attack) <= 40.0f) return dx > room + 2.8f && !open;
  const float most = c.players[i(me)].way_pace == kFast && off(w.moves_to(me), way) <= 10.0f ? 110.0f : 115.0f;
  return off(wrapped_degrees(direction(ball, own)), carrier_way) > most || to_end > (has_whom() ? 2.1f : 4.0f) || dx > (he_sprints ? 2.5f : 3.5f) + room;
}

// A pace below a sprint, near his place or before a bend.
int32_t Delaying::slower(int32_t pace, const Vec3& next, float to_end, float way, bool may, bool kicking) const {
  const Walker& now = w.walker(me);
  const int32_t after = std::min(now.next + 1, now.way.count - 1);
  const float to_next = direction(own, next);
  bool slow = false;
  if (now.next != after) {
    const Vec3 then = after < 0 ? Vec3{} : now.way.point[i(after)];
    slow = off(direction(next, then), to_next) >= 40.0f && level_squared(own, next) <= 2.0f && (gait_stands(gait(me)) || speed(me) < 11.0f);
  } else {
    slow = off(wrapped_degrees(way), carrier_way) < 20.0f && !across_pitch(way, 30.0f) && !may;
  }
  const bool walks = c.players[i(me)].way_pace == 1;
  const float near = walks ? 0.9f : 0.5f, middle = walks ? 1.8f : 1.0f;
  if (near > to_end) pace = 1;
  else if (angle(facing(me), memory.line_way) < 60.0f || off(way, attack) >= 80.0f) pace = middle > to_end ? 2 : pace;
  else if (middle * middle > level_squared(ball, own) || kicking) pace = 2;
  return slow ? std::min(pace, 2) : pace;
}

void Delaying::choose_manner(CloserOrder& order, bool meets) {
  const Vec3& target = order.target;
  const Walker& now = w.walker(me);
  Vec3 next = next_on_way(now), end = next;
  if (order.corners != 0) {
    const WayPoints points = way_points({.corners = order.corners, .corner = order.corner});
    next = points.point[points.count > 1], end = points.point[i(points.count - 1)];
  }
  const float way = direction(own, next), to_end = level(own, end), far = level(own, target);
  int32_t at = t.holder;
  bool asked = false;
  if (!held && has_whom() && keeps_ball(whom) && angle(memory.line_way, he(whom).wants_to) < 100.0f) at = whom, carrier_way = he(whom).wants_to, asked = true;
  rush(target, way);

  const Seat seat = w.seat(Phase::defending, man);
  const bool open = has_open_way(w, d.ball_in_tenth);
  bool may = !(seat.row == 2 && !t.men[i(man)].switches_at_once && up * own.x > 0.0f && off(attack, way) >= 135.0f && !(shut_out() == w.set_on && top_level()));
  if (t.line_mode) may = true;
  if (const float along = up * ball.x; along > up * t.own_lines().offside + 10.0f && !t.told(13) && along > 10.0f - t.pitch.penalty_area_x && open && is_player(at) && !meets &&
                                       end.x * up > up * own.x + 2.0f && t.men[i(man)].rank_from_line != 1)
    may = false, order.pace = 2;
  if (w.runs_free) may = true;
  const bool may_sprint = may;
  bool quick = false, kicking = false;
  if (has_whom()) {
    if (about_to_shoot()) quick = may = true;
    const MarkPlayer& does = he(whom);
    kicking = sends_ball(action(whom)) && static_cast<uint32_t>(does.touch) - static_cast<uint32_t>(w.frames(0.05f)) < static_cast<uint32_t>(does.played);
  }
  if (shuts_out_chosen() && pass_is_open()) quick = true;

  if (!may_stay(target, to_end, way)) {
    if (action(me) == kRuns) order.action = kRuns;
    const bool faces_him = has_whom() && angle(facing(whom), w.pitch->bearing[i(whom)][i(me)]) < 25.0f && level_squared(ball, own) < 100.0f && ball.x * up + 1.0f > up * own.x;
    if (may && !(faces_him && ((to_end < 2.0f && now.pace < kFast) || asked)) && sprints(target, to_end, way, at, open, quick)) order.pace = kFast;
  }
  if (order.pace != kFast) order.pace = slower(order.pace, next, to_end, way, may_sprint, kicking);

  if (d.level / 100 < 2 && order.pace == kFast) order.pace = 3;
  order.pace = std::min(order.pace, far < 0.8f ? 1 : far < 1.7f ? 2 : far < 2.1f ? 3 : 4);
  if (far >= 5.0f && seat.row != 0 && !(seat.row == 1 && far < 10.0f)) order.pace = spared_pace(w, man, target, order.pace);
  if (order.pace == kFast) {
    order.action = kRuns;
  } else if (order.pace < 3) {
    order.action = kWatches;
  } else if (has_whom()) {
    const float from_ball = level(own, ball);
    if ((from_ball > 6.0f && off(way, direction(own, ball)) < 60.0f) || up * own.x > up * ball.x) order.action = kRuns;
    else if (angle(way, facing(whom)) < 20.0f && from_ball < 3.0f && angle(facing(whom), home) < 40.0f && up * own.x > up * w.place(whom).x - 1.0f) order.action = kRuns;
  }
  if (is_tired(c, man)) order.action = kRuns;
}

// Somebody else is between the ball and the goal, or it is not near the side.
bool Delaying::is_covered() const {
  if (t.pitch.penalty_area_half_width > std::fabs(ball.z) && !outnumbered()) return true;
  const float way = static_cast<float>((static_cast<double>(ball.z) * 0.3 + 90.0) * static_cast<double>(up) * -1.0);
  for (int32_t n = 0; n < kShapeMen; ++n)
    if (const int32_t mate = t.player(n); mate != me && mate != w.keeper && in_lane(w.place(mate), ball, way, t.pitch.half_width / 5.0f, t.pitch.goal.line)) return true;
  return false;
}

Vec3 Delaying::looks() {
  const PitchMeasures& pitch = t.pitch;
  const Vec3 goal{-up * pitch.goal.line, 0.0f, 0.0f}, now = ball_in(0), soon = ball_in(rate / 5);
  const auto beyond = [&](float way, float metres) {
    Vec3 out = own;
    go(out, wrapped_degrees(way), metres);
    return out;
  };
  Vec3 look = soon;
  const float to_ball = direction(goal, soon), apart = off(direction(goal, own), to_ball), more = memory.in_line ? 5.0f : 0.0f, metres = memory.in_line ? 1.0f : 0.0f;
  memory.in_line = up * soon.x + metres > up * own.x && more + 30.0f > apart;
  if (memory.in_line) look = own, go(look, to_ball, 5.0f);
  Vec3 end = now;
  go(end, wrapped_degrees(c.ball_way), 4.0f);
  if (const std::optional<Vec3> foot = foot_on(now, end, own);
      foot && (1.0f - math::table_sine(ramp_up(level(now, own), 0.8f, 3.5f) * 90.0f + 90.0f, 1.0f)) * 0.8f + 1.0f > level(own, *foot))
    look = now;

  if (!has_whom() || level(line.place, w.place(whom)) >= 10.0f || is_covered()) return look;
  const float way = memory.line_way;   // he keeps both the opponent and the way past himself in view
  Vec3 his_view = now;
  go(his_view, wrapped_degrees(facing(whom)), 100.0f);
  if (std::fabs(ball.z) > pitch.penalty_area_half_width) {
    const float side = sign_of(ball.z), turned = std::fmax(0.0f, std::fabs(now.x) - pitch.penalty_area_x) * 4.0f + 110.0f;
    if (cross(beyond(way - (side * 80.0f) * up, 1.0f), beyond(way + (side * 100.0f) * up, 100.0f), now, his_view)) look = beyond(way + (side * turned) * up, 5.0f);
    return look;
  }
  const bool one_side = angle(facing(me), way - 120.0f) <= angle(facing(me), way + 120.0f);
  if (!cross(beyond(way + 90.0f, one_side ? 2.0f : 8.0f), beyond(way - 90.0f, one_side ? 8.0f : 2.0f), now, his_view) || std::fabs(own.x) - 3.0f <= std::fabs(w.place(whom).x)) return look;
  const Vec3 ahead = beyond(facing(me), 2.0f), left = beyond(way - 120.0f, 5.0f), right = beyond(way + 120.0f, 5.0f);
  return level(ahead, left) <= level(ahead, right) ? left : right;
}

int32_t Delaying::style(int32_t pace) const {
  const float from_ball = level_squared(own, ball);
  if (from_ball >= 144.0f) return 2;
  if (is_tired(c, man)) return 1;
  if (held) {
    if (!has_way(me) || from_ball <= 42.25f) return 0;
    int mates = 0;
    for (int32_t n = 0; n < kShapeMen; ++n)
      if (const int32_t mate = t.player(n); mate != w.keeper && w.on_pitch(mate).takes_part && in_fan(w.place(mate), own, home, 180.0f, 5.0f, 0.0f)) ++mates;
    return mates > 1;
  }
  const bool faces_him = has_whom() && std::sqrt(w.pitch->distance_squared(whom, me)) < 10.0f && angle(facing(whom), w.pitch->bearing[i(whom)][i(me)]) < 20.0f;
  return !(faces_him && pace != kFast);
}
}  // namespace

CloserOrder delay(const CloserSight& sight, int man, DelayMemory& memory) {
  Delaying s(sight, man, memory);
  if (memory.whom != s.whom && s.has_whom()) memory.first_x = s.held ? s.w.place(s.whom).x : s.ball.x;
  memory.whom = s.whom;
  s.carrier_way = s.way_of_carrier();
  s.line = s.line_at(1.0f), s.near_place = s.line.place, s.far_line = s.line_at(8.0f);
  const auto covers = std::ranges::find(s.t.men, kCovers, &ShapeMan::task);
  s.first = covers - s.t.men.begin() == man;

  CloserOrder order;
  order.early = true;
  order.target = s.place();
  const bool meets = s.lay_way(order);
  s.choose_manner(order, meets);
  order.looks_at = s.looks();
  order.style = s.style(order.pace);
  ++memory.frames;
  return order;
}

Vec3 place_on_line(const CloserSight& sight, int man, int32_t whom, float metres) {
  DelayMemory unused;
  return Delaying(sight, man, unused, whom).line_at(metres).place;
}

}  // namespace pes::match
