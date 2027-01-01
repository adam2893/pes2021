// Which standing tackle a player makes: the kinds that fit the moment, and of their movements the first that brings him to the ball or to the opponent.
// Source: PES2021.exe 1.01.00, 0x140791870 (the search) with 0x140790D30, 0x140790960, 0x140791000, 0x140790000 (what the two do), 0x14078F4F0 (speed), 0x14078E5A0
// (kinds), 0x14078B550, 0x14078F290, 0x14078FE90 (rows), 0x14078A640 and 0x140789F70 (one row). The limits come from the section tackle.o of the game's constant_player.bin.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>

#include "match/ball_path.h"
#include "match/pitch_math.h"

namespace pes::anim {
struct AnimationData;
}

namespace pes::match {

struct TackleConstants {
  float back_limit = 0, limit_idle = 0, limit_move = 0;  // change of speed that may be hidden in the steps, km/h
  float turn_idle = 0, turn_move = 0;                    // degrees his body may turn on the way
  bool shoulder_computer = false, shoulder_steered = false;            // shoulder to shoulder by itself: for the computer, for the user
  bool step_in_computer = false, step_in_steered = false;              // the short one before the opponent
  float enter_speed = 0;                                 // km/h from which he tackles out of a run
  int32_t near_cut = 0, middle_cut = 0, far_cut = 0, shoulder_cut = 0; // 60ths of a second left out at the start
  bool holds = false, shoulder_only = false, steps_far = false;
  float step_in_slide = 0;                               // metres to the side over the whole movement
  // What holds back a player who would tackle by himself (self_tackle.h):
  int32_t running = 2;                                   // 2: a steered player may do it out of a plain run; else, when he keeps his eyes on the ball, only at a pace that the next two allow
  bool at_most_paces = false, at_second_pace = false;
  float near_own_line = 0, deep = 0;                     // near the line of his last men and deep in his own half: how far off the opponent's touch has to be, 1 at the start of its movement, 0 at the touch
  float front_slow = 0, front_fast = 0;                  // degrees off the opponent's front from which he may come, below 11 km/h of the other one and above
  bool past_him = false;                                 // a good tackler also from further behind, if the ball is on his side
  float touch_seen = 0;                                  // share of an opponent's kick from which a pressing player reacts to where it goes
  bool given() const { return front_slow > 0.0f; }       // without them nobody tackles by himself
};
TackleConstants decode_tackle_constants(std::span<const uint8_t> section);

// One of the two, as the match published him.
struct TackleBody {
  int32_t action = 2, frame = 0, touch = 0;  // touch: frame of the touch his action is about; 0: none
  int32_t clip = 0, gait = 0;                // gait: 1 stands, 2 starts, 3 runs, 5 slows down or waits (names probable); 0 in an action that has none
  int32_t work = 0;
  float facing = 0, way = 0, kmh = 0;        // way, kmh: as MoveNeighbour
  float second_way = 0;                      // a direction the match keeps beside the facing; meaning not established
  float kick_way = 0;                        // where his kick or touch sends the ball
  Vec3 place, step, expected;                // step: metres in this frame; expected: what others count on (MoveNeighbour::expected_step), less what pushed him
};

struct TackleSituation {
  const anim::AnimationData& animation;
  const BallPath& ball;
  const TackleConstants& constants;
  TackleBody own, other;                     // other: whom he takes the ball from
  int32_t who = 255, owner = 255;            // number of that player; owner of the ball
  int32_t kind = 0;                          // of the order: 0, 2 or 3 by button, 5 when the owner is about to play the ball elsewhere
  bool pressing = false;                     // comes out of pressing, not of the button
  bool charges = false;
  std::optional<Vec3> owner_place;
  float body = 1.0f, rate = 54.0f;
  float ball_way = 0;                        // direction of its flight
  bool ball_moves = true;
  int32_t frame = 0, last_touch = 0;         // of the match
  uint8_t ball_winning = 0, aggression = 0;  // abilities 30 and 31 (names probable)
  int32_t aggressive = 0;                    // 0 to 2
  bool steered = false;
  int32_t pace = 0;                          // the action he is in while he chooses: 13 once the tackle has begun, 3 when it is only considered out of watching
};

struct Tackle {
  int32_t row = 2410, column = 9;            // of the clip table
  int32_t clip = -1;
  bool mirrored = false;
  float turn = 0;                            // that his body has made at the touch
  int32_t frames = 0;                        // of the match until the touch
  int32_t cut = 0;                           // 60ths of a second left out at the start
  float play_speed = 1.0f;
  Vec3 ball, tried, ball_step;               // where he meets it; the last place that was tried; metres the ball goes in the next frame
  int32_t who = 255, distance = 0;           // distance: class of the movement
  int32_t kind = 7;                          // 1 holds, 2 shoulder, 3 short shoulder, 4 step in, 5 and 6 from behind, 7 usual, 8 close by
  int32_t reason = 7;                        // 0: he gets there; as ReachResult::reason, 7 nothing was tried
  Vec3 place, change;                        // as ReachResult
  float spare = 0;                           // metres
};

// The frames that a ball must be away at least for him to tackle for it, by how fast he goes forward (`step`: metres in this frame) and by the class of the movement's distance. 0x14078E470
int32_t soonest_tackle(const Vec3& step, float facing, const TackleConstants& constants, float rate, int32_t distance = 0);

// Whether he gets there; without a movement that does, `tackle` holds the one that came closest.
bool choose_tackle(const TackleSituation& situation, Tackle& tackle);
// Whether he may begin one by himself while he presses: that, not from behind the other one, with nobody in between and not for a ball that is too high for his feet. 0x1407902C0.
// `sends_way`: where the other one's action sends the ball (SlideOpponent::goal_way); `somebody_between`: somebody within so many metres of the ball's way to him gets to it before him (match_board.h).
bool may_tackle_by_himself(const TackleSituation& situation, float sends_way, const std::function<bool(float half_width)>& somebody_between, Tackle& tackle);

}  // namespace pes::match
