// From body clips to the pitch: plays a player's clips, mixes them, and moves and turns him as far as they carry him.
// Source: PES2021.exe 1.01.00, the rules found in the animation engine (docs/me/animation.md, "From clips to the pitch"; 0x141EB4650, 0x141B109C0,
// 0x141AEE290, 0x141AEE840, 0x141EB1A50, 0x141EB1BF0) and checked against recorded matches (body_check).
// fidelity: behavioural. The engine's own mixing of whole skeletons is not reproduced, only what it does to place and direction of the player.
#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

#include "formats/anim/clip.h"
#include "match/body_push.h"
#include "match/foot_lead.h"
#include "match/player_move.h"
#include "match/running_form.h"

namespace pes::match {

// How he holds himself after a frame, seen from his place and facing: x to his side, y up, z ahead, metres.
// Lean and look are in it.
struct Stance {
  Vec3 left_foot, right_foot, head;
  Vec3 pelvis, belly, chest, left_knee, right_knee, left_hand, right_hand;
  Vec3 left_heel, left_toes, right_heel, right_toes;
};

// What the body does in one frame, in the player's own axes before the frame.
struct BodyStep {
  float side = 0, ahead = 0;  // metres
  float turn = 0;             // degrees
  anim::Pose pose;
};

// How a clip takes over from the ones before it.
struct Fade {
  float seconds = 0;  // until it plays alone
  int32_t age = 0;    // frames since it was started; 0: before its first
};

// One clip that plays, or a run: two neighbours of a set of clips that stay in step.
struct PlayingClip {
  int32_t clip = -1;            // -1: none
  RunSet run_set = RunSet::none;
  bool mirrored = false;
  bool in_step = false;         // until it plays alone it shares the stride of the clip before
  uint8_t unused = 0;           // no padding
  float time = 0;               // ticks, kTicks a second: the original counts in them, and rounds; of a run the phase, 0 to 1 of its stride
  float went_on = 0;            // in the last frame, as the difference of the two rounded seconds(); not of a run
  float speed = 1.0f;
  float pace = 0;               // of a run
  Fade fade;
  BodyStep step;                // of the last frame

  static constexpr float kTicks = 4800.0f;
  float seconds() const { return time * (1.0f / kTicks); }   // not of a run
};

// The newest two clips go on. What is older only repeats its last step until the fades above it are through.
struct LeftClip {
  Fade fade;
  BodyStep step;
};

struct PlayerBody {
  PlayingClip now, before;
  std::array<LeftClip, 6> left{};  // the oldest first
  int32_t left_count = 0;
  float old_stride = 1.0f;         // seconds of the stride of `before` when `now` started
  float spin_from = 0, spin_turn = 0;  // a turn to a fixed direction, evenly in so many frames; it replaces the turn of the clips,
  int32_t spin_with_clip = false;      // or adds to it
  int32_t spin_frames = 0, spin_frame = 0;
  struct Glide {                       // BodyOrder::Glide while it goes on
    Vec3 first, middle, last, extra;   // steps; `extra` is added to each, so that he arrives
    Vec3 now;                          // the last step he has made on it
    int32_t frames = 0, frame = 0;
    int32_t slide = 0, settle = 0, settling = 0;  // slide counts down
    float drag = 1.0f, most_change = 0;
  } glide;
  BodyLift lift;
  struct Shown {                   // the whole pose, and where he shows it
    anim::Pose pose;
    Vec3 at;
    float facing = 0;
    int32_t seen = 0;              // 0 until his first frame: he has not moved here from anywhere
  } shown, shown_before;           // after the last frame and after the one before
  Stance stance;                   // of `shown`
  Vec3 pelvis_before, head_before; // their places on the pitch one frame earlier
  Vec3 set_back;                   // by a contact at the end of the last frame (body_push.h); his next step begins there, nobody has seen him there
  Trunk capsule;                   // his trunk as others run into it
  float trunk = 0;                 // where the lower trunk points over the pitch; the rules see it a frame later (PlayerMovement::body_facing)
  struct Look {                    // how far he has turned to BodyOrder::turns_to_see
    Vec3 at;
    float turn = 0;                // degrees; his waist takes a part of it
    float share = 0;               // of it that shows, 0 to 1, while that begins or ends
  } look;
  struct Arms {                    // a second clip that plays above the hips alone (ArmReach, ball_in_hands.h)
    enum Covers : int32_t { upper_body, with_one_arm, only_arms };   // with_one_arm: the right one, mirrored the left one
    int32_t clip = -1, mirrored = 0;
    Covers covers = upper_body;
    float time = 0;                // seconds
    float share = 0, change = 0;   // how much of it shows, 0 to 1, and by how much more in a second
  } arms;
  struct Kept {                    // Parts that `arms` covered wholly when `now` started did not start to fade anew: they go on with the fade they were in.
    Fade fade;
    int32_t parts = 0;             // a bit each, numbered as in anim::Mask
  } kept;
  FootLeads feet;
  std::array<LimbLead, 2> hands;   // left, right
  RunningForm form;
  std::array<Vec3, 20> steps{};    // over the pitch, the newest at `step`
  int32_t step = 0;
};
static_assert(std::is_trivially_copyable_v<PlayerBody>);
static_assert(sizeof(PlayingClip) == 6 * sizeof(float) + sizeof(Fade) + sizeof(BodyStep));
static_assert(sizeof(BodyStep) == 3 * sizeof(float) + sizeof(anim::Pose) && sizeof(anim::Pose) == (3 + 4 * anim::kBones) * sizeof(float));
static_assert(sizeof(PlayerBody::Shown) == sizeof(anim::Pose) + sizeof(Vec3) + sizeof(float) + sizeof(int32_t));
static_assert(sizeof(PlayerBody) == 2 * sizeof(PlayerBody::Shown) + sizeof(PlayerBody::Arms) + sizeof(PlayerBody::Kept) + 2 * sizeof(PlayingClip) + 6 * sizeof(LeftClip) + 9 * sizeof(float) + sizeof(Stance) + sizeof(Vec3) + sizeof(Trunk) + sizeof(PlayerBody::Look) + sizeof(PlayerBody::Glide) + sizeof(BodyLift) + sizeof(FootLeads) + 2 * sizeof(LimbLead) + sizeof(RunningForm) + 22 * sizeof(Vec3));
static_assert(sizeof(LimbLead) == sizeof(int32_t) + 3 * sizeof(float) + sizeof(Vec3));
static_assert(sizeof(PlayerBody::Glide) == 5 * sizeof(Vec3) + 7 * sizeof(int32_t));
static_assert(sizeof(RunningForm) == sizeof(anim::Bends) + sizeof(LimbLead) + sizeof(Vec3) + sizeof(float) + 3 * sizeof(int32_t));

// How long some of his bones are beside those of a usual player of his height. The rest follows: neck and collars from his height, the legs from Performer::body.
struct Proportions { float chest = 1.0f, head = 1.0f, shoulders = 1.0f, arms = 1.0f; };

struct Performer {
  const anim::AnimationData& animation;
  float body = 1.0f;  // Runner::body: of his model
  float rate = 54.0f; // frames of the match per second
  float size = 1.0f;  // PlayerTraits::size: what the rules count with. Near `body`, not equal
  RunningStyle style{};
  Proportions proportions{};

