// The shape of a team: where each of its eleven men belongs at this moment. The team works it out from its formation, the ball and its
// instructions; the men get it as the place they move to when nothing more urgent calls them. 0x14051D9E0, the shape itself 0x1405EC600.
//
// A place of the shape is the place on the pitch times `up`, 1 or -1: x grows towards the goal the team attacks, and z turns with it. The names
// of roles, instructions, playing styles and numbers are probable: they follow from what the original does with them.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/pitch_math.h"
#include "match/pitch_measures.h"
#include "match/pitch_view.h"

namespace pes::match {

inline constexpr int kShapeMen = 11;
inline constexpr int32_t kNobodyInShape = 255;

// The original's ten kinds of places in a formation, side by side with the thirteen positions of a game plan (0x1408C51F0). `none`: the goalkeeper.
enum class Role : int32_t { none, centre_back, full_back, defensive_midfielder, centre_midfielder, side_midfielder, attacking_midfielder, second_striker, winger, centre_forward };
enum class ShapeRow : int32_t { defence, midfield, attack };
inline constexpr int kShapeRows = 3;
ShapeRow row_of(Role role);   // 0x1405F7040
constexpr bool is_wide(Role role) { return role == Role::full_back || role == Role::side_midfielder || role == Role::winger; }

enum class Phase : int32_t { defending, attacking };

// A row of the shape: how far forward its first and last man stand, and how far it reaches to both sides.
struct RowPlace {
  float front = 0, back = 0;
  float left = 0, right = 0;
  uint8_t men = 0, men_on_pitch = 0;
  std::array<uint8_t, 2> unused{};                          // no padding: the match state keeps it
};
// Which row a man belongs to, and the how manieth he is in it from the left side of the pitch on; -1: in no row.
struct Seat {
  int32_t row = 0;
  int8_t from_left = -1;
  std::array<int8_t, 3> unused{};
};

// What a match goes on with after a stop; MoveMatch::restart has the same numbers. Names probable.
struct Restart {
  static constexpr int32_t kick_off = 1, throw_in = 2, goal_kick = 3, corner = 4, free_kick = 5, penalty = 6;
};

using ShapePlaces = std::array<Vec3, kShapeMen>;

// The three formations of a game plan, and one of them. 0x1408C51F0, 0x1408C50E0
enum class PlanPhase : int32_t { kick_off, with_ball, without_ball };
struct PlannedShape {
  std::array<Role, kShapeMen> roles{};
  ShapePlaces places{};
};

// What a team keeps of its shape from one frame to the next.
struct TeamShape {
  std::array<ShapePlaces, 2> formation;                          // [0] in play, [1] at a restart: before the ball is taken into account
  std::array<ShapePlaces, 2> moved;                              // the same two as the shape is now, on the pitch
  std::array<Role, kShapeMen> roles{};
  std::array<std::array<RowPlace, kShapeRows>, 2> rows;     // of each phase
  std::array<std::array<Seat, kShapeMen>, 2> seats;         // of each phase
  ShapePlaces places{};                                     // where the team sends its men, on the pitch (+16132)
  std::array<int32_t, kShapeMen> supports{};                // how a man offers himself for a pass (+32160); 0: not at all
  float wished_line = 0;                                    // the defensive line before the circumstances move it (+31800)
  float line = 0;                                           // +31804
  float midfield_home = 0;                                  // how far the midfield is back behind the ball (+31824)
  std::array<float, 2> stands{};                            // where the men of the defence and of the midfield really are, on the pitch (+32088)
  float line_now = 0, midfield_now = 0;                     // of the last defending shape (+31808)
  std::array<Role, kShapeMen> plan_roles{};                 // +16268
  std::array<int32_t, kShapeMen> home_rows{};               // of each man while defending, by his role (+32096)
  int32_t screening = kNobodyInShape;                       // the midfielder who goes before the defence (+16128). Nobody ever: what should choose him, 0x1405FC2F0, only writes 255
  int32_t sent_forward = kNobodyInShape;                    // a defender who plays as a forward while the team needs goals; 0 to 21
  int32_t best_target = kNobodyInShape;                     // the forward whom the others gather at; 0 to 21 (+16124)
  int32_t overlapping = kNobodyInShape;                     // the full back who goes forward with the attack; 0 to 21 (+33016)
  std::array<int32_t, 2> staying_back{kNobodyInShape, kNobodyInShape};   // midfielders who secure an attack; 0 to 21

