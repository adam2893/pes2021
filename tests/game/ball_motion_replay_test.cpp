// The ported ball (match/ball_motion.h, match/ball_constants.h) against recorded results of the original functions, run in the emulation
// oracle by src/tools/oracle/spec_ball_motion.py: the constants loader, single steps and whole 250-step trajectories.
// Position, velocity, spin, no-spin timer and flag are compared bit for bit. Rotation goes through sinf and cosf, which differ between C
// libraries, so it is compared with a tolerance and its exact matches are counted.
// usage: ball_motion_replay_test [cases.bin]; default $PES_PRIVATE/me/ball/cases.bin, skips (77) without it.
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "match/ball_motion.h"

namespace {
using namespace pes::match;

class Reader {
 public:
  explicit Reader(std::vector<uint8_t> bytes) : bytes_(std::move(bytes)) {}
  std::span<const uint8_t> take(size_t n) {
    if (n > bytes_.size() - at_) throw std::runtime_error("cases file is truncated");
    at_ += n;
    return {bytes_.data() + at_ - n, n};
  }
  template <typename T>
  T get() {
    T v;
    std::memcpy(&v, take(sizeof v).data(), sizeof v);
    return v;
  }
  bool done() const { return at_ == bytes_.size(); }

 private:
  std::vector<uint8_t> bytes_;
  size_t at_ = 0;
};

// The recorded form of a state: the 35 words the original functions use.
constexpr size_t kWords = 35, kFlagWord = 29, kSurfaceWord = 30, kRotationWord = 31;
using Recorded = std::array<uint32_t, kWords>;

Recorded record(const BallState& s) {
  Recorded r{};
  size_t at = 0;
  const auto put = [&](const Vec3& v) { for (float f : {v.x, v.y, v.z}) r[at++] = std::bit_cast<uint32_t>(f); };
  put(s.position), put(s.velocity), put(s.spin);
  at = 10;
  r[at++] = std::bit_cast<uint32_t>(s.no_spin_time);
  for (const Vec3& v : s.no_spin_sequence) put(v);
  r[kFlagWord] = s.no_spin;
  r[kSurfaceWord] = s.surface;
  at = kRotationWord;
  for (float f : {s.rotation.x, s.rotation.y, s.rotation.z, s.rotation.w}) r[at++] = std::bit_cast<uint32_t>(f);
  return r;
}

BallState state_of(const Recorded& r) {
  BallState s;
  size_t at = 0;
  const auto word = [&] { return std::bit_cast<float>(r[at++]); };
  const auto vec = [&] { const float x = word(), y = word(), z = word(); return Vec3{x, y, z}; };
  s.position = vec(), s.velocity = vec(), s.spin = vec();
  at = 10;
  s.no_spin_time = word();
  for (Vec3& v : s.no_spin_sequence) v = vec();
  s.no_spin = r[kFlagWord] != 0;
  s.surface = r[kSurfaceWord];
  at = kRotationWord;
  s.rotation.x = word(), s.rotation.y = word(), s.rotation.z = word(), s.rotation.w = word();
  return s;
}

// Not-a-number results are equal whatever their sign and payload, which depend on the processor.
bool same(uint32_t a, uint32_t b) { return a == b || (std::isnan(std::bit_cast<float>(a)) && std::isnan(std::bit_cast<float>(b))); }

struct Tally {
  size_t states = 0, wrong = 0, nan = 0, rotation_exact = 0, rotation_far = 0;

