#include "match/arm_reach.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <optional>

#include "anim/animation_data.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr float kFade = 0.25f, kEnds = 0.2f;  // seconds
constexpr int32_t kTraps = 7, kFalls = 17, kWrestles = 20;

bool one_of(int32_t v, std::initializer_list<int32_t> list) { return std::find(list.begin(), list.end(), v) != list.end(); }
bool trunk_of_its_own(int32_t clip) { return one_of(clip, {2247, 2251, 2895, 3045, 3047, 3049, 3080, 3087, 3081, 3085, 3086, 3089, 3090, 3056, 3082, 3091}); }  // 0x140A6E290, 0x140A6E2E0, 0x140A6E4D0
bool shoved_run(int32_t clip) { return one_of(clip, {2241, 2242, 2243, 2248, 2252, 2253}); }
bool skill_clip(int32_t clip) { return (clip >= 741 && clip <= 749) || (clip >= 4023 && clip <= 4026) || (clip >= 4377 && clip <= 4381); }  // 0x140A6E190, 0x140A6E170
bool moves(int32_t action) { return action == 2 || action == 3; }
bool has_ball(int32_t action) { return action == 4 || action == 7 || action == 21; }

class Arm {
 public:
  Arm(ArmReach& arm, const ArmSituation& situation, MatchRandom& random) : arm_(arm), a_(situation), s_(situation.around), random_(random) {}
  ArmStep play();

 private:
  // The nearest opponent as he will be in a tenth of a second.
  struct Other {
    int32_t player = 255;
    const MoveNeighbour* body = nullptr;
    Vec3 mine;                       // his own place then
    float distance = 0, side = 0;    // between the two, and the turn to him
    float way = 0;                   // where he goes,
    float turn = 0;                  // the turn to it
    float kmh = 0;
    bool left() const { return side > 0.0f; }   // the clips are made for the other side
  };
  std::optional<Other> nearest() const;
  bool begin();
  bool begin_moving();
  bool beside(const Other& him, bool walks, bool near);
  bool begin_with_ball();
  bool begin_kicking();
  int32_t behind(float side, bool goes_there);
  void begin_idling();
  bool goes_on() const;
  bool start(ArmUse use, int32_t clip, bool mirrored, float seconds) {
    arm_ = {use, clip, mirrored, 0.0f, seconds};
    return true;
  }
  float to_ball(int32_t player) const { return level(s_.ball.point(0).position, s_.players[static_cast<size_t>(player)].position); }
  // He stands or walks about.
  bool about() const { return one_of(static_cast<int32_t>(a_.state), {1, 3, 4, 5, 17}); }
  bool somebody_within(float metres, float to = 180.0f) const { return nearest_opponent(s_, a_.facing, metres, 0.0f, to, true) <= 21; }
  // No touch by a foot is to come: 3 and 6 are the upper legs (probable). 0x1406B0180; the side does not matter.
  bool free_for_touch(bool after_last) const;
  float own_kmh() const { return kmh_from(math::length(a_.step), s_.match.rate); }
  float own_kmh_level() const { return kmh_from(level(a_.step, {}), s_.match.rate); }
  float turned(float to) const { return math::turn(a_.facing, to); }
  bool runs_strangely() const { return a_.state == MoveState::running && one_of(static_cast<int32_t>(a_.run_set), {6, 7, 16}); }

  ArmReach& arm_;
  const ArmSituation& a_;
  const MoveSituation& s_;
  MatchRandom& random_;
};

bool Arm::free_for_touch(bool after_last) const {
  if (s_.action != kTraps) return true;
  const auto touches = s_.animation.info.touches.of(a_.clip);
  const size_t next = static_cast<size_t>(a_.touch);
  if (next >= touches.size()) return after_last;
  return touches[next].part == 3 || touches[next].part == 6;
}

