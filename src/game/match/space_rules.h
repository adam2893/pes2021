// May a man run there? The rules by which the original judges a way into a free room: of each place that it looks at, for each man who could go. All of them have to agree.
// Source: PES2021.exe 1.01.00, 0x140664EE0 with its 74 rules; the addresses are at each of them. The names are probable, and say what a rule forbids or allows as far as its conditions show it.
// fidelity: see the live check of each rule (space_rules_live.py).
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

#include "match/run_into_box.h"
#include "match/pitch_math.h"
#include "match/run_rules.h"
#include "match/shape_helpers.h"

namespace pes::match {

// How far the search wants to go.
struct SpaceLimits {
  float far = 0;                             // +4: metres from the ball, if somebody stands in the way of the pass,
  float least = 0;                           // +12: a cut of less metres counts as one
  int32_t most = 0;                          // +24: runs of the others with which he may still
  float reach = 0, width = 0;                // +28, +32: go so far from the ball, and so far beside the way that the man at the ball faces
};

using LaneWorths = std::array<std::array<int32_t, 33>, kShapeMen>;      // +47796: of each lane of two metres for each man, 0 to 100 or so (space_worths.h)
// So many men of the team with the ball go for the goal at once that the others cannot watch each of them (0x14045C960, space_worths.h).
struct Crowd {
  bool known = false;                        // +150840 to +150860
  float from = 0, to = 0;                    // z of the others before the goal: the highest, and the lowest
  uint32_t men = 0;                          // who goes: a bit for each
  std::array<int32_t, 2> beside{kNobodyInShape, kNobodyInShape};   // +150816, +150828: two men at it (open)
};

// What these rules read beside what the other runs do. Everything is as it was published in the frame before.
struct SpaceSight {
  const RunIntoBoxSight* box = nullptr;      // with RunSight, who is in front, who roams, and the open ways of the man with the ball
  std::array<uint32_t, 9> in_play{}, leads{};      // of each of the team's plays: a bit for each man who has a part in it, and for who leads it (+47352; 0x140A41B30, 0x140A41B80)
  struct {
    bool known = false;                      // +47336
    int32_t player = kNobodyInShape, second = kNobodyInShape;   // +47316, +47320: whom a play sends beside the goal, and who helps him there (guess)
    Vec3 place;                              // +47324
  } at_goal;
  std::array<bool, kShapeMen> shown{};       // +35882 (open)
  std::array<int32_t, kShapeMen> shown_frames{};   // +35656 (open)
  std::array<bool, kShapeMen> let_go{};      // +35871, counted only with the idea 17 (open)
  std::array<bool, kPlayersOnPitch> turns{}; // ActionState +8 bit 27 (open)
  std::array<bool, kShapeMen> busy{};        // and bit 37 (open): he does not run
  bool needs_goals = false;                  // +47266
  bool backs_wait = false;                   // +47267 of this frame: nobody from the rear runs (open)
  std::array<int32_t, kShapeMen> wants_return{};   // the first of the three values in the roster (HolderSight::wishes): above 0 he goes on for a return pass (probable)
  int32_t far_passes = 40;                   // of who is at the ball: an ability, as the roster has it (+36; probably the long passes),
  bool far_passer = false;                   // and his skill 13
  bool first_has_ball = false;               // +597 of the first team, whichever this is
  std::array<uint8_t, 33> their_strips{};    // WalkSight::strips of the other team
  // constant_team, section 195.
  bool looks_twice = false;                  // +232: the rules sees_mates_first() and comes_to_ball() count
  float from_line = 0;                       // +116: so many metres before the last line of the others a run may begin
  Crowd crowd;
  // For the places (space_places.h).
  LaneWorths lane_worth{};                   // space_worths.h
  std::array<float, kShapeMen> run_worth{};  // the list +49248: of the place to which his run leads
  std::array<bool, kShapeMen> no_seat{};     // +34768 of the other team is 0 for him: in its last row while it defends
  std::array<SpaceLimits, 2> limits;         // the usual ones, and those of a good moment (constant_team, section 195)
  std::array<int32_t, 2> lane_reach{};       // +28, +32 there: how free a lane has to be, and for whom has the style 30
  bool goes_outside = false;                 // +215 there
  std::array<std::array<uint32_t, 5>, 9> pairs{};  // of each of the team's plays: up to five groups of men who have to do with each other in it
  struct {
    bool known = false;                      // +47144 of this frame,
    int32_t first = kNobodyInShape, second = kNobodyInShape;   // +47148 and +47152: two men whom the team has put together, 0 to 21 (open)
  } together;
};

// A place that is looked at for a man, and what is measured of it once (0x140591B70). Squares of metres, degrees.
struct SpaceTry {
  int man = 0;
  Vec3 to;
  float way = 0;                             // from him to it,
  float ball_way = 0;                        // from the ball,
  float beyond_way = 0;                      // and from the ball to a point that is as far beyond it as the pass should lead him
  float from_me = 0, from_ball = 0, me_ball = 0;
  int32_t worth = 0;                         // of the place where he runs already
};
struct SpaceFlags {
  bool shut = false;                         // +0: the others cut every pass there,
  bool contested = false;                    // +1: one of them is near the way of a pass there
  bool covered = false;                      // +2: one of them could cut a quiet pass to where he is in a moment
  bool clear = false;                        // +3: nobody of the others is near it
  bool from_outside = false;                 // +4: the man at the ball is the outermost of the front row, and he himself no centre back
  bool quick = false;                        // +5: RunRules::quick_counter()
  bool behind_marker = false;                // +6: he has got past whoever looks after him,
  bool again = false;                        // +7: the place comes from the run that he is on
  bool sent = false;                         // +8: something else than his own choice sends him
  bool many = false;                         // +9: more than one opponent on his way does not matter
  // Found on the way through the rules.
  bool open = false;                         // `clear`, or nobody stands on the way of the pass
  bool goes = false;                         // `sent`, or a quick counter calls him
};
struct SpaceRules : RunRules {
  using Rule = bool (SpaceRules::*)(const SpaceTry&, const SpaceFlags&) const;