  RowPlace& row(Phase phase, ShapeRow r) { return rows[static_cast<size_t>(phase)][static_cast<size_t>(r)]; }
  const RowPlace& row(Phase phase, ShapeRow r) const { return rows[static_cast<size_t>(phase)][static_cast<size_t>(r)]; }
};

// The outline of a formation: of its three rows and of all of it. 0x1405FA7C0
struct Extent {
  float front = -10000, back = 10000;
  float left = 10000, right = -10000;
  float to_forwards = 0;                                    // from the front of this row to the front of the attacking row
};
using Extents = std::array<Extent, kShapeRows + 1>;

// The men of a row from left to right.
struct RowMan {
  uint8_t man = 11;
  Role role = Role::none;
  float across = 0;                                         // from the middle of the row
};
struct RowList {
  std::array<RowMan, kShapeMen> men;
  uint8_t count = 0, men_on_pitch = 0;
  float left = 0, right = 0;                                // how far the row reaches, where it is not the formation that says it
};
using RowLists = std::array<RowList, kShapeRows>;

// One of the two instructions a manager gives beside the style of play, and the man it names.
struct AdvancedInstruction {
  int32_t kind = 0, player = kNobodyInShape;
};

// What counts for a ball in the air.
struct AerialAbility {
  uint8_t heading = 0, jump = 0, height = 0;                // the height in centimetres
};

// What the shape reads of one of the eleven.
struct ShapeMan {
  bool on_pitch = true;
  int32_t task = 0;                                         // what the team has told him to do; 0: nothing
  bool spare = false;                                       // the team has no use for him right now (+46920 is 0)
  uint32_t styles = 0;                                      // a bit for each playing style that counts in his role (CheckStyleAtPosition)
  Vec3 place;                                               // where he is, on the pitch
  float told_x = 0;                                         // where the team has sent him, on the pitch
  int32_t next_task = 0;                                    // +632, and its place
  float next_x = 0;
  bool kept_by_referee = false;                             // on the register of the restart and not free (+384)
  Vec3 runs_to;                                             // the next point of his way
  int32_t task_frames = 0;                                  // for how long he has had the last task of his that is written down
  int32_t follows = kNobodyInShape;                         // whom he looks after, 0 to 21, and how far that man is from him
  float followed_squared = 0;
  bool sent = false;                                        // the team sends him to a place of its own (+652 is 1), and not to that of the shape
  Vec3 sent_to;                                             // on the pitch (+660, +664)
  bool sent_to_support = false;                             // +669: only as long as he does not offer himself for a pass by the shape's own choice
  uint8_t rank_from_line = 10, rank_from_goal = 10;         // the how manieth of his team from the own goal line, and from the own goal
  float from_line = 0, goal_squared = 0;                    // metres; the distance from the goal squared
  AerialAbility in_air, in_air_listed;                      // as he is now, and as the roster has him
  int32_t defending = 0;                                    // his ability to defend as he is now (live +21), 1 to 99
  bool switches_at_once = false;                            // bit 23 of his skills (live +64); what it is called is open
  int32_t condition = 100;                                  // percent (0x140A58550)
  bool has_style(int number) const { return (styles >> number & 1) != 0; }
};

// And of one of the other team.
struct ShapeOther {
  bool on_pitch = true;
  Vec3 place;
  int32_t task = 0;
};

// The man at the ball, if he is of this team: who touched it last, or else who is nearest to it. Directions in degrees.
struct ManAtBall {
  bool can_turn = true;                                     // his action is not of gait 1 or 5 (+64)
  float wants_to = 0;                                       // the way his order asks for (action +292)
  float runs_to = 0;                                        // the way he moves (PlayerFacingAngle)
  float ball_way = 0;                                       // the way the ball moves (ball +10564)
};

// The numbers of the file constant_team, section basePosition.o. With each its place in the original's block, eight bytes more than in the section.
// Metres along the attack, and percent, where nothing else is said.
struct ShapeTuning {
  float attack_from = 0;            // +12: where the ball is when the front row starts to go with it; from the penalty area on
  float midfield_by_level = 0;      // +16
  float line_by_zone = 0;           // +24: the defensive line for each style of defence
  float line_by_press = 0;          // +28
  float line_all_out = 0;           // +32: what the line gives up at attack level 3 and 4
  float line_in_mode = 0;           // +36
  float width_goal_kick = 0;        // +40
  float line_to_midfield = 0;       // +48
  float attack_to = 0;              // +56
  float exchange_ease = 0;          // +76: what a man who has just changed his seat needs less to change again
  float closes_gaps_at_line = 0;    // +96
  float front_by_compactness = 0;   // +108
  float side_by_compactness = 0;    // +124
  int32_t widening_steps = 0;       // +160; 0: without widening
  float row_overlap = 0;            // +172
  bool late_defenders = false;      // +176: while defenders are out of place, the others form the row alone
  float trades_from = 0;            // +180
  float exchange_from_ball = 0;     // +192: duties change only farther from the ball than this
  float exchange_along = 0, exchange_across = 0;   // +196, +200
  float pull_to_middle = 0;         // +208: how much of his way to the middle a man gives up when told to close up
  float midfield_share = 0;         // +212: where the midfield stands between the defence and the front row
  float midfield_share_near = 0;    // +216
  float midfield_share_deep = 0;    // +220
  float midfield_share_box = 0;     // +224
  float line_step = 0;              // +252
  bool plain_rows = false;          // +264: rows as in the formation, without the men's duties
  bool anchor_counts = false;       // +265
  bool leans = false;               // +266: the men inside a row lean to the ball
  float lean_far = 0, lean_near = 0;          // +268, +272: metres between ball and row
  float lean_fades = 0, lean_from = 0;        // +276, +280: metres to the side of the ball
  float lean = 0;                   // +284, percent
  bool even_seats = false;          // +310: the men of a defending row stand at the same distance from each other
  float defence_depth = 0;          // +312, share of the formation's
  float line_full = 0, line_least = 0;    // +332, +336
  float width_share = 0;            // +340, of the width, before the own goal
  float width_of_three = 0, width_of_four = 0, width_of_five = 0;   // +352, +356, +360: half of it
  float attack_length = 0;          // +344, 0 to 1
  float attack_length_goal_kick = 0;  // +348, 0 to 1
  float between_rows_throw_in = 0;  // +404, 0 to 1
  float attack_depth = 0;           // +432, share of the formation's
  float width_short_goal_kick = 0;  // +468
  float width_long_goal_kick = 0;   // +512
  int32_t line_by_passer = 0;       // +528; 0: without it
  float kick_off_back = 0;          // +532
  float width_near_line = 0;        // +536, 0 to 1
  float covers_in_midfield = 0, covers_in_defence = 0;   // +556, +560: metres from his neighbour
  float front_by_zone = 0, front_by_press = 0, front_defending = 0;   // +540, +544, +548
  float block_length = 0;           // +552
  float side_margin = 0;            // +580
  float middle_to_back = 0;         // +592, percent
  float front_to_middle = 0;        // +596, percent
  float line_behind_ball = 0;       // +584
  float midfield_flat = 0;          // +608, 0 to 1
  float midfield_home = 0;          // +620, percent added up over three men
  float rows_apart = 0, rows_apart_level = 0;   // +632, +636
  float front_apart = 0;            // +640
  float gap_least = 0, gap_most = 0;          // +644, +652: between two neighbours of a row
  float gap_goal_kick = 0;          // +648
  bool counts_forwards = false;     // +660
  bool widens = false;              // +672
  float widening_from = 0;          // +676
  bool staggers_midfield = false;   // +680
  int32_t overlap_steps = 0;        // +708; 0: without full backs who go forward
  bool exchanges_in_row = false;    // +716
  int32_t side_shift_steps = 0;     // +736; 0: without the shift
  float side_shift = 0;             // +740
  float closes_gaps = 0;            // +792, share of the gap between two men
  float width_throw_in = 0;         // +836
  bool attack_eases = false;        // +868
};
ShapeTuning decode_shape_tuning(std::span<const uint8_t> base_position);   // the section basePosition.o

// The situation of a match as the shape of one team sees it. 0x1405EBFA0
struct ShapeSight {
  PitchMeasures pitch;
  ShapeTuning tuning;
  int32_t side = 0;
  float up = 1;                                             // 1 or -1: the way the team attacks along x
  Phase phase = Phase::defending;
  bool has_ball = false;                                    // as the team knows it now (+597); `phase` follows it
  bool in_play = true;
  int32_t restart = 0;                                      // the last one, see Restart; also while in play
  int32_t restart_kind = 0;                                 // +5316; of a goal kick: 0 short, 1 long
  bool penalty_follows = false;                             // 0x140A63880
  bool needs_goals = false;                                 // team +47266: sends a defender forward
  int32_t attack_level = 2;                                 // team +47268, 0 to 4
  int32_t nearest_to_ball = kNobodyInShape;                 // of the team, 0 to 21 (+120)
  int32_t last_touch = kNobodyInShape;                      // who touched the ball last by the match's log, 0 to 21; 255: nobody of this team
  int32_t receiver = kNobodyInShape;                        // who gets the ball next (+149564)
  bool in_hands = false;                                    // a goalkeeper holds the ball (0x140A53F90)
  Vec3 real_ball;                                           // the ball itself: the first point of its foreseen way
  float ball_height = 0;                                    // the ball's own (+4)
  Vec3 ball;                                                // where everybody expects it (+149548)
  float ball_along = 0, ball_side = 0, ball_across = 0;     // the ball the shape follows: along the attack, |z|, z; of a restart its spot
  std::array<TeamLines, 2> lines;                           // of both sides, on the pitch
  std::array<uint8_t, 7> instructions{};                    // the style of play. [2] the area of attack, [4] the style of defence
  std::array<uint8_t, 5> numbers{};                         // of the style of play. [2] the defensive line, [3] the compactness
  std::array<AdvancedInstruction, 4> advanced;
  bool target_man = false;                                  // instruction 9 is given, and there is a man for it (0x140A634E0)
  int32_t target = kNobodyInShape;                          // that man, 0 to 21 (0x140A62440)
  std::array<ShapeMan, kShapeMen> men;
  Extents extents;                                          // of the formation of this phase
  std::array<Role, kShapeMen> roles{};                      // of this frame
  const TeamShape* before = nullptr;                        // the shape as the team published it last

