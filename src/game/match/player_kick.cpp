#include "match/player_kick.h"

#include <algorithm>
#include <cmath>

#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/kick_break.h"
#include "match/kick_choice.h"
#include "match/kick_clip_rules.h"
#include "match/player_move_rules.h"
#include "match/player_step_on.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kNoRunUp = 4389;       // KickFit::run_up_clip

bool header(int32_t type) { return kick_type(type).technique <= 1; }

class Kicking {
 public:
  Kicking(KickMemory& memory, const PlayerMovement& motion, const KickAround& around, MatchRandom& random)
      : k(memory), p(motion), around(around), view(around.view), s(around.view.around), animation(s.animation), random(random) {}

  void frame(const KickOrder* order);  // 0x140719F20 with what comes before it in a frame
  KickResult result;

 private:
  KickMemory& k;
  const PlayerMovement& p;
  const KickAround& around;
  const KickView& view;
  const MoveSituation& s;
  const anim::AnimationData& animation;
  MatchRandom& random;
  bool taken = false;   // the command of this frame

  float rate() const { return s.match.rate; }
  int32_t frames(float of_60) const { return frames_of(of_60, rate()); }
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, rate()); }
  int32_t played() const { return s.clip_frames; }
  int32_t touch_frame(int32_t clip) const { return frame_of(animation.info.touches.at(clip).frame); }
  int32_t cancel_frame(int32_t clip, size_t number) const { return frame_of(animation.info.cancels.at(clip, number).frame); }
  bool passes(int32_t frame) const { return comes_past(frame, around.clip_seconds, around.clip_speed, rate()); }
  Vec3 ball_in(int32_t match_frames) const { return s.ball.point(match_frames).position; }
  Vec3 last_step() const { return p.position - p.position_before; }
  const KickType& type() const { return kick_type(k.type); }
  bool running_up() const { return k.step == KickStep::running_up; }
  bool head_below(int32_t part) const { return s.head.y <= s.height / 180.0f * kBodyHeights[static_cast<size_t>(part)]; }

  void enter(KickStep step) { k.step_before = k.step, k.step = step; }
  void leave_for(int32_t action) { result.leaves_for = action, result.feet.lets_go = true; }
  float direction_of_kick(int32_t match_frames) const {
    return k.command.wish.note.aim.y >= 0.0f ? direction(ball_in(match_frames), k.command.wish.note.aim) : math::wrapped_degrees(k.command.direction);
  }
  void spin(float to, int32_t in, bool long_way = false) { result.spin = {.to = to, .frames = in, .long_way = long_way}; }
  void glide_to_plan(int32_t in, const Vec3& last) { result.glide = {.to = k.plan.place, .frames = in, .first = last_step(), .last = last}; }

  void start(const KickOrder& order);     // 0x14071AB70
  void run_up(const KickOrder* order);    // 0x14071A250
  bool threatened() const;
  bool accept(const KickOrder& order);    // 0x1407253D0
  bool aim_past_goal_line(const Vec3& aim);  // 0x140726AD0
  void draw_to_ball(bool enters);         // 0x140727230
  void choose_manner();                   // 0x1407205F0
  void go_on();                           // 0x14071B350
  void meet_ball();
  bool swing_past();
  void lead_foot();
  int32_t may_go_from(int32_t leave, int32_t out) const;  // 0x14071CAC0
  StepOn steps() const { return {s, p, around.next, around.clip_seconds, around.clip_speed, view.help.by_user}; }
  bool step_on();
  void stepping_on();
  int32_t clip() const;
};

KickPlan plan_of(const KickFit& found, int32_t clip, const PlayerMovement& motion, const MoveSituation& s) {
  const float rate = s.match.rate;
  const Vec3 own = motion.position - motion.position_before;
  KickPlan plan{.place = found.place, .facing = found.facing, .play_speed = 1.0f, .skipped = static_cast<float>(found.skipped) / rate, .frames = found.frames,
                .second_touch = found.second_touch, .steady = found.steady, .nearly = found.type == kNoKick && found.nearly != kNoKick, .mirrored = found.mirrored};
  if (found.steady) {
    plan.step_after = own;
    if (kmh_from(std::sqrt(own.x * own.x + own.y * own.y + own.z * own.z), rate) > 24.0f) {
      const float length = std::sqrt(own.x * own.x + own.y * own.y + own.z * own.z);
      plan.step_after = scaled(scaled(own, 1.0f / length), 24000.0f / (rate * 3600.0f));
    }
  } else {
    const Vec3 after = math::turned(step_at_touch(s.animation, clip, found.mirrored, 0, 1.0f, s.height / 180.0f, rate), found.facing);
    plan.step_after = scaled(after, 0.5f) + scaled(own, 0.5f);
  }
  return plan;
}

