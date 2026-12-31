#include "match/ball_in_hands.h"
#include "match/player_frame_save.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "anim/animation_data.h"
#include "match/action_groups.h"
#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/ball_plans.h"
#include "match/player_contacts.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_stagger.h"
#include "match/player_frame_tackle.h"
#include "match/player_move_rules.h"
#include "match/save_judge.h"
#include "match/save_kick.h"
#include "match/save_trial.h"
#include "match/stagger_end.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::ramp_up;
using math::turned;
using math::wrapped_degrees;

constexpr int32_t kMoves = 2, kWatches = 3, kStaggers = 16;
constexpr int32_t kPlayedAsShot = 5, kDribbled = 6, kCaught = 8;   // MoveMatch::touch_kind
constexpr float kNobodyNear = 1e6f;                   // square metres
constexpr uint32_t kSpecialKeeper = 33185;            // the one player that the original treats apart
constexpr int32_t kOwnSaves = 8;                      // a kind of anim::PersonalTricks (name probable), asked for at 0x14074D000
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }

// Out of the save he is in. 0x140753AD0
bool save_lets_go(const MatchState& state, size_t me, SaveKind kind, const Performer& performer) {
  const PlayerMovement& motion = state.motion[me];
  const PlayerBody& body = state.bodies[me];
  const SaveKind present = static_cast<SaveKind>(state.actions[me].kind);
  const int32_t clip = motion.clip;
  const float seconds = seconds_played(body, clip, performer), belly = motion.position.y + body.stance.belly.y;
  const Vec3 head = motion.position + turned(body.stance.head, motion.facing);
  if (kind == SaveKind::snaps_under) return false;
  if ((is_down_clip(clip) || clip == 2013 || clip == 1738) && kind != SaveKind::punches) return math::length(head - state.ball.now.position) > 0.3f;
  switch (clip) {
    case 2021: return present != SaveKind::catches && seconds > 0.3f;
    case 2014: return seconds > 0.2f;
    case 2015: case 2018: case 2019: case 2022: case 2023: return seconds > 0.3f;
    case 1657: return seconds > 0.7f;
    default: break;
  }
  const auto cancels = performer.animation.info.cancels.of(clip);
  if (present == SaveKind::snaps_under || state.actions[me].save.step <= 1 || cancels.empty()) return false;
  const float low = performer.size * 0.5f;
  return frames_played(body, clip, performer) >= anim::match_frames(cancels.front().frame, 1.0f, performer.rate) && !(low > head.y) && !(low > belly);
}

}  // namespace

// 0x1407556C0
// shortcut: out of a trap, a kick, a dribble, a tackle or a duel of his own he does not begin one (their functions in the 14th place of an action's table); add it when a goalkeeper plays the ball with his feet (slice D).
bool may_begin_save(const MatchState& state, int32_t player, SaveKind kind, const Performer& performer) {
  const size_t me = static_cast<size_t>(player);
  const PlayerAction& action = state.actions[me];
  const anim::MotionInfo& info = performer.animation.info;
  const int32_t clip = state.motion[me].clip, now = frames_played(state.bodies[me], clip, performer);
  const float seconds = seconds_played(state.bodies[me], clip, performer);
  const auto cancels = info.cancels.of(clip);
  const auto frame_of = [&](int32_t of_30, float speed) { return anim::match_frames(of_30, speed, performer.rate); };
  if (action.kind == kMoves || action.kind == kWatches) return !state.control.held_by(player);
  if (saves(action.kind)) return save_lets_go(state, me, kind, performer);
  if (staggers_or_falls(action.kind)) {
    const bool falls = action.kind != kStaggers;
    if (falls && clip == 1705 && !cancels.empty() && seconds > static_cast<float>(cancels.front().frame) / 30.0f) return true;
    return gives_way_to({.falls = falls, .gets_up = action.stagger.step == 2, .clip = clip, .frame = now}, static_cast<int32_t>(kind), info, performer.rate);
  }
  if (slides(action.kind)) return now >= frame_of(cancels.empty() ? info.ends.at(clip).blend_out : action.slide.step == 4 ? cancels.front().frame : cancels.back().frame, 1.0f);   // 0x140787EC0
  if (action.kind == kPicksUp) return now >= (cancels.empty() ? 0 : frame_of(cancels.front().frame, kPickUpSpeed)) || now < frame_of(info.touches.at(clip).frame, kPickUpSpeed) / 2;   // 0x140744680
  if (action.kind != kGetsReady) return false;
  switch (clip) {
    case 1892: return seconds <= 0.1f || seconds >= static_cast<float>(info.ends.at(clip).blend_out) / 30.0f;
    case 2022: return seconds >= 0.6f;
    case 1642: case 2021: return false;
    default: return true;
  }
}

