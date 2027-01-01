#include <algorithm>
#include <array>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/duel_start.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {

constexpr float kThere = 0.0025f;              // metres squared: he stands where he wants to be
constexpr int32_t kRunsBeside = 3841, kLeansStraight = 2280;

constexpr bool has_ball(const DuelBody& b) { return (b.action >= 4 && b.action <= 7); }
constexpr bool kicks(const DuelBody& b) { return b.action >= 8 && b.action <= 10; }
Vec3 seen(const Vec3& v, float facing) { return math::turned(v, math::wrapped_degrees(facing * -1.0f)); }

}  // namespace

bool still_on_the_way(const DuelBody& b, const Vec3& place) {     // 0x140781650
  const float far = level_squared(b.step + b.place, place);
  return far > 1.0f || (b.work == 52 && far > 0.25f);
}

// 0x1407787A0
int32_t any_version(int32_t clip, MatchRandom& random) {
  if (clip == kRunsBeside || clip == 3843) return random.below(2) == 0 ? kRunsBeside : 3843;
  if (clip == 2291 || (clip >= 3846 && clip <= 3850)) return std::array{2291, 3850, 3846, 3847, 3848, 3849}[static_cast<size_t>(random.below(6))];
  if (clip == kLeansStraight || clip == 2286 || (clip >= 3836 && clip <= 3842) || clip == 3845) return random.below(9), 3842;   // the original draws among nine of the same
  return clip;
}

Vec3 leaning_place(const DuelSituation& s, bool& runs_on) {
  const DuelBody &own = s.own, &other = s.other;
  const auto ball = [&](int32_t frames) -> const Vec3& { return s.ball.point(frames).position; };
  runs_on = false;
  if (other.player > 21 || !(other.action == kDuel || other.before == kDuel || has_ball(other) || kicks(other))) return s.wanted;
  if (has_ball(other) && other.touch <= other.frame && angle(own.facing, math::direction_degrees(s.ball.step(1, s.rate))) > 45.0f && kmh_from(level({}, s.ball.step(2, s.rate)), s.rate) > 10.0f &&
      other.before == kDuel) {
    Vec3 place = ball(static_cast<int32_t>(s.rate) / 5 + 1);
    go(place, direction(ball(0), own.place), 1.3f);
    runs_on = true;
    return place;
  }
  // The place he was given counts as long as the opponent is not on the way there.
  if (level_squared(s.wanted, other.place) >= 2.25f && angle(direction(own.place, other.place), direction(own.place, s.wanted)) >= 90.0f &&
      !cross(own.place, s.wanted, other.belly, other.hand) && !cross(own.place, s.wanted, other.belly, other.other_hand))
    return s.wanted;
  if (static_cast<float>(other.close_frames) >= s.rate * 0.5f && still_on_the_way(own, own.target) && !still_on_the_way(other, other.target)) return s.wanted;

  if (other.action == kDuel && (other.duel_step == 11 || other.duel_step == 12)) {   // the one who shields keeps his place; he goes behind it
    DuelSituation his = s;
    std::swap(his.own, his.other);
    bool there = false;
    Vec3 place = place_shielding(his, 0, there);
    go(place, direction(ball(0), place), 0.3f);
    return place;
  }

  float side = math::turn(other.facing, direction(other.place, own.place));          // never in front of him
  if (side > 0.0f && side < 90.0f) side = 90.0f;
  else if (side < 0.0f && side > -90.0f) side = -90.0f;
  Vec3 place = other.step + other.place;
  const float apart = level(own.place, other.place), off = std::fabs(side);
  float away = (off <= 50.0f ? 0.0f : off >= 70.0f ? 1.0f : (off - 50.0f) / 20.0f) * 0.2f + 0.6f;
  if (apart <= away) away = std::max(0.35f, apart);
  const float stronger = static_cast<float>(own.physical_contact - other.physical_contact);
  const float share = stronger <= -5.0f ? 0.0f : stronger >= 20.0f ? 1.0f : (stronger + 5.0f) / 25.0f;
  float forward = (((side < 0.0f ? -1.0f : 1.0f) * -1.0f * 3.0f) * share * 54.0f) / s.rate;   // the stronger he is, the further he gets in front, degrees a frame
  if (ball(1).y > 0.21737187f) forward = 0.0f;
  go(place, math::wrapped_degrees(math::wrapped_degrees(other.facing + side) + forward), away);
  return place;
}

DuelMove leaning_move(const DuelSituation& s, const Vec3& place, bool begins, MatchRandom& random) {
  const DuelBody &own = s.own, &other = s.other;
  const float side = seen(other.place - own.place, own.facing).x;
  if (level_squared(own.place, place) < kThere) {
    if (begins) return {.step = DuelStep::leans_on_owner, .clip = 2275};
    return {.step = DuelStep::leans, .clip = 2275, .mirrored = side > 0.2f ? false : side < -0.2f ? true : own.mirrored};
  }
  const float to = math::turn(own.facing, direction(own.place, place)), off = std::fabs(to);
  DuelMove move{.step = begins ? DuelStep::leans_and_runs : DuelStep::leans_running, .mirrored = to < 0.0f};
  if (off > 135.0f) {
    move.clip = 2268;
  } else if (off > 45.0f) {
    move.clip = any_version(2291, random);
  } else {
    const bool along = other.player > 21 || (angle(own.facing, other.facing) < 10.0f && angle(own.facing, direction(own.place, other.place)) < 10.0f);
    move.clip = any_version(along ? kLeansStraight : kRunsBeside, random);
  }
  if (begins && move.clip == kRunsBeside && other.player <= 21) move.mirrored = side > 0.0f;
  return move;
}

