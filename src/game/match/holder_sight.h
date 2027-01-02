// The man with the ball, or the one of his team who goes for it: what he knows of himself and of this moment before he decides what to do with the ball.
// Source: PES2021.exe 1.01.00, 0x14063C9F0 (himself), 0x14063A290 and 0x14063A490 (the moment), 0x14063CD90 (who is in a part of the pitch); the names are probable.
// fidelity: exact against the original functions in a recorded match in which nobody holds a pad (holder_live.py).
#pragma once

#include <array>
#include <cstdint>

#include "match/ball_path.h"
#include "match/walk_sight.h"

namespace pes::match {

// An entry in the match's log of what happened: the last one of its kind.
struct LoggedEvent {
  int32_t known = false, side = 0, frame = 0;
};

// What one of the 22 can do, as he is now.
struct Abilities {
  int32_t dribbling = 0, finishing = 0, low_pass = 0, lofted_pass = 0, speed = 0, physical = 0, kicking_power = 0, jump = 0;   // `jump` is a guess
  int32_t height = 0;                        // cm
  int32_t weak_foot = 0;                     // how well he uses it, 0 to 3
  bool left_footed = false;                  // the value 1 of it; which foot that is follows from where he likes to shoot from (probable)
  uint64_t skills = 0;                       // a bit each, in the live values (+64) as in the roster (+72, 0x14063E960); which is which is open
  uint32_t playing_style = 0;                // +72 and +80: one bit
  uint32_t computer_styles = 0;              // +76 and +84 (0x14063E830): how the computer plays him, a bit each. 1 dribbles through many, 2 runs past them, 3 crosses early, 4 comes inside to shoot, 5 shoots from far, 6 long balls (probable)
  bool skill(int number) const { return (skills >> number & 1) != 0; }
  bool plays(int number) const { return (playing_style >> number & 1) != 0; }
  bool computer(int number) const { return (computer_styles >> number & 1) != 0; }
};

// What he reads of the match besides what every man of his team does.
struct HolderSight {
  const WalkSight* around = nullptr;         // as his team sees it
  const BallPath* ball = nullptr;            // its foreseen way
  int32_t player = 0, frame = 0;
  // The last touch of the ball.
  struct Touch {
    int32_t kind = 0, side = 0, frame = 0;
    int32_t in_a_row = 0;                    // the how manieth of the same man (probable)
    Vec3 place, velocity;                    // of the ball, after it
    int32_t detail = 0;                      // +56: BallHistory::Touch::how
    int32_t feint = 0;                       // +64: BallHistory::Touch::number
    bool again = false;                      // the touch before was the same man's, of the same kind, detail and feint
    bool by_somebody = false;                // it is known who touched it, and he was of
    int32_t by_side = 0;                     // this side
    int32_t by = kNobodyInShape;             // 0 to 21
    bool lifted = false;                     // +69: a through pass that goes high
  } touch;
  LoggedEvent won, taken_over;               // kinds 37 and 12; what they stand for is a guess
  struct Pass {
    int32_t known = false, frame = 0, from = kNobodyInShape, to = kNobodyInShape;   // players, 0 to 21
  } last_pass;                               // kind 24: the last one that arrived, and when
  struct {
    int32_t known = false, his = false, count = 0;
  } event_8;                                 // kind 8: the ball went to somebody or from him, and whether it is his now; `count` is open
  bool restart_played = false;               // the restart that the match still counts as one has been taken already
  bool touched_now = false;                  // somebody has touched the ball in this frame: an event of kind 7 (0x140A17B30)
  int32_t ball_cause = 0;                    // FlightCause
  Vec3 restart_place;                        // where the last restart is taken
  float luck = 0;                            // the number that the match draws for a frame (registry +864), 0 to 1,
  int32_t percent = 0;                       // and another of 0 to 99 (+4; who draws it is open)
  Vec3 meets_ball, newest_meeting;           // where he means to meet the ball (BoardPlayer)
  int32_t played = 0, touch_at = 0;          // frames of what he does: now, and at its touch
  Vec3 next_touch;                           // where the last one who touched the ball aimed it at (ball +10236): in a dribble his own next touch; y below 0: nowhere
  std::array<int32_t, 2> takers{kNobodyInShape, kNobodyInShape};   // of the last restart (match +5948)
  std::array<Abilities, kPlayersOnPitch> men;
  std::array<int32_t, kShapeMen> sent{};      // TeamData +652: how the team sends each of his own, 0 to 7; 7 counts for a long pass
  std::array<int32_t, 3> wishes{};           // three settings of his own in the roster (+436), 0 to 2: how he dribbles, passes and crosses (probable)
  // How the match stands, and what the team is told.
  std::array<int32_t, 2> goals{};
  int32_t period = 0, minute = 0;            // 3: the first of the second half's kinds (match +4456)
  int32_t user_order = 0;                    // what its user told the team last (TeamData +1748); 6 makes everybody play as if he were pressed
  int32_t daring = 0, haste = 0;             // TeamData +308, 0 to 4, and +4: how much the team risks; the names are guesses
  bool all_forward = false, crosses_early = false;   // +47266 and +46816 (guesses)
  int32_t crosser = kNobodyInShape, long_passer = kNobodyInShape;   // +16, +24: who crosses without thinking twice, and who plays long balls so
  std::array<int32_t, 2> attack_frames{};    // +44, +48: since when two things about the attack are so (open which)
  bool behind_line = false;                  // +64 is 1: the team wants the ball behind the line,
  int32_t runs_behind = kNobodyInShape;      // and for him (+68)
  bool restart_waits = false;                // match +4564 (a guess)
  int32_t open_side = 0;                     // +8: 1 the right, another the left, 0 none (probable): where the team wants to take the ball from the other side
  bool side_settled = false;                 // +72 is not 0: whom he looks for over there stays as it is (a guess)
  float trunk = 0;                           // where the upper part of his body points, degrees
  int32_t next_action = 0;                   // what he will do next (+20 of what the board knows of him)
  int32_t next_detail = 25;                  // +32 of it (open; 25: nothing)
  bool touches_ball = false;                 // he plays the ball in this frame (ActionState +8 bit 0, probable)
  bool asks_58 = false;                      // +5036 is 3 and +5089 is 0 of what the board knows of him: HolderOrder::flag_58 (open)
  float wants_to = 0, asked = 0;             // ActionState +284 and +292: the way he wants to go, and the one he is asked for

