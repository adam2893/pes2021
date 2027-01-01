// Where a goalkeeper stands while nothing asks him for a save: on the line between the danger and his goal, how far out, how fast and in what manner he goes there, and what he watches.
// Source: PES2021.exe 1.01.00, KeeperBasePosition: 0x1409E2A80 (what he guards against), 0x1409DC040 (where he goes) with 0x1409DE8C0 (an opponent has the ball), 0x1409DF7D0 (his side has it),
// 0x1409DD470 (nobody else is between them), 0x1409E0390, 0x1409DA470, 0x1409D9B40; 0x1409E1500, 0x1409E1760, 0x1409E2370 (how fast), 0x1409DB680, 0x1409E4230 (facing the ball or not),
// 0x1409E0BF0 (his way there), 0x1409DA6C0 (what he looks at), 0x1409F3930 (his bearing); 0x140509170 (left_alone).
// fidelity: exact against the original functions run in the emulation oracle (keeper_place_check.py), but for somebody who stands exactly on the ball. Not included, each with its slice: corners, free kicks and penalties, scenes,
// a wide lead and playing for time (E), the line that the tactics draw for the defence (D), small gestures of his hands, and the rules for one goalkeeper alone (player 33185).
#pragma once

#include <array>
#include <cstdint>

#include "match/match_board.h"
#include "match/match_random.h"
#include "match/way_plan.h"

namespace pes::match {

struct NextPlay;

// What he keeps from frame to frame while this is his work; empty when it begins anew. Part of the match state: plain values, no padding.
struct PlaceMemory {
  int32_t rule = 0;                          // 1 an opponent has the ball, 2 his side, 3 he is alone with him
  int32_t stage = 0;                         // of the rule: 0 he works out a new place, else he goes to the one he has
  Vec3 kept;                                 // that place, and the frame of it
  int32_t kept_frame = 0;
  int32_t begun = 0;                         // the frame in which he took up this work
  Vec3 danger;                               // the point he guards against: near the ball
  Vec3 nearest;                              // to him on the line from there to his goal
  float shot_way = -1;                       // the way of a shot that he sees coming; below 0: none
  float ahead = 0;                           // how far before his goal while his side has the ball
  int32_t side_step_frame = 0;               // now and then he stands a little beside the best place
  float side_step = 0;
  int32_t shift_frame = 0;                   // he covers the side where fewer of his team-mates stand, by these degrees
  float shift = 0;
  int32_t on_line = 0;                       // he waits near his line
  int32_t gait_frame = 0, gait = 0;
  int32_t faces_frame = 0;                   // since when he goes with his eyes on the ball; 0: he does not
  int32_t turned = 0;                        // he has turned back to the ball after a save
  int32_t mode = 1;                          // 10: the ball is near, others not established
};
static_assert(sizeof(PlaceMemory) == 12 * sizeof(int32_t) + 4 * sizeof(float) + 3 * sizeof(Vec3));

struct KeeperPlaceView {
  const MatchBoard& board;
  int32_t player = 0;
  float attack_side = 1;                     // as KeeperSight's
  int32_t gk_awareness = 40;
  bool goes_out = false, stays_near = false; // two ways of keeping goal that he can have (names probable)
  bool side_has = false;                     // his side had the ball last, for so many frames
  int32_t side_frames = 0;
  int32_t phase_frames = 0;                  // since the phase of the match began
  std::array<bool, 22> plays{}, in_field{};  // on the pitch; not as a goalkeeper
  float last_line = 0;                       // where the last man of his side stands, as x
  float defence_line = 0;                    // where the tactics want him, counted in the direction of his attack
  bool alone = false;                        // left_alone()
  struct {
    int32_t kind = 0, side = 2, frame = 0;
    Vec3 place;
    bool his = false;
    int32_t restart = 0;
  } touch;                                   // the last one of the match, KeeperMindView::touch
  bool beaten = false;                       // KeeperDecision::beaten
  int32_t beaten_from = 0;
  bool other_way = false;                    // MoveOrder::look_elsewhere that he was asked for last
  Vec3 looks_at;                             // and look_at
  int32_t style = 0;                         // and style
  Vec3 stops;                                // stop_offset of the last frame
  int32_t work = 63, work_before = 63;       // of the last frame, and the other work before it
  bool hands = true;                         // he may use his hands
  bool held = false;                         // a goalkeeper has the ball in his hands
  WayPlan way;                               // that he is on
};

// How soon he would be somewhere, in match frames. 0x14210AA30
class KeeperRuns {
 public:
  virtual ~KeeperRuns() = default;
  virtual float frames_to(const Vec3& place) = 0;
};

struct KeeperPlaceOrder {
  int32_t action = 3;                        // 2 he runs, 3 he goes with his eyes on something
  Vec3 target, look_at;
  int32_t pace = 0;                          // 0 to 4
  int32_t corners = 0;                       // of a way that is not straight, WayWish::corners
  std::array<Vec3, 3> corner;
};
KeeperPlaceOrder keep_place(const KeeperPlaceView& v, KeeperRuns& runs, PlaceMemory& m, MatchRandom& random);

// How he holds himself on his way to a place while he keeps his own: MoveOrder::style, 1 to 6. 0x1409F3930
int32_t keeper_bearing(const KeeperPlaceView& v, const Vec3& target, bool saving_run = false);

// Nobody but him is between an opponent with the ball and the goal. `next_dribble`: where the owner of the ball touches it next while he runs with it. 0x140509170
bool left_alone(const KeeperPlaceView& v, const NextPlay& next, const Vec3& next_dribble);

}  // namespace pes::match
