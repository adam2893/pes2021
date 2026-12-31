#include "match/player_frame_kick.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

#include "match/action_groups.h"
#include "match/ball_reach.h"
#include "match/duel_start.h"
#include "match/gait.h"
#include "match/kick_bend.h"
#include "match/kick_clip_rules.h"
#include "match/kick_order.h"
#include "match/match_board.h"
#include "match/pitch_math.h"
#include "match/player_contacts.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_tackle.h"
#include "match/player_move_rules.h"
#include "match/restart_aim.h"

namespace pes::match {
namespace {
constexpr int32_t kTraps = 7, kSkill = 18;   // PlayerAction::kind
constexpr float kReach = 0.1630289f, kReachOfSecondTouch = 0.21737187f;  // metres, 0x140724210
constexpr float kNearerWithHead = 0.054342967f, kReachOfPenalty = 0.3f;   // metres, 0x140724210, 0x1406DEB20

// A joint of his, seen from his place; none for a part between two joints.
std::optional<Vec3> joint_at(const Stance& s, int32_t part) {
  switch (part) {
    case 0: return s.pelvis;
    case 2: return s.left_knee;
    case 3: return s.left_foot;
    case 5: return s.right_knee;
    case 6: return s.right_foot;
    case 7: return s.belly;
    case 8: return s.chest;
    case 10: return s.head;
    case 14: return s.left_hand;
    case 18: return s.right_hand;
    default: return {};
  }
}

// Whether it is over for his touch of the ball: the action says so to the others.
bool is_too_late(const PlayerAction& action, const anim::MotionInfo& info, int32_t clip, int32_t frame, float rate) {
  if (is_open_play_kick(action.kind)) return action.kick.plan.nearly != 0;
  if (action.kind == kTackles) return action.tackle.missed != 0;
  if (slides(action.kind)) return action.slide.missed != 0;
  if (runs_with_ball(action.kind)) return !action.by_table && action.dribble.touched == 2;
  const auto touches = info.touches.of(clip);
  return action.kind == kTraps && action.trap.step_now != TrapStep::going_on && !touches.empty() && frame > anim::match_frames(touches.back().frame, 1.0f, rate);
}

Vec3 goal_of(const MoveSituation& s) { return {s.attack_side * s.match.pitch.goal.line, 0, 0}; }

// How somebody who may get the ball moves, as the kicker reads it.
PlayerMotion motion_of(const BoardPlayer& he, const PlayerAction& action, const anim::AnimationData& animation, float rate) {
  PlayerMotion m{.kmh = he.kmh, .direction = he.way, .runs = he.action == 0 || he.action == 2 || he.action == 3, .in_special_action = on_his_feet(he.action), .sprints = action.pace == 4,
                 .frames = static_cast<uint16_t>(he.played)};
  if (const auto leaves = animation.info.cancels.of(he.clip); !leaves.empty())
    m.may_leave = static_cast<float>(leaves.front().frame) / 30.0f, m.step_when_leaving = step_of_clip(he.clip, m.may_leave, {animation, 1.0f, rate});
  return m;
}

// The players as decisions about kicks see them.
// shortcut: nobody counts as a midfielder; fill it in with the formation (slice D).
PitchView see(const MatchState& state, const PlayerSetting& setting, const MoveMatch& match) {
  const MatchBoard board = board_of(state, match, setting);
  PitchView pitch;
  for (size_t p = 0; p < pitch.players.size(); ++p) {
    PitchPlayer& player = pitch.players[p];
    const BoardPlayer& he = board.players[p];
    player.takes_part = state.bodies[p].now.clip >= 0;
    if (!player.takes_part) continue;
    player.position = he.place, player.velocity = he.step, player.facing = he.facing, player.gait = he.gait, player.wants_to_go = state.plans[p].stops;
    player.cannot_reach = he.action >= 15 && he.action <= 17, player.height = static_cast<uint8_t>(he.height_cm);
    player.motion = motion_of(he, state.actions[p], setting.animation, match.rate);
  }
  for (size_t p = 0; p < pitch.players.size(); ++p) {
    if (!pitch.players[p].takes_part) continue;
    for (size_t team = 0; team < 2; ++team) {
      auto& row = pitch.near[p][team];
      size_t seen = 0;
      for (size_t q = team * kPlayersOfTeam; q < (team + 1) * kPlayersOfTeam; ++q) {
        if (q == p || !pitch.players[q].takes_part) continue;
        row[seen++] = {static_cast<int32_t>(q), level_squared(pitch.players[p].position, pitch.players[q].position)};
        pitch.bearing[p][q] = direction(pitch.players[p].position, pitch.players[q].position);
      }
      std::sort(row.begin(), row.begin() + static_cast<std::ptrdiff_t>(seen), [](const Neighbour& a, const Neighbour& b) { return a.distance_squared < b.distance_squared; });
    }
  }
  pitch.teams = {PitchTeam{.side = 1, .attack_direction = 90.0f, .lines = lines_of(state, match, 0)}, PitchTeam{.side = -1, .attack_direction = 270.0f, .lines = lines_of(state, match, 1)}};
  return pitch;
}
}  // namespace

float asked_way_of(const PlayerAction& a) {
  constexpr int32_t kTraps = 7;
  return sends_ball(a.kind) && !saves(a.kind) ? a.kick.direction : a.kind == kTraps ? math::wrapped_degrees(a.trap.way_after) : a.dribble.asked_way;
}

int32_t ball_use(const PlayerAction& action) {
  if (is_open_play_kick(action.kind)) return kick_type(action.kick.type).technique;
  return 13;  // also for one who dribbles: so in every recorded frame
}

KickFrame::KickFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      random_(state.random[static_cast<size_t>(around.player)]), pitch_(see(state, setting, around.match)),
      view_{.around = around, .ground = setting.kicking.ground, .lofted = setting.kicking.lofted, .shot = setting.kicking.shot} {
  view_.abilities = traits.kicking, view_.weak_foot_use = traits.with_ball.weak_foot_use, view_.help = traits.help, view_.jump = traits.jump;
  view_.number = traits.number, view_.free_kick_style = traits.free_kick_style, view_.own_tap_in = traits.number == 1631;
  view_.world = setting.world, view_.pitch = &pitch_;
  view_.other_keeper = s_.match.goalkeepers[static_cast<size_t>(1 - team_of(s_.player))];
  if (on_pitch(view_.other_keeper)) view_.keeper_distance = level(motion_.position, state.motion[static_cast<size_t>(view_.other_keeper)].position);
  view_.goal_squared = s_.kept.goal_squared(s_.player, s_.attack_side), view_.goal_distance = std::sqrt(s_.kept.goal(s_.attack_side).ball_squared);
  if (body_.glide.frame < body_.glide.frames) view_.glide_extra = body_.glide.extra;
  if (const ContactMemory& met = state.contacts[static_cast<size_t>(s_.player)]; met.pushed && on_pitch(met.other) && met.depth > 0.16f) view_.pushed_from = met.place;
  if (action_.kind == kDuel) {
    const int32_t step = action_.duel.step;
    view_.dribbles_past_early = (step >= 1 && step <= 3) || (step >= 7 && step <= 9), view_.dribbles_past = view_.dribbles_past_early || step == 10;
  }
  if (action_.kind == kSkill) view_.feinted = action_.skill.trick;
  look();
}

void KickFrame::look() {
  const auto touches = s_.animation.info.touches.of(motion_.clip);
  const size_t touch = action_.kind == 4 || action_.by_table ? static_cast<size_t>(action_.touch) : 0;
  view_.touch_frame = touch < touches.size() ? anim::match_frames(touches[touch].frame, 1.0f, s_.match.rate) : 0;
  view_.touch_ahead.reset();
  if (const int32_t rest = view_.touch_frame - s_.clip_frames - 1; is_open_play_kick(s_.action) && !touches.empty() && rest >= 0) view_.touch_ahead = rest;
  view_.dribble_holds = action_.kind == 4 && !action_.by_table && !may_kick_out_of_dribble(action_.dribble.step, s_.animation, motion_.clip, s_.clip_frames, s_.match.rate);
  view_.now = {.kicker = kicker(), .aim = action_.kick.command.wish.note.aim, .power = action_.kick.command.power, .asked_bend = action_.kick.command.wish.asked_bend,
               .receiver = action_.kick.command.wish.receiver, .low_cross = action_.kick.command.wish.low_cross, .limb = limb(), .special_action = state_.ball_report.published.special_action, .opponent_strength = pressed_by()};
}

// The strength of an opponent who presses him: for a second after a duel the nearest one, otherwise one who pushes him with his arm or holds him off.
std::optional<uint8_t> KickFrame::pressed_by() const {
  const auto strength = [&](int32_t of) { return setting_.builds[static_cast<size_t>(of)].physical; };
  if (action_.since_duel < static_cast<int32_t>(s_.match.rate))
    if (const int32_t near = nearest_opponent(s_, motion_.facing, 0, 0, 360, true); on_pitch(near)) return strength(near);
  const ContactMemory& met = state_.contacts[static_cast<size_t>(s_.player)];
  if (!met.pushed || !on_pitch(met.other) || team_of(met.other) == team_of(s_.player)) return {};
  const size_t he = static_cast<size_t>(met.other);
  if (!guards(state_.motion[he].memory.run_set) && !reaches(state_.actions[he].arm.use)) return {};
  return strength(met.other);
}

bool KickFrame::goes_on(const KickOrder& order) const { return order.action == action_.kind && view_.touch_frame > s_.clip_frames; }

bool KickFrame::begins(const KickOrder& order) {
  const BallControl& control = state_.control;
  if (control.touch_player != s_.player && s_.match.frame - control.touch_frame < frames_of(9.0f, s_.match.rate)) return false;   // 0x1409316E0
  view_.to_keeper = on_pitch(order.command.wish.receiver) && order.command.wish.receiver == s_.match.goalkeepers[static_cast<size_t>(team_of(s_.player))];
  return look_for_kick(order, action_.kick, motion_, view_, random_);
}

std::optional<int32_t> KickFrame::tries(const KickOrder& order) {
  if (!look_for_kick(order, action_.kick, motion_, view_, random_)) return {};
  return action_.kick.plan.frames;
}

KickAround KickFrame::around(const MoveOrder& next, int32_t work) const {
  const size_t kept = body_.steps.size(), ago = static_cast<size_t>(frames_of(3.0f, s_.match.rate));
  return {.view = view_, .next = next, .work = work, .clip_seconds = seconds_played(body_, motion_.clip, performer_), .clip_speed = body_.now.speed,
          .earlier_step = body_.steps[(static_cast<size_t>(body_.step) + kept - ago) % kept], .frames_since = {action_.since_stagger, action_.since_duel}};
}

int32_t KickFrame::end() { return end_kick(action_.kick, motion_, around({}, 2)); }

KickSpoilers KickFrame::spoilers() const {
  const float rate = s_.match.rate;
  const anim::MotionInfo& info = s_.animation.info;
  const Stance& own = body_.stance;
  KickSpoilers out{.contact = state_.contacts[static_cast<size_t>(s_.player)], .limb = limb_at_ball(info, motion_, action_.touch), .in_the_air = action_.in_the_air != 0};
  for (size_t p = 0; p < out.players.size(); ++p) {
    if (state_.bodies[p].now.clip < 0) continue;
    const PlayerMovement& motion = state_.motion[p];
    const PlayerAction& action = state_.actions[p];
    const Stance& stance = state_.bodies[p].stance;
    const auto placed = [&](const Vec3& joint) { return motion.position + math::turned(joint, motion.facing); };
    KickSpoiler& him = out.players[p];
    him.frame = frames_played(state_.bodies[p], motion.clip, {s_.animation, 1.0f, rate});
    if (has_touch(action.kind)) him.touch = shown_touch_frame(state_, p, s_.animation, rate), him.limb = limb_at_ball(info, motion, action.touch);
    if (is_open_play_kick(action.kind) && action.kick.plan.second_touch) him.touch = action.kick.plan.frames;
    him.in_hands = state_.control.held_by(static_cast<int32_t>(p)), him.too_late = is_too_late(action, info, motion.clip, him.frame, rate);
    him.aim = action.kind == kTackles ? action.tackle.aim : action.slide.aim;
    him.left_foot = placed(stance.left_foot), him.right_foot = placed(stance.right_foot);
  }
  if (on_pitch(out.contact.other)) out.to_other = direction(motion_.position, state_.motion[static_cast<size_t>(out.contact.other)].position);
  const auto placed = [&](const Vec3& joint) { return motion_.position + math::turned(joint, motion_.facing); };
  if (const std::optional<Vec3> at = joint_at(own, out.limb)) out.limb_at = placed(*at);
  out.pelvis = placed(own.pelvis);
  return out;
}

PlayerFrame KickFrame::play(const KickOrder* order, const MoveOrder& next, int32_t work, std::optional<int32_t>& leaves_for) {
  look();
  const KickSpoilers others = spoilers();
  KickAround situation = around(next, work);
  situation.spoilers = &others;
  KickResult r = kick_frame(order, action_.kick, motion_, situation, random_);
  action_.dribble.asked_way = action_.kick.direction, action_.dribble.way_before_step = action_.kick.facing_before;   // one value each in the original, whatever he does
  PlayerFrame out{.missing = r.missing};
  if (r.clip) {
    motion_.clip = r.clip->clip, motion_.mirrored = r.clip->mirrored, motion_.play_speed = r.clip->speed, action_.touch = 0;
    out.missing |= s_.animation.info.touches.of(motion_.clip).size() > 1;
    if (action_.kick.step == KickStep::broken_off) action_.parts = {};
    else switch_at_start(action_.parts, {.action = action_.kind, .type = action_.kick.type, .technique = ball_use(action_), .runs_up = action_.kick.step == KickStep::running_up,
                                    .has_ball = s_.match.ball_owner == s_.player});
  }
  if (r.way) motion_.way = *r.way;
  if (r.speed_class) action_.speed_class = *r.speed_class;
  leaves_for = r.leaves_for;
  r.feet.with_ball = !leaves_for;
  if (leaves_for) r.ends_action();
  move_body(body_, motion_, r, false, performer_);
  comes_ = r.meets;
  return out;
}

Kicker KickFrame::kicker() const {
  Kicker out{.action = action_.kind, .clip = static_cast<uint16_t>(motion_.clip)};
  kick_in_memory(out, action_.kick, motion_, view_, random_);
  if (action_.by_table) out.clip_request = static_cast<uint8_t>(action_.table.step);
  else if (action_.kind == 4) out.clip_request = static_cast<uint8_t>(action_.dribble.step);   // the original keeps the step of every action in one place
  out.with_left = motion_.mirrored;
  out.position = motion_.position, out.last_position = motion_.position_before;
  out.facing = motion_.facing;
  out.run_kmh = kmh_from(level(mean_step(body_, 1), {}), s_.match.rate);
  out.state = static_cast<uint8_t>(ball_use(action_));
  out.abilities = traits_.kicking;
  return out;
}

// How the part that plays the ball moved in the last frame. 0x1406E6D10
Vec3 KickFrame::limb() const { return limb_step(state_.limbs[static_cast<size_t>(s_.player)], limb_with_ball(s_.animation.info, motion_)); }

// From the spot of his foot that is led to the ball, or the clip's. 0x140724210, 0x1407246E0
bool KickFrame::reaches_ball() const {
  const KickMemory& k = action_.kick;
  Vec3 spot = body_.feet.at_ball.spot_on_foot().value_or(touch_spot(s_.animation.info, motion_.clip, action_.touch));
  if (one_of(kick_type(k.type).technique, {0, 1})) spot = (1.0f - kNearerWithHead / math::length(spot)) * spot;
  const auto there = touch_place(body_.shown, motion_, action_.touch, spot, performer_);
  if (!there || !there->on_joint) return false;
  const Vec3 ball = s_.ball.point(1).position;
  return level(there->at, ball) < (k.plan.second_touch ? kReachOfSecondTouch : kReach) && std::fabs(there->at.y - ball.y) < (k.plan.second_touch || k.type == 130 ? kReachOfSecondTouch : kReach);
}

bool KickFrame::meets_ball() {
  const BallTouch touch = ball_touch(state_, s_, performer_, comes_ && reaches_ball());
  if (touch != BallTouch::none) touch_ball(touch);
  return touch != BallTouch::none;
}

// 0x1408397A0. The original also asks for a flag of his that no recording has shown (bit 29 of the object's +9312).
std::optional<Stumble> KickFrame::stumble(Mishit mishit) const {
  constexpr int32_t kFalters = 2254, kFaltersMore = 2256;   // rows of the clip table, each with the next one for a faster player
  constexpr int32_t kNoStumble = 1807, kStaysOnFeet = 2537;   // clips
  const KickMemory& k = action_.kick;
  const int32_t group = kick_type(k.type).contact_group, clip = motion_.clip;
  const bool to_side = one_of(k.column, {0, 2, 15, 17});
  const MoveOpponent& near = s_.opponents.front();
  const bool jostled = on_pitch(near.player) && near.distance_squared < 1.0f && state_.actions[static_cast<size_t>(near.player)].kind == kDuel;
  const float turned = s_.animation.info.touches.at(clip).body_angle;
  if (!(one_of(k.type, {55, 63}) && jostled && setting_.builds[static_cast<size_t>(near.player)].physical > setting_.builds[static_cast<size_t>(s_.player)].physical)) {
    if (k.height > 4 || !may_stagger_in_kick(k, clip, action_.in_the_air != 0) || std::fabs(turned) <= 45.0f) return {};
    switch (mishit) {
      case Mishit::BallTooFast: if (group == 0 || group == 3 || !to_side) return {}; break;
      case Mishit::AcrossTheRun: if (!(group == 1 && to_side) && !(group == 2 && (to_side || one_of(k.column, {4, 13})))) return {}; break;
      case Mishit::BehindTheBody: if (group == 0 || group == 3) return {}; break;
      case Mishit::None: return {};
    }
  }
  const float kmh = kmh_from(level(motion_.position, motion_.position_before), s_.match.rate), body = traits_.size();
  const bool more = (kmh > 20.0f && ((k.type >= 10 && k.type <= 13) || (k.type >= 121 && k.type <= 134))) || (k.type == 55 && jostled);
  const int32_t row = (more ? kFaltersMore : kFalters) + (kmh >= 13.5f);
  const float way = math::direction_degrees(math::turned(whole_way(s_.animation, clip, false, body) - ball_from_start(s_.animation, clip, false, 0, body), -turned));
  const KickSituation nothing;
  const KickRules rules(nothing, motion_, view_, random_);
  const int32_t column = clip == 2358 ? 4 : closest_column(s_.animation.choices, row, way > 180.0f ? way - 360.0f : way);
  if (!rules.has_clip(row, column) || clip == kStaysOnFeet) return {};
  const int32_t next = rules.clip_of(row, column, motion_.mirrored);
  if (next == kNoStumble) return {};
  return Stumble{.clip = static_cast<uint16_t>(next), .clip_known = true, .clip_touches = static_cast<uint8_t>(s_.animation.info.touches.of(next).size()), .pace = kmh};
}

PlayedKick KickFrame::play_ball(const FromHands& hands, const Touch& touch) {
  const PitchMeasures& measures = s_.match.pitch;
  const Pitch pitch{measures.goal.line, measures.half_width, measures.penalty_area_x, measures.penalty_area_half_width, measures.goal_area_x, measures.goal_area_half_width};
  const KickMemory& k = action_.kick;
  const KickCommand& command = k.command;
  const Kicker now = kicker();
  const auto touches = static_cast<uint8_t>(s_.animation.info.touches.of(motion_.clip).size());
  const int32_t side = s_.attack_side > 0 ? 1 : -1;

  KickSpinSetting spin{.speed = {.path = s_.ball, .world = setting_.world, .aim = command.wish.note.aim, .power = command.power, .special_action = view_.now.special_action, .opponent_strength = view_.now.opponent_strength}, .pitch = pitch, .attacks = side, .goal_distance = view_.goal_distance,
                       .asked_bend = command.wish.asked_bend, .cross = k.aim_kind == kAimCross, .clip_touches = touches,
                       .bend = kick_bend(view_, motion_, {command.wish.note.aim, static_cast<KickWish>(now.clip_request), k.aim_kind == kAimCross, k.aim_kind == kAimCross && command.wish.low_cross, command.wish.receiver}),
                       .limb = limb_step_in_touch(state_, static_cast<size_t>(s_.player), performer_, limb_with_ball(s_.animation.info, motion_))};
  KickErrorSetting error{.kick = spin, .goal_half_width = measures.goal.half_width, .goal_height = measures.goal.height};
  for (size_t n = 0; n < error.opponents.size(); ++n) {
    const MoveOpponent& near = s_.opponents[n];
    if (!on_pitch(near.player)) continue;
    const size_t him = static_cast<size_t>(near.player);
    error.opponents[n] = {.distance_squared = near.distance_squared, .direction = near.way, .facing = state_.motion[him].facing, .doing = static_cast<uint8_t>(state_.actions[him].kind),
                          .state = static_cast<uint8_t>(ball_use(state_.actions[him])), .goalkeeper = near.player == view_.other_keeper};
  }
  if (const int32_t near = nearest_opponent(s_, motion_.facing, 0, 0, 360); on_pitch(near)) {
    const size_t him = static_cast<size_t>(near);
    error.challenger = {.strength = setting_.builds[him].physical, .jostles = state_.actions[him].kind == kDuel, .frames_since = static_cast<uint8_t>(state_.actions[him].since_duel),
                        .distance = level(motion_.position, state_.motion[him].position)};
  }
  if (const ContactMemory& met = state_.contacts[static_cast<size_t>(s_.player)]; on_pitch(met.other) && s_.match.frame - met.frame < s_.clip_frames && met.depth > 0.26f)
    error.duel_strength = setting_.builds[static_cast<size_t>(met.other)].physical;
  error.assisted = traits_.help.by_user && (action_.kind == kShot ? traits_.help.for_shots == PassHelp::kAssisted : traits_.help.level == kNoHelp);
  error.by_user = traits_.help.by_user, error.stick_direction = command.direction, error.pace = now.run_kmh;
  error.exact_direction = command.as_aimed, error.aimed_at_height = command.chip, error.to_goalkeeper = view_.to_keeper;

  std::array<int32_t, 11> by_goal{};   // the other team by their distance from their goal
  std::iota(by_goal.begin(), by_goal.end(), 11 * (1 - team_of(s_.player)));
  std::ranges::stable_sort(by_goal, {}, [&](int32_t q) { return s_.kept.goal_squared(q, s_.attack_side); });
  std::vector<ShotOpponent> others;
  for (const int32_t q : by_goal) {
    const PitchPlayer& him = pitch_.players[static_cast<size_t>(q)];
    if (him.takes_part)
      others.push_back({.position = him.position, .velocity = him.velocity, .distance_squared = level_squared(him.position, motion_.position), .goalkeeper = q == view_.other_keeper});
  }

  const KickAbilities& a = traits_.kicking;
  const SetPieceSetting set_piece{.path = s_.ball, .world = setting_.world, .pitch = pitch, .taker = {.kicking_power = a.kicking_power, .place_kicking = traits_.place_kicking, .curl = a.curl, .left_footed = a.left_footed,
                                  .outside_curler = a.has(Skill::OutsideCurler), .knuckle_shot = a.has(Skill::KnuckleShot), .dipping_shot = a.has(Skill::DippingShot),
                                  .free_kick_style = static_cast<uint8_t>(traits_.free_kick_style), .number_1624 = traits_.number == 1624},
                                  .spot = s_.ball.point(0).position, .attacks = side, .match_frame = static_cast<uint32_t>(s_.match.frame)};
  KickScene scene{.player = s_.player, .kicker = now, .aim_kind = k.aim_kind, .command = command, .error = error, .ball = setting_.ball, .goal = measures.goal, .pitch = pitch_, .set_piece = set_piece,
                  .tuning = setting_.kicking, .help_level = traits_.help.level, .least_power = k.most_power, .style = shot_style(k, action_.kind), .keeper_distance = view_.keeper_distance,
                  .distance_to_goal = std::sqrt(view_.goal_squared), .opponents = others, .from_hands = hands, .weak_foot_use = traits_.with_ball.weak_foot_use};
  if (const int32_t receiver = command.wish.receiver; on_pitch(receiver)) scene.receiver_distance_squared = s_.kept.squared[static_cast<size_t>(receiver)];

  const ChosenKick chosen = choose_kick(scene, random_);
  PlayedKick played = play_kick(scene, chosen.kick, touch, [this](Mishit mishit) { return kicks_in_play(action_.kind) ? stumble(mishit) : std::nullopt; }, random_);
  state_.kicks[static_cast<size_t>(s_.player)] = played.record;
  return played;
}

void KickFrame::plays_from_hands(const FromHands& hands, int32_t touch) { play_ball(hands, {.number = touch, .exempt = hands.to_foot.has_value()}); }

bool KickFrame::meets_penalty(bool comes) {
  const BallTouch touch = ball_touch(state_, s_, performer_, comes && brings_to_ball(body_.shown, motion_, action_.touch, 1.0f, s_.ball.point(1).position, kReachOfPenalty, performer_));
  if (touch == BallTouch::none) return false;
  const Kicker now = kicker();
  // shortcut: team_level counts only for free kicks, so it is not asked here; fill it in with the restarts (slice E).
  set_up_restart(action_.kick.command, {.kicker = now, .place_kicking = traits_.place_kicking, .ball = s_.ball.point(0).position, .goal = s_.match.pitch.goal}, random_);
  touch_ball(touch);
  return true;
}

void KickFrame::touch_ball(BallTouch touch) {
  const PlayedKick played = play_ball({}, {});
  state_.kicks[static_cast<size_t>(s_.player)].contested = touch == BallTouch::drawn;
  if (played.foot && played.foot->kick.stumble) {
    motion_.clip = played.foot->kick.stumble->clip, motion_.play_speed = 1.0f, action_.touch = 0;
    start_clip(body_, {.clip = motion_.clip, .mirrored = motion_.mirrored != 0, .fade = 0.4f}, motion_.memory.pace, performer_);
    action_.kick.step_before = action_.kick.step, action_.kick.step = KickStep::broken_off;
  }
  // The ball is nobody's until somebody takes it.
  const int32_t aim = action_.kick.aim_kind, of_pass = aim == kTaskThroughPass ? 2 : 1, through_air = aim == kTaskClearance ? 4 : 3;
  state_.control = {.touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = action_.kind == kShot || action_.kind == kPenalty ? 5 : action_.kind == kGroundPass ? of_pass : through_air,
                    .touch_restart = s_.match.phase == 3 && s_.player == s_.match.taker ? s_.match.restart : 0};
}

}  // namespace pes::match
