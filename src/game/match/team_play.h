// The thinking of both teams in a frame: where each of their men belongs (team_shape.h), and that a man without anything more urgent to do goes there (walk_to_place.h).
// Source: PES2021.exe 1.01.00, 0x1404F6C30 (a team's frame) and 0x1405141F0 (the part that all decisions of a player share), in the order of their calls in a recorded match: first all men
// decide, by what the teams have thought in the frame before, and then both teams think, by the same picture of the pitch.
// fidelity: the shape and the way there as their headers say. Who goes at the opponent with the ball is team_defence.cpp's. What they are told about the match comes from the match state here, and where that knows less than the original, a fixed value stands
// for it. Who looks after whom and who goes at the ball is team_marks.cpp's. placeholder: the mood of a team (attack level, whether it needs goals or secures the result), its ideas and most of
// the tasks it gives its men, how busy the strips of the pitch are, and when the line of defence goes up to the ball (0x140533D10); until slice D has the team's own decisions. placeholder: everybody looks at the ball, and nobody has a style of
// standing and stepping of his own (0x1409563D0).
// plays_ball() (team_ball_man.cpp): 0x1409323D0, 0x140930FA0, 0x140933450 and 0x1409F72C0, which carry out an order to kick, and 0x1409500D0, the dribble. What the man at the ball decides is holder_mind.h's.
// How he goes for a ball that he does not have is team_gets_ball.cpp's. placeholder (PH-10): who he is follows from the ball alone.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "match/closer_sight.h"
#include "match/get_ball.h"
#include "match/holder_dribble.h"
#include "match/mark_place.h"
#include "match/match_board.h"
#include "match/player_frame.h"
#include "match/run_past.h"
#include "match/team_shape.h"
#include "match/walk_sight.h"
#include "match/walk_to_place.h"

namespace pes::match {

// What a manager has written down for a match, and what the team's play reads of its men.
struct SheetMan {
  std::array<uint32_t, 10> styles{};         // ShapeMan::styles in each role
  AerialAbility in_air{60, 60, 180};
  int32_t defending = 60;                    // ShapeMan::defending
  bool switches_at_once = false;
  std::array<int32_t, 3> wishes{};           // the three values in the roster at +436: WalkSight::holder_wishes
};
struct TeamSheet {
  std::array<PlannedShape, 3> plan;          // see PlanPhase
  std::array<int32_t, 3> plan_forwards{-1, -1, -1};
  std::array<uint8_t, 7> instructions{};     // ShapeSight has these four
  std::array<uint8_t, 5> numbers{};
  std::array<AdvancedInstruction, 4> advanced;
  bool fluid = false;                        // a formation of its own for each phase
  std::array<SheetMan, kShapeMen> men;
};
struct TeamTuning {
  ShapeTuning shape;
  WalkTuning walk;
  DribbleTouches touches;
  MarkTuning marks;
  CoverTuning cover;
};

class TeamsInFrame {
 public:
  // After look_ahead(). The arguments have to outlive the object.
  TeamsInFrame(MatchState& state, const std::array<TeamSheet, 2>& sheets, const TeamTuning& tuning, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);
  TeamsInFrame(const TeamsInFrame&) = delete;
  TeamsInFrame& operator=(const TeamsInFrame&) = delete;

  // Without the ball, as his team has told him.
  PlayerDecision goes_to_place(int32_t player);
  // The one man of his side at the ball. For follow_command(): his order to kick waits like a user's.
  PlayerDecision plays_ball(int32_t player);
  PlayerDecision keeps_goal(int32_t player);
  // Once all have decided and settle_side() has said whose the ball is.
  void think();