  explicit SpaceRules(const SpaceSight& sight) : RunRules(*sight.box->runs), a(sight), b(*sight.box), pitch(t.pitch), ball(t.ball), up_way(w.up_way()) {}

  SpaceTry look(int man, const Vec3& to, int32_t worth) const;      // 0x140591B70
  // All the rules in the original's order. 0x140664EE0
  bool may_run(const SpaceTry& v, const SpaceLimits& limits, const SpaceFlags& flags) const;

  // What the team has ordered (space_rules_told.cpp).
  bool wing_order(const SpaceTry&, const SpaceFlags&) const;          // 0x14066F080
  bool wide_order(const SpaceTry&, const SpaceFlags&) const;          // 0x1406697B0
  bool keeps_lane(const SpaceTry&, const SpaceFlags&) const;          // 0x140596470
  bool settled_width(const SpaceTry&, const SpaceFlags&) const;       // 0x14066CC20
  bool edge_is_enough(const SpaceTry&, const SpaceFlags&) const;      // 0x140661550
  bool keeps_near_ball(const SpaceTry&, const SpaceFlags&) const;     // 0x14066AF40
  bool play_six(const SpaceTry&, const SpaceFlags&) const;            // 0x140667480
  bool play_two(const SpaceTry&, const SpaceFlags&) const;            // 0x140667310
  bool needed_before_goal(const SpaceTry&, const SpaceFlags&) const;  // 0x14066F450
  bool stays_wide(const SpaceTry&, const SpaceFlags&) const;          // 0x140663440
  bool sent_inside(const SpaceTry&, const SpaceFlags&) const;         // 0x140663970
  bool has_zone(int man) const;                                       // 0x1406612B0
  bool is_target_now(int man) const;                                  // 0x1406768E0
  bool target_in_middle(const SpaceTry&, const SpaceFlags&) const;    // 0x14066C920
  bool target_turns_out(const SpaceTry&, const SpaceFlags&) const;    // 0x14066CA20
  bool striker_slows(const SpaceTry&, const SpaceFlags&) const;       // 0x14066E130
  bool wish_near(const SpaceTry&, const SpaceFlags&) const;           // 0x1406665D0
  bool reach_by_wish(const SpaceTry&, const SpaceFlags&) const;       // 0x140662D60
  bool reach_by_line(const SpaceTry&, const SpaceFlags&) const;       // 0x140662A10
  bool leaves_crowd(const SpaceTry&, const SpaceFlags&) const;        // 0x14066C7F0
  bool wing_wishes(const SpaceTry&, const SpaceFlags&) const;         // 0x14066D720
  bool far_wishes(const SpaceTry&, const SpaceFlags&) const;          // 0x14066D980