std::optional<Arm::Other> Arm::nearest() const {
  Other him{.player = s_.opponents[0].player};
  if (him.player > 21) return {};
  him.body = &s_.players[static_cast<size_t>(him.player)];
  if (him.body->action == kFalls || !(him.body->head > 1.0f) || !him.body->action_counts) return {};
  const float ahead = static_cast<float>(static_cast<int32_t>(s_.match.rate * 6.0f / 60.0f + 0.5f));
  const Vec3 step = him.body->expected_step(s_.match.rate), his = plus(him.body->position, ahead, step);
  him.mine = plus(a_.place, ahead, a_.step);
  him.distance = level(him.mine, his), him.side = turned(direction(him.mine, his));
  him.way = math::direction_degrees(step), him.turn = turned(him.way);
  him.kmh = kmh_from(math::length(step), s_.match.rate);
  return him;
}

// The clip for somebody beside or behind him; -1: none.
int32_t Arm::behind(float side, bool goes_there) {
  if (side > 67.5f && side < 90.0f) return 2812;
  if (side > 90.0f && side < 135.0f) return goes_there && random_.chance(50) ? 2817 : 2813;
  if (side >= 135.0f && side < 157.5f) return random_.chance(75) ? 2815 : 2811;
  return side >= 157.5f ? 2807 : -1;
}

bool Arm::begin_with_ball() {
  if (trunk_of_its_own(a_.clip) || skill_clip(a_.clip) || !(own_kmh_level() > 8.0f) || !free_for_touch(false)) return false;
  const std::optional<Other> him = nearest();
  if (!him || !(to_ball(him->player) < 4.0f) || std::fabs(turned(a_.way)) > 67.5f) return false;
  const float side = std::fabs(him->side);
  if (!(side > 5.625f)) return false;
  if (him->distance > 0.9f && him->distance < 1.3f && side < 56.25f) return start(ArmUse::with_ball, 2810, him->left(), 0.4f + kFade);
  if (!(std::fabs(turned(him->body->facing)) < 90.0f) || !(him->distance > 0.1f) || !(him->distance < 1.25f)) return false;
  const int32_t clip = behind(side, std::fabs(math::turn(a_.way, him->way)) < 90.0f);
  return clip >= 0 && start(ArmUse::with_ball, clip, him->left(), 0.4f + kFade);
}

bool Arm::begin_kicking() {
  if (!(own_kmh_level() > 8.0f) || a_.head <= s_.height / 180.0f * 1.235f || a_.ball_use <= 1) return false;
  const std::optional<Other> him = nearest();
  if (!him || !(to_ball(him->player) < 4.0f)) return false;
  const float side = std::fabs(him->side);
  if (!(side > 11.25f) || !(std::fabs(him->turn) < 22.5f)) return false;
  if (him->distance > 0.9f && him->distance < 1.3f && side < 45.0f) return start(ArmUse::kicking, 2810, him->left(), 0.4f + kFade);
  if (!(him->distance > 0.4f) || !(him->distance < 0.9f) || him->left() != a_.mirrored) return false;
  const int32_t clip = behind(side, true);
  return clip >= 0 && start(ArmUse::kicking, clip, him->left(), 0.4f + kFade);
}

// He runs, or goes fast straight ahead. `near`: play is close.
bool Arm::beside(const Other& him, bool walks, bool near) {
  const float side = std::fabs(him.side), turn = std::fabs(him.turn), distance = him.distance;
  const auto starts = [&](int32_t clip, bool mirrored, float seconds) { return start(ArmUse::beside, clip, mirrored, seconds + kFade); };
  if (him.player == s_.match.ball_owner || walks || near) {
    if (side < 11.25f && turn < 45.0f && distance > 0.8f && distance < 1.5f && him.kmh > own_kmh() + 5.0f) return starts(3943, him.side < 0.0f, 0.5f);
    if (side > 5.625f && turn < 22.5f) {
      if (distance > 0.8f && distance < 1.5f && side < 67.5f) return starts(2810, him.left(), 0.4f);
      if (distance > 0.1f && distance < 1.2f) {
        if (side > 67.5f && side < 90.0f) return starts(2812, him.left(), 0.4f);
        if (side > 90.0f && side < 135.0f) return starts(distance < 0.84f ? 2814 : random_.chance(75) ? 2813 : 2811, him.left(), 0.4f);
        if (side >= 135.0f && side < 157.5f) return starts(2815, him.left(), 0.4f);
        if (side >= 157.5f) return starts(2807, him.left(), 0.4f);
      }
    }
  }
  if (!(distance > 0.3f) || !(distance < 1.0f)) return false;
  if (side < 11.25f) return turn < 45.0f && own_kmh() + 5.0f > him.kmh && starts(2805, false, 0.2f);
  return side > 11.25f && side < 67.5f && starts(side < 33.75f ? 2787 : 2788, him.left(), 0.3f);
}

