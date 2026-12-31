#include "match/player_frame_release.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_plans.h"
#include "match/ball_reach.h"
#include "match/body_parts.h"
#include "match/gait.h"
#include "match/pitch_math.h"
#include "match/player_frame_save.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kWatches = 3, kRunsWithBall = 4, kStandsUp = 55, kCatches = 56;   // PlayerAction::kind; the name of 55 is a guess
constexpr int32_t kLeftHand = 14, kRightHand = 18;                                              // Contact::part
constexpr int32_t kByHands = 8, kOutOfHands = 16, kInTheAir = 3;                                // BallControl::touch_kind
constexpr int32_t kSwingsOver = 1867, kSwingsLeft = 1870, kSwingsRight = 1868;                  // clips of the throw with style 9

// Rows of the clip table, by style: 0 and 2 on the spot, 1 and 3 with room for steps ahead, the second two for a full punt or a far throw; 4 and 5 when he breaks it off.
using Rows = std::array<int32_t, 6>;
constexpr std::array<Rows, 4> kPunts{{{137, 138, 137, 139, 140, 141}, {142, 144, 142, 146, 147, 148}, {142, 145, 142, 146, 147, 148}, {137, 149, 137, 149, 140, 141}}};   // 0x1425E6F40
constexpr std::array<Rows, 11> kThrows{{{150, 151, 150, 152, 154, 155}, {150, 151, 150, 152, 154, 155}, {162, 162, 162, 162, 164, 164}, {156, 157, 156, 157, 159, 160},   // 0x1425E8980
                                        {156, 158, 156, 158, 159, 161}, {150, 167, 150, 168, 154, 170}, {150, 175, 150, 175, 154, 176}, {156, 171, 156, 172, 159, 173},
                                        {174, 174, 174, 174, 159, 160}, {150, 177, 150, 177, 154, 178}, {150, 165, 150, 165, 154, 169}}};
constexpr int32_t kSideOnly = 177;   // a row that has one clip for each side

float sum_of(float facing, float by) { return math::wrapped_degrees(facing + by); }

}  // namespace

ReleaseFrame::ReleaseFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), order_(order), traits_(traits), s_(around), setting_(setting), info_(setting.animation.info), performer_(traits.performer(setting.animation, around.match.rate)),
      rate_(around.match.rate), motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]),
      action_(state.actions[static_cast<size_t>(around.player)]), caught_(action_.caught), release_(action_.release) {}

bool ReleaseFrame::begins(bool save_lets_go) const {
  const int32_t asked = order_.release->kick.action, now = action_.kind;
  if (caught_.hand == 0 || now == asked) return false;
  const bool on_feet = now == kMoves || now == kWatches || now == kStandsUp;
  if (asked != kDropsBall) return on_feet || save_lets_go;
  const Vec3 step = mean_step(body_, 1);
  return on_feet && (gait_of(state_, static_cast<size_t>(s_.player), setting_.animation, rate_) == 1 ||
                     (kmh_from(level(step, {}), rate_) > 5.0f && angle(math::direction_degrees(step), motion_.facing) < 45.0f));
}

void ReleaseFrame::takes_order() {
  if (order_.release) action_.kick.command = order_.release->kick.command, action_.kick.aim_kind = order_.release->kick.aim_kind;
}

PlayerFrame ReleaseFrame::play(std::optional<int32_t>& next) {
  takes_order();
  if (action_.kind == kDropsBall) {
    if (release_.step == 0) begins_to_drop();
    else drops(next);
  } else if (release_.step == 0) {
    release_.may_stop = order_.release && order_.release->may_stop, release_.stopped = false;
    begins_to_play();
  } else {
    goes_on(next);
  }
  if (next) asked_.ends_action(), asked_.hands = HandsOrder{}, action_.speed_class = 0;
  order_arms(arms_, caught_, body_, rate_);
  move_body(body_, motion_, asked_, false, performer_);
  if (touches_) plays_ball();
  return {.touches = touches_};
}

