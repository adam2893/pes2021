#include "match/player_frame.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "anim/animation_data.h"
#include "match/action_groups.h"
#include "match/ball_in_hands.h"
#include "match/ball_reach.h"
#include "match/clearance_way.h"
#include "match/duel_hands.h"
#include "match/kick_choice.h"
#include "match/kick_order.h"
#include "match/gait.h"
#include "match/pitch_lines.h"
#include "match/pitch_math.h"
#include "match/skill_order.h"
#include "match/player_contacts.h"
#include "match/player_frame_kick.h"
#include "match/player_look.h"
#include "match/player_move_rules.h"
#include "match/player_frame_skill.h"
#include "match/player_frame_stagger.h"
#include "match/player_frame_block.h"
#include "match/player_frame_dodge.h"
#include "match/player_frame_keeper.h"
#include "match/player_frame_penalty.h"
#include "match/player_frame_release.h"
#include "match/player_frame_save.h"
#include "match/player_frame_duel.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_surprise.h"
#include "match/player_frame_table_dribble.h"
#include "match/player_frame_tackle.h"
#include "match/player_frame_trap.h"
#include "match/save_clear.h"
#include "match/possession.h"
#include "match/take_ball.h"
#include "match/trap_order.h"
#include "match/trap_rules.h"

namespace pes::match {
namespace {
constexpr int32_t kMoves = 2, kWatches = 3, kDribbles = 4, kDribblesSteadily = 5, kTraps = 7, kStaggers = 16, kFalls = 17, kSkill = 18, kDuels = 72;
constexpr int32_t kTakesBallAway = 49, kIsSurprised = 92;   // MoveOrder::kind of a tackle; of a surprise
constexpr int32_t kMostFrames = 255;  // of an action, as the original counts them
constexpr int32_t kDribbled = 6;      // MoveMatch::touch_kind
constexpr float kReachOfFoot = 0.4f, kReachOfChangedStep = 0.62f;  // metres, 0x1407B7720
constexpr float kNearBall = 30.0f;    // metres along the pitch: further away the kick buttons do nothing
constexpr float kAheadInSkill = 5.0f;  // metres to the target of an order for a skill move
constexpr float kSoon = 0.22f;        // KickSide::Opponent::soon

// 0x1434A2E10: a share of the highest pace for each class of MoveOrder::speed.
constexpr std::array<float, 5> kSpeeds = {0.0f, 0.3f, 0.3f, 0.6f, 1.0f};


}  // namespace

PlayerAtBall player_at_ball(const MatchState& state, size_t player, const PlayerTraits& traits, const PlayerSetting& setting, float rate) {
  const PlayerMovement& motion = state.motion[player];
  const PlayerAction& action = state.actions[player];
  return {.squad_place = static_cast<int32_t>(player % kPlayersOfTeam), .x = motion.position.x, .z = motion.position.z, .height = traits.height / 100.0f,
          .low_lofted_pass = traits.kicking.has(Skill::LowLoftedPass), .weighted_pass = traits.kicking.has(Skill::WeightedPass), .action = static_cast<uint8_t>(action.kind),
          .trick = static_cast<int16_t>(action.kind == kSkill ? action.skill.trick : kNoTrick), .action_frame = static_cast<uint16_t>(frames_played(state.bodies[player], motion.clip, {setting.animation, 1.0f, rate})),
          .action_contact = static_cast<int16_t>(shown_touch_frame(state, player, setting.animation, rate)), .limb = static_cast<uint8_t>(limb_at_ball(setting.animation.info, motion, action.touch))};
}

LastTouch last_touch_of(const MatchState& state) {
  const BallControl& c = state.control;
  if (!on_pitch(c.touch_player)) return {};
  return {.kind = c.touch_kind, .team = team_of(c.touch_player), .squad_place = c.touch_player % kPlayersOfTeam, .frame = static_cast<uint32_t>(c.touch_frame)};
}

// The match frame of his clip in which his next touch comes, 0 without one.
int32_t touch_frame(const MatchState& state, size_t player, const anim::AnimationData& animation, float rate) {
  const auto touches = animation.info.touches.of(state.motion[player].clip);
  const size_t next = static_cast<size_t>(state.actions[player].touch);
  return next < touches.size() ? anim::match_frames(touches[next].frame, 1.0f, rate) : 0;
}

int32_t shown_touch_frame(const MatchState& state, size_t player, const anim::AnimationData& animation, float rate) {
  const auto touches = animation.info.touches.of(state.motion[player].clip);
  return touches.empty() ? 0 : anim::match_frames(touches[std::min(static_cast<size_t>(state.actions[player].touch), touches.size() - 1)].frame, 1.0f, rate);
}

namespace {

int32_t kick_task(CommandKind kind) {
  switch (kind) {
    case CommandKind::long_pass: return kTaskLongPass;
    case CommandKind::through_pass: return kTaskThroughPass;
    case CommandKind::shoot: return kTaskShot;
    case CommandKind::cross: return kTaskCross;
    case CommandKind::clear: return kTaskClearance;
    default: return kTaskShortPass;
  }
}
}  // namespace

// An order that waits stays when one for another kick comes; only a through pass takes over, from a long pass, a cross and a shot. 0x1409323D0
bool replaces(const PlayerCommand& waiting, const PlayerCommand& next) {
  if (!waiting.kicks()) return true;
  const int32_t before = kick_task(waiting.kind), now = kick_task(next.kind);
  return before == now || (now == kTaskThroughPass && (before == kTaskLongPass || before == kTaskCross || before == kTaskShot));
}

// What ends a user's order to kick that waits, besides the kick itself: another player has the ball, he falls, or the ball was played away or deflected since. A ball that nobody has does not:
// the order may come long before the ball. 0x1409F7CF0, 0x1409323D0
bool kick_order_ends(const MatchState& state, int player, int32_t since) {
  constexpr float kStillHis = 2.0f;   // metres
  const BallControl& control = state.control;
  const PlayerAction& action = state.actions[static_cast<size_t>(player)];
  if (on_pitch(control.owner) && control.owner != player) return true;
  if (action.kind == kFalls && action.frames <= 1) return true;
  if (control.touch_kind < 9 || control.touch_kind > 14 || control.touch_frame < since) return false;
  return control.touch_kind == 11 || control.touch_kind == 12 || level_squared(state.history.touches[0].place, state.motion[static_cast<size_t>(player)].position) > kStillHis * kStillHis;
}

// The state of play with what the ball does in this frame.
MoveMatch with_ball(MoveMatch match, const MatchState& state) {
  match.ball_velocity = state.ball_path.published.velocity;
  match.ball_way = direction({}, match.ball_velocity);
  match.ball_owner = state.control.owner;
  match.touch_player = state.control.touch_player, match.touch_frame = state.control.touch_frame, match.touch_kind = state.control.touch_kind, match.touch_restart = state.control.touch_restart;
  match.before_touch = state.history.touches[0].velocity_before;
  match.play_place = state.next_play.place;
  return match;
}

namespace {

// The players as the rules of one of them see them, his nearest opponent first. Who plays no clip is not on the pitch.
void look_around(MoveSituation& s, const MatchState& state, const PlayerSetting& setting) {
  const size_t me = static_cast<size_t>(s.player);
  const Vec3 belly = state.motion[me].position + math::turned(state.bodies[me].stance.belly, state.motion[me].facing);
  size_t seen = 0;
  float last = -s.match.pitch.goal.line;   // his place along the pitch, for the opponent who stands furthest back; the goalkeeper does not count
  for (size_t p = 0; p < s.players.size(); ++p) {
    if (state.bodies[p].now.clip < 0) continue;
    const PlayerMovement& motion = state.motion[p];
    MoveNeighbour& n = s.players[p];
    n.position = motion.position, n.step = motion.position - motion.position_before, n.facing = motion.facing;
    n.gait = gait_of(state, p, s.animation, s.match.rate);
    const Vec3 goes = n.expected_step(s.match.rate);
    n.kmh = kmh_from(length(goes), s.match.rate), n.way = direction({}, goes);
    n.action = state.actions[p].kind, n.work = state.actions[p].task, n.clip = motion.clip;
    n.ball_use = static_cast<uint8_t>(ball_use(state.actions[p]));
    n.head = motion.position.y + state.bodies[p].stance.head.y, n.action_counts = n.action != 11 && n.action != 12;
    n.physical = setting.builds[p].physical, n.holds_up = guards(motion.memory.run_set);
    n.asked_way = asked_way_of(state.actions[p]), n.action_way = n.action == kDribbles ? state.actions[p].dribble.goal_way : motion.way;
    if (slides(n.action)) n.lunges = frames_played(state.bodies[p], motion.clip, {s.animation, 1.0f, s.match.rate}) + 1 > shown_touch_frame(state, p, s.animation, s.match.rate) >> 1;
    for (const Vec3& hand : {state.bodies[p].stance.left_hand, state.bodies[p].stance.right_hand})
      n.hand_to_belly = std::min(n.hand_to_belly, level(motion.position + math::turned(hand, motion.facing), belly));
    if (const int32_t touch = shown_touch_frame(state, p, s.animation, s.match.rate); touch != 0) {
      const int32_t left = touch - frames_played(state.bodies[p], state.motion[p].clip, {s.animation, 1.0f, s.match.rate});
      n.before_touch = left > 0;
      if (is_open_play_kick(n.action) && n.ball_use == 0) n.kicks_in = left - 1;
    }
    const bool opponent = (p < s.opponents.size()) != (me < s.opponents.size());
    if (opponent && static_cast<int32_t>(p) != s.match.goalkeepers[p < s.opponents.size() ? 0 : 1]) last = std::max(last, s.attack_side * motion.position.x);
    if (opponent)
      s.opponents[seen++] = {.player = static_cast<int32_t>(p), .distance_squared = level_squared(state.motion[me].position, n.position), .way = direction(state.motion[me].position, n.position),
                                      .down = staggers_or_falls(n.action)};
  }
  s.last_line = s.attack_side * last;
  std::sort(s.opponents.begin(), s.opponents.begin() + static_cast<std::ptrdiff_t>(seen), [](const MoveOpponent& a, const MoveOpponent& b) { return a.distance_squared < b.distance_squared; });
}

void tell_action(MoveSituation& s, const PlayerAction& action) {
  s.action = action.kind, s.last_action = action.before, s.action_frames = action.frames, s.speed_class = action.speed_class, s.foot = action.foot;
  s.last_by_table = action.before_by_table != 0;
  s.blends_slowly = action.since_stagger < 20 || action.since_duel < 20;
}

}  // namespace

MoveSituation situation(const MatchState& state, int player, const PlayerOrder& order, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  const PlayerMovement& motion = state.motion[static_cast<size_t>(player)];
  const PlayerBody& body = state.bodies[static_cast<size_t>(player)];
  const PlayerAction& action = state.actions[static_cast<size_t>(player)];
  MoveSituation s{setting.animation, setting.moving, match, state.ball_path.published};
  s.player = player, s.runner = traits.runner, s.height = traits.height, s.goalkeeper = match.goalkeepers[static_cast<size_t>(team_of(player))] == player;
  tell_action(s, action);
  s.runner.work = action.task, s.by_user = traits.help.by_user, s.covers = order.covers, s.physical = traits.with_ball.physical, s.balance = traits.balance;
  const Performer performer = traits.performer(setting.animation, match.rate);
  s.clip_frames = frames_played(body, motion.clip, performer);
  if (body.now.run_set != RunSet::none) {
    s.playing_pace = motion.memory.pace;
    for (size_t i = 0; i < s.run_frames.size(); ++i) s.run_frames[i] = frames_played(body, kRunClips[static_cast<size_t>(motion.memory.run_set)][i], performer);
  }
  s.kmh = kmh_from(level(mean_step(body, 1), {}), match.rate);
  s.attack_side = attack_sign(player), s.team_has_ball = state.history.side == team_of(player);
  s.kept = state.distances, s.to_line = s.kept.to_goal(player, s.attack_side);
  s.heads_for = order.move.route_points != 0 ? order.move.route_end : order.move.target;
  s.recent_step = mean_step(body, 10);
  const auto placed = [&](const Vec3& joint) { return motion.position + math::turned(joint, motion.facing); };
  s.left_foot = placed(body.stance.left_foot), s.right_foot = placed(body.stance.right_foot), s.head = placed(body.stance.head), s.head_before = body.head_before;
  const ContactMemory& met = state.contacts[static_cast<size_t>(player)];
  s.contact = {.player = met.other, .push = met.shift, .pushes = met.pushed != 0};
  look_around(s, state, setting);
  return s;
}

namespace {

// 0x1406EB440
void count_from_here(PlayerAction& left) {
  if (left.kind == kDuels || (left.kind == kDodge && left.dodge.style == 7)) left.since_duel = 0;
  else if (left.kind == kTackles) left.since_tackle = 0;
  else if (left.kind == kStaggers || (left.kind == kDribbles && !left.by_table && left.dribble.step == DribbleStep::close_step)) left.since_stagger = 0;
  else if (left.kind == kDodge) left.since_dodge = 0;
  else if (left.kind == kTraps || is_open_play_kick(left.kind)) left.since_ball_action = 0;
}

void begin_action(PlayerAction& action, int32_t kind, PlayerMovement& motion, PlayerBody& body, const MoveSituation& s) {
  const bool by_table = kind == kTableDribble;
  // 0x1406EEBB0: an action that begins anew has not been left, but for most saves.
  const bool anew = !by_table && !action.by_table && kind == action.kind;
  if (by_table != (action.by_table != 0) || (!by_table && kind != action.kind) || (anew && one_of(kind, {56, 58, 60, 61}))) {
    count_from_here(action);
    if (action.by_table) action.table.feints = false, action.table.trick = kNoTrick;   // 0x1407F56F0
    let_go(body.feet, s.match.rate);
    if (action.kind == kDuel)
      for (LimbLead& hand : body.hands)
        if (hand.leads()) hand.end(kHandComesAndGoes, s.match.rate);
    body.glide = {}, body.spin_frames = 0, motion.spins = false;
    if (!anew) action.before = action.kind, action.before_by_table = action.by_table;
    action.kind = by_table ? action.table.shown_as : kind, action.by_table = by_table, action.frames = 0, action.parts = {};
    action.foot = foot_after(s.animation, motion.clip, motion.mirrored, s.clip_frames, s.match.rate);
  }
  body.form.action = action.kind;
  if (by_table) action.parts.let_through(BallParts::kLegs), action.parts.let_through(BallParts::kArms);   // 0x1407F4D90; its step is set where it was chosen
  else if (kind == kDribbles) action.dribble.step = DribbleStep::entering, action.parts.let_through(BallParts::kLegs);
  else if (kind == kTackles) action.tackle.step = 0;
  else if (slides(kind)) action.slide.step = 0;
  else if (kind == kDuel) action.duel.step = 0;
  else if (plays_from_hands(kind)) action.release.step = 0;
  else if (saves_or_picks_up(kind) || kind == kGetsReady) action.save.step = 0;
  else if (takes_penalty(kind)) action.kick.step = KickStep::entering;
  else if (!is_open_play_kick(kind) && kind != kTraps && kind != kSkill && kind != kDodge && kind != kSurprise && kind != kBlock && !saves_or_picks_up(kind)) motion.state = MoveState::entering;
}

DribbleOrder dribble_order(const PlayerOrder& order) {
  return {.target = order.move.target, .look_at = order.move.look_at, .looks = order.looks, .speed = kSpeeds.at(static_cast<size_t>(order.move.speed)), .manner = order.manner, .work = order.action, .kind = kDribbles, .chases = order.chases};
}

DribbleSituation dribbling_view(const MatchState& state, const PlayerTraits& traits, const MoveSituation& s, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(s.player);
  const PlayerMovement& motion = state.motion[i];
  const PlayerBody& body = state.bodies[i];
  const PlayerAction& action = state.actions[i];
  const Performer performer = traits.performer(setting.animation, s.match.rate);
  DribbleSituation d{.around = s, .constants = setting.dribbling, .abilities = traits.with_ball};
  d.clip_seconds = seconds_played(body, motion.clip, performer), d.clip_speed = body.now.speed, d.touch = action.touch, d.pace = s.playing_pace;
  d.to_goal = std::sqrt(s.kept.goal_squared(s.player, s.attack_side));
  d.action_frames = action.frames, d.frames_since = {action.since_stagger, action.since_duel}, d.since_dodge = action.since_dodge;
  d.number = traits.number, d.steps_on_ball = traits.kicking.has(Skill::StepOnSkillControl);
  d.crossfades = crossfades(body, performer);
  if (body.glide.frame < body.glide.frames) d.glide_extra = body.glide.extra;
  return d;
}

// The parts of a frame that he needs in this one.
struct Parts {
  Parts(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& s, const PlayerSetting& setting, bool hit = false) {
    if (order.kick || is_open_play_kick(s.action) || takes_penalty(s.action)) kick.emplace(state, traits, s, setting);
    if (kick && (takes_penalty(s.action) || order.kick->action == kPenalty)) penalty.emplace(state, traits, s, setting, *kick);
    if (order.trap || s.action == kTraps) trap.emplace(state, traits, s, setting);
    if (order.skill || s.action == kSkill) skill.emplace(state, traits, s, setting);
    if (hit || staggers_or_falls(s.action)) stagger.emplace(state, traits, s, setting);
    if (order.tackles || s.action == kTackles || setting.tackling.given()) tackle.emplace(state, traits, s, setting);
    if (order.slides || slides(s.action)) slide.emplace(state, traits, s, setting);
    if (setting.dueling.any()) duel.emplace(state, order, traits, s, setting);
    dodge.emplace(state, order, traits, s, setting);
    surprise.emplace(state, order, traits, s, setting);
    if (setting.blocking.on) block.emplace(state, order, traits, s, setting);
    if (saves_or_picks_up(s.action) || s.action == kGetsReady || ((order.save || order.action == kPicksUp || order.action == kGetsReady) && setting.saving.given)) save.emplace(state, order, traits, s, setting);
    if (order.release || plays_from_hands(s.action)) release.emplace(state, order, traits, s, setting);
    if (state.actions[static_cast<size_t>(s.player)].by_table) table.emplace(state, order, traits, s, setting, dribble_order(order), dribbling_view(state, traits, s, setting));
  }
  std::optional<KickFrame> kick;
  std::optional<PenaltyFrame> penalty;
  std::optional<TrapFrame> trap;
  std::optional<SkillFrame> skill;
  std::optional<StaggerFrame> stagger;
  std::optional<TackleFrame> tackle;
  std::optional<SlideFrame> slide;
  std::optional<DuelFrame> duel;
  std::optional<DodgeFrame> dodge;
  std::optional<SurpriseFrame> surprise;
  std::optional<BlockFrame> block;
  std::optional<SaveFrame> save;
  std::optional<ReleaseFrame> release;
  std::optional<TableDribbleFrame> table;   // he dribbles so already
  std::optional<bool> trap_found;           // whether there is a trap for him in this frame, once somebody has asked
};

// The class of his speed when the present action ends because another one begins.
void end_action(PlayerAction& action, const PlayerMovement& motion, const MoveSituation& s, Parts& parts) {
  action.speed_class = speed_class_ahead(motion, s.match.rate);   // unless the action has a rule of its own
  if (action.by_table) return;
  if (action.kind == kTraps) action.speed_class = parts.trap->end();
  else if (action.kind == kSkill) action.speed_class = parts.skill->end();
  else if (action.kind == kDribbles) action.speed_class = speed_class_after(action.dribble, s.animation, motion.clip, s.clip_frames, s.kmh, s.match.rate);
  else if (is_open_play_kick(action.kind)) action.speed_class = parts.kick->end();
  else if (action.kind == kTackles) action.speed_class = parts.tackle->end();
  else if (action.kind == kDuel) action.speed_class = parts.duel->end();
  else if (action.kind == kDodge) action.speed_class = parts.dodge->end();
}

// Whether the present action lets him begin a skill move. 0x1407DF500
bool lets_go_for_skill(const PlayerAction& action, const PlayerMovement& motion, const MoveSituation& s, const Parts& parts) {
  if (action.by_table) return parts.table->may_leave(kSkill);
  switch (action.kind) {
    case kMoves: case kWatches: return may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kDribbles: return may_kick_out_of_dribble(action.dribble.step, s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kTraps: return parts.trap->may_leave(kSkill);
    case kSkill: return parts.skill->may_leave(kSkill);
    default: return is_open_play_kick(action.kind) && may_leave_kick_for_skill(action.kick, s.animation, motion.clip, s.clip_frames, s.match.rate);
  }
}

// Whether the present action lets him get out of somebody's way. 0x14073CBC0; a dribble 0x1407B9280, a kick 0x140724820
bool lets_go_for_dodge(const PlayerAction& action, const PlayerMovement& motion, const MoveSituation& s, const Parts& parts) {
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, s.match.rate); };
  const anim::MotionInfo& info = s.animation.info;
  if (action.by_table) return parts.table->may_leave(kDodge);
  switch (action.kind) {
    case kMoves: case kWatches: return may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kDribbles: return may_dodge_out_of_dribble(action.dribble, s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kTraps: return parts.trap->may_leave(kDodge);
    case kTackles: return s.clip_frames >= frame_of(info.touches.at(motion.clip).frame);
    default: break;
  }
  const auto cancels = info.cancels.of(motion.clip);
  return is_open_play_kick(action.kind) && !cancels.empty() && s.clip_frames >= std::max(frame_of(cancels.back().frame), action.kick.plan.frames);
}

// Out of a duel, unless a tackle has led into it, he may at any time tackle, get into the way of a kick or be surprised. 0x140779DF0
bool out_of_duel(const PlayerAction& action) { return action.kind == kDuel && action.before != kTackles; }

// Whether the present action lets something surprise him. 0x1407859B0
bool lets_go_for_surprise(const PlayerAction& action, const PlayerMovement& motion, const MoveSituation& s, const Parts& parts) {
  if (action.before == kSurprise) return false;
  if (action.by_table) return parts.table->may_leave(kSurprise);
  switch (action.kind) {
    case kMoves: case kWatches: return may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kDribbles: return may_be_surprised_in_dribble(action.dribble.step, s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kTraps: return parts.trap->may_leave(kSurprise);
    case kSkill: return parts.skill->may_leave(kSurprise);
    default: return out_of_duel(action);
  }
}

// Whether the present action lets him get into the way of a kick. 0x14072A180
bool lets_go_for_block(const PlayerAction& action, const PlayerMovement& motion, const MoveSituation& s) {
  return out_of_duel(action) || ((action.kind == kMoves || action.kind == kWatches) && may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate));
}

// Whether it lets him tackle. 0x140791160; a slide by the same rule: probable, its own (0x140788070) may not be read
bool lets_go_for_tackle(const PlayerAction& action, const PlayerMovement& motion, const MoveSituation& s, const Parts& parts) {
  switch (action.kind) {
    case kMoves: case kWatches: return may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kTraps: return parts.trap->may_leave(kTackles);
    case kDodge: return parts.dodge->may_leave(kTackles);
    case kBlock: return parts.block->may_leave();
    default: return out_of_duel(action);
  }
}

// Whether the present action lets him go into a duel, for those that may_begin_duel asks. A tackle: 0x140790160
bool lets_go_for_duel(const PlayerAction& action, const PlayerMovement& motion, const MoveSituation& s, const Parts& parts) {
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, s.match.rate); };
  const anim::MotionInfo& info = s.animation.info;
  const auto touches = info.touches.of(motion.clip);
  const auto next = static_cast<size_t>(action.touch);
  if (action.by_table) return parts.table->may_leave(kDuel);
  switch (action.kind) {
    case kDribbles: return may_duel_out_of_dribble(action.dribble.step, s.animation, motion.clip, s.clip_frames, s.match.rate);
    case kTraps: return parts.trap->may_leave(kDuel);
    case kTackles: return s.clip_frames < frame_of(info.touches.at(motion.clip).frame) >> 1;
    default: break;
  }
  return is_open_play_kick(action.kind) && may_duel_in_kick(action.kick, s.animation, motion.clip, (next < touches.size() ? frame_of(touches[next].frame) : 0) - s.clip_frames, action.in_the_air != 0, s.match.rate);
}

