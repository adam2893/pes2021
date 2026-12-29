#include "match/player_frame_tackle.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_math.h"
#include "match/player_dribble.h"
#include "match/player_frame_stagger.h"
#include "match/player_move_rules.h"
#include "match/tackle_touch.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kDribbles = 4;
constexpr int32_t kTackled = 12;           // KickRecord::kind and MoveMatch::touch_kind
constexpr int32_t kUpFromCharge = 408;     // row of the clip table: he has run at nobody
constexpr float kPushedOff = 0.1f;         // metres in a frame, squared

constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
constexpr bool charges(int32_t clip) { return within(clip, 3309, 3310) || within(clip, 4339, 4341); }
constexpr bool holds(int32_t clip) { return within(clip, 3304, 3305) || within(clip, 3941, 3951) || clip == 4332; }
constexpr bool long_step(int32_t clip) { return clip == 3311 || within(clip, 3313, 3314); }
constexpr bool turns_after_touch(int32_t clip) { return clip == 3286 || clip == 3291; }
constexpr bool recovers_fast(int32_t clip) { return within(clip, 3269, 3270) || clip == 3272; }   // also when he has missed the ball

}  // namespace

TackleFrame::TackleFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      tackle_(action_.tackle), contact_(state.contacts[static_cast<size_t>(around.player)]) {}

std::array<int32_t, 3> nearest_opponents_to_ball(const MoveSituation& around) {
  const Vec3& ball = around.ball.point(0).position;
  std::array<int32_t, 3> nearest = {kNoPlayer, kNoPlayer, kNoPlayer};
  const auto nearer = [&](int32_t a, int32_t b) {
    const auto squared = [&](int32_t p) { return level_squared(around.players[static_cast<size_t>(p)].position, ball); };
    return !on_pitch(b) || squared(a) < squared(b);
  };
  for (const MoveOpponent& him : around.opponents) {
    int32_t next = him.player;
    if (!on_pitch(next)) continue;
    for (int32_t& kept : nearest)
      if (on_pitch(next) && nearer(next, kept)) std::swap(next, kept);
  }
  return nearest;
}

// 0x1407916D0. shortcut: with a ball that is nobody's the original asks a list of its own (team data +120) for the other team's player at the ball; here it is the nearest one.
int32_t TackleFrame::opponent() const {
  const int32_t owner = s_.match.ball_owner, last = s_.match.touch_player;
  if (on_pitch(owner)) return team_of(owner) != team_of(s_.player) ? owner : kNoPlayer;
  return !on_pitch(last) || team_of(last) == team_of(s_.player) ? kNoPlayer : nearest_opponents_to_ball(s_).front();
}

TackleBody tackle_body(const MatchState& state, const MoveSituation& around, const PlayerSetting& setting, int32_t player) {
  const size_t p = static_cast<size_t>(player);
  const MoveNeighbour& seen = around.players[p];
  const PlayerMovement& motion = state.motion[p];
  const PlayerAction& action = state.actions[p];
  TackleBody out{.action = seen.action, .frame = frames_played(state.bodies[p], motion.clip, {setting.animation, 1.0f, around.match.rate}), .clip = motion.clip, .gait = seen.gait, .work = seen.work,
                 .facing = seen.facing, .way = seen.way, .kmh = seen.kmh, .second_way = motion.body_facing, .kick_way = motion.way, .place = seen.position, .step = seen.step,
                 .expected = seen.expected_step(around.match.rate)};
  const auto touches = setting.animation.info.touches.of(motion.clip);
  if (!touches.empty()) out.touch = anim::match_frames(touches[std::min(static_cast<size_t>(action.touch), touches.size() - 1)].frame, 1.0f, around.match.rate);   // the last one stays when it is over
  return out;
}

Tackle TackleFrame::choose() const {
  const int32_t who = opponent(), owner = s_.match.ball_owner;
  TackleSituation t{.animation = setting_.animation, .ball = s_.ball, .constants = setting_.tackling, .own = body_of(s_.player), .other = on_pitch(who) ? body_of(who) : TackleBody{},
                    .who = who, .owner = owner};
  t.own.work = s_.runner.work;
  if (on_pitch(owner)) t.owner_place = s_.players[static_cast<size_t>(owner)].position;
  t.body = traits_.size(), t.rate = s_.match.rate, t.ball_way = s_.match.ball_way, t.ball_moves = math::length(s_.match.ball_velocity) != 0.0f;
  t.frame = s_.match.frame, t.last_touch = s_.match.touch_frame, t.ball_winning = traits_.ball_winning, t.aggression = traits_.aggression, t.steered = traits_.help.by_user;
  Tackle found;
  choose_tackle(t, found);
  return found;
}

