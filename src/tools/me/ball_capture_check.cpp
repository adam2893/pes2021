// The ported ball against a recorded match. Input: the shipped ball.o section and, per recorded frame, the state of the ball's simulation
// (made by src/tools/me/ball_states.py from the recordings of src/tools/vm/me_record.ps1).
// Two checks, both bit for bit:
// - Step: between two frames the game appends a few steps to the ball's path. The port must give the next recorded state after 1 to 4
//   steps.
// - Flight: a kick or a touch replaces the path. From the recorded launch (position, velocity, angular momentum) the port computes the
//   whole path of about 250 steps; its end must be the recorded state. The orientation at launch is not recorded, so rotation is left out.
// Frames that fit neither are counted by kind; a ball that is carried (no velocity, above the ground) follows a player, not this code.
// One frame is known to differ: a goalkeeper lets go of the ball, and another step of the match sets its state. Any other difference fails.
// usage: ball_capture_check [states.bin]; default $PES_PRIVATE/me/session1/ball/states.bin, skips (77) without it.
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "match/ball_motion.h"

using namespace pes::match;
using Words = std::array<uint32_t, 35>;  // the part of the state the original functions use

static BallState state_of(const Words& w) {
  BallState s;
  const auto f = [&](size_t i) { return std::bit_cast<float>(w[i]); };
  const auto v = [&](size_t i) { return Vec3{f(i), f(i + 1), f(i + 2)}; };
  s.position = v(0), s.velocity = v(3), s.angular_momentum = v(6), s.no_spin_time = f(10);
  for (size_t i = 0; i < s.no_spin_sequence.size(); ++i) s.no_spin_sequence[i] = v(11 + 3 * i);
  s.no_spin = (w[29] & 0xFF) != 0, s.surface = w[30], s.rotation = {f(31), f(32), f(33), f(34)};
  return s;
}

// 0 = equal; otherwise a bit per group that differs: 1 position, 2 velocity, 4 spin, 8 timer or flag, 16 rotation
static int difference(const BallState& a, const BallState& b) {
  const auto same = [](float x, float y) { return std::bit_cast<uint32_t>(x) == std::bit_cast<uint32_t>(y); };
  const auto equal = [&](const Vec3& x, const Vec3& y) { return same(x.x, y.x) && same(x.y, y.y) && same(x.z, y.z); };
  return !equal(a.position, b.position) | !equal(a.velocity, b.velocity) << 1 | !equal(a.angular_momentum, b.angular_momentum) << 2 |
         (a.no_spin != b.no_spin || !same(a.no_spin_time, b.no_spin_time)) << 3 |
         !(same(a.rotation.x, b.rotation.x) && same(a.rotation.y, b.rotation.y) && same(a.rotation.z, b.rotation.z) &&
           same(a.rotation.w, b.rotation.w)) << 4;
}

constexpr std::pair<uint32_t, uint32_t> kReleased{0, 1183};  // match, frame

int main(int argc, char** argv) {
  const char* root = std::getenv("PES_PRIVATE");
  if (argc < 2 && !root) return std::puts("skipped: PES_PRIVATE is not set"), 77;
  const std::string path = argc > 1 ? argv[1] : std::string(root) + "/me/session1/ball/states.bin";
  std::ifstream in(path, std::ios::binary);
  if (!in && argc < 2) return std::printf("skipped: %s is not there\n", path.c_str()), 77;
  const std::vector<char> b{std::istreambuf_iterator<char>(in), {}};
  uint32_t n = 0;
  if (b.size() < 4) return std::puts("no input"), 2;
  std::memcpy(&n, b.data(), 4);
  if (n > b.size() - 4) return std::puts("input is truncated"), 2;
  const BallConstants constants = decode_ball_constants({reinterpret_cast<const uint8_t*>(b.data()) + 4, n});
  struct Row { uint32_t match, frame; float rate; Words words; Vec3 position, velocity, momentum; };
  static_assert(sizeof(Row) == 188);
  std::vector<Row> rows((b.size() - 4 - n) / sizeof(Row));
  std::memcpy(rows.data(), b.data() + 4 + n, rows.size() * sizeof(Row));

  std::map<uint32_t, std::map<std::string, size_t>> tally;
  std::map<int, size_t> kinds;
  size_t shown = 0, equal = 0, unexpected = 0;
  for (size_t i = 1; i < rows.size(); ++i) {
    const Row &a = rows[i - 1], &c = rows[i];
    if (a.match != c.match) continue;
    auto& t = tally[a.match];
    if (c.frame != a.frame + 1) { ++t["not consecutive"]; continue; }
    const BallState want = state_of(c.words);
    if (a.words == c.words) { ++t["state unchanged"]; continue; }
    BallState s = state_of(a.words);
    const bool moving = s.velocity.x != 0 || s.velocity.y != 0 || s.velocity.z != 0;
    int steps = 0, first = 0;
    while (++steps <= 4) {
      step_ball(s, constants, 1.0f / a.rate);
      const int d = difference(s, want);
      if (steps == 1) first = d;
      if (d == 0) break;
    }
    if (steps <= 4) { equal += moving, ++t[(moving ? "EQUAL moving, steps " : "EQUAL at rest, steps ") + std::to_string(steps)]; continue; }
    BallState launch = want;
    launch.position = c.position, launch.velocity = c.velocity, launch.angular_momentum = c.momentum, launch.no_spin_time = 0;
    int flight = 0;
    for (const bool launched : {true, false}) {
      const std::vector<BallState> flown = simulate_ball(launch, constants, c.rate, launched, 260);
      for (int k = 200; k < 260 && flight == 0; ++k)
        if ((difference(flown[static_cast<size_t>(k)], want) & 7) == 0) flight = k + 1;
      if (flight == 0) continue;
      ++t[std::string("EQUAL flight") + (launched ? ", launch step" : "") + ", steps " + std::to_string(flight)];
      break;
    }
    if (flight != 0) continue;
    if (want.velocity.x == 0 && want.velocity.y == 0 && want.velocity.z == 0) { ++t["carried"]; continue; }
    ++t["DIFFERENT"], ++kinds[first];
    unexpected += std::pair{a.match, a.frame} != kReleased;
    const BallState before = state_of(a.words);
    if (shown++ < 25)
      std::printf("match %u frame %u: differs (groups %d) at (%.3f %.3f %.3f), next (%.3f %.3f %.3f)\n", a.match, a.frame, first,
                  before.position.x, before.position.y, before.position.z, want.position.x, want.position.y, want.position.z);
  }
  for (const auto& [m, t] : tally)
    for (const auto& [k, v] : t) std::printf("match %u: %-40s %zu\n", m, k.c_str(), v);
  for (const auto& [k, v] : kinds) std::printf("groups that differ %d: %zu\n", k, v);
  std::printf("moving steps equal %zu, unexpected differences %zu\n", equal, unexpected);
  return equal == 0 || unexpected != 0;
}
