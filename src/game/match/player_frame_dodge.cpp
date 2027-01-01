#include "match/player_frame_dodge.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_math.h"
#include "match/player_contacts.h"
#include "match/player_frame_duel.h"
#include "match/player_frame_kick.h"
#include "match/player_move_rules.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_stagger.h"
#include "match/surprise_choice.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kDribbles = 4, kTraps = 7, kTackles = 13, kSkill = 18;
constexpr int32_t kPassesHim = 767, kPassesHimAside = 768;     // rows of the clip table: past an opponent who runs with the ball
constexpr int32_t kNetRunning = 2067, kNet = 2068;             // the clips with his hands in the net,
constexpr int32_t kOffNetRunning = 783, kOffNet = 785;         // and the rows of those that follow
constexpr float kOnPitch = 52.5f;                              // metres
constexpr float kNoticed = 3.0f;                               // metres
constexpr float kSharp = 60.0f;                                // degrees
constexpr float kTurnsPerSecond = 150.0f, kMostSpin = 4.0f;    // degrees; the second in a frame
constexpr float kFast = 25.0f;                                 // km/h

constexpr bool with_ball_at_feet(int32_t style) { return style == 5 || style == 9; }

}  // namespace

bool had_ball_lately(const BallHistory& history, int32_t player, int32_t frames) {
  int32_t since = 0;
  for (const BallHistory::Run& run : history.runs) {
    since += run.frames;
    if (run.owner == player) return true;
    if (since > frames) return false;
  }
  return false;
}

bool gets_ball_first(const BallHistory& history, const DodgeBody& him, const DodgeBody& own, const BallPath& ball, int32_t frame, float rate) {
  const int32_t lately = 3 * static_cast<int32_t>(rate);
  if (!had_ball_lately(history, own.player, lately)) return false;
  for (const BallHistory::Touch& touch : history.touches) {
    if (frame - touch.frame > lately) break;
    if (touch.player == him.player) return true;
    if (touch.player == own.player && touch.kind != kTackles) break;
  }
  const int32_t left = him.touch - him.frame;
  return (slides(him.action) || him.action == kTackles) && left > 0 && left < own.touch - own.frame && level_squared(him.aim, ball.point(left + 2).position) <= 0.09f;
}

DodgeFrame::DodgeFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), order_(order), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      random_(state.random[static_cast<size_t>(around.player)]) {}

DodgeBody DodgeFrame::body_of(int32_t player) const {
  const size_t p = static_cast<size_t>(player);
  const PlayerMovement& motion = state_.motion[p];
  const PlayerAction& action = state_.actions[p];
  const anim::MotionInfo& info = setting_.animation.info;
  DodgeBody b;
  static_cast<DuelBody&>(b) = duel_body(state_, s_, setting_, player);
  b.kick_way = asked_way_of(action);
  b.limb = limb_at_ball(info, motion, action.touch), b.reaches_out = reaches_out(info, motion, action, b.frame, s_.match.rate);
  if (const auto cancels = info.cancels.of(motion.clip); !cancels.empty())
    b.may_leave = anim::match_frames((action.kind == 14 ? cancels.back() : cancels.front()).frame, 1.0f, s_.match.rate);
  b.keeper = player == s_.match.goalkeepers[p < static_cast<size_t>(kPlayers) / 2 ? 0 : 1];
  b.near_ground = near_ground(motion, state_.bodies[p], setting_.builds[p].size());
  b.head = motion.position + math::turned(state_.bodies[p].stance.head, motion.facing);
  b.aim = action.kind == kTackles ? action.tackle.aim : slides(action.kind) ? action.slide.aim : Vec3{};
  return b;
}

int32_t DodgeFrame::nearest_mate() const {
  int32_t nearest = kNoPlayer;
  float distance = kNoticed * kNoticed;
  for (int32_t p = 0; p < static_cast<int32_t>(kPlayers); ++p) {
    if (p == s_.player || team_of(p) != team_of(s_.player) || state_.bodies[static_cast<size_t>(p)].now.clip < 0) continue;
    if (const float his = level_squared(motion_.position, s_.players[static_cast<size_t>(p)].position); his <= distance) nearest = p, distance = his;
  }
  return nearest;
}