// Whether he takes the ball out of his present action. Out of a dribble that decides (dribble_frame).
bool begins_trap(const PlayerAction& action, const PlayerOrder& order, const PlayerMovement& motion, const MoveSituation& s, Parts& parts) {
  if (!order.trap || action.by_table || action.kind == kDribbles || action.kind == kTraps || action.kind == kSkill || action.kind == kSurprise || action.kind == kGetsReady || action.kind == kTackles ||
      slides(action.kind) || saves_or_picks_up(action.kind) || is_open_play_kick(action.kind))
    return false;
  const bool lets_go = staggers_or_falls(action.kind) ? parts.stagger->gives_way_to(kTraps)
                       : action.kind == kDodge        ? parts.dodge->may_leave(kTraps)
                       : action.kind == kBlock        ? parts.block->may_leave()
                                                      : may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate);
  if (!lets_go) return false;
  if (!parts.trap_found) parts.trap_found = parts.trap->begins(*order.trap);
  return *parts.trap_found;
}

// What he is asked to do takes over when the present action lets go of him. Only the owner of the ball dribbles, and he ends that by himself. Returns
// whether a kick he is asked for is under way.
bool take_action(PlayerAction& action, const PlayerOrder& order, PlayerMovement& motion, PlayerBody& body, const MoveSituation& s, Parts& parts) {
  int32_t asked = order.action;
  const bool off_feet = staggers_or_falls(action.kind), strikes = order.kick && order.kick->action == kPenalty;
  if (takes_penalty(action.kind) || strikes || asked == kWaitsAtPenalty) {
    const bool begins = strikes && parts.penalty->begins(*order.kick);
    if (begins) parts.penalty->takes_order(*order.kick), begin_action(action, kPenalty, motion, body, s);
    else if (asked == kWaitsAtPenalty && (action.kind == kMoves || action.kind == kWatches)) begin_action(action, kWaitsAtPenalty, motion, body, s);
    return begins;
  }
  if (order.release || plays_from_hands(action.kind)) {
    if (order.release && parts.release->begins(parts.save && parts.save->lets_go_for(order.release->kick.action))) {
      end_action(action, motion, s, parts);
      begin_action(action, order.release->kick.action, motion, body, s);
    }
    return false;
  }
  if (order.save && parts.save && parts.save->begins()) {
    end_action(action, motion, s, parts);
    begin_action(action, static_cast<int32_t>(order.save->kind), motion, body, s);
    return false;
  }
  if (action.kind == kTackles || slides(action.kind) || saves_or_picks_up(action.kind)) return false;
  if (asked == kPicksUp) {
    if (parts.save && parts.save->begins_pick_up()) end_action(action, motion, s, parts), begin_action(action, kPicksUp, motion, body, s);
    return false;
  }
  if (asked == kGetsReady && parts.save && parts.save->begins_ready()) {
    begin_action(action, kGetsReady, motion, body, s);
    return false;
  }
  if (order.kick) {
    const int32_t kicks = order.kick->action;
    if (parts.kick->goes_on(*order.kick)) return true;
    if ((!action.by_table || parts.table->may_leave(kicks)) && (action.kind != kTraps || parts.trap->may_leave(kicks)) && (action.kind != kSkill || parts.skill->may_leave(kicks)) && (!off_feet || parts.stagger->gives_way_to(kicks)) &&
        (action.kind != kDodge || parts.dodge->may_leave(kicks)) && (action.kind != kBlock || parts.block->may_leave()) && (order.kick_found || parts.kick->begins(*order.kick))) {
      end_action(action, motion, s, parts);
      begin_action(action, order.kick->action, motion, body, s);
      return true;
    }
  }
  if (off_feet) {
    if (begins_trap(action, order, motion, s, parts)) end_action(action, motion, s, parts), begin_action(action, kTraps, motion, body, s);
    return false;
  }
  if ((order.tackles || order.slides) && s.match.ball_owner != s.player && lets_go_for_tackle(action, motion, s, parts)) {   // 0x140971AB0
    const int32_t begins = order.slides ? parts.slide->aim() : kTackles;
    end_action(action, motion, s, parts);
    begin_action(action, begins, motion, body, s);
    return false;
  }
  if (action.kind == kSurprise) return false;   // it lets go of him for nothing
  if (action.kind == kDodge || action.kind == kBlock) {
    if (begins_trap(action, order, motion, s, parts)) end_action(action, motion, s, parts), begin_action(action, kTraps, motion, body, s);
    return false;
  }
  if (order.skill && lets_go_for_skill(action, motion, s, parts)) {
    const int32_t before = action.kind;
    if (parts.skill->begins(*order.skill)) {
      if (before != kSkill) end_action(action, motion, s, parts);   // its own end is part of a new beginning
      begin_action(action, kSkill, motion, body, s);
      return false;
    }
  }
  if (asked == kSkill || asked == kGetsReady) return false;
  // A way to go begins only out of another one (0x140782660): all other actions end by themselves.
  if (is_open_play_kick(action.kind) || action.kind == kDribbles || action.by_table || action.kind == kTraps || action.kind == kSkill || action.kind == kGetsReady) return false;
  if (begins_trap(action, order, motion, s, parts)) {
    begin_action(action, kTraps, motion, body, s);
    return false;
  }
  if (asked == kDribbles || asked == kDribblesSteadily) {
    if (s.match.ball_owner == s.player && may_leave_movement(s.animation, motion.clip, s.clip_frames, s.match.rate)) begin_action(action, kDribbles, motion, body, s);
  } else if (asked != action.kind) {   // the ways to move pass into each other
    action.before = action.kind, action.before_by_table = false, action.kind = asked;
  }
  return false;
}

