// A goalkeeper gets up again without the ball, or stays down when it runs out of play.
// Source: PES2021.exe 1.01.00, 0x140761890 with 0x140752F50; for the ball that runs out 0x1407516E0, 0x14074C930, 0x14074C6F0 and 0x14074CD60, called by 0x140757FB0.
#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_lines.h"
#include "match/player_frame_save.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

using math::turned;

constexpr float kFar = 6.25f;                 // square metres
constexpr float kLine = 0.2f;                 // metres that he stays inside the goal line
constexpr float kBall = 0.10868593f;          // its radius; the original's rules here have twice and three times that as numbers of their own
constexpr float kTwoBalls = 0.21737187f, kThreeBalls = 0.3260578f;
constexpr int32_t kNever = 249, kAtPost = 390;
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }

}  // namespace

// Whether the ball meets a post or the bar in so many frames. 0x14074C6F0
bool SaveFrame::ball_meets_frame(int32_t frames) const {
  const GoalFrame& goal = s_.match.pitch.goal;
  const int32_t last = std::min(frames + 1, static_cast<int32_t>(rate_));
  const float over = goal.height + goal.bar_thickness + kTwoBalls, under = goal.height - goal.bar_thickness - kTwoBalls, beside = goal.post_thickness + kTwoBalls;
  for (int32_t n = 0; n < last; ++n) {
    const Vec3 &from = s_.ball.point(n).position, &to = s_.ball.point(n + 1).position;
    if (from.y > over && to.y > over) continue;
    const Vec3 post{std::copysign(goal.line, from.x), 0.0f, std::copysign(goal.half_width, from.z)};
    if (const auto closest = foot_on(from, to, post); closest && closest->y >= 0.0f && square(beside) > level_squared(*closest, post)) return true;
    if (goal.post_thickness + goal.half_width + kTwoBalls > std::fabs(from.z) && std::fabs(from.x) > goal.line - kThreeBalls && (from.y > under || to.y > under)) return true;
  }
  return false;
}

// 0x1407516E0
int32_t SaveFrame::ball_leaves_in() const {
  const PitchMeasures& pitch = s_.match.pitch;
  if (s_.match.ball_dead) return 0;
  const int32_t sees = std::min(opponent_time(), static_cast<int32_t>(rate_));
  for (int32_t n = 0; n < sees; ++n)
    if (const Vec3& ball = s_.ball.point(n).position; std::fabs(ball.x) - pitch.goal.line > kBall || std::fabs(ball.z) - pitch.half_width > kBall) return n;
  return kNever;
}

// 0x14074C930
bool SaveFrame::may_watch(int32_t leaves_in) const {
  if (leaves_in >= static_cast<int32_t>(rate_) || ball_meets_frame(leaves_in)) return false;
  for (int32_t n = 0; n < leaves_in; n += 2)
    if (const Vec3& ball = s_.ball.point(n).position; level(motion_.position, ball) < 2.0f && s_.match.pitch.goal.height + kThreeBalls > ball.y) return false;
  return true;
}

// 0x14074CD60. The original keeps the last shot by itself (0x1404B1010) and looks through ten touches; here both have to be among the last eight.
bool SaveFrame::goes_beside(int32_t leaves_in) const {
  constexpr int32_t kShot = 5;   // MoveMatch::touch_kind
  constexpr float kThreeRadii = 0.3260578f;
  const auto& touches = state_.history.touches;
  const GoalFrame& goal = s_.match.pitch.goal;
  const Vec3& there = s_.ball.point(leaves_in).position;
  const auto shot = std::ranges::find(touches, kShot, &BallHistory::Touch::kind);
  const int32_t last = s_.match.touch_player;
  const bool turned_aside = shot != touches.end() && is_player(shot->player) && is_player(last) && side_of(last) != side_of(shot->player) && s_.match.goalkeepers[static_cast<size_t>(side_of(last))] == last;
  if (turned_aside && (goal.half_width + kThreeRadii < std::fabs(there.z) || goal.height + kThreeRadii < std::fabs(there.y))) return true;
  return std::ranges::any_of(touches, [&](const BallHistory::Touch& t) { return t.kind == kShot && t.restart == kPenaltyRestart && rate_ * 3.0f > static_cast<float>(s_.match.frame - t.frame); });
}

// Part of 0x140757FB0
// shortcut: the state does not tell what the referee gives, neither a goal (then a penalty's ball counts as any other) nor a corner (then he leaves only a ball that he has touched last); add them with the rules (slice E).
SaveFrame::BallOut SaveFrame::ball_runs_out() const {
  constexpr int32_t kSpins = 14;   // a touch that counts for nothing here
  const int32_t in = ball_leaves_in();
  const auto& touches = state_.history.touches;
  const auto played = std::ranges::find_if(touches, [](const BallHistory::Touch& t) { return t.kind != 0 && t.kind != kSpins; });
  if (in > static_cast<int32_t>(rate_) / 2 || !may_watch(in) || (played != touches.end() ? *played : touches[0]).restart == kPenaltyRestart) return {};
  return {.leaves = true, .calm = motion_.clip != 1550 && !goes_beside(in)};
}

