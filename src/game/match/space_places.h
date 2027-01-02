// Where a man runs to who goes into a free room: for each who could go (space_runs.h) the place that fits him best, and the ways by which the original looks for it, one after the other.
// Source: PES2021.exe 1.01.00, 0x140602600 and what it calls; the addresses are at each function. The names are probable.
// fidelity: see the live check (space_places_live.py).
#pragma once

#include <cstdint>
#include <optional>

#include "match/pitch_lines.h"
#include "match/space_runs.h"

namespace pes::match {

// How the places were found: a bit for each man, or the man himself. The worth of a place and the first manner of his run follow from it.
struct SpaceFound {
  static constexpr int kNone = kNobodyInShape;
  uint32_t ends = 0;                         // +640: whose runs end because somebody takes over from them
  uint32_t in_gap = 0;                       // +648: between two of the others
  uint32_t beside_holder = 0;                // +652: past the man with the ball
  uint32_t beside_ball = 0;                  // +656: across, to the other side of the ball
  uint32_t after_pass = 0;                   // +660: straight on after he has passed
  uint32_t into_crowd = 0;                   // +664: into a crowded place before the goal, or through one
  int comes_out = kNone;                     // +672: SpaceCandidates::beside_holder, once his place is found
  int far_side = kNone;                      // +684: he waits for the change of sides
  int plays_on = kNone;                      // +688: a play sends him after a long way of the ball
  int past_marker = kNone;                   // +692: to the spot where he gets past whoever looks after him
};

struct SpacePlaces : SpaceRuns {
  using SpaceRuns::SpaceRuns;

  // The place for one of the candidates; nothing: he does not run. `wanted`: how many runs of the kind the team wants at once. 0x140602600
  // Several of the searches leave a place behind even when they fail, and the original goes on with it where a later rule names none of its own.
  std::optional<Vec3> place_for(int man, const SpaceCandidates& who, const SpaceRunMemory& memory, int wanted, SpaceFound& found) const;
  SpaceLimits limits(int man) const;         // 0x1405ACA50

  // Each search writes the place if it finds one (space_places.cpp, if nothing else is said).
  // The best of the lanes of two metres near him, on the line of the others; `replaces`: somebody who runs already has to end his run for it (space_places_lanes.cpp). 0x14059BA60
  bool best_lane(int man, int32_t reach, bool replaces, uint32_t& ends, Vec3& to) const;
  // The same in few lanes around a place, without the rules of may_run(). `most`: no lane counts for more. 0x14059ED10
  bool lane_near(int man, const Vec3& place, int32_t most, int lanes, bool any_way, Vec3& to) const;
  Vec3 wanted_place(int man) const;          // 0x14059B180: where he would like to go
  Vec3 beside_holder_place(int man) const;   // 0x14059F9A0
  Vec3 past_wing_place(int man) const;       // 0x1406067C0
  bool pulls_to_goal(int man, Vec3& to) const;       // 0x140606860
  bool goes_on_after_pass(int man, Vec3& to) const;  // 0x140602B20
  bool past_mate(int man, Vec3& to) const;           // 0x140603370: he has touched the ball last
  bool past_mate_deep(int man, Vec3& to) const;      // 0x140602F20
  bool may_call_again(const SpaceRunMemory& memory) const;       // 0x140608430
  bool goes_with_dribbler(int man) const;    // 0x140605180
  bool goes_outside(int man) const;          // 0x140605570
  bool goes_past_holder(int man) const;      // 0x140604A00
  bool waits_far_side(int man) const;        // 0x140603830
  bool plays_wide(int man) const;            // 0x140607BC0
  bool goes_on_play(int man) const;          // 0x140604490

  // space_places_gaps.cpp
  bool past_marker_place(int man, Vec3& to) const;   // 0x14059DC20
  bool gap_place(int man, Vec3& to) const;           // 0x140673AD0
  bool across_ball(int man, Vec3& to) const;         // 0x1406718F0, with the ball in the middle
  bool across_wing(int man, Vec3& to) const;         // 0x1406725F0, with the ball out on the wing
  bool can_be_played(const Vec3& to) const;          // 0x1406613F0

  // space_places_crowd.cpp
  bool runs_through_crowd(int man) const;    // 0x140603D00
  float crowd_place(int man, bool strict, Vec3& to) const;       // 0x1405988F0: how good it is, 0 to 100, or -1 for none
  bool passes_ball_man(int man, const Vec3& to) const;           // 0x1405AC6A0
  bool is_first_at_crossing(int man) const;  // 0x1405A0F30: false: he crosses the way of the man with the ball later than that one

 private:
  static constexpr int32_t kFreeLane = 100;  // percent
  struct Area {                              // a rectangle; `deep` along the pitch
    Vec3 middle;
    float deep = 0, wide = 0;
    bool holds(const Vec3& p) const { return p.x > middle.x - deep * 0.5f && middle.x + deep * 0.5f > p.x && p.z > middle.z - wide * 0.5f && wide * 0.5f + middle.z > p.z; }
  };
  int32_t room_in(int man, const Area& area) const;  // 0x14059A790