  // His bones, still to be multiplied by `body`: the pelvis is as far below the hips in a tall player as in a short one, and only his legs are as long as `body` says.
  anim::Skeleton skeleton() const;
};

// The way over the pitch that begins at `from`.
PlayerBody::Glide start_glide(const BodyOrder::Glide& order, const Vec3& from);
Vec3 way_on_glide(PlayerBody::Glide glide, int32_t frames);  // how far it leads in so many frames, at most to its end; 0x141EB2950

// Starts a clip over the ones that play. `pace`: of this frame, which a run that is left still takes.
void start_clip(PlayerBody& body, const ClipStart& start, float pace, const Performer& performer);

// Plays one frame of the clips. `pace` is for a run.
BodyStep play_clips(PlayerBody& body, float pace, const Performer& performer);

// One frame: starts what the rules or his action ask for, plays, and moves and turns the player. `steers`: his action steers him (MoveMemory::steer).
// The step the newest clip alone makes in the next frame, in the player's own axes, for a body of normal size.
Vec3 step_of_clip(const PlayerBody& body, const Performer& performer);
Vec3 step_of_clip(int32_t clip, float seconds, const Performer& performer);   // from there on, played alone at its own speed, not mirrored

void move_body(PlayerBody& body, PlayerMovement& motion, const BodyOrder& asked, bool steers, const Performer& performer);

// The clip over his arms: shows fully after `fade` seconds, or goes in so many. `frames`: 1 when it is told after move_body.
void start_arms(PlayerBody& body, int32_t clip, bool mirrored, PlayerBody::Arms::Covers covers, float fade, float rate, int32_t frames = 0);
void end_arms(PlayerBody& body, float fade, float rate, int32_t frames = 0);

// How long a clip has played, in match frames as the rules count them (MoveSituation::clip_frames) and in seconds. Of a run its two clips play; any other
// clip gives 0, also one that stands for the run (0x1406E68C0).
int32_t frames_played(const PlayerBody& body, int32_t clip, const Performer& performer);
float seconds_played(const PlayerBody& body, int32_t clip, const Performer& performer);
float length_in_seconds(const PlayerBody& body, const Performer& performer);  // the present clip
bool plays(const PlayerBody& body, int32_t clip, const Performer& performer);  // shows at all, also while it goes out; 0x1406EBEE0
bool crossfades(const PlayerBody& body, const Performer& performer);       // the clip before still shows
FormView form_view(const PlayerBody& body, const PlayerMovement& motion, const Performer& performer);   // what his way to hold himself goes by in this frame
Vec3 mean_step(const PlayerBody& body, int32_t frames);                    // of his last frames, up to 20. 0x141EB50B0: its argument 1 means the last frame, 2 to 9 ten frames, 10 to 19 twenty

// Whether the part of his body that the clip's first touch is made with is at the ball: less than 22 cm from it. For tackles and slides. 0x140787C00
bool foot_meets_ball(const PlayerMovement& motion, const FootLeads& feet, const Vec3& ball, const Performer& performer);

}  // namespace pes::match
