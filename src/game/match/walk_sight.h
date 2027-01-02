// What a man reads who goes to his place in the team's shape: the shape and the situation as his team sees them, and how everybody moves now. Here are also the questions about the
// offside line that several of his decisions ask. Source: PES2021.exe 1.01.00, 0x140599D90, 0x140599E90, 0x140597FF0, 0x14063FF90, 0x140640460; the names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (walk_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <utility>

#include "match/kept_distances.h"
#include "match/pitch_view.h"
#include "match/team_shape.h"
#include "match/way_plan.h"

namespace pes::match {

// One of the 22: what he does, and the way he is on.
struct Walker {
  int32_t action = 0;                        // the kind of action he is in (ActionState +1)
  int32_t pace = 0;                          // that he is sent with now, 0 to 4
  int32_t work = 0;                          // what he is sent for (+1488): the kind of behaviour, in the original's numbers
  bool is_down = false;                      // he lies or sits: pelvis or head near the ground (0x1406F7383, ActionState +8 bit 2)
  bool stumbles = false;                     // ActionState +8 bit 13 (probable)
  WayPoints way;                             // count 0: he is on none
  int32_t next = 0;                          // the point of it he goes to now
  Vec3 way_end;
};

// What the team has told one of its men, and what only he asks about himself.
struct WalkMan {
  float share = 1;                           // how far he has gone over to the shape of now (Turnover::share)
  Vec3 told;                                 // where the team sends him with the kinds of work 36 and 43 (+620)
  int32_t kind = 0;                          // the kind of his work there (+46920)
  bool at_once = false;                      // +668: the names of these are guesses
  bool curves = false;                       // +676
  bool to_ball_side = false;                 // +680 is 1
  bool watches_less = false;                 // +671
  int32_t last_run = 0;                      // the task before the last one that is written down
  bool marks_closely = false;                // +47300: he looks after somebody of the others
  bool offers_himself = false;               // for a pass, by a task or by the shape's choice (0x140A534A0)
  Vec3 looks_at;                             // +1516
  int32_t way_pace = 0;                      // of the way he is on (0x140A75BE0)
  // Of the plays that the team thinks out (its ideas); the names are guesses.
  bool hurries = false;                      // +656 is 1
  int32_t second_support = 0;                // how else he offers himself than TeamShape::supports says (+35612)
  bool opens = false;                        // +36124
  bool overlaps = false;                     // +36164
  bool sprints = false;                      // +35959
  bool passes_and_goes = false;              // +35893
  bool may_hurry = false;                    // +35840
  bool by_instruction = false;               // one of the advanced instructions 3 and 9 sends him (0x140A63360, 0x140A63500)
  int32_t marker = kNobodyInShape;           // who of the others is taken to look after him (+35904)
  bool joined = false;                       // he went with the attack in the last frame (WalkOrder::joins)
};

// The numbers of constant_team, section basePosition.o, that a man's pace depends on.
struct WalkTuning {
  float sprint_from = 0, sprint_from_with_ball = 0;   // +388, +392: metres to his place
  float deep_midfield = 0;                            // +524: up to this the midfield's home counts as deep
  int32_t ball_later = 0;                             // +576: frames
  bool keeps_last_line = false;                       // +64
  bool goes_with_ball = false;                        // +72
  bool runs_to_side = false;                          // +92
  bool line_waits = false;                            // +564
  bool forwards_walk = false;                         // +780
  bool saves_on_time = false;                         // +788
  bool drops_with_line = false;                       // +68
  bool minds_offside = false;                         // +152
  bool sprints_forward = false;                       // +520
  bool defence_leaves_slowly = false;                 // +776
  bool closes_up = false;                             // +804
};
WalkTuning decode_walk_tuning(std::span<const uint8_t> base_position);

struct WalkSight {
  const ShapeSight* team = nullptr;                   // its `before` is the shape that the men go by
  const PitchView* pitch = nullptr;
  const KeptDistances* kept = nullptr;
  WalkTuning tuning;
  std::array<Walker, kPlayersOnPitch> walkers;
  std::array<WalkMan, kShapeMen> men;
  int32_t play_frames = 0;                            // since the ball is in play (+4512)
  int32_t restart_frames = 0;                         // since the restart was taken (+4508)
  int32_t touch_kind = 0, touch_detail = 0;           // of the last touch of the ball
  float quickest_to_ball = 0;                         // frames the team's own quickest man needs to the ball,
  float receiver_to_ball = 0;                         // and who gets it next
  int32_t at_their_line = kNobodyInShape;             // the man of the other team whose body is its offside line
  bool runs_free = false;                             // +46860: the pace follows from the distance alone
  bool line_waits = false;                            // +320 is 2: whoever stands near the last line stays there
  bool gathers = false;                               // +42352, or a given line: behind the ball everybody runs
  bool keeps_from_line = false;                       // +46839: nobody runs along the offside line
  int32_t set_on = kNobodyInShape;                    // +47312: one of the others whom nobody leaves
  bool keeper_kicks_out = false;                      // the own goalkeeper plays the ball out of his hands (kind of action 65)
  bool keeper_has_it = false;                         // he holds it, or has it in his penalty area
  bool holder_about_to_pass = false;                  // whoever has the ball is in an action of kind 27, 28 or 66 and has not touched it yet
  int32_t throws_to = kNobodyInShape;                 // to whom a goalkeeper plays the ball out of his hands
  bool nearest_goes_to_it = false;                    // the action of the own man nearest to the ball is of the kinds that go to a ball (0x140A6E050)
  std::array<int32_t, 3> holder_wishes{};             // the three values in the roster at +436, of who has the ball or is nearest (0x140A50250)
  int32_t at_ball = kNobodyInShape;                   // who has the ball, of either side, or the own man who gets it or is nearest to it (0x1405969B0),
  float at_ball_frames = 0;                           // and the frames he needs to it
  Vec3 played_from;                                   // where the ball was touched last by somebody else than who has it now,
  int32_t played_frames = 0;                          // and how long ago
  int32_t keeper = kNobodyInShape, their_keeper = kNobodyInShape;   // the goalkeepers (0x140A62690)
  int32_t run_frames = 0;                             // for how long he who has the ball has had it, or nobody since it was kicked; this frame counted (0x140A3E840)
  int32_t won_frames = 0;                             // since +47296: the team has won the ball (guess)
  int32_t idea = 0;                                   // +36072: the number of the play that the team has in mind
  std::array<int32_t, kShapeMen> followed{};          // whom each of the other team looks after
  std::array<uint8_t, 33> strips{};                   // how busy each strip of two metres across the pitch is for the team (kept +152440)

