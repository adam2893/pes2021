#include "match/goal_net.h"

#include <algorithm>
#include <cmath>

#include "match/ball_motion.h"
#include "match/pitch_math.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

enum class Thread { Mesh, Cord, GroundRope };

// A triangle in percent of the goal: x from the goal line (-100) over the depth of the net (100), y from the ground (-100) to the top (100),
// z half the width to both sides. Some lie outside the visible net: they catch a ball that is too fast for the first ones.
struct Weave {
  std::array<Vec3, 3> corners;
  Vec3 push;  // Mesh: a tenth of it is added to the speed in every frame. Cord and rope: the direction in which they send the ball back
  Vec3 keep;  // per axis. Mesh: share of the speed that stays. Cord and rope: strength of the rebound
  Thread thread = Thread::Mesh;
};

constexpr Weave kInside[] = {
    {{{{120.00001f, -100, -600}, {120.00001f, -100, 0}, {120.00001f, -60.000004f, 0}}}, {-0.4472136f, 0.8944272f, 0}, {0.5f, 0.5f, 0.5f}, Thread::GroundRope},
    {{{{120.00001f, -100, 600}, {120.00001f, -60.000004f, -0.0f}, {120.00001f, -100, -0.0f}}}, {-0.4472136f, 0.8944272f, 0}, {0.5f, 0.5f, 0.5f}, Thread::GroundRope},
    {{{{200, -100, 100}, {-100, -50, 100}, {220, -80, 100}}}, {0, 0.8944272f, -0.4472136f}, {0.5f, 0.5f, 0.5f}, Thread::GroundRope},
    {{{{200, -100, 100}, {-100, -100, 100}, {-100, -50, 100}}}, {0, 0.8944272f, -0.4472136f}, {0.5f, 0.5f, 0.5f}, Thread::GroundRope},
    {{{{-100, -100, -100}, {220, -80, -100}, {-100, -50, -100}}}, {0, 0.8944272f, 0.4472136f}, {0.5f, 0.5f, 0.5f}, Thread::GroundRope},
    {{{{-100, -100, -100}, {200, -100, -100}, {220, -50, -100}}}, {0, 0.8944272f, 0.4472136f}, {0.5f, 0.5f, 0.5f}, Thread::GroundRope},
    {{{{160, -100, 100}, {100, 200, 120.00001f}, {160, 200, 100}}}, {-0.70710677f, 0, -0.70710677f}, {0.3f, 0.3f, 0.3f}, Thread::Cord},
    {{{{160, -100, 100}, {100, -100, 120.00001f}, {100, 200, 120.00001f}}}, {-0.70710677f, 0, -0.70710677f}, {0.3f, 0.3f, 0.3f}, Thread::Cord},
    {{{{100, -100, -120.00001f}, {160, 200, -100}, {100, 200, -120.00001f}}}, {-0.70710677f, 0, 0.70710677f}, {0.3f, 0.3f, 0.3f}, Thread::Cord},
    {{{{100, -100, -120.00001f}, {160, -100, -100}, {160, 200, -100}}}, {-0.70710677f, 0, 0.70710677f}, {0.3f, 0.3f, 0.3f}, Thread::Cord},
    {{{{100, -100, -200}, {150, 100, -50}, {100, 100, -200}}}, {-1, 0, 1}, {0, 0, 0.15f}, Thread::Cord},
    {{{{100, -100, -200}, {150, -100, -50}, {150, 100, -50}}}, {-1, 0, 1}, {0, 0, 0.15f}, Thread::Cord},
    {{{{150, -100, 50}, {100, 100, 200}, {150, 100, 50}}}, {-1, 0, -1}, {0, 0, 0.15f}, Thread::Cord},
    {{{{150, -100, 50}, {100, -100, 200}, {100, 100, 200}}}, {-1, 0, -1}, {0, 0, 0.15f}, Thread::Cord},
    {{{{100, -100, -200}, {100, 100, 200}, {100, 100, -200}}}, {-8, 0, 0}, {0.95f, 0.98f, 0.98f}},
    {{{{100, -100, -200}, {100, -100, 200}, {100, 100, 200}}}, {-8, 0, 0}, {0.95f, 0.98f, 0.98f}},
    {{{{130, -130, -200}, {130, 130, 200}, {130, 130, -200}}}, {-8, 0, 0}, {0.87f, 0.98f, 0.99f}},
    {{{{130, -130, -200}, {130, -130, 200}, {130, 130, 200}}}, {-8, 0, 0}, {0.87f, 0.98f, 0.99f}},
    {{{{160, -160, -200}, {160, 160, 200}, {160, 160, -200}}}, {-8, 0, 0}, {0.8f, 0.98f, 1}},
    {{{{160, -160, -200}, {160, -160, 200}, {160, 160, 200}}}, {-8, 0, 0}, {0.8f, 0.98f, 1}},
    {{{{200, -100, 100}, {-100, 200, 100}, {200, 200, 100}}}, {0, 0, -15}, {0.98f, 0.98f, 0.95f}},
    {{{{200, -100, 100}, {-100, -100, 100}, {-100, 200, 100}}}, {0, 0, -15}, {0.98f, 0.98f, 0.95f}},
    {{{{200, -130, 110}, {-100, 200, 100}, {200, 230, 110}}}, {0, 0, -15}, {0.99f, 0.98f, 0.9f}},
    {{{{200, -130, 110}, {-100, -100, 100}, {-100, 200, 100}}}, {0, 0, -15}, {0.99f, 0.98f, 0.9f}},
    {{{{200, -160, 120.00001f}, {-100, 200, 100}, {200, 260, 120.00001f}}}, {0, 0, -15}, {1, 0.98f, 0.8f}},
    {{{{200, -160, 120.00001f}, {-100, -100, 100}, {-100, 200, 100}}}, {0, 0, -15}, {1, 0.98f, 0.8f}},
    {{{{200, -160, 120.00001f}, {-100, 200, 100}, {200, 260, 120.00001f}}}, {0.70710677f, 0, -0.70710677f}, {1, 0.5f, 0.5f}, Thread::Cord},
    {{{{200, -160, 120.00001f}, {-100, -100, 100}, {-100, 200, 100}}}, {0.70710677f, 0, -0.70710677f}, {1, 0.5f, 0.5f}, Thread::Cord},
    {{{{-100, -100, -100}, {200, 200, -100}, {-100, 200, -100}}}, {0, 0, 15}, {0.98f, 0.98f, 0.95f}},
    {{{{-100, -100, -100}, {200, -100, -100}, {200, 200, -100}}}, {0, 0, 15}, {0.98f, 0.98f, 0.95f}},
    {{{{-100, -100, -100}, {200, 230, -110}, {-100, 200, -100}}}, {0, 0, 15}, {0.99f, 0.98f, 0.9f}},
    {{{{-100, -100, -100}, {200, -130, -110}, {200, 200, -100}}}, {0, 0, 15}, {0.99f, 0.98f, 0.9f}},
    {{{{-100, -100, -100}, {200, 260, -120.00001f}, {-100, 200, -100}}}, {0, 0, 15}, {1, 0.98f, 0.8f}},
    {{{{-100, -100, -100}, {200, -160, -120.00001f}, {200, 260, -120.00001f}}}, {0, 0, 15}, {1, 0.98f, 0.8f}},
    {{{{-100, -100, -100}, {200, 260, -120.00001f}, {-100, 200, -100}}}, {0.70710677f, 0, 0.70710677f}, {1, 0.5f, 0.5f}, Thread::Cord},
    {{{{-100, -100, -100}, {200, -160, -120.00001f}, {200, 260, -120.00001f}}}, {0.70710677f, 0, 0.70710677f}, {1, 0.5f, 0.5f}, Thread::Cord},
    {{{{200, 100, -200}, {-100, 100, 200}, {-100, 100, -200}}}, {0, -8, 0}, {0.95f, 0.95f, 0.9f}},
    {{{{200, 100, -200}, {200, 100, 200}, {-100, 100, 200}}}, {0, -8, 0}, {0.95f, 0.95f, 0.9f}},
    {{{{200, 140, -200}, {-100, 100, 200}, {-100, 100, -200}}}, {0, -8, 0}, {0.95f, 0.9f, 0.9f}},
    {{{{200, 140, -200}, {200, 140, 200}, {-100, 100, 200}}}, {0, -8, 0}, {0.95f, 0.9f, 0.9f}},
    {{{{200, 180, -200}, {-100, 100, 200}, {-100, 100, -200}}}, {-0.0f, -8, 0}, {0.95f, 0.8f, 0.9f}},
    {{{{200, 180, -200}, {200, 180, 200}, {-100, 100, 200}}}, {-0.0f, -8, 0}, {0.95f, 0.8f, 0.9f}},
    {{{{-100, -100, -100}, {-100, 200, -100}, {-100, 200, -150}}}, {1, 0, 0}, {1, 0, 0}, Thread::Cord},
    {{{{-100, -100, -150}, {-100, -100, -100}, {-100, 200, -150}}}, {1, 0, 0}, {1, 0, 0}, Thread::Cord},
    {{{{-100, -100, 100}, {-100, 200, 150}, {-100, 200, 100}}}, {1, 0, 0}, {1, 0, 0}, Thread::Cord},
    {{{{-100, -100, 100}, {-100, -100, 150}, {-100, 200, 150}}}, {1, 0, 0}, {1, 0, 0}, Thread::Cord},
    {{{{-100, 100, -150}, {-100, 200, 150}, {-100, 200, -150}}}, {1, 0, 0}, {1, 0, 0}, Thread::Cord},
    {{{{-100, 100, -150}, {-100, 100, 150}, {-100, 200, 150}}}, {1, 0, 0}, {1, 0, 0}, Thread::Cord},
};
constexpr Weave kOutside[] = {
    {{{{100, -100, -100}, {90, 90, -95}, {81, 72, 0}}}, {6, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{100, -100, -100}, {81, 72, 0}, {90, -100, 0}}}, {6, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{90, -100, 0}, {81, 72, 0}, {90, 90, 95}}}, {6, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{90, -100, 0}, {90, 90, 95}, {100, -100, 100}}}, {6, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{90, -100, -95}, {80, 80, -90}, {64, 64, 0}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{90, -100, -95}, {64, 64, 0}, {72, -100, 0}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{72, -100, 0}, {64, 64, 0}, {80, 80, 90}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{72, -100, 0}, {80, 80, 90}, {90, -100, 95}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{80, -100, -90}, {70, 70, -85}, {49, 56, 0}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{80, -100, -90}, {49, 56, 0}, {56, -100, 0}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{56, -100, 0}, {49, 56, 0}, {70, 70, 85}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{56, -100, 0}, {70, 70, 85}, {80, -100, 90}}}, {8, 0, 0}, {0.8f, 0.9f, 0.85f}},
    {{{{100, -100, 100}, {90, 90, 95}, {-100, 100, 100}}}, {3, 0, 10}, {0.85f, 0.85f, 0.8f}},
    {{{{100, -100, 100}, {-100, 100, 100}, {-100, -100, 100}}}, {3, 0, 10}, {0.85f, 0.85f, 0.8f}},
    {{{{90, -100, 95}, {80, 80, 90}, {-100, 100, 100}}}, {3, 0, 10}, {0.85f, 0.9f, 0.8f}},
    {{{{90, -100, 95}, {-100, 100, 100}, {-100, -100, 100}}}, {3, 0, 10}, {0.85f, 0.9f, 0.8f}},
    {{{{80, -100, 90}, {70, 70, 85}, {-100, 100, 100}}}, {3, 0, 5}, {0.8f, 1, 0.8f}},
    {{{{80, -100, 90}, {-100, 100, 100}, {-100, -100, 100}}}, {3, 0, 5}, {0.8f, 1, 0.8f}},
    {{{{-100, -100, -100}, {-100, 100, -100}, {90, 90, -95}}}, {3, 0, -10}, {0.85f, 0.85f, 0.8f}},
    {{{{-100, -100, -100}, {90, 90, -95}, {100, -100, -100}}}, {3, 0, -10}, {0.85f, 0.85f, 0.8f}},
    {{{{-100, -100, -100}, {-100, 100, -100}, {80, 80, -90}}}, {3, 0, -10}, {0.85f, 0.9f, 0.8f}},
    {{{{-100, -100, -100}, {80, 80, -90}, {90, -100, -95}}}, {3, 0, -10}, {0.85f, 0.9f, 0.8f}},
    {{{{-100, -100, -100}, {-100, 100, -100}, {70, 70, -85}}}, {3, 0, -5}, {0.8f, 1, 0.8f}},
    {{{{-100, -100, -100}, {70, 70, -85}, {80, -100, -90}}}, {3, 0, -5}, {0.8f, 1, 0.8f}},
    {{{{90, 90, -95}, {-100, 100, -100}, {-100, 100, 0}}}, {1.5f, 2, 0}, {0.9f, 0.9f, 0.93f}},
    {{{{90, 90, -95}, {-100, 100, 0}, {81, 72, 0}}}, {1.5f, 2, 0}, {0.9f, 0.9f, 0.93f}},
    {{{{81, 72, 0}, {-100, 100, 0}, {-100, 100, 100}}}, {1.5f, 2, 0}, {0.9f, 0.9f, 0.93f}},
    {{{{81, 72, 0}, {-100, 100, 100}, {90, 90, 95}}}, {1.5f, 2, 0}, {0.9f, 0.9f, 0.93f}},
    {{{{80, 80, -90}, {-100, 100, -100}, {-100, 100, 0}}}, {4, 4, 0}, {0.9f, 0.85f, 0.92f}},
    {{{{80, 80, -90}, {-100, 100, 0}, {64, 64, 0}}}, {4, 4, 0}, {0.9f, 0.85f, 0.92f}},
    {{{{64, 64, 0}, {-100, 100, 0}, {-100, 100, 100}}}, {4, 4, 0}, {0.9f, 0.85f, 0.92f}},
    {{{{64, 64, 0}, {-100, 100, 100}, {80, 80, 90}}}, {4, 4, 0}, {0.9f, 0.85f, 0.92f}},
};

