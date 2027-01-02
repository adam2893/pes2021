// The questions that several kinds of runs ask (runs.h). Men of this team are counted from 0 to 10; whoever is counted from 0 to 21 is called a player.
// Source: PES2021.exe 1.01.00, the addresses are at each of them; the names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (runs_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "match/runs.h"

namespace pes::match {

struct RunRules {
  static constexpr int kNone = kNobodyInShape;
  using Men = std::array<int, kShapeMen>;

  explicit RunRules(const RunSight& sight);

  // What he can do.
  bool strong_in_air(int man) const;         // 0x140644210
  bool is_target(int man) const;             // 0x140644F10
  bool heads_from_behind(int man) const;     // 0x14061B590
  bool heads_at_far_post(int man) const;     // 0x14061B660
  bool lone_forward(int man) const;          // 0x1405A5FF0

  // What the man with the ball may do.
  bool may_cross(int man) const;             // 0x140643A30; `man`: who would run in
  bool can_cross_now() const;                // 0x140643F50
  bool has_open_wing(bool wide) const;       // 0x140694EE0
  bool has_room() const;                     // 0x1405A5240
  bool quick_counter() const;                // 0x1405AAF00
  int wanted_in_box() const;                 // 0x140642D00

  // What he does.
  bool runs(int man) const;                  // 0x1405A4830
  const RunMan& plans_of(int32_t player) const { return (player / kShapeMen == t.side ? s.men : s.others)[static_cast<size_t>(player % kShapeMen)]; }
  bool lies(int man) const;                  // 0x140A53460
  Vec3 run_end(int man) const;               // 0x140596C30: where the run crosses the offside line, or ends
  bool through_for(int man, bool ordered) const;   // 0x1405A7FE0: a through pass is played to him, or is to be
  bool cross_for(int man) const;             // 0x1405A7BE0
  bool short_pass_to(int man) const;         // 0x1405A7D10: the same of a short pass
  bool forward_waits(int man) const;         // 0x140644B80
  bool runs_free(int man) const;             // 0x140644650
  bool waits_for_cutback(int man) const;     // 0x140644930
  bool near_who_turned(int man) const;       // 0x140645920
  bool sees_way_past(int man) const;         // 0x140644FE0: with the ball deep in their half whoever looks after him stands so that he can go past him on the side of the goal
  bool comes_short(int man) const;           // 0x140645BA0
  bool midfield_goes(int man) const;         // 0x140644320: all the others of the midfield before him are on their way
  bool may_leave(int man) const;             // 0x140596240
  bool may_go_in(int man, bool settled) const;     // 0x1405A8290
  int32_t frames_to(int32_t player, const Vec3& to) const { return frames_to(player, to, w.place(player)); }   // 0x140655660
  int32_t frames_to(int32_t player, const Vec3& to, const Vec3& from) const;   // 0x140654E60; `from`: where he starts, if not where he is
  int32_t runs_there(int32_t player, const Vec3& to) const;  // 0x140655760 with 0x140653480: the same after the action that he is in
  int32_t frames_to_play(int man, int32_t by) const;         // 0x1405997F0: until a ball that `by` plays to him is there; by: 255 for nobody
  float line_at_pass(int man) const { return offside_line_soon(w, frames_to_play(man, w.at_ball)); }   // 0x140599E90, asked without a number of frames

  // Somebody else runs there already.
  std::optional<Vec3> past_line(int man, const Vec3& from, const Vec3& to, float way, float metres) const;   // 0x1405976D0: on from `to`, until so far behind the offside line
  void to_goal(int man, const Vec3& from, const Vec3& to, float& way) const;   // 0x140591D70
  Vec3 on_from(int man, const Vec3& to, float way) const;    // 0x140596560; way: below 0 for none
  bool crosses_run(int man, const Vec3& to, int other) const;   // 0x1405A2850
  bool is_taken(int man, const Vec3& to, bool others_too, bool settled) const;   // 0x1405A3080
  bool others_run_there(int man) const;      // 0x1405A40A0

  // Opponents of somebody within so many metres and degrees of a direction, seen from him, and farther away than `near`; keeper: theirs counts too. 0x140A4E720, 0x140A4E3F0
  bool guarded(int32_t player, float way, float width, float metres, bool keeper, float near = 0.0f) const;
  bool alone_ahead(int man) const;           // 0x1405A5400: nobody is near before him who could play him offside or catch him
  // The men beside the ball and little before the last but one line of the others, of whichever team; a bit for each. `first_has_ball`: the first team has it (+597). 0x140A4F230
  uint32_t beside_ball_line(bool first_has_ball) const;
  bool opponents_near(int32_t player, float metres) const { return w.side_within(1 - player / kShapeMen, w.place(player), metres, 0) != 0; }   // 0x140A4E250
  // The men of the team who are on the pitch, the one with the lowest value first; after them nobody.
  Men ordered(const std::array<float, 22>& by) const;
  int rank(const std::array<float, 22>& by, int man) const;     // which of them he is
  std::array<int32_t, kShapeMen> ordered_others(const std::array<float, 22>& by) const;   // the same of the other team, as players
  bool beyond(int man, float metres) const { return beyond_line(w, man, metres); }                     // CheckBeyondDefLine
  bool beyond_now(int man, float metres) const;  // 0x1405951B0

  const RunSight& s;
  const CloserSight& c;
  const MarkSight& m;
  const WalkSight& w;
  const ShapeSight& t;
  const TeamShape& before;                   // the shape by which the men go
  const float up;
  const float line;                          // the offside line in this frame

  static constexpr size_t i(int n) { return static_cast<size_t>(n); }
  static bool is_player(int32_t p) { return p >= 0 && p < kPlayersOnPitch; }
  int32_t mine(int man) const { return t.player(man); }
  const Vec3& his(int man) const { return w.place(mine(man)); }
  bool on_pitch(int man) const { return w.on_pitch(mine(man)).takes_part; }
  int32_t task(int man) const { return (*s.before)[i(man)].task; }
  int32_t post(int man) const { return (*s.before)[i(man)].next_648; }
  bool runs_to_post(int man, int32_t where) const { return task(man) == Run::to_cross && post(man) == where; }
  Role role(int man) const { return before.roles[i(man)]; }
  bool stays_back(int man) const { return mine(man) == before.staying_back[0] || mine(man) == before.staying_back[1]; }
  int32_t ball_man() const { return is_player(t.holder) ? t.holder : t.receiver; }
  int32_t follower(int man) const;           // 0x140A62850: who of the others looks after him
  bool ball_at_feet() const;                 // 0x1405A5C90: the man of the team at the ball has it under control on the ground
  int32_t own_at_ball() const;               // 0x140A63020: who has the ball of the team, or gets it, or is nearest to it
  int32_t way_lasts(int man) const;          // for how many frames he has his task
  float ball_up() const { return up * t.ball.x; }
  int32_t third_of(const Vec3& place) const;      // of the pitch: 0 the middle, 1 and 2 the sides, as the team sees them; 0x140A4D2C0
  bool beside_ball(const Vec3& place) const;      // on the same side of the pitch as the ball
  bool past_ball(int man, const Vec3& to) const;  // the ball is not on the side of him to which that place lies; 0x1405AC610
};

}  // namespace pes::match