bool DodgeFrame::evades(int32_t player) {
  const float rate = s_.match.rate;
  DodgeSituation d{.animation = setting_.animation, .ball = s_.ball, .constants = setting_.dodging, .own = body_of(s_.player), .other = body_of(player),
                   .contact = state_.contacts[static_cast<size_t>(s_.player)], .owner = on_pitch(s_.match.ball_owner) ? s_.match.ball_owner : 255};
  d.turns_sharply = one_of(action_.kind, {4, 5, kTraps, kSkill}) && angle(action_.dribble.way_before_step, motion_.way) > kSharp && angle(motion_.facing, motion_.way) > kSharp;
  d.goes = one_of(action_.kind, {kMoves, kDribbles, kTraps}) ? motion_.way : motion_.facing;
  d.loses_ball = setting_.dodging.lets_ball_go && gets_ball_first(state_.history, d.other, d.own, s_.ball, s_.match.frame, rate);
  d.fastest = order_.move.speed == 4 && !order_.kick, d.reaction = state_.reactions.published[static_cast<size_t>(s_.player)];
  d.balance = traits_.balance, d.own_goal_way = s_.kept.to_goal(s_.player, -s_.attack_side);
  d.body = traits_.size(), d.rate = rate, d.frame = s_.match.frame;
  chosen_ = choose_dodge(d, random_), other_ = player;
  return chosen_.row != kNoDodgeRow && setting_.animation.choices.at(chosen_.row, kDodgeColumn).clip >= 0;
}

// The ball, a net, a post.
bool DodgeFrame::goes_aside(int32_t work, bool guards) {
  const float rate = s_.match.rate;
  const bool ball = !guards && ball_comes_near(s_.kept, s_.ball, s_.player, rate), goal = !(s_.match.pitch.goal.line - 1.0f > std::fabs(motion_.position.x));
  if (!ball && !goal) return false;
  MatchBoard board = board_of(state_, s_.match, setting_);
  board.players[static_cast<size_t>(s_.player)].work = work;
  const size_t side = static_cast<size_t>(team_of(s_.player));
  const BallHistory& history = state_.history;
  const AsideSituation v{.board = board, .animation = setting_.animation, .player = s_.player, .from = {motion_.position, motion_.facing, mean_step(body_, 1), traits_.size(), rate}, .kmh = s_.kmh,
                         .behind_line = action_.behind_line, .steered = traits_.help.by_user, .side = s_.attack_side, .goalkeeper = s_.match.goalkeepers[side], .possession = history.side,
                         .first = state_.next_play.first[side], .had_ball = history.runs[0].owner, .penalty_taker = penalty_taker_at_ball(history),
                         .touch = {s_.match.touch_kind, s_.match.touch_player, s_.match.touch_frame, ball && flies_into_goal(s_.ball, s_.match.pitch), state_.ball_report.published.kick.receiver}};
  std::optional<Aside> found = ball ? lets_ball_pass(v) : std::nullopt;
  if (!found && goal) found = stops_at_net(v);
  if (!found && goal && !guards) found = rounds_post(v);
  if (found) aside_ = AsidePlan{*found, start_aside(v, *found)};
  return found.has_value();
}

// The nearest opponent, then the nearest of his own team.
bool DodgeFrame::begins(int32_t work, bool guards) {
  if (action_.in_the_air || near_ground(motion_, body_, traits_.size()) || (action_.before == kDodge && action_.frames <= 1)) return false;
  if (goes_aside(work, guards)) return true;
  if (guards || !setting_.dodging.any()) return false;
  if (const MoveOpponent& him = s_.opponents.front(); on_pitch(him.player) && him.distance_squared <= kNoticed * kNoticed && evades(him.player)) return true;
  const int32_t mate = nearest_mate();
  return on_pitch(mate) && evades(mate);
}