  // Whether he is the one who decides (is_ball_man).
  bool waits_for_user = false;               // a user plays this side, and steers somebody else of it
  bool told_apart = false;                   // TeamData +1700 is not 0 for him (open)
  bool in_his_hands = false;                 // a goalkeeper's ball (ActionState +8 bit 5, probable)
  bool may_use_hands = false, may_pick_up = false;   // the goalkeeper of his side; and the ball is in his penalty area (kept +152058, +152060)
  int32_t keepers_man = kNobodyInShape;      // TeamData +19268: the one whom the goalkeeper looks for with a long ball; who chooses him is open
  float clears_to = -1;                      // where he would clear the ball to now: best_clearance(),
  float clears_anyway = 0;                   // and when he has to (clearance_way)

  const ShapeSight& team() const { return *around->team; }
  const Walker& me() const { return around->walker(player); }
  const Abilities& his() const { return men[static_cast<size_t>(player)]; }
  const PitchPlayer& body() const { return around->on_pitch(player); }
  float ball_kmh() const;                    // 0x140A57650
  float kmh(int32_t who) const;              // 0x140477130: as the others expect him to move
};

// Of himself. B+28
struct Holder {
  int32_t player = 0, man = 0, side = 0;
  float attack = 90, up = 1;                 // the way his team attacks: in degrees, and as 1 or -1
  Vec3 place, along;                         // on the pitch; x forwards
  float facing = 0;                          // with the ball: half way to where he is asked to go
  Role role = Role::none;
};
Holder holder_of(const HolderSight& sight);

// What is left of the moments before.
struct HolderMemory {
  int32_t frames = 0, with_ball = 0;         // for how long he thinks about the ball, and has it
  int32_t steady = 0;                        // and has it without being asked for anything, or while it hardly moves
  float luck = -1;                           // HolderSight::luck when he began
  float wanted = -1;                         // HolderSight::wants_to when it changed last
  int32_t turned = false;                    // and it has changed since the last touch of the ball
};
// B+120
struct HolderMoment {
  bool at_restart = false;
  int32_t since = 0;                         // frames since one of the two events of his team
  float luck = 0;                            // HolderMemory::luck
  int32_t soon = 0;                          // a third of a second, in frames
  Vec3 place, velocity;
  float facing = 0;
  float looks = 0;                           // towards the ball, if he does not have it
  Vec3 ball;                                 // where he plays it
  Vec3 goal, own_goal;
  bool has_ball = false;
  int32_t with_ball = 0;                     // HolderMemory::with_ball
  bool controls = false;                     // and it does not bounce from him (probable)
  bool comes_high = false;                   // he has to take it out of the air
  bool way_to_goal = false, way_forward = false;   // nobody of the others is on it
  bool beside_area = false;                  // the ball is far out at the side, level with the penalty area,
  bool wide = false;                         // or before it
  bool forwards_up = false;                  // most of the forwards are where the shape has them
};
HolderMoment holder_moment(const HolderSight& sight, const Holder& he, HolderMemory& memory);

// A part of the pitch before somebody: a fan that begins `back` metres behind `from`.
struct Fan {
  Vec3 from;
  float way = 0, length = 0, width = 0, back = 0;
};
struct MenInFan {
  int32_t count = 0, nearest = kNobodyInShape;
  std::array<std::pair<int32_t, float>, kShapeMen> men{};   // and the squares of their distances from `from`
};
// Those of `side` who will be in it in so many frames, or cross its middle until then. 0x14063CD90
MenInFan men_in_fan(const HolderSight& sight, int32_t side, const Fan& fan, bool keeper, float frames);
// He is in the fan, but not in its part nearer than `near`. 0x140A53DF0
bool in_fan(const Vec3& place, const Vec3& from, float way, float width, float far, float near);

}  // namespace pes::match