// What was found becomes the kick. False when the clip table has no movement for it.
bool take(const KickFit& found, const KickSituation& wanted, KickMemory& k, const PlayerMovement& motion, const KickView& view, MatchRandom& random, int32_t* clip = nullptr) {
  const KickRules rules(wanted, motion, view, random);
  const int32_t nearly = found.keeps_up ? kNoKick : found.nearly;
  const int32_t type = found.type == kNoKick ? nearly : found.type;
  const int32_t row = rules.row_of(wanted.action, type, found.height, found.in_run, wanted.look_turn, found.mirrored);
  if (!rules.has_clip(row, found.column)) return false;
  const int32_t chosen = rules.clip_of(row, found.column, found.mirrored);
  if (clip) *clip = chosen;
  k.type = static_cast<int16_t>(type), k.height = static_cast<int8_t>(found.height), k.column = static_cast<int8_t>(found.column), k.in_run = found.in_run;
  k.look_turn = wanted.look_turn;
  k.aim = found.aim;
  return true;
}
void take_plan(const KickFit& found, int32_t clip, KickMemory& k, const PlayerMovement& motion, const KickView& view) {
  k.plan = plan_of(found, clip, motion, view.around);
  k.run_up_clip = found.run_up_clip, k.run_up_facing = found.run_up_facing, k.run_up_frames = found.run_up_frames;
}

// Coming from the movements, a dribble or the way to the ball. 0x1407266B0
bool may_begin(const PlayerMovement& p, const KickView& view, const KickMemory& k) {
  const MoveSituation& s = view.around;
  const float rate = s.match.rate;
  const PitchMeasures& pitch = s.match.pitch;
  if (std::fabs(p.position.x) > pitch.goal.line - 3.0f && pitch.goal.half_width + 3.0f > std::fabs(p.position.z)) {   // the goal is between him and the ball
    const float side = p.position.x <= 0.0f ? -1.0f : 1.0f, front = pitch.goal.line * side, back = side * pitch.net_back_at_ground, wide = pitch.goal.half_width;
    const Vec3 ball = s.ball.point(frames_of(16.0f, rate) + 1).position;
    const std::array<Vec3, 4> net = {{{front, 0, wide}, {back, 0, wide}, {back, 0, -wide}, {front, 0, -wide}}};
    for (size_t n = 0; n < 3; ++n)
      if (cross(p.position, ball, net[n], net[n + 1])) return false;
  }
  if (s.match.phase != 3 || s.match.restart != 1) {
    const float metres = s.kmh * 0.2777778f + rate * length(s.ball.step(0, rate));
    if (level_squared(p.position, s.ball.point(0).position) > square((metres + metres) / 3.0f + 2.0f)) return false;
  }
  if (body_part(s.head.y, s.height / 180.0f) < 5) return false;
  switch (s.action) {
    case 2: case 3: case 6: return may_leave_movement(s.animation, p.clip, s.clip_frames, rate);
    case 4: case 5: return !view.dribble_holds;
    case kAirPass: case kGroundPass: case kShot: return k.step == KickStep::running_up || k.step == KickStep::looking_again;
    case 7: case 16: case 17: case 18: case 21: return true;   // the trap, the stagger, the fall, the skill move and the dodge were asked before (`take_action`)
    default: return false;   // actions that are not ported
  }
}

// What a decision within the kick sees: his memory may have changed since the frame began.
KickView seen_with(const KickMemory& k, const PlayerMovement& p, const KickView& view, MatchRandom& random) {
  KickView seen = view;
  if (is_open_play_kick(view.around.action)) kick_in_memory(seen.now.kicker, k, p, view, random);
  seen.first_frame = k.first_frame, seen.power_before = k.power_before, seen.run_up_facing = k.run_up_facing;
  seen.runs_up = is_open_play_kick(view.around.action) && k.step == KickStep::running_up;
  return seen;
}

// The step of the wish; a header has no movement for a controlled shot.
KickStep step_for(KickWish wish, int32_t type) { return header(type) && wish == KickWish::controlled_shot ? step_of(KickWish::shot) : step_of(wish); }

int32_t Kicking::clip() const {
  const KickRules rules(KickSituation{}, p, view, random);
  const int32_t row = rules.row_of(s.action, k.type, k.height, k.in_run, k.look_turn, k.plan.mirrored);
  return rules.has_clip(row, k.column) ? rules.clip_of(row, k.column, k.plan.mirrored) : -1;
}

void Kicking::frame(const KickOrder* order) {
  if (k.step == KickStep::entering) {
    k.most_power = 0;
    if (order) k.command = order->command, k.aim_kind = order->aim_kind;
  } else if (order && order->action == s.action && accept(*order)) {
    k.command = order->command, k.aim_kind = order->aim_kind;
    taken = true;
  }
  switch (k.step) {
    case KickStep::entering: start(order ? *order : KickOrder{.action = s.action, .aim_kind = k.aim_kind, .command = k.command, .look_at = {}}); break;
    case KickStep::broken_off:
      if (const int32_t out = frame_of(animation.info.ends.at(p.clip).blend_out), last = static_cast<int32_t>(animation.info.cancels.of(p.clip).size());
          played() >= out - 1 || played() >= may_go_from(last > 0 ? cancel_frame(p.clip, static_cast<size_t>(last - 1)) : out, out))
        leave_for(2);
      break;
    case KickStep::running_up: run_up(order); break;
    case KickStep::stepping_on: stepping_on(); break;
    case KickStep::changed: enter(k.next); break;
    default: go_on(); break;
  }
  if (k.since_change < 255) ++k.since_change;
  if (k.step == KickStep::entering) leave_for(2);
}

