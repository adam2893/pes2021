// The working values of one frame of movement and the rules that change them, for the player_move*.cpp files only.
// Every rule names the original function it ports; the numbers inside are the original's.
#pragma once

#include <algorithm>
#include <initializer_list>
#include <utility>

#include "anim/animation_data.h"
#include "match/pitch_math.h"
#include "match/player_move.h"

namespace pes::match {

inline float wrapped_sum(float a, float b) { return math::wrapped_degrees(math::wrapped_degrees(a) + b); }  // 0x140470D60
inline float turn_between(float from, float to) { return math::turn(math::wrapped_degrees(from), math::wrapped_degrees(to)); }
// From one direction towards another, by at most so many degrees; 0x140A92950, 0x140A928C0.
inline float turned_towards(float from, float to, float most) {
  const float way = turn_between(from, to), sign = way >= 0.0f ? 1.0f : -1.0f;
  return math::wrapped_degrees(math::wrapped_degrees(from) + std::min(sign * way, most) * sign);
}
// The same, but always to the side of `most`, the long way round if need be. 0x140A92AB0
inline float turned_round(float from, float to, float most) {
  float by = turn_between(from, to);
  if (by * most < 0.0f) by -= (by >= 0.0f ? 1.0f : -1.0f) * 360.0f;
  return math::wrapped_degrees(from + (std::fabs(most) > std::fabs(by) ? by : most));
}
inline void go_on(Vec3& place, float way, float metres) { go(place, math::wrapped_degrees(way), metres); }
inline bool same_side(float a, float b) { return (a >= 0.0f) == (b >= 0.0f); }
inline float limited(float v, float least, float most) { return v <= most ? std::max(least, v) : most; }
inline int32_t limited(int32_t v, int32_t least, int32_t most) { return v <= most ? std::max(least, v) : most; }
inline bool one_of(int32_t v, std::initializer_list<int32_t> list) { return std::find(list.begin(), list.end(), v) != list.end(); }
inline int32_t class_of_pace(float pace) { return pace < 0.29000002f ? 0 : pace < 0.59000003f ? 1 : pace < 0.7f ? 2 : 3; }  // 0x1406BA030
int32_t direction_index(float angle);   // of a way relative to the body, in kDirectionAngle; 0x1406B9B20
inline bool straight(int32_t column) { return column == 8 || column == 9; }        // columns of the clip table
inline bool straight_back(int32_t column) { return column == 0 || column == 17; }

// The side a run begins with out of steps in this direction.
inline constexpr std::array<uint8_t, kDirections> kWalkFoot = {1, 1, 1, 1, 1, 0, 0, 0, 0, 0};
// The same after a start in this direction, and after a quick start (0x1425DD930, 0x1425DD940).
inline constexpr std::array<uint8_t, kDirections> kFootAfterStart = {0, 0, 0, 0, 0, 1, 1, 1, 1, 1}, kFootAfterQuickStart = {0, 1, 1, 1, 1, 1, 0, 0, 0, 0};

// The nearest opponent between these angles to his front; 255: none. `on_ground`: also who staggers or falls. 0x1406EA340
int32_t nearest_opponent(const MoveSituation& situation, float facing, float metres, float from, float to, bool on_ground = false);

// The foot that comes down next, 0 to 3; 0x1406E80B0
int32_t foot_after(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t frames, float rate);

// What a clip that turns the body by `own` leaves of a turn; if the two go to different sides, the clip counts as the long way round. 0x1406E8390
inline float rest_of_turn(float own, float turn, bool any_side) {
  if (!any_side && own * turn < 0.0f && own != 0.0f) own = turn <= 0.0f ? (own - 180.0f) - 180.0f : (own + 180.0f) + 180.0f;
  const float rest = turn - own;
  return rest > 360.0f ? rest - 360.0f : rest < -360.0f ? rest + 360.0f : rest;
}
float faster_when_small(float body);  // small players play their clips faster; 0x1406E7BC0

// The column of the clip table for a turn, and the nearest one of a row that has a clip. 0x1406EB100, 0x1406DE990
int32_t turn_class(float turn);
int32_t closest_column(const anim::ClipChoices& choices, int32_t row, float side);  // of those with a clip, the one whose angle is closest (0x1406DE990)
int32_t nearest_column(const anim::ClipChoices& choices, int32_t row, float side);  // the column of the side, or the closest one
inline float column_angle(int32_t column) { return straight(column) ? 0.0f : static_cast<float>(column < 9 ? column : column - 1) * 22.5f - 180.0f; }  // 0x1406E6640

// The nearest column of a row that has a clip, to both sides in turn; 9 without one. 0x1406EA840
int32_t column_beside(const anim::ClipChoices& choices, int32_t row, int32_t column);

// Match frames that so many 60ths of a second of a clip take when it plays at this speed. 0x1406E8320
inline int32_t frames_at(float of_60, float speed, float rate) {
  return static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(of_60 / (speed <= 0.0f ? 1.0f : speed) + 0.5f)) * rate / 60.0f + 0.5f);
}

