// The one man of a side who has the ball or goes for it, while the computer decides for him: what he knows of the match, and how his order is carried out until the kick.
#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/clearance_way.h"
#include "match/gait.h"
#include "match/holder_kick.h"
#include "match/holder_mind.h"
#include "match/kick_order.h"
#include "match/match_state.h"
#include "match/pitch_math.h"
#include "match/player_frame.h"
#include "match/player_frame_kick.h"
#include "match/player_frame_stagger.h"
#include "match/player_move_rules.h"
#include "match/team_play.h"
#include "match/way_plan.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kDribbleWork = 3, kStopsAhead = 9, kStopsToGoal = 10;   // kinds of work
constexpr int32_t kDribbles = 4, kDribblesSteadily = 5, kFalls = 17;        // kinds of action
constexpr int32_t kNoStyle = 8;                                             // MoveOrder::style: he has no wish

constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }

CommandKind kick_kind(const HolderOrder& order) {
  if (order.valid == 0) return CommandKind::none;
  switch (order.work) {
    case kTaskLongPass: return CommandKind::long_pass;
    case kTaskCross: return CommandKind::cross;
    case kTaskClearance: return CommandKind::clear;
    case kTaskShortPass: return CommandKind::short_pass;
    case kTaskThroughPass: return CommandKind::through_pass;
    case kTaskShot: return CommandKind::shoot;
    default: return CommandKind::none;
  }
}

Abilities abilities_of(const PlayerTraits& t) {
  const KickAbilities& k = t.kicking;
  return {.dribbling = t.with_ball.dribbling, .finishing = k.finishing, .low_pass = k.low_pass, .lofted_pass = k.lofted_pass, .speed = t.with_ball.speed, .physical = k.strength, .kicking_power = k.kicking_power,
          .jump = t.jump, .height = static_cast<int32_t>(t.height), .weak_foot = k.weak_foot, .left_footed = k.left_footed, .skills = k.skills,
          .playing_style = t.playing_style, .computer_styles = t.computer_styles};
}

// The computer thinks better of a kick that waits. 0x140930FA0
bool drops_kick(const HolderOrder& now, CommandKind waits, int32_t action) {
  if (now.cancels != 0) return true;
  if (now.valid == 0) return action == kFalls;
  const bool passes = waits == CommandKind::short_pass || waits == CommandKind::long_pass || waits == CommandKind::cross;
  return passes && (now.work == kTaskShot || now.work == kTaskClearance);
}

// The aim of a long pass, a shot and a cross stays as it was when the order came; the ball's way to somebody's feet and a clearance are worked out anew in every frame. 0x1409F8030
bool keeps_aim(CommandKind kick) { return kick != CommandKind::short_pass && kick != CommandKind::clear; }

// What his own order would be as a command: his first touch goes by that, whatever he does until he has the ball. 0x1409F8A50
CommandKind as_command(const HolderOrder& order, int32_t action) {
  if (order.valid == 0) return CommandKind::none;
  if (order.work == kStopsToGoal) return CommandKind::stops_to_goal;
  return order.work != kDribbleWork ? CommandKind::none : action == kDribblesSteadily ? CommandKind::dribble_steady : CommandKind::run;
}

}  // namespace

