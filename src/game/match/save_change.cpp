#include "match/save_change.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/kick_motion.h"
#include "match/pitch_view.h"
#include "match/player_move_rules.h"
#include "match/save_choice.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

using math::length, math::turned;

constexpr int32_t kPlayedAsShot = 5, kLastKind = 6;   // MoveMatch::touch_kind. Meaning of the second not established
constexpr float kFade = 0.2f;
constexpr float kThreeBalls = 0.3260578f;             // its radius, as the original has it here
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }

class Changer {
 public:
  explicit Changer(const ChangeSituation& situation)
      : c_(situation), s_(situation.around), p_(situation.motion), save_(situation.save), info_(s_.animation.info), rate_(s_.match.rate), whole_(static_cast<int32_t>(rate_)),
        left_(save_.began + save_.start.whole - s_.match.frame) {}

  SaveChange aims_anew() const;
  SaveChange scoops_anew() const;
  SaveChange saves_again(bool after_touch, MatchRandom& random) const;
  bool pulls_out() const;
  SaveChange pulled_out(MatchRandom& random) const;

 private:
  // Of aims_anew().
  struct Aim {
    int32_t frames = 0;        // until he means to have the ball
    int32_t until_kick = 0;    // until the one at the ball touches it
    bool kicked = false;       // he just has, or has no touch before him
    bool far = false;          // the touch comes long before the save
  };
  std::optional<Aim> aim() const;
  float paced(int32_t frames) const;
  std::optional<BodyOrder::Glide> way_to(const Aim& aim, int32_t clip, bool mirrored, bool sideways, bool keeps_glide) const;
  // Of saves_again().
  SaveChange turns_after_ball(bool after_touch) const;
  SaveChange goes_with_push() const;
  SaveChange rolls_after_ball() const;
  bool has_to_save_again(bool in_goal, MatchRandom& random) const;
  bool another_touched() const;

  const Vec3& ball_in(int32_t frames) const { return s_.ball.point(frames).position; }
  float to(const Vec3& place) const { return direction(p_.position, place); }
  Vec3 of_body(const Vec3& place) const { return turned(place - p_.position, against(p_.facing)); }
  float kmh(const Vec3& step) const { return kmh_from(length(step), rate_); }
  // Of pulls_out(). Movements at a high ball: he jumps for it, or he has it and comes down again, in two ways.
  enum class High { no, jumps, has_it, has_it_aside };
  High high() const;
  bool runs_together(int32_t other, int32_t frames, float apart_squared) const;
  bool upright() const { return c_.size * 0.4f <= c_.head.y - p_.position.y; }

  const ChangeSituation& c_;
  const MoveSituation& s_;
  const PlayerMovement& p_;
  const SaveMemory& save_;
  const anim::MotionInfo& info_;
  const float rate_;
  const int32_t whole_, left_;   // match frames of a second; until his hands are to be at the ball
};

std::optional<Changer::Aim> Changer::aim() const {
  const ChangeSituation::AtBall& other = c_.at_ball;
  if (!(c_.kind == SaveKind::blocks || (c_.kind == SaveKind::catches && save_.wanted.depth >= 2)) || !on_pitch(other.player)) return {};
  Aim a{.frames = std::min(left_, whole_ / 4), .until_kick = whole_};
  if (s_.match.touch_kind != kPlayedAsShot) {
    if (other.touch <= 0) {
      if (angle(other.to_keeper, other.body_facing) <= 30.0f || s_.match.touch_kind != kLastKind) return {};
      a.kicked = true;
    } else {
      const int32_t rest = other.touch - other.frame;
      a.until_kick = std::max(0, rest);
      a.far = s_.match.touch_kind == kLastKind && a.frames > rest + whole_ / 4;
      a.kicked = other.frame + whole_ / 10 > other.touch;
    }
  }
  if (c_.kind == SaveKind::blocks) {   // not before the ball is nearest to him
    int32_t nearest = 0;
    for (int32_t n = 1; n < whole_ / 3; ++n)
      if (level(ball_in(nearest), p_.position) > level(ball_in(n), p_.position)) nearest = n;
    a.frames = std::max(a.frames, std::max(nearest, 2));
  }
  a.frames = std::max(a.frames, static_cast<int32_t>(rate_ * 0.1f + 0.5f));
  return a;
}