  // His mates (space_rules_mates.cpp).
  bool keeps_from_runs(const SpaceTry&, const SpaceFlags&) const;     // 0x14066F200
  bool keeps_from_ends(const SpaceTry&, const SpaceFlags&) const;     // 0x1406683A0
  bool one_on_wing(const SpaceTry&, const SpaceFlags&) const;         // 0x1406693E0
  bool keeps_from_puller(const SpaceTry&, const SpaceFlags&) const;   // 0x140667B90
  bool line_is_free(const SpaceTry&, bool going) const;               // 0x1406680E0
  bool near_mates_place(const SpaceTry&) const;                       // 0x1405A2590; true: too near
  bool wing_is_taken(const SpaceTry&, const SpaceFlags&) const;       // 0x140593E30
  bool ends_apart(const SpaceTry&, const SpaceFlags&) const;          // 0x140663E70
  bool sees_mates_first(const SpaceTry&, const SpaceFlags&) const;    // 0x14066FD10
  bool nobody_nearer(const SpaceTry&, const SpaceFlags&) const;       // 0x140663C50
  bool first_on_side(const SpaceTry&, const SpaceFlags&) const;       // 0x14066E900
  bool ways_part(const SpaceTry&, const SpaceFlags&) const;           // 0x140666F20
  bool outer_mate_first(const SpaceTry&, const SpaceFlags&) const;    // 0x14066E5F0
  bool wing_mate_first(const SpaceTry&, const SpaceFlags&) const;     // 0x14066ED80
  bool middle_is_free(const SpaceTry&, const SpaceFlags&) const;      // 0x14066B070
  bool crosses_mate(const SpaceTry&) const;                           // 0x1405A2190; true: he does
  int runs_now() const;                                               // 0x1405975C0
  bool near_back_man(int man) const;                                  // 0x1405AA300
  bool steps_out(int32_t player) const;                               // 0x1405C1620
  bool outermost_forward(int32_t player) const;                       // 0x140A63680

  // The pass that would come (space_rules_pass.cpp).
  bool from_deep(const SpaceTry&, const SpaceFlags&) const;           // 0x1406705D0
  bool near_holder(const Vec3& to) const;                             // 0x1405A0EC0; true: too near
  bool quick_call(const SpaceTry&, const SpaceFlags&) const;          // 0x1406749C0
  bool worth_calling(const SpaceTry&, const SpaceFlags&, const SpaceLimits&) const;   // 0x14066BDE0
  bool open_for_short(const SpaceTry&, const SpaceFlags&) const;      // 0x1405A4F40
  bool has_rival(const SpaceTry&, float metres) const;                // 0x140676410
  bool far_and_free(const SpaceTry&, const SpaceFlags&) const;        // 0x140675A10
  bool past_near_man(const SpaceTry&, const SpaceFlags&) const;       // 0x140675580
  bool runs_with_ball(const SpaceTry&, const SpaceFlags&) const;      // 0x140675800
  bool beside_toucher(int man) const;                                 // 0x1405A0D20
  bool ball_gets_by(const SpaceTry&, const SpaceFlags&) const;        // 0x14066D100
  bool across_soon(const SpaceTry&, const SpaceFlags&) const;         // 0x140668620
  bool across_is_short(const SpaceTry&, const SpaceFlags&) const;     // 0x140660220
  bool across_is_held(const SpaceTry&, const SpaceFlags&) const;      // 0x14065FF20
  bool corner_is_free(const SpaceTry&, const SpaceFlags&) const;      // 0x140596010
  bool dribbler_near(const SpaceTry&, const SpaceFlags&) const;       // 0x14066A5A0
  bool ball_is_loose(const SpaceTry&, const SpaceFlags&) const;       // 0x14066A200
  bool before_holder(const SpaceTry&, const SpaceFlags&) const;       // 0x14066DAD0
  bool safe_dribble(const SpaceTry&, const SpaceFlags&, int opponents) const;   // 0x140675DE0
  bool deep_dribble(const SpaceTry&, const SpaceFlags&) const;        // 0x140676010
  bool beside_line(const SpaceTry&, const SpaceFlags&) const;         // 0x14066D250
  bool gap_at_ball(const SpaceTry&, const SpaceFlags&) const;         // 0x140664320
  bool clears_ball(const SpaceTry&, const SpaceFlags&) const;         // 0x140664CA0
  bool way_of_pass(const SpaceTry&, const SpaceFlags&) const;         // 0x140676530
  bool comes_first(const SpaceTry&, const SpaceFlags&) const;         // 0x14066F6E0
  bool comes_to_ball(const SpaceTry&, const SpaceFlags&) const;       // 0x140670230
  bool away_from_ball(const SpaceTry&, const SpaceFlags&) const;      // 0x140667CB0
  bool faces_pass(const SpaceTry&, const SpaceFlags&) const;          // 0x14066A880
  bool pass_by_foot(const SpaceTry&, const SpaceFlags&) const;        // 0x140669940
  bool in_time(const SpaceTry&, const SpaceFlags&) const;             // 0x14066CD50
  bool beats_others(const SpaceTry&, const SpaceFlags&) const;        // 0x14066B210
  bool asked_way(const SpaceTry&, const SpaceFlags&) const;           // 0x14066A130
  bool shuts_wing(const SpaceTry&, bool wide) const;                  // 0x14068AC40; true: he does
  bool meets_ball(const SpaceTry&) const;                             // 0x140674F00; true: he would run into a pass for somebody else
  bool room_at_side(const SpaceTry&, const SpaceFlags&) const;        // 0x14066B6E0
  bool pass_is_free(const SpaceTry&, const SpaceFlags&) const;        // 0x14066B590
  bool strong_foot(const SpaceTry&, const SpaceFlags&) const;         // the end of 0x140664EE0