std::optional<Vec3> gaze(const MatchState& state, size_t player) {
  const Gaze& looks = state.gazes[player];
  if (looks.kind == Gaze::nothing) return {};
  return looks.kind == Gaze::place ? looks.at : state.ball.now.position;
}

// `due`: the kick of the touch that his clip has in this frame.
PlayerFrame dribble_frame(MatchState& state, const PlayerOrder& asked, const PlayerTraits& traits, const MoveSituation& s, const PlayerSetting& setting, std::optional<KickRecord>& due) {
  const size_t i = static_cast<size_t>(s.player);
  const float rate = s.match.rate;
  PlayerMovement& motion = state.motion[i];
  PlayerBody& body = state.bodies[i];
  PlayerAction& action = state.actions[i];
  const Performer performer = traits.performer(setting.animation, rate);

  const DribbleOrder order = dribble_order(asked);
  const std::function<bool(const TrapOrder&)> begins_trap = [&](const TrapOrder& trap) { return TrapFrame(state, traits, s, setting).begins(trap); };
  DribbleSituation view = dribbling_view(state, traits, s, setting);
  view.begins_trap = &begins_trap;
  const TableDribbleFrame table(state, asked, traits, s, setting, order, view);
  action.dribble.goal_way = motion.way;   // one value in the original (+3052 of the action), whatever he does
  DribbleResult r = dribble(order, action.dribble, motion, table.for_plain_dribble(), state.random[i]);
  motion.way = action.dribble.goal_way;
  if (r.leaves_for == kBallTrap) {
    motion.facing = r.facing.value_or(motion.facing);
    action.speed_class = speed_class_after(action.dribble, setting.animation, motion.clip, s.clip_frames, s.kmh, rate);
    begin_action(action, kTraps, motion, body, s);
    MoveSituation now = s;
    tell_action(now, action);
    std::optional<int32_t> next;
    PlayerFrame begun = TrapFrame(state, traits, now, setting).play(dribbling_view(state, traits, now, setting), order, asked.trap.value_or(TrapOrder{}), next);
    begun.missing |= r.missing;
    return begun;
  }
  PlayerFrame out{.missing = r.missing};
  if (r.leaves_for) {
    action.speed_class = speed_class_after(action.dribble, setting.animation, motion.clip, s.clip_frames, s.kmh, rate);
    begin_action(action, *r.leaves_for, motion, body, s);
    r.facing.reset(), r.spin.reset(), r.glide.reset(), r.ends_action();
  }
  if (r.pace) motion.memory.pace = *r.pace;
  if (r.pace && !r.clip && !r.leaves_for && (action.dribble.step == DribbleStep::running_after || action.dribble.step == DribbleStep::closing_in))
    r.shown_clip = clip_of_run(motion.memory.run_set, *r.pace);
  if (r.clip) {
    motion.clip = r.clip->clip, motion.mirrored = r.clip->mirrored, motion.play_speed = r.clip->speed, action.touch = 0;
    if (r.clip->run_set != RunSet::none) motion.memory.run_set = r.clip->run_set;
  }
  if (r.shown_clip) motion.clip = *r.shown_clip;
  if (r.touch) action.touch = *r.touch;
  if (!action.by_table) r.turns_to_see = turns_dribbling(gaze(state, i), motion, action.dribble.step, r.clip ? 0 : s.clip_frames, s);
  if (action.by_table) {
    r.feet.with_ball = true, r.feet.at_rest = !s.goalkeeper && gait_stands(gait_of(action.table));
  } else if (action.kind == kDribbles) {
    const bool begins_to_stop = r.clip && action.dribble.step == DribbleStep::stopping_ball;   // dribble_class would take the frames of the clip before
    r.feet.with_ball = true;
    r.feet.at_rest = !s.goalkeeper && !begins_to_stop && gait_stands(dribble_class(action.dribble.step, motion, setting.animation, s.clip_frames, touch_frame(state, i, setting.animation, rate), s.kmh, rate));
  }
  move_body(body, motion, r, false, performer);

  if (r.meets) due = r.kick;
  return out;
}