// Past an opponent who runs with the ball he goes straight only when they run side by side, one behind the other.
int32_t DodgeFrame::row_at_start() {
  if (chosen_.row != kPassesHim) return chosen_.row;
  if (s_.match.phase == 3) return kPassesHimAside;
  const MoveNeighbour& him = s_.players[static_cast<size_t>(other_)];
  const Vec3 soon = plus(him.position, static_cast<float>(frames_of(8.0f, s_.match.rate)), him.step);
  if (std::fabs(math::turned(soon - motion_.position, -motion_.facing).x) >= 0.15f || angle(motion_.facing, him.facing) >= 30.0f) return kPassesHimAside;
  if (random_.chance(30)) return kPassesHim;
  chosen_.mirrored = random_.chance(50);
  return kPassesHimAside;
}

// 0x14073D260. `out_of_ball_action`: he comes from a dribble or a trap whose touch is made.
void DodgeFrame::turn_and_glide(int32_t touch, bool out_of_ball_action) {
  const anim::AnimationData& data = setting_.animation;
  const float rate = s_.match.rate, frames = static_cast<float>(touch);
  if (out_of_ball_action && touch > 0) {
    const float at_touch = math::wrapped_degrees(motion_.facing + data.info.touches.at(motion_.clip).body_angle * (motion_.mirrored ? -1.0f : 1.0f));
    float rest = math::turn(at_touch, motion_.way);
    if (angle(direction(motion_.position, s_.players[static_cast<size_t>(other_)].position), motion_.way) < 22.5f) rest = 0;
    rest = std::clamp(rest, -kMostSpin * frames, kMostSpin * frames);
    asked_.spin = {.to = math::wrapped_degrees(at_touch + rest), .frames = touch};
  }
  if (chosen_.style != 9) return;
  const Vec3 own = mean_step(body_, 1);
  BodyOrder::Glide glide{.frames = touch + 1, .first = own, .last = s_.kmh > kFast ? kFast / s_.kmh * own : own, .drag = 0.99f, .settle = frames_of(8.0f, rate)};
  glide.to = plus(motion_.position, frames * 0.5f, glide.last + own);
  const Vec3 by_clip = place_by_clip({.clip = motion_.clip, .mirrored = motion_.mirrored, .frames = touch}, {motion_.position, motion_.facing, own, traits_.size(), rate}, data);
  if (level_squared(by_clip, motion_.position) > level_squared(glide.to, motion_.position))
    glide.to = by_clip, glide.last = math::turned(step_at_touch(data, motion_.clip, motion_.mirrored, 0, 1.0f, traits_.size(), rate), motion_.facing);
  if (const auto jumps = data.info.jumps.of(motion_.clip); !jumps.empty()) glide.slide = std::max(anim::match_frames(jumps.front().to, 1.0f, rate) - touch, 0);
  asked_.glide = glide;
}

void DodgeFrame::begin_aside() {
  const auto& [aside, start] = *aside_;
  action_.dodge = {.style = aside.from, .step = aside.from == Aside::net ? 1 : 2, .turn = aside.from == Aside::post && start.spin ? start.spin->to : aside.turn};
  action_.dribble.way_before_step = motion_.facing, action_.touch = 0;
  motion_.clip = aside.clip, motion_.mirrored = aside.mirrored, motion_.play_speed = 1.0f;
  asked_.clip = ClipStart{.clip = motion_.clip, .mirrored = motion_.mirrored, .fade = 0.2f, .speed = 1.0f};
  asked_.glide = start.glide;
  if (aside.from != Aside::post) asked_.spin = start.spin;
  if (aside.from == Aside::ball) action_.parts.let_through(BallParts::kLegs), action_.parts.let_through(BallParts::kArms);
  move_body(body_, motion_, asked_, false, performer_);
}

int32_t DodgeFrame::work() const {
  static constexpr std::array<int32_t, 4> kWorks{14, 41, 11, 12};
  return kWorks[static_cast<size_t>(aside_ ? aside_->aside.from : 0)];
}

