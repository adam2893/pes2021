// The sun of a stadium: its place against the original's own almanac (run in the emulator), and the boxes its shadows are drawn from.
#include "scene/sunlight.h"

#include <cmath>
#include <cstdio>
#include <numbers>

using namespace pes;

namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

float dot(const scene::Point& a, const scene::Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

void place() {
  const struct { scene::Moment when; scene::Point there; float off; } known[] = {  // 0x141953B50, before the stadium's own turn
      {{41.381, 2.1227, 0, 1, 2019, 3, 6, 16}, {-0.6924f, 0.4698f, 0.5476f}, 0.35f},
      {{52.314, 4.942, 0, 1, 2019, 3, 11, 14}, {-0.2962f, 0.5310f, 0.7939f}, 0.35f},
      {{-22.891, -43.228, 0, -3, 2019, 4, 28, 15}, {-0.7126f, 0.4991f, -0.4931f}, 1.0f}};
  for (const auto& k : known) {
    const float apart = std::acos(std::min(1.0f, dot(scene::sun_at(k.when), k.there))) * 180 / std::numbers::pi_v<float>;
    CHECK(apart < k.off);
  }
  // A captured match by day: 151.7 degrees round and 27.5 high, at a stadium turned by 80 degrees.
  scene::Moment there = known[0].when;
  there.north = 80;
  CHECK(dot(scene::sun_at(there), {0.4204f, 0.4622f, 0.7808f}) > std::cos(0.6f * std::numbers::pi_v<float> / 180));
}

void colour() {  // and its light
  const auto c = scene::sun_through_air({0.4204f, 0.4622f, 0.7808f}, 150000);
  const float captured[] = {378.99f, 287.243f, 141.855f};
  for (size_t i = 0; i < 3; ++i) CHECK(std::abs(c[i] / captured[i] - 1) < 0.02f);
  const auto low = scene::sun_through_air({1, 0.1f, 0}, 150000);
  CHECK(low[0] < c[0] && low[2] / low[0] < c[2] / c[0]);
}

void boxes() {
  scene::Camera c;
  c.eye = {-55.3972f, 38.4985f, 91.6275f};
  c.target = {c.eye.x + 0.473995f, c.eye.y - 0.262378f, c.eye.z - 0.840527f};
  c.angle = 2 * std::atan(0.545465f) * 180 / std::numbers::pi_v<float>;
  const scene::Point sun{0.4204f, 0.4622f, 0.7808f};
  const auto near = scene::near_sun(c, 0.969716f / 0.545465f, sun, 1024);
  const float captured[] = {40.42f, 89.66f, 168.97f};
  for (size_t i = 0; i < 3; ++i) {
    const auto& r = near[i][0];
    const float half = 1 / std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    CHECK(std::abs(half / captured[i] - 1) < 0.005f);
    const float far = i == 0 ? 20.0f : i == 1 ? 50.0f : 100.0f;  // on the line of sight, inside the slice
    const scene::Point at{c.eye.x + 0.473995f * far, c.eye.y - 0.262378f * far, c.eye.z - 0.840527f * far}, in = scene::moved(near[i], at);
    CHECK(std::abs(in.x) < 1 && std::abs(in.y) < 1 && in.z > 0 && in.z < 1);
    const scene::Point nearer = scene::moved(near[i], {at.x + sun.x, at.y + sun.y, at.z + sun.z});
    CHECK(nearer.z > in.z && std::abs(nearer.x - in.x) < 1e-4f && std::abs(nearer.y - in.y) < 1e-4f);
  }
  const auto far = scene::far_sun(sun);
  const auto half = [&](size_t i) { return 1 / std::sqrt(far[i][0] * far[i][0] + far[i][1] * far[i][1] + far[i][2] * far[i][2]); };
  CHECK(std::abs(half(0) - 173.72f) < 0.3f && std::abs(half(1) - 98.74f) < 0.5f && std::abs(half(2) - 316.2f) < 0.6f);
  const scene::Point middle = scene::moved(far, {0, 25, 0});
  CHECK(std::abs(middle.x) < 1e-4f && std::abs(middle.y) < 1e-4f && std::abs(middle.z - 0.5f) < 1e-4f);
}
}  // namespace

int main() {
  place();
  colour();
  boxes();
  std::puts(failures ? "failed" : "ok");
  return failures != 0;
}
