// The ball's tuning constants: section "ball.o" of the game's constant_match.bin (dt18_all.cpk, common/match/constant/).
// Field names are the game's own, spelling corrected. "Bound" is a bounce, "spin" is in radians per second unless a name says otherwise;
// speeds are km/h. Only the fields ball_motion.cpp reads have an established meaning; the others are decoded and named, not used.
// fidelity: exact. Every field equals the result of the game's own loader (0x141E73720), run in the emulation oracle on the shipped section
// (tests/game/ball_motion_replay_test.cpp).
#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace pes::match {

inline constexpr int kPitchSurfaces = 6;
using PerSurface = std::array<float, kPitchSurfaces>;

struct BallConstants {
  float air_resist_normal = 0;
  float back_spin_buoyancy_rate = 0, back_spin_log_rate = 0;
  float bound_bound_speed_max = 0, bound_bound_speed_min = 0;
  PerSurface bound_check_bound_add_rate{}, bound_check_friction_add_rate{};  // percent
  int32_t bound_check_rotation_dec_rate = 0;                                 // percent
  float bound_friction_speed_max = 0, bound_friction_speed_min = 0;
  PerSurface bound_rate{};
  float bound_roll_max = 0;  // revolutions per second
  float bound_rotation_speed_max = 0, bound_rotation_speed_min = 0;
  PerSurface bound_to_rotation_add_rate_xz{}, bound_to_rotation_add_rate_y{};
  PerSurface bound_to_rotation_base_xz{}, bound_to_rotation_base_y{};
  PerSurface bound_to_rotation_speed_max_xz{}, bound_to_rotation_speed_max_y{};
  PerSurface bound_to_rotation_speed_min_xz{}, bound_to_rotation_speed_min_y{};
  float curve = 0, debug_kick_angle = 0, debug_kick_speed = 0;
  float drag_speed_max = 0, drag_speed_min = 0;
  PerSurface friction_roll_rate_max{}, friction_roll_rate_min{}, friction_roll_rate_stop{};
  PerSurface friction_roll_speed_max{}, friction_roll_speed_min{}, friction_roll_speed_stop{};
  std::array<int32_t, kPitchSurfaces> grounder_prob{};  // one contact in this many
  float grounder_bound_y_add = 0, grounder_c_tan = 0, grounder_friction_rate = 0, grounder_speed = 0;
  float magnus_rate = 0;
  PerSurface natural_bound_a{};
  float natural_bound_b = 0;
  PerSurface natural_roll_back_spin_rate{};
  float natural_roll = 0;
  float non_spin_max = 0, non_spin_min = 0, non_spin_rate = 0, non_spin_top_down_dec_rate = 0, non_spin_top_rise_dec_rate = 0;
  PerSurface over_rot_max{}, over_rot_min{};
  int32_t pitch_condition = 0;
  float roll = 0;
  float roll_to_bound_add = 0, roll_to_bound_roll_max = 0, roll_to_bound_roll_min = 0;
  PerSurface roll_to_speed_max_kph{};
  float roll_to_speed_max_roll = 0, roll_to_speed_speed_y_max = 0, roll_to_speed_speed_y_min = 0;
  PerSurface roll_to_speed_speed_y_rate_base{};
  bool rotation_custom = false, speed_custom = false;
  float stop_speed = 0;
  float top_spin_change_speed = 0, top_spin_down_dec_rate = 0, top_spin_rise_dec_rate = 0;

  friend bool operator==(const BallConstants&, const BallConstants&) = default;
};

// Decodes the section's bytes (little-endian). Throws std::runtime_error on a truncated section, a per-surface array outside it, or a
// grounder probability below 1 (the game divides by it).
BallConstants decode_ball_constants(std::span<const uint8_t> section);

}  // namespace pes::match
