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
  const struct { scene::Moment when; double high, round; } known[] = {  // degrees; 0x141953B50 run in the emulator
      {{59.58226, 30.13362, 94.8, 3, 2020, 8, 20, 16 + 50 / 60.0}, 27.5292, 151.6983},  // the captured match by day: 27.53 and 151.7
      {{41.381, 2.1227, 69, 1, 2019, 2, 6, 15}, 26.7071, 141.5634},
      {{-22.9122, -43.2302, 20, -3, 2016, 1, 31, 9.5}, 52.9026, 70.0353},
      {{52.314, 4.942, 60, 1, 2019, 12, 11, 13}, 13.1914, 126.2095}};
  for (const auto& k : known) {
    const scene::Point to = scene::sun_at(k.when);
    const double degrees = 180 / std::numbers::pi, round = std::atan2(to.x, -to.z) * degrees;
    CHECK(std::abs(std::asin(to.y) * degrees - k.high) < 0.0005 && std::abs(round - k.round) < 0.0005);
  }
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
