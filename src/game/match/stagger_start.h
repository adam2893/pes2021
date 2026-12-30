// How a stagger or a fall begins: which clip, to which side, how fast, and how he turns against the other one.
// Source: PES2021.exe 1.01.00, 0x14072F3B0 with its three ways 0x1407302B0 (on the ground), 0x14072F670 (in the air) and 0x140730000 (while blocking), 0x14072C840 (direction),
// 0x14072D5A0 and 0x14072D260 (row of the clip table), 0x14072D0B0 (crossfade).
// Not here: the messages to the match statistics and to the sound at the end of 0x14072F3B0.
#pragma once

#include <array>
#include <cstdint>

#include "anim/animation_data.h"
#include "match/contact_judge.h"
#include "match/match_random.h"
#include "match/player_kick.h"

namespace pes::match {

// What the choice of the row looks at.
struct Blow {
  int32_t speed_class = 0;             // 0 he hardly moves, 1 he runs, 2 fast; 3: he was blocking
  int32_t place = 0;                   // 0 a leg, 1 the body; in the air: 2 on his way up or over the other one, 3 else; 4 and 5: he was blocking
  bool by_ball = false;
  int32_t how = 0;                     // 0 plainly, 1 standing tackle, 2 sliding or with the foot, 3 by somebody low in his way
  float closing_speed = 0;             // km/h
  float relative = 0;                  // metres between both in 0.04 seconds; in the air: now
  int32_t cause = 0;                   // Upset::cause
  int32_t side = 2;                    // 0, 1; 2: none
  float height = 0;                    // of the contact, metres
  float own_speed = 0;                 // straight ahead, km/h
  int32_t draw = 0;                    // 0 to 9999
};

struct StaggerSituation {
  Collider own, other;                 // own.action, clip, frame, touch and phase: before the stagger. run: the step others expect of him, without what others pushed
  bool has_other = false, falls = false;
  int32_t cause = 0;
  Collision met;
  Vec3 from;                           // of the order: direction of the blow
  Vec3 shift;                          // what others pushed him in this frame, metres; 0 if nothing
  Vec3 last_step, earlier_step;        // how he moved in the last frame, and on average in his last ten, metres
  Vec3 other_step;                     // of the other one, with what others pushed
  Vec3 other_head;                     // where it is in his clip; the height is other.head, too
  Vec3 centre, other_centre;           // (guess)
  Vec3 foot_3, foot_6, head;           // own joints 3, 6 and 10
  float size = 1;                      // of his body
  int32_t gait = 0;                    // PlayerData + 64 of the action state: 2 starts, 3 runs (probable)
  int32_t frames_moving = 0;           // how long the action before lasted
  int32_t clip_touch = 0;              // frame of the first touch of his clip
  bool other_swapped = false, other_marked = false, other_near_ground = false;  // marks 36, 7 and 2
  int32_t other_touched = 0;           // joint with which he touched
  float other_speed = 0;               // km/h, as his action state keeps it
  int32_t ball_part = 0;               // part of a body it has met last (BallReport::body_detail)
  float ball_way = 0;                  // direction it flew to before the last frame
  bool ball_near = false;              // closer than 0.4 m to his head
  std::array<bool, 2> ball_at_hips{};  // BallReport::at_hips
  bool last_other_duels = false;       // whoever made him stagger the last time is in a duel now. The original looks at him, not at the present one: it stores the present one later
  int32_t recovery = 40;               // ability 41, as it is now
  float slow_fade = 0.2f;              // slow_fade(…, 0.2) in seconds
  bool marked_60 = false;              // marks 0x60 of the animation object (meaning unknown)
  bool blocks_with_14 = false;         // the part he blocks with is 14
  int32_t match_frame = 0;             // number of the frame in the match: the original draws from it in the air and after a block
  bool low = false;                    // his body is no higher than kBodyHeights[5]
  float rate = 54;
};

struct StaggerStart {
  int32_t row = 0, column = 9, clip = -1;
  bool mirrored = false;
  float speed = 1, fade = 0;           // of the clip; seconds of the crossfade to it
  float turns_to = 0;                  // direction he is turned to within frames_of(12) frames
  bool turns = false;
  int32_t lands = 0;                   // frames within which his height goes down to the ground
  float side = 0;                      // from where the blow counts as coming when the row is chosen, degrees from his facing
  Blow blow;
};

// What he does when he is hit, for the question whether it can be interrupted.
struct Interrupted {
  int32_t action = 0, clip = 0, frame = 0, step = 0;  // step: of the action (animation object + 9308)
  const KickMemory* kick = nullptr;    // actions 8 to 10
  bool in_the_air = false;             // PlayerAction::in_the_air
  float pushed_depth = 0;              // Recovery::pushed_depth
  // action 14, in the way of a kick
  bool dives = false;
  int32_t reaches_with = 0;            // the limb that is to meet the ball
  // actions 56 to 61, a goalkeeper blocks
  float head = 0, size = 1;            // height of joint 10, metres; of his body
  bool marked_60 = false, marked_100 = false, held = false;  // marks 0x60 and 0x100 of the animation object, 8 of its +14211 (meanings not established)
  int32_t free_from = 0;               // frame from which a block can be interrupted
};
// 0x14072E840, with the answers of the kicks (0x140724820), slides (0x140787EC0), players in the way of a kick (0x140729750) and blocks of a goalkeeper (0x140753AD0).
bool may_be_upset(const Interrupted& now, bool falls, const anim::MotionInfo& info, float rate);

int32_t stagger_row(const Blow& blow, const StaggerSituation& s);
int32_t fall_row(const Blow& blow);
float stagger_side(const Blow& blow, const StaggerSituation& s);  // -180 to 180
// On the ground, in the air or while blocking.
StaggerStart begin_stagger(const StaggerSituation& s, const anim::AnimationData& animation, MatchRandom& random);

}  // namespace pes::match