// 0x140748E70. A target behind his back and to the other side than the pitch: he turns by the way of the pitch.
float ReleaseFrame::way_to_target() const {
  const Vec3& place = motion_.position;
  const float to = math::turn(motion_.facing, direction(place, not_back(place, target()))), ahead = math::turn(motion_.facing, direction(place, {0.0f, 0.0f, place.z}));
  return std::fabs(to) > 90.0f && (to >= 0.0f) != (ahead >= 0.0f) ? ahead : to;
}

// 0x140748DA0
bool ReleaseFrame::room_ahead() const {
  const PitchMeasures& pitch = s_.match.pitch;
  const float x = std::fabs(motion_.position.x);
  if (!release_.stopped && action_.before == kCatches && !(x > pitch.goal.line - 1.0f)) return false;
  return x > pitch.penalty_area_x + 3.8f && pitch.penalty_area_half_width - 3.0f > std::fabs(motion_.position.z);
}

// 0x140748CC0
bool ReleaseFrame::runs_forward() const {
  return kmh_from(level(mean_step(body_, 1), {}), rate_) >= 8.0f && angle(math::direction_degrees(mean_step(body_, 10)), motion_.facing) < 90.0f;
}

void ReleaseFrame::change_clip(int32_t clip, float fade, float from) {
  motion_.clip = clip, motion_.play_speed = 1.0f;
  asked_.clip = ClipStart{.clip = clip, .mirrored = motion_.mirrored != 0, .fade = fade, .speed = 1.0f, .from = from};
}

void ReleaseFrame::begins_to_play() {
  if (plays(body_, 193, performer_) || plays(body_, 191, performer_)) return;
  if (body_.arms.clip != kPassesOver) {
    if (walks_with_ball(motion_.clip)) {   // first the ball comes to where the next movement has it
      arms_ = {.what = ArmsOrder::begins, .mirrored = motion_.mirrored != 0}, caught_.hold = 0;
      return;
    }
  } else if (caught_.passes = std::max(caught_.passes, 0) + 1; static_cast<float>(caught_.passes) / rate_ < kPassTime) {
    return;
  }
  const bool ahead = room_ahead();
  starts(row(), ahead && runs_forward());
}

// 0x1407743F0, 0x14074A3E0. shortcut: a restart that he plays quickly (world +5492 is 5) has the throw 8; with the restarts.
int32_t ReleaseFrame::row() {
  const bool ahead = room_ahead(), fresh = !release_.stopped && action_.before != kCatches;
  int32_t style = order_.release ? order_.release->style : 0;
  bool far = false;
  if (throws()) {
    const float metres = level(motion_.position, target());
    if (style >= static_cast<int32_t>(kThrows.size())) style = metres >= (ahead ? 23.0f : 15.0f) * 0.5f ? 1 : 3;
    far = fresh && metres > (style == 1 && traits_.kicking.has(Skill::LongKeeperThrow) ? 30.0f : style == 7 ? 15.0f : 45.0f);
  } else {
    if (style >= static_cast<int32_t>(kPunts.size())) style = 0;
    far = fresh && action_.kick.command.power >= 1.0f;
  }
  const Rows& rows = throws() ? kThrows[static_cast<size_t>(style)] : kPunts[static_cast<size_t>(style)];
  const int32_t row = rows[static_cast<size_t>(ahead) + 2 * static_cast<size_t>(far)];
  release_.style = style, release_.other_row = row == 152 ? 153 : rows[4 + static_cast<size_t>(ahead)];
  return row;
}