  const TeamShape& shape() const { return *team->before; }
  int32_t player(int man) const { return team->player(man); }
  const Walker& walker(int32_t player) const { return walkers[static_cast<size_t>(player)]; }
  const PitchPlayer& on_pitch(int32_t player) const { return pitch->players[static_cast<size_t>(player)]; }
  const Vec3& place(int32_t player) const { return on_pitch(player).position; }
  Vec3 expected(int32_t player) const { return on_pitch(player).expected_step(team->rate); }
  Vec3 expected_place(int32_t player, int32_t frames) const { return plus(place(player), static_cast<float>(frames), expected(player)); }
  float moves_to(int32_t player) const { return math::direction_degrees(expected(player)); }   // 0x140458740
  float mate_squared(int man) const { return pitch->near[static_cast<size_t>(player(man))][static_cast<size_t>(team->side)][0].distance_squared; }   // to the nearest man of his own team
  Seat seat(Phase phase, int man) const { return shape().seats[static_cast<size_t>(phase)][static_cast<size_t>(man)]; }
  float up_way() const { return team->up > 0.0f ? 90.0f : 270.0f; }
  float home_way() const { return team->up > 0.0f ? 270.0f : 90.0f; }
  float their_line() const { return team->lines[static_cast<size_t>(1 - team->side)].offside; }   // on the pitch
  int32_t frames(float seconds) const { return static_cast<int32_t>(team->rate * seconds + 0.5f); }
  float metres_at(float seconds_for_100) const { return 100.0f / (team->rate * seconds_for_100); }   // in a frame; 0x14043C430
  // How many of a side will be so near to there. Also those who are not on the pitch any more, a fault of the original. 0x140A4E250, 0x140A4F720
  int32_t side_within(int32_t side, const Vec3& place, float metres, int32_t frames, uint32_t left_out = 0) const;    // `left_out`: a bit for each who does not count
  // How many of a side stand in a fan before a place now, but not nearer to it than `near`; `keepers`: its goalkeeper counts too. 0x140A4FEA0
  int32_t count_in_fan(int side, const Vec3& from, float way, float width, float metres, float near, bool keepers) const;
  int32_t mates_in_fan(const Vec3& from, float way, float width, float metres, bool keepers) const { return count_in_fan(team->side, from, way, width, metres, 0.0f, keepers); }
  // The one of a side who is nearest to a place now. 0x140A4EE40, 0x140A4EE60
  int32_t nearest_to(const Vec3& place, int32_t side) const;
};

// The last two men of a side before its goalkeeper, by where they are now; 255: there is none. 0x14063FBC0
std::pair<int32_t, int32_t> last_two(const WalkSight& sight, int side);
// He is farther up the pitch than so many metres past the other team's offside line. 0x140A4C9A0
bool beyond_line(const WalkSight& sight, int man, float metres);
// Where somebody will be on his way after so many frames. 0x140597FF0
Vec3 place_after(const WalkSight& sight, int32_t player, int32_t frames);
// The offside line for a man of this team in this frame, as x on the pitch: with the ball free, whoever goes to it from beyond the line makes it later. `for_others`: for a man of the other team. 0x140599D90
float offside_line_now(const WalkSight& sight, bool for_others = false);
// The offside line for a man of this team in so many frames, as x on the pitch. 0x140599E90
float offside_line_soon(const WalkSight& sight, int32_t frames);
// The man at the ball runs, and the way of this man to `target` crosses his: does he get there first? `pace`: this man's; `room`: metres more between the two. 0x1405A1310
bool crosses_holder(const WalkSight& sight, int man, const Vec3& target, int32_t pace, float room);
// On his way to `target` he need not wait for the offside line. 0x14063FF90
bool may_run_past(const WalkSight& sight, int man, const Vec3& target);
// He goes with the attack, and does not hold the shape. 0x140640460
bool joins_attack(const WalkSight& sight, int man);

}  // namespace pes::match