// shortcut: the state does not tell the score (he never plays for time; with the rules of the match, slice E), and the marks of a clip (that he is near the ground).
SaveSituation save_situation(const MatchState& state, const MoveSituation& around, const PlayerTraits& traits, const PlayerSetting& setting) {
  SaveSituation s{.animation = setting.animation, .ball = around.ball, .constants = setting.saving};
  const MoveMatch& match = around.match;
  const size_t me = static_cast<size_t>(around.player);
  const PlayerMovement& motion = state.motion[me];
  const PlayerBody& body = state.bodies[me];
  const KeptDistances& kept = around.kept;
  const Vec3 own_goal{-around.attack_side * match.pitch.goal.line, 0.0f, 0.0f};
  s.place = s.begins = motion.position, s.step = motion.position - motion.position_before, s.facing = s.begins_facing = motion.facing, s.body_facing = motion.body_facing, s.body = traits.size();
  s.clip = motion.clip, s.frame = around.clip_frames, s.mirrored = motion.mirrored, s.clip_seconds = seconds_played(body, motion.clip, traits.performer(setting.animation, match.rate)), s.recent_step = mean_step(body, 10);
  s.near_ground = near_ground(motion, body, traits.size());
  if (saves_or_picks_up(state.actions[me].kind)) s.meets_now = could_go_elsewhere(state.actions[me].save, s.frame, match.rate);
  s.no_steps = match.staged || (match.phase != 1 && match.restart == kPenaltyRestart), s.restart = match.touch_restart, s.saving = saves_or_picks_up(state.actions[me].before);
  const KeeperAbilities& able = traits.keeping;
  s.reflexes = able.reflexes, s.reach = able.reach, s.gk_awareness = able.awareness, s.catching = able.catching, s.clearing = able.clearing, s.jump = traits.jump, s.stops_penalties = able.stops_penalties;
  s.special = traits.number == kSpecialKeeper, s.on_list = setting.animation.personal_tricks.has(traits.number, kOwnSaves);
  s.from_ball = kept.from_ball[me], s.from_own_goal = kept.from_goal(around.player, -around.attack_side), s.from_other_goal = kept.from_goal(around.player, around.attack_side);
  s.ball_to_goal = kept.goal(-around.attack_side).ball_way, s.own_goal = own_goal.x, s.head_at = around.head, s.head_before = around.head_before;
  s.half_length = match.pitch.goal.line, s.goal_half = match.pitch.goal.half_width, s.post = match.pitch.goal.post_thickness;
  s.far_from_ball = kept.metres(around.player), s.opponent_time = first_at_ball(state, 1 - team_of(around.player)), s.own_time = first_at_ball(state, team_of(around.player));
  s.match_frames = match.frame, s.since_touch = match.frame - match.touch_frame, s.touch_kind = match.touch_kind, s.own_touch = match.touch_player == around.player, s.rate = match.rate;
  s.touch_place = state.history.touches[0].place, s.touch_before = state.history.touches[1].place;
  if (on_pitch(match.ball_owner)) {
    const MoveNeighbour& owner = around.players[static_cast<size_t>(match.ball_owner)];
    s.owner = SeenOwner{level(owner.position, motion.position), owner.facing}, s.attacker = owner.position;
  }
  for (const MoveOpponent& o : around.opponents) {
    if (!on_pitch(o.player)) break;
    const MoveNeighbour& him = around.players[static_cast<size_t>(o.player)];
    if (!s.nearest_opponent) s.nearest_opponent = std::sqrt(o.distance_squared);
    if (!s.rival && !o.down && angle(motion.facing, o.way) < setting.saving.near_angle) s.rival = Rival{him.position, him.step};
    if (!s.attacker && within(him.action, 8, 10)) s.attacker = him.position;
  }
  if (const int32_t first = first_in_line(state, 1 - team_of(around.player)); on_pitch(first)) s.opponent_from_ball = kept.metres(first);
  // 0x1406F9350
  const Vec3 flies = around.ball.step(1, match.rate);
  s.ball_flight = level({}, flies) * match.rate < 0.69444442f ? s.from_ball : math::direction_degrees(flies);
  return s;
}

SaveFrame::SaveFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), order_(order), traits_(traits), s_(around), setting_(setting), info_(setting.animation.info), performer_(traits.performer(setting.animation, around.match.rate)),
      rate_(around.match.rate), size_(traits.size()), motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]),
      action_(state.actions[static_cast<size_t>(around.player)]), save_(action_.save) {}

bool SaveFrame::holds_ball() const { return s_.match.ball_owner == s_.player && s_.match.touch_kind == kCaught; }

bool SaveFrame::begins() const { return may_begin_save(state_, s_.player, order_.save->kind, performer_); }
int32_t SaveFrame::opponent_time() const { return first_at_ball(state_, 1 - team_of(s_.player)); }

// 0x14075C7C0: what of the movement's beginning is left out because there is no time for it, seconds; and how fast it shows.
float SaveFrame::cut(const SaveChoice& c, bool quick_start) const {
  const FirstStep& step = save_.before;
  const int32_t touch = save_.start.touch, over = std::max(0, touch + step.frames - c.until);
  const float late = static_cast<float>(over) / rate_, until = static_cast<float>(touch) / rate_;
  const auto whole_frames = [&](float seconds) { return static_cast<float>(static_cast<int32_t>(rate_ * (1.0f / rate_ * 0.3f + seconds))) / rate_; };
  if (over == 0 || step.clip == 1933) return 0.0f;
  const bool late_block = save_.late_block != 0;
  if (step.frames > 0) {
    float left_out = late;
    if (late_block) {
      if ((c.wanted.height >= 6 || c.wanted.reach > 3) && (c.wanted.height >= 8 || c.wanted.reach > 1)) left_out = step.clip == 1932 && over > part_of_second(10) ? late * 0.4f : 0.0f;
      else if (c.wanted.height >= 4) left_out *= 0.5f;
      if (step.clip == 1923) left_out = 0.0f;
    }
    float most = until * (quick_start ? 0.25f : 0.1f);
    if (c.manner == 5 && step.clip == 1932 && c.wanted.reach == 4 && c.wanted.height >= 4) most = until * 0.3f;
    most = std::min(most, 0.1f);
    return whole_frames(left_out <= most ? std::max(0.0f, left_out) : most);
  }
  if (c.manner != 6 && save_.at_feet == 0) return 0.0f;
  return whole_frames(late_block ? std::min(late, std::min(until / 5.0f, 0.1f)) : 0.0f);
}

void SaveFrame::start_movement(float speed) {
  asked_.clip = ClipStart{.clip = save_.start.clip, .mirrored = save_.start.mirrored != 0, .fade = save_.fade, .speed = speed, .from = save_.cut};
  action_.caught.mirrored = save_.start.mirrored;
}

void SaveFrame::lift_hands() { asked_.lift = lift_in_save(static_cast<SaveKind>(action_.kind), save_.wanted, save_.start, info_, size_, rate_); }

// 0x140747210
void SaveFrame::start_step(int32_t other, float speed, float from) {
  const FirstStep& step = save_.before;
  if (step.clip == motion_.clip) return;
  const float by = math::turn(motion_.facing, motion_.way), far = std::fabs(by), own = clip_turn(step.clip, step.mirrored != 0);
  float fade = one_of(step.clip, {1907}) ? 0.25f : one_of(step.clip, {1913, 1918, 1926}) ? 0.2f : 0.15f;
  if (save_.wanted.reach >= 5 || other == 1845 || far > 20.0f) fade = std::max(0.2f, fade);
  if (far > 40.0f && !same_side(by, own) && std::fabs(own) > 45.0f) fade = std::max(0.3f, fade);
  if (step.clip == 1925) fade = std::max(same_side(by, own) ? 0.2f : 0.3f, fade);
  if (std::fabs(body_.stance.left_foot.z - body_.stance.right_foot.z) > 0.6f) fade *= 0.8f;
  asked_.clip = ClipStart{.clip = step.clip, .mirrored = step.mirrored != 0, .fade = fade, .speed = speed, .from = one_of(step.clip, {1885, 1889}) ? from : 0.0f};
}

