// How fast a player runs: a pace from 0 to 1 instead of a speed, its highest value for this player, how quickly it changes, how sharply he can
// steer at it, and how fast his clips play.
// Ports 0x1406F99F0, 0x1406B9E80, 0x1406B9E50, 0x1406B9AA0, 0x1406EAB00, 0x1406E66D0, 0x1406BA180, 0x1406BA070, 0x1406E9F90, 0x1406E9F10.
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-b.md, B3).
#pragma once

#include <cstdint>

namespace pes::match {

// What the rules of movement need to know of a player's body and abilities. The abilities are the live ones, after condition and tiredness.
struct Runner {
  float body = 1.0f;            // about height / 180: how far a clip carries him
  uint8_t speed = 0;            // ability
  uint8_t acceleration = 0;     // ability
  uint8_t defence = 0;          // Defensive Awareness: counts instead of the acceleration for a marked player
  uint8_t short_energy = 100;   // percent, the short-term one
  uint8_t energy = 100;         // percent, the total
  int32_t work = 0;             // what the decision has him do (player data +1488); 2 lets him brake harder
};

// What the decision may ask for: walk, jog, run, sprint. In km/h 5, 11, 16 and 28.
enum class SpeedClass : int32_t { none = -1, walk = 0, jog = 1, run = 2, sprint = 3 };

// The kind of movement asked for, as the request numbers it. The two goalkeeper's ones have no slow run.
inline bool stands_when_slow(int32_t style) { return style == 3 || style == 6; }

float highest_pace(const Runner& runner);
float pace_of_speed(float kmh, float body, int32_t style);
float pace_of_class(int32_t speed_class, int32_t style);  // the class's own pace, used when the request insists on the class
float speed_of_pace(float pace, float body);              // metres per second

// How many seconds the whole change of pace takes; 0x1406EAB00.
float seconds_to_change(const Runner& runner, float wanted, float now, float highest, float rate);

// The pace one frame later, on the way from `now` to `wanted`.
float next_pace(const Runner& runner, float wanted, float now, float highest, float rate);

// Degrees of steering in one frame of 60 per second, for a target `angle` degrees to the side. `starting`: during the first steps he can turn less.
float steering(bool starting, float pace, float highest, float angle, float rate);

float start_playback_speed(float body);                                // of clips that start, stop or turn a run
float acceleration_share(const Runner& runner, bool marked);           // 0 to 1
float step_playback_speed(float body, float share);                    // of the other steps

}  // namespace pes::match
