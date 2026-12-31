// How a player moves over the pitch without playing the ball: from what the decision asks (go there, look there, this fast) to the next body clip, pace
// and steering. One call per frame of the match. Where he then is on the pitch follows from the clips (player_motion.h).
// Source: PES2021.exe 1.01.00, 0x1406B8340 and what it calls: the request 0x1406B7560, the movement states 0x1406BA900.
// fidelity: exact against the original functions run in the emulation oracle, for the states listed in docs/me/slice-b.md.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "match/ball_path.h"
#include "match/body_lift.h"
#include "match/foot_lead.h"
#include "match/kept_distances.h"
#include "match/limb_lead.h"
#include "match/match_random.h"
#include "match/move_tables.h"
#include "match/pitch_math.h"
#include "match/pitch_measures.h"
#include "match/player_pace.h"

namespace pes::anim {
struct AnimationData;
}

namespace pes::match {

// The 24 states of movement, numbered as in the original. Names from the clips they play.
enum class MoveState : uint8_t {
  entering,         // back from an action with the ball or a fall
  standing, turning_on_the_spot, running,
  walking,          // in any direction, looking elsewhere: also side and back steps
  changing_walk,    // the direction of it
  stopping_run, starting, stopping_walk, speeding_up, slowing_down, idle_11,
  sharp_turn, turning_into_run, run_to_walk, walk_to_run, run_to_side_steps, standing_differently, falling, other_side_steps, waiting_for_restart, keeper_before_penalty,
  along_the_line,   // small steps that keep the height of the last line
  gesture
};

struct Gait {
  uint32_t exact = false;    // the class's own pace instead of the one of `speed`; wide because the state has no padding
  float speed = 0;           // km/h
  int32_t style = 0;
  int32_t speed_class = 0;   // SpeedClass
  int32_t direction = 0;     // of the way relative to the body, an index of kDirectionAngle
};

// What the decision asks for: the action request, the same for a player with a controller and for one the computer plays.
struct MoveOrder {
  int32_t kind = 0;             // of the task his decision gives him, not of the action: 2 goes somewhere, 3 has the ball; the rules single some out
  Vec3 target;
  Vec3 look_at;
  bool look_elsewhere = false;  // keep the look point in view instead of turning into the run
  bool steers_back = false;     // with it: steers also towards a target behind him
  std::array<uint8_t, 2> unused{};    // no padding: the match state keeps a goalkeeper's
  int32_t style = 0;            // of standing and stepping: 0 low to 3 upright (style_at()), 4 to 6 a goalkeeper's, 7 with the ball, 8 comes with a save
  int32_t speed = 0;            // 0 stand, 1 walk, 2 jog, 3 run, 4 sprint
  float kmh = 0;
  bool exact = false;           // see Gait
  std::array<uint8_t, 3> unused_2{};
  int32_t gesture = 0;          // 34 to 41 and 47 to 50: a gesture outside of play
  bool early_turn = false;      // sharp turns also at small angles
  uint8_t sharp = 0;            // 1: turn sharply when at speed; 3: never at 45 degrees
  uint8_t quick_start = 0, quick_start_2 = 0, quick_start_3 = 0;  // other clips for a start or turn
  uint8_t hint_4 = 0, hint_5 = 0;
  bool keeper_quick_start = false;  // the same for a goalkeeper's own movement (keeper_move.h)
  int32_t route_points = 0;     // of the way he is sent on
  Vec3 route_end;
};
static_assert(sizeof(MoveOrder) == 5 * sizeof(int32_t) + sizeof(float) + 3 * sizeof(Vec3) + 4 * sizeof(int32_t));

// The clip that is to start in this frame. A run is a mixed set of clips; `clip` then stands for it.
struct ClipStart {
  int32_t clip = -1;
  bool mirrored = false;
  float fade = 0.2f;              // seconds of the crossfade
  float speed = 1.0f;             // of playing
  float from = 0;                 // seconds into the clip
  int32_t start = 0;              // how it follows the clip before: 0 from its own time on, 2 with the same foot, 3 with the other (names probable)
  RunSet run_set = RunSet::none;
  float run_phase = 0;            // 0 to 1 of the stride
};

// What a player's movement keeps from frame to frame.
struct MoveMemory {
  float turn_rest = 0;        // what the clip leaves of a turn, degrees (or per second)
  float goal = 0;             // direction a turn ends in
  float drift = 0;            // degrees per second of a stop
  float time = 0, limit = 0;  // seconds in this phase of movement, and when another may follow
  Gait now, before;
  float start_way = 0, start_seconds = 0, stop_way = 0, stop_seconds = 0, change_way = 0, change_seconds = 0;
  float clip_time = 0, fade = 0;
  uint8_t foot = 0;           // the side a run after this begins with
  RunSet run_set = RunSet::normal;
  std::array<uint8_t, 2> unused{};  // no padding
  float pace = 0;             // 0 to 1
  float turn_scale = 60.0f, steer = 0;  // steering, per second
};

// A player's movement as it stands at the end of a frame.
struct PlayerMovement {
  Vec3 position, position_before;
  float facing = 0;
  float body_facing = 0;      // of the lower trunk
  float way = 0;              // the direction he means to go
  MoveState state = MoveState::entering, state_before = MoveState::entering;
  bool mirrored = false;      // the clip
  bool spins = false;         // a turn of the body is under way (MoveResult::Spin)
  int32_t clip = 0;
  float play_speed = 1.0f;
  std::array<float, 2> lean{};  // degrees he leans into a curve: the pelvis with all above it and the legs, and the belly alone
  MoveMemory memory;
  Vec3 clip_ends_at;          // where the clip takes him until another may follow, as seen when it began
};

static_assert(sizeof(MoveMemory) == 2 * sizeof(Gait) + 17 * sizeof(float) && sizeof(Gait) == 5 * sizeof(float));
static_assert(sizeof(PlayerMovement) == 3 * sizeof(Vec3) + 8 * sizeof(float) + sizeof(MoveMemory));

// Another player as the movement rules see him.
struct MoveNeighbour {
  Vec3 position, step;          // step: of the last frame
  float facing = 0;
  int32_t gait = 0;
  float way = 0, kmh = 0;       // of his expected step
  int32_t work = 0;             // what his decision has him do
  int32_t action = 0;           // kind
  int32_t clip = 0;             // that his action plays (probable)
  float head = 0;               // how high it is, metres
  float action_way = 0;         // the direction his action takes him
  float asked_way = 0;          // +284 of it: the way he is asked to go with the ball
  bool action_counts = true;    // his action is of a kind that others move around
  uint8_t physical = 0;         // ability 40 (name probable)
  bool holds_up = false;        // bit 27 of his action's flags: slows an opponent who runs into him (meaning probable)