void SaveFrame::turn_with_step(const SaveChoice& c) {
  const FirstStep& step = save_.before;
  if (!has(c.flags, SaveFlag::turns_first)) {
    asked_.spin = {.to = step.facing, .frames = 2 * step.frames / 3 + 1};
    return;
  }
  const float to_way = math::turn(motion_.facing, motion_.way), by = math::turn(motion_.facing, step.facing), far = std::fabs(by), own = clip_turn(step.clip, step.mirrored != 0);
  int32_t frames = step.frames;
  bool long_way = false;
  if (same_side(to_way, by) && far > std::fabs(to_way) && one_of(step.clip, {1914, 1922})) frames = 2 * step.frames / 3;
  if (one_of(step.clip, {1905, 1919, 1924})) {
    if (far > 60.0f) frames = static_cast<int32_t>(static_cast<float>(step.frames) * 1.5f);
  } else if (one_of(step.clip, {1906, 1911, 1925})) {
    if (far > 80.0f) frames = static_cast<int32_t>(static_cast<float>(step.frames) * 1.9f);
  } else if (one_of(step.clip, {1913, 1927})) {
    long_way = !same_side(by, own);
  }
  if (far > 135.0f && !same_side(by, own)) long_way = true;
  asked_.spin = {.to = step.facing, .frames = frames + 1, .long_way = long_way};
}

void SaveFrame::turn_without_step() {
  const SaveStart& start = save_.start;
  int32_t frames = start.whole + 1;
  const int32_t turns_from = frame_of(info_.turns.at(start.clip).from);
  if (action_.kind == static_cast<int32_t>(SaveKind::blocks) && std::fabs(clip_turn(start.clip, start.mirrored != 0)) > 20.0f && turns_from - 1 <= frames)
    frames = std::max(turns_from - 1, 2 * start.whole / 3);
  asked_.spin = {.to = wrapped_sum(save_.late_block ? motion_.way : motion_.facing, start.turn), .frames = frames};
}

void SaveFrame::begin(std::optional<int32_t>& next) {
  const SaveOrder& wanted = *order_.save;
  save_ = {.began = s_.match.frame, .touched = s_.match.touch_frame, .meets = wanted.meets, .late_block = wanted.late_block};
  const KeeperSight sight{.place = motion_.position, .facing = motion_.facing, .body = size_, .pitch = s_.match.pitch, .attack_side = s_.attack_side};
  SaveSituation s = save_situation(state_, s_, traits_, setting_);
  static_cast<SaveOrder&>(s) = wanted;
  s.seen = seen_ball(sight, s_.ball.point(wanted.until + 1 < BallPath::kPoints ? wanted.until + 1 : 0).position);
  const SaveChoice c = find_save(s, breaks_off_run(s), true);
  if (c.manner == 8) save_.meets = c.target;
  if (c.clip == anim::kNoClip) {
    asked_.ends_lift = true;
    stops(next);
    return finish(next);
  }
  save_.wanted = c.wanted, save_.before = c.step, save_.start = start_save(s, c), save_.skill = save_skill(s, 0), save_.manner = c.manner, save_.until = wanted.until;
  save_.found = has(c.flags, SaveFlag::found), save_.at_feet = has(c.flags, SaveFlag::at_feet), save_.out_of_run = has(c.flags, SaveFlag::out_of_run);
  save_.from_ground = has(c.flags, SaveFlag::from_ground), save_.close = has(c.flags, SaveFlag::close), save_.no_time = has(c.flags, SaveFlag::no_time), save_.opponent_near = has(c.flags, SaveFlag::opponent_near);
  save_.may_give_up = ((wanted.kind == SaveKind::punches || c.wanted.reach != 0 || c.wanted.depth <= 1) && !has(c.flags, SaveFlag::close) && !save_.out_of_run && !save_.at_feet &&
                       !has(c.flags, SaveFlag::from_ground)) ||
                      (wanted.kind == SaveKind::catches && c.wanted.reach == 0 && c.wanted.depth > 1 && wanted.other_close) || c.clip == 1325;
  const int32_t steps = save_.before.frames = std::max(0, save_.before.frames);
  save_.cut = cut(c, motion_.clip == 1886 || motion_.clip == 1893);
  if (steps > 0) save_.fade = std::max(0.2f, static_cast<float>(blend_out(c.step.clip)) / rate_);
  save_.fade = std::min(motion_.clip == 3896 ? 0.3f : std::min(save_.fade, 0.3f), c.wanted.reach == 5 && wanted.kind != SaveKind::scoops_out ? 0.1f : 0.2f);
  save_.left = static_cast<int32_t>(static_cast<float>(save_.start.touch) - (rate_ * save_.cut - 0.00001f));
  save_.hands.misjudged = misjudged_height(wanted.kind, wanted.late_block, state_.ball_report.published.kick.no_spin_kind, c.wanted.reach, save_.start.touch + steps - c.until, save_.found != 0, rate_,
                                           state_.random[static_cast<size_t>(s_.player)]);

  save_.may_hold = parts_as_save_begins({.kind = wanted.kind, .clip = save_.start.clip, .mirrored = save_.start.mirrored != 0, .wanted = c.wanted, .first_step = steps > 0 ? c.step.clip : anim::kNoClip,
                                         .may_hold = wanted.may_hold, .late_block = wanted.late_block,
                                         .penalty_shot = s.restart == kPenaltyRestart && s.touch_kind == kPlayedAsShot, .ball_metres = s.far_from_ball, .ball_kmh = kmh_from(math::length(s_.ball.step(0, rate_)), rate_)},
                                        action_.parts);

  if ((save_.out_of_run || save_.at_feet) && !has(c.flags, SaveFlag::runs_across)) {
    save_.step = 2;
    start_movement(save_.start.play_speed);
    if (wanted.kind == SaveKind::deflects) asked_.spin = {.to = wrapped_sum(motion_.facing, save_.start.turn), .frames = save_.start.whole};
    asked_.ends_lift = true;
    if (steps == 0 && save_.at_feet) lift_hands();
  } else if (steps > 0) {
    save_.step = 1;
    start_step(save_.start.clip);
    // The original means the half for a reach below 3 only, but looks at the state of the save before this one, which is empty.
    asked_.glide = BodyOrder::Glide{.to = motion_.position + c.step.way, .frames = steps > 1 ? steps : steps + 1, .first = mean_step(body_, 1),
                                    .last = scaled(c.step.way, (steps > 1 ? 0.5f : 1.0f) / static_cast<float>(steps))};
    turn_with_step(c);
  } else {
    save_.step = 2;
    start_movement(save_.start.play_speed);
    lift_hands();
    turn_without_step();
  }
  if (steps == 0) crouches();
  finish(next);
}

void SaveFrame::crouches() {
  const SaveStart& start = save_.start;
  begin_crouch(save_.crouch, save_.wanted, asked_.clip ? asked_.clip->clip : motion_.clip, start.whole - start.touch + start.whole / 6 - (s_.match.frame - save_.began));
}