// 0x140749E70
void ReleaseFrame::starts(int32_t row, bool runs) {
  const float way = way_to_target(), off_trunk = std::fabs(math::turn(way, math::turn(motion_.facing, motion_.body_facing)));
  const anim::ClipChoices& choices = setting_.animation.choices;
  const int32_t clip = choices.at(row, closest_column(choices, row, row != kSideOnly ? way : way < 0.0f ? -1.0f : 1.0f)).clip, before = motion_.clip;
  const bool was_mirrored = motion_.mirrored != 0, mirrored = throws() ? traits_.keeping.left_handed : traits_.kicking.left_footed;
  const int32_t rate = static_cast<int32_t>(rate_);
  int32_t from = 0;   // match frames of the clip that are left out
  if (runs && row != 166 && row != 168 && row != 171 && info_.cancels.of(clip).size() >= 2) from = cancel(clip, 0);
  if (clip == kSwingsOver) from = rate / 5;
  else if (clip == 1876 || clip == 1878) from = rate / 2;
  else if (clip == 2057 || clip == 2059) from = rate / 4;

  float fade = 0.2f;
  bool at_once = false;
  if (before == 1996 || (before == 2000 && throws())) {
    fade = 0.333f;
  } else if (before == 1999) {
    fade = 0.5f, at_once = was_mirrored == mirrored;
  } else if (before != 2000) {
    if (action_.before == kCatches) fade = 0.5f;
    else if (const int32_t left = held_until(clip, 0) - from; from > 0 && left > 0) fade = static_cast<float>(left) / rate_;
  }
  fade = std::min(fade + (off_trunk >= 90.0f ? 0.2f : off_trunk >= 60.0f ? 0.1f : 0.0f), 0.4f);
  motion_.mirrored = mirrored;
  change_clip(clip, fade, static_cast<float>(from) / rate_);
  if (at_once) caught_.hold = 0, take_in_hand(caught_, motion_, info_);
  action_.touch = 1, action_.kick.type = -1, action_.kick.facing_before = motion_.facing;
  release_.step = 1;
}

// 0x140749200
void ReleaseFrame::goes_on(std::optional<int32_t>& next) {
  if (order_.release && order_.release->may_stop && !release_.stopped) release_.may_stop = true;
  if (s_.match.frame - s_.match.touch_frame > 6 * static_cast<int32_t>(rate_)) release_.may_stop = false;   // he has held it long enough
  const bool stops = !release_.stopped && release_.may_stop && breaks_off(next);
  const float way = way_to_target();
  if (turns_throw(way)) return;
  if (!(stops || plays(body_, motion_.clip, performer_)) || frames_played(body_, motion_.clip, performer_) >= last_frame()) next = kMoves;
  else hands(), turns(way);
  if (const auto step = stays_in_area(action_, motion_, s_.ball.point(0).position, s_.match.pitch, traits_.size())) asked_.glide = step;
}

// True: with another movement, in the frame in which the ball would have left him. Early enough he just walks on.
bool ReleaseFrame::breaks_off(std::optional<int32_t>& next) {
  const int32_t leaves = held_until(motion_.clip, 0), early = one_of(motion_.clip, {1873, 1874, kSwingsOver, 1879, 4342, 4344}) ? leaves / 3 : leaves / 2;
  const bool walks_on = order_.action == kWatches && s_.clip_frames < early;
  if (!walks_on && !comes_now(leaves)) return false;
  asked_.hands = HandsOrder{.fade = 0.01f};
  if (walks_on) {
    next = kWatches;
    return false;
  }
  take_in_hand(caught_, motion_, info_);
  change_clip(setting_.animation.choices.at(release_.other_row, 9).clip, 0.2f);
  caught_.clip = motion_.clip, caught_.mirrored = motion_.mirrored;
  release_.stopped = true;
  return true;
}

// A throw over the shoulder goes on to one side when that is where the target is.
bool ReleaseFrame::turns_throw(float way) {
  if (motion_.clip != kSwingsOver || !(seconds() > 0.4f && seconds() < 0.5f) || !(std::fabs(way) > 30.0f)) return false;
  change_clip((motion_.mirrored ? way >= -30.0f : way < -30.0f) ? kSwingsLeft : kSwingsRight, 0.2f);
  caught_.clip = motion_.clip, caught_.mirrored = motion_.mirrored;
  return true;
}

// He plays the movement out unless there is something to do.
int32_t ReleaseFrame::last_frame() const {
  const size_t cancels = info_.cancels.of(motion_.clip).size(), me = static_cast<size_t>(s_.player);
  const int32_t team = team_of(s_.player);
  const bool busy = first_at_ball(state_, 1 - team) < static_cast<int32_t>(rate_) || state_.plans[me].listed < rate_ * 0.5f || state_.history.side != team;
  return busy && cancels > 0 ? cancel(motion_.clip, cancels - 1) : frame_of(info_.ends.at(motion_.clip).blend_out);
}