void Kicking::start(const KickOrder& order) {
  const KickStep wish = step_of(kick_wish(order.action, order.aim_kind, order.command));
  if (k.replaces_kick) {
    KickStep step = k.next;
    if (step == KickStep::running_up) {
      k.next = wish;
      glide_to_plan(view.touch_frame - frames(10) + k.plan.frames - played(), last_step());
    } else {
      draw_to_ball(false);
    }
    k.direction = direction_of_kick(frames(60) / 3 + k.plan.frames + 1);
    enter(step);
    k.replaces_kick = false, k.was_replaced = true;
    return;
  }
  if (k.run_up_clip != kNoRunUp) {
    enter(KickStep::running_up);
    k.power_taken = k.command.power;
    result.clip = ClipStart{.clip = k.run_up_clip, .mirrored = k.plan.mirrored != 0, .fade = 0.2f};
    glide_to_plan(k.run_up_frames + k.plan.frames, k.plan.step_after);
    if (k.run_up_frames > 0) spin(k.run_up_facing, k.run_up_frames);
    k.direction = direction_of_kick(k.run_up_frames + 1 + k.plan.frames);
    k.next = wish;
    k.facing_before = p.facing, k.run = last_step(), k.stance = p.facing;
    return;
  }
  if (clip() < 0) return leave_for(2);
  k.command.wish.note.aim = k.aim;
  enter(step_for(static_cast<KickWish>(wish), k.type));
  draw_to_ball(k.enters);
  k.changes = 0, k.since_change = 255, k.begun_in = s.match.frame;
  choose_manner();
}

// 0x140727230
void Kicking::draw_to_ball(bool enters) {
  const int32_t chosen = clip();
  if (chosen < 0) return;
  const KickPlan& plan = k.plan;
  k.direction = direction_of_kick(plan.frames + 1);
  k.turned_from = p.facing, k.turned_share = 0;
  if (s.last_action == 4 || s.last_action == 7) {   // a turn of the step before is still in his body
    k.turned_from = k.facing_before;
    if (const auto turns = animation.info.turns.of(p.clip); !turns.empty() && turns[0].angle != 0) {
      const float now = static_cast<float>(played()), from = static_cast<float>(frame_of(turns[0].from)), to = static_cast<float>(frame_of(turns[0].to));
      const float half = static_cast<float>(frame_of(turns[0].to - turns[0].from)) * 0.5f;
      const float share = now <= from || now >= to + half ? 0.0f : now < from + half ? ramp_up(now, from, from + half) : now <= to ? 1.0f : ramp_down(now, to, to + half);
      k.turned_share = ramp_up(angle(k.facing_before, p.facing), 45.0f, 135.0f) * share;
    }
  }
  if (enters) k.facing_before = p.facing, k.run = last_step();
  result.way = math::wrapped_degrees(p.facing + k.look_turn);

  const float speed = plan.play_speed, until = static_cast<float>(plan.frames);
  float fade = slow_fade(p, s, around.frames_since, std::min((until - 1.0f) / rate() / speed, 0.13333334f));
  if (type().contact_group == 2) fade = std::min(fade, 0.25f);
  fade = std::min(fade, (until + 1.0f) / rate() / speed);
  float from = plan.skipped;
  if (!plan.second_touch) {
    const float early = static_cast<float>(animation.info.touches.at(chosen).frame) / 30.0f - until / rate() * speed;
    if (early > 0.0f) from = (early - plan.skipped) + plan.skipped;
  }
  result.clip = ClipStart{.clip = chosen, .mirrored = plan.mirrored != 0, .fade = fade, .speed = speed, .from = from};

  glide_to_plan(plan.frames + 1, plan.step_after);
  BodyOrder::Glide& glide = *result.glide;
  const KickRules rules(KickSituation{}, p, view, random);
  const bool jumps = rules.touch_in_jump(chosen);
  const auto from_now = [&](int32_t frame) {
    return std::max(static_cast<int32_t>(static_cast<float>(frame_of(frame) - static_cast<int32_t>(rate() * plan.skipped + 0.5f)) / speed + 0.5f), 0);
  };
  const int32_t lands = jumps ? from_now(animation.info.jumps.at(chosen).to) : 0;
  if (animation.info.touches.of(chosen).size() <= 1) {
    glide.drag = 0.99f;
    if (type().technique == 7 || (in(k.type, 132, 133) && !jumps)) {
      glide.slide = frames(10), glide.settle = frames(10);
    } else if (jumps) {
      glide.slide = lands - plan.frames, glide.settle = frames(10);
    } else if (type().contact_group <= 1 && type().technique == 9) {
      glide.settle = frames(20);
    } else if (one_of(k.type, {73, 137})) {
      glide.slide = frames(10), glide.settle = frames(30);
    } else if (!k.in_run) {
      glide.settle = frames(5);
    } else {
      glide.most_change = 1.0f;
    }
  }
  if (jumps && !plan.nearly) {   // to the ball, as high as the jump allows
    const float ball = ball_in(plan.frames + 1).y, clips = ball_from_body(animation, chosen, plan.mirrored != 0, 0, s.height / 180.0f).y;
    const float most = rules.jumps_further(chosen, k.type, k.height, k.in_run != 0, ball, clips);
    result.lift = LiftOrder{.height = ball - clips > most ? most : std::max(-most, ball - clips), .from = from_now(animation.info.jumps.at(chosen).from) + 1, .until = lands + 1, .top = plan.frames + 1, .curved = true};
  }
  const float turns = math::turn(0.0f, math::wrapped_degrees(animation.info.touches.at(chosen).body_angle * (plan.mirrored ? -1.0f : 1.0f)));
  const float rest = math::turn(p.facing, plan.facing);
  spin(plan.facing, plan.frames + 1, turns * rest < 0.0f && std::fabs(turns - rest) > 90.0f);
  result.feet.stands = {.facing = plan.facing, .turn = FeetOrder::Stand::Turn::with_spin};
  result.feet.meets = {.ball = ball_in(plan.frames + 1), .facing = plan.facing};
}