// After the pose: whether he plays the ball, and what comes of it.
// shortcut: as in SkillFrame::meets_ball.
bool dribble_meets_ball(MatchState& state, const KickRecord& planned, const PlayerTraits& traits, const MoveSituation& s, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(s.player);
  const PlayerMovement& motion = state.motion[i];
  PlayerAction& action = state.actions[i];
  const Performer performer = traits.performer(setting.animation, s.match.rate);
  const float within = action.dribble.step == DribbleStep::changed_step ? kReachOfChangedStep : kReachOfFoot;
  const BallTouch touch = ball_touch(state, s, performer, dribble_brings_to_ball(state.bodies[i].shown, motion, action.touch, s.ball.point(1).position, within, performer));
  if (touch == BallTouch::none) return false;
  KickRecord kick = dribbled_kick(planned, action.dribble.series, s.player, motion.position, s.ball, s.match.ball_way, s.match.rate);
  kick = as_given(kick, solve_kick(kick, {s.ball, setting.ball, setting.world, traits.height / 100.0f}));
  kick.touches = true, kick.contested = touch == BallTouch::drawn, kick.action = kDribbles;
  action.dribble.touched = 1;
  state.kicks[i] = kick;
  keep_ball(state, s, traits, kDribbled);
  return true;
}
}  // namespace

// 0x140A6E3F0, the flags 0x610003B of 0x1426484F0
bool runs_on(int32_t action) {
  static constexpr std::array<uint8_t, 22> kOthers{0, 16, 18, 20, 21, 22, 23, 24, 26, 30, 34, 40, 52, 53, 55, 62, 67, 70, 71, 73, 74, 91};
  return in(action, 2, 7) || in(action, 44, 49) || in(action, 87, 89) || std::find(kOthers.begin(), kOthers.end(), action) != kOthers.end();
}

bool nearest_of_team(const MatchState& state, int32_t player) {
  const std::array<float, kPlayers>& squared = state.distances.squared;
  for (size_t p = 0; p < state.motion.size(); ++p)
    if (static_cast<int32_t>(p) != player && team_of(static_cast<int32_t>(p)) == team_of(player) && squared[p] < squared[static_cast<size_t>(player)]) return false;
  return true;
}

void keep_ball(MatchState& state, const MoveSituation& s, const PlayerTraits& traits, int32_t touch_kind) {
  // The original dates the touch when the ball has taken it.
  state.control = {.owner = s.player, .touch_player = s.player, .touch_frame = s.match.frame + 1, .touch_kind = touch_kind};
  draw_next_foot(traits.with_ball.weak_foot_use, traits.with_ball.left_footed, state.random[static_cast<size_t>(s.player)]);
}

namespace {
// 0x1406E6521: after his action, which has chosen the clip of this frame, and before that moves him; `before`: where he was then.
void reach_for_opponent(MatchState& state, const PlayerOrder& order, MoveSituation& s, const PlayerMovement& before, const Vec3& last_step) {
  const size_t i = static_cast<size_t>(s.player);
  PlayerAction& action = state.actions[i];
  PlayerBody& body = state.bodies[i];
  const PlayerMovement& motion = state.motion[i];
  tell_action(s, action);
  const ArmStep step = reach_with_arm(action.arm,
                                      {.around = s, .place = before.position, .step = last_step, .facing = before.facing, .way = action.dribble.asked_way, .state = motion.state,
                                       .run_set = motion.memory.run_set, .clip = motion.clip, .mirrored = motion.mirrored, .touch = action.touch, .ball_use = ball_use(action),
                                       .style = order.move.style, .head = s.head.y},
                                      state.random[i]);
  const bool idles = action.arm.use == ArmUse::idles;
  if (step.begins) start_arms(body, action.arm.clip, action.arm.mirrored != 0, idles ? PlayerBody::Arms::with_one_arm : PlayerBody::Arms::upper_body, idles ? 0.2f : 0.25f, s.match.rate, 1);
  if (step.ends_in >= 0) end_arms(body, step.ends_in, s.match.rate, 1);
}
}  // namespace

namespace {
// What he may do without an order. A goalkeeper whose side does not have the ball does little while he may pick it up, and nothing after a penalty. 0x140A06FD0, 0x140A06DD0
struct Unasked {
  bool guards = false, at_penalty = false;
  bool plays_ball = true;   // tackles and blocks: not while somebody has the ball in his hands
};
Unasked unasked(const MatchState& state, const MoveSituation& s) {
  const size_t side = static_cast<size_t>(team_of(s.player));
  const bool defends = s.goalkeeper && state.history.side != static_cast<int32_t>(side), penalty = defends && state.control.touch_restart == kPenaltyRestart;
  return {.guards = penalty || (defends && state.keepers[side].hands.picks_up), .at_penalty = penalty, .plays_ball = state.ball_report.published.keeper != BallKeeper::Player};
}

// The kick with which he keeps the ball out of his own goal, if he has to. 0x140979920
std::optional<KickOrder> kick_off_own_line(const MatchState& state, const MoveSituation& s, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(s.player), side = static_cast<size_t>(team_of(s.player));
  if (s.match.phase != 1 || s.match.ball_owner != s.player) return {};
  const MatchBoard board = board_of(state, s.match, setting);
  const KeeperPlay& keeper = state.keepers[side];
  if (!saves_own_goal({.board = board, .last_touch = state.history.touches[0], .pitch = s.match.pitch, .player = s.player, .expected = state.next_play.expected, .goalkeeper = s.match.goalkeepers[side],
                       .attack_side = s.attack_side, .task = state.actions[i].task, .reaction = state.reactions.published[i], .keeper_claims = keeper.claims != 0, .may_use_hands = keeper.hands.handles != 0}))
    return {};
  const float way = clearance_way({.board = board, .player = s.player, .goalkeeper = s.match.goalkeepers[side], .attack_side = s.attack_side, .from = board.ball.point(0).position, .has_ball = true});
  KickOrder order = clearing_kick(way);
  order.command.wish.note.aim = order.command.wish.note.second = {0, -1.0f, 0};   // no place is given, only the way (`judge_kick`)
  return order;
}
}  // namespace