  bool lunges = false;          // in the later half of action 11 or 12 (tackles, probable)
  std::optional<int32_t> kicks_in;  // of a kick he is in: match frames until its touch, less one
  bool before_touch = false;    // his clip has not come to its touch of the ball yet
  uint8_t ball_use = 13;        // +60 of his action: 0 a touch is to come, 13 none (probable)
  float hand_to_belly = 100.0f; // metres over the ground from the nearer of his hands (joints 14 and 18) to the belly (7) of the player who looks

  Vec3 expected_step(float rate) const { return match::expected_step(step, facing, gait, rate); }
};

// An opponent as the match keeps them for each player, nearest first.
struct MoveOpponent {
  int32_t player = 255;
  float distance_squared = 0;
  float way = 0;                // direction to him
  bool down = false;            // staggers or falls
};

// The push of another body in this frame.
struct MoveContact {
  int32_t player = 255;
  Vec3 push;
  bool pushes = false;
};

struct MoveMatch {
  int32_t phase = 1;          // 1 in play, 2 and 3 around a restart
  int32_t frame = 0;
  int32_t phase_frames = 0;   // since the phase began
  int32_t restart = 0;        // kind of the last one, or of the one that the match is at,
  int32_t restart_side = 2;   // whose it is,
  int32_t taker = 255;        // and who takes it
  int32_t scene = 0;
  bool restart_waits = false;
  bool wet = false;
  bool ball_dead = false;     // the ball is out of play (probable)
  int32_t dead_until = 0;     // frame (probable)
  bool staged = false;        // a staged scene runs
  int32_t relaxed_except = -1;  // outside of play everybody runs relaxed, except this player
  PitchMeasures pitch;
  Vec3 play_place;            // NextPlay::place; behind it players far away may slow down
  float rate = 60.0f;
  int32_t ball_owner = 255;   // 255: nobody
  float ball_way = 0;           // the direction of the ball's flight
  Vec3 ball_velocity;           // metres per second
  int32_t touch_kind = 0, touch_player = 255, touch_frame = 0;  // the last touch of the ball
  int32_t touch_restart = 0;    // the kind of restart that it was; 0: none
  Vec3 before_touch;            // the ball's velocity in the frame before that touch, as recorded (+92 of the record, which 0x140A17B30 fills)
  std::array<int32_t, 2> goalkeepers = {255, 255};  // of both teams; 255: nobody
  std::array<int32_t, 2> level{};  // of the computer that plays a team, 0 to 600; 0 when a person does
  // Some rules hold for every player of a side that a user plays, most of them only up to a certain value of one of his settings, 0 to 3 (that for changing to another player:
  // probable). Here the least one of the side's users. 0x140A55D40
  static constexpr int32_t kNoUser = 4, kUsualSetting = 1;
  std::array<int32_t, 2> user_setting = {kNoUser, kNoUser};
  bool user_plays(size_t side, int32_t up_to = 3) const { return user_setting[side] <= up_to; }
};

// From the section "freemove.o" of the game's constant_player.bin.
struct MoveConstants {
  std::array<float, 2> lean{};  // the most he leans, degrees
  float lean_steer = 0;         // the steering that asks for it, degrees per second
  bool watches_wide = false;    // watches_ball(): also where the man with the ball decides (Watches::unsettled)
  float watches_near = 0;       // and the metres from the next play within which he watches while he goes away from his goal
};
MoveConstants decode_move_constants(std::span<const uint8_t> section);

// Everything outside the movement itself that its rules look at.
struct MoveSituation {
  const anim::AnimationData& animation;
  const MoveConstants& constants;
  const MoveMatch& match;
  const BallPath& ball;
  int32_t player = 0;
  Runner runner;
  float height = 180.0f;        // cm
  int32_t action = 0;           // kind of the present action
  int32_t clip_frames = 0;      // match frames the present clip has played
  std::array<int32_t, 4> run_frames{};  // of a run: the same for each clip of its set (kRunClips), one of which becomes the present clip
  int32_t speed_class = 0;      // the class of the movement he comes from, for the entering state
  float playing_pace = -1.0f;   // of the mixed run that plays; below 0: none
  float phase_offset[2] = {};   // of the mixed run
  bool covers = false;          // marked in the team's plan (its entry 58): his defending counts instead of the acceleration
  bool settled = false;         // both of his tasks are number 5; meaning not established
  bool active = true;           // takes part in play
  bool by_user = false;         // a user steers him: he may use all of his pace, and keeps it while the ball is dead. 0x140479470
  bool goalkeeper = false;      // the first active player of the team in that position
  bool unlimited = false;       // may use all of his pace: a flag of either team (+46816), or the one player the original exempts by his number, 115894
  bool wanted = false;          // his team's data single him out: its first man at a ball that is nobody's (+120), 50 in his entry at +632, flag at +47300. shortcut: never set, when the decisions come (slice D)
  int32_t last_action = 0;      // kind of the action before,
  bool last_by_table = false;   // and whether that was a dribble by the table (PlayerAction::by_table)
  int32_t foot = 0;             // the entering state: where in the stride the action before ended
  bool blends_slowly = false;   // the entering state: right after certain actions
  float kmh = 0;                // of his last step
  float frames_left = 0;        // of the match's table for him; until he is needed (probable)
  float attack_side = 1;        // 1 or -1 along the pitch
  float last_line = 0;          // where the opponents' last line stands (probable)
  bool team_has_ball = false;   // BallHistory::side is his (+597 of the team's data)
  bool gets_pass = false;       // the ball's owner is about to pass to him, in a way numbered 3 (probable)
  float to_line = 0;            // direction to the goal he attacks, as the match keeps it for him (`kept`)
  KeptDistances kept;           // from the ball and the goals, all players
  float attacks() const { return attack_side < 0.0f ? 270.0f : 90.0f; }   // the direction along the pitch in which his team plays, wherever he is,
  float defends() const { return attack_side < 0.0f ? 90.0f : 270.0f; }   // and the one from which the others come
  int32_t action_frames = 0;    // since the present action began (PlayerAction::frames)
  uint8_t physical = 0;         // ability 40 (name probable)
  uint8_t balance = 0;          // ability 41 (a guess)
  Vec3 heads_for;               // the end of the way his decision has planned
  Vec3 recent_step;             // the mean of his last ten steps
  Vec3 left_foot, right_foot, head;  // head: joint 10 (name probable)
  Vec3 head_before;                  // one frame earlier; which way he lies goes by it
  std::array<MoveNeighbour, 22> players{};
  std::array<MoveOpponent, 11> opponents{};
  MoveContact contact;
};

// What the rules and the actions ask of a player's body in one frame (carried out by move_body).
struct BodyOrder {
  std::optional<float> clip_speed;  // the clips that play now go on at this speed, also while they fade under a new one. 0x141AF6E40
  std::optional<ClipStart> clip;
  std::optional<float> facing;     // at once
  struct Spin { float to = 0; int32_t frames = 0; bool long_way = false, with_clip = false; };   // with_clip: on top of the turn of the clips, else instead of it
  std::optional<Spin> spin;        // the body turns to this direction in so many frames
  bool ends_spin = false;
  // A way over the pitch that replaces the clips' own: to a place in so many frames, with a given first and last step (metres per frame).
  struct Glide {
    Vec3 to;
    int32_t frames = 0;
    Vec3 first, last;
    int32_t slide = 0;             // afterwards the last step goes on for so many frames,
    float drag = 1.0f;             // each one this share of the one before
    int32_t settle = 0;            // then it passes into the clips' own in so many frames,
    float most_change = 0;         // or by at most so many km/h in a frame; 0: at once
  };
  std::optional<Glide> glide;
  bool ends_glide = false;
  std::optional<LiftOrder> lift;   // it goes on when an action ends
  bool ends_lift = false;
  std::optional<Vec3> step;        // of this frame, in the place of the clips' own and of a glide
  std::optional<float> leads;      // in this frame he goes this way, with steps as long as the clips' own. 0x141EB26F0
  std::optional<Vec3> turns_to_see;  // he turns his upper body to this place, slowly
  FeetOrder feet;
  std::optional<HandsOrder> hands;

  // Nothing of an action that is over goes on, neither a turn nor a way of its own. 0x1406EB440
  void ends_action() { ends_spin = ends_glide = true; }
};

struct MoveResult : BodyOrder {
  MoveMemory memory;
  std::optional<MoveState> state;
  std::optional<float> way;        // PlayerMovement::way
};

// One frame of a player's movement. `order` is what his decision or the controller asks for. Changes `motion` except for what the body then does:
// position, facing and whether a turn is under way.
// Not included: a goalkeeper's own way of moving (0x140714AD0; the caller has to check that he does not move like that), the estimate of the way to a
// stop, which only the computer's decisions read, and gestures of arms and look.
MoveResult move_player(const MoveOrder& order, PlayerMovement& motion, const MoveSituation& situation, MatchRandom& random);

// A frame of any action but these: he no longer leans into a curve.
void straighten_up(PlayerMovement& motion, float rate);

// Whether another action may take over from this movement: some clips are not left before a frame of their own. 0x140782570
bool may_leave_movement(const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate);

}  // namespace pes::match