// Far from the ball and slow, about once in five seconds: one of a few gestures, the tired one the more often the less energy he has.
void Arm::begin_idling() {
  static constexpr std::array<int32_t, 4> kClips = {3932, 3933, 3934, 3935};
  if (a_.style <= 2 || !(own_kmh() < 8.0f) || !(square(to_ball(s_.player)) > 225.0f) || random_.below(5 * static_cast<int32_t>(s_.match.rate)) != 0 || !about()) return;
  const bool mirrored = random_.chance(50);
  int32_t clip = kClips[static_cast<size_t>(random_.below(1000) & 3)];
  const float energy = s_.runner.energy;
  if (random_.chance(static_cast<int32_t>((energy <= 0.0f ? 1.0f : energy < 50.0f ? (energy - 50.0f) / -50.0f : 0.0f) * 95.0f))) clip = 3936;
  else if (random_.chance(40)) return;
  start(ArmUse::idles, clip, mirrored, 1.7f);
}

bool Arm::begin_moving() {
  if (s_.match.restart == 6 || shoved_run(a_.clip)) return false;
  const std::optional<Other> him = nearest();
  if (!him || him->player == s_.match.goalkeepers[0] || him->player == s_.match.goalkeepers[1]) return false;
  const bool calm = a_.style <= 2, walks = calm && (s_.match.restart == 4 || s_.match.restart == 5 || s_.runner.work == 54);
  const bool owner = him->player == s_.match.ball_owner, stands = a_.state == MoveState::standing;
  const bool near = to_ball(him->player) < 5.0f || (level(him->mine, s_.match.play_place) < 7.5f && s_.match.phase == 1);
  if ((a_.state == MoveState::running && s_.playing_pace >= 0.45f) || (s_.kmh > 11.0f && std::fabs(turned(math::direction_degrees(a_.step))) < 22.5f))
    if (beside(*him, walks, near)) return true;

  const float side = std::fabs(him->side), distance = him->distance;
  const auto starts = [&](int32_t clip, bool mirrored, float until) { return start(ArmUse::touches, clip, mirrored, until); };
  const bool wrestles = him->body->action == kWrestles;
  if (!wrestles && distance > 0.25f && distance < (owner ? 0.9f : near ? 0.7f : 0.6f) && side < 22.5f && ((him->kmh > 13.5f && std::fabs(him->turn) > 112.5f) || (walks && him->kmh > 5.0f)))
    return starts(2806, him->turn > 0.0f, 0.65f);
  if (!wrestles && distance > 0.2f && distance < (owner || walks ? 1.75f : near ? 1.25f : 0.75f) && side < 90.0f && him->kmh > 8.0f) {
    const float turn = owner ? turned(math::wrapped_degrees(him->body->asked_way)) : him->turn;
    if (std::fabs(turn) > 112.5f) {   // he comes towards him
      const float close = distance <= 1.0f ? 1.0f : distance < 2.0f ? (distance - 2.0f) * -1.0f : 0.0f;
      return starts(2808, (close * 33.75f + 11.25f > side ? turn : him->side) >= 0.0f, 0.475f);
    }
  }
  if (!calm) return false;
  if (distance > 0.1f && distance < 0.55f && side >= 90.0f && side < 157.5f) return starts(2815, him->left(), 0.65f);
  const float own = own_kmh();
  const bool both_slow = own < 13.5f && him->kmh < 13.5f;
  if (walks && distance > 0.25f && distance < 1.0f && side > 45.0f && side < 112.5f && both_slow && !stands) return starts(2809, him->left(), 2.75f);
  if (!(distance > 0.25f) || !(distance < (walks ? 0.75f : 0.65f)) || !(own > 5.0f || him->kmh > 5.0f)) return false;
  if (side < 22.5f) {
    if (walks && both_slow && !stands) return starts(2805, him->left(), 1.0f + kFade);
    return (owner || him->body->work == 5) && own > 8.0f && him->kmh > 8.0f && !stands && starts(2816, him->left(), 0.3f + kFade);
  }
  if (side > 22.5f && side < 112.5f) return starts(random_.chance(75) ? 2818 : 2819, him->left(), 0.4f + kFade);
  return side > 112.5f && starts(2807, him->left(), (walks ? 1.0f : 0.4f) + kFade);
}