  // What moves the defensive line.
  float rate = 54;                                          // frames in a second
  bool line_moves = false;                                  // V+312: the team is between two lines, `line_way` of the way (0 back, 1 forward)
  float line_way = 0;
  bool line_given = false;                                  // +320 is 1: to `given_line`, on the pitch
  float given_line = 0;
  bool line_mode = false;                                   // +41624 is 3
  int32_t front_tier = 4;                                   // 0 to 4: hundreds of +41620
  bool secures_result = false;                              // +47267
  bool follows_ball = false;                                // the front row does not stay behind the ball (+42300, +42348)
  bool anchor = false;                                      // the game plan has a man who stays before the defence (0x1408C5900)
  bool long_kick_out = false;                               // the last touch is of kind 3 with detail 3
  uint32_t since_kick_off = 0xFFFFFFFF;                     // frames; of another restart, or out of play: the largest number
  int32_t restart_detail = 0;                               // +4564
  float restart_along = 0;                                  // where the restart is taken, along the attack
  int32_t holder = kNobodyInShape;                          // who has the ball, of either team
  int32_t other_nearest = kNobodyInShape;                   // of the other team to the ball
  Vec3 ball_velocity;                                       // metres in a second
  std::array<float, kPlayersOnPitch> facing{};              // degrees