DuelMove shielding_move(const DuelSituation& s, const anim::AnimationData& animation, const Vec3& place, DuelStep step, bool& missed) {
  const DuelBody &own = s.own, &other = s.other;
  const auto ball = [&](int32_t frames) -> const Vec3& { return s.ball.point(frames).position; };
  const int32_t second = static_cast<int32_t>(s.rate);
  const bool in_duel = own.action == kDuel && own.duel_step != 0;
  missed = false;

  if (s.constants.touches > 0 && still_on_the_way(own, s.wanted) && in_duel) {
    if (other.player > 21) return {};
    if (s.since_duel > second && !(other.action == 13 && other.frame < 12 * other.touch / 10)) {   // he plays the ball away from the opponent
      const float to = math::turn(own.facing, direction(ball(frames_of(20.0f, s.rate) + 1), s.wanted)), off = std::fabs(to);
      const int32_t clip = off < 22.5f ? 753 : off < 67.5f ? 775 : 796;
      const bool mirrored = to < 0.0f;
      const int32_t frames = anim::match_frames(animation.info.touches.at(clip).frame, 1.0f, s.rate);
      const BallReach reach{.clip = clip, .mirrored = mirrored, .ball = ball(frames + 1), .frames = frames, .faster = 5.0f, .backwards = 5.0f, .slower = 4.0f,
                            .to_left = 7.0f, .to_right = 7.0f, .sideways_slower = 7.0f};
      if (reach_ball(reach, {own.place, own.facing, own.step, s.body, s.rate}, animation).reaches) {
        const float leads = (mirrored ? -1.0f : 1.0f) * (clip == 753 ? 50.0f : clip == 775 ? 70.0f : 30.0f), change = angle(math::turn(own.facing, own.body_facing), leads);
        const float share = change <= 10.0f ? 0.0f : change >= 60.0f ? 1.0f : (change - 10.0f) / 50.0f;
        return {.step = DuelStep::breaks_away, .clip = clip, .mirrored = mirrored, .fade = share * 0.3f + 0.2f};
      }
      missed = true;
    }
  }
  if (other.player > 21) return {};

  float turn = 0;
  const bool gets_between = step == DuelStep::gets_between;
  if (gets_between ? in_the_way(s, turn) : in_the_way_of_shielding(s, turn)) {
    const int32_t frames = 2 * second / 5;
    const Vec3 to = seen(place - own.place, own.facing);
    DuelMove move{.step = DuelStep::meets, .mirrored = to.x < 0.0f};
    if (kmh_from(seen(s.ball.step(1, s.rate), own.facing).z, s.rate) > 6.0f && !s.pressed && !gets_between) {
      move.clip = std::fabs(turn) > 50.0f ? 2283 : 2282;
      return move;
    }
    Vec3 behind = ball(frames + 1);
    go(behind, math::wrapped_degrees(direction(place, ball(frames + 1)) + 180.0f), 1.0f);
    const float far = level_squared(own.place, behind);
    const bool turns = std::fabs(turn) > 40.0f;
    if (!turns && to.z < -0.3f) move.clip = 2290;
    else if (far < 0.64000005f) move.clip = turns ? 2270 : 2269;
    else move.clip = far < 1.44f ? 2278 : 2281;
    return move;
  }

  const float far = level_squared(own.place, place);
  const bool stands = in_duel && own.duel_step == static_cast<int32_t>(DuelStep::shields_still);
  if (stands ? own.frame < second / 10 || far < square(per_frame(35.0f, s.rate)) : far < square(per_frame(1.0f, s.rate))) return {.step = DuelStep::shields_still, .clip = 2271};
  const float to = math::turn(own.facing, direction(own.place, place)), off = std::fabs(to);
  return {.step = DuelStep::shields, .clip = off > 135.0f ? 2267 : off > 45.0f ? 2290 : 2279, .mirrored = off > 45.0f && off <= 135.0f && to < 0.0f};
}

DuelMove begin_duel(const DuelSituation& situation, const Vec3& destination, const anim::AnimationData& animation, MatchRandom& random) {
  int32_t way = 0;
  const DuelStep first = first_duel_step(situation, way);
  DuelSituation s = situation;
  s.own.duel_step = 0;                               // the match may still show the end of his last duel
  bool there = false, missed = false, runs_on = false;
  DuelMove move{.step = first};
  switch (first) {
    case DuelStep::none: return move;
    case DuelStep::leans: move.clip = 2275; break;
    case DuelStep::ahead: move.clip = animation.choices.at(1810, 9).clip; break;
    case DuelStep::leans_on_owner: {
      DuelSituation by_order = s;
      by_order.wanted = destination;
      move = leaning_move(by_order, leaning_place(by_order, runs_on), true, random);
      break;
    }
    case DuelStep::gets_between:
      move = shielding_move(s, animation, place_between(s, 2 * static_cast<int32_t>(s.rate) / 5, there), first, missed);
      move.step = move.step == DuelStep::shields ? DuelStep::ahead_running : move.step == DuelStep::shields_still ? DuelStep::ahead : DuelStep::gets_between;
      break;
    default: move = shielding_move(s, animation, place_shielding(s, frames_of(8.0f, s.rate), there), first, missed);
  }
  if (move.step == DuelStep::gets_between || move.step == DuelStep::meets) move.play_speed = 1.2f;
  if (move.clip == 2283 && s.own.physical_contact > s.other.physical_contact + 5) move.clip = 3309, move.play_speed = 1.0f;   // he pushes the weaker one aside
  return move;
}

}  // namespace pes::match
