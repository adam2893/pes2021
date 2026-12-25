// A shot at the goal in open play: from the player's movement, aim and power to the speed and spin of the ball. The random error comes after it.
// Ports the shot's kick record (0x1408183C0) with its velocity (0x14080EFC0), speed (0x14080EDE0), the power curve (0x1406D9540) and the rating
// of the opponents in the way (0x1406DC250) and the chip shot (0x140817AF0).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "match/ball_contacts.h"
#include "match/kick_solver.h"
#include "match/kick_spin.h"
#include "match/set_piece.h"

namespace pes::match {

// Section "shoot.o" of the game's constant_player.bin. Field names after the game's own (0x141E61360 names them).
struct ShotConstants {
  struct Kind {
    // km/h for a full, a middle (0.6) and a weak power (0.25), at 0, 5, ... 25 m from the goal.
    std::array<float, 6> gauge_max{}, gauge_mid{}, gauge_min{};
    // How the ball rises: with no power, with full power, and how the power between counts.
    float rise_gauge_max = 0, rise_gauge_min = 0, rise_rate = 0;
  };
  Kind controlled, normal;

  // The game's words for it are "loop" and, for the peak, "advance loop".
  struct Chip {
    float dist_max = 0, dist_min = 0;                            // metres to the aim
    float far_peak_full = 0, far_peak_weak = 0;                  // metres high at dist_max, with full and with no power
    float near_peak_full = 0, near_peak_weak = 0;                // the same at dist_min
    float own_share = 0;                                         // of the shot without a target, the rest is a lob to the aim
    float speed_full = 0, speed_weak = 0;                        // km/h
  } chip;
};
// Throws std::runtime_error on a truncated section.
ShotConstants decode_shot_constants(std::span<const uint8_t> section);

// What the player wants from the shot besides aim and power.
struct ShotStyle {
  bool controlled = false;           // the game's own word for its second set of speeds
  bool like_free_kick = false;       // the spin rules of a free kick, without spin
  bool bounces_at_keeper = false;    // probable: comes down just in front of the goalkeeper
  bool low = false;
  bool no_spin = false;              // a third way to a shot without spin
};

struct ShotOpponent {
  Vec3 position, velocity;     // metres per frame
  float distance_squared = 0;  // from the shooter, as the match keeps it
  bool goalkeeper = false;
};

struct ShotSetting {
  const KickSpinSetting& kick;
  const BallConstants& ball;
  const GoalFrame& goal;
  const ShotConstants& tuning;
  const SetPieceSetting& set_piece;         // for the shots that take a free kick's spin
  const KickCommand& command;           // its `wish` is the record the shot starts from
  ShotStyle style;
  std::optional<float> keeper_distance;     // from the shooter; none when nobody keeps the other goal
  float distance_to_goal = 0;               // the player's, as the match keeps it
  std::span<const ShotOpponent> opponents;  // in the order of their distance from their goal
  bool may_move_aim = true;                 // false in some training scenes
  bool distance_rule = false;               // a match phase in which the distance alone sets the speed. Which one is not established
  bool keeps_level_speed = false;           // state 4 of the movement: the ball gets faster the steeper it rises. Meaning not established
};

KickChoice shoot(const Kicker& kicker, const ShotSetting& setting, MatchRandom& random);
// High over the goalkeeper: 28 degrees up, mixed with a lob that comes down at half the goal's height.
KickChoice chip_shot(const Kicker& kicker, const ShotSetting& setting, MatchRandom& random);

// The speed in km/h that a power gives a shot, before the movement limits it. 0x1406D9540
struct ShotGauge {
  bool controlled = false;
  std::optional<float> keeper_distance;
  bool long_range_drive = false;
  uint8_t kicking_power = 0;
};
float shot_gauge(const ShotConstants& tuning, const ShotGauge& shot, const Vec3& ball, float goal_x, float power);

// The parts, for the comparison with the original.
float shot_speed(const Kicker& kicker, const ShotSetting& setting, float power, MatchRandom& random, bool& with_the_ball);  // metres per frame
// 0 for a free way to `aim` to 1 for a blocked one.
float blocked_share(const Vec3& ball, const Vec3& aim, float distance, std::span<const ShotOpponent> opponents, float steps_per_second);

}  // namespace pes::match