void TackleFrame::begin() {
  const Tackle found = choose();
  const float rate = s_.match.rate;
  const Vec3 step = motion_.position - motion_.position_before;
  tackle_ = {.step = 1, .began = s_.match.frame, .victim = found.who, .missed = found.reason != 0, .touched = tackle_.touched, .kind = found.kind, .facing_at_start = motion_.facing, .step_at_start = step, .aim = found.ball};
  action_.touch = 0;
  if (found.clip < 0) return;   // no movement at all was tried; he goes on in the one he is in
  if (tackle_.missed)   // 0x140791260: where the ball would have to be for the movement he makes
    tackle_.aim = found.place + math::turned(ball_from_body(setting_.animation, found.clip, found.mirrored, 0, traits_.size()), math::wrapped_degrees(motion_.facing + found.turn));

  motion_.clip = found.clip, motion_.mirrored = found.mirrored, motion_.play_speed = found.play_speed;
  asked_.clip = ClipStart{.clip = found.clip, .mirrored = found.mirrored, .fade = static_cast<float>(std::clamp(found.frames, 1, frames_of(10, rate))) / rate, .speed = found.play_speed,
                          .from = static_cast<float>(found.cut) / 60.0f};

  // What the clip still turns him by after the touch belongs to the way he goes.
  const anim::BodyTurn turn = setting_.animation.info.turns.at(found.clip);
  const int32_t lasts = frame_of(turn.to - turn.from), over = frame_of(turn.to);
  float rest = static_cast<float>(turn.angle) * (found.mirrored ? -1.0f : 1.0f);
  if (lasts != 0 && over >= touch() && frame_of(turn.from) < touch()) rest = static_cast<float>(over - touch()) * (rest / static_cast<float>(lasts));
  const float facing = math::wrapped_degrees(motion_.facing + found.turn);
  motion_.way = math::wrapped_degrees(facing + rest);

  asked_.spin = {.to = facing, .frames = found.frames + 1};
  BodyOrder::Glide glide{.to = found.place, .frames = found.frames + 1, .first = step};
  glide.last = math::turned(step_at_touch(setting_.animation, found.clip, found.mirrored, 0, 1.0f, traits_.size(), rate), facing);
  glide.settle = within(found.row, 2445, 2456) ? frames_of(20, rate) : within(found.row, 2435, 2438) ? frames_of(12, rate) : 0;
  asked_.glide = glide;
  move_body(body_, motion_, asked_, false, performer_);
}

bool TackleFrame::comes_past(int32_t frame) const { return match::comes_past(frame, seconds_played(body_, motion_.clip, performer_), motion_.play_speed, s_.match.rate); }

bool TackleFrame::ran_into_nobody() const { return charges(motion_.clip) && !tackle_.met; }

void TackleFrame::pull_up() {
  const int32_t column = closest_column(setting_.animation.choices, kUpFromCharge, motion_.mirrored ? 90.0f : -90.0f);
  const anim::Choice next = setting_.animation.choices.at(kUpFromCharge, column);
  motion_.clip = next.clip, motion_.mirrored = next.mirrored, motion_.play_speed = 1.0f;
  asked_.clip = ClipStart{.clip = next.clip, .mirrored = next.mirrored, .fade = 0.2f};
}

// Until the frame in which the clip has its touch; returns whether he then meets the ball.
bool TackleFrame::go_on_the_way() {
  const int32_t meets = touch();
  bool touches = false;
  if (const Vec3& push = contact_.shift; contact_.pushed != 0 && push.x * push.x + push.y * push.y + push.z * push.z > kPushedOff) tackle_.missed = true;
  if (comes_past(meets)) {
    const HeldBall& held = state_.held_ball;
    touches = !tackle_.missed && (!held.held || held.player == s_.player) && s_.match.touch_frame < tackle_.began + 1;
    tackle_.step = 3;
    if (within(motion_.clip, 3309, 3310) && ran_into_nobody()) pull_up();
  } else if (comes_past(meets - 2) && turns_after_touch(motion_.clip)) {
    const float turn = static_cast<float>(setting_.animation.info.turns.at(motion_.clip).angle) * (motion_.mirrored ? -1.0f : 1.0f);
    asked_.spin = {.to = wrapped_sum(motion_.facing, turn >= 0.0f ? 45.0f : -45.0f), .frames = frame_of(setting_.animation.info.cancels.at(motion_.clip, 0).frame) - meets, .with_clip = true};
  }
  return touches;
}