// 0x1407205F0
void Kicking::choose_manner() {
  const KickAbilities& a = view.abilities;
  const bool strong_foot = a.left_footed == (k.plan.mirrored != 0) || a.weak_foot == 3;
  const bool short_hop = view.now.kicker.short_hop;
  const auto becomes = [&](KickStep manner) { enter(manner), k.next = manner; };
  if (a.has(Skill::KnuckleShot) && (k.step == step_of(KickWish::shot) || k.next == step_of(KickWish::shot)) && k.type == 65 && k.height == 0 && k.in_run && strong_foot &&
      angle(k.facing_before, k.direction) < 50.0f && kmh_from(length(s.ball.step(0, rate())), rate()) < 30.0f && random.chance(short_hop ? 100 : 10))
    return becomes(KickStep::knuckle_shot);
  const int32_t chosen = result.clip ? result.clip->clip : p.clip;
  if (strong_foot && a.has(Skill::RisingShot) && (one_of(chosen, {2394, 2397, 2398, 2405, 2407, 2408}) ? random.chance(30) || view.now.special_action || short_hop : one_of(chosen, {2396, 2406})))
    return becomes(KickStep::rising_shot);
  // The goalkeeper stands in the way, not close to his goal.
  if (k.command.chip || k.step != step_of(KickWish::shot) || k.command.power >= 0.75f || !on_pitch(view.other_keeper) || !view.keeper_distance) return;
  const float to_goal = std::sqrt(view.goal_squared), to_keeper = *view.keeper_distance;
  if (to_keeper <= to_goal * 0.6f || to_goal <= to_keeper) return;
  if (angle(direction(p.position, s.players[static_cast<size_t>(view.other_keeper)].position), k.direction) >= 22.5f) return;
  int32_t percent = 0;
  if (type().technique != 0) {
    if (in(k.type, 65, 66) && k.height >= 2 && to_goal > 10.0f && to_goal < 30.0f && angle(k.facing_before, k.direction) < 100.0f) percent = 20;
  } else {
    if (to_goal > 5.0f && to_goal < 12.0f && angle(k.facing_before, k.direction) < 120.0f) percent = 20;
    if (a.has(Skill::Heading)) percent *= 2;
  }
  if (random.chance(percent)) becomes(KickStep::past_keeper);
}

// One of the three nearest opponents comes, or is, near the place where the ball will be.
bool Kicking::threatened() const {
  const int32_t left = std::clamp(k.run_up_frames + k.plan.frames - played(), 0, 249);
  const Vec3 ball = ball_in(left + 1);
  const float near = k.was_replaced ? 2.5f : 4.0f;
  for (size_t n = 0; n < 3; ++n) {
    const int32_t other = s.opponents[n].player;
    if (!on_pitch(other)) continue;
    const MoveNeighbour& him = s.players[static_cast<size_t>(other)];
    if (near * near > level_squared(him.position, ball)) return true;
    const Vec3 way = scaled(him.step, static_cast<float>(left)), off = him.position - ball;
    const float a = way.z * way.z + way.x * way.x;    // where his way crosses that circle, as shares of the way: 0x140A907C0
    if (a == 0.0f) continue;
    const float b = way.y * off.y + way.x * off.x + way.z * off.z, d = b * b - (off.y * off.y + off.x * off.x + off.z * off.z - near * near) * a;
    const auto on_way = [](float share) { return share >= 0.0f && share <= 1.0f; };
    if (std::fabs(d) < 0.00000011920929f) {
      if (on_way(-(b / a))) return true;
    } else if (d > 0.0f) {
      const float root = std::sqrt(d);
      if (on_way((-b - root) / a) || on_way((root - b) / a)) return true;
    }
  }
  return false;
}

void Kicking::run_up(const KickOrder* order) {
  k.run_up_seconds = 1.0f / rate() + k.run_up_seconds;
  if ((k.plan.mirrored != 0) != p.mirrored)
    result.clip = ClipStart{.clip = p.clip, .mirrored = k.plan.mirrored != 0, .fade = 0.1f, .speed = 1.0f, .from = around.clip_seconds + 1.0f / rate()};
  const float power = order ? order->command.power : 0.0f;
  const bool starts = [&] {
    if (played() + 1 >= k.run_up_frames) return true;
    if (k.power_taken < power && power != 0.0f && k.power_taken < 0.75f && type().contact_group != 2 && view.help.by_user) return false;
    const bool threat = threatened();
    if (k.was_replaced || (s.action == kShot && s.match.ball_owner == s.player)) {
      if (!threat) return false;
    } else {
      const bool rises = k.power_taken < power || (power == 0.0f && k.frames_final <= 0);
      if (rises && (k.power_taken <= 0.75f || !threat)) return false;
      const int32_t next = static_cast<int32_t>(k.next);
      const float far = next >= 4 && next <= 11 && !one_of(next, {7, 9, 10}) ? 25.0f : 30.0f;
      if (type().contact_group > 1 && !threat && far * far <= level_squared(p.position, k.command.wish.note.aim) && k.power_taken >= 0.3f) return false;
    }
    KickOrder again{.action = s.action, .aim_kind = k.aim_kind, .command = k.command, .look_at = p.position};
    go(again.look_at, math::wrapped_degrees(k.stance + k.look_turn), 10.0f);
    enter(KickStep::looking_again);
    KickView seen = view;
    if (result.glide) seen.glide_extra.reset();   // a way that was ordered in this frame has not moved him yet
    const bool found = look_for_kick(again, k, p, seen, random);
    enter(KickStep::running_up);
    return found;
  }();
  if (power != 0.0f) k.power_taken = power;
  if (starts) {
    k.run_up_clip = kNoRunUp, k.run_up_frames = 0;
    k.enters = false;
    start(order ? *order : KickOrder{.action = 0});   // without a command in this frame his step is none of the kicks' while the manner is chosen
    k.enters = true;
    enter(k.next);
  }
  if (power == 0.0f) ++k.frames_final;
}