// 0x140A08340: round a post to the ball, or back onto the pitch while the match rests.
std::optional<Vec3> DodgeFrame::heads_for() const {
  if (!aside_ || aside_->aside.from != Aside::post) return {};
  if (s_.match.phase == 1) return s_.ball.point(0).position;
  Vec3 out = motion_.position;
  go(out, out.x <= 0.0f ? 90.0f : 270.0f, 20.0f);
  return out;
}

// The caller has made it his action already.
void DodgeFrame::begin() {
  if (aside_) return begin_aside();
  const auto before = setting_.animation.info.touches.of(motion_.clip);
  const float rate = s_.match.rate;
  const bool touched = !before.empty() && s_.clip_frames >= anim::match_frames(before[std::min(static_cast<size_t>(action_.touch), before.size() - 1)].frame, 1.0f, rate);
  const int32_t row = row_at_start();
  if (with_ball_at_feet(chosen_.style) && s_.match.ball_owner == s_.player && s_.match.touch_player == s_.player) action_.parts.let_through(BallParts::kLegs);
  if (chosen_.style == 8) chosen_.mirrored = random_.below(1000) % 2 == 0;
  action_.dodge = {.style = chosen_.style, .step = 2}, action_.dribble.way_before_step = motion_.facing, action_.touch = 0;
  motion_.clip = setting_.animation.choices.at(row, kDodgeColumn).clip, motion_.mirrored = chosen_.mirrored, motion_.play_speed = 1.0f;
  asked_.clip = ClipStart{.clip = motion_.clip, .mirrored = motion_.mirrored, .fade = 0.2f, .speed = 1.0f};
  const auto touches = setting_.animation.info.touches.of(motion_.clip);
  turn_and_glide(touches.empty() ? 0 : anim::match_frames(touches.front().frame, 1.0f, rate), touched && (action_.before == kDribbles || action_.before == kTraps));
  move_body(body_, motion_, asked_, false, performer_);
}

// Once the turn of the beginning is over he faces where he does, whatever the clip turns; in some dodges he then turns towards the place he is sent to, but not in the air.
std::optional<float> DodgeFrame::faces() const {
  if (motion_.spins) return {};
  const anim::MotionInfo& info = setting_.animation.info;
  const float rate = s_.match.rate;
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, rate); };
  const auto touches = info.touches.of(motion_.clip);
  const bool played = s_.clip_frames > (touches.empty() ? 0 : frame_of(touches.front().frame));
  if (!(action_.dodge.style == 8 || (with_ball_at_feet(action_.dodge.style) && played))) return motion_.facing;
  if (const auto jumps = info.jumps.of(motion_.clip); !jumps.empty() && s_.clip_frames >= frame_of(jumps.front().from) && s_.clip_frames <= frame_of(jumps.front().to) - frames_of(4.0f, rate)) return motion_.facing;
  if (level_squared(motion_.position, order_.move.target) <= 0.0001f) return motion_.facing;
  const float most = kTurnsPerSecond / rate;
  return math::wrapped_degrees(motion_.facing + std::clamp(math::turn(motion_.facing, direction(motion_.position, order_.move.target)), -most, most));
}

// He pushes himself off and turns to where it goes on; false: there is no movement for it.
bool DodgeFrame::turns_off_net() {
  if (motion_.clip != kNetRunning && motion_.clip != kNet) return false;
  const anim::AnimationData& data = setting_.animation;
  const int32_t row = motion_.clip == kNet ? kOffNet : kOffNetRunning;
  motion_.clip = data.choices.at(row, closest_column(data.choices, row, std::fabs(action_.dodge.turn))).clip;
  asked_.clip = ClipStart{.clip = motion_.clip, .mirrored = motion_.mirrored, .fade = 0.2f, .speed = 1.0f};
  const anim::BodyTurn turn = data.info.turns.at(motion_.clip);
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, s_.match.rate); };
  asked_.spin = {.to = wrapped_sum(motion_.facing, math::wrapped_degrees(action_.dodge.turn)), .frames = frame_of(turn.to) - frame_of(turn.from)};
  action_.dodge.step = 2;
  return true;
}