  // Lanes that count as free though the others are near (space_places_lanes.cpp). `going`: he runs already.
  bool steps_up(int man, const Vec3& to, bool going, bool beside, bool roams, bool past) const;   // 0x1405A6DE0
  bool goes_straight_on(int man, const Vec3& to) const;      // 0x1405A60F0
  bool only_ball_man_near(int man, const Vec3& to) const;    // 0x1405A73C0
  bool beats_cover(int man, const Vec3& to) const;           // 0x1405A65A0
  bool leaves_behind(int man, const Vec3& to) const;         // 0x1405A7960
  bool comes_first_there(int man, const Vec3& to) const;     // 0x1405A7520
  bool splits_defence(int man, const Vec3& to) const;        // 0x1405A6910
  bool followers_drawn_off(int man, const Vec3& to) const;   // 0x1405A7270
  bool close_to_toucher(int man, const Vec3& to) const;      // 0x1405A7840, as far as it asks about the place
  bool wanted_by_holder(int man, const Vec3& to) const;      // 0x1405A59D0
  bool beside_goal_man(const Vec3& to) const;
  bool fits_manner(int man, const Vec3& to) const;           // 0x140595CB0
  bool neighbours_free(int man, int lane, int32_t least, bool shut) const;   // 0x140592FD0
  bool is_near_enough_line(int man) const;                   // 0x1405A5EB0
  bool worth_going(int man, float worth) const;              // 0x140595AB0
  float crowded(const Vec3& to) const;                       // 0x1405973B0
  bool keeps_direction(int man, const Vec3& to, const Vec3& best) const;     // 0x140595260
  bool keeps_side(int man, const Vec3& to, const Vec3& best) const;          // 0x1405955E0
  bool ends_offside(int man, const Vec3& to) const;          // 0x1405AABA0
  bool runs_again(int man) const;            // 0x14059FD70
  bool roams_near_ball(int man) const;       // 0x1405948D0
  bool many_allowed(int man) const;          // 0x1405AA480
  bool looser_ball(int man) const;           // 0x1405AA6B0
  bool free_on_wing(int man) const;          // 0x1405A9820
  // Somebody who runs already ends his run for this one. They add his bit to `ends`.
  bool takes_over_near(int man, float worth, const Vec3& to, uint32_t& ends) const;      // 0x1405AB180
  bool takes_over_worse(int man, float worth, const Vec3& to, uint32_t& ends) const;     // 0x1405ABCC0
  bool takes_over_in_middle(int man, const Vec3& to, uint32_t& ends) const;              // 0x1405AB380
  bool takes_over_wing(int man, float worth, const Vec3& to, uint32_t& ends) const;      // 0x1405AB990
  enum class Runner { no, stops_all, yes };
  Runner may_be_relieved(int n, int man) const;

  float lane_z(int lane) const { return (pitch.half_width - 2.0f) - static_cast<float>(lane + lane); }       // 0x140A71990
  int32_t their_strip(int lane) const { return a.their_strips[i(std::clamp(lane, 0, kStrips - 1))]; }
  int nearest_other(const Vec3& place) const;                // which of the others; kNone: nobody
  int goes_to_ball() const;                                  // 0x140A62960: the first of them who is sent to the ball
  Vec3 later(int32_t player, float seconds) const { return plus(w.place(player), static_cast<float>(w.frames(seconds)), w.on_pitch(player).velocity); }
  bool in_role(int n) const { return w.on_pitch(other(n)).takes_part && t.other_roles[i(n)] != Role::none; }   // one of the others, not their goalkeeper
  bool goes_to_ball_side(const Vec3& place) const { return same_half(place, ball) || pitch.goal.half_width + 4.0f > std::fabs(place.z); }
  uint64_t blocked_lanes(int man, float x, int first, int last, bool again) const;
  bool has_poor_run(int n) const;
  bool linked(int play, int n, int m) const;                 // 0x140A42170: the play has both in one of its groups
  Vec3 beside_mate(int man, const Vec3& by) const;           // past him, on the other side of him, at the last row of the others
  bool room_beside_mate(int man, const Vec3& place) const;
  bool can_go_past(int man, Vec3& to) const;                 // past_mate() or past_mate_deep()
  // What the two searches across the ball share: the lanes beside it, of which the one is taken that nobody can cut off, or that leaves most room to those who could.
  struct BesideBall {
    float aside = 0;                         // lanes so far on each side of the ball
    float from_him = 1000;                   // one as far from him as this may lie more up the pitch than 45 degrees
    float most = 1000;                       // none farther from him than this,
    float half = 1000;                       // or from the middle of the pitch
    bool any_side = false;                   // also on the side of the ball on which he is
    bool near_only = false;                  // nearer to him than to the ball
    bool needs_room = false;                 // the lane is worth it, and nobody of the others is near its end
  };
  bool beside_ball_place(int man, const BesideBall& how, Vec3& to) const;
  bool may_cross_over(int man, const Vec3& to, bool others_too) const;
  bool is_free_kick() const { constexpr int32_t kFreeKick = 2; return m.last_restart != 1 && t.restart_detail == kFreeKick; }      // the ball comes from one (probable)
};

}  // namespace pes::match
