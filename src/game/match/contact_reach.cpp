#include "match/contact_reach.h"

#include <algorithm>
#include <cmath>

#include "math/angle.h"

namespace pes::match {
namespace {

constexpr int32_t kTackling = 13, kStaggering = 16, kWrestling = 20;
constexpr int32_t kExempt = 89;  // an action; the original compares it with the number of the message for a fall
constexpr bool moves(int32_t action) { return action == 0 || action == 2 || action == 3; }
constexpr bool overhead_kick(int32_t clip) { return clip == 930 || clip == 931 || (clip >= 1217 && clip <= 1219); }

float apart(float a, float b) { return std::fabs(math::turn(a, b)); }
float flat(const Vec3& a, const Vec3& b) {
  const float x = a.x - b.x, z = a.z - b.z;
  return std::sqrt(z * z + x * x);
}
float far(const Vec3& a, const Vec3& b) {
  const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
  return std::sqrt((y * y + x * x) + z * z);
}
float kmh(const Vec3& step, float rate) { return ((rate * 60.0f) * 60.0f) / 1000.0f * std::sqrt(step.z * step.z + step.x * step.x); }
float weakness(int32_t strength) {
  const auto v = static_cast<float>(strength);
  return v <= 40.0f ? 1.0f : v >= 99.0f ? 0.0f : (v - 99.0f) / -59.0f;
}

// The kicker lies in the air in front of the other one.
bool overhead_at(const Collider& kicker, const Collider& other, float turn) {
  if (!overhead_kick(kicker.clip) || kicker.touch >= kicker.frame) return false;
  const float way = kicker.run.x == 0 && kicker.run.z == 0 ? 0.0f : math::direction_degrees(kicker.run);
  return apart(way, kicker.facing) < 45.0f && (turn > 135.0f || !moves(other.action));
}
bool just_ahead(const Collider& from, const Collider& to) {
  const Vec3 v = math::turned(to.place - from.place, -1.0f * from.facing);
  return v.z > 0.0f && std::fabs(v.x) < 0.5f;
}

bool pulled_back(const Collider& own, const Reach& r, float turn, float rate) {
  if (!r.pulls || !(r.own_speed > 16.0f)) return false;
  const auto frames = static_cast<float>(frames_of(8, rate) + 1);
  const Vec3 later{r.step.x * frames + own.place.x, 0, r.step.z * frames + own.place.z};
  if (!(flat(own.place, r.ball_next) > 0.8f) || !(flat(later, r.ball_later) > 0.7f)) return false;
  if (r.with_ball_since <= frames_of(10, rate) || own.frame <= own.touch + 1 || !(turn < 45.0f)) return false;
  if (!(std::fabs(math::turned(r.ball_next - own.place, -1.0f * own.facing).x) < 0.7f)) return false;
  if (!(far(r.foot_6, r.ball_next) > 0.35f) || !(far(r.foot_3, r.ball_next) > 0.35f)) return false;
  const float limit = weakness(own.strength) * 0.2f + 0.3f;
  return limit > far(r.chest, r.hands[1]) || limit > far(r.chest, r.hands[0]);
}

}  // namespace

int32_t next_balance(int32_t balance, const Collider& own, const Collider& other, const Collision& met, const Vec3& own_step, const Vec3& other_step, float rate) {
  int32_t change = kFullBalance / (3 * static_cast<int32_t>(rate));
  const auto beside = [](float angle) { return angle > 45.0f && angle < 135.0f; };
  if (met.pushed && moves(own.action) && moves(other.action) && kmh(own_step, rate) > 13.5f && kmh(other_step, rate) > 13.5f) {
    const float angle = apart(met.towards_other, own.facing);
    if (beside(angle) && beside(apart(met.from_other, other.facing))) {
      const float ahead = (angle - 45.0f) / 90.0f * 2.0f - 1.0f;           // -1: he has the other one before him, 1: behind him
      const float strong = static_cast<float>(own.strength - 40) / 59.0f;
      const float seconds = (static_cast<float>(own.strength - other.strength) / 120.0f + 1.5f) + (1.0f - strong * 0.5f) * (ahead * 0.5f);
      change = -kFullBalance / static_cast<int32_t>(rate * seconds + 0.5f);
    }
  }
  return std::min(balance + change, kFullBalance);
}

Upset reached_by(const Collider& own, const Collider& other, const Reach& r, float rate) {
  using Cause = Upset::Cause;
  const auto stagger = [](Cause cause) { return Upset{Upset::Kind::kStagger, static_cast<int32_t>(cause)}; };
  const auto fall = [](Cause cause) { return Upset{Upset::Kind::kFall, static_cast<int32_t>(cause)}; };
  const float distance = flat(own.place, other.place), turn = apart(own.facing, other.facing);
  const bool staggers = own.action == kStaggering;
  if (r.tackles && own.action != kWrestling && !staggers && distance < 1.5f) {
    const float limit = r.nimble ? 0.2f : 0.1f;
    if (limit > far(r.head, r.hands[1]) || limit > far(r.head, r.hands[0])) return fall(Cause::kHandInFace);
  }
  if (own.owns_ball && !staggers && distance < 1.2f && pulled_back(own, r, turn, rate)) return stagger(Cause::kPull);
  if (!staggers && distance < 1.0f) {
    if (overhead_at(own, other, turn)) {
      if (just_ahead(own, other)) return fall(Cause::kOwnOverhead);
    } else if (overhead_at(other, own, turn) && just_ahead(other, own)) {
      return fall(Cause::kOtherOverhead);
    }
  }
  if (!(distance < 1.2f) || own.action == kExempt) return {};
  if (other.action == kTackling && other.phase == 1 && other.touch - 4 < other.frame && other.touch + 4 > other.frame) {
    const float limit = weakness(own.strength) * 0.1f + 0.2f;
    if (limit > flat(r.belly, r.hands[1]) || limit > flat(r.belly, r.hands[0])) return fall(Cause::kPushed);
  }
  if (!staggers && stumbles(other.clip) && other.frame > frames_of(8, rate) && other.frame < frames_of(16, rate) && turn < 45.0f &&
      (flat(r.belly, r.hands[1]) < 0.3f || flat(r.belly, r.hands[0]) < 0.3f)) {
    const Vec3 v = math::turned(own.place - other.place, -1.0f * other.facing);
    if (v.z < 0.3f && std::fabs(v.x) < 1.0f) return stagger(Cause::kTangled);
  }
  return {};
}

}  // namespace pes::match
