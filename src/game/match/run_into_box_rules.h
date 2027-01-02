// The parts of run_into_box.h: the stages (run_into_box_stages.cpp), the places (run_into_box_places.cpp, run_into_box_cells.cpp), and the frame with pace, action and look (run_into_box.cpp).
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "match/ball_frame.h"
#include "match/player_move_rules.h"
#include "match/run_into_box.h"
#include "match/run_rules.h"
#include "match/shape_helpers.h"

namespace pes::match {

struct BoxStage {
  static constexpr int32_t none = 0, comes_up = 1, waits = 2, crosses_mate = 3, drops_back = 4, stands = 5, along_line = 6, as_told = 7, stops = 8, past_marker = 9, into_gap = 10, to_goal_line = 11, goes_in = 12;
};

struct BoxRun {
  static constexpr int32_t kRuns = 2, kWatches = 3;                       // kinds of action
  static constexpr int32_t kLongKick = 8, kCrossWork = 19, kWithHead = 2;  // a kind of action; the work of a cross (probable); RunMan::kicks_how of one

  const RunIntoBoxSight& b;
  const RunRules r;
  const WalkSight& w;
  const ShapeSight& t;
  const PitchMeasures& pitch;
  RunIntoBoxMemory& m;
  RunTimes& times;
  const int man;
  const int32_t me, now;                     // the frame of the match
  const Vec3& own;
  const Vec3& ball;                          // where everybody expects it,
  const Vec3& ball_now;                      // and where it is
  const float up, up_way;
  const Vec3 step;                           // metres in a frame that the others expect of him,
  const float moves, speed;                  // their direction, and how many
  const int32_t marker;                      // who of the others looks after him
  const float their_line, their_back;        // the offside line, and the back row
  const int32_t doing, pace_now;             // his kind of action, and the pace he is sent with
  Walker laid;                               // the way of this frame

  BoxRun(const RunIntoBoxSight& sight, int n, RunIntoBoxMemory& kept, RunTimes& run)
      : b(sight), r(*sight.runs), w(r.w), t(r.t), pitch(t.pitch), m(kept), times(run), man(n), me(r.mine(n)), now(r.m.frame), own(r.his(n)), ball(t.ball), ball_now(r.c.path->point(0).position), up(r.up),
        up_way(w.up_way()), step(w.expected(me)), moves(math::direction_degrees(step)), speed(std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z)),
        marker(r.follower(n)), their_line(w.their_line()), their_back(t.lines[forming::at(1 - t.side)].back), doing(w.walker(me).action),
        pace_now(w.walker(me).pace) {}

  // Small things.
  static bool is_player(int32_t p) { return RunRules::is_player(p); }
  static float sign(float v) { return forming::sign(v); }
  static float across(const Vec3& step) { return std::sqrt(step.z * step.z + step.x * step.x); }
  static Vec3 on_from(Vec3 from, float way, float metres) { return go_on(from, way, metres), from; }
  bool ahead(float x, float other, float metres) const { return forming::ahead_of(x, other, metres, up); }
  float off_up(float way) const { return std::fabs(math::turn(up_way, way)); }
  float along() const { return up * own.x; }
  float ball_along() const { return up * ball.x; }
  Vec3 soon(float seconds) const { return plus(own, static_cast<float>(w.frames(seconds)), w.on_pitch(me).velocity); }
  int32_t since() const { return std::abs(now - m.began); }
  bool young(float seconds) const { return since() <= w.frames(seconds); }
  bool broke_away(float seconds) const { return std::abs(now - b.broke_away[forming::at(man)]) < w.frames(seconds); }
  bool in_penalty_area() const { return (pitch_area(pitch, own.x, own.z, static_cast<int>(up)) & kPenaltyArea) != 0; }
  const Vec3& way_end(int32_t player) const { return w.walker(player).way_end; }
  float way_left() const { return r.s.men[forming::at(man)].way_left; }
  int32_t stage_of(int mate) const { return r.s.men[forming::at(mate)].stage; }
  bool goes_in_too(int mate) const { return r.task(mate) == Run::to_cross; }
  const Vec3& marker_place() const { return w.place(marker); }
  float to_marker() const { return math::wrapped_degrees(w.pitch->bearing[forming::at(me)][forming::at(marker)]); }
  float metres_to(int32_t player) const { return w.pitch->distance_squared(me, player); }        // squared, as it is kept
  bool is_open(float way) const { return b.open_ways[way >= 1.0f ? static_cast<size_t>((way - 1.0f) * 0.5f) : 0]; }     // 0x140A72180
  bool looks_anywhere() const { return b.roams[forming::at(man)] && b.free_role[forming::at(man)]; }
  void come_to(int32_t stage) { m.stage = stage; }

