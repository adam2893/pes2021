// Who looks after whom while the other team has the ball: each opponent who matters gets one man of this team, as far as it has men for it, and keeps him until another man is clearly better placed.
// Source: PES2021.exe 1.01.00, 0x140534A20 with 0x1405346E0 and its parts 0x140531490 (who can), 0x140531810 and 0x140531E00 (who has to), 0x140531260, 0x1405325E0 (which opponents), 0x14052F4F0,
// 0x14052F720 (who keeps his man), 0x140532F70 (who gets a new one). The names, and with them what the numbers stand for, are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (marking_live.py).
// shortcut: only while the match runs. At a restart the original marks by other rules (0x140530320, 0x1405350D0, 0x14052C8B0, 0x14052C720, 0x14052A350); they belong to slice E.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/team_tasks.h"
#include "match/walk_sight.h"

namespace pes::match {

// The section defenceMark.o of constant_team. With each its place in the original's block, eight bytes more than in the section. Metres and degrees.
struct MarkTuning {
  float angle_at_start = 0;                  // +8: in the first quarter of a minute an opponent matters farther from the way of the ball to the goal
  float allows_offside = 0;                  // +20: what the line gives up for a man who does not know the others
  float way_margin = 0;                      // +24: how much later men who do not know each other see that their ways cross
  float user_keeps = 0, user_keeps_ball_man = 0;   // +56, +60: nearer than this a man whom a user steers keeps his opponent
  int32_t goal_margin = 0;                   // +88
  int32_t near_line = 0, near_line_any_way = 0;    // +96, +100: metres from the own line in which an opponent matters
  int32_t at_line = 0;                       // +104
  float angle_kept = 0;                      // +120, +124, +128: what an opponent who has been looked after already may be farther away
  int32_t ahead_kept = 0, side_kept = 0;
  float free_ball = 0;                       // +180: how far a ball moves in eight frames that nobody will get soon
  float angle = 0;                           // +200: from the way of the ball to the goal
  float past_line = 0, past_mean = 0, past_mean_free = 0;   // +208, +216, +272: how far beyond the line an opponent is left to the offside rule
  int32_t helper_ahead = 0;                  // +212
  float nearer_angle = 0;                    // +224
  float reach = 0, reach_ball_man = 0;       // +244, +248: how far a man follows somebody; the second: with a playing style for it
  bool covers_meanwhile = false;             // +284: a man who looks after somebody goes as fast as his covering needs it
  int32_t side_deep = 0;                     // +260: how much farther out an opponent matters with the ball beside the penalty area
};
MarkTuning decode_mark_tuning(std::span<const uint8_t> defence_mark);

// Of each of the 22, beside what the other sights have.
struct MarkPlayer {
  int32_t played = 0, touch = 0;             // the frames of his action, and the one of its touch
  int32_t busy_until = 0;                    // ActionState +34: the frame of it up to which he can do nothing else (probable); 0: it does not say
  bool plays_on = false;                     // +8 bit 9: in a kick, and bit 22: in the action 7 (open)
  bool stops_ball = false;
  bool held_up = false;                      // +8 bit 30, in the action 16 (open)
  float wants_to = 0;                        // +292, degrees
  int32_t next_kick = 25, kicks_to = kNobodyInShape;   // ActB +32 and +28: what he means to do with the ball, as a kind of work, and for whom
};
struct MarkMan {
  int32_t task = 0;                          // ManOrders::task as it is in this frame so far; ShapeMan::task is that of the frame before
  bool in_wall = false;                      // of a free kick (0x140A3C9B0)
  bool tied_to_restart = false;              // he has taken the last throw-in, or has to do with the last free kick (0x140A41CC0)
  bool left_out = false;                     // 0x14052A190
  int32_t presses = 0;                       // +47244: how he goes for the ball; 0 not at all
  bool chosen = false;                       // +47292: he takes the nearest opponent, whoever that is
  int32_t plan_mark = kNobodyInShape;        // the opponent whom the game plan gives him, 0 to 10 (0x1408C50A0)
  int32_t knows_plan = 99;                   // 0x140A61F40: how well he knows what the team wants to play, 0 to 99
  bool has_style_10 = false;                 // CheckPlayingStyle 58
};
struct MarkOther {
  bool after_corner = false;                 // he stands near the goal just after a corner (0x14062C400)
  float told_x = 0;                          // where his team sends him (+620)
  bool passes_and_goes = false;              // +35893
  bool pulls_away = false;                   // a run of the kind 47 counts as one (open)
};
// Everything of both teams is as it was published in the frame before, if nothing else is said.
struct MarkSight {
  const WalkSight* around = nullptr;
  const MarkTuning* tuning = nullptr;
  int32_t frame = 0;                         // of the match
  bool has_ball = false;                     // now
  int32_t last_restart = 0;                  // ShapeSight::restart, but for a set piece that still goes on after it: here it is what it was
  std::array<MarkPlayer, kPlayersOnPitch> players;
  std::array<MarkMan, kShapeMen> men;
  std::array<MarkOther, kShapeMen> others;
  ShapePlaces homes{};                       // ShapeMemory::of_phase[0]
  int32_t kick_for = 255;                    // whom the last touch was for, if it was a kick; 255: nobody, or no kick
  int32_t touch_side = 0, touched_by = 255;  // who touched the ball last,
  int32_t touch_frame = 0, touch_64 = 0;     // when, and +64 of that touch (open)
  Vec3 ball_in_8;                            // the ball in eight frames
  bool deep_wing = false;                    // the ball is beside the penalty area of this team or little before it (kDeepWing)
  int32_t singled_out = kNobodyInShape;      // +1756: an opponent whom the team takes care of in another way, 0 to 21
  bool user_helps = false;                   // a user plays this side with at most this much help with his passes: 3 (0x140A55D40)
  int32_t leader_knows = -1;                 // MarkMan::knows_plan of the captain (0x1408C5020, probable); below 0: he is not on the pitch
  std::array<int32_t, 2> takers{kNobodyInShape, kNobodyInShape};   // of the last restart (match +5948), 0 to 21
  bool presses = false;                      // +42300: the whole team presses,
  int32_t press_frames = 0;                  // +42308: and since when
  int32_t at_own_line = kNobodyInShape;      // the man whose body is the own offside line, 0 to 21
  bool set_piece = false;                    // 0x140A533A0
  bool stopped = false;                      // the training does without it, or the match has been stopped
};

// What a team keeps of it from frame to frame. Part of the match state: plain values, no padding.
struct MarkMemory {
  std::array<int32_t, kShapeMen> follows{};  // whom each man looks after, 0 to 21; 255: nobody
  int32_t between = kNobodyInShape;          // the man whom a user has placed between the ball and the goal, 0 to 21
  std::array<int32_t, kShapeMen> changes_to{}, changes_since{};   // the opponent, 0 to 10, whom a man will take over once he has understood it, and the frame in which that began
  std::array<int32_t, kShapeMen> keeps{}, settled_on{};           // frames for which a man who has just given up his opponent stays with the new one, and who he is himself
  MarkMemory() { follows.fill(kNobodyInShape), changes_to.fill(kNobodyInShape), settled_on.fill(kNobodyInShape); }
};
static_assert(sizeof(MarkMemory) == (5 * kShapeMen + 1) * sizeof(int32_t));

// One frame of it.
void assign_marks(const MarkSight& sight, MarkMemory& memory);
// After it: whoever looks after somebody gets that as his task, unless he has something more urgent to do, and whoever does not any more goes back to what he had before.
void order_markers(const MarkSight& sight, const MarkMemory& memory, TeamOrders& orders);

// Teams of every level do, except in some kinds of training.
bool marks_at_all(const MarkSight& sight);

}  // namespace pes::match
