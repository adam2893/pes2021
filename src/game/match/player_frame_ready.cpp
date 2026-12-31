// A goalkeeper gets ready for a shot: he hops into his stance in time with it and a little towards where he wants to stand, slides on to his side, and once the ball flies he starts towards it.
// Source: PES2021.exe 1.01.00, action 71 (PreSaving): 0x140745780 (may begin), 0x1407476C0 with 0x140744EC0 (begins), 0x1407457E0 (goes on).
// fidelity: behavioural, compared with a recorded shot of an opponent (docs/me/slice-c.md); when he gets ready is keeper_ready.h. Not included: the planting of his feet (0x1406F0380, ME-B2).
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/player_frame_save.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::turned;

constexpr int32_t kMoves = 2, kWatches = 3, kSkill = 18, kSlowsAside = 55;   // PlayerAction::kind; the name of 55 is a guess
constexpr int32_t kKeepsPlace = 63, kWaits = 17;                             // KeeperTask
constexpr int32_t kHops = 1886, kStartsAside = 1893, kStartsAsideNarrow = 1889;
constexpr int32_t kThrows = 2;                                               // SaveMemory::step
constexpr int32_t kPenaltySide = 1894, kPenaltyMiddle = 1895;                // movements in which he waits for a penalty
constexpr int32_t kBallWide = 2021, kBallComes = 2022, kUpAgain = 1970, kOtherSide = 1642;   // and what follows them, named by when he takes it
enum Way : int32_t { kHop = 0, kSlowHop = 1, kAside = 2, kSettles = 9, kAsideCrowded = 12, kPenaltyAside = 13, kPenaltyStays = 14 };   // step_clip()

constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
constexpr Vec3 mixed(const Vec3& a, const Vec3& b, float share) {
  return {a.x * (1.0f - share) + b.x * share, a.y * (1.0f - share) + b.y * share, a.z * (1.0f - share) + b.z * share};
}

}  // namespace

bool SaveFrame::begins_ready() const { return (action_.kind == kMoves || action_.kind == kWatches || action_.kind == kSlowsAside) && !holds_ball(); }

void SaveFrame::gets_ready(std::optional<int32_t>& next) {
  if (save_.step == 0) hops();
  else if (save_.step == kThrows) waits_thrown(next);
  else waits_for_shot(next);
  if (asked_.clip) motion_.clip = asked_.clip->clip, motion_.mirrored = asked_.clip->mirrored, motion_.play_speed = asked_.clip->speed;
  else if (asked_.clip_speed) motion_.play_speed = *asked_.clip_speed;
  if (next) asked_.ends_action(), asked_.hands = HandsOrder{};
  move_body(body_, motion_, asked_, false, performer_);
}

void SaveFrame::starts_ready(int32_t code, bool mirrored, float speed, float from) {
  save_.before = {.clip = step_clip(code), .code = code, .mirrored = mirrored};
  start_step(motion_.clip, speed, from);
}

