#include "match_port.h"

#include <cstring>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "match/ball_launch.h"

namespace {
using namespace pes::match;

// One description of a structure of the original serves both directions.
class Memory {
 public:
  Memory(const PortBlock& block, bool store, size_t base = 0) : block_(block), store_(store), base_(base) {}
  Memory at(size_t offset) const { return {block_, store_, base_ + offset}; }
  bool stores() const { return store_; }

  template <typename T>
  void operator()(size_t offset, T& value) const {
    static_assert(std::is_trivially_copyable_v<T>);
    if (base_ + offset + sizeof value > block_.size) throw std::runtime_error("block too small");
    if (store_) std::memcpy(block_.data + base_ + offset, &value, sizeof value);
    else std::memcpy(&value, block_.data + base_ + offset, sizeof value);
  }
  // A value that the original keeps in another integer type.
  template <typename Original, typename T>
  void as(size_t offset, T& value) const {
    Original o = static_cast<Original>(value);
    (*this)(offset, o);
    if (!store_) value = static_cast<T>(o);
  }

 private:
  PortBlock block_;
  bool store_;
  size_t base_;
};

void ball_state(const Memory& m, BallState& s) {
  m(0, s.position), m(12, s.velocity), m(24, s.angular_momentum), m(36, s.launch_direction), m(40, s.no_spin_time);
  m(44, s.no_spin_sequence), m(116, s.no_spin), m(117, s.no_spin_kind), m.as<int32_t>(120, s.surface), m(124, s.rotation);
}

void ball_path(const Memory& m, BallPath& p) {
  m(0, p.peak), m(12, p.slow_place), m(24, p.peak_height), m(28, p.drops.position), m(64, p.drops.frames), m(76, p.drop_on_pitch);
  m(80, p.bounces.position), m(116, p.bounces.frames), m(128, p.bounced), m(130, p.slow_frames), m(132, p.frames), m(136, p.points);
  m(10140, p.holder), m(10141, p.surface), m(10568, p.velocity);
}

void ball(const Memory& m, Ball& b) {
  m(4, b.last_position), m(16, b.last_velocity), m(28, b.phase), m(32, b.spin_rate);
  ball_state(m.at(100), b.now), ball_state(m.at(368), b.path_end);
}

struct World {
  BallConstants constants;
  BallWorld world;
};
World world(const PortBlock& section, const PortBlock& rate, const PortBlock& mode) {
  World w{decode_ball_constants({section.data, section.size}), {}};
  uint16_t match_mode = 0;
  Memory(rate, false)(0, w.world.steps_per_second), Memory(mode, false)(0, match_mode);
  w.world.raised_pitch = match_mode == 10;
  return w;
}

using Blocks = std::span<const PortBlock>;

// Blocks of the ball's functions: ball.o section, frame rate, match mode, then as named.
void run_path(Blocks b, void (*run)(BallState&, BallPath&, const BallConstants&, const BallWorld&)) {  // state, path
  const World w = world(b[0], b[1], b[2]);
  BallState s;
  BallPath p;
  ball_state({b[3], false}, s), ball_path({b[4], false}, p);
  run(s, p, w.constants, w.world);
  ball_state({b[3], true}, s), ball_path({b[4], true}, p);
}

void run_advance(Blocks b) {  // ball object, path, arguments (step, controlled)
  const World w = world(b[0], b[1], b[2]);
  Ball o;
  BallPath p;
  float step = 0;
  uint32_t controlled = 0;
  uint8_t holder = 0;
  ball({b[3], false}, o), ball_path({b[4], false}, p);
  Memory(b[3], false)(72, holder), Memory(b[5], false)(0, step), Memory(b[5], false)(4, controlled);
  advance_ball(o, p, w.constants, w.world, step, controlled != 0, holder);
  ball({b[3], true}, o), ball_path({b[4], true}, p);
}

// The part of a kick record that tells how the body met the ball.
void body_contact(const Memory& m, BodyContact& c) {
  m(236, c.deflection), m(240, c.body_normal), m(252, c.body_velocity), m(264, c.spin_transfer), m(268, c.real_kick_only);
}

void run_launch(Blocks b) {  // new state, kick record (empty: none), path, place, velocity, spin, arguments (real)
  const World w = world(b[0], b[1], b[2]);
  BodyContact contact;
  BallPath p;
  Vec3 from, velocity, spin;
  uint32_t real = 0;
  const bool touched = b[4].size != 0;
  if (touched) body_contact({b[4], false}, contact);
  ball_path({b[5], false}, p);
  Memory(b[6], false)(0, from), Memory(b[7], false)(0, velocity), Memory(b[8], false)(0, spin), Memory(b[9], false)(0, real);
  BallState s = launch_ball(from, velocity, spin, touched ? &contact : nullptr, real != 0, p, w.constants, w.world);
  ball_state({b[3], true}, s);
}

void run_no_spin(Blocks b) {  // state, arguments (match frame)
  BallState s;
  uint32_t frame = 0;
  ball_state({b[0], false}, s), Memory(b[1], false)(0, frame);
  prepare_no_spin(s, frame);
  ball_state({b[0], true}, s);
}

struct Entry {
  size_t blocks;
  void (*run)(Blocks);
};
const std::map<std::string, Entry> kFunctions{
    {"predict_path", {5, [](Blocks b) { run_path(b, predict_path); }}},
    {"extend_path", {5, [](Blocks b) { run_path(b, extend_path); }}},
    {"advance_ball", {6, run_advance}},
    {"launch_ball", {10, run_launch}},
    {"prepare_no_spin", {2, run_no_spin}},
};
}  // namespace

const char* match_port_call(const char* function, const PortBlock* blocks, size_t count) {
  static std::string error;
  try {
    const auto found = kFunctions.find(function);
    if (found == kFunctions.end()) throw std::runtime_error("no such function");
    if (count != found->second.blocks) throw std::runtime_error("wrong number of blocks");
    found->second.run({blocks, count});
    return nullptr;
  } catch (const std::exception& e) {
    error = std::string(function) + ": " + e.what();
    return error.c_str();
  }
}
