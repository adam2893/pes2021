// Ball constants decoder and ball motion on made-up constants: no game data. Bit-exact comparison with the original functions is
// ball_motion_replay_test.cpp's job; these cases pin the behaviour a reader can check by hand.
#include <bit>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

#include "match/ball_motion.h"

using namespace pes::match;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
constexpr size_t kFields = 65, kArrays = 24;
constexpr size_t kArrayFields[kArrays] = {5, 6, 10, 14, 15, 16, 17, 18, 19, 20, 21, 27, 28, 29, 30, 31, 32, 33, 39, 41, 48, 49, 55, 59};

void put(std::vector<uint8_t>& b, size_t at, uint32_t v) {
  for (int k = 0; k < 4; ++k) b[at + static_cast<size_t>(k)] = static_cast<uint8_t>(v >> 8 * k);
}

// Field i holds i, value s of the array in field i holds 100 * i + s; integer fields hold integers.
std::vector<uint8_t> numbered_section() {
  std::vector<uint8_t> b(kFields * 4 + kArrays * 24);
  const auto value = [](size_t field, size_t v) {
    const bool integer = field == 7 || field == 33 || field == 50;
    return integer ? static_cast<uint32_t>(v) : std::bit_cast<uint32_t>(static_cast<float>(v));
  };
  for (size_t i = 0; i < kFields; ++i) put(b, 4 * i, value(i, i));
  for (size_t a = 0; a < kArrays; ++a) {
    const size_t field = kArrayFields[a], at = kFields * 4 + a * 24;
    put(b, 4 * field, static_cast<uint32_t>(at));
    for (size_t s = 0; s < 6; ++s) put(b, at + 4 * s, value(field, 100 * field + s));
  }
  put(b, 4 * 60, 0x0100);  // the two flags: false, true
  return b;
}

bool refused(const std::vector<uint8_t>& section) {
  try {
    decode_ball_constants(section);
  } catch (const std::runtime_error&) {
    return true;
  }
  return false;
}

void test_decoder() {
  const auto good = numbered_section();
  const BallConstants c = decode_ball_constants(good);
  CHECK(c.air_resist_normal == 0 && c.bound_bound_speed_max == 3 && c.bound_check_rotation_dec_rate == 7);
  CHECK(c.bound_check_bound_add_rate[0] == 500 && c.bound_rate[5] == 1005 && c.grounder_prob[2] == 3302);
  CHECK(c.magnus_rate == 38 && c.natural_bound_a[1] == 3901 && c.natural_bound_b == 40 && c.pitch_condition == 50);
  CHECK(c.roll_to_speed_speed_y_rate_base[3] == 5903 && !c.rotation_custom && c.speed_custom);
  CHECK(c.stop_speed == 61 && c.top_spin_rise_dec_rate == 64);

  for (size_t size : {size_t{0}, size_t{3}, 4 * kFields - 1, good.size() - 1}) CHECK(refused({good.begin(), good.begin() + static_cast<long>(size)}));
  for (uint32_t offset : {0u, static_cast<uint32_t>(good.size() - 20), 0xFFFFFFFCu}) {
    auto bad = good;
    put(bad, 4 * 5, offset);
    CHECK(refused(bad));
  }
  auto bad = good;
  put(bad, kFields * 4 + 17 * 24, 0);  // grounder probability of surface 0
  CHECK(refused(bad));
}

BallConstants simple_constants() {
  BallConstants c;
  c.air_resist_normal = 1;
  c.drag_speed_max = 100, c.drag_speed_min = 60;
  c.magnus_rate = 0.04f;
  c.bound_rate = {0.5f, 0.6f, 0.7f, 0.5f, 0.5f, 0.5f};
  c.friction_roll_rate_max.fill(0.9f), c.friction_roll_rate_min.fill(0.9f), c.friction_roll_rate_stop.fill(0.9f);
  c.friction_roll_speed_max.fill(20), c.friction_roll_speed_min.fill(5), c.friction_roll_speed_stop.fill(1);
  c.grounder_prob.fill(1), c.grounder_speed = 1000;
  c.stop_speed = 0.2f;
  c.roll_to_speed_max_roll = 8;
  return c;
}

constexpr float kStep = 1.0f / 60.0f;

void test_flight() {
  const BallConstants c = simple_constants();
  BallState slow;
  slow.position = {0, 5, 0}, slow.velocity = {1, 0, 0};
  step_ball(slow, c, kStep);
  CHECK(std::fabs(slow.velocity.y + 9.80665f * kStep) < 1e-4f && std::fabs(slow.velocity.x - 1) < 1e-4f);  // gravity only

  BallState fast;
  fast.position = {0, 5, 0}, fast.velocity = {20, 0, 0}, fast.angular_momentum = {0, 30 * kBallInertia, 0};
  const auto flight = simulate_ball(fast, c, 60, false, 30);
  CHECK(flight.size() == 30 && flight.back().velocity.x < 20 && flight.back().velocity.x > 15);
  CHECK(flight.back().position.z < -0.05f);  // spin about +y turns a ball travelling along +x towards -z
  step_ball(fast, c, kStep, {.simplified = true});
  CHECK(fast.position.z == 0);

  BallState launched;
  launched.position = {0, kBallRadius, 0}, launched.velocity = {20, 5, 0};
  step_ball(launched, c, kStep, {.launch_step = true});
  CHECK(launched.velocity.x == 20 && launched.velocity.y == 5);
}

void test_ground() {
  const BallConstants c = simple_constants();
  BallState drop;
  drop.position = {0, kBallRadius + 0.01f, 0}, drop.velocity = {0, -6, 0}, drop.no_spin = true, drop.surface = 2;
  BallState unknown_surface = drop, known_surface = drop;
  const float arrival = -6 - 9.80665f * kStep;
  step_ball(drop, c, kStep, {.simplified = true});
  CHECK(drop.position.y == kBallRadius && !drop.no_spin && std::fabs(drop.velocity.y + 0.7f * arrival) < 1e-4f);

  unknown_surface.surface = 6, known_surface.surface = 1;
  step_ball(unknown_surface, c, kStep), step_ball(known_surface, c, kStep);
  CHECK(unknown_surface.velocity.y == known_surface.velocity.y && known_surface.velocity.y != drop.velocity.y);

  BallState rest;
  rest.position = {3, kBallRadius, 4};
  step_ball(rest, c, kStep);
  CHECK(rest.position.x == 3 && rest.position.y == kBallRadius && rest.velocity.x == 0 && rest.velocity.y == 0);

  BallState rolling;
  rolling.position = {0, kBallRadius, 0}, rolling.velocity = {2, 0, 0};
  const auto roll = simulate_ball(rolling, c, 60, false, 250);
  CHECK(roll[0].velocity.x > 1.5f && roll[0].velocity.x < 2 && roll.back().velocity.x == 0 && roll.back().position.x > 0);

  BallState outside;
  outside.position = {61, kBallRadius, 0}, outside.velocity = {0, -1, 0};
  step_ball(outside, c, kStep, {.raised_pitch = true});
  CHECK(outside.position.y < kBallRadius);
}
}  // namespace

int main() {
  test_decoder();
  test_flight();
  test_ground();
  std::printf(fails ? "%d checks failed\n" : "ball motion: all checks passed\n", fails);
  return fails != 0;
}