// The movement goes faster or slower, for the ball to be where he meant to have it.
float Changer::paced(int32_t frames) const {
  int32_t nearest = 1;
  for (int32_t n = 2; n < 20; ++n)
    if (level(save_.meets, ball_in(nearest)) > level(save_.meets, ball_in(n))) nearest = n;
  return (limited(static_cast<float>(frames) / static_cast<float>(nearest), 0.8f, 1.2f) + p_.play_speed) * 0.5f;
}

// 0x1407682E0
SaveChange Changer::aims_anew() const {
  constexpr int32_t kTurnsRound = 1348;   // and one for a higher ball
  constexpr float kLate = 120.0f;
  SaveChange change;
  const std::optional<Aim> found = aim();
  if (!found) return change;
  const Aim& a = *found;
  const bool blocks = c_.kind == SaveKind::blocks;
  const Vec3& ball = ball_in(a.frames);
  if (!a.kicked && blocks) change.clip_speed = paced(a.frames);

  const int32_t clip = p_.clip, height = save_.wanted.height, meant = save_height(save_.meets.y, c_.size);
  int32_t high = save_height(ball.y, c_.size);
  const Vec3 there = of_body(ball);
  const float aside = std::fabs(there.x), aside_meant = std::fabs(of_body(save_.meets).x), half = c_.size * 0.5f;
  if (a.kicked && high == 0 && there.z > 2.0f && a.until_kick > whole_ / 10) high = 4;

  if (save_.aimed_anew && blocks) {
    const float goes = math::direction_degrees(turned(step_at_touch(s_.animation, clip, p_.mirrored, 0, 1.0f, c_.size, rate_), p_.facing));
    if (a.kicked || !(aside > 0.2f) || !within(save_.wanted.reach, 1, 3) || one_of(clip, {kTurnsRound, kTurnsRound + 1}) || !(angle(goes, to(ball)) > kLate)) return change;
    change.clip = ClipStart{.clip = kTurnsRound + (high > 4), .mirrored = !p_.mirrored, .fade = kFade, .speed = c_.play_speed, .from = c_.seconds};
    change.ends_glide = true;
    return change;
  }
  if (one_of(clip, {1319, 1320})) {
    if (!a.far && a.until_kick >= whole_ / 8 && half >= aside && half >= aside_meant) return change;
  } else if (s_.match.touch_kind != kPlayedAsShot || (std::abs(high - meant) < 2 && half + aside_meant > aside)) {
    return change;
  }

  // Movements of one kind each, from the lowest ball to the highest. The names are guesses from their use.
  enum Kind { kSpreads, kToSide, kAtBody, kForward, kFeetFirst, kFurther };
  static constexpr std::array<std::array<int16_t, 4>, 6> kClips{{{1312, 1312, 1313, 1314}, {1329, 1329, 1330, 1331}, {1326, 1326, 1327, 1328}, {1335, 1336, 1338, 1339}, {1315, 1315, 1316, 1317}, {1332, 1332, 1333, 1334}}};
  size_t kind = kSpreads;
  bool sideways = false, keeps_glide = false;
  if (one_of(clip, {1312, 1313, 1314, 1381})) {
    kind = kAtBody;
  } else if (one_of(clip, {1319, 1320, 1323})) {
    sideways = true;
    kind = c_.size <= aside ? kToSide : kAtBody;
    if (a.kicked) kind = a.far && c_.size * 0.2f > aside ? kFeetFirst : kToSide;
  } else if (within(clip, 1326, 1328)) {
    keeps_glide = half + aside_meant > aside;
    kind = keeps_glide ? kAtBody : kToSide;
  } else if (within(clip, 1329, 1331)) {
    keeps_glide = half + aside_meant > aside;
    kind = keeps_glide ? kToSide : kFurther;
  } else if (one_of(clip, {1335, 1336, 1338, 1339})) {
    kind = kForward, keeps_glide = true;
  } else {
    return change;
  }
  size_t step = high <= 1 ? 0 : high <= 2 ? 1 : 2;
  if (!a.kicked || height != 0) {
    // The original counts the lower limit without a sign: below 2 it is no limit but sends him to the lowest movement.
    const int32_t near = high > height + 2 ? height + 2 : height < 2 ? 0 : std::max(high, height - 2);
    step = near <= 1 ? 0 : near <= 2 ? 1 : near <= 4 ? 2 : 3;
  }
  const int32_t next = kClips[kind][step];
  if (next == clip || s_.clip_frames > static_cast<int32_t>(rate_ * (sideways ? 0.4f : 0.3f) + 0.5f)) return change;
  const bool mirrored = sideways && clip != 1319 ? there.x <= 0.0f : p_.mirrored;
  change.clip = ClipStart{.clip = next, .mirrored = mirrored, .fade = kind == kFurther ? 0.3f : kFade, .speed = c_.play_speed, .from = next == 1335 ? c_.seconds + 0.1f : c_.seconds};
  change.aimed_anew = true;
  change.glide = way_to(a, next, mirrored, sideways, keeps_glide);
  return change;
}