  // Who goes forward.
  ManAtBall at_ball;
  int32_t holder_level = 0;                                 // the second of the three values in the roster at +436, of who has the ball or is nearest (0x140A50250)
  bool spare_back = false;                                  // +46824: one man stays between the centre backs, and the full backs go up
  float restart_z = 0;                                      // where the last restart was taken, on the pitch
  std::array<PlannedShape, 3> plan{};                       // the game plan, see PlanPhase
  std::array<int32_t, 3> plan_forwards{-1, -1, -1};         // whom the game plan sends forward first, 0 to 10 (0x1408C5060); -1: nobody

  // Who defends where.
  std::array<ShapeOther, kShapeMen> others;
  std::array<Role, kShapeMen> other_roles{};                // as their shape was published
  Vec3 ball_soon;                                           // the ball, or where it is played from in a moment (0x14063FDC0)
  int32_t restart_side = 0;                                 // whose the last restart is or was (+5464)
  bool row_follows_men = true;                              // +46858 and +46861 are both 0
  int32_t ball_zone = 0;                                    // +42252: in which part of the pitch the ball is (0x140A510F0)
  bool midfield_to_ball = false;                            // +46863
  bool line_to_ball = false;                                // +46859: the line goes up to the ball
  bool line_pushes = false;                                 // +49450
  bool one_more_back = false;                               // +46864
  bool counts_men = false;                                  // registry +1024: with few men the midfield counts as defence
  bool keeps_duties = false;                                // +104 of the lists is 2: nobody exchanges
  int32_t since_touch = 0;                                  // frames since anybody touched the ball
  int32_t toucher = kNobodyInShape;                         // who did, of either team
  float other_to_ball = 240;                                // frames the other team's quickest man needs to the ball
  std::array<float, 2> nearest_to_ball_in{};                // and the man of each side who is nearest to it; of this side, of the other

