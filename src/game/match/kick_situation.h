// What a player who is about to kick a moving ball sees: where the ball will be, how it comes to him, where the kick has to go, who is near. The choice of
// the movement he kicks with (kick_clips.h) reads nothing else of the match.
// Source: PES2021.exe 1.01.00, 0x140833CD0 with 0x1407204E0 (what is wanted), 0x140837FC0 (kicks out of a run), 0x1406D9540 (speed of a shot).
// fidelity: exact against the original run in the emulation oracle (docs/me/slice-b.md, B6). Taken from outside and not worked out here: the way round the
// opponents (0x1406D9A90) and when somebody else will touch the ball.
#pragma once

#include <cstdint>
#include <optional>

#include "match/ground_pass.h"
#include "match/kick_command.h"
#include "match/kick_motion.h"
#include "match/kick_spin.h"
#include "match/lofted_pass.h"
#include "match/player_move.h"
#include "match/shot.h"

namespace pes::match {

// What is wanted, as the movements know it: Kicker::clip_request.
enum class KickWish : uint8_t {
  none,
  pass,
  turned_pass,      // a flag of the command (0x10); the player also looks at a point. Meaning not established
  through_pass,
  through_air,
  lofted, high,     // passes and crosses through the air
  low_cross,
  clearance,
  shot, controlled_shot, chip_shot,
  unknown = 20
};
KickWish kick_wish(int32_t action, int32_t aim_kind, const KickCommand& command);

// The feet a movement may use: the clips are made for the right one, mirrored for the left one.
enum class KickFoot : uint8_t { right_first, left_first, right, left, neither };
constexpr KickFoot only(bool left) { return left ? KickFoot::left : KickFoot::right; }

// The request of an action that kicks.
struct KickOrder {
  int32_t action = kGroundPass;   // of KickAction; 8 to 10 here
  int32_t aim_kind = 0;           // of AimKind
  KickCommand command;            // its `wish` holds receiver and aim
  Vec3 look_at;                   // of a turned pass
  bool ignores_opponents = false; // +112 of the request; name from its use
  bool dives = false;             // +117: asks for movement 130 first. Meaning not established
};

// Beside the movement itself (MoveSituation), what the match and the player's data say.
struct KickView {
  const MoveSituation& around;
  const GroundPassConstants& ground;
  const LoftedPassConstants& lofted;
  const ShotConstants& shot;
  KickAbilities abilities;
  uint8_t weak_foot_use = 0;              // 0 to 3
  PassHelp help;
  std::optional<float> keeper_distance;   // from him to the other goalkeeper
  int32_t others_touch_in = 255;          // frames until somebody else touches the ball
  std::optional<Vec3> pushed_from;        // the place of the body that pushes him, when it does so hard enough (probable)
  int32_t bend = 5;                       // the way round the opponents when the command leaves it free: 1 or 2 one side, 3 and 5 none
  bool dribbles_past = false;             // comes out of action 72 with a movement of the kinds 1 to 3 or 7 to 10 (Trap; names not established)
  bool dribbles_past_early = false;       // the same for the kinds 1 to 3 and 7 to 9
  std::optional<Vec3> glide_extra;        // DribbleSituation::glide_extra
  bool singled_out = false;               // a flag of the match beside the number of a player (+4927, +4928); meaning not established. No flicks, no rescue
  // Of the kick he is already in, when he chooses again: match frames until its touch, less one. Without a touch ahead there is no value.
  std::optional<int32_t> touch_ahead;
  bool runs_up = false;                   // he is still on the way to the ball
  float run_up_facing = 0;                // where that way ends
  float power_before = 0;                 // of the command in the frame before
  int32_t first_frame = 0;                // match frame in which this kick was first looked at
  bool dribble_holds = false;             // he dribbles, and the step he is in does not let him kick (may_kick_out_of_dribble)
  // Read by the choice of the movement only (kick_clips.h).
  uint8_t jump = 0;                       // ability 44
  KickNow now;                            // the kick he is in, or what the last one has left behind
  int32_t touch_frame = 0;                // match frame of the present clip in which it touches the ball
  bool touch_is_past = false;             // a flag of action 7 (bit 22; probable)
  float goal_distance = 0;                // KickSpinSetting::goal_distance
  BallWorld world;
  uint32_t number = 0;                    // his number in the game's data: some players have movements of their own
  int32_t free_kick_style = 0;            // his chosen style, from 0 (ability 14; name probable)
  // Read by the search over all kicks only (choose_kick).
  const PitchView* pitch = nullptr;       // must be set for it
  float goal_squared = 0;                 // squared metres from him to the goal he attacks, as the match keeps them for all players
  bool to_keeper = false;                 // the receiver is the goalkeeper of his own team
  int32_t other_keeper = 255;             // the number of the opponents' goalkeeper
  int32_t feinted = 151;                  // of action 18: the type of the kick that he has feinted (probable); 151 none
  bool own_tap_in = false;                // the one player, number 1631 in the original, with a movement of his own for a short shot
};

struct KickSituation {
  int32_t action = 94;
  KickWish wish = KickWish::unknown;
  float look_turn = 0;            // to the point he looks at, -135 to 135 degrees
  float power = 0;
  bool may_begin = false;         // the kick may begin in this frame: the power is final, or there is no time
  bool cross = false, as_aimed = false, chip = false;
  float shot_kmh = 0;             // that he can give a shot
  float length = 0;               // metres the kick still has to add to the ball's own speed
  int32_t bend = 0;
  int32_t receiver = 255;
  float asked_speed = 0;
  bool low_cross = false, with_backspin = false, clears_opponent = false;
  bool in_run = false;            // the movements out of a run
  float kmh = 0;                  // his own
  Vec3 own_step;                  // of the last frame, seen by him
  KickFoot foot = KickFoot::neither;
  bool right_footed = false;
  int32_t attacks = 1;            // 1 or -1, the side of the goal he plays at
  bool pushed = false;
  float push_side = 0;            // from his front to where the push comes from
  bool weak_foot = false;         // may use it at once
  bool flicks = false;            // a header or a flick comes first (probable)
  bool opponent_close = false;
  bool ignores_opponents = false, dives = false;
  bool exact_frame = false;       // only a movement that meets the ball in the very frame counts. Nobody sets it in the code read so far
  bool owner = false;             // of the ball
  bool head_low = false;
  bool past = false;              // KickView::dribbles_past
  bool runs_up = false;           // may walk or run to the ball first
  bool way_free = false;          // of a shot
  float run_up_facing = 0;
  Vec3 aim;
  float distance = 0;             // metres from the ball to the aim
  float direction = 0;            // from the ball to the aim
  float turn = 0;                 // from his front to it
  float ball_kmh = 0, ball_kmh_relative = 0;              // now; relative to his own step
  float ball_kmh_at_touch = 0, ball_kmh_relative_at_touch = 0;
  float ball_way = 0, ball_way_side = 0;                  // the ball's direction; from his front to it
  bool ball_moves = false;        // too fast for a standing kick, against him
  bool ball_to_own_goal = false;
  Vec3 ball, ball_side;           // at the touch; the same seen by him
  float to_ball = 0, to_ball_side = 0;                    // direction from him to the ball now; from his front to it
  bool ball_passes = false;       // on the side behind which the kick would go. Meaning probable
  // The opponent who will be nearest to the ball.
  int32_t opponent = 255;
  Vec3 opponent_at, opponent_side, opponent_step;         // the second one seen by him
  float opponent_distance = 100.0f, opponent_way = 0, opponent_turn = 0;
  Vec3 opponent_then;             // at the touch
  float opponent_to_ball = 100.0f;                        // then, metres
  float opponent_facing = 0;
  int32_t others_touch_in = 255;
  bool squeezed = false;          // the opponent leaves no room to turn
  int32_t first_frame = 0;
};

// `random`: one number is drawn when only his use of the weak foot decides.
KickSituation judge_kick(const KickOrder& order, const PlayerMovement& motion, const KickView& view, MatchRandom& random);

// Whether he runs fast enough ahead for the movements out of a run. 0x140837FC0
// `look_turn`: of a turned pass.
bool kicks_in_run(const PlayerMovement& motion, const KickView& view, std::optional<float> look_turn);

inline int32_t frames_of(float of_60, float rate) { return static_cast<int32_t>(rate * of_60 / 60.0f + 0.5f); }  // 0x141E532D0 in most of its uses
// Seen by the player: in his axes, and where he will be after so many seconds on his way.
Vec3 seen_by(const PlayerMovement& motion, const Vec3& place, float seconds, float rate);  // 0x1406EB030

}  // namespace pes::match