// A clip that has played so many seconds comes past this frame of the match now.
inline bool comes_past(int32_t frame, float seconds, float speed, float rate) {
  const float step = 1.0f / rate * speed, at = static_cast<float>(frame) / rate;
  return at > step * 0.5f + seconds && at <= step * 1.5f + seconds;
}

// A crossfade, longer when the body stands across or has just been low. `frames_since`: DribbleSituation::frames_since. 0x1406E7CE0
float slow_fade(const PlayerMovement& motion, const MoveSituation& situation, const std::array<int32_t, 2>& frames_since, float fade);

class MoveRules {
 public:
  MoveRules(const MoveOrder& order, PlayerMovement& motion, const MoveSituation& situation, MatchRandom& random);

  // Values of this frame. Angles are degrees to one side, -180 to 180; directions are on the pitch, 0 to 360.
  int32_t style = 3;
  bool look_elsewhere = false;
  int32_t want = -1;                // speed class asked for, -1 to stand
  float want_kmh = 0;
  float facing = 0, to_target = 0, to_look = 0, running = 0;
  float target_side = 0;            // from facing to the target
  float turn = 0;                   // from the way he runs to the target
  float look_side = 0;              // from facing to the look point
  int32_t clip_frames = 0;          // MoveSituation::clip_frames; in a run of the clip that has just become the present one
  int32_t target_index = 0, turn_index = 0, look_index = 0;  // the same three as directions of kDirectionAngle
  float target_distance = 0, route_distance = 0;  // to the target, and to the end of the route he is on
  uint8_t sharp = 0;
  MoveMemory m;
  MoveResult result;

  void frame();                     // 0x1406B8340
  void step();                      // 0x1406BA900

 private:
  const MoveOrder& order;
  PlayerMovement& p;                  // as the frame found him, until `frame` writes back
  const MoveSituation& s;
  MatchRandom& random;

  // What the original asks its surroundings for.
  float rate() const { return s.match.rate; }
  int32_t frames(float of_60) const { return static_cast<int32_t>(rate() * of_60 / 60.0f + 0.5f); }
  bool in_play() const { return s.match.phase == 1; }
  Vec3 last_step() const { return p.position - p.position_before; }
  float last_kmh() const;
  Vec3 ball_in(int32_t match_frames) const { return s.ball.point(match_frames).position; }
  bool ball_is_held() const { return s.match.ball_owner <= 21; }
  bool own_ball_opponent() const;   // the ball's owner is of the other team
  bool keeper_style() const { return style == 3 || style == 6; }
  bool reacting() const;            // 0x1406BA7D0
  bool only_trots() const;
  int32_t last_foot() const;        // 0 to 3, 0x1406E80B0
  int32_t nearest_opponent(float metres, float from, float to) const { return match::nearest_opponent(s, p.facing, metres, from, to); }
  Vec3 from_body(const Vec3& place) const { return math::turned(place - p.position, p.facing * -1.0f); }  // x to one side, z ahead
  bool mirrored_by_foot() const;
  bool runs_sideways() const;

  // Clips.
  anim::Choice choice(int32_t row, int32_t column) const { return s.animation.choices.at(row, column); }
  int32_t blend_out(int32_t clip) const;     // match frames, 0x1406AF620
  float seconds_to_leave(int32_t clip, float speed) const;  // 0x1406E7920
  float way_to_leave(int32_t clip) const;    // metres, 0x1406E7730
  void start(anim::Choice clip, int32_t how, float fade, float speed, float from);  // 0x1406D8620
  void start_standing(int32_t row, float fade);
  void stand_again(float clip_fade, float fade);
  void enter(MoveState state) { result.state = state; }
  void end_spin() { result.spin.reset(), result.ends_spin = true; }

  float pace_for(bool exact, int32_t speed_class, float kmh) const;  // 0x1406B9FF0
  RunSet run_set(bool calm) const; // 0x1406BA2F0
  void start_run(int32_t foot, bool calm);  // 0x1406D2030

  // Decisions that several states share.
  float attention(bool by_kind) const;
  bool may_start() const;           // 0x1406B6BB0
  bool looks_away() const;          // 0x1406B6EA0
  bool at_close_ball() const;
  bool must_turn(bool early) const; // 0x1406B6EE0
  bool turns_sharply() const;       // 0x1406B70D0
  int32_t standing_row();           // 0x1406B93A0

