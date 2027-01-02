// The rules by which a man's pace to his place comes about, one after the other; shared by holding_pace() and joining_pace().
#pragma once

#include <cmath>
#include <cstdint>

#include "match/shape_helpers.h"
#include "match/walk_pace.h"

namespace pes::match {

struct PaceRules {
  const WalkSight& s;
  const ShapeSight& t;
  const TeamShape& shape;
  int man;
  int32_t me;
  Vec3 p, target;                    // where he is, and where he goes
  float up;
  float way, squared;                // the direction there in degrees, and how far it is
  Seat defends, attacks;
  RunTimes& times;
  int32_t pace = 0;

  PaceRules(const WalkSight& sight, int m, const Vec3& to, RunTimes& run)
      : s(sight), t(*sight.team), shape(sight.shape()), man(m), me(sight.player(m)), p(sight.place(me)), target(to), up(t.up), way(direction(p, to)), squared(level_squared(p, to)),
        defends(sight.seat(Phase::defending, m)), attacks(sight.seat(Phase::attacking, m)), times(run) {}

  bool defends_in(ShapeRow row) const { return defends.row == static_cast<int32_t>(row); }
  bool turns_from(float degrees, float most) const { return !(angle(degrees, way) <= most); }
  bool stays_back() const { return shape.staying_back[0] == me || shape.staying_back[1] == me; }
  bool ahead(float x, float other, float metres) const { return forming::ahead_of(x, other, metres, up); }
  float line() const { return t.own_lines().offside; }
  const ShapeMan& he() const { return t.men[static_cast<size_t>(man)]; }
  int32_t pace_now() const { return s.walker(me).pace; }
  bool ball_is_free() const { return t.holder >= kPlayersOnPitch; }
  bool runs_long_enough() const;     // the match, or the ball is deep in the own half
  int32_t frames_to(int32_t with_pace) const;

  void start();                      // 0x1405C0630: from the distance
  void hold_back();                  // 0x1405BCED0
  void hold_back_with_ball();        // 0x1405BD220
  void until_ball_arrives();         // 0x1405BD6D0
  void in_time();                    // 0x1405BDCA0
  void walk_forwards();              // 0x140954960
  void run_to_side();                // 0x140954470
  void go_with_ball();               // 0x1409510D0
  void keep_last_line(bool always);  // 0x140950E20
  void let_line_wait();              // 0x140952E10
  void drop_behind_ball();           // 0x140954CB0
  void trust_cover(bool in_hands);   // 0x1409533A0
  void close_strip();                // 0x140953060
  void stay_near_defence();          // 0x140954B30
  void leave_midfield();             // 0x140954E20
  void by_first_at_ball();           // 0x140953BF0
  void mind_offside();               // 0x1405BC950
  void drop_with_last();             // 0x140951B10
  void push_up_together();           // 0x140951DD0
  void follow_up();                  // 0x140952BF0
};

// The whole number of a float as the processor gives it: of anything too large the smallest one.
inline int32_t whole(float v) { return v > -2147483904.0f && v < 2147483648.0f ? static_cast<int32_t>(v) : INT32_MIN; }

}  // namespace pes::match