// Which hold has the ball, and when his hand or foot plays it. 0x140748550
void ReleaseFrame::hands() {
  const int32_t clip = motion_.clip, played = frames_played(body_, clip, performer_);
  if (clip != caught_.clip) {
    if (!(clip == 1960 && caught_.clip == 1999 && caught_.mirrored != motion_.mirrored) && played <= 0) return;
    if (passes_over(caught_, body_) && static_cast<float>(++caught_.passes) / rate_ < kPassTime) return;
    caught_.clip = clip, caught_.mirrored = motion_.mirrored, caught_.hold = 0;
  }
  if (body_.arms.clip >= 0 && body_.arms.change >= 0) arms_.what = ArmsOrder::ends;
  const auto holds = info_.holds.of(caught_.clip);
  const int32_t until = held_until(caught_.clip, caught_.hold);
  if (comes_now(until) && static_cast<size_t>(caught_.hold) + 1 < holds.size()) ++caught_.hold;
  const int32_t from = frame_of(info_.holds.at(caught_.clip, static_cast<size_t>(caught_.hold)).from);
  if (holds.empty() ? from != 0 && comes_now(from) : from == 0 ? played == 0 : comes_now(from)) return take_in_hand(caught_, motion_, info_);

  const auto touches = info_.touches.of(clip);
  const int32_t touch = frame_of(info_.touches.at(caught_.clip, static_cast<size_t>(action_.touch)).frame);
  const uint8_t part = info_.touches.at(clip, static_cast<size_t>(action_.touch)).part;
  const int32_t meets = motion_.mirrored ? anim::mirrored_part(part) : part;
  if (comes_now(touch)) {
    touches_ = true;
    action_.parts.take_with(part_bit(meets));
    if (until == touch) lets_go(touch);
    if (static_cast<size_t>(action_.touch) + 1 < touches.size()) ++action_.touch;
  }
  if (throws() && (meets == kLeftHand || meets == kRightHand)) leads_hand(meets, touch - played - 1);
}

// 0x140749B00
void ReleaseFrame::lets_go(int32_t touch) {
  caught_.leaves = true;
  const auto number = static_cast<size_t>(action_.touch);
  const int32_t clip = motion_.clip, then = frame_of(info_.touches.at(clip, number + 1).frame);
  if (then <= touch) return;
  const bool mirrored = motion_.mirrored != 0;
  const Vec3 here = ball_from_body(setting_.animation, clip, mirrored, action_.touch, traits_.size()), way = way_to_next_touch(setting_.animation, clip, mirrored, action_.touch, traits_.size());
  Vec3 place = motion_.position + math::turned(here, motion_.facing) + math::turned(way, motion_.facing);
  place.y = ball_from_body(setting_.animation, clip, mirrored, action_.touch + 1, traits_.size()).y;
  to_foot_ = FromHands::Falls{place, then - touch};
}

// Shortly before a throw his hand slows down to where the clip lets the ball go. `left`: match frames until then.
void ReleaseFrame::leads_hand(int32_t part, int32_t left) {
  asked_.hands = HandsOrder{.fade = 0.05f};
  if (left <= 0 || left > static_cast<int32_t>(rate_) / 7) return;
  const auto hand = joint_of(body_.shown, part, performer_);
  if (!hand) return;
  const Vec3 there = motion_.position + plus(math::turned(ball_from_body(setting_.animation, motion_.clip, motion_.mirrored != 0, 1, traits_.size()), motion_.facing), static_cast<float>(left), mean_step(body_, 1));
  const float slow = 70.0f / kmh_from(level(there, hand->at) / static_cast<float>(left), rate_), share = slow <= 1.0f ? 0.0f : slow < 3.0f ? (slow - 1.0f) * 0.5f : 1.0f;
  if (share * 0.2f + slow < 1.1f) return;
  const size_t side = part == kLeftHand ? 0 : 1;
  asked_.hands->leads[side] = true, asked_.hands->fade = 0.01f, asked_.hands->targets[side] = hand->at, asked_.hands->weights[side] = static_cast<float>(left) / (rate_ / 7.0f) * 0.4f + 0.4f;
}