constexpr float kStretch = 1.2f;  // of the net against its plan
constexpr float kSpinFromNet = 0.001f, kSpinKept = 0.9f;
constexpr float kGroundRopeLets = -9.0f;  // km/h: a ball that comes down faster passes the rope on the ground
constexpr float kBounceBesideNet = 0.7f;
constexpr double kOnGround = double{kBallRadius} + 0.01;

float dot(const Vec3& a, const Vec3& b) { return (a.y * b.y + a.x * b.x) + a.z * b.z; }
Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec3 per_axis(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }

// The goal at the negative end is the same one turned around.
void turn_around(GoalNet::Motion& m) {
  for (Vec3* v : {&m.position, &m.velocity, &m.angular_momentum}) v->x *= -1.0f, v->z *= -1.0f;
}

}  // namespace

GoalNet::GoalNet(const PitchMeasures& pitch)
    : half_width_(pitch.goal.half_width + 0.046875f), height_(pitch.net_height), front_(pitch.goal.line - 0.1f), back_at_top_(pitch.net_back_at_top) {
  const float back_at_ground = pitch.net_back_at_ground;
  auto hang = [&](const Weave& weave) {
    Face face;
    for (size_t i = 0; i < 3; ++i) {
      const Vec3& at = weave.corners[i];
      const float up = (at.y + 100.0f) / 200.0f;
      const float depth = (back_at_ground - front_) * (1.0f - up) + (back_at_top_ - front_) * up;
      face.corners[i] = {depth * ((at.x + 100.0f) / 200.0f) + front_, up * height_, (at.z / 100.0f) * half_width_};
    }
    face.normal = math::unit(cross(face.corners[2] - face.corners[1], face.corners[0] - face.corners[1]));
    return face;
  };
  std::ranges::transform(kInside, inside_.begin(), hang);
  std::ranges::transform(kOutside, outside_.begin(), hang);
}

