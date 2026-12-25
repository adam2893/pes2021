// What stands in the way of a pass.
// Ports the danger that an opponent gets to a pass (0x1406DB3E0), the lob over a near opponent (0x1406DDF00) and the two tests for a change of
// sides (0x1406DD4A0 with 0x1406DB080, 0x1406DDA60 with 0x140A510F0 and 0x140A513A0).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include "match/ball_path.h"
#include "match/pitch_view.h"

namespace pes::match {

// Section "grounderpass.o" of the game's constant_player.bin: the part about lobs. Names after the game's own (0x141E7E440).
struct LobConstants {
  float enemy_dist_max = 0, enemy_dist_min = 0, enemy_x_pos = 0;  // metres
  float lob_height_dist_max = 0, lob_height_dist_min = 0;
  float pass_dist_max = 0, pass_dist_max_through = 0;             // metres
};

// 0 to 1: how likely an opponent gets to a pass from `from` over `distance` metres to `target`. `more` is added to every opponent's share.
float interception_risk(const PitchView& pitch, int32_t kicker, int32_t receiver, const Vec3& target, float distance, const Vec3& from, float more,
                        float steps_per_second);

// A near opponent stands right in the way: the pass goes over them.
bool lobs_over_opponent(const PitchView& pitch, int32_t kicker, uint8_t low_pass, const Vec3& target, bool through, const LobConstants& constants);

enum class Side { Any = 0, Right = 1, Left = 2 };  // of the way of the pass: a larger or a smaller direction
// The opponent nearest to the way to the target, as the players will stand when the ball is there; kNoPlayer when all are more than `widest` degrees
// away from it.
int32_t opponent_near_way(const PitchView& pitch, int32_t kicker, const Vec3& target, float widest, const BallPath& path, float steps_per_second,
                          Side side = Side::Any);

// A pass of 22 to 40 metres to a receiver on the wing who has nobody in front.
bool changes_sides(const PitchView& pitch, int32_t kicker, int32_t receiver, const Vec3& target, const BallPath& path, float steps_per_second);
// A pass from the wing to the middle, behind the opponents' midfield.
bool crosses_from_wing(const PitchView& pitch, int32_t kicker, int32_t receiver, const Vec3& target, const BallPath& path, float area_half_width,
                       float goal_area_half_width);

// The player's velocity in metres per frame. One who stands counts as moving ahead with the speed `least`.
Vec3 moves_with(const PitchPlayer& player, float least);

}  // namespace pes::match