// Until the ball leaves his hands he turns to where it is to go, beside what the clip turns.
void ReleaseFrame::turns(float way) {
  const int32_t played = frames_played(body_, motion_.clip, performer_), left = held_until(motion_.clip, 0) - played;
  if (caught_.hold != 0 || left <= 0) return;
  const anim::BodyTurn turn = info_.turns.at(motion_.clip);
  const int32_t begin = frame_of(turn.from), end = frame_of(turn.to), touch = frame_of(info_.touches.at(motion_.clip, static_cast<size_t>(action_.touch)).frame);
  float own = static_cast<float>(motion_.mirrored ? -turn.angle : turn.angle);
  if (touch < end && end > 0) own = static_cast<float>(touch) * own / static_cast<float>(end);
  float by = way / static_cast<float>(left);
  if (std::fabs(own) > 10.0f) {
    if (played <= begin) by = (way - own) / static_cast<float>(begin - played + 1);
    else if (played < end && std::fabs(way) >= 15.0f && std::fabs(way) <= static_cast<float>(left) * 3.0f) by = 0.0f;
  }
  const float most = throws() && release_.style == 1 ? 5.0f : 3.0f;
  by = limited(by, -most, most);
  motion_.way = sum_of(motion_.facing, by);
  if (std::fabs(by) > 0.1f) asked_.spin = {.to = motion_.way, .frames = 1, .with_clip = true};
}

// 0x140743AF0
void ReleaseFrame::begins_to_drop() {
  if (body_.arms.clip >= 0 && body_.arms.change >= 0) arms_.what = ArmsOrder::ends;
  const bool mirrored = traits_.kicking.left_footed;
  const Vec3 step = mean_step(body_, 1);
  const float way = math::direction_degrees(step);
  int32_t clip = 3327;
  if (kmh_from(level(step, {}), rate_) > 5.0f && angle(way, motion_.facing) < 45.0f) {
    clip = one_of(motion_.clip, {1726, 1728}) ? 4273 : 4274;
    if (const int32_t part = holding_part(info_, clip, mirrored, 0); caught_.hand == (part == kRightHand ? kRightHand : kLeftHand)) caught_.clip = clip, caught_.mirrored = mirrored;
    asked_.spin = {.to = sum_of(motion_.facing, limited(math::turn(motion_.facing, way), -30.0f, 30.0f)), .frames = held_until(clip, 0)};
  }
  motion_.mirrored = mirrored;
  change_clip(clip, 0.2f);
  action_.touch = 0;
  release_.step = 1;
}

void ReleaseFrame::drops(std::optional<int32_t>& next) {
  if (release_.step == 1) {
    if (comes_now(held_until(motion_.clip, 0))) touches_ = true, caught_.leaves = true, release_.step = 2;
    return;
  }
  const Vec3& to = order_.move.target;
  const bool goes = (order_.release && order_.release->kick.command.power > 0.0f) || (level(to, {}) > 0.0f && level(to, motion_.position) > 0.0f);
  if (s_.clip_frames >= frame_of(info_.ends.at(motion_.clip).blend_out) || (goes && s_.clip_frames >= cancel(motion_.clip, 0))) next = kRunsWithBall;
}

// The kick of this frame, and whose the ball is then. 0x140A18810, 0x140A17B30
void ReleaseFrame::plays_ball() {
  const uint8_t part = info_.touches.at(motion_.clip, static_cast<size_t>(action_.touch)).part;
  action_.kick.direction = motion_.way;
  KickFrame(state_, traits_, s_, setting_)
      .plays_from_hands({.style = release_.style, .limb = motion_.mirrored ? anim::mirrored_part(part) : part, .in_play = s_.match.phase == 1, .to_foot = to_foot_}, action_.touch);
  if (to_foot_) return;   // the ball stays his, and nobody notes this touch
  state_.control = {.owner = action_.kind == kDropsBall ? s_.player : kNoPlayer, .touch_player = s_.player, .touch_frame = s_.match.frame + 1,
                    .touch_kind = action_.kind == kPunt ? kInTheAir : kOutOfHands};
}

}  // namespace pes::match