// 0x140752F50
bool SaveFrame::slides_backwards() const {
  return save_.wanted.reach == 0 && !save_.close && save_.wanted.depth < 2 && action_.kind != static_cast<int32_t>(SaveKind::blocks) &&
         angle(math::direction_degrees(mean_step(body_, 1)), motion_.facing) > 120.0f && s_.kmh > 2.5f;
}

// The ball has gone out beside the goal: he ends up at the post, if his movement has brought him there.
bool SaveFrame::rests_at_post(const Vec3& post, bool left) {
  const auto to_post = [&](const Vec3& way) { return post - turned(way, motion_.facing); };
  const int32_t frames = frame_of(info_.touches.at(kAtPost).frame) / 3;
  if (!(level(to_post(ball_from_start(setting_.animation, kAtPost, left, 0, size_)), motion_.position) < 0.2f) || opponent_time() <= static_cast<int32_t>(rate_) || frames <= 0) return false;
  asked_.clip = ClipStart{.clip = kAtPost, .mirrored = left, .fade = 0.2f};
  asked_.glide = BodyOrder::Glide{.to = to_post(ball_from_body(setting_.animation, kAtPost, left, 0, size_)), .frames = frames, .first = mean_step(body_, 1), .settle = frames_of(6.0f, rate_)};
  asked_.spin = {.to = motion_.facing, .frames = frames};
  save_.step = 6;
  return true;
}

// The row of the movements of one who watches the ball run out. `slides`: km/h that he keeps.
// shortcut: in a penalty shoot-out he shows every second time how he feels about it (rows 1738 to 1741 and 1791 to 1800); add it with the shoot-out (slice E). The number is drawn.
int32_t SaveFrame::stays_down(const Vec3& post, bool left, float& slides) {
  MatchRandom& random = state_.random[static_cast<size_t>(s_.player)];
  const SaveClass& done = save_.wanted;
  const int32_t clip = motion_.clip;
  const float kmh = std::min(16.0f, s_.kmh);
  const bool far = (done.reach >= 4 && done.height <= 6) || (done.reach == 3 && done.height == 2 && kmh > 5.0f);
  if (far) slides = kmh;
  int32_t manner = random.below(100) % 3;
  if (!save_.long_dive) manner = 0;
  else if (far) manner = random.either_way(2) == 0 && !save_.late ? 1 : 2;

  const float goes = math::direction_degrees(mean_step(body_, 1)), across = angle(motion_.facing, goes), way = to(post), metres = level(motion_.position, post);
  const auto towards_post = [&](float from) { return (angle(from, way) < 60.0f && metres < 2.0f) || (angle(from, way) < 90.0f && metres < 1.0f); };
  if (manner == 1 && (towards_post(motion_.facing) || across > 60.0f || within(clip, 1336, 1339) || within(clip, 1503, 1508) || !far)) manner = 0;
  if (manner == 2 && (towards_post(goes) || across < 60.0f || s_.kmh <= 5.0f)) manner = 0;
  int32_t row = 1732;
  if (manner == 1) {
    row = 1742;
    if (far) slides = std::max(5.0f, slides);
  } else if (manner == 2) {
    row = far && across >= 30.0f && s_.match.frame % 2 != 0 && within(done.reach, 3, 4) && done.height <= 2 && done.depth <= 1 && !save_.no_time ? 1744 : 1736;
  } else if (done.reach <= 3 && done.depth == 1 && done.height <= 6 && random.below(10) <= 1) {
    row = 1734;
  }
  if (within(clip, 1604, 1606)) row = 1746;
  random.below(10000);
  return row + left;
}