// The ball leaves the pitch by itself within three seconds, no further than 1 m beside the goal, and no opponent gets there within one. Part of 0x140754C20
bool SaveFrame::ball_runs_past_all() const {
  const GoalFrame& goal = s_.match.pitch.goal;
  const auto out = [&](int32_t n) { const Vec3& ball = s_.ball.point(n).position; return std::fabs(ball.x) - goal.line > kBallRadius || std::fabs(ball.z) - s_.match.pitch.half_width > kBallRadius; };
  int32_t n = 0;
  while (!s_.match.ball_dead && n < BallPath::kPoints - 1 && !out(n)) ++n;
  const auto second = static_cast<int32_t>(rate_);
  return goal.half_width + 1.0f > std::fabs(s_.ball.point(n).position.z) && opponent_time() >= second && n < 3 * second;
}

// 0x140754C20
bool SaveFrame::gives_up(bool only_away) const {
  if (action_.kind == static_cast<int32_t>(SaveKind::blocks) && save_.wanted.depth >= 2 && ball_runs_past_all()) return true;
  if (!save_.may_give_up) return false;
  if (order_.leaves_save) return true;
  const int32_t last = s_.match.touch_frame;
  if (s_.match.touch_player == s_.player) return false;
  if (last < save_.touched || last + (last == save_.touched ? 1 : 0) < save_.began) return false;
  const Vec3 beside{motion_.position.x, 0.0f, 0.0f};   // on the line from goal to goal: away from his own one
  if (!only_away || angle(direction(beside, {}), math::direction_degrees(s_.ball.step(1, rate_))) < 60.0f) return true;
  return save_.late_block && s_.match.touch_kind == kDribbled && is_player(s_.match.touch_player) && side_of(s_.match.touch_player) == side_of(s_.player);
}

void SaveFrame::stops(std::optional<int32_t>& next) {
  const bool runs = within(motion_.clip, 1973, 1975) || within(motion_.clip, 2008, 2010);
  next = runs ? kMoves : kWatches, action_.speed_class = runs ? 3 : 0, save_.ended = s_.match.frame;
}

// 0x14074AD00: the step before the movement.
void SaveFrame::first_step(std::optional<int32_t>& next) {
  const SaveStart& start = save_.start;
  const int32_t steps = save_.before.frames, since = s_.match.frame - save_.began, over = blend_out(motion_.clip);
  int32_t lead = std::max(0, std::min(over / 2 + 1, part_of_second(6)));
  if (start.clip == 1645 || save_.wanted.reach == 5 || one_of(motion_.clip, {1890, 1911, 1913, 1926, 1928, 1929, 1932, 1933})) {
    lead /= 2;
  } else if (motion_.clip == 1916 && save_.wanted.reach == 0) {
    lead /= 2;
    if (lead <= steps) lead = steps - 1;
  }
  if (gives_up(action_.kind == static_cast<int32_t>(SaveKind::blocks)) && ((s_.clip_frames <= frames(10.0f) && motion_.play_speed > 0.2f) || s_.clip_frames >= over - 1)) return asked_.ends_lift = true, stops(next);
  const int32_t code = save_.before.code;
  if (since >= steps) {
    if (new_touch() && s_.match.touch_frame >= save_.began && within(code, 44, 47)) return asked_.ends_lift = true, stops(next);
    save_.step = 2;
    start_movement(start.play_speed);
    lift_hands();
    asked_.clip_speed = 0.5f;
    int32_t turning = save_.left + 1;
    const int32_t turns_from = frame_of(info_.turns.at(start.clip).from);
    if (std::fabs(clip_turn(start.clip, start.mirrored != 0)) > 20.0f && turning >= turns_from) turning = std::max(turns_from - 1, 8 * turning / 10);
    asked_.spin = {.to = wrapped_sum(start.facing_before, start.turn), .frames = turning};
  } else if (s_.clip_frames >= steps - lead && motion_.clip != start.clip && !save_.shows) {
    // The movement shows already, nearly still.
    const Stance& stance = body_.stance;
    float fade = std::max(static_cast<float>(steps - s_.clip_frames) / rate_ * 1.5f, within(code, 10, 11) ? 0.3f : 0.12f);
    if (one_of(start.clip, {1596, 1380, 1514, 1604, 1605, 1606, 1682}) || save_.wanted.depth >= 2 || std::fabs(stance.left_foot.z - stance.right_foot.z) > 0.3f || steps <= 2) fade = std::max(fade, 0.2f);
    if (level(stance.head, stance.pelvis) > 0.4f) fade = std::max(fade, 0.25f);
    asked_.clip = ClipStart{.clip = start.clip, .mirrored = start.mirrored != 0, .fade = fade, .speed = 0.1f};
    save_.shows = true;
  }
  if (since >= steps - part_of_second(10)) crouches();
}