  // His own way (space_rules_way.cpp).
  bool turns_gently(const SpaceTry&, const SpaceFlags&) const;        // 0x14066CE40
  bool went_deep(int man) const;                                      // 0x140676210
  bool keeps_run(const SpaceTry&, const SpaceFlags&) const;           // 0x140660EA0
  bool way_is_free(const SpaceTry&, const SpaceFlags&) const;         // a part of 0x140664EE0
  bool leaves_cross(const SpaceTry&, const SpaceFlags&) const;        // and another
  bool enters_behind(const SpaceTry&) const;                          // 0x140675320
  bool bends_at_line(const SpaceTry&, const SpaceFlags&) const;       // 0x1406711D0
  bool strips_are_free(const SpaceTry&, const SpaceFlags&) const;     // 0x140670E20
  bool near_goal_line(const SpaceTry&, const SpaceFlags&) const;      // 0x140663750
  bool before_goal(const SpaceTry&, const SpaceFlags&) const;         // 0x140664200
  bool winger_goes_in(const SpaceTry&, const SpaceFlags&) const;      // 0x14066B980
  bool faster_than_marker(const SpaceTry&, const SpaceFlags&) const;  // 0x140661BE0
  bool keeps_bend(const SpaceTry&, const SpaceFlags&) const;          // 0x1406622D0
  bool same_bend(const SpaceTry&, const SpaceFlags&) const;           // 0x140666B20
  bool goes_wide(const SpaceTry&, const SpaceFlags&) const;           // 0x140671440
  bool deep_wing(const SpaceTry&, const SpaceFlags&) const;           // 0x140670CB0
  bool deep_side(const SpaceTry&, const SpaceFlags&) const;           // 0x140670A10
  bool deep_angle(const SpaceTry&, const SpaceFlags&) const;          // 0x140670B80
  bool past_ball_way(const SpaceTry&, const SpaceFlags&) const;       // 0x140668D00
  bool crosses_ball(const SpaceTry&, const SpaceFlags&) const;        // 0x14066E470
  bool turns_little(const SpaceTry&, const SpaceFlags&) const;        // 0x1406679E0
  bool marker_allows(const SpaceTry&, const SpaceFlags&) const;       // 0x1406676C0
  bool across_goal(const SpaceTry&, const SpaceFlags&) const;         // 0x140669080
  bool new_way(const SpaceTry&, const SpaceFlags&) const;             // 0x1406615E0
  bool same_side_again(const SpaceTry&, const SpaceFlags&) const;     // 0x1406627C0
  bool past_marker(int man) const;                                    // 0x1405A8DF0: SpaceFlags::behind_marker
  bool level_with_marker(int man) const;                              // 0x1405A9050
  bool inside_marker(int man) const;                                  // 0x1405A9430
  bool runs_home(int man) const;                                      // 0x140593BD0
  bool wide_forward(int man) const;                                   // ProlificWinger_GoodCheck

  // Who may run, and what a place is worth (space_rules_worth.cpp).
  bool is_free_to_run(int man, int32_t run) const;    // 0x140593430; `run`: the kind, 31 is allowed more
  bool may_change(int man, bool counter) const;       // 0x140592CF0: from what he does now
  float worth(int man, const Vec3& place) const;      // 0x14059A1F0: 0 to 100, of a place on the line of the others
  float head_start(int man, const Vec3& place) const; // 0x14059B630: 0 to 1, how much sooner than the others he is there
  bool nobody_better(const SpaceTry&, const SpaceFlags&) const;   // 0x140666710: no mate has a good place on this side of the pitch

  // For the flags.
  bool ball_from_outside(int man) const;  // 0x1405A9950: SpaceFlags::from_outside
  void look_at_pass(const SpaceTry& v, float least, SpaceFlags& flags) const;   // 0x140594470; `least`: a cut of less metres counts as one