// Where the new movement takes him, and how fast he leaves it.
std::optional<BodyOrder::Glide> Changer::way_to(const Aim& a, int32_t clip, bool mirrored, bool sideways, bool keeps_glide) const {
  if (keeps_glide) return {};
  const Vec3 own = c_.last_step;
  Vec3 after = scaled(math::unit(own), per_frame(11.0f, rate_));
  float fast = length(after);
  const Vec3 leaves = turned(scaled(scaled(step_at_touch(s_.animation, clip, mirrored, 0, 1.0f, c_.size, rate_), 1.2f), c_.play_speed), p_.facing);
  if (const float its = length(leaves); its > fast) after = scaled(math::unit(after), its), fast = its;
  if (length(own) > fast) after = own;
  if (const float speed = kmh(after); speed > 16.0f) after = scaled(after, 16.0f / speed);
  if (sideways) after = turned(after, math::wrapped_degrees(limited(math::turn(math::direction_degrees(after), math::direction_degrees(leaves)), -30.0f, 30.0f)));

  const Vec3& ball = ball_in(std::min(a.frames, a.until_kick));
  Vec3 miss = turned({ball.x - save_.start.hands.x, 0.0f, ball.z - save_.start.hands.z}, against(p_.facing));
  if (sideways) {
    if (clip == 1315) miss.x += mirrored ? 0.4f : -0.4f;
    if (clip == 1329) miss.x += mirrored ? -0.4f : 0.4f;
  }
  const float ahead = sideways ? 0.3f : 0.2f;
  miss = turned({limited(miss.x, -0.5f, 0.5f), miss.y, limited(miss.z, -ahead, ahead)}, p_.facing);
  Vec3 place = save_.start.place + miss;
  if (a.until_kick > 0 && a.frames >= a.until_kick) {
    const float way = turned_towards(math::direction_degrees(c_.recent_step), to(place), 30.0f), metres = level(p_.position, place);
    Vec3 by;
    go(by, way, metres);
    place = by + p_.position;
  }
  const auto n = static_cast<float>(a.frames);
  const Vec3 far = place - p_.position, step{far.x / n, far.y / n, far.z / n};
  if (const float speed = kmh(step), most = sideways ? 16.0f : 28.0f; speed > most) place = scaled(scaled(step, most / speed), n) + p_.position;
  return BodyOrder::Glide{.to = place, .frames = a.frames, .first = scaled(after + c_.recent_step, 0.5f), .last = after};
}

// 0x140766190. A ball that he scoops, and that another player has just touched.
SaveChange Changer::scoops_anew() const {
  SaveChange change;
  const MoveMatch& match = s_.match;
  if (c_.kind != SaveKind::scoops_out) return change;
  if (match.touch_frame <= save_.touched || match.touch_frame <= save_.began || std::abs(match.frame - match.touch_frame) >= 2 || match.touch_player == s_.player) return change;
  const int32_t n = std::max(1, left_);
  const Vec3& ball = ball_in(n);
  if (!(length(ball - save_.meets) > 0.15f)) return change;
  if (angle(direction(save_.meets, ball), direction(save_.meets, ball_in(n + 2))) < 45.0f) change.clip_speed = (0.85f - p_.play_speed) / static_cast<float>(n) + p_.play_speed;
  const auto cancels = info_.cancels.of(p_.clip);
  const int32_t first = cancels.empty() ? 0 : anim::match_frames(cancels.front().frame, 1.0f, rate_), out = anim::match_frames(info_.ends.at(p_.clip).blend_out, 1.0f, rate_);
  const int32_t until = first != 0 ? first - 2 : out != 0 ? out - 2 : 0;
  change.lift = LiftOrder{.height = limited(ball.y - save_.meets.y, -0.1f, 0.13f), .until = until - s_.clip_frames, .top = n};
  return change;
}