HolderSight TeamsInFrame::look_at_ball(int32_t player) {
  const size_t p = at(player), side = at(side_of(player));
  const MatchState& state = state_;
  TeamPlay& team = state_.teams[side];
  const BoardPlayer& he = board_.players[p];
  HolderSight s{.around = &walks_[side], .ball = &state.ball_path.published, .player = player, .frame = match_.frame};
  const auto& touches = state.history.touches;
  const BallHistory::Touch& last = touches[0];
  s.touch = {.kind = last.kind, .side = 2, .frame = last.frame, .place = last.place, .velocity = last.velocity, .detail = last.how, .feint = last.number, .by = last.player, .lifted = last.lifted != 0};
  if (is_player(last.player)) s.touch.by_somebody = true, s.touch.side = s.touch.by_side = side_of(last.player);
  s.touch.in_a_row = static_cast<int32_t>(std::ranges::find_if(touches, [&](const BallHistory::Touch& t) { return t.player != last.player; }) - touches.begin());
  s.touch.again = touches[1].player == last.player && touches[1].kind == last.kind && touches[1].how == last.how && touches[1].number == last.number;
  s.touched_now = last.frame == match_.frame;
  for (size_t n = 0; !s.last_pass.known && n + 1 < touches.size(); ++n)
    if (const BallHistory::Touch &took = touches[n], &played = touches[n + 1]; played.kind >= 1 && played.kind <= 3 && is_player(played.player) && is_player(took.player) && took.player != played.player && side_of(took.player) == side_of(played.player))
      s.last_pass = {.known = true, .frame = took.frame, .from = played.player, .to = took.player};
  s.event_8 = {.known = true, .his = state.control.owner == player};
  s.ball_cause = is_player(state.control.owner) && state.control.held_by(state.control.owner) ? 4 : static_cast<int32_t>(state.ball_report.published.cause);
  // placeholder (PH-16): who draws these two in the original is not known.
  s.luck = static_cast<float>(team.draws.share_of(100)) / 100.0f, s.percent = team.draws.below(100);
  s.meets_ball = he.meets_ball, s.newest_meeting = he.newest_meeting, s.played = he.played, s.touch_at = he.touch, s.touches_ball = he.touch != 0 && he.played == he.touch;
  s.next_touch = state.ball_path.published.note.aim;
  for (size_t n = 0; n < s.men.size(); ++n) s.men[n] = abilities_of(traits_[n]);
  s.wishes = sheets_[side].men[at(player % kShapeMen)].wishes;
  s.trunk = state.motion[p].body_facing, s.wants_to = state.motion[p].way, s.asked = asked_way_of(state.actions[p]);
  s.in_his_hands = state.control.held_by(player);
  s.next_action = team.men[at(player % kShapeMen)].action;
  if (state.commands[p].waiting.kicks()) s.next_action = kick_of(team.at_ball.kick, s)->order.action;
  const ClearanceView clears{.board = board_, .player = player, .goalkeeper = match_.goalkeepers[side], .attack_side = attack_sign(player), .from = board_.ball.point(0).position, .has_ball = true};
  s.clears_to = best_clearance(clears), s.clears_anyway = clearance_way(clears);
  return s;
}

// 0x1409500D0, and the way to there as for everybody (TeamsInFrame::goes_to_place)
PlayerOrder TeamsInFrame::dribbles(int32_t player, const HolderOrder& order) {
  const size_t p = at(player);
  const BoardPlayer& he = board_.players[p];
  const PlayerAction& action = state_.actions[p];
  ManPlay& mine = state_.teams[at(side_of(player))].men[at(player % kShapeMen)];
  const bool his = state_.control.owner == player, across = order.turns != 0;
  PlayerOrder o;
  o.move = {.kind = kDribbleWork, .target = order.pace == 0 ? he.place : order.to, .look_at = board_.ball.point(0).position, .style = kNoStyle, .early_turn = order.looks_up != 0};
  o.action = !his && !in(action.kind, 4, 6) ? 2 : across ? kDribblesSteadily : kDribbles;
  o.stick_way = direction(he.place, order.to), o.close = order.goes_on != 0;
  if (o.action == kDribblesSteadily) o.ball_aside = true, o.more_ways = order.flag_58 != 0;
  if (!his) {
    o.move.speed = order.pace, o.move.kmh = kPaceKmh[at(order.pace)];
    return o;
  }
  mine.stops = stop_offset(state_.motion[p], state_.bodies[p], mine.way, he.expected, action.kind, match_.rate);
  plan_way(mine.way, {.place = he.place, .expected = he.expected, .stops = mine.stops, .action = action.kind, .before = action.before, .work = action.task, .style = mine.move.style, .asked = mine.action, .rate = match_.rate},
           {.work = kDribbleWork, .action = o.action, .target = o.move.target, .pace = order.pace, .sharp = o.move.early_turn});
  o.move.target = next_point(mine.way), o.move.speed = mine.way.pace_now(), o.move.kmh = kPaceKmh[at(o.move.speed)];
  return o;
}

