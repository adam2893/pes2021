#include "scene/helper_bones.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include "scene/scene.h"

namespace pes::scene {
namespace {

using anim::Rotation, anim::inverse, anim::turned;
constexpr float kDegree = 57.295776f;
constexpr float kCentimetre = 0.01f;

Rotation operator*(const Rotation& a, const Rotation& b) { return anim::after(a, b); }
Point operator+(const Point& a, const Point& b) { return anim::sum(a, b); }
Point operator-(const Point& a, const Point& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Point operator*(const Point& a, const Point& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
float length(const Point& p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }
Rotation unit(const Rotation& r) {
  const float n = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
  return n > 0 ? Rotation{r.x / n, r.y / n, r.z / n, r.w / n} : Rotation{};
}
// Turns about one axis, in degrees.
Rotation about_x(float d) { return {std::sin(d / kDegree / 2), 0, 0, std::cos(d / kDegree / 2)}; }
Rotation about_y(float d) { return {0, std::sin(d / kDegree / 2), 0, std::cos(d / kDegree / 2)}; }
Rotation about_z(float d) { return {0, 0, std::sin(d / kDegree / 2), std::cos(d / kDegree / 2)}; }
Rotation of_angles(const Point& d) { return about_z(d.z) * about_y(d.y) * about_x(d.x); }
Point angles_of(const Rotation& r) {  // degrees; of_angles gives the turn back
  return {std::atan2(2 * (r.w * r.x + r.y * r.z), 1 - 2 * (r.x * r.x + r.y * r.y)) * kDegree, std::asin(std::clamp(2 * (r.w * r.y - r.x * r.z), -1.0f, 1.0f)) * kDegree,
          std::atan2(2 * (r.w * r.z + r.x * r.y), 1 - 2 * (r.y * r.y + r.z * r.z)) * kDegree};
}
float half_turned(float d) { return d > 180 ? d - 360 : d < -180 ? d + 360 : d; }

// A turn taken apart into where it swings the bone (its x axis) and how it twists it about itself.
struct Split { Rotation swing; float twist; };  // degrees
Split split(const Rotation& r) {
  const float n = std::sqrt(r.x * r.x + r.w * r.w);
  if (n < 1e-6f) return {r, 0};
  const Rotation twist{r.x / n, 0, 0, r.w / n};
  return {r * inverse(twist), half_turned(2 * std::atan2(r.x, r.w) * kDegree)};
}
// The same turn with only a share of it: of a swing to the side (about y), of one up or down (about z), and of the twist.
Rotation lessened(const Rotation& r, float side, float up, float twist) {
  Split s = split(r);
  if (s.swing.w < 0) s.swing = {-s.swing.x, -s.swing.y, -s.swing.z, -s.swing.w};
  const Point to = turned(r, {1, 0, 0});
  const float off = std::sqrt(to.y * to.y + to.z * to.z), share = side - (side - up) * (off > 0 ? std::fabs(to.y) / off : 0);
  const float sine = std::sqrt(s.swing.y * s.swing.y + s.swing.z * s.swing.z), half = std::atan2(sine, s.swing.w) * share;
  const float k = sine > 1e-9f ? std::sin(half) / sine : 0;
  return Rotation{0, s.swing.y * k, s.swing.z * k, std::cos(half)} * about_x(s.twist * twist);
}
// How far a turn swings about y and about z and twists about x, in the order y, z, x; degrees.
Point swings(const Rotation& r) {
  const Split s = split(r);
  return {half_turned(2 * std::atan2(s.swing.y, s.swing.w) * kDegree), half_turned(2 * std::atan2(s.swing.z, s.swing.w) * kDegree), s.twist};
}

Affine spread(const Stance& s) {
  Affine a = affine(s.turn, s.at);
  for (auto& row : a) row[0] *= s.scale.x, row[1] *= s.scale.y, row[2] *= s.scale.z;
  return a;
}
// As the original does it: from the diagonal when its sum is positive, else from its largest entry. Matters only where axes slant.
Rotation turn_of(const Affine& a) {
  const float sum = a[0][0] + a[1][1] + a[2][2];
  if (sum > 0) return unit({a[2][1] - a[1][2], a[0][2] - a[2][0], a[1][0] - a[0][1], 1 + sum});
  if (a[0][0] < a[2][2] && a[1][1] < a[2][2]) return unit({a[0][2] + a[2][0], a[1][2] + a[2][1], 1 + a[2][2] - a[0][0] - a[1][1], a[1][0] - a[0][1]});
  if (a[0][0] < a[1][1]) return unit({a[0][1] + a[1][0], 1 + a[1][1] - a[0][0] - a[2][2], a[1][2] + a[2][1], a[0][2] - a[2][0]});
  return unit({1 + a[0][0] - a[1][1] - a[2][2], a[0][1] + a[1][0], a[0][2] + a[2][0], a[2][1] - a[1][2]});
}
Stance taken_apart(Affine a) {
  Stance s;
  const auto column = [&](size_t k) { return std::sqrt(a[0][k] * a[0][k] + a[1][k] * a[1][k] + a[2][k] * a[2][k]); };
  s.scale = {column(0), column(1), column(2)};
  s.at = {a[0][3], a[1][3], a[2][3]};
  for (auto& row : a) row[0] /= s.scale.x, row[1] /= s.scale.y, row[2] /= s.scale.z;
  s.turn = turn_of(a);
  return s;
}

}  // namespace

struct HelperBones::Walk {
  const HelperBones& body;
  std::span<Stance> bones;
  const Joints& j = body.joints_;
  // What a rule leaves for later ones; left, right.
  std::array<Point, 2> arm{}, thigh{}, belly{}, hem{};  // swings of the upper arms (from 45 degrees down) and thighs; where the belly and the hem were put
  float legs_apart = 0;                                 // knee from knee, in centimetres more than at rest

  const Point& at(int bone) const { return bones[size_t(bone)].at; }
  Rotation as_at_rest(int bone) const {  // how it would be turned if it followed the bone it hangs on
    const int p = body.parent_[size_t(bone)];
    return p < 0 ? body.hangs_[size_t(bone)] : bones[size_t(p)].turn * body.hangs_[size_t(bone)];
  }
  Rotation turn(int bone) const { return unit(inverse(as_at_rest(bone)) * bones[size_t(bone)].turn); }  // against that
  Point angles(int bone) const { return angles_of(turn(bone)); }
  float apart(const Point& a, int bone) const { return length(a - at(bone)) / kCentimetre; }
};

namespace {
using Walk = HelperBones::Walk;
using Rule = HelperBones::Rule;
constexpr auto& within = std::clamp<float>;
constexpr Point kOne{1, 1, 1};

Point set_on(const Stance& parent, const Stance& own) { return parent.at + turned(parent.turn, own.at * parent.scale); }

// --- Shoulder and arm ---

void deltoid(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(r.parent);
  p.turn = w.as_at_rest(r.parent) * lessened(w.turn(r.parent), 1, 1, 0.15f);
  const float v = a.y + (r.right ? -45 : 45), out = r.right ? v : -v;
  own.turn = own.turn * about_z(-0.5f * a.z) * about_y(-0.4f * v) * about_x(0.2f * a.x);
  own.at.z += (r.right ? within(-0.08f * v, 0, 4.5f) : within(-0.08f * v, -4.5f, 0)) * kCentimetre;
  const float wide = within(1 - 0.002f * out, 1, 1.6f);
  own.scale = own.scale * Point{within(1 - 0.005f * out, 0.55f, 1), wide, wide};
}
void back(Walk& w, const Rule& r, Stance&, Stance& own) { own.scale.x *= within(1 - std::fabs(w.angles(r.parent).z) * 0.015f, 0.4f, 1); }
// As the upper arm is turned, but with only a share of its twist.
Rotation with_twist(const Walk& w, int bone, float share) {
  const Point a = w.angles(bone);
  return w.as_at_rest(bone) * of_angles({angles_of(lessened(w.turn(bone), 1, 1, share)).x, a.y, a.z});
}
void upper_arm(Walk& w, const Rule& r, Stance& p, Stance& own) {
  p.turn = with_twist(w, r.parent, 0.6f);
  Point s = swings(w.turn(r.parent));
  own.scale = own.scale * Point{1, within(1 + (r.right ? 0.001f : -0.001f) * s.z, 1, 1.2f), within(1 + std::fabs(0.002f * s.z), 1, 1.2f)};
  s.x += r.right ? -45 : 45;
  w.arm[r.right] = s;
}
void upper_arm_skin(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point s = w.arm[r.right];
  p.turn = with_twist(w, r.parent, 0.725f);
  const float bent = std::max(w.angles(w.j.forearm[r.right]).z - 45, 0.0f);
  own.at.y += within((r.right ? -0.02f : 0.02f) * s.z, -1.4f, 0) * kCentimetre;
  own.turn = own.turn * about_z(-0.05f * std::fabs(s.z));
  const float side = (r.right ? std::max(s.x, 0.0f) : std::min(s.x, 0.0f)) + 0.0025f * bent;
  own.scale = own.scale * Point{1, within(1 + side, 1, 1.15f), within(1 + 0.002f * bent, 1, 1.1f)};
}
void upper_arm_skin_top(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const float twist = w.arm[r.right].z, much = std::fabs(twist);
  p.scale = kOne;
  p.turn = with_twist(w, r.parent, 0.3f);
  own.at = own.at + Point{0, (r.right ? -0.015f : 0.015f) * twist * kCentimetre, (r.right ? 0.015f : -0.015f) * much * kCentimetre};
  const float wide = within(1 + 0.001f * much, 1, 1.05f);
  own.scale = own.scale * Point{1, wide, r.right ? 1 : wide};  // the right arm is not widened here in the original
}
void sleeve(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point s = w.arm[r.right];
  const float much = std::fabs(s.z), out = r.right ? s.x : -s.x;
  p.scale = kOne;
  p.turn = with_twist(w, r.parent, 0.3f);
  own.at.x += within(0.1f * (r.right ? -s.x : s.x) * -1, -3, 0) * kCentimetre;
  own.at.z += (r.right ? within(-0.04f * s.x, 0, 2) : within(-0.04f * s.x, -2, 0)) * kCentimetre;
  own.turn = own.turn * about_y(r.right ? std::max((7 * s.x + much) * -0.03f, -5.0f) : std::min((much - 7 * s.x) * 0.03f, 5.0f));
  own.scale.y *= std::max((out + much) * 0.001f + 1, 1.0f);
}
// The six pieces at the lower edge of a sleeve keep off the arm: the nearer one of the points on the arm is, the further a piece is pushed.
void sleeve_edge(Walk& w, const Rule& r, Stance&, Stance& own) {
  constexpr float kAllowance[2][6] = {{3.75f, 2.6f, 3.6f, 3.9f, 2.1f, 3.5f}, {2.82f, 2.82f, 3.2f, 3.8f, 2.7f, 3.6f}};  // for the point below the piece itself
  constexpr float kNear[2][6] = {{4, 4, 4, 4, 4, 3.5f}, {3.9f, 3.9f, 4, 4, 4, 4}};
  constexpr float kY[2][6] = {{4.35f, 0, -5.5f, -5.8f, 0, 5.2f}, {4, 0, -5.6f, -7.4f, 0, 5.5f}}, kZ[2][6] = {{-0.1f, -3.35f, -1.6f, 4.7f, 8.3f, 5}, {1.1f, 3.2f, 1.2f, -5.2f, -9, -4.6f}};
  constexpr float kPushY[6] = {-0.3f, 0, 0.3f, 0.3f, 0, -0.3f}, kPushZ[2][6] = {{0.3f, 0.3f, 0.3f, -0.3f, -0.3f, -0.3f}, {0.3f, -0.3f, 0.3f, -0.3f, -0.3f, -0.3f}};
  const size_t n = size_t(r.number), side = r.right;
  float nearest = 1e9f;
  for (size_t k = 0; k < 6; ++k)
    nearest = std::min(nearest, length(w.at(w.j.sleeve_tip[side][n]) - w.at(w.j.arm_target[side][k])) + (k == n ? kAllowance[side][n] * kCentimetre : 0));
  const float in = nearest - kNear[side][n] * kCentimetre;
  own.at.y = kY[side][n] * kCentimetre, own.at.z = kZ[side][n] * kCentimetre;
  if (in <= 0) own.at.y = kPushY[n] == 0 ? 0 : own.at.y + kPushY[n] * in, own.at.z += kPushZ[side][n] * in;
  const Point s = w.arm[side];
  if (n == 3) own.turn = own.turn * about_z(within(-0.2f * std::fabs(s.x), -4, 0));
  if (n == 5) own.turn = own.turn * about_z(within(0.2f * std::fabs(s.x + s.y), 0, 3));
}
void trapezius(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const int shoulder = w.j.shoulder[r.right];
  const Point a = w.angles(shoulder);
  constexpr Rotation kBase{0.478096f, 0.520984f, -0.478096f, 0.520983f};
  const Rotation before = r.right ? Rotation{0, 0.707107f, 0.707107f, 0} : Rotation{0.707107f, 0, 0, 0.707107f};
  const Rotation behind = r.right ? Rotation{0.0121f, 0.203484f, 0.05811f, 0.977277f} : Rotation{-0.0121f, -0.203484f, 0.05811f, 0.977277f};
  p.scale = kOne;
  own.turn = kBase * before * w.turn(shoulder) * behind * about_z(-0.6f * a.z) * about_y(r.right ? within(a.y, -20, 0) : within(a.y, 0, 20));
  own.scale.x *= within((r.right ? a.z + a.y : a.z - a.y) * 0.01f + 1, 0, 1);
}
void clavicle(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(w.j.shoulder[r.right]);
  p.scale = kOne;
  own.turn = own.turn * of_angles({a.x, 0.5f * a.y, 0.95f * a.z}) * about_z(-0.5f * a.z);
  own.scale.x *= within(1 + (r.right ? a.y - 0.5f * a.z : -(a.y + 0.5f * a.z)) * 0.005f, 0, 1);
}
void pectoral(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(w.j.shoulder[r.right]);
  const float far = w.apart(set_on(p, own), w.j.forearm[r.right]);
  p.scale = kOne;
  own.at.y -= std::min(-0.05f * a.z, 1.5f) * kCentimetre;
  own.turn = own.turn * about_z(0.15f * a.z) * about_y(0.15f * a.y) * about_z(within(0.2f * a.z, 0, 10)) *
             about_y(r.right ? within((far - 42.749f) * -0.8f, -20, 0) : within((far - 42.749f) * 0.8f, 0, 20));
  own.scale.x *= within((far - (r.right ? 20.0544f : 20.0654f)) * 0.075f + 1, 0, 1);
}
void scapula(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point here = set_on(p, own);
  p.scale = kOne;
  own.turn = own.turn * about_z(within((w.apart(here, w.j.arm[r.right]) - 19.036f) * 5, -30, 20));
  own.scale.x *= within((w.apart(here, w.j.forearm[r.right]) - 37.561f) * 0.015f + 1, 0.75f, 1);
}
void under_arm(Walk& w, const Rule& r, Stance&, Stance& own) {
  // Where the elbow is, as seen from the chest.
  const Stance& chest = w.bones[size_t(w.j.chest)];
  const Point seen = turned(inverse(chest.turn), w.at(w.j.forearm[r.right]) - chest.at);
  const float x = seen.x / chest.scale.x / kCentimetre + 0.077f, low = (seen.y / chest.scale.y / kCentimetre + 0.009f) * 0.3f + 1;
  own.at.x += 0.1f * x * kCentimetre;
  own.turn = own.turn * about_x(within(x, 0, 45)) * about_y(within((low - 1) * 5, 0, 90));
  own.scale.z = 1;
  if (low > 0) return;
  const float down = std::max(low, -5.5f);
  own.at.y += down * kCentimetre;
  own.at.z += down * (r.right ? 0.4f : -0.4f) * kCentimetre;
  own.scale.z = within(1 + 0.2f * down, 0.3f, 1);
}
void under_arm_back(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float up = w.arm[r.right].y;
  own.at = own.at + Point{within((w.angles(r.parent).z - 0.8f * up) * -0.075f, -5.3f, 0) * kCentimetre, within(0.1f * up, -3.5f, 0) * kCentimetre,
                          (r.right ? within(-0.1f * up, 0, 4) : within(0.1f * up, -4, 0)) * kCentimetre};
  own.scale.y = within(1 + 0.01f * up, 0.15f, 1);
}
void elbow(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float bent = w.angles(r.parent).z;
  own.turn = about_z(-0.6f * bent) * own.turn;
  own.at.y += within(-0.01f * bent, -0.8f, 0) * kCentimetre;
  own.scale.x *= within(1 + 0.01f * bent, 1, 1.85f);
}
void forearm(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float twist = w.angles(w.j.hand[r.right]).x;
  own.at.y += twist * (r.right ? -0.006f : 0.006f) * kCentimetre;
  own.turn = own.turn * about_x(0.65f * twist);
}
void forearm_top(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float twist = w.angles(w.j.hand[r.right]).x, wide = within(1 + std::fabs((0.7f * w.angles(r.parent).z + twist) * 0.001f), 1, 1.2f);
  own.turn = own.turn * about_x(0.25f * twist);
  own.scale = own.scale * Point{1, wide, wide};
}
void wrist(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(r.parent);
  p.turn = w.as_at_rest(r.parent) * of_angles({a.x, 0.5f * a.y, 0.5f * a.z});
  own.at.y += 0.03f * a.z * kCentimetre;
  own.scale = own.scale * Point{std::max(1 + (r.right ? -0.01f : 0.01f) * a.y, 1.0f), 1, within(1 - 0.007f * std::fabs(a.y), 0.4f, 1)};
}

// --- Neck and chest ---

void neck_back(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(r.parent);
  p.turn = w.as_at_rest(r.parent) * of_angles({0, 0.5f * a.y, 0.7f * a.z});
  own.at.y += std::max(0.07f * a.z, -1.2f) * kCentimetre;
  own.turn = own.turn * about_z(within(0.55f * a.z, -15, 35));
  own.scale.x *= within(1 + 0.015f * w.angles(w.j.neck).z, 1, 1.2f);
}
void neck_front(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(r.parent);
  p.turn = w.as_at_rest(r.parent) * of_angles({0.5f * a.x, 0.5f * a.y, 0.5f * a.z});
  own.at.z += within((0.6f * a.y + a.x) * -0.03f, -1.5f, 1.5f) * kCentimetre;
}
void collar(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point neck = w.angles(w.j.neck), shoulder = w.angles(w.j.shoulder[r.right]);
  const float wide = std::max(w.bones[size_t(w.j.neck)].scale.z - 1, 0.0f) * 5, aside = -0.015f * shoulder.y - 0.06f * neck.y;
  p.scale = kOne;
  own.at.y += std::max(0.05f * neck.z, -2.5f) * kCentimetre;
  own.at.z += (r.right ? std::max(aside, 0.0f) + wide : std::min(aside, 0.0f) - wide) * kCentimetre;
  own.turn = own.turn * about_z(std::min(-neck.z, 15.0f)) * about_y(std::min(r.right ? neck.y : -neck.y, 0.0f));
}
void rib(Walk& w, const Rule& r, Stance&, Stance& own) {
  const Point a = w.angles(r.parent), shoulder = w.angles(w.j.shoulder[r.right]);
  const float side = (shoulder.y - 0.7f * a.x / kDegree) * -0.075f;  // the original takes the one angle in degrees and the other in radians
  own.at.x += within((r.right ? -0.1f : 0.1f) * shoulder.y, 0, 3) * kCentimetre;
  own.at.z += (r.right ? within(side, 0, 3) : within(side, -3, 0)) * kCentimetre;
  own.turn = own.turn * about_z(-0.75f * a.z) * about_y((r.right ? -1.5f : 1.5f) * a.y);
}

// --- Belly ---

void belly(Walk& w, const Rule& r, Stance&, Stance& own) {
  const bool side = r.right;
  const float sign = side ? -1 : 1, lean = w.angles(w.j.belly).z, twist = std::fabs(w.angles(w.j.chest).x);
  const float near = sign * w.angles(w.j.shoulder[side]).y, far = -sign * w.angles(w.j.shoulder[!side]).y;  // arms brought forward
  const float leg = w.thigh[side].y, other = w.thigh[!side].y;                                              // legs raised
  const float swell = within((((leg - 45) * 0.6f - within((other - 45) * 0.2f, 0, 7)) - 5) * 0.1f, 0, 7);
  const Point to{within(0.075f * near, 0, 6) + within(0.02f * far, 0, 3) + swell, within(-2 - 0.175f * lean, 0, 1),
                 sign * within((within(near, 0, 20) - 0.7f * twist - within((leg - 20) * 0.35f, 0, 100)) * -0.065f, 0, 2.5f)};
  w.belly[side] = to;
  own.at = own.at + to * Point{kCentimetre, kCentimetre, kCentimetre};
  own.turn = own.turn * about_z(-0.5f * to.x) * about_y(sign * within(0.1f * leg, 0, 3));
  own.scale.y = own.scale.z = 1;
}
void belly_middle(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float lean = w.angles(r.parent).z;
  own.at.x = std::max((w.belly[0].x + w.belly[1].x) * 0.5f, 0.0f) * kCentimetre;
  own.turn = own.turn * about_z(within(-0.5f * lean, 0, 40));
  own.scale = own.scale * Point{within(0.1f * lean + 7.5f, 0.1f, 1), within(1 - (lean - within((w.thigh[0].y + w.thigh[1].y) * 0.5f, 0, 10)) * 0.015f, 1, 1.6f), 1};
}
void belly_front(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float sign = r.right ? -1 : 1, out = w.belly[r.right].x, other = w.thigh[!r.right].y;
  const Point a = w.angles(w.j.thigh[r.right]);
  const float side = sign * a.y;
  own.at = {within((((a.z + 0.1f * side) - 3 * out) - std::max(0.8f * other, 0.0f)) * -0.05f + 5.137f, 2.5f, 5.137f) * kCentimetre, 12.656f * kCentimetre, sign * 0.283f * kCentimetre};
  own.turn = own.turn * about_z(within(((a.z - std::max(3 * out, 0.0f)) + within(0.2f * w.angles(w.j.belly).z, -30, 0)) * 0.6f, 0, 30)) *
             about_y(sign * std::min((side + 0.25f * a.z) * 0.5f, 15.0f));
  own.scale.x = within(1 - (((a.z + side) - within(0.4f * other, 0, 90)) - 2 * out) * 0.012f, 0.3f, 1);
}
void belly_side(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float sign = r.right ? -1 : 1, out = w.belly[r.right].x;
  const Point a = w.angles(w.j.thigh[r.right]);
  const float side = sign * a.y, twist = 0.15f * w.angles(w.j.chest).x;
  own.at = {5.972f * kCentimetre, 1.249f * kCentimetre, (r.right ? within(twist + 10.054f, 9, 10.054f) : within(twist - 10.054f, -10.054f, -9)) * kCentimetre};
  own.turn = own.turn * about_z(within((a.z - within((out - 2) * 10, 0, 10)) * 0.5f, -15, 20)) * about_y(sign * std::max(side, 0.0f));
  own.scale.x = within(1 - ((0.6f * std::fabs(a.z) + side) + (r.right ? 2 : -2) * out) * 0.01f, 0.5f, 1);  // the two sides differ in the original
}
void belly_back(Walk& w, const Rule& r, Stance&, Stance& own) {
  const Point a = w.angles(w.j.thigh[r.right]);
  own.at = {std::min(0.1f * a.z + 4.932f, 4.932f) * kCentimetre, std::min(-11.354f - 0.03f * a.z, -11.354f) * kCentimetre, (r.right ? 1.889f : -1.889f) * kCentimetre};
  own.turn = own.turn * about_z(std::min(1.5f * a.z, 0.0f)) * about_y((r.right ? -1.0f : 1.0f) * std::fabs(a.y));
  own.scale.x = 1 - within((std::fabs(0.1f * a.z) + (w.belly[r.right].x - 1)) * 0.03f, 0, 0.5f);
}

// --- Leg and shorts ---

void knee(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(r.parent);
  p.scale = kOne;
  p.turn = w.as_at_rest(r.parent) * of_angles({0, a.y, 0.7f * a.z});
  own.at.y += within(-1.3f - 0.04f * a.z, 0.653f, 3) * kCentimetre;
  own.turn = own.turn * about_z(within(-100 - 0.8f * a.z, 0, 30));
}
void knee_back(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(r.parent);
  p.scale = kOne;
  p.turn = w.as_at_rest(r.parent) * of_angles({a.x, a.y, 0.45f * a.z});
  own.scale.x *= std::max(1 - 0.012f * a.z, 1.0f);
}
void shorts(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const int thigh = w.j.thigh[r.right];
  const float up = w.angles(thigh).z, more = w.apart(set_on(p, own), w.j.leg[r.right]) - 49.527f;
  constexpr Rotation kBase{-0.541675f, -0.454519f, -0.541675f, 0.454519f};
  const Rotation before = r.right ? Rotation{0.478751f, -0.520382f, -0.478651f, 0.520474f} : Rotation{0.478651f, -0.520474f, -0.478751f, 0.520382f};
  const Rotation behind = r.right ? Rotation{-0.004514f, 0.007284f, -0.003248f, 0.999958f} : Rotation{0.004514f, -0.007284f, -0.003248f, 0.999958f};
  own.at.y += within(-0.1f * more, 0, 3) * kCentimetre;
  own.turn = kBase * before * lessened(w.turn(thigh), 0.2f, 0, 0) * behind * about_z(std::max(1.25f * up, 0.0f)) * about_y(within(-more - 7, 0, 15));
  own.scale = own.scale * Point{within(0.05f * more + 1, 0.2f, 1), within(1 - 0.01f * up, 0.1f, 1), 1};
}
void hip(Walk& w, const Rule& r, Stance& p, Stance& own) {
  p.turn = w.as_at_rest(r.parent) * lessened(w.turn(r.parent), 0.15f, 0.2f, 0);
  own.scale.x *= within(1 + std::fabs(0.002f * w.angles(r.parent).z), 1, 1.75f);
}
void thigh_main(Walk& w, const Rule& r, Stance& p, Stance& own) {
  p.turn = w.as_at_rest(r.parent) * lessened(w.turn(r.parent), 1, 1, 0.4f);
  own.at.y = 0;
  own.scale.z *= std::min(1 - (1.5f * w.angles(w.j.leg[r.right]).z + std::max(w.angles(r.parent).z, 0.0f)) * 0.002f, 1.2f);
}
void thigh(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float a = w.angles(r.parent).y, other = w.angles(w.j.thigh[!r.right]).y;
  own.at.z += (r.right ? within((a - std::min(other, 0.0f)) * 0.04f, 0, 2.4f) : within((a - std::max(other, 0.0f)) * 0.04f, -2.4f, 0)) * kCentimetre;
  own.turn = own.turn * about_y(r.right ? within(-0.4f * a, 0, 10) : within(-0.4f * a, -10, 0));
}
void hem(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point s = w.hem[r.right] = w.thigh[r.right];
  p.scale = kOne;
  p.turn = w.as_at_rest(r.parent) * lessened(w.turn(r.parent), 1, 1, 0.5f);
  const float apart = w.legs_apart = w.apart(w.at(w.j.leg[0]), w.j.leg[1]) - 28.254f, lower = std::max(-0.07f * s.y, 0.0f);
  const float twist = r.right ? within((std::fabs(s.z) + lower + std::max(0.2f * s.x, 0.0f)) * -0.5f, -2, 0) : within(((s.z - lower) - std::max(-0.2f * s.x, 0.0f)) * -0.5f, 0, 2);
  own.turn = own.turn * about_z(within(0.06f * apart, 0, 8)) * about_y(twist);
  const float wide = within(1 + std::max((w.angles(w.j.leg[r.right]).z + 75) * -0.0025f, 0.0f), 1, 1.09f);
  own.scale = own.scale * Point{within(1.15f - 0.01f * apart, 0.75f, 1), wide, wide};
}
void hem_front(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float up = w.angles(w.j.thigh[r.right]).z, side = w.hem[r.right].x, down = within(up, -90, 0);
  own.turn = own.turn * about_z(within(-0.1f * up, 0, 2)) * about_y(r.right ? within(-(std::fabs(side) + down) - 7, -7, 0) : within((side - down) + 7, 0, 7));
}
void hem_inside(Walk& w, const Rule& r, Stance&, Stance& own) {
  const Point s = w.hem[r.right];
  own.at.x = within((r.right ? 0.15f : -0.15f) * s.x + 15.5f, 8, 15.5f) * kCentimetre;
  own.at.y = within(0.05f - 0.05f * s.y, -3, 0.05f) * kCentimetre;
  own.scale.x = within(1.15f - 0.01f * w.legs_apart, 0.7f, 1);
}
void hem_back(Walk& w, const Rule& r, Stance&, Stance& own) {
  const float twist = 0.15f * w.hem[r.right].z;
  own.at.y = -15 * kCentimetre;
  own.turn = own.turn * about_y(r.right ? within(twist, -10, 0) : within(twist, 0, 10));
  own.scale.x = within(1.15f - 0.01f * w.legs_apart, 0.7f, 1);
}
void hem_outside(Walk& w, const Rule& r, Stance&, Stance& own) {
  const Point s = w.hem[r.right];
  own.at.z += (r.right ? within((std::fabs(s.y) - 8 * s.z) * -0.02f - 0.114f, -2, -0.114f) : within((std::fabs(8 * s.z) + s.y) * 0.02f + 0.231f, 0.23f, 1)) * kCentimetre;
}
void lower_leg(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const float a = w.angles(w.j.leg[r.right]).z;
  p.scale = kOne;
  own.at.y += within(0.1f * a, 0, 3.5f) * kCentimetre;
  own.turn = own.turn * about_z(std::min((within(a, -180, -70) + 70) * 1.1f + (within(a, -25, 25) + (within(a, -70, -25) + 25) * 1.08f), 25.0f));
  own.scale.x *= within(1 + 0.001f * a, 0.9f, 1);
}
void foot(Walk& w, const Rule& r, Stance& p, Stance& own) {
  const Point a = w.angles(r.parent);
  const float side = (0.6f * a.y + a.x) * -0.1f;
  p.turn = w.as_at_rest(r.parent) * of_angles({0.5f * a.x, 0.5f * a.y, 0.25f * a.z});
  own.at.x += std::min(0.075f * a.z, 3.0f) * kCentimetre;
  own.at.z += (r.right ? within(side, -2, 0) : within(side, 0, 2)) * kCentimetre;
}
void toe(Walk& w, const Rule& r, Stance&, Stance& own) {  // bends where it would go into the ground
  const float below = w.at(w.j.toe_tip[r.right]).y / -0.1f;
  if (below > 0) own.turn = own.turn * about_z(std::min(std::asin(std::min(below, 1.0f)), 0.61086524f) * kDegree);
}

// In the order of the original; a star stands for l and r. First what other rules need.
struct Row { const char *own, *parent; decltype(Rule::act) act; bool grown = true, apart = false, plain_turn = false; };
constexpr Row kRows[] = {
    {"dsk_deltoid_*", "sk_upperarm_*", deltoid, false, true},
    {"dsk_back", "sk_belly", back},
    {"dsk_upperarm_*", "sk_upperarm_*", upper_arm, false, true},
    {"dsk_upperarm_skin_*", "sk_upperarm_*", upper_arm_skin, false, true},
    {"dsk_upperarm_skin_t_*", "sk_upperarm_*", upper_arm_skin_top, false, true},
    {"dsk_sleeve_*", "sk_upperarm_*", sleeve},
    {"pos_arm_target_0#_*", "dsk_upperarm_skin_*", nullptr},
    {"tip_dsk_pos_sleeve_0#_*", "dsk_sleeve_*", nullptr},
    {"dsk_sleeve_0#_*", "dsk_sleeve_*", sleeve_edge},
    {"dsk_trapezius_*", "sk_chest", trapezius, true, true},
    {"dsk_wrist_*", "sk_hand_*", wrist},
    {"dsk_elbow_*", "sk_forearm_*", elbow, true, true},
    {"dsk_forearm_*", "sk_forearm_*", forearm},
    {"dsk_forearm_t_*", "sk_forearm_*", forearm_top, false},
    {"dsk_neckback", "sk_head", neck_back},
    {"dsk_scm", "sk_neck", neck_front},
    {"dsk_collar_*", "sk_chest", collar},
    {"dsk_clavicle_*", "sk_chest", clavicle, true, true},
    {"dsk_sternum_*", "sk_chest", rib},
    {"dsk_underarm_*", "sk_chest", under_arm},
    {"dsk_underarm_ba_*", "sk_shoulder_*", under_arm_back},
    {"dsk_pectoralis_*", "sk_chest", pectoral, true, true},
    {"dsk_scapula_*", "sk_chest", scapula, true, true},
    {"dsk_pos_belly_*", "dsk_hip", belly, true, true},
    {"dsk_belly_scale", "sk_belly", belly_middle},
    {"dsk_belly_f_*", "dsk_pos_belly_*", belly_front},
    {"dsk_belly_o_*", "dsk_pos_belly_*", belly_side},
    {"dsk_belly_ba_*", "dsk_pos_belly_*", belly_back},
    {"dsk_knee_*", "sk_leg_*", knee},
    {"dsk_kneeback_*", "sk_leg_*", knee_back},
    {"dsk_pants_*", "dsk_hip", shorts, true, true},
    {"dsk_hip_*", "sk_thigh_*", hip, true, true},
    {"dsk_thighmain_*", "sk_thigh_*", thigh_main},
    {"dsk_thigh_*", "sk_thigh_*", thigh},
    {"dsk_hem_*", "sk_thigh_*", hem, true, true},
    {"dsk_hem_o_*", "dsk_hem_*", nullptr},
    {"dsk_hem_f_*", "dsk_hem_*", hem_front},
    {"dsk_hem_i_*", "dsk_hem_*", hem_inside, true, true},
    {"dsk_hem_ba_*", "dsk_hem_*", hem_back},
    {"dsk_hem_o_fake_*", "dsk_hem_o_*", hem_outside},
    {"dsk_hem_i_fake_*", "dsk_hem_i_*", nullptr},
    {"dsk_leg_*", "sk_thigh_*", lower_leg, true, true},
    {"dsk_foot_*", "sk_foot_*", foot},
    {"tip_dsk_toe_*", "sk_foot_*", nullptr},
    {"dsk_toe_*", "sk_foot_*", toe},
    {"dsk_ear_t_*", "sk_head", nullptr, false, false, true},
    {"dsk_ear_b_*", "sk_head", nullptr, false, false, true},
    {"dsk_earlobe_*", "dsk_ear_b_*", nullptr, false, false, true},
};

}  // namespace

HelperBones::HelperBones(const skl::Skeleton& body) {
  const auto bone = [&](std::string name, bool right, int number = 0) {
    for (char& c : name) c = c == '*' ? (right ? 'r' : 'l') : c == '#' ? char('1' + number) : c;
    const int at = body.find(name);
    if (at < 0) throw std::runtime_error("the players' skeleton has no " + name);
    return at;
  };
  for (const skl::Bone& b : body.bones) {
    rest_.push_back({{1, 1, 1}, rotation_of(b.rest), {b.rest[0][3], b.rest[1][3], b.rest[2][3]}});
    parent_.push_back(b.parent);
  }
  for (size_t b = 0; b < rest_.size(); ++b) hangs_.push_back(parent_[b] < 0 ? rest_[b].turn : inverse(rest_[size_t(parent_[b])].turn) * rest_[b].turn);

  joints_.hip = bone("dsk_hip", false), joints_.belly = bone("sk_belly", false), joints_.chest = bone("sk_chest", false), joints_.neck = bone("sk_neck", false), joints_.head = bone("sk_head", false);
  for (const bool right : {false, true}) {
    const auto two = [&](std::array<int, 2>& to, const char* name) { to[right] = bone(name, right); };
    two(joints_.shoulder, "sk_shoulder_*"), two(joints_.arm, "sk_upperarm_*"), two(joints_.forearm, "sk_forearm_*"), two(joints_.hand, "sk_hand_*");
    two(joints_.thigh, "sk_thigh_*"), two(joints_.leg, "sk_leg_*"), two(joints_.foot, "sk_foot_*"), two(joints_.toe_tip, "tip_dsk_toe_*");
    hangs_[size_t(joints_.arm[right])] = {};  // the original measures an upper arm from straight on with the shoulder, not from how the model was built
    for (int n = 0; n < 6; ++n) joints_.sleeve_tip[right][size_t(n)] = bone("tip_dsk_pos_sleeve_0#_*", right, n), joints_.arm_target[right][size_t(n)] = bone("pos_arm_target_0#_*", right, n);
  }
  for (const Row& row : kRows) {
    const std::string_view name = row.own;
    const int sides = name.find('*') == name.npos ? 1 : 2, numbers = name.find('#') == name.npos ? 1 : 6;
    for (int n = 0; n < numbers; ++n) for (int side = 0; side < sides; ++side) {
      Rule r{row.act, bone(row.own, side, n), bone(row.parent, side, n), side == 1, n, row.grown, row.apart, row.plain_turn, {}};
      const Stance &own = rest_[size_t(r.own)], &parent = rest_[size_t(r.parent)];
      r.hangs = {{1, 1, 1}, inverse(parent.turn) * own.turn, turned(inverse(parent.turn), own.at - parent.at)};
      rules_.push_back(r);
    }
  }
}

void HelperBones::follow(std::span<Stance> bones, std::span<const Point> grow) const {
  Walk w{*this, bones};
  for (const bool right : {false, true}) w.thigh[right] = swings(w.turn(joints_.thigh[right]));
  for (const Rule& r : rules_) {
    Stance parent = bones[size_t(r.parent)], own = r.hangs;
    own.scale = bones[size_t(r.own)].scale;
    if (r.act) r.act(w, r, parent, own);
    if (r.grown && !grow.empty()) parent.scale = parent.scale * grow[size_t(r.parent)];  // also where the rule has put the parent's own scale aside
    Stance& out = bones[size_t(r.own)];
    if (r.apart) out = {parent.scale * own.scale, unit(parent.turn * own.turn), set_on(parent, own)};
    else {
      out = taken_apart(after(spread(parent), spread(own)));
      if (r.plain_turn) out.turn = unit(parent.turn * own.turn);
    }
  }
}

}  // namespace pes::scene