// Another player has touched the ball since, and it stays in play for a second. 0x140754F90
bool Changer::another_touched() const {
  const MoveMatch& match = s_.match;
  if (c_.kind == SaveKind::blocks || match.touch_player == s_.player) return false;
  for (int32_t n = 0; n < whole_; ++n)
    if (std::fabs(ball_in(n).x) - match.pitch.goal.line > 0.10868593f) return false;
  return match.touch_frame >= save_.touched && match.touch_frame + (match.touch_frame == save_.touched ? 1 : 0) >= save_.began;
}

// The ball is past him or beside him already: he turns after it at once.
SaveChange Changer::turns_after_ball(bool after_touch) const {
  constexpr int32_t kBackwards = 2012, kRound = 1823, kAside = 1830, kUpAgain = 1970;
  SaveChange change;
  const MoveMatch& match = s_.match;
  const GoalFrame& goal = match.pitch.goal;
  const SaveClass& wanted = save_.wanted;
  const bool blocks = c_.kind == SaveKind::blocks, at_body = !save_.from_ground && wanted.height < 2 && wanted.reach == 0;
  const float now = c_.seconds;
  int32_t clip = anim::kNoClip;
  bool mirrored = p_.mirrored;

  const bool stands = now > 0.03f && now <= 0.14f && !save_.from_ground && s_.kmh < 5.0f && wanted.reach <= 2 && save_.late_block;
  const Vec3 &ball = ball_in(0), &later = ball_in(whole_ / 4);
  if (kmh_from(length(s_.ball.step(0, rate_)), rate_) >= 50.0f && (stands || (blocks && wanted.reach == 0 && wanted.depth <= 1)) && now < 0.4f) {
    const Vec3& there = ball_in(std::max(0, save_.began + save_.start.touch - match.frame));
    if (angle(p_.facing, to(there)) > 135.0f && level(p_.position, there) > 1.0f && ball.y > goal.height * 0.5f) {
      const float under_bar = goal.height - 0.3f;
      if (after_touch || (later.y > under_bar && std::fabs(later.x) > goal.line && wanted.height >= 8 && save_.meets.y > under_bar)) clip = kBackwards;
    }
  }
  const bool misses = left_ > 0 && match.touch_kind != kPlayedAsShot;
  const float miss = length(ball_in(left_) - save_.start.hands);
  if (upright() && now > 0.03f && now <= 0.15f && at_body && !blocks && wanted.depth >= 2 && s_.kmh >= 16.0f) {
    const float by = math::turn(p_.facing, to(later));
    if (angle(math::direction_degrees(s_.ball.velocity), math::direction_degrees(c_.last_step)) > 45.0f && std::fabs(by) > 60.0f) {
      mirrored = by < 0.0f;
      if (misses && miss > 0.11f) clip = miss > 0.3f ? kRound : kAside;
    }
  }
  if (now > 0.25f && now <= 0.35f && at_body && blocks && wanted.depth >= 2 && s_.kmh >= 16.0f && misses && miss > 2.0f) clip = kUpAgain;
  if (clip == anim::kNoClip) return change;
  change.clip = ClipStart{.clip = clip, .mirrored = mirrored, .fade = kFade, .from = now};
  change.ends_lift = change.ends_glide = change.hurries = change.saves_again = true;
  if (clip == kRound) {
    const bool left = static_cast<float>(info_.turns.at(clip).angle) * (mirrored ? -1.0f : 1.0f) < 0.0f;
    change.spin = {.to = wrapped_sum(p_.facing, left ? -90.0f : 90.0f), .frames = anim::match_frames(info_.ends.at(clip).blend_out, 1.0f, rate_)};
  } else {
    change.ends_spin = true;
  }
  return change;
}

