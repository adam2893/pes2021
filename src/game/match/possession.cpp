#include "match/possession.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/ball_plans.h"
#include "match/gait.h"
#include "match/kick_order.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/press.h"

namespace pes::match {
namespace {

constexpr int32_t kDribblesSteadily = 5, kTraps = 7, kStaggers = 16, kSkill = 18, kDodges = 21;
constexpr int32_t kFlicksUp = 26;    // the skill move that lifts the ball over his own head
constexpr int32_t kRunsFreely = 2;   // a task
constexpr float kFarthest = 30.0f * 30.0f;

float apart(float a, float b) { return std::fabs(turn_between(a, b)); }

// He stands between the ball and the owner, who is right behind him, and takes it. 0x140A17E50
bool is_in_front(const BallRival& him, const BallOwner& o) {
  const Vec3 there = math::turned(him.place - o.place, against(o.facing)), ball = math::turned(o.ball_next - o.place, against(o.facing)), from_him = math::turned(o.ball_next - him.place, against(him.facing));
  return apart(o.facing, him.facing) < 61.875f && there.z > 0.1f && ball.z > there.z && std::fabs(there.x) < 0.3f && from_him.z > 0.0f && from_him.z < 1.0f && std::fabs(from_him.x) < 0.3f &&
         him.action == kTraps;
}

// He is on the owner's way to the ball, nearer to it, and will have it 0.2 s before him. 0x140A17E50
bool comes_first(const BallComer& him, const BallOwner& o, float rate) {
  const float far = level(o.place, o.ball_next);
  return in_lane(him.place, o.place, direction(o.place, o.ball_next), 0.8f, far) && apart(him.facing, direction(him.place, him.meets)) <= 10.0f && o.frames - him.frames > static_cast<int32_t>(rate * 0.2f) &&
         far > level(him.place, o.ball_next) * 1.1f;
}

// Off balance he keeps it as long as nobody is clearly nearer.
bool loses_off_balance(const BallOwner& o, float rate) {
  if (!o.touched_last) return true;
  if (!o.at_ball) return false;
  const float far = level(o.place, o.ball_next), his = level(o.at_ball->place, o.ball_next), to_ball = direction(o.place, o.ball_next);
  const Vec3 step = expected_step(o.step, o.facing, o.gait, rate);
  if (kmh_from(math::turned(step, against(o.facing)).z, rate) < 13.5f) {
    if (apart(to_ball, o.facing) > 67.5f || far > his + 0.5f || far > 2.5f) return true;
    return far > his && (o.at_ball->action == kTraps || is_open_play_kick(o.at_ball->action));
  }
  return apart(math::direction_degrees(step), to_ball) > 78.75f || far > his + 1.5f || far > 6.0f;
}

// The ball has met something. He keeps it if it was a mere touch and it has hardly changed its way, or if whoever it met cannot use it.
bool loses_by_hit(const BallOwner& o, const BallHit& hit, float rate) {
  if (runs_with_ball(o.action) && o.touch > o.frame && hit.since > o.touch) return false;   // he still reaches it with this step
  const float to_ball = direction(o.place, o.ball), speed = std::sqrt(square(hit.way.x) + square(hit.way.z)) * 3.6f;
  if (!hit.mere || apart(to_ball, o.facing) >= 130.0f) return true;
  if (hit.by_owner && hit.owner_before) return speed >= 25.0f;
  if (is_open_play_kick(o.action)) return true;
  if (hit.by_mate && hit.owner_before) return speed >= 17.0f && hit.change >= 7.0f;
  if (speed >= 15.0f && hit.change >= 5.0f) return true;
  const float way = math::direction_degrees(hit.way), from_front = apart(way, o.facing), from_step = apart(way, math::direction_degrees(expected_step(o.step, o.facing, o.gait, rate)));
  const bool to_owner = level(hit.place, hit.ball_soon) + 0.5f > level(o.place, hit.ball_soon) && (from_front < 45.0f || from_step < 45.0f);
  const bool behind_him = apart(to_ball, o.facing) < 90.0f && apart(to_ball, hit.facing) > 90.0f && (from_front < 90.0f || from_step < 45.0f) && apart(way, hit.facing) > 90.0f;
  return !(to_owner || behind_him) || o.ball.y >= 1.0f;
}

}  // namespace

bool loses_ball(const BallOwner& o, float rate) {
  const float far = level(o.place, o.ball);
  if (o.action == kStaggers || o.action == kDodges) return loses_off_balance(o, rate) || o.far_squared > kFarthest;
  if (o.action == 15 || o.action == 17) return true;
  const bool kicks = is_open_play_kick(o.action);
  if (kicks && o.lets_go) return true;
  if (std::sqrt(o.far_squared) <= 1.5f ? o.beside && is_in_front(*o.beside, o) : std::ranges::any_of(o.comers, [&](const BallComer& him) { return comes_first(him, o, rate); })) return true;
  if (kicks && o.touch != 0 && static_cast<int32_t>(rate * 0.1f) + o.touch < o.frame) return true;
  if (o.hit && (o.hit->mere || !o.hit->by_owner)) return loses_by_hit(o, *o.hit, rate) || o.far_squared > kFarthest;
  if (runs_with_ball(o.action)) {
    const float behind = apart(direction(o.place, o.ball), o.facing);
    if (behind > (o.action == kDribblesSteadily ? 120.0f : 90.0f)) {
      if (o.way == o.facing && far > 1.5f) return true;
      const float share = behind <= 90.0f ? 0.0f : behind >= 168.75f ? 1.0f : (behind - 90.0f) / 78.75f;
      if (far > (o.hit ? 1.0f : 4.0f - share * 3.0f)) return true;
    }
  } else if (o.action == kSkill && o.skill == kFlicksUp && o.frame >= o.ends - 1) {
    return true;   // the ball is in the air above him, and he runs after it as anybody else would
  }
  return o.far_squared > kFarthest;
}

namespace {
constexpr int32_t kLofted = 3, kShotTouch = 5, kCarries = 16;
constexpr bool passed(int32_t touch) { return (touch >= 1 && touch <= kLofted) || touch == kCarries; }

// The next to play it belongs to the side that did not have it, and he is not so much sooner there that it would count as his. 0x1404F4BE0
bool still_theirs(const FreeBall& b, float rate) {
  constexpr float kHigh = 1.5f;
  const auto second = static_cast<int32_t>(rate);
  const float ahead = b.attack_side * b.next_place.x;
  const bool high = b.place.y > kHigh;
  if (ahead > -28.0f && !(ahead < 22.0f)) return false;
  int32_t sooner = ahead > -28.0f && !high ? second / 2 : second;
  if (b.keeps_goal) sooner += 2 * second;
  const bool pass = passed(b.touch_kind);
  if (pass && high && b.peak > kHigh && b.touch_side == 1 - team_of(b.next.player) && level_squared(b.first.place, b.next.place) < 64.0f) return true;
  if (b.plays_it) sooner /= 2;
  if (pass && b.since < second && !b.plays_it &&
      (apart(math::direction_degrees(b.velocity), b.way_to_next) > 35.0f || b.next_squared > 2.89f)) return true;
  if (static_cast<float>(sooner) + b.next.frames > b.first.frames) return true;
  return high && !b.plays_it && level(b.next.place, b.next_place) + 12.0f > level(b.first.place, b.next_place);
}
}  // namespace

int32_t side_with_ball(const FreeBall& b, float rate) {
  if (b.since < static_cast<int32_t>(rate) / 6) return passed(b.touch_kind) && b.touch_side <= 1 ? b.touch_side : b.side;
  if ((b.since - 2) % 5 != 0 || b.touch_kind == kShotTouch || (b.touch_kind == kLofted && b.cross && !b.bounced)) return b.side;
  if (!on_pitch(b.next.player) || !on_pitch(b.first.player)) return b.side;
  return team_of(b.next.player) == b.side || !still_theirs(b, rate) ? team_of(b.next.player) : b.side;
}

namespace {
int32_t side_with_ball(const MatchState& state, const MoveMatch& match) {
  const BallControl& control = state.control;
  if (on_pitch(control.owner)) return team_of(control.owner);
  const BallPath& path = state.ball_path.published;
  const auto man = [&](int32_t p) { return FreeBall::Man{p, state.plans[static_cast<size_t>(p)].listed, state.motion[static_cast<size_t>(p)].position}; };
  FreeBall b{.side = state.history.side, .since = match.frame - control.touch_frame, .touch_kind = control.touch_kind, .touch_side = on_pitch(control.touch_player) ? team_of(control.touch_player) : 2,
              .cross = state.ball_report.published.kick.aim_kind == kTaskCross, .bounced = path.bounced, .peak = path.peak.y, .place = path.point(0).position, .velocity = path.velocity,
              .next_place = state.next_play.place};
  if (const int32_t next = state.next_play.expected; on_pitch(next)) {
    const PlayerAction& does = state.actions[static_cast<size_t>(next)];
    b.next = man(next), b.next_squared = state.distances.squared[static_cast<size_t>(next)], b.way_to_next = state.distances.from_ball[static_cast<size_t>(next)];
    b.keeps_goal = next == match.goalkeepers[static_cast<size_t>(team_of(next))], b.attack_side = attack_sign(next);
    b.plays_it = does.kind == kTraps || (is_open_play_kick(does.kind) && does.kick.step != KickStep::broken_off);
    for (int32_t p = 0; p < kPlayers; ++p) {
      if (state.bodies[static_cast<size_t>(p)].now.clip < 0 || team_of(p) == team_of(next)) continue;
      if (const FreeBall::Man him = man(p); !on_pitch(b.first.player) || him.frames < b.first.frames) b.first = him;
    }
  }
  if (const int32_t side = side_with_ball(b, match.rate); side <= 1) return side;
  int32_t nearest = 0;   // at the very beginning
  for (int32_t p = 1; p < kPlayers; ++p)
    if (level_squared(state.motion[static_cast<size_t>(p)].position, b.place) < level_squared(state.motion[static_cast<size_t>(nearest)].position, b.place)) nearest = p;
  return team_of(nearest);
}
}  // namespace

namespace {
// Of the lofted pass that was the last touch: it is meant for the front of the goal, from far enough up the pitch. 0x140A18940
// shortcut: the kicker's foremost man counts where he is a frame after the kick; keep the lines of the frame before when a cross from the edge of that zone differs.
bool goes_before_goal(const MatchState& state, const MoveMatch& match) {
  constexpr int32_t kLoftedPass = 3;
  const BallControl& last = state.control;
  const KickRecord& kick = state.ball_report.published.kick;
  if (last.touch_kind != kLoftedPass || !on_pitch(last.touch_player) || kick.aim_kind != kTaskCross) return false;
  const float up = attack_sign(last.touch_player);
  return up * kick.note.aim.x > std::min(up * lines_of(state, match, static_cast<size_t>(team_of(last.touch_player))).front - 10.0f, match.pitch.goal.line * 0.5f);
}

// What the record of a touch says besides (+56, +64, +69). `how`: after a pass the side of the one who gets it, 2 without one; of a ball that he keeps, how he goes on with it: 0 and 1 he stops, 2 at his
// pace, 3 across its way, 4 sprints, 6 a skill move; off the goal the Obstacle. `number`: of the skill move, 151 without one; of a lofted pass 3 and 4 for a cross, the second from further out, 5 for a punt.
// 0x140A18940. Not included: a touch in a one-two, a close dribble, a trap with the chest (the names are guesses).
void describe(BallHistory::Touch& touch, const MatchState& state, const MoveMatch& match) {
  constexpr int32_t kThroughPass = 2, kLofted = 3, kDribbled = 6, kTrapped = 7, kObstacle = 14, kSkillMove = 18, kStopsAhead = 9, kStopsToGoal = 10, kNoMove = 151;
  const BallReport& ball = state.ball_report.published;
  if (touch.kind == kObstacle) touch.how = static_cast<int32_t>(ball.hit);
  if (!on_pitch(touch.player)) return;
  const PlayerAction& he = state.actions[static_cast<size_t>(touch.player)];
  if (touch.kind >= 1 && touch.kind <= kLofted) {
    touch.how = on_pitch(ball.kick.receiver) ? team_of(ball.kick.receiver) : 2;
    touch.lifted = touch.kind == kThroughPass && ball.kick.low_loft == 0;
    if (touch.kind != kLofted) return;
    if (touch.cross) touch.number = attack_sign(touch.player) * touch.place.x < match.pitch.penalty_area_x - 6.0f ? 4 : 3;
    if (he.kind == kPunt) touch.number = 5;
  } else if (touch.kind == kDribbled || touch.kind == kTrapped) {
    const bool tricks = he.kind == kSkillMove;
    touch.number = tricks ? he.skill.number : kNoMove;
    touch.how = tricks ? 6 : he.task == kStopsAhead ? 0 : he.task == kStopsToGoal ? 1 : in(he.kind, 5, 6) ? 3 : he.pace == 4 ? 4 : 2;
  }
}
}  // namespace

void remember_ball(MatchState& state, const MoveMatch& match) {
  const BallControl& control = state.control;
  auto& [touches, runs, side] = state.history;
  const bool touched = (on_pitch(control.touch_player) || control.touch_kind != 0) && (touches[0].player != control.touch_player || touches[0].frame != control.touch_frame);
  if (touched) {
    std::copy_backward(touches.begin(), touches.end() - 1, touches.end());
    const Vec3 before = as_recorded(state.ball.last_velocity);
    const bool changed = level_squared(as_recorded(state.ball_path.published.velocity), before) > 2.7777781f;
    touches[0] = {control.touch_player, control.touch_frame, control.touch_kind, state.ball_path.published.point(0).position, control.touch_turn, control.touch_part, control.touch_restart, goes_before_goal(state, match), changed, before, as_recorded(state.ball_path.published.velocity)};
    describe(touches[0], state, match);
  }
  const int32_t kind = control.touch_kind;
  const bool kicked = touched && !on_pitch(control.owner) && kind != 6 && kind != 7 && !(kind >= 9 && kind <= 14);
  if (runs[0].owner != control.owner) {
    std::copy_backward(runs.begin(), runs.end() - 1, runs.end());
    runs[0] = {control.owner, 0};
  }
  runs[0].frames = kicked ? 1 : runs[0].frames + 1, runs[0].last = match.frame;   // 0x140A3EC80
}

bool keeper_holds_ball(const BallControl& control, const MoveMatch& match) {
  return on_pitch(control.owner) && match.goalkeepers[static_cast<size_t>(team_of(control.owner))] == control.owner && control.held_by(control.owner);
}

void settle_side(MatchState& state, const MoveMatch& match) { state.history.side = side_with_ball(state, match); }

namespace {
void take_from_owner(MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  BallControl& control = state.control;
  const BallReport& report = state.ball_report.published;
  if (!on_pitch(control.owner) || match.phase != 1 || (report.cause == FlightCause::Kick && report.kicked)) return;
  const size_t i = static_cast<size_t>(control.owner);
  const PlayerMovement& motion = state.motion[i];
  const PlayerAction& action = state.actions[i];
  const BallPath& path = state.ball_path.published;
  BallOwner o{.action = action.kind, .lets_go = is_open_play_kick(action.kind) && action.kick.step == KickStep::broken_off, .gait = gait_of(state, i, setting.animation, match.rate), .facing = motion.facing, .way = motion.way, .place = motion.position,
              .step = motion.position - motion.position_before, .ball = path.point(0).position, .ball_next = path.point(1).position,
              .touched_last = control.touch_player == control.owner, .far_squared = state.distances.squared[i]};
  o.frame = frames_played(state.bodies[i], motion.clip, {setting.animation, 1.0f, match.rate});
  o.touch = shown_touch_frame(state, i, setting.animation, match.rate);
  if (action.kind == kSkill) o.skill = action.skill.number, o.ends = anim::match_frames(setting.animation.info.ends.at(motion.clip).blend_out, 1.0f, match.rate);

  const auto seen = [&](size_t p) { return BallRival{.place = state.motion[p].position, .facing = state.motion[p].facing, .action = state.actions[p].kind}; };
  BallRival beside, at_ball;
  float nearest = 0;
  for (size_t p = 0; p < kPlayers; ++p) {
    if (state.bodies[p].now.clip < 0 || team_of(static_cast<int32_t>(p)) == team_of(control.owner)) continue;
    const float to_him = level_squared(state.motion[p].position, o.place);
    if (!o.beside || to_him < nearest) beside = seen(p), nearest = to_him, o.beside = &beside;
  }
  if (const auto p = static_cast<size_t>(state.distances.nearest(team_of(control.owner) == 0)); state.distances.squared[p] < KeptDistances::kNowhere) at_ball = seen(p), o.at_ball = &at_ball;
  std::array<BallComer, kPlayers> comers;
  size_t coming = 0;
  for (size_t p = 0; p < kPlayers; ++p) {
    const PlayerAction& his = state.actions[p];
    const Vec3 place = state.motion[p].position, meets = state.plans[p].at;
    if (state.bodies[p].now.clip < 0 || team_of(static_cast<int32_t>(p)) == team_of(control.owner)) continue;
    if (!on_his_feet(his.kind) && is_open_play_kick(his.kind) && his.kick.step == KickStep::broken_off) continue;
    // shortcut: a player's target stands for the end of his way until the decisions give him one with corners (slice D)
    if (his.task != kPress && (his.task != kRunsFreely || his.pace == 0 || apart(direction(place, his.target), direction(place, meets)) > 10.0f)) continue;
    comers[coming++] = {.place = place, .meets = meets, .facing = state.motion[p].facing, .frames = state.plans[p].frames};
  }
  o.frames = state.plans[i].frames, o.comers = {comers.data(), coming};
  BallHit hit;
  if (control.touch_kind >= 9 && control.touch_kind <= 14) {
    const BallHistory::Touch& last = state.history.touches[0];   // remember_ball() has not seen this frame's yet
    const bool seen = last.player == control.touch_player && last.frame == control.touch_frame;
    hit = {.mere = control.touch_kind == 13, .by_owner = o.touched_last, .owner_before = state.history.touches[seen ? 1 : 0].player == control.owner, .since = match.frame - control.touch_frame,
           .change = control.touch_change, .way = path.velocity, .ball_soon = path.point(static_cast<int>(match.rate * 0.2f + 0.5f)).position};
    if (on_pitch(control.touch_player)) {
      const PlayerMovement& his = state.motion[static_cast<size_t>(control.touch_player)];
      hit.by_mate = !hit.by_owner && team_of(control.touch_player) == team_of(control.owner), hit.place = his.position, hit.facing = his.facing;
    }
    o.hit = &hit;
  }
  if (loses_ball(o, match.rate)) control.owner = kNoPlayer;
}
}  // namespace

void settle_possession(MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  take_from_owner(state, match, setting);
  remember_ball(state, match);
}

}  // namespace pes::match
