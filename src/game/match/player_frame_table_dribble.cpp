#include "match/player_frame_table_dribble.h"

#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/gait.h"
#include "match/kick_solver.h"
#include "match/pitch_math.h"
#include "match/player_frame_stagger.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kDribbles = 4, kAcross = 5;   // as the others see him
constexpr int32_t kDribbled = 6;                // MoveMatch::touch_kind
constexpr int32_t kKeepsBall = 3;               // MoveOrder::kind of a user's player with the ball
constexpr float kReachOfFoot = 0.4f, kReachUpwards = 0.5f;  // metres, 0x1407FB080

float recorded_way(const Vec3& velocity) { return math::direction_degrees(as_recorded(velocity)); }

// How often his own touches of late have turned the ball's way. 0x1407F4EA0
float ways_of_late(const BallHistory& history, int32_t player, const MoveMatch& match) {
  const int32_t oldest = static_cast<int32_t>((match.rate + 0.5f) * 2.5f);
  float ways = 0.0f;
  for (const BallHistory::Touch& touch : history.touches) {
    if (touch.player != player || match.frame - touch.frame >= oldest || touch.kind != kDribbled) break;
    if (touch.turn > 80.0f) ways = ways + (touch.turn < 150.0f ? (touch.turn - 80.0f) / 70.0f : 1.0f);
  }
  return ways;
}

// What he asks for: a user by his stick, the others by where they are sent.
TableOrder table_order(const PlayerOrder& order, const DribbleOrder& ball, const Vec3& place) {
  const bool goes = order.move.speed != 0;
  const float asked = order.stick_way.value_or(goes ? direction(place, order.move.target) : -1.0f);
  return {.move = order.move, .ball = ball, .slides = order.ball_aside, .more_ways = order.more_ways, .asked_way = asked, .next_way = goes ? asked : -1.0f};
}
}  // namespace

TableDribbleFrame::TableDribbleFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting, const DribbleOrder& ball,
                                     const DribbleSituation& view)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)), motion_(state.motion[static_cast<size_t>(around.player)]),
      body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]), ball_(ball), order_(table_order(order, ball_, motion_.position)), view_(view),
      now_(situation()), entry_{order_, action_.table, now_} {
  if (setting.skills.strict) view_.table = &entry_;
}

// shortcut: no skill move, feint or other command of his waits here. In the original these are the computer's decisions as it publishes them; a user's orders never appear there. Slice D sets them.
TableSituation TableDribbleFrame::situation() const {
  const TableDribbleMemory& m = action_.table;
  TableSituation t{.dribble = view_};
  t.ball_to_him = s_.kept.from_ball[static_cast<size_t>(s_.player)], t.ball_distance = s_.kept.metres(s_.player);
  t.touch_part = state_.control.touch_part;
  t.played = s_.clip_frames, t.seconds = view_.clip_seconds, t.touch = action_.touch, t.glide_extra = view_.glide_extra;
  const float began = m.step == TableStep::playing ? static_cast<float>(m.start_frame) / s_.match.rate : 0.0f;
  t.since_start = static_cast<int32_t>((view_.clip_seconds - began) * s_.match.rate + 0.5f);
  t.in_action = action_.by_table != 0, t.other_action = t.in_action ? action_.before : action_.kind;
  t.ways_of_late = ways_of_late(state_.history, s_.player, s_.match);
  t.asked_way = action_.dribble.meant_way, t.way_before = action_.dribble.way_before_step;
  t.gait = s_.players[static_cast<size_t>(s_.player)].gait;
  t.trunk = motion_.position + math::turned(body_.stance.belly, motion_.facing), t.foot = s_.left_foot, t.head = s_.head;
  t.crosses_over = traits_.kicking.has(Skill::CrossOverTurn);
  return t;
}

bool TableDribbleFrame::may_leave(int32_t action) const { return may_leave_table_dribble(action, order_, action_.table, action_.dribble, motion_, now_); }

PlayerFrame TableDribbleFrame::play(std::optional<int32_t>& leaves_for) {
  TableDribbleMemory& m = action_.table;
  const int32_t shown_as = m.shown_as, touch = action_.touch, clip = motion_.clip;
  const bool mirrored = motion_.mirrored;
  const float way_at_touch = m.way_at_touch;
  action_.dribble.goal_way = motion_.way;   // one value in the original, whatever he does
  DribbleResult r = table_dribble(order_, m, action_.dribble, motion_, now_);
  motion_.way = action_.dribble.goal_way, action_.kind = m.shown_as;
  PlayerFrame out{.missing = r.missing};
  leaves_for = r.leaves_for;
  if (leaves_for) action_.speed_class = speed_class_ahead(motion_, s_.match.rate);   // no slot of its own for it: that of 0x1406EEBB0 stays
  if (leaves_for == kDribbles) {
    // shortcut: a clip that began in this very frame is dropped as its touch is; the original leaves it on for the plain dribble to begin from. Add it when a recording shows one.
    if (r.touch && !r.clip) action_.touch = *r.touch;
    return out;
  }
  move(r, leaves_for.has_value());
  if (!r.meets || !r.kick) return out;
  const Vec3 there = motion_.position + math::turned(ball_from_body(s_.animation, clip, mirrored, touch, traits_.size()), way_at_touch), ball = s_.ball.point(1).position;
  if (level(there, ball) < kReachOfFoot && std::fabs(there.y - ball.y) < kReachUpwards) touch_ball(*r.kick, shown_as), out.touches = true;
  return out;
}

PlayerFrame TableDribbleFrame::take_over() {
  action_.dribble.goal_way = motion_.way;
  DribbleResult r = take_over_by_table(order_, action_.table, action_.dribble, motion_, now_);
  motion_.way = action_.dribble.goal_way, action_.kind = action_.table.shown_as;
  move(r, false);
  return {.missing = r.missing};
}

void TableDribbleFrame::move(DribbleResult& r, bool leaves) {
  if (r.clip) motion_.clip = r.clip->clip, motion_.mirrored = r.clip->mirrored, motion_.play_speed = r.clip->speed, action_.touch = 0;
  if (r.touch) action_.touch = *r.touch;
  if (leaves) r.ends_action();
  r.feet.with_ball = !leaves;
  r.feet.at_rest = !leaves && !s_.goalkeeper && gait_stands(gait_of(action_.table));
  move_body(body_, motion_, r, false, performer_);
}

void TableDribbleFrame::touch_ball(const KickRecord& planned, int32_t shown_as) {
  KickRecord kick = dribbled_kick(planned, action_.dribble.series, s_.player, motion_.position, s_.ball, s_.match.ball_way, s_.match.rate);
  kick = as_given(kick, solve_kick(kick, {s_.ball, setting_.ball, setting_.world, traits_.height / 100.0f}));
  kick.touches = true, kick.action = shown_as;
  state_.kicks[static_cast<size_t>(s_.player)] = kick;
  keep_ball(state_, s_, traits_, kDribbled);
  if ((shown_as == kAcross || order_.move.look_elsewhere) && action_.table.holds_on && order_.move.kind == kKeepsBall)
    state_.control.touch_turn = std::fabs(math::turn(recorded_way(s_.match.ball_velocity), recorded_way(s_.match.rate * kick.given_velocity)));
}

}  // namespace pes::match