// Somebody has run into him while he has the ball in the air.
SaveChange Changer::goes_with_push() const {
  constexpr int32_t kBack = 1701, kLeft = 1702, kRight = 1704, kStumbles = 2050;
  SaveChange change;
  const int32_t clip = p_.clip, reach = save_.wanted.reach;
  const bool jumps = one_of(clip, {1361, 1362, 1374, 1375}) || (save_.wanted.height >= 8 && reach <= 2);
  if (c_.kind != SaveKind::catches || save_.hurries || !jumps || !c_.holds || !(c_.touch + 0.1f > c_.seconds)) return change;
  if (!on_pitch(c_.contact.other) || std::abs(c_.contact.frame - s_.match.frame) >= whole_) return change;
  const Vec3 moved = turned(c_.pelvis_moved, against(p_.facing));
  int32_t next = kBack;
  if (angle(math::direction_degrees(moved), 180.0f) < 50.0f || one_of(clip, {1374, 1375})) next = moved.x > 0.0f ? kRight : kLeft;
  const float far = length(c_.pelvis_moved), line = s_.match.pitch.goal.line, along = std::fabs(p_.position.x);
  float from = 0;
  if (!(far > 0.045f) || line - 2.0f <= along || reach != 0) {
    if (!(far > 0.001f) || !(line - 0.5f > along)) return change;
    const float apart = level(p_.position, s_.players[static_cast<size_t>(c_.contact.other)].position);
    if (reach <= 1) next = next == kBack && apart >= 0.4f ? kStumbles : kStumbles + 1 + (moved.x > 0.0f);
    from = save_.wanted.depth <= 1 ? 0.15f : 0.3f;
  }
  if (!(c_.to_other <= 3.0f)) return change;
  change.clip = ClipStart{.clip = next, .fade = kFade, .from = from};
  change.ends_glide = change.hurries = change.saves_again = true;
  if (within(next, kStumbles, kStumbles + 1) && along > line - 2.0f) change.spin = {.to = p_.facing, .frames = static_cast<int32_t>(rate_ * 0.5f)};
  return change;
}

// After the touch: the ball lies beside him, and somebody has it.
SaveChange Changer::rolls_after_ball() const {
  SaveChange change;
  const Vec3 ball = of_body(ball_in(whole_ / 4));
  const float aside = std::fabs(ball.x);
  if (p_.clip != 1329 || !on_pitch(s_.match.ball_owner) || !(aside > 0.5f && aside < 2.0f && ball.z < 0.3f && ball.z > -0.6f) || !(c_.belly.y <= c_.size * 0.5f)) return change;
  change.clip = ClipStart{.clip = 2024, .mirrored = ball.x < 0.0f, .fade = kFade};
  change.ends_glide = change.ends_lift = true;
  return change;
}

bool Changer::has_to_save_again(bool in_goal, MatchRandom& random) const {
  const GoalFrame& goal = s_.match.pitch.goal;
  const Vec3 &ball = ball_in(0), &later = ball_in(whole_ / 4), &hands = save_.start.hands;
  bool again = another_touched();
  if (std::fabs(ball.z) > goal.half_width && std::fabs(later.z) > goal.half_width && std::fabs(later.x) > goal.line && level(hands, save_.meets) > 0.3f) again = true;
  if (left_ > 0) {   // how far the ball will miss his hands
    float miss = length(ball_in(left_) - hands);
    int32_t n = 9 * left_ / 10 - whole_ / 7;
    if (random.either_way(3) != 0) n = 9 * n / 10;
    for (; n < left_ + whole_ / 10; ++n)
      if (n >= 0) miss = std::fmin(level(ball_in(n), hands), miss);
    const int32_t reach = save_.wanted.reach;
    float most = !save_.late_block ? 0.3f : reach > 3 ? 1.3f : reach == 3 ? 0.4f : 10.0f;
    if ((reach > 1 || save_.wanted.depth > 1) && (in_goal || save_.wanted.height >= 10)) most += 1.3f;
    again = miss / static_cast<float>(left_) > 0.03f && miss > most;
  }
  const Vec3 own_goal{-s_.attack_side * goal.line, 0.0f, 0.0f};
  if (level(p_.position, own_goal) > level(ball, own_goal) - 0.1f) again = false;
  if (again || !c_.leaves_save) return again;
  // He is to leave it: unless he has it before the others.
  const int32_t rest = save_.began + save_.before.frames + save_.start.touch - s_.match.frame;
  if (c_.kind != SaveKind::catches) return true;
  if (save_.wanted.depth >= 2 && in_goal) return rest > c_.opponent_time;
  return static_cast<uint32_t>(rest + whole_ / 8) > static_cast<uint32_t>(c_.opponent_time);
}