  void compare(const Recorded& want, const BallState& got, float rotation_tolerance, const char* what, size_t index, size_t step) {
    const Recorded have = record(got);
    ++states;
    for (size_t w = 0; w < kRotationWord; ++w) {
      if (same(have[w], want[w])) continue;
      if (++wrong <= 5)
        std::printf("%s %zu step %zu: word %zu is %08x (%.9g), original %08x (%.9g)\n", what, index, step, w, have[w],
                    std::bit_cast<float>(have[w]), want[w], std::bit_cast<float>(want[w]));
      break;
    }
    nan += std::isnan(got.position.x + got.position.y + got.position.z + got.velocity.x + got.velocity.y + got.velocity.z);
    bool exact = true, near = true;
    for (size_t w = kRotationWord; w < kWords; ++w) {
      exact &= same(have[w], want[w]);
      near &= same(have[w], want[w]) || std::fabs(std::bit_cast<float>(have[w]) - std::bit_cast<float>(want[w])) <= rotation_tolerance;
    }
    rotation_exact += exact;
    rotation_far += !near;
  }
  bool report(const char* what) const {
    std::printf("%s: %zu states, %zu differ (%zu are not-a-number in both); rotation: %zu bit-identical, %zu outside the tolerance\n", what,
                states, wrong, nan, rotation_exact, rotation_far);
    return states > 0 && wrong == 0 && rotation_far == 0;
  }
};

// The words the game's loader wrote, in the layout of its own constants object: the fields in declaration order, flags as two bytes.
bool constants_match(const BallConstants& c, std::span<const uint8_t> original) {
  std::vector<uint8_t> ours;
  const auto put = [&ours](const auto& v) {
    const auto* p = reinterpret_cast<const uint8_t*>(&v);
    ours.insert(ours.end(), p, p + sizeof v);
  };
  const auto all = [&put](const auto&... v) { (put(v), ...); };
  all(c.air_resist_normal, c.back_spin_buoyancy_rate, c.back_spin_log_rate, c.bound_bound_speed_max, c.bound_bound_speed_min,
      c.bound_check_bound_add_rate, c.bound_check_friction_add_rate, c.bound_check_rotation_dec_rate, c.bound_friction_speed_max,
      c.bound_friction_speed_min, c.bound_rate, c.bound_roll_max, c.bound_rotation_speed_max, c.bound_rotation_speed_min,
      c.bound_to_rotation_add_rate_xz, c.bound_to_rotation_add_rate_y, c.bound_to_rotation_base_xz, c.bound_to_rotation_base_y,
      c.bound_to_rotation_speed_max_xz, c.bound_to_rotation_speed_max_y, c.bound_to_rotation_speed_min_xz, c.bound_to_rotation_speed_min_y,
      c.curve, c.debug_kick_angle, c.debug_kick_speed, c.drag_speed_max, c.drag_speed_min, c.friction_roll_rate_max,
      c.friction_roll_rate_min, c.friction_roll_rate_stop, c.friction_roll_speed_max, c.friction_roll_speed_min, c.friction_roll_speed_stop,
      c.grounder_prob, c.grounder_bound_y_add, c.grounder_c_tan, c.grounder_friction_rate, c.grounder_speed, c.magnus_rate,
      c.natural_bound_a, c.natural_bound_b, c.natural_roll_back_spin_rate, c.natural_roll, c.non_spin_max, c.non_spin_min, c.non_spin_rate,
      c.non_spin_top_down_dec_rate, c.non_spin_top_rise_dec_rate, c.over_rot_max, c.over_rot_min, c.pitch_condition, c.roll,
      c.roll_to_bound_add, c.roll_to_bound_roll_max, c.roll_to_bound_roll_min, c.roll_to_speed_max_kph, c.roll_to_speed_max_roll,
      c.roll_to_speed_speed_y_max, c.roll_to_speed_speed_y_min, c.roll_to_speed_speed_y_rate_base, c.rotation_custom, c.speed_custom,
      uint16_t{0}, c.stop_speed, c.top_spin_change_speed, c.top_spin_down_dec_rate, c.top_spin_rise_dec_rate);
  return ours.size() == original.size() && std::equal(ours.begin(), ours.end(), original.begin());
}

int run(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    std::printf("skipped: no recorded cases at %s\n", path.c_str());
    return 77;
  }
  Reader in({std::istreambuf_iterator<char>(file), {}});
  const auto magic = in.take(8);
  if (std::memcmp(magic.data(), "BALLORC1", 8) != 0) throw std::runtime_error("not a ball cases file");

  bool ok = true;
  std::vector<BallConstants> sets(in.get<uint32_t>());
  for (BallConstants& c : sets) {
    c = decode_ball_constants(in.take(in.get<uint32_t>()));
    const bool same = constants_match(c, in.take(740));
    if (!same) std::printf("constants differ from the original loader's\n");
    ok &= same;
  }
  std::printf("constants: %zu sections decoded\n", sets.size());

  Tally steps;
  const auto step_count = in.get<uint32_t>();
  for (size_t i = 0; i < step_count; ++i) {
    const BallConstants& c = sets.at(in.get<uint32_t>());
    const auto flags = in.get<std::array<uint8_t, 4>>();
    const auto dt = in.get<float>();
    BallState s = state_of(in.get<Recorded>());
    step_ball(s, c, dt, {flags[0] != 0, flags[1] != 0, flags[2] != 0, flags[3] != 0});
    steps.compare(in.get<Recorded>(), s, 1e-6f, "single step", i, 0);
  }
  ok &= steps.report("single steps");

  Tally flights;
  const auto launches = in.get<uint32_t>(), length = in.get<uint32_t>();
  for (size_t i = 0; i < launches; ++i) {
    const BallConstants& c = sets.at(in.get<uint32_t>());
    const auto flags = in.get<std::array<uint8_t, 4>>();
    const auto rate = in.get<float>();
    const auto states = simulate_ball(state_of(in.get<Recorded>()), c, rate, flags[0] != 0, static_cast<int>(length), flags[1] != 0);
    for (size_t k = 0; k < length; ++k) flights.compare(in.get<Recorded>(), states[k], 1e-4f, "trajectory", i, k);
  }
  ok &= flights.report("trajectories");
  return ok && in.done() ? 0 : 1;
}
}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc > 1) return run(argv[1]);
    const char* root = std::getenv("PES_PRIVATE");
    if (root == nullptr) {
      std::printf("skipped: PES_PRIVATE is not set\n");
      return 77;
    }
    return run(std::string(root) + "/me/ball/cases.bin");
  } catch (const std::exception& e) {
    std::printf("error: %s\n", e.what());
    return 1;
  }
}