// A shot of a ball beside the goal goes where the ball can still pass the line.
bool Kicking::aim_past_goal_line(const Vec3& aim) {
  const Vec3 ball = ball_in(view.touch_frame - played());
  const float to_line = s.attack_side > 0 ? 90.0f : 270.0f;
  if (ball.x * s.attack_side <= s.match.pitch.goal.line - 1.3f || s.match.pitch.goal.half_width <= std::fabs(ball.z)) return false;
  if (angle(direction(ball, aim), to_line) <= 45.0f) return false;
  const Vec3 way = aim - ball;
  k.aim = ball + scaled(way, 1.0f / length(way));
  return true;
}

// The command of this frame while he is already in the kick. What the present movement can do as well is taken over; otherwise he looks for another one as long
// as there is time. False: it is not taken.
bool Kicking::accept(const KickOrder& asked_for) {
  KickOrder order = asked_for;
  order.ignores_opponents = order.dives = false;   // counts when he begins, not here
  const int32_t left = static_cast<int32_t>(static_cast<float>(touch_frame(p.clip) - played()) / k.plan.play_speed + 0.5f);
  if (left <= 0) return false;
  const KickType now = type();
  const bool upright = !header(k.type);
  KickView seen = seen_with(k, p, view, random);
  KickSituation wanted = judge_kick(order, p, seen, random);
  k.power_before = order.command.power;
  if (order.command.as_aimed) k.most_power = std::max(k.most_power, order.command.power);

  // What the present movement cannot do.
  bool turns = false, stronger = false, other = false, may_change = false;
  const KickRules rules(wanted, p, seen, random);
  const int32_t row = rules.row_of(s.action, k.type, k.height, k.in_run, k.look_turn, k.plan.mirrored);
  if (rules.has_clip(row, k.column)) {
    const int32_t present = rules.clip_of(row, k.column, k.plan.mirrored);
    const float body = animation.info.touches.at(present).body_angle * (k.plan.mirrored ? -1.0f : 1.0f);
    const float goes = math::wrapped_degrees(k.plan.facing + turn_between(body, column_angle(k.column, k.plan.mirrored)));
    float most = upright ? 22.5f : 45.0f;
    if (special_header(k.type)) most *= 0.5f;
    const float off = std::fabs(math::turn(goes, wanted.direction));
    turns = off > most || (k.column == 7 && k.plan.mirrored && off > 0.0f);
  }
  if (order.action != kShot || wanted.wish == KickWish::chip_shot) {
    if (now.contact_group == 0) stronger = wanted.length > 20.0f;
    else if (now.contact_group == 1) stronger = wanted.length > 30.0f;
    else if (now.contact_group == 2 && wanted.length < 15.0f && s.match.frame - k.begun_in > 3 && k.type != 97 && !in(k.type, 100, 104)) return false;
  } else if (now.contact_group == 0) {
    stronger = wanted.shot_kmh > 65.0f;
  } else if (now.contact_group == 1) {
    stronger = wanted.shot_kmh > 75.0f;
  } else if (now.contact_group == 2 && (now.technique == 2 || now.technique == 3) && wanted.wish != KickWish::controlled_shot) {
    stronger = wanted.shot_kmh > 85.0f;
  } else if (one_of(row, {2053, 2059}) && rules.has_clip(row, k.column)) {
    stronger = wanted.ball_kmh_at_touch <= 30.0f && wanted.opponent_distance > 2.5f && wanted.power >= 0.4f && s.kmh < 22.0f;
  }
  KickStep asked = step_of(wanted.wish);
  if (k.step != asked) {
    other = true;
    const auto wish_is = [&](KickWish a, KickWish b = KickWish::unknown) { return wanted.wish == a || wanted.wish == b; };
    switch (static_cast<int32_t>(k.step)) {
      case 1: if (wish_is(KickWish::turned_pass)) other = false; break;
      case 2: may_change = wish_is(KickWish::through_pass, KickWish::through_air); break;
      case 3: may_change = wish_is(KickWish::through_air); break;
      case 5:
        if (wish_is(KickWish::high)) other = false;
        may_change = wish_is(KickWish::low_cross);
        break;
      case 9: may_change = wish_is(KickWish::controlled_shot, KickWish::chip_shot); break;
      case 12: case 13:
        if (wish_is(KickWish::shot)) other = false, asked = k.step;
        break;
      case 16: may_change = true, other = k.next != asked; break;
      default: break;
    }
  }
  const auto controlled = [&](int32_t type) { return header(type) && asked == step_of(KickWish::controlled_shot) ? step_of(KickWish::shot) : asked; };
  const auto take_over = [&] {
    k.aim = wanted.aim;
    if (wanted.action == kShot && !wanted.as_aimed) aim_past_goal_line(wanted.aim);
    return true;
  };
  if (!turns && !stronger && !other) {
    if (!running_up()) enter(controlled(k.type));
    return take_over();
  }

  const bool passes_through = asked == step_of(KickWish::through_pass) || asked == step_of(KickWish::through_air);
  if (!passes_through && (!wanted.ball_moves || (!stronger && !turns)) && k.step == step_of(KickWish::turned_pass) && in(k.type, 119, 120)) return false;
  const float extra = k.height >= 2 ? 5.0f : 0.0f;
  if (!stronger) {
    if (left < frames(extra + 5.0f)) return false;
    if (left < frames(extra + 10.0f)) wanted.foot = only(p.mirrored);
  }
  const bool in_time = left >= frames(extra + 5.0f) && k.since_change >= frames(3);
  bool again = in_time && !(other && !may_change) && !one_of(now.technique, {5, 6, 7, 11});
  if (again && one_of(now.technique, {2, 3, 4, 12}) && one_of(k.column, {2, 15, 17}) && turns && left < frames(60) / 5) again = false;
  if (played() - static_cast<int32_t>(rate() * k.plan.skipped + 0.5f) > s.match.frame - s.match.touch_frame) again = false;
  if (!stronger && !other && k.changes >= 2) again = false;
  if (k.changes >= 5) again = false;
  if (again) {
    const auto clip_for = [&](const KickFit& f) {
      const int32_t r = rules.row_of(wanted.action, f.type, f.height, f.in_run, wanted.look_turn, f.mirrored);
      return f.type != kNoKick && rules.has_clip(r, f.column) ? rules.clip_of(r, f.column, f.mirrored) : -1;
    };
    KickFit found = choose_kick(wanted, p, seen, random);
    int32_t chosen = clip_for(found);
    if (chosen < 0 && found.reason != kTooSlow && found.reason != kSidewaysTooSlow && s.action == kGroundPass && wanted.length > 20.0f) {
      wanted.distance = std::max(wanted.distance - 10.0f, 15.0f), wanted.length = std::max(wanted.length - 10.0f, 15.0f);
      found = choose_kick(wanted, p, seen, random);
      chosen = clip_for(found);
    }
    if (chosen >= 0) {
      take(found, wanted, k, p, view, random);
      if (chosen == p.clip && found.mirrored == p.mirrored && !k.plan.nearly && !running_up()) {
        k.direction = direction(ball_in(k.plan.frames + 1), k.aim);
        enter(controlled(k.type));
        return true;
      }
      take_plan(found, chosen, k, p, view);
      if (!running_up() || k.run_up_frames <= 0) {
        draw_to_ball(false);
        result.feet.lets_go = true, result.feet.meets->takes_spot = true;
        enter(KickStep::changed);
        k.next = controlled(k.type);
        k.direction = direction(ball_in(k.plan.frames + 1), k.aim);
        ++k.changes, k.since_change = 0;
        return true;
      }
      glide_to_plan(k.run_up_frames + k.plan.frames - played(), k.plan.step_after);
      if (k.run_up_frames > played()) spin(k.run_up_facing, k.run_up_frames - played());
      k.next = asked;
      return true;
    }
  }
  if (turns || other) return false;
  if (stronger && order.action != kShot) {
    if (now.contact_group == 2) {
      if (wanted.length < 14.0f) return false;
    } else if (wanted.length > (now.contact_group == 1 ? 60.0f : now.technique == 8 ? 37.5f : 30.0f)) {
      return false;
    }
  }
  return take_over();
}