// 0x140766520
SaveChange Changer::saves_again(bool after_touch, MatchRandom& random) const {
  const bool changed = save_.hurries || save_.aimed_anew;
  if ((c_.penalty && !changed) || save_.out_of_run) return {};
  if (!changed)
    if (SaveChange change = turns_after_ball(after_touch); change.clip) return change;
  if (SaveChange change = goes_with_push(); change.clip) return change;
  if (after_touch) return rolls_after_ball();

  SaveChange change;
  const MoveMatch& match = s_.match;
  const SaveClass& wanted = save_.wanted;
  const bool blocks = c_.kind == SaveKind::blocks, owned = on_pitch(match.ball_owner);
  const int32_t since = match.frame - save_.began, until_touch = save_.start.touch - since;
  if (blocks && left_ > 0 && left_ <= whole_ / 20 && length(ball_in(left_) - save_.meets) > 1.0f && owned && !(on_pitch(c_.at_ball.player) && match.touch_kind != kPlayedAsShot)) change.hurries = true;
  if (save_.from_ground && c_.touch > c_.seconds && !save_.late_block && !save_.turned_once && until_touch > 0 && since < whole_ / 8)
    change.spin = {.to = save_.start.facing_before + save_.start.turn, .frames = until_touch}, change.turned_once = true;
  float now = c_.seconds;
  if (now <= 0.03f || now > (p_.clip == 1370 ? 0.5f : 0.14f) || save_.from_ground || (wanted.reach > 3 && (owned || now > 0.1f)) || blocks) return change;

  const GoalFrame& goal = match.pitch.goal;
  const bool near = angle(math::direction_degrees(s_.ball.velocity), s_.kept.from_ball[static_cast<size_t>(s_.player)]) < 30.0f || s_.kept.metres(s_.player) < 15.0f;
  const Vec3& leaves = ball_in(c_.leaves_in);
  const bool in_goal = goal.half_width + kThreeBalls >= std::fabs(leaves.z) && goal.height + kThreeBalls >= std::fabs(leaves.y) && std::fabs(leaves.x) >= goal.line;
  if (!has_to_save_again(in_goal, random)) return change;

  int32_t clip = anim::kNoClip;
  bool any_start = false;   // at any time of the new movement
  const bool may = wanted.reach > 1 || upright();   // the original draws its numbers all the same
  if (wanted.reach <= 1) {
    clip = wanted.depth < 2 ? 2014 : 2015 + (s_.kmh >= 13.5f);
    now += 0.1f;
    if (clip != 2014 && s_.kmh < 11.0f) any_start = true, now = static_cast<float>(info_.cancels.at(clip).frame) / 30.0f * 0.6f;
  } else if (wanted.reach <= 3) {
    if (random.either_way(2) == 0 && !near) clip = 2019, now *= 0.5f;
    else clip = wanted.reach == 3 ? 2022 : 2018, now = 0.2f;
  } else {
    const float lies = level(c_.chest, c_.pelvis);
    if (random.either_way(2) == 0 && c_.size * 0.1f > lies) clip = 2022, now = 0.2f;
    else clip = 2023, now = lies >= 0.2f ? 0.3f : lies >= 0.15f ? 0.2f : now;
  }
  if (c_.calm) {   // it runs out of play
    if (in_goal) {
      if (random.either_way(3) != 0) clip = wanted.reach > 3 && s_.kmh > 11.0f ? 2020 : 2017;
    } else if (wanted.height >= 8 && s_.kmh < 16.0f) {
      clip = 2043, now = 0.2f;
    } else if (wanted.height >= 7) {
      clip = 2038, now = 0.0f;
    }
  }
  if (!may) return change;
  change.clip_speed = 0.5f;
  change.clip = ClipStart{.clip = clip, .mirrored = p_.mirrored, .fade = 0.25f, .from = any_start ? now : limited(now, 0.0f, 0.3f)};
  change.ends_lift = change.ends_glide = change.ends_spin = change.hurries = change.saves_again = true;
  return change;
}

Changer::High Changer::high() const {
  const int32_t clip = p_.clip;
  if (within(clip, 1370, 1372) || within(clip, 1376, 1380) || one_of(clip, {1382, 1384, 1386}) || within(clip, 1941, 1943)) return High::jumps;
  if (one_of(clip, {1936, 1939, 1944})) return High::has_it;
  return one_of(clip, {1937, 1940, 1945}) ? High::has_it_aside : High::no;
}

// Both go on as they do: they come that close.
bool Changer::runs_together(int32_t other, int32_t frames, float apart_squared) const {
  const MoveNeighbour &his = s_.players[static_cast<size_t>(other)], &own = s_.players[static_cast<size_t>(s_.player)];
  const auto n = static_cast<float>(frames);
  return level_squared(scaled(own.step, n) + own.position, scaled(his.step, n) + his.position) < apart_squared;
}