void DodgeFrame::play(std::optional<int32_t>& next) {
  const anim::MotionInfo& info = setting_.animation.info;
  const float rate = s_.match.rate;
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, rate); };
  const bool in_net = action_.dodge.step == 1, over = s_.clip_frames >= frame_of(info.ends.at(motion_.clip).blend_out);
  if (over && !(in_net && turns_off_net())) next = kMoves;
  else if (!in_net && may_leave(kMoves)) next = s_.match.ball_owner == s_.player ? kDribbles : kMoves;
  if (next) action_.speed_class = end();
  if (next == kDribbles) return;   // the dribble moves him in this frame
  if (next) asked_.ends_action();
  else if (const auto turns = info.turns.of(motion_.clip); action_.dodge.style == Aside::post && turns_late(motion_.clip) && !turns.empty() &&
                                                          comes_past(frame_of(turns.front().from), seconds_played(body_, motion_.clip, performer_), motion_.play_speed, rate))
    asked_.spin = {.to = action_.dodge.turn, .frames = frame_of(turns.front().to) - frame_of(turns.front().from)};
  else if (!in_net) asked_.facing = faces();
  move_body(body_, motion_, asked_, false, performer_);
}

bool DodgeFrame::may_leave(int32_t action) const {
  const float rate = s_.match.rate;
  if (is_open_play_kick(action) && action_.dodge.style == 7 && s_.ball.point(0).position.y > 2.0f) return true;   // 0x1407266B0
  const auto cancels = setting_.animation.info.cancels.of(motion_.clip);
  if (cancels.empty()) return false;
  if (motion_.clip == 2276 && is_open_play_kick(action)) return true;
  const bool keeps_ball = with_ball_at_feet(action_.dodge.style), owner = s_.match.ball_owner == s_.player;
  if (keeps_ball && action_.before >= 4 && action_.before <= 6 && !owner && !(s_.match.touch_player == s_.player && (s_.match.touch_kind == 6 || s_.match.touch_kind == 7)) &&
      had_ball_lately(state_.history, s_.player, 2 * static_cast<int32_t>(rate))) return false;
  if (s_.clip_frames < frames_of(4.0f, rate)) return false;
  bool lets_go = s_.clip_frames >= anim::match_frames(cancels.front().frame, 1.0f, rate);
  if (action_.before == kTackles) return lets_go;
  if (motion_.clip >= 2063 && motion_.clip <= 2066) lets_go = std::fabs(motion_.position.x) < kOnPitch;   // round a post: as soon as he is on the pitch again
  if (one_of(motion_.clip, {25, 27, 29, 30})) {
    if (s_.kept.squared[static_cast<size_t>(s_.player)] > 1.0f && angle(motion_.facing, s_.kept.to_ball(s_.player)) > 90.0f) lets_go = s_.clip_frames >= anim::match_frames(cancels.back().frame, 1.0f, rate);
  } else if (one_of(motion_.clip, {2956, 2957, 2958})) {
    if (!runs_on(action) || action == kDuel) {
      lets_go = true;
    } else if (const ContactMemory& met = state_.contacts[static_cast<size_t>(s_.player)]; met.pushed != 0 && on_pitch(met.other)) {   // still beside him
      const MoveNeighbour& him = s_.players[static_cast<size_t>(met.other)];
      const Vec3& target = order_.move.target;
      if (angle(motion_.facing, him.facing) < 45.0f &&
          (level_squared(motion_.position, target) <= 1.0f || angle(direction(motion_.position, target), direction(motion_.position, him.position)) <= 80.0f)) return false;
    }
  }
  return lets_go && (action != kSurprise || keeps_ball);
}

int32_t DodgeFrame::end() const { return motion_.clip == 18 ? 2 : motion_.clip == 21 ? 3 : motion_.clip == 22 ? 4 : speed_class_ahead(motion_, s_.match.rate); }

}  // namespace pes::match