// 0x1407476C0
void SaveFrame::hops() {
  const Vec3& place = motion_.position;
  const GoalFrame& goal = s_.match.pitch.goal;
  save_ = {.step = 1, .began = s_.match.frame, .touched = s_.match.touch_frame, .ended = save_.ended, .wanted = save_.wanted};

  const auto share_of = [&](float of_60, float share) { return static_cast<int32_t>(static_cast<float>(frames(of_60)) * share); };
  int32_t time = std::clamp(order_.shot_in + part_of_second(20), share_of(12.0f, 0.8f), share_of(34.0f, 1.2f));
  const int32_t code = order_.shot_in >= frames(38.0f) ? kSlowHop : kHop, clip = step_clip(code);
  save_.until = blend_out(clip);
  for (size_t n = 0; n < info_.cancels.of(clip).size(); ++n)
    if (const int32_t at = cancel(clip, n); std::abs(time - at) < std::abs(time - save_.until)) save_.until = at;
  save_.start.play_speed = static_cast<float>(save_.until) / static_cast<float>(time + 2);

  // His front: to what he looks at, and half the way back that keeps his near post at his side.
  float turn = math::turn(motion_.facing, to(order_.move.look_at));
  const bool mirrored = turn * clip_turn(clip, false) < 0.0f;
  turn -= clip_turn(clip, mirrored);
  const Vec3 post = turned(Vec3{sign(place.x) * goal.line, 0.0f, sign(place.z) * goal.half_width} - Vec3{place.x, 0.0f, place.z}, against(wrapped_sum(motion_.facing, turn)));
  if (post.z > 0.0f) turn += math::turn(post.x >= 0.0f ? 90.0f : 270.0f, math::direction_degrees(post)) * 0.5f;
  if (s_.match.staged || (s_.match.phase != 1 && s_.match.restart == kPenaltyRestart)) {
    const float aside = turned(order_.move.target - place, against(motion_.facing)).x;
    starts_ready(std::fabs(aside) > 0.5f ? kPenaltyAside : kPenaltyStays, aside < 0.0f, save_.start.play_speed);
  } else {
    starts_ready(code, mirrored, save_.start.play_speed);
  }
  asked_.spin = {.to = wrapped_sum(motion_.facing, turn), .frames = time};

  // How far he still gets: a good one comes closer to where he wants to be.
  const float skill = math::ramp_up(traits_.keeping.ability_22, 40.0f, 99.0f), kmh = s_.kmh;
  const Vec3 step = mean_step(body_, 1);
  float most = kmh > 13.5f ? 11.0f : kmh > 8.0f ? 8.0f : 5.0f;
  if (kmh_from(turned(step, against(motion_.facing)).z, rate_) < -5.0f) most = 0.0f, time /= 2;
  const float pace = std::min(kmh, most);
  Vec3 ends = slows_to(pace, time), target = order_.move.target;
  float gets = level(place, ends);
  const float wants = level(place, target), aside = std::fabs(math::turn(direction(place, target), direction(place, ends)));
  const auto towards = [&](float metres) { return place + scaled(math::unit(target - place), metres); };
  if (aside < 45.0f && kmh > 3.0f) {
    if (kmh > 4.0f && kmh < 8.0f) gets *= 8.0f / kmh;
    if (gets > wants) ends = mixed(ends, target, skill * 0.5f);
    else target = towards(gets);
  } else if (aside < 90.0f && kmh > 8.0f) {
    target = towards(std::min(wants, 1.0f) * 0.3f);
  } else if (kmh > 5.0f) {
    target = towards(std::min(wants, 1.0f) * 0.1f);
  } else {
    ends = target = place;
  }
  asked_.glide = BodyOrder::Glide{.to = mixed(ends, target, skill * 0.5f + 0.4f), .frames = time, .first = step, .last = scaled(math::unit(step), per_frame(pace, rate_))};
}