// 0x140753180
bool Changer::pulls_out() const {
  const High movement = high();
  const bool near = save_.opponent_near != 0;
  if (movement == High::no) return false;
  if (movement == High::jumps) {
    if (s_.clip_frames >= whole_ / 6) return false;
    if (near || !on_pitch(c_.ahead.player)) return near;
    const MoveNeighbour &his = s_.players[static_cast<size_t>(c_.ahead.player)], &own = s_.players[static_cast<size_t>(s_.player)];
    if (!runs_together(c_.ahead.player, whole_ / 5, 0.25f) || !(his.kmh > 16.0f)) return false;
    if (!(angle(math::direction_degrees(turned(his.position - own.position, against(own.facing))), 0.0f) < 45.0f)) return false;
    const int32_t his_rest = c_.ahead.touch - c_.ahead.frame, own_rest = save_.began + save_.before.frames + save_.start.touch - s_.match.frame;
    return c_.ahead.touch != 0 && his_rest > 0 && his_rest > (c_.kind == SaveKind::catches ? 2 : 0) && his_rest > own_rest;   // he kicks at it, but later
  }
  if (!(c_.seconds > 1.0f / rate_ + c_.touch)) return false;
  if (near) return true;
  const int32_t other = nearest_opponent(s_, p_.facing, 0.0f, -120.0f, 120.0f, true);
  if (!on_pitch(other) || !runs_together(other, whole_ / 10, 1.0f)) return false;
  const MoveNeighbour& his = s_.players[static_cast<size_t>(other)];
  return his.kmh > 11.0f || within(his.action, 16, 17);
}

// 0x140761060
SaveChange Changer::pulled_out(MatchRandom& random) const {
  const High movement = high();
  const bool mirrored = p_.mirrored != (movement != High::jumps);
  int32_t clip = movement == High::has_it ? 1696 : movement == High::has_it_aside ? 1697 : 1310;
  if (movement == High::has_it_aside && on_pitch(c_.contact.other) && std::abs(c_.contact.frame - s_.match.frame) < whole_) {
    const Vec3 moved = turned(c_.pelvis_moved, against(p_.facing));
    const float far = length(moved), aside = mirrored ? -moved.x : moved.x;
    const auto drawn = [&](int32_t one, int32_t other) { return random.below(2) != 0 ? one : other; };
    if (far > 0.0f) {
      const bool light = far <= 0.05f;
      if (angle(math::direction_degrees(moved), 180.0f) >= 50.0f) clip = light ? drawn(2053, 3223) : 1705;
      else if (aside <= 0.0f) clip = light ? drawn(2054, 3220) : 1706;
      else clip = light ? drawn(3216, 2055) : 1708;
    }
  }
  if (movement != High::jumps && random.below(100) % 20 == 0) clip = 1949;
  SaveChange change;   // it begins where the ball would be there
  change.clip = ClipStart{.clip = clip, .mirrored = mirrored, .fade = kFade, .from = static_cast<float>(anim::match_frames(info_.touches.at(clip).frame, 1.0f, rate_)) / rate_};
  return change;
}

}  // namespace

int32_t ahead_of(const MoveSituation& s, float facing) { return nearest_opponent(s, facing, 0.0f, -45.0f, 45.0f); }

int32_t at_ball(const MoveSituation& s) {
  if (on_pitch(s.match.ball_owner)) return s.match.ball_owner;
  for (const MoveOpponent& o : s.opponents) {
    if (!on_pitch(o.player)) break;
    if (is_open_play_kick(s.players[static_cast<size_t>(o.player)].action)) return o.player;
  }
  return kNoPlayer;
}

SaveChange aims_anew(const ChangeSituation& situation) { return Changer(situation).aims_anew(); }
SaveChange scoops_anew(const ChangeSituation& situation) { return Changer(situation).scoops_anew(); }
SaveChange saves_again(const ChangeSituation& situation, bool after_touch, MatchRandom& random) { return Changer(situation).saves_again(after_touch, random); }
bool pulls_out(const ChangeSituation& situation) { return Changer(situation).pulls_out(); }
SaveChange pulled_out(const ChangeSituation& situation, MatchRandom& random) { return Changer(situation).pulled_out(random); }

}  // namespace pes::match