// Where on the way from `from` along `way` the triangle is met, as a share of the way.
std::optional<float> GoalNet::Face::met(const Vec3& from, const Vec3& way) const {
  const float towards = (way.x * normal.x + way.y * normal.y) + way.z * normal.z;
  if (towards == 0.0f) return {};
  const float share = (dot(normal, corners[0]) - dot(normal, from)) / towards;
  const Vec3 at{way.x * share + from.x, way.y * share + from.y, way.z * share + from.z};
  for (float Vec3::* axis : {&Vec3::x, &Vec3::y, &Vec3::z}) {
    const auto [least, most] = std::minmax({corners[0].*axis, corners[1].*axis, corners[2].*axis});
    if (at.*axis < least || at.*axis > most) return {};
  }
  const Vec3 a = corners[0] - at, b = corners[1] - at, c = corners[2] - at;
  const Vec3 ab = cross(a, b), bc = cross(b, c), ca = cross(c, a);
  if (!(dot(bc, ab) > 0.0f && dot(ca, bc) > 0.0f)) return {};
  return share;
}

// Seen from the middle of the goal, or for a ball outside from a ball-shaped surface around a place below it, a ball beyond a face has gone into
// the net there: every such face slows it down and pushes it back.
bool GoalNet::touch(Motion& ball, GoalSide side, float steps_per_second) const {
  if (side == GoalSide::Pitch) return false;
  const bool negative_end = !(ball.position.x >= 0.0f);
  if (negative_end) turn_around(ball);

  Vec3 eye{back_at_top_ * 0.5f + front_ * 0.5f, height_ * 0.5f, 0.0f};
  if (side == GoalSide::Beside) {
    const Vec3 below{front_ - (back_at_top_ - front_) / 1.5f, height_ / -1.5f, 0.0f};
    const Vec3 d = ball.position - below;
    const float n = std::sqrt((d.y * d.y + d.x * d.x) + d.z * d.z);
    const Vec3 to = n != 0.0f ? Vec3{d.x / n, d.y / n, d.z / n} : d;
    const float reach = half_width_ * 2.0f;
    eye = {reach * to.x + below.x, reach * to.y + below.y, reach * to.z + 0.0f};
  }
  Vec3 way = ball.position - eye;
  const float far = std::sqrt((way.x * way.x + way.y * way.y) + way.z * way.z);
  bool met = false;
  if (far != 0.0f) {
    way = {(way.x / far) * far, (way.y / far) * far, (way.z / far) * far};
    Vec3& v = ball.velocity;
    Vec3 before = v;
    const std::span<const Face> faces = side == GoalSide::InGoal ? std::span<const Face>(inside_) : outside_;
    const std::span<const Weave> weaves = side == GoalSide::InGoal ? std::span<const Weave>(kInside) : kOutside;
    for (size_t i = 0; i < faces.size(); ++i) {
      const std::optional<float> share = faces[i].met(eye, way);
      if (!share || *share < 0.0f || *share >= 1.0f) continue;
      met = true;
      const Weave& weave = weaves[i];
      const float along = dot(faces[i].normal, v);
      if (weave.thread == Thread::Mesh) {
        const float pull = along > 0.0f ? 0.25f : 1.0f;
        v = v + Vec3{weave.push.x / 10.0f * kStretch * pull, weave.push.y / 10.0f * kStretch * pull, weave.push.z / 10.0f * kStretch * pull};
        v = per_axis(v, weave.keep);
        continue;
      }
      if (!(along < 0.0f) || (weave.thread == Thread::GroundRope && before.y * 3.6f < kGroundRopeLets)) continue;
      before = v;
      const float against = dot(v, weave.push);
      if (!(against < 0.0f)) continue;
      const float back = against * -2.0f;
      const Vec3 rebound = per_axis(weave.push, weave.keep);
      v = v + Vec3{back * rebound.x * kStretch, back * rebound.y * kStretch, back * rebound.z * kStretch};
    }
    if (v.x != before.x || v.y != before.y || v.z != before.z) {
      const float strength = std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z) * kSpinFromNet;
      const Vec3 axis = math::unit(cross(v, before));
      Vec3& spin = ball.angular_momentum;
      spin = {(axis.x * strength + spin.x) * kSpinKept, (axis.y * strength + spin.y) * kSpinKept, (axis.z * strength + spin.z) * kSpinKept};
    }
  }
  ball.velocity.y -= 9.80665f / steps_per_second;
  if (ball.position.y <= kOnGround && ball.velocity.y < 0.0f) ball.velocity.y *= -kBounceBesideNet;
  if (negative_end) turn_around(ball);
  return met;
}

}  // namespace pes::match