void SaveFrame::gets_up_without_ball(int32_t end, const BallOut& out) {
  const PitchMeasures& pitch = s_.match.pitch;
  const anim::ClipChoices& choices = setting_.animation.choices;
  const Vec3 &at = motion_.position, &target = order_.move.target;
  const int32_t before = motion_.clip, second = static_cast<int32_t>(rate_);
  const SaveClass& done = save_.wanted;

  // Where he turns to: where he is sent, or the ball; not past the post, and hardly away from the pitch when the ball leaves it.
  const float away = level_squared(at, target), looks = to(order_.move.look_at);
  bool goes = (square(target.x) + square(target.z) >= kFar && away >= kFar && !out.leaves) || (order_.move.kind == 62 && away > 2.25f);
  Vec3 goal = goes ? target : s_.ball.point(static_cast<int32_t>(rate_ * 0.1f + 0.5f)).position;
  const float inside = pitch.goal.line - kLine;
  if (std::fabs(at.x) > inside && std::fabs(at.z) > pitch.goal.half_width) goal = {0.0f, 0.0f, at.z};
  float way = to(goal);
  if (goes && opponent_time() < second && angle(looks, way) > 120.0f) goes = false;
  if (out.leaves || out.calm) {
    const float inwards = direction(at, {0.0f, 0.0f, at.z});
    if (const float over = angle(way, inwards) - 45.0f; over > 0.0f) way = turned_towards(way, inwards, over);
  }
  float by = turn_between(motion_.facing, way);
  if (std::fabs(by) > 150.0f && !same_side(by, turn_between(motion_.facing, s_.kept.to_ball(s_.player)))) {  // on the side of the ball
    way = math::wrapped_degrees(motion_.facing - by);
    by = turn_between(motion_.facing, way);
  }

  const float seen = angle(motion_.facing, looks);
  const auto others = std::span(s_.players).subspan(team_of(s_.player) == 0 ? 11 : 0, 11);
  const bool shot = std::ranges::any_of(others, [](const MoveNeighbour& p) { return p.action == kShot; });
  const bool to_the_side = std::fabs(by) >= 40.0f && std::fabs(by) <= 140.0f && !out.leaves && (seen < 50.0f || (shot && seen < 80.0f));
  const bool left = head_to_left();
  const Vec3 post{std::copysign(pitch.goal.line, at.x), 0.0f, std::copysign(pitch.goal.half_width, at.z)};
  float slides = 5.0f;
  int32_t row = 0;
  if (end <= 1) {
    const bool far = done.reach >= 4 && !(end == 0 && (save_.from_ground || one_of(before, {1335, 1503, 1504, 1505})));
    row = far ? 1718 + left + 4 * goes : 1724 + left + 2 * goes;
    if (end == 0 && !save_.from_ground) {
      if (out.calm) {
        if (rests_at_post(post, left)) return;
        row = stays_down(post, left, slides);
      } else if (goes && to_the_side && (!far || (done.height <= 1 && done.reach <= 4))) {
        row = 1728 + left;
      }
    }
  } else {
    const bool side = motion_.mirrored != one_of(before, {1454, 1458, 1537});
    if (out.calm) row = side + (slides_backwards() ? 1773 : state_.random[static_cast<size_t>(s_.player)].below(100) % 2 != 0 ? 1769 : 1767);
    else row = to_the_side ? (away > 16.0f ? 1761 : 1764) : 1759 + side + 12 * goes;
  }
  int32_t column = closest_column(choices, row, by);
  if (column == 4 && (within(row, 1724, 1725) || within(row, 1718, 1719)) && opponent_time() <= second) column = closest_column(choices, row, 0.0f);
  const anim::Choice next = choices.at(row, column);

  const bool stops_at_once = next.clip == 1966 || within(next.clip, 1968, 1975);
  const bool slow = stops_at_once || out.calm || one_of(next.clip, {392, 393, 2009}) || one_of(before, {1464, 1683, 1684, 3729}) || save_.out_of_run ||
                    angle(motion_.facing, motion_.body_facing) > 15.0f;
  const float fade = (next.clip == 392 ? 32.0f : slow ? 16.0f : 8.0f) / rate_;
  const bool stands = stops_at_once || within(before, 1705, 1706) || before == 1708;
  if (stands) slides = 0.0f;
  save_.later = (next.clip == 2007 && s_.kmh < 2.5f) || next.clip == 3729 || before == 1645 ? 0.3f : 0.0f;
  save_.waits = part_of_second(slow ? 6 : 10);
  save_.step = 6;
  asked_.clip = ClipStart{.clip = next.clip, .mirrored = next.mirrored, .fade = fade, .speed = 0.1f, .from = save_.later};
  asked_.clip_speed = 0.1f;

  if (s_.kmh >= 5.0f) {
    const int32_t frames = frames_of(stands ? 6.0f : 12.0f, rate_);
    const Vec3 step = mean_step(body_, 1);
    Vec3 ends = slows_to(slides, frames);
    if (const float over = std::fabs(ends.x) - inside; over > 0.0f) ends.x -= std::copysign(std::min(over, 0.2f), ends.x);
    asked_.glide = BodyOrder::Glide{.to = ends, .frames = frames, .first = step, .last = scaled(math::unit(step), per_frame(slides, rate_)), .settle = frames_of(6.0f, rate_)};
  }
  save_.turn_frames = 0;
  if (out.leaves) return;
  const auto cancels = info_.cancels.of(next.clip);
  const int32_t last = !cancels.empty() && cancel(next.clip, cancels.size() - 1) != 0 ? cancel(next.clip, cancels.size() - 1) : blend_out(next.clip);
  const float own = clip_turn(next.clip, next.mirrored);
  const bool turns = frame_of(info_.turns.at(next.clip).to) > 0 && std::fabs(own) > 20.0f;
  save_.turn_to = limited(turn_between(turns ? wrapped_sum(motion_.facing, own) : motion_.facing, way), -45.0f, 45.0f) + motion_.facing;
  save_.turn_frames = turns ? 5 * last / 8 : last;
}

}  // namespace pes::match