// 0x1407457E0
void SaveFrame::waits_for_shot(std::optional<int32_t>& next) {
  const Vec3& place = motion_.position;
  const float line = s_.match.pitch.goal.line;
  const Vec3 step = mean_step(body_, 1);
  const int32_t played = s_.clip_frames, code = save_.before.code, second = static_cast<int32_t>(rate_);
  const bool hopping = motion_.clip == kHops;
  const float runs = static_cast<float>(second) * step.x;
  const int32_t early = std::fabs((runs + runs) / 3.0f + place.x) > line ? second / 10 : 0;   // he is about to cross the line
  if (motion_.clip == kPenaltySide || motion_.clip == kPenaltyMiddle) {
    const auto throws = [&](int32_t clip, float speed) { asked_.clip = ClipStart{.clip = clip, .mirrored = motion_.mirrored != 0, .fade = 0.2f, .speed = speed}, save_.step = kThrows; };
    if (second / 10 + played >= save_.until && sign(place.z) == sign(s_.ball.point(0).position.z)) {
      int32_t crosses = 0;
      while (crosses < BallPath::kPoints - 1 && !(std::fabs(s_.ball.point(crosses).position.x) > line)) ++crosses;
      const Vec3& there = s_.ball.point(crosses).position;
      const bool reaches = crosses <= 4 * second / 5 || std::fabs(there.z) <= s_.match.pitch.goal.half_width - 1.0f || size_ * 1.5f <= std::fabs(there.y);
      asked_.ends_glide = true;
      return reaches ? throws(kBallComes, 1.3f) : throws(kBallWide, 1.0f);
    }
    if (played + early >= save_.until) return throws(kOtherSide, 1.0f);
  }
  if (played + early >= save_.until) {
    next = kWatches, action_.speed_class = s_.kmh >= 5.0f ? 2 : 0;
    return;
  }
  const int32_t reaction = state_.keepers[static_cast<size_t>(team_of(s_.player))].reaction;
  if (hopping && motion_.play_speed > 1.05f && static_cast<float>(reaction) / rate_ > static_cast<float>(save_.until - played) / rate_) asked_.clip_speed = motion_.play_speed - 0.05f;

  // An opponent near him is in a skill move: he may settle in his stance instead.
  bool settles = false;
  if (const int32_t owner = s_.match.ball_owner; on_pitch(owner)) {
    const float far = level(s_.players[static_cast<size_t>(owner)].position, place);
    settles = hopping && s_.players[static_cast<size_t>(owner)].action == kSkill && far >= 10.0f && far <= 15.0f && s_.kmh >= 5.0f;
  }
  if (state_.random[static_cast<size_t>(s_.player)].below(100) < s_.balance) settles = false;
  if (settles && played >= save_.until - second / 10) {
    starts_ready(kSettles, motion_.mirrored);
    save_.until = blend_out(save_.before.clip);
    return;
  }

  const int32_t since = s_.match.frame - s_.match.touch_frame;
  if (!save_.slides && hopping && played > second / 7 && order_.move.kind == kKeepsPlace && since > 1) {
    const Vec3 way = turned({turned(order_.move.target - place, against(motion_.facing)).x, 0.0f, 0.0f}, motion_.facing);
    if (const float far = math::length(way); far > 0.35f && far < 100.0f) {
      const int32_t quarter = second >> 2;
      Vec3 slides = scaled(math::unit(way), 0.02f * static_cast<float>(quarter));
      if (sign(slides.z) != sign(place.z)) slides.z *= 0.4f;
      asked_.glide = BodyOrder::Glide{.to = place + slides, .frames = quarter + 1, .first = step, .last = step};
      save_.slides = true;
    }
  }
  if (s_.match.touch_kind >= 1 && s_.match.touch_kind <= 5 && code <= kSlowHop) starts_aside(since, reaction);
}

// 0x140748390
void SaveFrame::waits_thrown(std::optional<int32_t>& next) {
  if (s_.clip_frames < blend_out(motion_.clip)) return;
  if (motion_.clip == kBallWide) asked_.clip = ClipStart{.clip = kUpAgain, .mirrored = motion_.mirrored != 0, .fade = 0.2f};
  else next = kWatches, action_.speed_class = 0;
}

// Where the ball goes, as far as he sees it already; else where he wants to be.
Vec3 SaveFrame::shot_goes(int32_t since, int32_t reaction, float quick) const {
  const int32_t played = s_.clip_frames, second = static_cast<int32_t>(rate_);
  const Vec3 wants = order_.move.kind == kWaits ? motion_.position : order_.move.target;
  const float tenth = rate_ / 10.0f, speed = asked_.clip_speed.value_or(motion_.play_speed);
  float needs = (tenth + tenth) * (1.0f - quick) + (1.0f - (1.0f - quick)) * tenth;
  if (static_cast<float>(played) + (60.0f / rate_ * speed + 0.5f) >= static_cast<float>(save_.until)) needs = rate_ / 15.0f;
  if (save_.touched == s_.match.touch_frame || static_cast<float>(since) < needs) return wants;

  const float far = s_.kept.metres(s_.player);
  const int32_t sure = traits_.keeping.sure;
  const float looks = rate_ * (sure >= 90 ? 0.16f : sure >= 80 ? 0.15f : sure >= 70 ? 0.13f : 0.12f), near = far <= 10.0f ? 1.0f : far < 22.0f ? (far - 22.0f) / -12.0f : 0.0f;
  const bool reacts = reaction <= static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(looks + 0.5f)) * near);
  const bool sees = far < quick * 3.0f + 17.0f && static_cast<float>(played) >= static_cast<float>(save_.until - 1) - save_.start.play_speed;
  if (!reacts && !sees) return wants;
  Vec3 at;
  for (int32_t n = 1; n < 8; ++n) {
    at = s_.ball.point(n * (second >> 2)).position;
    if (at.y < 3.0f && angle(to(at), motion_.facing) > 22.5f) break;
  }
  return std::fabs(at.z) > s_.match.pitch.goal.half_width ? order_.move.target : at;
}