  // What is going on. The addresses are at the definitions.
  int mate_at_post() const;                  // the first of the others who run to one of the five posts; RunRules::kNone
  bool has_mate_at_post() const;             // and he runs to the middle one or to the far one, and this man not to the last
  bool crosses_mate(int32_t stage) const;
  bool cross_comes() const;
  bool can_be_cut_back_to() const;
  bool ball_is_lost() const;
  bool edge_is_held() const;
  bool holder_turns_away() const;
  bool should_wait() const;
  bool nobody_waits() const;
  Vec3 before_mark() const;                  // where he comes to the height of the penalty mark on his way to the goal
  bool short_pass_for_him() const;
  bool sees_way_past() const;                // whoever looks after him stands so that he can go past him on the side of the goal,
  bool sees_way_behind() const;              // or behind his back,
  bool holder_is_closed() const;             // and the man with the ball at the goal line can only play it into the middle
  int32_t flight(const Vec3& to) const;      // frames that a ball flies there
  int32_t runs_there(int mate, const Vec3& to) const;   // and the man runs
  bool can_drop_back(const Vec3& to) const;
  bool faster_than_last() const;
  bool starts_past_marker() const;
  bool starts_into_gap();
  bool starts_to_goal_line() const;
  bool starts_to_stop() const;
  bool starts_to_stand() const;
  std::optional<Vec3> gap(float side, bool also_other) const;
  bool receives_soon(float metres_squared, float seconds) const;
  void stages();
  void from_far();
  void after_dropping_back();
  void after_line();
  void after_marker();
  void after_gap();
  void after_goal_line();
  void while_going_in();

  // Where he goes.
  struct Box { Vec3 middle; float deep = 0, wide = 0; };
  Box box() const;
  Box whole_box() const;
  Cells places() const;
  struct Search;
  struct Worth { int points = 0; bool past = false, behind = false; };
  Search search() const;
  std::optional<Worth> worth(const Vec3& cell, const Search& his) const;       // none: he cannot take it
  int best(const Cells& cells);              // -1: none
  bool suits_far_post(const Vec3& cell) const;
  bool would_turn(const Vec3& to) const;
  bool may_choose(bool anew) const;
  std::optional<Vec3> away_from_marker() const;
  Vec3 chosen_place(bool anew);
  float past_marker_way() const;
  Vec3 past_marker() const;
  float kick_is_near() const;
  void place(RunOrder& order, bool anew);    // `anew`: the team has sent him to another post
  void wait(RunOrder& order);
  void come_up(RunOrder& order);
  void go_into_gap(RunOrder& order);
  void go_in(RunOrder& order, bool anew);
  std::optional<Vec3> turn_in(const Vec3& to) const;
  bool lay_corner(RunOrder& order) const;

  // How he goes.
  void manner(RunOrder& order, bool turns);     // `turns`: lay_corner() has sent him by a corner
  void wait_manner(RunOrder& order);
  int32_t pace(const Vec3& to);
  int32_t pace_to_meet(const Vec3& to);
  bool times_his_run() const;
  void stay_onside(const Vec3& to, int32_t& pace) const;
  void mind_offside(const Vec3& to, int32_t& pace);
  int32_t action(const Vec3& to) const;
  void break_away(RunOrder& order) const;
  Vec3 looks(const Vec3& to) const;
};

}  // namespace pes::match