// From this frame on he may leave the movement: a run goes on to the clip's end when it leads where he wants to go anyway.
int32_t Kicking::may_go_from(int32_t leave, int32_t out) const {
  if (s.match.phase == 2 || s.match.ball_dead) return out;
  // Not included: a shot of his that somebody else has touched within the last 8/60 s counts as well.
  if (s.action == kShot && s.match.touch_player == s.player && s.match.touch_kind == 5 && kmh_from(length(s.ball.step(0, rate())), rate()) >= 35.0f) return out;
  if (!k.in_run || !one_of(around.work, {0, 1, 17}) || around.next.speed == 4) return leave;
  if (around.next.speed == 0) return out;
  if (angle(direction(p.position, around.next.target), direction({}, last_step())) < 22.5f && s.kmh >= 16.0f) return out;
  return level(p.position, around.next.target) < 0.3f ? out : leave;
}

void Kicking::go_on() {
  const int32_t now = played(), out = frame_of(animation.info.ends.at(p.clip).blend_out);
  if (now >= out - 1) return leave_for(2);
  if (in(k.type, 119, 120)) {   // 0x140718530
    if (now >= cancel_frame(p.clip, 0)) {
      if (now + 1 >= out || level_squared(p.position, around.next.target) < 9.0f) return leave_for(2);
      result.missing = true;
    }
  }
  const auto cancels = animation.info.cancels.of(p.clip);
  const auto follows = animation.info.follows.of(p.clip);
  // Not included: he does not step on either while the ball rests with somebody (0x140A53F90; a restart or a goalkeeper, probable).
  if (around.next.speed != 0 && s.match.phase != 2 && !s.match.ball_dead) {
    std::optional<int32_t> steps_at;
    if (header(k.type)) {
      if (cancels.size() >= 2) steps_at = frame_of(cancels[0].frame);
    } else if (follows.size() == 1) {
      steps_at = frame_of(follows[0].frame);
    }
    if (steps_at && passes(*steps_at) && step_on()) {
      enter(KickStep::stepping_on);
      k.plan.frames = 0;
      return;
    }
  }
  if (taken) k.command.wish.note.aim = k.aim;
  const int32_t leave = std::max(cancels.empty() ? out : frame_of(cancels.back().frame), k.plan.frames);
  const KickBreak spoiled = around.spoilers == nullptr || now >= may_go_from(leave, out)
                                ? KickBreak::none
                                : kick_break({.around = s, .kick = k, .motion = p, .others = *around.spoilers, .touch = view.touch_frame, .has_movement = clip() >= 0});
  if (now >= may_go_from(leave, out) || spoiled == KickBreak::gives_up) return leave_for(s.match.ball_owner == s.player ? 4 : 2);
  if (spoiled == KickBreak::misses && swing_past()) return;
  lead_foot();
  meet_ball();
}