  // Who has lost or won the ball just now.
  Vec3 holder_step;                                         // metres in a frame that the others count on from who has the ball, see expected_step()
  bool only_restarted = false;                              // nobody has touched the ball since it was put into play, and +1767 is 0
  int32_t part = 1, part_frames = 0;                        // of the match (+4460, +4516); 1: play
  uint8_t step = 22;                                        // +4528, see PlayStep

  bool told(int kind, int32_t whom = kNobodyInShape) const;    // 0x140A63950
  int32_t player(int man) const { return man + kShapeMen * side; }
  bool open_play() const { return in_play || penalty_follows; }
  const ShapeMan& of(int32_t player) const { return men[static_cast<size_t>(player % kShapeMen)]; }
  float other_offside_line() const { return up * lines[static_cast<size_t>(1 - side)].offside; }
  const PlannedShape& planned(PlanPhase which) const { return plan[static_cast<size_t>(which)]; }
  Role defends_as(int man) const { return planned(PlanPhase::without_ball).roles[static_cast<size_t>(man)]; }
  const TeamLines& own_lines() const { return lines[static_cast<size_t>(side)]; }
};

// Where the block stands. Only for a match that runs, and for the kick-off: what other restarts change is not here, and can_place_block() says so.
bool can_place_block(const ShapeSight& sight);
Extents extents_of(const ShapePlaces& formation, const std::array<Role, kShapeMen>& roles);     // 0x1405FA7C0
RowLists row_lists(const ShapeSight& sight, const ShapePlaces& formation, TeamShape& shape);   // 0x1405F9CD0, and the seats
void place_rows(const ShapeSight& sight, TeamShape& shape);                                // 0x1405FBCB0
void place_sides(const ShapeSight& sight, TeamShape& shape);                               // 0x1405FBE10
float side_by_compactness(const ShapeSight& sight);                                        // 0x14063F230, metres on each side

// He is the outermost man of his row on one side; `near_ball`: on the side of the ball. 0x1406405C0
bool outermost_of_row(const ShapeSight& sight, const TeamShape& shape, int man, bool near_ball);
// His men of a row on the pitch, by the roles of `shape`. 0x14063FA70
int men_of_roles(const ShapeSight& sight, const TeamShape& shape, ShapeRow row);
// A wide man behind whom the full back may go past him. 0x140A64410
bool may_come_inside(const ShapeSight& sight, int man);

}  // namespace pes::match