  const SpaceSight& a;
  const RunIntoBoxSight& b;
  const PitchMeasures& pitch;
  const Vec3& ball;                          // where everybody expects it
  const float up_way;

 protected:
  static float across(const Vec3& step) { return std::sqrt(step.z * step.z + step.x * step.x); }
  static float whole(const Vec3& step) { return std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z); }
  bool ahead(float x, float other, float metres) const { return forming::ahead_of(x, other, metres, up); }
  bool ahead(const Vec3& from, const Vec3& other, float metres) const { return ahead(from.x, other.x, metres); }
  static float apart(const Vec3& p, const Vec3& q) { return std::fabs(p.z - q.z); }                          // across the pitch
  static bool same_way(const Vec3& from, const Vec3& p, const Vec3& q) { return forming::sign(p.z - from.z) == forming::sign(q.z - from.z); }   // to the same side of him
  static bool same_half(const Vec3& p, const Vec3& q) { return forming::sign(p.z) == forming::sign(q.z); }
  float off_up(float way) const { return std::fabs(math::turn(up_way, math::wrapped_degrees(way))); }
  float side_of(float way) const { return forming::sign(math::turn(up_way, math::wrapped_degrees(way))); }             // of the way up the pitch: 1 or -1
  float kmh(float v) const { return per_frame(v, t.rate); }
  float along(int man) const { return up * his(man).x; }
  float their_line() const { return w.their_line(); }
  int32_t other(int n) const { return (1 - t.side) * kShapeMen + n; }
  int32_t wish(int n) const { return w.holder_wishes[i(n)]; }
  bool is_going(int man) const { return task(man) >= Run::second_line && task(man) <= Run::counter; }
  bool has_style(int man, int number) const { return t.men[i(man)].has_style(number); }
  bool plays(int play, int man) const { return (a.in_play[i(play)] >> man & 1U) != 0; }
  bool leads(int play, int man) const { return (a.leads[i(play)] >> man & 1U) != 0; }
  bool roams_in_front(int man) const { return b.roams[i(man)] && b.in_front[i(man)]; }
  bool is_free_forward(int man) const;       // 0x1405A5B20
  bool ball_man_is_free() const;             // 0x1405A5670
  int32_t manner(int man, int at) const;     // four bytes of ManOrders::manner
  Vec3 soon(int man, float seconds) const { return plus(his(man), static_cast<float>(w.frames(seconds)), w.on_pitch(mine(man)).velocity); }
  const Vec3& way_end(int32_t player) const { return w.walker(player).way_end; }
  int zone(const Vec3& place) const { return up * place.x <= -28.0f ? 2 : up * place.x < 22.0f ? 1 : 0; }     // 0x140A4F1E0: 2 deep in the own half, 0 far up
  bool lasts(int man, float seconds) const { return static_cast<uint32_t>(way_lasts(man)) > static_cast<uint32_t>(w.frames(seconds)); }
  bool had_ball(float seconds) const { return static_cast<uint32_t>(w.run_frames) >= static_cast<uint32_t>(w.frames(seconds)); }
  bool has_had_ball(float seconds) const { return static_cast<uint32_t>(w.run_frames) > static_cast<uint32_t>(w.frames(seconds)); }   // longer than that
  bool beyond_their_line(int32_t player, float metres) const;     // as beyond(), of either team
  std::optional<Vec3> reaches_goal_area(const SpaceTry& v) const; // where his way, led on, crosses the line on which the goal area begins
  bool has_clear_pass(const SpaceTry& v) const;                   // 0x140674CE0
  bool ball_is_shut_in(const SpaceTry& v, const SpaceFlags& f) const;
  bool short_and_soon(const SpaceTry& v, int32_t by) const;
  bool runs_well(const SpaceTry& v) const;
  bool across_allowed(const SpaceTry& v) const;
  uint32_t beside_ball_line() const { return RunRules::beside_ball_line(a.first_has_ball); }
  float midfield_line() const;
  float edge_of_wing() const { return between(pitch.goal_area_half_width, pitch.penalty_area_half_width, 80.0f); }
  Vec3 beyond_target(int man, const Vec3& to) const;              // 0x140599FF0
  bool others_in_fan(const Vec3& from, float way, float width, float metres, float near, bool keepers) const { return w.count_in_fan(1 - t.side, from, way, width, metres, near, keepers) != 0; }
  bool rival_within(const Vec3& place, float squared) const;      // an opponent on the pitch is nearer than that
  Vec3 run_on(int man, const Vec3& from, const Vec3& to) const;   // where the way leads beyond the line
  float speed(int32_t player) const { return whole(w.expected(player)); }
};

}  // namespace pes::match