// The later the less he has got: at the first point where the clip can be left with the ball won, at the second one or the end without it.
bool TackleFrame::leaves_now() const {
  const anim::MotionInfo& info = setting_.animation.info;
  const int32_t clip = motion_.clip, over = frame_of(info.ends.at(clip).blend_out);
  const auto cancels = info.cancels.of(clip);
  if (s_.clip_frames >= over) return true;
  if (cancels.empty() || s_.match.phase == 2 || s_.match.ball_dead) return false;
  int32_t from = clip == 3950 ? frames_of(40, s_.match.rate) : frame_of(cancels[0].frame);
  if (!charges(clip) && !holds(clip)) {
    const auto& touches = state_.history.touches;
    const bool won = std::any_of(touches.begin(), touches.begin() + 3, [&](const BallHistory::Touch& t) {
      return t.player == s_.player && (t.kind == kTackled || t.kind == kTackled + 1) && s_.match.frame - t.frame <= frames_of(60, s_.match.rate);   // 13: his body was in its way
    });
    const int32_t second = cancels.size() > 1 ? frame_of(cancels[1].frame) : over;
    if (cancels.size() > 1 && from < touch()) from = second;
    if (long_step(clip) || (!recovers_fast(clip) && !won)) from = second;
  }
  return comes_past(from);
}

PlayerFrame TackleFrame::play(std::optional<int32_t>& next) {
  PlayerFrame out;
  bool touches = false;
  if (contact_.pushed != 0 && contact_.other == tackle_.victim && s_.match.frame >= tackle_.began + 2) tackle_.met = true;   // told a frame later
  if (tackle_.step == 1) {
    const int32_t since = s_.match.touch_frame - tackle_.began;
    if (s_.match.touch_player == s_.player && since >= 0 && since < 4) next = kMoves, action_.speed_class = 0;
    else touches = go_on_the_way();
  } else if (leaves_now()) {
    if (ran_into_nobody()) pull_up();
    else next = s_.match.ball_owner == s_.player ? kDribbles : kMoves, action_.speed_class = speed_class_ahead(motion_, s_.match.rate);
  }
  if (next) asked_.ends_action();
  move_body(body_, motion_, asked_, false, performer_);
  if (touches && foot_meets_ball(motion_, body_.feet, s_.ball.point(1).position, performer_)) touch_ball(out);
  return out;
}

void TackleFrame::touch_ball(PlayerFrame& out) {
  const Vec3 ball = s_.ball.point(1).position, own = motion_.position - motion_.position_before;
  TackleTouchSituation t{.animation = setting_.animation, .pitch = s_.match.pitch, .clip = motion_.clip, .mirrored = motion_.mirrored, .body = traits_.size(), .rate = s_.match.rate,
                         .place = motion_.position, .facing = motion_.facing, .way = motion_.way, .facing_at_start = tackle_.facing_at_start, .step_at_start = tackle_.step_at_start,
                         .own_goal = -s_.attack_side, .ball = s_.ball.point(0).position, .ball_next = ball};
  if (on_pitch(tackle_.victim)) {
    const size_t p = static_cast<size_t>(tackle_.victim);
    const MoveNeighbour& him = s_.players[p];
    const Stance& stance = state_.bodies[p].stance;
    t.victim = {.place = him.position, .way = him.way, .feet = {him.position + math::turned(stance.left_foot, him.facing), him.position + math::turned(stance.right_foot, him.facing)}};
  }
  const TackleTouch touch = touch_by_tackle(t);
  KickRecord kick;
  kick.kind = kTackled, kick.action = kTackles;
  if (touch.kept) {
    kick.receiver = s_.player, kick.method = KickMethod::ReachInTime, kick.note.aim = touch.kept->to, kick.frames = touch.kept->frames, kick.rise = 1.0f, kick.arrival_height = 0.16f;
  } else {
    kick.method = KickMethod::Given, kick.given_velocity = touch.velocity;
    kick.contact.spin_transfer = 1.0f, kick.contact.real_kick_only = true, kick.contact.body_velocity = own;
    const Vec3 to_ball{ball.x - motion_.position.x, 0, ball.z - motion_.position.z};   // shortcut: the original takes the way from the shin to the ball; matters for the spin only
    if (math::length(to_ball) > 0.0f) kick.contact.body_normal = math::unit(to_ball);
  }
  kick = as_given(kick, solve_kick(kick, {s_.ball, setting_.ball, setting_.world, traits_.height / 100.0f}));
  kick.touches = true;
  state_.kicks[static_cast<size_t>(s_.player)] = kick;
  state_.control = {.owner = tackle_.kind == 3 ? s_.player : kNoPlayer, .touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = kTackled};
  draw_next_foot(traits_.with_ball.weak_foot_use, traits_.with_ball.left_footed, state_.random[static_cast<size_t>(s_.player)]);
  tackle_.step = 2, tackle_.missed = false, tackle_.touched = s_.match.frame + 1;
  out.touches = true;
}

int32_t TackleFrame::end() const {
  const float ahead = kmh_from(math::turned(motion_.position - motion_.position_before, -motion_.facing).z, s_.match.rate);
  return ahead <= 5.0f ? 0 : ahead <= 11.0f ? 2 : ahead <= 22.0f ? 3 : 4;
}

}  // namespace pes::match