PlayerDecision TeamsInFrame::plays_ball(int32_t player) {
  const size_t p = at(player), side = at(side_of(player));
  const PlayerTraits& traits = traits_[p];
  const PlayerMovement& motion = state_.motion[p];
  const PlayerAction& action = state_.actions[p];
  CommandMemory& memory = state_.commands[p];
  PlayerCommand& waiting = memory.waiting;
  BallManPlay& play = state_.teams[side].at_ball;
  ManPlay& mine = state_.teams[side].men[at(player % kShapeMen)];
  if (play.player != player) play = {.player = player}, mine.joined = mine.bends = false, memory = {};
  const bool his = state_.control.owner == player;
  HolderSight sight = look_at_ball(player);
  const HolderOrder& order = think_at_ball(play.mind, sight, tuning_.touches);
  const HolderOrder waited = play.kick;
  const int32_t waited_action = waiting.kicks() ? sight.next_action : 0;

  // His order to kick waits until he can follow it, like a user's.
  const auto stays = [&](const HolderKick& kick) { play.aim = kick.order.command.wish.note.aim, play.direction = kick.order.command.direction, play.power = kick.order.command.power; };
  if (waiting.kicks() && kick_order_ends(state_, player, memory.waits_since)) waiting = {};
  const PlayerCommand asks{.kind = kick_kind(order)};
  const std::optional<HolderKick> newest = asks.kicks() ? kick_of(order, sight) : std::nullopt;
  if (newest && replaces(waiting, asks)) waiting = asks, memory.waits_since = match_.frame, play.kick = order, stays(*newest);
  if (waiting.kicks() && drops_kick(order, waiting.kind, action.kind)) waiting = {};
  std::optional<HolderKick> kick;
  if (waiting.kicks()) {
    kick = kick_of(play.kick, sight);
    if (!kick || kick_has_ended(action, kick->order.action)) waiting = {}, kick.reset();
    else if (KickCommand& c = kick->order.command; keeps_aim(waiting.kind)) c.wish.note.aim = play.aim, c.direction = play.direction, c.power = play.power;
  }

  // What he does until then, or instead.
  PlayerOrder own;   // his own work, and the way of his first touch
  const bool goes_on = order.valid != 0 && order.work == kDribbleWork;
  if (goes_on) own = dribbles(player, order);
  else own.action = newest ? newest->order.action : 2, own.move = {.kind = order.work, .target = motion.position, .look_at = board_.ball.point(0).position, .style = kNoStyle};
  PlayerCommand as{.kind = as_command(order, own.action)};
  if (as.kind == CommandKind::dribble_steady) as.flags = 0;
  PlayerDecision out;
  PlayerOrder& o = out.order;
  if (his) {
    if (!goes_on) mine.way = {};
    o = own;
    if (order.valid != 0 && (order.work == kStopsAhead || order.work == kStopsToGoal))
      face_while_stopping(o, order.work == kStopsAhead ? CommandKind::stops_ahead : CommandKind::stops_to_goal, true, motion, attack_sign(player), state_.distances.to_goal(player, attack_sign(player)), state_.ball_path.published);
    else if (!goes_on) o.action = kDribbles;
    if (waiting.kicks()) go_on_or_not(state_, player, CommandKind::none, traits, match_, setting_, o);
  } else {
    out = has_to_wait(player) && can_walk_to_place(walks_[side]) ? waits(player) : gets_ball(player, order, waited, waited_action);
  }
  if (kick) o.kick = kick->order, out.missing |= kick->missing, complete_cross(*o.kick, player, state_, match_, setting_);
  mine.decides = true, mine.move = o.move, mine.action = o.action;
  // With nothing to do but keep the ball he is asked to stay where he is, which gives 0.
  mine.heads_to = asks.kicks() ? motion.facing : goes_on && order.pace != 0 ? direction(motion.position, order.to) : 0.0f;
  take_ball(state_, player, as, own, traits, match_, setting_, o);
  return out;
}

}  // namespace pes::match