// The kick is spoiled: he swings past the ball. False when there is no such movement; then the kick goes on. 0x14071BA3B
bool Kicking::swing_past() {
  constexpr int32_t kSwingsPast = 2252;   // row of the clip table, with the next one for a kick in the run
  const KickRules rules(KickSituation{}, p, view, random);
  const int32_t row = kSwingsPast + (k.in_run != 0), column = closest_column(animation.choices, row, math::turn(k.facing_before, k.direction) * (p.mirrored ? -1.0f : 1.0f));
  if (!rules.has_clip(row, column)) return false;
  const int32_t next = rules.clip_of(row, column, p.mirrored);
  result.clip = ClipStart{.clip = next, .mirrored = k.plan.mirrored != 0, .fade = 0.2f, .speed = k.plan.play_speed,
                          .from = static_cast<float>(std::max(0, touch_frame(next) + played() - view.touch_frame)) / rate()};
  enter(KickStep::broken_off);
  k.plan.frames = 0, k.plan.nearly = true, k.type = 150, k.look_turn = 0;
  result.ends_glide = true, result.feet.lets_go = true;
  return true;
}

// His foot goes to the ball, which may still come another way than he thought.
void Kicking::lead_foot() {
  const auto touches = animation.info.touches.of(p.clip);
  const anim::Touch meets = animation.info.touches.at(p.clip);
  const int32_t now = played(), touch = touches.size() == 2 ? touch_frame(p.clip) : view.touch_frame;
  if (k.plan.second_touch || meets.reach_to <= 0 || now > touch) return;
  const bool backheel = in(p.clip, 2764, 2767);  // a guess: four clips that take another point of the foot
  if (touches.size() != 2 && frame_of(meets.reach_from) <= now + 1)
    result.feet.starts = {.swings = true, .spot = backheel && one_of(k.type, {2, 4, 6, 7}) ? 2 : backheel && one_of(k.type, {11, 13, 15}) ? 0 : 10};
  result.feet.ball_moves = ball_in(touch - now);
}

// The touch counts unless the ball has been touched since the kick began; a movement with two touches goes on with his own first one.
void Kicking::meet_ball() {
  const auto touches = animation.info.touches.of(p.clip);
  if (k.plan.nearly || touches.empty() || !passes(k.plan.second_touch ? k.plan.frames : touch_frame(p.clip))) return;
  const int32_t since = s.match.frame - s.match.touch_frame, began = played() - static_cast<int32_t>(rate() * k.plan.skipped + 0.5f);
  result.meets = since < 0 || since > began || (touches.size() >= 2 && s.match.touch_player == s.player);
}

bool Kicking::step_on() {
  const std::optional<float> way = steps().begin(result, 0.3f, 1.0f);
  if (way) result.way = way;
  return way.has_value();
}

void Kicking::stepping_on() {
  const StepOn::End end = steps().go_on(result);
  if (!end.now) return;
  leave_for(2);
  if (end.speed_class) result.speed_class = end.speed_class;
}
}  // namespace

void kick_in_memory(Kicker& kicker, const KickMemory& k, const PlayerMovement& motion, const KickView& view, MatchRandom& random) {
  const KickRules rules(KickSituation{}, motion, view, random);
  kicker.motion = {k.type, k.height, k.column, static_cast<int8_t>(k.in_run)}, kicker.clip_request = static_cast<uint8_t>(k.step);
  kicker.clip_known = k.type >= 0 && rules.has_clip(rules.row_of(view.around.action, k.type, k.height, k.in_run != 0, k.look_turn, k.plan.mirrored != 0), k.column);
  kicker.run = k.run, kicker.run_direction = k.facing_before, kicker.facing_at_kick = k.direction;
  kicker.approach = k.run_up_seconds, kicker.turned_from = k.turned_from, kicker.turned_share = k.turned_share, kicker.stance = k.stance;
}