 private:
  // What he has decided about his next steps.
  struct Going {
    int32_t work = 0;                        // MoveOrder::kind
    WalkOrder walk;
    Vec3 looks_at;
    int32_t style = 0;
    bool early = false;                      // MoveOrder::early_turn
    bool bends = false;                      // CloserSight::Player::bends
    bool eases = false;                      // he may come to his place at his ease
  };
  struct Defence {                           // parts of it point at each other
    MarkSight marks;
    DefenderSight men;
    CloserSight closer;
  };
  static Going closely(int32_t work, const CloserOrder& order) {
    return {.work = work, .walk = {.target = order.target, .corners = order.corners, .corner = order.corner, .pace = order.pace, .action = order.action},
            .looks_at = order.looks_at, .style = order.style, .early = order.early, .bends = order.bends};
  }
  PlayerDecision goes_as_told(int32_t player, const Going& going);
  // The last touch has surprised him, and no user steers him: wait_to_react.h. 0x14092A340
  bool has_to_wait(int32_t player) const;
  PlayerDecision waits(int32_t player);
  int32_t since_touch() const;               // BallPlanView::since
  // Task::presses or Task::delays, if one of them is his work in this frame, or else 0.
  int32_t work_at_ball(int32_t player);
  PlayerDecision goes_at_ball(int32_t player, int32_t work);
  const CloserSight& closing(size_t side);   // of the frame before, like all that the men go by
  void look_at_defence(size_t side, const WalkSight& around, const ShapePlaces& homes, const TeamOrders& others_told, bool has_ball, Defence& out) const;
  void count_defence();
  PlayerDecision runs(int32_t player, int32_t work, RunTimes& times);
  OpenWays ways_from_ball() const;
  RunOrder runs_in(size_t side, int man, const RunSight& seen, RunTimes& times);
  RunSight runs_of(size_t side, const CloserSight& closer, const TeamOrders& before, bool has_ball) const;
  MarkSight marks_of(size_t side, const WalkSight& around, const ShapePlaces& homes, const TeamOrders& others_told, bool has_ball) const;
  ShapeSight look(size_t side, const TeamSheet& sheet, const TeamTuning& tuning) const;
  WalkSight look_around(size_t side, const TeamSheet& sheet, const TeamTuning& tuning) const;
  HolderSight look_at_ball(int32_t player);
  PlayerOrder dribbles(int32_t player, const HolderOrder& order);   // without the ball: how he would
  // `order`: what he wants to do with it; `kick`: his order to kick that waited at the end of the last frame, and the kind of action that it is, 0 without one.
  PlayerDecision gets_ball(int32_t player, const HolderOrder& order, const HolderOrder& kick, int32_t kick_action);
  std::array<GetBallSight::Man, 22> going_for_it() const;
  // `homes`: ShapeMemory::of_phase[0] of the frame before; `told`, `others_told`: the orders of both teams as they were then.
  void give_tasks(size_t side, const WalkSight& around, const ShapePlaces& homes, const TeamOrders& told, const TeamOrders& others_told, bool has_ball);
  int32_t send_first_man(size_t side, const MarkMemory& marks, TeamOrders& orders) const;   // whom, 0 to 21; 255: nobody

  MatchState& state_;
  const std::array<TeamSheet, 2>& sheets_;
  const TeamTuning& tuning_;
  const std::span<const PlayerTraits, 22> traits_;
  const MoveMatch match_;
  const PlayerSetting& setting_;
  const MatchBoard board_;
  const PitchView pitch_;
  const std::array<GetBallSight::Man, 22> going_for_it_;   // as the frame before left it
  std::array<TeamLines, 2> lines_;
  std::array<int32_t, 2> at_line_{};
  std::array<ShapeSight, 2> sights_;
  std::array<WalkSight, 2> walks_;
  std::array<std::optional<Defence>, 2> defences_;
};

// In which part of the pitch the ball is for a team that has not got it: 0 before the other team's midfield, 1 before the own midfield, 2 beside the penalty area, 3 between the own midfield and
// the defence, 4 behind it. `seats`: of the defending shape; `before`: the answer of the last frame. 0x140A510F0
int32_t ball_zone_of(const ShapeSight& sight, const Vec3& ball, const std::array<Seat, kShapeMen>& seats, int32_t before);

}  // namespace pes::match