PlayerFrame move_player_frame(MatchState& state, int player, const PlayerOrder& asked, const PlayerTraits& traits, const MoveMatch& around_ball, const PlayerSetting& setting, const StaggerSituation* hit) {
  PlayerOrder order = asked;
  const size_t i = static_cast<size_t>(player);
  PlayerMovement& motion = state.motion[i];
  PlayerBody& body = state.bodies[i];
  PlayerAction& action = state.actions[i];
  const MoveMatch match = with_ball(around_ball, state);
  MoveSituation s = situation(state, player, order, traits, match, setting);
  const PlayerMovement before = motion;
  const Vec3 last_step = mean_step(body, 1);
  const Performer performer = traits.performer(setting.animation, match.rate);
  const bool left_hands = action.caught.leaves != 0;
  if (action.caught.leaves || (action.caught.hand != 0 && s.goalkeeper && gives_up_ball(action.kind, motion.position, match))) action.caught.hand = 0, action.caught.leaves = false;   // the last frame still launched the ball from there
  action.in_the_air = is_in_the_air(setting.animation.info, motion, action, s.clip_frames, match.rate);
  Parts parts(state, order, traits, s, setting, hit != nullptr);
  struct { int32_t work; Vec3 target; int32_t pace; } listens{order.move.kind, order.move.target, order.move.speed};   // seen by everybody, himself as well, only in the next frame
  const Unasked may = unasked(state, s);
  const bool begins = hit && !may.at_penalty && parts.stagger->may_begin(hit->falls);
  if (begins) {
    end_action(action, motion, s, parts);
    begin_action(action, hit->falls ? kFalls : kStaggers, motion, body, s);
  }
  const bool tackles = !begins && !may.guards && may.plays_ball && parts.tackle && parts.tackle->begins_by_himself(lets_go_for_tackle(action, motion, s, parts));
  if (tackles) {
    end_action(action, motion, s, parts);
    begin_action(action, kTackles, motion, body, s);
    listens = {kTakesBallAway, motion.position, 0};   // it counts as his order of this frame
  }
  // The game goes through what nobody has to order one after the other: the first that he can do counts (0x140A06DD0).
  const bool takes = !begins && !tackles && !order.kick && action.kind != kDuel && begins_trap(action, order, motion, s, parts);
  const bool dodges = !begins && !tackles && !takes && !may.at_penalty && action.kind != kDodge && lets_go_for_dodge(action, motion, s, parts) && parts.dodge->begins(action.task, may.guards);
  if (dodges) {
    end_action(action, motion, s, parts);
    begin_action(action, kDodge, motion, body, s);
    listens.work = parts.dodge->work(), listens.target = parts.dodge->heads_for().value_or(listens.target);
  }
  const bool blocks = !begins && !tackles && !takes && !dodges && !may.guards && may.plays_ball && parts.block && lets_go_for_block(action, motion, s) && parts.block->begins();
  if (blocks) {
    end_action(action, motion, s, parts);
    begin_action(action, kBlock, motion, body, s);
  }
  const bool surprised = !begins && !tackles && !takes && !dodges && !blocks && !may.guards && lets_go_for_surprise(action, motion, s, parts) && parts.surprise->begins();
  if (surprised) {
    end_action(action, motion, s, parts);
    begin_action(action, kSurprise, motion, body, s);
    listens.work = kIsSurprised;
  }
  const bool unasked_so_far = begins || tackles || dodges || blocks || surprised;
  if (const std::optional<KickOrder> clears = unasked_so_far || may.guards ? std::nullopt : kick_off_own_line(state, s, setting)) {
    if (!parts.kick) parts.kick.emplace(state, traits, s, setting);
    if (parts.kick->begins(*clears)) {   // never again while he kicks (0x140724CC0)
      order.action = clears->action, order.kick = clears, order.kick_found = true;
      order.trap.reset(), order.skill.reset(), order.tackles = order.slides = false;
      order.move.kind = listens.work = kTaskClearance;
    }
  }
  if (tackles || blocks || surprised) action.duel.step = 0;
  const bool struggles = !begins && !tackles && !takes && !dodges && !blocks && !surprised && !may.guards && parts.duel && action.kind != kDuel && parts.duel->begins(lets_go_for_duel(action, motion, s, parts));
  if (struggles) {
    end_action(action, motion, s, parts);
    begin_action(action, kDuel, motion, body, s);
  }
  if (!struggles && (order.tackles || order.slides) && out_of_duel(action) && match.ball_owner != player) {   // by button
    const int32_t begins = order.slides ? parts.slide->aim() : kTackles;
    end_action(action, motion, s, parts);
    begin_action(action, begins, motion, body, s);
    action.duel.step = 0;
  }
  const bool kick_taken = !tackles && !dodges && !blocks && action.kind != kDuel && take_action(action, order, motion, body, s, parts);
  tell_action(s, action);
  body.form.action = action.kind, body.form.style = order.move.style;
  switch_at_touches(action.parts,
                    {.action = action.kind, .on_the_way = action.kind == kTackles ? action.tackle.step <= 1 : action.slide.step <= 1, .technique = ball_use(action),
                     .too_late = state.control.touch_player != player && state.control.touch_frame > match.frame - s.clip_frames,
                     .misses = is_open_play_kick(action.kind) && action.kick.plan.nearly != 0,
                     .pushed_off = square(state.contacts[i].carried.x) + square(state.contacts[i].carried.z) > 0.010000001f},
                    {.clip = action.frames > 0 ? motion.clip : -1, .mirrored = motion.mirrored, .touch = action.touch, .seconds = seconds_played(body, motion.clip, performer),
                     .speed = motion.play_speed, .rate = match.rate},
                    setting.trapping.release, setting.animation.info);

  if (action.kind != kMoves && action.kind != kWatches) straighten_up(motion, match.rate);   // 0x1406E6410
  PlayerFrame out;
  std::optional<KickRecord> dribbles_on;   // the touch of a plain dribble
  if (begins) {
    parts.stagger->begin(*hit);
  } else if (action.kind == kDuel) {
    std::optional<int32_t> next;
    if (struggles) parts.duel->begin();
    else parts.duel->play(next);
    if (next) action.duel.step = 0, begin_action(action, *next, motion, body, s);
  } else if (dodges) {
    parts.dodge->begin();
  } else if (action.kind == kSurprise) {
    std::optional<int32_t> next;
    if (surprised) parts.surprise->begin(next);
    else parts.surprise->play(next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (action.kind == kBlock) {
    std::optional<int32_t> next;
    if (blocks) parts.block->begin();
    else parts.block->play(next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (staggers_or_falls(action.kind) || action.kind == kDodge) {
    std::optional<int32_t> next;
    if (action.kind == kDodge) parts.dodge->play(next);
    else parts.stagger->play(order, next);
    if (next) begin_action(action, *next, motion, body, s);
    if (next == kDribbles) {
      action.parts.let_through(BallParts::kArms);
      tell_action(s, action);
      out = dribble_frame(state, order, traits, s, setting, dribbles_on);
    }
  } else if (action.kind == kTackles) {
    std::optional<int32_t> next;
    if (action.tackle.step == 0) parts.tackle->begin();
    else parts.tackle->play(next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (slides(action.kind)) {
    std::optional<int32_t> next;
    if (action.slide.step == 0) parts.slide->begin();
    else parts.slide->play(order, next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (saves_or_picks_up(action.kind) || action.kind == kGetsReady) {
    std::optional<int32_t> next;
    if (action.kind == kPicksUp) parts.save->pick_up(next);
    else if (action.kind == kGetsReady) parts.save->gets_ready(next);
    else if (action.save.step == 0) parts.save->begin(next);
    else parts.save->play(next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (plays_from_hands(action.kind)) {
    std::optional<int32_t> next;
    out = parts.release->play(next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (takes_penalty(action.kind)) {
    std::optional<int32_t> next;
    if (!parts.penalty) parts.kick.emplace(state, traits, s, setting), parts.penalty.emplace(state, traits, s, setting, *parts.kick);   // he begins to wait in this frame
    parts.penalty->play(order.move.kind, next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (is_open_play_kick(action.kind)) {
    std::optional<int32_t> next;
    out = parts.kick->play(order.kick && order.kick->action == action.kind ? &*order.kick : nullptr, order.move, order.move.kind, next);
    if (next) begin_action(action, *next, motion, body, s);
  } else if (action.kind == kTraps || action.kind == kSkill) {
    std::optional<int32_t> next;
    const DribbleOrder dribbling = dribble_order(order);
    const DribbleSituation view = dribbling_view(state, traits, s, setting);
    if (action.kind == kTraps) out = parts.trap->play(view, dribbling, order.trap.value_or(TrapOrder{}), next);
    else out = parts.skill->play(TableDribbleFrame(state, order, traits, s, setting, dribbling, view).for_plain_dribble(), dribbling, order.skill.has_value() || state.commands[static_cast<size_t>(player)].skill_waits, next);
    if (next) begin_action(action, *next, motion, body, s);
    if (next == kTableDribble) {
      tell_action(s, action);
      const bool missing = out.missing;
      out = TableDribbleFrame(state, order, traits, s, setting, dribbling, dribbling_view(state, traits, s, setting)).take_over(), out.missing |= missing;
    }
    if (next == kDribbles) {
      tell_action(s, action);
      const bool missing = out.missing;
      out = dribble_frame(state, order, traits, s, setting, dribbles_on), out.missing |= missing;
    }
  } else if (action.by_table) {
    std::optional<int32_t> next;
    out = parts.table->play(next);
    if (next) begin_action(action, *next, motion, body, s);
    if (next == kDribbles) {
      tell_action(s, action);
      const bool missing = out.missing;
      out = dribble_frame(state, order, traits, s, setting, dribbles_on), out.missing |= missing;
    }
  } else if (action.kind == kDribbles) {
    out = dribble_frame(state, order, traits, s, setting, dribbles_on);
  } else {
    std::optional<MoveResult> own = move_as_keeper(state, order, traits, s, setting);
    MoveResult r = own ? std::move(*own) : move_player(order.move, motion, s, state.random[i]);
    r.turns_to_see = turns_moving(gaze(state, i), motion);
    r.feet.at_rest = !s.goalkeeper && gait_stands(gait_of(motion, s.kmh));
    if (!own && action.caught.hand != 0) order_arms(walk_with_ball(action.caught, body, motion, performer), action.caught, body, match.rate);
    move_body(body, motion, r, !own, performer);
  }
  if (left_hands || (action.parts.takes != 0 && match.touch_player == player && match.touch_frame == match.frame)) let_go_after_touch(action.parts, action.kind, action.duel.step, ball_use(action));
  forget_after_touch(action.parts, player, action.kind, match);
  if (saves_or_picks_up(action.kind) && parts.save) out = parts.save->meets_ball();
  if (action.kind == kTraps && parts.trap) out.touches = parts.trap->meets_ball();
  if (is_open_play_kick(action.kind) && parts.kick) out.touches = parts.kick->meets_ball();
  if (action.kind == kPenalty && parts.penalty) out.touches = parts.penalty->meets_ball();
  if (action.kind == kTackles && parts.tackle) out.touches = parts.tackle->meets_ball();
  if (slides(action.kind) && parts.slide) out.touches = parts.slide->meets_ball();
  if (action.kind == kDuel && parts.duel) out.touches = parts.duel->meets_ball();
  if (action.kind == kSkill && parts.skill) out.touches = parts.skill->meets_ball();
  if (action.by_table && parts.table) out.touches = parts.table->meets_ball();
  if (dribbles_on) out.touches = dribble_meets_ball(state, *dribbles_on, traits, s, setting);
  carry_ball(state, player, traits, setting.animation, match.rate);
  reach_for_opponent(state, order, s, before, last_step);
  for (int32_t* count : {&action.frames, &action.since_stagger, &action.since_duel, &action.since_tackle, &action.since_ball_action, &action.since_dodge}) *count = std::min(*count + 1, kMostFrames);
  if (action.dribble.long_touch_rest != 0) --action.dribble.long_touch_rest;
  action.behind_line = behind_goal_line(action.behind_line, motion.position, match.pitch);
  action.task_frames = action.task == listens.work ? std::min(action.task_frames + 1, kMostFrames) : 0;
  if (action.task != listens.work) action.task_before = action.task;
  action.task = listens.work, action.target = listens.target, action.pace = listens.pace, action.style = order.move.style;
  out.kick_taken = kick_taken;
  return out;
}

// 0x140933450 and 0x140931360: an order for a skill move waits, too. Tells in `asked` what comes of it in this frame.
SkillAnswer ask_for_skill(MatchState& state, int player, const PlayerCommand& command, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder& asked) {
  const size_t i = static_cast<size_t>(player);
  CommandMemory& memory = state.commands[i];
  const PlayerMovement& motion = state.motion[i];
  const PlayerAction& action = state.actions[i];
  const int32_t owner = state.control.owner;
  const bool feint = command.kind == CommandKind::kick_feint;   // 0x14094E6F0
  if (command.tricks() && (feint || !memory.waiting.kicks())) {
    const KeptDistances& kept = state.distances;
    const float side = attack_sign(player);
    SkillAsker who{.place = motion.position, .facing = motion.facing, .goal_way = feint ? kept.goal(side).ball_way : kept.to_goal(player, side), .controls = traits.skill_controls, .frame = match.frame};
    if (memory.on_way) who.on_way_to = memory.way_end;
    memory.skill = skill_order({feint ? kKickFeint : command.skill, command.other_side != 0, static_cast<float>(command.degrees), command.share()}, who);
    if (feint) memory.skill.strength = static_cast<float>(command.power) / 127.0f;
    memory.skill_waits = true, memory.waiting = {};
  } else if (memory.skill_waits) {
    const BallControl& ball = state.control;
    const bool own = ball.touch_player == player, goes = asked.move.speed != 0 && !command.tricks();
    const WaitingSkill now{.action = action.kind, .trick = action.skill.trick, .own_touch = own && ball.touch_frame == match.frame, .own_trap = own && ball.touch_kind == kTraps,
                           .walks_on = goes, .steadily = command.kind == CommandKind::dribble_steady};
    if (memory.waiting.kicks() || (on_pitch(owner) && owner != player) || skill_order_ends(memory.skill, now)) memory.skill_waits = false;
    // These follow the stick.
    if (steps_on_ball(memory.skill.number) && goes) memory.skill.aim = direction(motion.position, asked.move.target);
    if (memory.skill.number == kKickFeint && !command.tricks()) memory.skill.undirected = !goes, memory.skill.aim = goes ? direction(motion.position, asked.move.target) : math::wrapped_degrees(motion.facing);
  }
  if (!memory.skill_waits) return SkillAnswer::dropped;
  asked.skill = memory.skill;
  const MoveMatch now = with_ball(match, state);
  const MoveSituation s = situation(state, player, asked, traits, now, setting);
  Parts parts(state, asked, traits, s, setting);
  std::optional<SkillDecision> decision;
  if (lets_go_for_skill(action, motion, s, parts)) decision = parts.skill->decide(memory.skill);
  const SkillAnswer answer = answer_skill(memory.skill, decision, action.kind, owner == player);
  if (answer != SkillAnswer::begins) asked.skill.reset();
  if (answer == SkillAnswer::begins || answer == SkillAnswer::steps_on) {
    const bool begins = answer == SkillAnswer::begins;
    asked.action = begins ? kSkill : kDribbles, asked.close = false, asked.manner = begins ? 0 : 1, asked.stick_way.reset();
    asked.move.speed = begins ? 0 : 4, asked.move.kmh = begins ? 0.0f : 28.0f, asked.move.look_elsewhere = false;
    asked.move.target = motion.position;
    go(asked.move.target, memory.skill.aim, kAheadInSkill);
  }
  if (answer == SkillAnswer::steps_on) memory.skill.number = kStepOnBall;
  else if (answer != SkillAnswer::waits) memory.skill_waits = false;
  return answer;
}

// 0x1409F72C0: while an order waits the stick shows him no way.
void stay_at(const Vec3& place, PlayerOrder& asked) { asked.move.target = place, asked.move.speed = 0, asked.move.kmh = 0, asked.stick_way.reset(); }

void go_on_or_not(const MatchState& state, int player, CommandKind kind, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder& asked) {
  constexpr float kFar = 2.0f;
  const size_t i = static_cast<size_t>(player);
  const PlayerMovement& motion = state.motion[i];
  const PlayerAction& action = state.actions[i];
  WaitingOwner who{.place = motion.position, .step = motion.position - motion.position_before, .facing = motion.facing, .height = traits.height / 100.0f, .in_skill_move = action.kind == kSkill,
                   .on_way = state.commands[i].on_way != 0, .from_ball = state.distances.metres(player)};
  if (action.kind == kDribbles || action.by_table)
    who.slows_down = gait_of(state, i, setting.animation, match.rate) == kGaitSlows;
  if (goes_on_waiting(who, state.ball_path.published, match.rate)) {
    const bool only_runs = action.kind != kSkill && setting.animation.info.touches.of(motion.clip).empty();
    ask_to_go_on(asked, motion.position, motion.way, only_runs || level(motion.position, state.ball.now.position) > kFar, match.pitch);
  } else {
    stay_at(motion.position, asked);
  }
  asked.manner = kind == CommandKind::keep ? 0 : 2;
}

namespace {
// 0x1409634B0
int32_t whom_to_press(const MatchState& state, const MoveSituation& s, const PlayerSetting& setting) {
  if (on_pitch(s.match.ball_owner)) return s.match.ball_owner;
  for (const int32_t p : nearest_opponents_to_ball(s)) {
    if (!on_pitch(p)) break;
    const TackleBody him = tackle_body(state, s, setting, p);
    if (him.touch != 0 && him.frame < him.touch && him.action >= kDribbles && him.action <= 10) return p;   // dribbles, traps and kicks
  }
  const int32_t next = state.next_play.player, touch = s.match.touch_kind, receiver = state.ball_report.published.kick.receiver;
  if (on_pitch(next) && team_of(next) != team_of(s.player)) return next;
  if (!on_pitch(next) && ((touch >= 1 && touch <= 3) || touch == 16) && on_pitch(receiver)) return receiver;   // a pass
  return state.next_play.first[static_cast<size_t>(team_of(s.player))];   // of his own team: a fault of the original
}

// While the button is held he goes for the opponent at the ball, whatever the stick says.
std::optional<PlayerOrder> order_to_press(MatchState& state, int player, const PlayerCommand& command, const Vec3& in_view, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  const MoveMatch play = with_ball(match, state);
  const MoveSituation s = situation(state, player, {}, traits, play, setting);
  const int32_t who = whom_to_press(state, s, setting);
  if (!on_pitch(who)) return {};
  const auto body = [&](int32_t p) { return PressBody{tackle_body(state, s, setting, p), s.players[static_cast<size_t>(p)].action_way, state.actions[static_cast<size_t>(p)].pace}; };
  const BallPath& path = state.ball_path.published;
  const PressRun run = press({.ball = path, .pitch = match.pitch, .constants = setting.pressing, .own = body(player), .other = body(who), .from_ball = s.kept.metres(player),
                              .other_to_ball = s.kept.to_ball(who), .owned = who == play.ball_owner, .ball_way = play.ball_way,
                              .next_play = state.next_play.place, .plays_next = state.next_play.player == player, .meets_ball = state.plans[i].at,
                              .just_touched = match.frame <= state.control.touch_frame, .to_goal = s.kept.goal(attack_sign(player)).ball_way,
                              .way_end = state.commands[i].way_end, .to_ball = s.kept.to_ball(player), .with_opponent = state.plans[i].with_opponent != 0, .side = static_cast<int32_t>(attack_sign(player)), .sprints = command.flags != 0, .aggression = traits.aggression, .rate = match.rate},
                             state.commands[i].press);
  PlayerOrder order{.action = run.action};
  order.move = {.kind = kPress, .target = kept_out_of_goals(state.motion[i].position, run.target, match.pitch), .look_at = in_view, .look_elsewhere = run.action == 3, .style = run.style,
                .speed = run.pace, .kmh = run.kmh};
  // Without another command he goes on this way for a moment, like on that of a stick that has been let go.
  CommandMemory& memory = state.commands[i];
  memory.has_way = run.pace != 0, memory.late = 0, memory.target = order.move.target, memory.speed = run.pace, memory.kmh = run.kmh, memory.action = 2;
  return order;
}
}  // namespace

namespace {
// `match`: with_ball().
bool takes_ball(const MatchState& state, int player, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  const size_t me = static_cast<size_t>(player);
  if (state.distances.squared[me] > 100.0f) return false;   // may_take_ball() asks it too, but needs the board
  const int32_t owner = state.control.owner;
  return may_take_ball({.board = board_of(state, match, setting), .history = state.history, .tackling = setting.tackling, .trapping = setting.trapping, .player = player, .ball_winning = traits.ball_winning,
                        .soonest = TrapRules::soonest(traits.runner, match.rate), .owner_ball_use = on_pitch(owner) ? ball_use(state.actions[static_cast<size_t>(owner)]) : 0,
                        .ball_way = match.ball_way, .side = attack_sign(player), .keeper_holds = keeper_holds_ball(state.control, match),
                        .keeper_claims = state.keepers[static_cast<size_t>(team_of(player))].claims != 0});
}
}  // namespace

AskedKick asked_kick(const PlayerCommand& c) {
  return {.task = kick_task(c.kind), .direction = math::wrapped_degrees(static_cast<float>(c.degrees)), .stick = c.share(), .power = static_cast<float>(c.power) / 127.0f, .flags = c.flags};
}

namespace {
// 0x1409F3930. A ball that a team mate has, or that is nobody's and will not come to him soon, counts as further away; so does one that both of them follow back to his own goal.
int32_t style_without_ball(const MatchState& state, int player, const MoveOrder& asked, const MoveMatch& match) {
  constexpr int32_t kMoves = 2;   // the task
  constexpr float kMates = 25.0f, kComesElsewhere = 64.0f, kGoesBack = 25.0f, kNear = 49.0f, kHigh = 3.0f, kSameWay = 45.0f, kJustPlayed = 0.2f;
  const Vec3& place = state.motion[static_cast<size_t>(player)].position;
  const float side = attack_sign(player);
  const PlayerAction& so_far = state.actions[static_cast<size_t>(player)];
  float squared = level_squared(place, state.ball.now.position);
  if (const int32_t owner = state.control.owner; on_pitch(owner)) {
    if (team_of(owner) == team_of(player)) squared += kMates;
  } else if (match.frame - state.control.touch_frame > static_cast<int32_t>(match.rate * kJustPlayed + 0.5f)) {
    const Vec3& next = state.next_play.place;
    if (level_squared(place, next) > kNear || state.ball_path.published.point(1).position.y > kHigh) squared += kComesElsewhere;
    const float back = side > 0.0f ? 270.0f : 90.0f;
    if (angle(direction(place, asked.target), back) < kSameWay && angle(direction(place, next), back) < kSameWay) squared += kGoesBack;
  }
  const int32_t style = style_at(squared, so_far.style, side * place.x < 3.0f - match.pitch.penalty_area_x, so_far.task == kPress || so_far.task == kPress - 1);
  const auto in_hands = [&](int32_t keeper) { return on_pitch(keeper) && (state.control.held_by(keeper) || state.actions[static_cast<size_t>(keeper)].kind == kPunt); };
  if (std::any_of(match.goalkeepers.begin(), match.goalkeepers.end(), in_hands)) return 3;
  return asked.kind == kMoves && state.history.side == team_of(player) ? std::max(style, 2) : style;
}

// He may keep his eyes on the ball while the user moves him (watches_ball). True: a rule decides that is not ported. Not included: for a moment after the cursor has come to him he does not
// (the change of players, slice D).
bool watch_the_ball(const MatchState& state, int player, PlayerOrder& asked, int32_t& since_sprint, const MoveMatch& match, const MoveConstants& constants) {
  constexpr int32_t kMovesTask = 2, kSprint = 4, kSprintLasts = 5;
  if (asked.move.kind != kMovesTask) return since_sprint = 0, false;
  if (state.actions[static_cast<size_t>(player)].task != kMovesTask) since_sprint = 0;
  since_sprint = asked.move.speed == kSprint ? kSprintLasts : std::max(since_sprint - 1, 0);
  // Not included either: his side's first man at a ball that is nobody's does not. The original leads that man to the ball (slice D), so he is hardly ever moved by the stick alone.
  if (asked.action != kMoves || asked.move.speed == 0 || since_sprint != 0 || state.history.side == team_of(player) || std::find(match.goalkeepers.begin(), match.goalkeepers.end(), player) != match.goalkeepers.end()) return false;
  const BallPath& ball = state.ball_path.published;
  const Watches watches = watches_ball({.place = state.motion[static_cast<size_t>(player)].position, .target = asked.move.target, .ball = ball.point(0).position, .ball_soon = ball.point(1).position,
                                        .next_play = state.next_play.place, .owned = on_pitch(state.control.owner), .side = attack_sign(player), .goal_line = match.pitch.goal.line, .near = constants.watches_near});
  if (watches == Watches::yes) asked.action = kWatches, asked.move.look_elsewhere = true;
  return watches == Watches::unsettled && constants.watches_wide;
}

// The order of a push of the second stick (flick_order.h) takes the place of what the sticks say. 0x1409323D0, 0x1409F4DB0
void follow_flick(MatchState& state, int player, const PlayerCommand& command, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder& asked) {
  const size_t i = static_cast<size_t>(player);
  FlickOrder& flick = state.commands[i].flick;
  if (!setting.skills.strict) return;
  const PlayerMovement& motion = state.motion[i];
  const PlayerAction& action = state.actions[i];
  if (flick.waits) {
    const BallControl& ball = state.control;
    const TableDribbleMemory& table = action.table;
    const int32_t first = state.next_play.first[static_cast<size_t>(team_of(player))];
    const std::span<const anim::Touch> touches = setting.animation.info.touches.of(motion.clip);
    const FlickMoment now{.frame = match.frame, .rate = match.rate, .side_has_ball = state.history.side == team_of(player), .leaves_it = first != player && ball.owner != player,
                          .touched = ball.touch_frame, .touch_kind = ball.touch_kind, .own_touch = ball.touch_player == player, .squared_from_touch = level_squared(state.history.touches[0].place, motion.position),
                          .action = action.kind, .action_begins = action.frames <= 1, .looks_for_trap = action.trap.step_now == TrapStep::may_look_again || action.trap.step_now == TrapStep::after_bad_touch,
                          .clip_frame = situation(state, player, asked, traits, match, setting).clip_frames, .clip_touch = touches.empty() ? 0 : anim::match_frames(touches.front().frame, 1.0f, match.rate),
                          .by_table = action.by_table != 0, .table_since = table.since, .table_holds = table.holds_on != 0, .table_keeps_row = table.keeps_row != 0, .across = table.shown_as == kDribblesSteadily,
                          .kind = asked.move.kind, .asked = asked.action, .goes = asked.move.speed != 0, .tricks = command.tricks(), .kicks = command.kicks()};
    if (flick_order_ends(flick, now)) flick = {};
  }
  if (asked.action == kDribblesSteadily) {
    const float way = asked.stick_way.value_or(-1.0f);
    if (command.kind == CommandKind::dribble_steady && command.flags != 0) flick = {.waits = true, .since = match.frame, .way = way};
    else if (flick.waits) turn_flick(flick, way, asked.move.speed != 0, action.kind == kTraps);
  }
  if (!flick.waits) return;
  constexpr float kAhead = 5.0f;   // metres
  asked.action = kDribblesSteadily, asked.move.look_elsewhere = true, asked.close = false, asked.stick_way = flick.way;
  asked.move.kind = 3, asked.move.speed = 3, asked.move.kmh = 16.0f, asked.move.target = motion.position;
  go(asked.move.target, flick.way, kAhead);
  asked.ball_aside = flick.slides != 0, asked.more_ways = flick.more_ways != 0;
}
}  // namespace

PlayerDecision order_without_kick(MatchState& state, int player, const PlayerCommand& command, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  const PlayerMovement& motion = state.motion[i];
  const Gaze& looks = state.gazes[i];
  Commanded around{.place = motion.position, .in_view = looks.steps_kind == Gaze::place ? looks.steps_at : state.ball.now.position, .with_ball = state.control.owner == player, .pitch = &match.pitch};
  std::optional<PlayerOrder> presses;
  if (command.kind == CommandKind::press) presses = order_to_press(state, player, command, around.in_view, traits, match, setting);
  else state.commands[i].press = {};
  PlayerOrder asked = presses ? *presses : order_from(command, around, state.commands[i]);
  if (!presses && !around.with_ball) asked.move.style = style_without_ball(state, player, asked.move, match);
  if (!presses) follow_flick(state, player, command, traits, match, setting, asked);
  if (command.stops()) face_while_stopping(asked, command.kind, around.with_ball, motion, attack_sign(player), state.distances.to_goal(player, attack_sign(player)), state.ball_path.published);
  asked.tackles = command.kind == CommandKind::tackle, asked.slides = command.kind == CommandKind::slide;
  if (asked.tackles && !around.with_ball) asked.move.kind = kTakesBallAway, stay_at(motion.position, asked);   // 0x140971990
  const bool missing = !presses && !around.with_ball ? watch_the_ball(state, player, asked, state.commands[i].since_sprint, match, setting.moving) : (state.commands[i].since_sprint = 0, false);
  return {asked, missing};
}

void take_ball(MatchState& state, int player, const PlayerCommand& command, const PlayerOrder& wanted, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder& asked) {
  const size_t i = static_cast<size_t>(player);
  state.commands[i].on_way = asked.move.speed != 0, state.commands[i].way_end = asked.move.target;
  // While he takes it he may still change his mind about where to go with it.
  const bool traps = state.actions[i].kind == kTraps;
  const MoveMatch with_control = with_ball(match, state);
  if (!traps && !takes_ball(state, player, traits, with_control, setting)) return;
  const MoveSituation s = situation(state, player, asked, traits, with_control, setting);
  asked.trap = trap_order({.around = s, .motion = state.motion[i], .command = command, .asked = wanted, .constants = setting.trapping, .frames_to_touch = touch_frame(state, i, setting.animation, match.rate) - s.clip_frames,
                           .way_speed = state.actions[i].pace});
}

void complete_cross(KickOrder& order, int32_t player, const MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  if (order.aim_kind != kTaskCross) return;
  const int32_t receiver = order.command.wish.receiver;
  ask_for_cross(order.command, {.ball = state.ball.now.position, .facing = state.motion[static_cast<size_t>(player)].facing, .attack_way = 90.0f * attack_sign(player),
                                .receiver_height = on_pitch(receiver) ? setting.builds[static_cast<size_t>(receiver)].height / 100.0f : 0.0f, .steps_per_second = match.rate}, setting.kicking.cross);
}

PlayerDecision command_player(MatchState& state, int player, const PlayerCommand& command, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  const PlayerMovement& motion = state.motion[i];
  const Vec3 ball = state.ball.now.position;
  const bool his = state.control.owner == player;
  auto [asked, missing] = order_without_kick(state, player, command, traits, match, setting);
  // 0x140933450: an order to kick waits until he can follow it, while the ball is his; the aim is taken anew in every frame.
  PlayerCommand& waiting = state.commands[i].waiting;
  if (waiting.kicks() && kick_order_ends(state, player, state.commands[i].waits_since)) waiting = {}, state.commands[i].wants_ball = false;
  if (command.kicks() && replaces(waiting, command)) waiting = command, state.commands[i].waits_since = match.frame;
  if (waiting.kicks()) {
    const float side = attack_sign(player);
    std::vector<KickSide::Opponent> opponents;
    for (size_t p = 0; p < state.motion.size(); ++p) {
      if (team_of(static_cast<int32_t>(p)) == team_of(player) || state.bodies[p].now.clip < 0) continue;
      const PlayerMovement& him = state.motion[p];
      const float ahead = runs_on(state.actions[p].kind) ? static_cast<float>(frames_of(kSoon, match.rate)) : 0.0f;
      opponents.push_back({him.position, plus(him.position, ahead, him.position - him.position_before)});
    }
    const OrderedKick kick = order_kick(asked_kick(waiting),
                                        {.place = motion.position, .ball = ball, .facing = motion.facing, .owner = his, .side = side, .to_goal = state.distances.to_goal(player, side), .pitch = match.pitch, .next = state.next_play.place, .opponents = opponents});
    if (kick_has_ended(state.actions[i], kick.order.action)) waiting = {}, state.commands[i].wants_ball = false;   // that kick is over or was broken off
    else asked.kick = kick.order, missing |= kick.missing, complete_cross(*asked.kick, player, state, match, setting);
  }
  const bool skill_waits = ask_for_skill(state, player, command, traits, match, setting, asked) == SkillAnswer::waits;
  // 0x140933450: whoever wants to kick goes for the ball at once, from the first frame of the button until the order has ended.
  CommandMemory& memory = state.commands[i];
  if (command.kind == CommandKind::keep || command.kind == CommandKind::clear || (command.kind == CommandKind::none && waiting.kicks())) memory.wants_ball = true;
  asked.chases = memory.wants_ball != 0;
  if (his && (waiting.kicks() || skill_waits || command.kind == CommandKind::keep)) go_on_or_not(state, player, command.kind, traits, match, setting, asked);
  if (!on_pitch(state.control.owner) && waiting.kicks()) stay_at(motion.position, asked);
  take_ball(state, player, command, asked, traits, match, setting, asked);
  return {asked, missing};
}

PlayerFrame follow_command(MatchState& state, int player, const PlayerDecision& decision, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, const StaggerSituation* hit) {
  const size_t i = static_cast<size_t>(player);
  CommandMemory& memory = state.commands[i];
  PlayerCommand& waiting = memory.waiting;
  // 0x140932010: with the kick begun the order is done, but those of a through pass and a cross are given again until he meets the ball.
  const int32_t played = is_open_play_kick(state.actions[i].kind) ? frames_played(state.bodies[i], state.motion[i].clip, traits.performer(setting.animation, match.rate)) : -1;
  const int32_t touch = touch_frame(state, i, setting.animation, match.rate);
  const bool again = (waiting.kind == CommandKind::through_pass || waiting.kind == CommandKind::cross) && played < touch;
  const bool strikes = played > 0 && played == touch;
  PlayerFrame out = move_player_frame(state, player, decision.order, traits, match, setting, hit);
  out.missing |= decision.missing;
  if ((out.kick_taken && !again) || strikes) waiting = {}, memory.wants_ball = false;
  if (state.actions[i].kind == kSkill) memory.wants_ball = false;
  return out;
}

namespace {
// 0x1408B5080: the ball is his, lies still or comes to him. 0x1408B5250: he stands (by his speed here, by the original's kind of gait there: probable).
SkillMoment skill_moment(const MatchState& state, int player, const PlayerTraits& traits, const MoveMatch& match) {
  constexpr float kAhead = 30.0f, kStill = 0.05f;
  const PlayerMovement& motion = state.motion[static_cast<size_t>(player)];
  const Vec3& speed = state.ball.now.velocity;
  SkillMoment out{.facing = motion.facing, .left_footed = traits.kicking.left_footed, .one_stick = traits.skill_controls == 1, .action = state.actions[static_cast<size_t>(player)].kind,
                  .frames_since_touch = match.frame - state.control.touch_frame};
  out.ball_near = state.control.owner == player || level_squared(speed, {}) == 0.0f || angle(math::direction_degrees(speed), state.distances.to_ball(player)) < kAhead;  // 0x1408B5080
  out.stands = kmh_from(level(motion.position, motion.position_before), match.rate) < kStill;
  return out;
}

// Low and near enough to go for it, and not at the feet of his own team. 0x1408BB290. shortcut: the original first asks whether an opponent is at the ball (0x140A50E00); with
// one that is nobody's it looks at the way there of both.
bool may_win_ball(const MatchState& state, int player) {
  constexpr float kHighest = 1.0f, kFarthest = 15.0f;
  const Vec3& ball = state.ball.now.position;
  const int32_t owner = state.control.owner;
  return !(on_pitch(owner) && team_of(owner) == team_of(player)) && ball.y <= kHighest && level(state.motion[static_cast<size_t>(player)].position, ball) <= kFarthest;
}

// 0x1408BB220, 0x1408BB420: a tackle for its button pressed twice in short order, a slide for one press of its own; he presses as long as the first one is held.
CommandKind defends(const MatchState& state, int player, const PadHistory& held) {
  if (!may_win_ball(state, player)) return CommandKind::none;
  if (held.pressed(Pad::slide, 0)) return CommandKind::slide;
  if (!held.ago(0).holds(Pad::press)) return CommandKind::none;
  return held.pressed_twice(Pad::press) ? CommandKind::tackle : CommandKind::press;
}
}  // namespace

PlayerCommand user_command(MatchState& state, int player, const Pad& pad, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  CommandMemory& memory = state.commands[i];
  const PlayerMovement& motion = state.motion[i];
  const BallControl& control = state.control;
  const bool owner = control.owner == player, loose = !on_pitch(control.owner), ours = on_pitch(control.touch_player) && team_of(control.touch_player) == team_of(player);
  const Vec3& ball = state.ball.now.position;
  KickMoment moment{.owner = owner, .forward = attack_sign(player) * motion.position.x, .crosses = crosses_from(owner ? motion.position : ball, attack_sign(player), match.pitch), .facing = motion.facing};
  moment.may_kick = owner || ((loose || team_of(control.owner) == team_of(player)) && (memory.kick.kick != CommandKind::none || std::fabs(ball.x - motion.position.x) < kNearBall));
  moment.action = state.actions[i].kind, moment.clip_frames = frames_played(state.bodies[i], state.motion[i].clip, traits.performer(setting.animation, match.rate));
  moment.touch_frame = touch_frame(state, i, setting.animation, match.rate);
  moment.pretends = moment.action == kSkillMove && state.actions[i].skill.number == kKickFeint;
  moment.waits = memory.waiting.kicks() || memory.skill_waits;
  moment.other_touched = control.touch_player != player && control.touch_frame == match.frame && match.frame != 0;
  moment.team_touch_kind = loose && ours ? control.touch_kind : 0, moment.frames_since_touch = match.frame - control.touch_frame;
  UserInput& user = state.users[static_cast<size_t>(team_of(player))];
  user.held.add(pad);
  moment.in_hands = control.held_by(player), moment.lets_go = user.held.pressed_twice(Pad::sprint), moment.attack = attack_sign(player) > 0.0f ? 90.0f : 270.0f;
  moment.stretched = saves(moment.action) && state.actions[i].save.wanted.stretched();
  const std::optional<PlayerCommand> skill = skill_command_from(user.held, setting.gestures, skill_moment(state, player, traits, match), setting.skills, user.search);
  if (skill && memory.kick.order == KickPress::not_sent) memory.kick = {};  // 0x1408B35A0: it takes a kick button's word away
  const PlayerCommand kick = kick_command_from(pad, moment, setting.gauge, match.rate, memory.kick, memory.buttons_before), way = command_from(pad, state.history.side == team_of(player), memory);
  memory.buttons_before = pad.buttons;
  const PlayerCommand stop = stop_command_from(user.held, state.keepers[static_cast<size_t>(team_of(player))].hands.let_go == kNoPlayer, match.rate, memory.faces_ahead);
  const PlayerCommand defence{.kind = defends(state, player, user.held), .flags = pad.holds(Pad::sprint)};
  return skill ? *skill : kick.kind != CommandKind::none ? kick : defence.kind != CommandKind::none ? defence : stop.kind != CommandKind::none ? stop : way;
}

namespace {
// He waits at the ball until the button has been let go; after the kick he is steered as always.
PlayerDecision steer_penalty(MatchState& state, int player, const Pad& pad, const MoveMatch& match, const PlayerSetting& setting) {
  const size_t i = static_cast<size_t>(player);
  CommandMemory& memory = state.commands[i];
  const Vec3 aim = penalty_aim(pad.sticks[0], state.ball.now.position.x >= 0.0f ? 1.0f : -1.0f, match.pitch.goal, setting.kicking.penalty);
  const std::optional<KickCommand> kick = penalty_of_user(pad, state.actions[i].kind == kWaitsAtPenalty, aim, match.rate, memory.kick, memory.buttons_before);
  memory.buttons_before = pad.buttons, state.users[static_cast<size_t>(team_of(player))].held.add(pad);
  PlayerDecision out{.order = {.action = kWaitsAtPenalty}};
  out.order.move.target = state.motion[i].position;
  if (kick) out.order.kick = KickOrder{.action = kPenalty, .aim_kind = kTaskShot, .command = *kick};
  return out;
}
}  // namespace

PlayerDecision steer_player(MatchState& state, int player, const Pad& pad, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting) {
  if (match.phase == 3 && match.restart == kPenaltyRestart && match.taker == player) return steer_penalty(state, player, pad, match, setting);
  return command_player(state, player, user_command(state, player, pad, traits, match, setting), traits, match, setting);
}

void PlayersInTurn::acted(int player, const MatchState& published) {
  const size_t i = static_cast<size_t>(player);
  done_[i] = Done{state_.motion[i], state_.bodies[i], state_.actions[i]};
  state_.motion[i] = published.motion[i], state_.bodies[i] = published.bodies[i], state_.actions[i] = published.actions[i];
  if (state_.control != published.control) touched_ = std::exchange(state_.control, published.control);
}

void PlayersInTurn::all_acted() {
  for (size_t i = 0; i < done_.size(); ++i)
    if (const std::optional<Done>& d = done_[i]) state_.motion[i] = d->motion, state_.bodies[i] = d->body, state_.actions[i] = d->action;
  if (touched_) state_.control = *touched_;
  done_ = {}, touched_ = {};
}

}  // namespace pes::match