bool look_for_kick(const KickOrder& order, KickMemory& k, const PlayerMovement& motion, const KickView& view, MatchRandom& random) {
  const MoveSituation& s = view.around;
  const bool in_kick = is_open_play_kick(s.action);
  if (!may_begin(motion, view, k) || k.looked_in == s.match.frame || (in_kick && order.aim_kind == kAimClearance)) {
    k.power_before = order.command.power;
    return false;
  }
  if (!in_kick) k.plan = {};
  const KickView seen = seen_with(k, motion, view, random);
  KickSituation wanted = judge_kick(order, motion, seen, random);
  const KickFit found = choose_kick(wanted, motion, seen, random);
  k.power_before = order.command.power;
  if (s.match.frame - k.first_frame > frames_of(60.0f, s.match.rate)) k.first_frame = s.match.frame;
  int32_t clip = -1;
  if (!take(found, wanted, k, motion, view, random, &clip)) return false;
  take_plan(found, clip, k, motion, view);
  k.replaces_kick = in_kick && s.action != wanted.action;
  if (k.replaces_kick) k.next = k.step == KickStep::running_up ? KickStep::running_up : step_of(wanted.wish);
  if (!in_kick) k.next = KickStep::entering;
  k.looked_in = s.match.frame;
  return true;
}

KickResult kick_frame(const KickOrder* order, KickMemory& memory, const PlayerMovement& motion, const KickAround& around, MatchRandom& random) {
  Kicking kicking(memory, motion, around, random);
  kicking.frame(order);
  if (kicking.result.leaves_for) {
    const int32_t left_with = end_kick(memory, motion, around);
    if (!kicking.result.speed_class) kicking.result.speed_class = left_with;
  }
  return kicking.result;
}

bool may_leave_kick_for_skill(const KickMemory& k, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate) {
  if (k.step == KickStep::running_up || k.step == KickStep::looking_again) return true;
  const int32_t type = k.type < 0 ? 39 : k.type, height = k.type < 0 ? 0 : k.height, technique = kick_type(type).technique;
  if (one_of(clip, {1807, 1808, 1809, 1810, 1811, 1814, 1818, 1819, 1820, 1821, 1822, 1833, 1857, 1865}) || type == 26 || (type == 18 && height <= 5)) return false;
  if (technique == 7 ? clip != 2393 : one_of(technique, {1, 5, 6})) return false;
  if (type != 73 && type != 124 && !(type >= 135 && type <= 137)) return true;
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, rate); };
  const auto jumps = animation.info.jumps.of(clip);
  const int32_t touch = frame_of(animation.info.touches.at(clip).frame);
  const bool in_air = !jumps.empty() && frame_of(jumps.front().from) < touch && touch < frame_of(jumps.front().to);
  return height < 2 && !in_air && frame_of(animation.info.cancels.at(clip).frame) > 0 && touch - clip_frames >= frames_of(6.0f, rate);
}

bool may_stagger_in_kick(const KickMemory& k, int32_t clip, bool in_the_air) {
  if (k.step == KickStep::running_up || k.step == KickStep::looking_again) return true;
  const int32_t type = k.type < 0 ? 39 : k.type, height = k.type < 0 ? 0 : k.height, technique = kick_type(type).technique;
  if (one_of(clip, {1808, 1810, 1814, 1819, 1821, 1833, 1865}) || type == 26 || (type == 18 && height <= 5)) return false;
  if (technique == 7 ? clip != 2393 : one_of(technique, {1, 5, 6})) return false;
  if (type == 73 || type == 124 || (type >= 135 && type <= 137)) return false;
  return technique <= 1 || !in_the_air;
}

bool may_duel_in_kick(const KickMemory& k, const anim::AnimationData& animation, int32_t clip, int32_t until_touch, bool in_the_air, float rate) {
  if (k.step == KickStep::running_up || k.step == KickStep::looking_again) return true;
  if (in_the_air || one_of(clip, {1807, 1809, 1811, 1818, 1820, 1822, 1857}) || !may_stagger_in_kick(k, clip, false)) return false;
  return anim::match_frames(animation.info.cancels.at(clip).frame, 1.0f, rate) > 0 && until_touch >= frames_of(3.0f, rate);
}

ShotStyle shot_style(const KickMemory& k, int32_t action) {
  if (action != kShot) return {};
  const bool foot = !header(k.type);   // a header keeps only the last one
  return {.controlled = foot && k.step == step_of(KickWish::controlled_shot), .like_free_kick = foot && k.step == KickStep::knuckle_shot,
          .bounces_at_keeper = k.step == KickStep::past_keeper, .no_spin = foot && k.step == KickStep::rising_shot};
}

int32_t end_kick(KickMemory& k, const PlayerMovement& p, const KickAround& around) {
  const MoveSituation& s = around.view.around;
  const Vec3 last = p.position - p.position_before, coming = last - around.earlier_step + last;
  const float kmh = kmh_from(std::sqrt(coming.z * coming.z + coming.x * coming.x), s.match.rate);
  int32_t left_with = kmh > 5.0f ? (kmh > 11.0f ? (kmh > 19.0f ? 4 : 3) : 2) : 0;
  if (k.step == step_of(KickWish::turned_pass)) left_with = s.kmh > 11.0f ? (s.kmh > 16.0f ? 4 : 3) : 2;
  const KickMemory none;
  if (!k.replaces_kick) {
    k.type = none.type, k.height = none.height, k.column = none.column, k.in_run = none.in_run, k.look_turn = none.look_turn;
    k.run_up_clip = none.run_up_clip, k.run_up_frames = none.run_up_frames, k.stance = none.stance, k.was_replaced = none.was_replaced;
  }
  k.power_before = k.most_power = k.run_up_seconds = 0, k.frames_final = 0;
  k.step_before = k.step, k.step = KickStep::entering;
  return left_with;
}

}  // namespace pes::match