void SaveFrame::starts_aside(int32_t since, int32_t reaction) {
  constexpr float kNear = 1.4f;
  int32_t ability = traits_.keeping.quick;
  if (ability >= 40 && ability <= 90) ability = (ability - 40) * 2 / 3 + 57;
  const float quick = math::ramp_up(static_cast<float>(ability), 40.0f, 99.0f);
  const Vec3 goes = turned(shot_goes(since, reaction, quick) - motion_.position, against(motion_.facing));
  const float way = math::turn(0.0f, math::direction_degrees(goes)), far = std::fabs(way);
  if (std::fabs(goes.z) > 0.5f && far > 157.5f) {
    save_.until = 0;
    return;
  }
  if (!(std::fabs(goes.x) > 0.5f && far >= 22.5f)) return;

  bool crowded = on_pitch(nearest_opponent(s_, motion_.facing, kNear, -45.0f, 45.0f, true));
  float nearest = kNear * kNear;
  int32_t mate = -1;
  for (int32_t p = 11 * team_of(s_.player), last = p + 11; p < last; ++p) {
    if (p == s_.player || state_.bodies[static_cast<size_t>(p)].now.clip < 0) continue;
    if (const float his = level_squared(motion_.position, s_.players[static_cast<size_t>(p)].position); his < nearest) nearest = his, mate = p;
  }
  crowded |= mate >= 0 && angle(motion_.facing, to(s_.players[static_cast<size_t>(mate)].position)) < 45.0f;

  const int32_t code = crowded ? kAsideCrowded : kAside + save_.before.code, clip = step_clip(code), whole = blend_out(clip);
  const float speed = crowded ? asked_.clip_speed.value_or(motion_.play_speed) : quick * 0.7f + 0.7f;
  const int32_t rest = std::max(blend_out(save_.before.clip) - s_.clip_frames, part_of_second(5));   // of the hop; the new one ends no later
  starts_ready(code, way < 0.0f, speed, static_cast<float>(whole - rest) / rate_);
  save_.until = whole;
  asked_.ends_glide = true;
  if (clip != kStartsAside && clip != kStartsAsideNarrow) return;

  const int32_t time = static_cast<int32_t>(static_cast<float>(rest) / speed);
  const Vec3 clips = turned(whole_way(setting_.animation, clip, way < 0.0f, size_), motion_.facing);
  Vec3 push = scaled(clips, 1.0f / static_cast<float>(whole) * 3.0f * static_cast<float>(time) * (quick * 0.4f + 0.6f));
  if (std::fabs(motion_.position.x + push.x) > s_.match.pitch.goal.line - 0.6f) {   // not into the goal
    const Vec3 own = turned(push, against(motion_.facing));
    push = turned(own, math::wrapped_degrees(motion_.facing - 20.0f * sign(math::turn(0.0f, math::direction_degrees(own)))));
  }
  const Vec3 step = mean_step(body_, 1);
  asked_.glide = BodyOrder::Glide{.to = motion_.position + push, .frames = time + 1, .first = step, .last = scaled(math::unit(step), per_frame(5.0f, rate_))};
}

}  // namespace pes::match