  struct ClipPhases {               // of the present clip, in match frames
    int32_t now = 0, from = 0, to = 0;        // the body turns between the two
    int32_t first = 0, second = 0, third = 0, last = 0, out = 0;  // where it may be left; `out` where it does not name one
    float angle = 0, play = 1.0f;
  };
  ClipPhases clip_phases() const;
  void spin_to_goal(const ClipPhases& c, float most, float near = 90.0f, float half = 90.0f, float least = 22.5f);
  void face_target(float per_second);
  void take_pace(float pace);
  bool pushed_by_rival(float side) const;
  void judge_speed(float kmh, float jogs, float runs = 13.5f);
  void pace_towards(float wanted);  // one frame, by 0.05
  float turn_each_frame(float seconds) const;
  bool keeps_look(float to, float ahead, float behind) const;
  void keep_old_gait();
  float same_foot_seconds(anim::Choice clip) const;

  void update_pace();               // 0x1406CBF70
  float usable_pace() const;
  float slowed_by_opponent() const;
  bool runs_into_somebody() const;
  void update_lean();               // 0x1406CBC10

  // What may begin next; most of them always do, the others say so.
  void stand_differently();         // 0x1406D1170
  void turn_on_the_spot();          // 0x1406D1390
  void start_moving(bool turned);   // 0x1406CE820
  bool start_faster();              // 0x1406D01D0
  bool choose_start_side(float least_bend);
  bool slips_at_start(bool reacts, bool only_turning);
  anim::Choice quick_start_clip(bool swapped, bool low);
  void begin_start(anim::Choice clip, int32_t how, float fade, float play, float from);
  anim::Choice around_a_neighbour(int32_t row, int32_t column, anim::Choice clip) const;
  void start_walking();
  void turn_the_other_way_round();  // 0x1406D8730
  struct Footing { bool slips = false; float surprise = 0; };
  Footing footing();
  void turn_run();                  // 0x1406D6780
  bool goes_the_long_way(int32_t column, float way, float least_turn, float most = 168.75f) const;
  bool speed_up();                  // 0x1406CCD00
  bool slow_down();                 // 0x1406CDAF0
  void stop_run();                  // 0x1406D2590
  anim::Choice stop_clip(int32_t speed, int32_t as, int32_t index) const;  // 0x1406B9D80
  void stop_steps();                // 0x1406D5D60
  void stop_in_steps();
  void stop_at_speed(float kmh);
  void run_on(float jogs, float runs);
  void run_on_at(float kmh, float jogs, float runs);
  float recent_kmh() const;
  void walk_in_direction(int32_t index, int32_t walk_style);
  void judge_below(float kmh, float jogs, float runs);
  bool run_to_side(float most_pace);// 0x1406D2F60
  bool side_to_run();               // 0x1406D38D0
  bool gesture();                   // 0x1406CE550
  bool step_along_the_line();       // 0x1406D6290
  void walk_on();
  void walk_into_run(float way);
  void turn_out_of_back_steps(float rest);
  struct Steps { int32_t index, speed; float kmh, rest; bool swapped, bends, changes; };
  void change_steps(const Steps& to);

  // The states.
  void entering();
  void standing();                  // 0x1406BF0C0
  void turning();                   // 0x1406BFE70
  void standing_otherwise();        // 0x1406BF7F0
  void waiting_for_restart();       // 0x1406BFD10
  void keeper_waits();              // 0x1406BFB70
  void gesturing();                 // 0x1406BDD70
  void running_on();                // 0x1406C0170
  void stopping_run();              // 0x1406CAB20
  void starting();                  // 0x1406BDF10
  void stopping_walk();             // 0x1406C9E20
  void speeding_up();               // 0x1406BB570
  void slowing_down();              // 0x1406BCD20
  void sharp_turn();                // 0x1406C14C0
  void walk_to_run();               // 0x1406C7400
  void run_to_side_steps();         // 0x1406C3470
  void other_side_steps();          // 0x1406C8D80
  void spin_sideways(const ClipPhases& c);
  void face_beside();
  bool leaves_sideways(bool turned) const;
  float way_beside(float way, bool turned) const;
  std::pair<int32_t, float> steps_asked(bool slowly) const;  // class and km/h
  void steps_on(float way, std::pair<int32_t, float> speed, float fade, std::initializer_list<int32_t> same_foot);
  void turn_goes_over(anim::Choice clip, int32_t frame, int32_t speed_class, float speed, float fade = 0.15f);
  void walking();                   // 0x1406C4C10
  void changing_walk();             // 0x1406C6480
  void turning_into_run();          // 0x1406C6F80
  void running_into_walk();         // 0x1406C1070
  void falling();                   // 0x1406C2F80
  void stepping_along_the_line();   // 0x1406CA6B0
  void run_to_steps(bool slow_keeper);
  void change_run();
};

float entry_seconds(int32_t clip);  // 0x1406B97D0

}  // namespace pes::match
