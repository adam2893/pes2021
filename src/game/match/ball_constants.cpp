#include "match/ball_constants.h"

#include <bit>
#include <stdexcept>

namespace pes::match {

namespace {
// The section is a run of 4-byte fields in declaration order. A scalar is stored in place; a per-surface array is stored as the offset,
// from the start of the section, of its six values.
class SectionReader {
 public:
  explicit SectionReader(std::span<const uint8_t> section) : bytes_(section) {}

  void read(float& out) { out = std::bit_cast<float>(next()); }
  void read(int32_t& out) { out = static_cast<int32_t>(next()); }
  template <typename T>
  void read(std::array<T, kPitchSurfaces>& out) {
    SectionReader values(bytes_);
    values.at_ = next();
    if (values.at_ == 0) throw std::runtime_error("ball constants: missing per-surface array");
    for (T& v : out) values.read(v);
  }
  // The two flags share one 4-byte field.
  void read_flags(bool& first, bool& second) {
    const uint32_t word = next();
    first = (word & 0xFF) != 0;
    second = (word >> 8 & 0xFF) != 0;
  }

 private:
  uint32_t next() {
    if (bytes_.size() < 4 || at_ > bytes_.size() - 4) throw std::runtime_error("ball constants: read outside the section");
    const uint8_t* p = bytes_.data() + at_;
    at_ += 4;
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
  }

  std::span<const uint8_t> bytes_;
  size_t at_ = 0;
};
}  // namespace

BallConstants decode_ball_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  BallConstants c;
  const auto fields = [&in](auto&... field) { (in.read(field), ...); };
  fields(c.air_resist_normal, c.back_spin_buoyancy_rate, c.back_spin_log_rate, c.bound_bound_speed_max, c.bound_bound_speed_min,
         c.bound_check_bound_add_rate, c.bound_check_friction_add_rate, c.bound_check_rotation_dec_rate, c.bound_friction_speed_max,
         c.bound_friction_speed_min, c.bound_rate, c.bound_roll_max, c.bound_rotation_speed_max, c.bound_rotation_speed_min,
         c.bound_to_rotation_add_rate_xz, c.bound_to_rotation_add_rate_y, c.bound_to_rotation_base_xz, c.bound_to_rotation_base_y,
         c.bound_to_rotation_speed_max_xz, c.bound_to_rotation_speed_max_y, c.bound_to_rotation_speed_min_xz,
         c.bound_to_rotation_speed_min_y, c.curve, c.debug_kick_angle, c.debug_kick_speed, c.drag_speed_max, c.drag_speed_min,
         c.friction_roll_rate_max, c.friction_roll_rate_min, c.friction_roll_rate_stop, c.friction_roll_speed_max,
         c.friction_roll_speed_min, c.friction_roll_speed_stop, c.grounder_prob, c.grounder_bound_y_add, c.grounder_c_tan,
         c.grounder_friction_rate, c.grounder_speed, c.magnus_rate, c.natural_bound_a, c.natural_bound_b, c.natural_roll_back_spin_rate,
         c.natural_roll, c.non_spin_max, c.non_spin_min, c.non_spin_rate, c.non_spin_top_down_dec_rate, c.non_spin_top_rise_dec_rate,
         c.over_rot_max, c.over_rot_min, c.pitch_condition, c.roll, c.roll_to_bound_add, c.roll_to_bound_roll_max,
         c.roll_to_bound_roll_min, c.roll_to_speed_max_kph, c.roll_to_speed_max_roll, c.roll_to_speed_speed_y_max,
         c.roll_to_speed_speed_y_min, c.roll_to_speed_speed_y_rate_base);
  in.read_flags(c.rotation_custom, c.speed_custom);
  fields(c.stop_speed, c.top_spin_change_speed, c.top_spin_down_dec_rate, c.top_spin_rise_dec_rate);
  for (int32_t p : c.grounder_prob)
    if (p < 1) throw std::runtime_error("ball constants: grounder probability below 1");
  return c;
}

}  // namespace pes::match