bool Arm::begin() {
  if (moves(s_.action)) {
    if (trunk_of_its_own(a_.clip) || a_.clip == 3040 || runs_strangely() || a_.state == MoveState::gesture || s_.goalkeeper) return false;
    if (begin_moving()) return true;
    begin_idling();
    return arm_.use != ArmUse::none;
  }
  if (s_.action == 4 || s_.action == 5 || s_.action == kTraps) return begin_with_ball();
  return s_.action >= 8 && s_.action <= 10 && begin_kicking();
}

bool Arm::goes_on() const {
  const bool kicked = s_.action >= 8 && s_.action <= 10 && a_.ball_use > 1;
  if (arm_.seconds > arm_.until) return false;
  switch (arm_.use) {
    case ArmUse::touches:
      if (!moves(s_.action) && !has_ball(s_.action) && !kicked && !(arm_.clip == 2789 && (s_.action == 13 || s_.action == 14))) return false;
      return free_for_touch(true) && !one_of(static_cast<int32_t>(a_.run_set), {6, 7, 16}) && !shoved_run(a_.clip) &&
             somebody_within(arm_.clip == 2808 ? 1.75f : arm_.clip == 2789 ? 5.5f : 1.0f, arm_.clip == 2805 ? 22.5f : 180.0f);
    case ArmUse::beside:
      if (!moves(s_.action) || runs_strangely() || !somebody_within(2.0f)) return false;
      return a_.state == MoveState::running || (s_.kmh >= 11.0f && std::fabs(turned(math::direction_degrees(a_.step))) <= 22.5f);
    case ArmUse::with_ball:
      return !trunk_of_its_own(a_.clip) && !skill_clip(a_.clip) && own_kmh_level() >= 5.0f && (moves(s_.action) || has_ball(s_.action)) && somebody_within(1.5f) && free_for_touch(true);
    case ArmUse::kicking:
      return own_kmh_level() >= 5.0f && (moves(s_.action) || has_ball(s_.action) || kicked) && somebody_within(1.75f);
    case ArmUse::idles: return own_kmh() <= 11.0f && a_.style == 3 && about();
    case ArmUse::rests: return true;
    default: return moves(s_.action);   // a gesture that nothing here begins, but a restored state may show
  }
}

ArmStep Arm::play() {
  if (arm_.use == ArmUse::none) return {.begins = begin()};
  const float frame = 1.0f / s_.match.rate;
  arm_.seconds += frame;
  if (goes_on()) return {};
  if (arm_.use == ArmUse::rests) {
    arm_.use = ArmUse::none;
    return {};
  }
  const float later = arm_.use == ArmUse::touches || arm_.use == ArmUse::beside ? frame : arm_.use == ArmUse::idles ? kEnds : 0.0f;
  arm_ = {.use = ArmUse::rests, .until = kEnds + later};
  return {.ends_in = kEnds};
}

}  // namespace

ArmStep reach_with_arm(ArmReach& arm, const ArmSituation& situation, MatchRandom& random) { return Arm(arm, situation, random).play(); }

}  // namespace pes::match