// 0x140755C50, first half: he is brought to where his hands meet the ball, a little in every step while a foot stands, or in one glide.
void SaveFrame::steer() {
  SaveStart& start = save_.start;
  const auto equal = [](const Vec3& a, const Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
  if (body_.glide.frame < body_.glide.frames || (equal(start.own_place, start.place) && equal(start.hands, save_.meets))) return;
  const int32_t left = save_.began + start.touch + save_.before.frames - s_.match.frame;
  if (left <= 0) return;
  const int32_t cut_frames = static_cast<int32_t>(rate_ * save_.cut), over_in = left - (left > cut_frames ? cut_frames : left - 1), now = s_.clip_frames;
  const float n = static_cast<float>(left), share = ramp_up(static_cast<float>(start.whole - start.touch), 1.0f, rate_ * 4.0f / 54.0f) * 0.1f;
  const bool reacts = action_.kind == static_cast<int32_t>(SaveKind::blocks), late_block = save_.late_block != 0;
  const int32_t reach = save_.wanted.reach;
  const auto to_ball = [&](float by) {
    const Vec3 far = save_.meets - motion_.position;
    return scaled(math::unit(far), by);
  };
  const auto kmh = [&](const Vec3& step) { return kmh_from(level({}, step), rate_); };

  bool forced = reacts;
  Vec3 change = scaled(save_.meets - start.hands, 1.0f / n), extra;
  if (reacts) {
    if (level(save_.meets, motion_.position) > level(start.hands, motion_.position)) change = change + to_ball(share + 0.1f);
  } else {
    if (late_block) {
      const float speed = kmh(change);
      if ((speed >= 2.0f || left < part_of_second(10) || on_pitch_at(body_.stance.belly).y <= size_ * 0.4f) && (!save_.found || speed >= 15.0f)) forced = true;
      if (reach > 1 && s_.match.pitch.goal.half_width > std::fabs(start.hands.z)) extra = to_ball(share);
    }
    change = scaled(extra + start.place - start.own_place, 1.0f / n);
  }
  if (late_block) change = scaled(change, 2.0f);
  const float speed = kmh(change);
  if (speed > 10.0f) change = scaled(change, 10.0f / speed);

  const float left_foot = on_pitch_at(body_.stance.left_foot).y, right_foot = on_pitch_at(body_.stance.right_foot).y;
  const auto& planted = body_.feet.planting.feet;
  const bool stands = planted[0].share > 0.5f || planted[1].share > 0.5f;
  const bool on_feet = stands || (!(start.jumps_from != 0 && now > start.jumps_from) && left_foot < 0.2f && right_foot < 0.2f);
  if (stands && speed < 18.0f && left > part_of_second(5)) forced = true;
  if (on_feet && (reacts || late_block)) {   // how much of it, by how good he is; all of what brings him back
    const float way = math::direction_degrees(mean_step(body_, 1));
    Vec3 along = turned(change, -way);
    const float back = along.z, skill = ramp_up(static_cast<float>(save_.skill), 40.0f, 100.0f) * 0.2f;
    const float base = reach == 1 ? 0.9f : speed >= 5.0f ? 0.6f : (speed <= 2.5f ? 1.0f : (speed - 10.0f) / -7.5f) * 0.9f;
    along = scaled(along, limited(base + skill, 0.4f, 1.0f));
    if (back < 0.0f) along.z = back;
    change = turned(along, way);
  }

  bool in_air = false;
  if (start.jumps_from != 0) {
    in_air = (start.jumps_from <= now && now < start.lands) || start.clip == 1375;
    if (start.clip == 1375 || (start.clip == 1635 && !in_air && (now < part_of_second(10) || start.jumps_from <= now - part_of_second(10)))) forced = false;
  } else {
    in_air = true;
  }
  if (!on_feet && save_.at_feet && left_foot > 0.2f && right_foot > 0.2f) in_air = true;
  const Vec3 rest = start.place - motion_.position;
  const float needs = kmh(scaled(rest, 1.0f / static_cast<float>(over_in))), goes = level({}, scaled(mean_step(body_, 1), n));
  if (late_block && reach >= 1 && kmh_from(turned(rest, -wrapped_sum(start.facing_before, start.turn)).z, rate_) > (reach == 1 ? 10.0f : reach == 2 ? 5.0f : 2.0f)) forced = true;
  if (forced || (left > part_of_second(10) && !in_air && (left > part_of_second(4) || (needs >= 6.0f && needs <= 25.0f && needs - speed <= 15.0f && goes <= 0.4f)))) {
    change.y = 0.0f;
    start.own_place = start.own_place + change, start.hands = start.hands + change, body_.set_back = body_.set_back + change;
    return;
  }
  const Vec3 goal = late_block && needs > 26.0f ? motion_.position + scaled(rest, 26.0f / needs) : start.place;
  asked_.glide = BodyOrder::Glide{.to = {goal.x, 0.0f, goal.z}, .frames = over_in, .first = mean_step(body_, 10), .last = turned(start.last_step, wrapped_sum(start.facing_before, start.turn))};
  start.own_place = start.place, start.hands = save_.meets;
}

// The second half: the ball has come.
void SaveFrame::follow_through(float now) {
  const int32_t clip = motion_.clip, reach = save_.wanted.reach;
  const auto kind = static_cast<SaveKind>(action_.kind);
  const float half_line = s_.match.pitch.goal.line, posts = s_.match.pitch.goal.half_width;
  const SaveClip* const row = save_clip(clip);
  const auto first_exit = [&] {
    const int32_t cancel = info_.cancels.of(clip).empty() ? 0 : frame_of(info_.cancels.at(clip).frame);
    return cancel != 0 ? cancel : blend_out(clip);
  };
  const bool stays = one_of(clip, {1350, 1823}) || (row != nullptr && one_of(row->group, {14, 18})), faster_than_ball = s_.kmh * 1.2f > kmh_from(level({}, s_.ball.step(1, rate_)), rate_);
  const int32_t rest = first_exit() - played();
  if (!stays && !(kind == SaveKind::snaps_under && faster_than_ball) && rest > 0) {
    const Vec3 step = mean_step(body_, 10);
    float frames = static_cast<float>(rest), slows = 0.6f, less = 1.0f;
    if (kind == SaveKind::snaps_under) frames = rate_ * 0.4f, slows = 0.2f;
    else if (frames > rate_ * 0.6f) frames = rate_ * 0.6f, slows = 0.2f, less = 0.8f;
    else if (frames > rate_ * 0.3f) frames = rate_ * 0.3f, slows = 0.4f;
    if (save_.hurries) frames *= 0.5f, slows = 0.3f;
    const float length = level({}, step), speed = std::min(kmh_from(length, rate_), reach == 0 ? 8.0f : 16.0f);
    const Vec3 along = length != 0.0f ? scaled(scaled(step, less), 1.0f / length) : scaled(step, less);
    Vec3 way = scaled(scaled(along, frames * per_frame(speed, rate_)), 0.8f);
    const float ahead = within(clip, 1596, 1601) ? motion_.body_facing : motion_.facing;
    Vec3 own = turned(way, -ahead);
    own.z = limited(own.z, -1.0f, 0.3f);
    way = turned(own, ahead);
    const anim::Jump jump = info_.jumps.at(clip);
    const bool flies = (now > static_cast<float>(jump.from) / 30.0f && static_cast<float>(jump.to) / 30.0f > now) || kind == SaveKind::blocks;
    way = scaled(way, clip == 1524 ? 0.6f : flies ? 1.0f : reach < 3 || save_.wanted.height > 6 ? 0.6f : reach > 3 ? 0.9f : 0.8f);
    Vec3 goal = motion_.position + way;
    if (kind == SaveKind::catches) {
      if (std::fabs(goal.x) + 0.4f > half_line) goal.x = way.x * 0.5f + motion_.position.x;
    } else if (kind == SaveKind::deflects && reach >= 4 && std::fabs(goal.x) > half_line - 0.3f && std::fabs(goal.z) > posts - 0.2f) {
      goal.x = way.x * 0.5f - sign(motion_.position.x) * 0.15f + motion_.position.x;
    }
    // Around the post, where another movement of his ends.
    const Vec3 post{sign(motion_.position.x) * half_line, 0.0f, sign(motion_.position.z) * posts};
    const Vec3 beside = post - turned(ball_from_start(setting_.animation, 390, motion_.mirrored, 0, size_), wrapped_sum(motion_.facing, clip_turn(clip, motion_.mirrored)));
    if (level(beside, goal) < 0.5f) goal = beside, frames = static_cast<float>(rest);
    if (reach != 0) asked_.glide = BodyOrder::Glide{.to = {goal.x, 0.0f, goal.z}, .frames = static_cast<int32_t>(frames), .first = step, .last = scaled(step, slows)};
  }
  if (kind != SaveKind::snaps_under) return;
  int32_t turning = (info_.cancels.of(clip).empty() ? 0 : frame_of(info_.cancels.at(clip).frame)) - played();
  const Vec3 there = motion_.position + scaled(mean_step(body_, 1), static_cast<float>(turning) * 0.5f);
  if (turning < 0 || turning >= BallPath::kPoints) turning = 0;
  const float to_ball = direction(there, s_.ball.point(turning).position);
  if (reach <= 1) turning = 2 * turning / 3;
  if (turning > static_cast<int32_t>(rate_ * 0.1f + 0.5f)) asked_.spin = {.to = turned_towards(motion_.facing, to_ball, 45.0f), .frames = turning};
  action_.parts.let_through(BallParts::kLegs);
}

// He has thrown himself at a ball that somebody else has played since.
bool SaveFrame::leaves_ball() const {
  static constexpr std::array<int16_t, 23> kOnTheGround{1354, 1355, 1357, 1359, 1361, 1362, 1363, 1364, 1365, 1370, 1371, 1372, 1373, 1374, 1375, 1405, 1407, 1351, 1352, 1353, 1366, 1367, 1368};
  const MoveMatch& match = s_.match;
  return !holds_ball() && new_touch() && match.touch_frame > save_.began && match.touch_player != s_.player && std::ranges::find(kOnTheGround, motion_.clip) != kOnTheGround.end();
}

// A shot of the others, from nearer than 12 m, that he came too late for: around the frame of his touch it is behind him, away from where he meant to have it.
// Part of 0x1407606F0. The original keeps the last shot by itself (0x1404B1010); here it has to be among the last eight touches.
bool SaveFrame::shot_passes() const {
  if (static_cast<SaveKind>(action_.kind) != SaveKind::deflects || !save_.late_block || motion_.clip == 1350 || s_.kept.metres(s_.player) >= 2.5f) return false;
  const auto& touches = state_.history.touches;
  const auto shot = std::ranges::find(touches, kPlayedAsShot, &BallHistory::Touch::kind);
  if (shot == touches.end() || !is_player(shot->player) || side_of(shot->player) == side_of(s_.player) || level(motion_.position, shot->place) >= 12.0f) return false;
  const int32_t touch = shown_touch_frame(state_, static_cast<size_t>(s_.player), setting_.animation, rate_), now = frames_played(body_, motion_.clip, performer_), early = static_cast<int32_t>(rate_ * 0.2f + 0.5f);
  if (touch == 0 || touch < early || touch - early >= now || now >= touch + static_cast<int32_t>(rate_ * 0.1f + 0.5f)) return false;
  const float there = to(s_.ball.point(std::max(1, touch - now)).position);
  return angle(motion_.facing, there) > 90.0f && angle(to(save_.meets), there) > 30.0f && angle(motion_.facing, to(s_.ball.point(0).position)) > 60.0f;
}

RecoilSituation SaveFrame::recoil() const {
  const MoveMatch& match = s_.match;
  const anim::Touch touch = info_.touches.at(motion_.clip);
  const int32_t steps = save_.late_block ? 0 : save_.before.frames;
  const PitchMeasures& pitch = match.pitch;
  const Vec3 post{sign(motion_.position.x) * pitch.goal.line, 0.0f, sign(motion_.position.z) * pitch.goal.half_width}, step = mean_step(body_, 1);
  RecoilSituation r{.kind = static_cast<SaveKind>(action_.kind), .wanted = save_.wanted, .clip = motion_.clip, .part = motion_.mirrored ? anim::mirrored_part(touch.part) : touch.part,
                    .manner = save_.manner, .late_block = save_.late_block != 0, .to_touch = static_cast<float>(touch.frame) / 30.0f - seconds(),
                    .planned = static_cast<float>(steps + save_.start.touch - (match.frame - save_.began - 2)) / rate_ / motion_.play_speed, .higher = save_.start.place.y, .head = s_.head,
                    .belly = on_pitch_at(body_.stance.belly), .to_post = level(s_.head, post), .behind_line = std::fabs(s_.head.x) > pitch.goal.line,
                    .meets = turned(save_.meets - motion_.position, against(motion_.facing)), .ball_height = s_.ball.point(0).position.y,
                    .ball_kmh = kmh_from(math::length(s_.ball.step(0, rate_)), rate_),
                    .ball_goes_along = angle(math::direction_degrees(step), math::direction_degrees(s_.ball.step(0, rate_))) < 45.0f, .size = size_, .rate = rate_};
  if (match.touch_player == s_.player) r.since_touch = match.frame - match.touch_frame, r.touched = state_.control.touch_part;
  r.passes_him = shot_passes();
  r.off_palm = turned(s_.ball.point(1).position - palm_of(body_.shown, r.part == 14, performer_), -motion_.facing);
  return r;
}

HandsSituation SaveFrame::hands(const RecoilSituation& save) const {
  const MoveMatch& match = s_.match;
  const PlayerBody::Shown& shown = body_.shown;
  const auto on_pitch = [&](const Vec3& of_body) { return shown.at + turned(of_body, shown.facing); };
  HandsSituation h{.save = save, .ball = s_.ball, .step = save_.step, .since = match.frame - save_.began, .until = save_.until, .planned = save_.before.frames + save_.start.touch,
                   .touched = match.touch_player == s_.player && match.touch_frame == match.frame, .aimed_anew = save_.aimed_anew != 0, .mirrored = motion_.mirrored != 0,
                   .touch = static_cast<float>(info_.touches.at(motion_.clip).frame) / 30.0f, .arms_way = save_.recoil.arms_way, .place = motion_.position, .facing = motion_.facing, .meets = save_.meets,
                   .hands_then = save_.start.hands, .hands = {on_pitch(body_.stance.left_hand), on_pitch(body_.stance.right_hand)}, .chest = on_pitch(body_.stance.chest)};
  const bool left = within(save.part, 12, 14);
  if (!left && !within(save.part, 16, 18)) return h;
  const anim::Rotation wrist = anim::joints_of(shown.pose, performer_.skeleton())[left ? anim::kLeftHand : anim::kRightHand].turned;
  // The original's axes of a hand: x to the fingers, z out of its back, for the left one into the palm.
  const auto of_hand = [&](const Vec3& v) {
    const anim::Point p = anim::turned(wrist, left ? anim::Point{v.x, -v.z, v.y} : anim::Point{-v.x, v.z, v.y});
    return turned({p.x, p.y, p.z}, shown.facing);
  };
  const anim::Point offset = info_.holds.at(motion_.clip).offset;   // centimetres
  h.holds = of_hand(0.01f * size_ * Vec3{offset.x, offset.y, motion_.mirrored ? -offset.z : offset.z});
  h.palm_above = of_hand({0.2f, 0.0f, left ? 0.05f : -0.05f}).y;
  return h;
}

void SaveFrame::movement(std::optional<int32_t>& next) {
  const Stance& stance = body_.stance;
  const int32_t steps = save_.before.frames, reach = save_.wanted.reach;
  if (gives_up(true) && steps < part_of_second(3) && s_.clip_frames <= frames(10.0f) && (reach < 4 || steps < part_of_second(4)) && level(stance.head, stance.left_foot) <= size_ * 0.8f &&
      level(stance.head, stance.right_foot) <= size_ * 0.8f)
    return asked_.ends_lift = true, stops(next);
  steer();
  MatchRandom& random = state_.random[static_cast<size_t>(s_.player)];
  const float now = seconds();   // also of a movement that another one replaces in this frame
  move_trunk(save_.recoil, recoil(), random);
  takes(aims_anew(changing(now)));
  if (const ChangeSituation here = changing(now); pulls_out(here)) {
    takes(pulled_out(here, random));
    save_.step = 5, action_.parts = {};
    return;
  }
  const RecoilSituation gives = recoil();
  begin_hands(save_.hands, hands(gives)), move_arms(save_.recoil, gives, random);
  const float touch = static_cast<float>(info_.touches.at(motion_.clip).frame) / 30.0f, last_step = std::fmax(0.0f, body_.now.went_on);
  times_touch();
  if (action_.kind == static_cast<int32_t>(SaveKind::scoops_out) && touch - last_step * 5.0f > now) action_.parts.let_through(part_bit(timing().part()));
  takes(scoops_anew(changing(now)));
  const SaveChange again = saves_again(changing(now), false, random);
  takes(again);
  if (now > (s_.match.touch_frame == s_.match.frame ? 0.0f : last_step) + touch || save_.hurries || again.saves_again) {
    const int32_t part = timing().part();
    save_.step = 3;
    if (save_.aimed_anew) asked_.lift.reset(), asked_.ends_lift = true;
    action_.parts = {};
    if (s_.match.touch_player == s_.player && action_.kind != static_cast<int32_t>(SaveKind::blocks)) {
      if (!save_.late_block || one_of(part, {14, 18})) save_.arms_pass = true, action_.parts.let_through(BallParts::kArms);
      if (motion_.clip == 1568) action_.parts.let_through(part_bit(7));
    }
    if (!holds_ball()) save_.may_hold = false;
    if (action_.kind == static_cast<int32_t>(SaveKind::deflects) && reach >= 4 && save_.wanted.height <= 6 && !one_of(motion_.clip, {1683, 1684, 1503, 1506})) save_.long_dive = true;
    follow_through(now);
  }
  if (!holds_ball() && new_touch() && s_.match.touch_frame > save_.began && s_.match.touch_kind == kPlayedAsShot) action_.parts = {};
  if (leaves_ball() && static_cast<float>(info_.jumps.at(motion_.clip).from) / 30.0f > now) stops(next);
}

ChangeSituation SaveFrame::changing(float now) const {
  const size_t me = static_cast<size_t>(s_.player);
  const Stance& pose = body_.stance;
  const ContactMemory& met = state_.contacts[me];
  const auto seen = [&](int32_t player) -> const MoveNeighbour& { return s_.players[static_cast<size_t>(player)]; };
  const auto frame = [&](int32_t player) { return frames_played(state_.bodies[static_cast<size_t>(player)], state_.motion[static_cast<size_t>(player)].clip, performer_); };
  const auto touch = [&](int32_t player) { return shown_touch_frame(state_, static_cast<size_t>(player), setting_.animation, rate_); };
  ChangeSituation c{.around = s_, .motion = motion_, .save = save_, .contact = met, .kind = static_cast<SaveKind>(action_.kind), .seconds = now,
                    .touch = static_cast<float>(info_.touches.at(motion_.clip).frame) / 30.0f, .play_speed = save_.start.play_speed, .size = size_, .last_step = mean_step(body_, 1),
                    .recent_step = mean_step(body_, 10), .pelvis = on_pitch_at(pose.pelvis), .belly = on_pitch_at(pose.belly), .chest = on_pitch_at(pose.chest), .head = on_pitch_at(pose.head),
                    .pelvis_moved = on_pitch_at(pose.pelvis) - body_.pelvis_before, .opponent_time = opponent_time(), .leaves_in = ball_leaves_in(), .holds = holds_ball(), .leaves_save = order_.leaves_save};
  c.calm = may_watch(c.leaves_in), c.penalty = s_.match.touch_restart == kPenaltyRestart;
  if (on_pitch(met.other)) c.to_other = level(seen(met.other).position, seen(s_.player).position);
  if (const int32_t p = at_ball(s_); on_pitch(p)) c.at_ball = {.player = p, .frame = frame(p), .touch = touch(p), .body_facing = state_.motion[static_cast<size_t>(p)].body_facing, .to_keeper = direction(seen(p).position, seen(s_.player).position)};
  if (const int32_t p = ahead_of(s_, motion_.facing); on_pitch(p)) c.ahead = {.player = p, .frame = frame(p), .touch = touch(p)};
  return c;
}

bool SaveFrame::takes(const SaveChange& change) {
  if (change.ends_spin) asked_.spin.reset(), asked_.ends_spin = true;
  if (change.ends_glide) asked_.glide.reset(), asked_.ends_glide = true;
  if (change.ends_lift) asked_.lift.reset(), asked_.ends_lift = true;
  if (change.spin) asked_.spin = change.spin;
  if (change.glide) asked_.glide = change.glide;
  if (change.lift) asked_.lift = change.lift;
  if (change.clip_speed) asked_.clip_speed = change.clip_speed, motion_.play_speed = *change.clip_speed;
  if (change.clip) asked_.clip = change.clip, motion_.clip = change.clip->clip, motion_.mirrored = change.clip->mirrored, motion_.play_speed = change.clip->speed;
  save_.aimed_anew |= change.aimed_anew, save_.hurries |= change.hurries, save_.turned_once |= change.turned_once;
  return change.clip.has_value();
}

// 0x14074DAC0
void SaveFrame::after_pulling_out(std::optional<int32_t>& next) {
  constexpr int32_t kLetsItCome = 1310;   // out of a jump for the ball
  const int32_t clip = motion_.clip, now = s_.clip_frames;
  const size_t cancels = info_.cancels.of(clip).size();
  if (now < (cancels > 1 || (cancels == 1 && (clip == kLetsItCome || s_.match.phase == 1)) ? cancel(clip, cancels - 1) : blend_out(clip))) return;
  if (clip == kLetsItCome) asked_.clip = ClipStart{.clip = 2993, .mirrored = motion_.mirrored, .fade = 0.2f}, save_.step = 6, save_.waits = -1;
  else if (ending() == 5) stops(next);
  else if (now >= blend_out(clip)) gets_up_without_ball(0, {.leaves = true, .calm = true}), save_.step = 6;
}

void SaveFrame::play(std::optional<int32_t>& next) {
  if (holds_ball() && order_.chases) save_.is_to_play = true;
  switch (save_.step) {
    case 1: first_step(next); break;
    case 2: movement(next); break;
    case 3:
      after_touch(next);
      if (asked_.clip) action_.parts = {};   // the clip that he gets up with has no touch
      else times_touch();
      lets_own_touch_pass();
      break;
    case 4: up_with_ball(next); break;
    case 5: after_pulling_out(next); break;
    default: lies(next); break;
  }
  finish(next);
}

void SaveFrame::finish(std::optional<int32_t>& next) {
  RunningForm& form = body_.form;
  if (next) {
    form.bends = {}, crouch_in_save(form, {}, rate_);
  } else {
    next_bends(save_.recoil, motion_.clip, motion_.mirrored, form.bends), go_on(save_.crouch);
    crouch_in_save(form, save_.crouch.share > 0 ? std::optional(save_.crouch.height) : std::nullopt, rate_);
  }
  if (asked_.clip) motion_.clip = action_.caught.clip = asked_.clip->clip, motion_.mirrored = asked_.clip->mirrored, motion_.play_speed = asked_.clip->speed;
  else if (asked_.clip_speed) motion_.play_speed = *asked_.clip_speed;
  if (next) asked_.ends_action(), asked_.hands = HandsOrder{};
  else asked_.hands = lead_hands(save_.hands, hands(recoil()));
  if (const auto step = stays_in_area(action_, motion_, s_.ball.point(0).position, s_.match.pitch, 0)) asked_.glide = step;
  move_body(body_, motion_, asked_, false, performer_);
}

SaveInTime SaveFrame::timing() const {
  const MoveMatch& match = s_.match;
  return {.info = info_, .kind = static_cast<SaveKind>(action_.kind), .clip = motion_.clip, .mirrored = motion_.mirrored, .late_block = save_.late_block != 0, .seconds = seconds(),
          .step = std::fmax(0.0f, body_.now.went_on), .rate = rate_, .frame = match.frame, .began = save_.began, .until = save_.until, .touched = save_.touched,
          .touch = {.own = match.touch_player == s_.player, .frame = match.touch_frame, .kind = match.touch_kind}};
}

// 0x1406EDCE0: a part of him that is to play the ball meets it, or the ball is near enough to the place that the clip has for it.
PlayerFrame SaveFrame::meets_ball() {
  if (action_.parts.takes == 0 || (state_.held_ball.held && state_.held_ball.player != s_.player)) return {};
  const Vec3 ball = s_.ball.point(1).position;
  const BallBody him{body_, performer_, true, state_.finer_body[static_cast<size_t>(s_.player)] > 0};
  const uint32_t met = parts_met(him, action_.parts, state_.ball_body, ball, rate_);
  const SaveInTime now = timing();
  int32_t part = std::countr_zero(met);
  if (met == 0) {
    if (on_pitch(s_.ball.holder) && s_.ball.holder != s_.player) return {};
    part = now.part();
    const auto joint = joint_of(body_.shown, part, performer_);
    if (!joint || !near_enough(now, *joint, ball)) return {};
  }
  if (save_.may_hold && one_of(part, {14, 18})) catches_ball();
  else plays_ball_away(met == 0);
  return {.touches = true};
}

void SaveFrame::catches_ball() {
  const uint8_t hand = info_.holds.at(motion_.clip).part;
  action_.caught.hand = (motion_.mirrored ? anim::mirrored_part(hand) : hand) == 14 ? 14 : 18, action_.caught.hold = 0, action_.caught.passes = -1;
  state_.control = {.owner = s_.player, .touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = kCaught};
}

// `drawn`: the ball comes to the part without having hit it.
void SaveFrame::plays_ball_away(bool drawn) {
  const Vec3 ball = s_.ball.point(1).position;
  const MoveNeighbour& seen = s_.players[static_cast<size_t>(s_.player)];
  const int32_t part = timing().part();
  const PartAtBall surface = part_at_ball({body_, performer_, true}, part, ball);
  SaveKickSituation k{.animation = setting_.animation, .ball = s_.ball, .world = setting_.world, .pitch = s_.match.pitch, .kind = static_cast<SaveKind>(action_.kind), .clip = motion_.clip,
                      .mirrored = motion_.mirrored, .part = part, .clip_seconds = seconds(), .wanted = save_.wanted, .drawn = drawn, .size = size_, .catching = traits_.keeping.catching,
                      .clearing = traits_.keeping.clearing, .place = motion_.position, .step = motion_.position - motion_.position_before, .facing = motion_.facing,
                      .palms = {palm_of(body_.shown, true, performer_), palm_of(body_.shown, false, performer_)}, .seen_place = seen.position, .expected_step = seen.expected_step(rate_),
                      .seen_facing = seen.facing, .looks_at = s_.ball.point(0).position, .to_own_goal = s_.kept.to_goal(s_.player, -s_.attack_side),
                      .to_other_goal = s_.kept.to_goal(s_.player, s_.attack_side), .opponent_squared = kNobodyNear, .body_normal = surface.normal, .body_velocity = surface.step, .rate = rate_};
  if (const int32_t first = nearest_opponents_to_ball(s_).front(); on_pitch(first)) k.opponent_squared = s_.kept.squared[static_cast<size_t>(first)];
  size_t others = 0;
  for (const MoveOpponent& o : s_.opponents)
    if (on_pitch(o.player) && std::ranges::find(s_.match.goalkeepers, o.player) == s_.match.goalkeepers.end()) k.others[others++] = {true, s_.players[static_cast<size_t>(o.player)].position};
  KickRecord kick = save_kick(k);
  kick.touches = true, kick.contested = drawn, kick.action = action_.kind;
  kick.contact.body_normal = surface.normal, kick.contact.body_velocity = surface.step;
  kick = as_given(kick, solve_kick(kick, {s_.ball, setting_.ball, setting_.world, traits_.height / 100.0f}));
  state_.kicks[static_cast<size_t>(s_.player)] = kick;
  state_.control = {.owner = kNoPlayer, .touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = kick.kind};
  draw_next_foot(traits_.with_ball.weak_foot_use, traits_.with_ball.left_footed, state_.random[static_cast<size_t>(s_.player)]);
}

}  // namespace pes::match
