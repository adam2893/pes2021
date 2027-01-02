// What the match keeps of the thinking of both teams from frame to frame (team_play.h). Part of the match state: plain values, no padding.
#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

#include "match/cover.h"
#include "match/delay.h"
#include "match/get_ball_memory.h"
#include "match/wait_memory.h"
#include "match/holder_mind.h"
#include "match/mark_place.h"
#include "match/player_move.h"
#include "match/match_random.h"
#include "match/numbers_at_back.h"
#include "match/press.h"
#include "match/press_helper.h"
#include "match/run_into_box.h"
#include "match/run_past.h"
#include "match/shape_team.h"
#include "match/way_plan.h"

namespace pes::match {

// Of an outfield player who decides for himself.
struct ManPlay {
  int32_t decides = false;                   // he did in the last frame; the rest counts only then
  WayPlan way;                               // the way he is on,
  Vec3 stops;                                // and stop_offset() when he last decided
  MoveOrder move;                            // his last order,
  int32_t action = 2;                        // and the kind of action he was asked for
  int32_t joined = false;                    // WalkOrder::joins
  int32_t bends = false;                     // CloserSight::Player::bends
  DelayMemory delay;                         // what he keeps for the work that he is at, or was last
  TeamPressMemory press;
  GetBallMemory gets;
  WaitMemory waits;
  RunPastMemory past;
  RunIntoBoxMemory box;
  int32_t broke_away = -100000;              // the match frame in which he last started from a stand to get free (RunOrder::breaks_away)
  float heads_to = 0;                        // direction to where he was sent, whatever his way there; his facing when he was asked for something that does not leave him on his feet (ActB +56)
};

// What counts for the men who defend, of either side.
struct DefenceCounts {
  NumbersAtBack numbers;
  int32_t ball_lies = 0;                     // for how many frames it has not moved
  std::array<int32_t, 2> ball_deep{};        // CloserSight::ball_deep
};
static_assert(sizeof(DefenceCounts) == 44 + 5 * sizeof(int32_t));

// Of the one man of a side who has the ball or goes for it, while the computer decides for him.
struct BallManPlay {
  int32_t player = kNobodyInShape;           // whose thoughts these are
  HolderMind mind;
  HolderOrder kick;                          // the order to kick that CommandMemory::waiting stands for,
  Vec3 aim;                                  // and what stays of it as it was when it came
  float direction = 0, power = 0;
};

struct TeamPlay {
  static constexpr int32_t kOwnBall = 5;     // the zone while the team itself has the ball, or nothing is known yet
  static constexpr int32_t kLongAgo = -100000;
  ShapeMemory formed;                        // its shape as it has worked it out last; its men go by that
  int32_t has_ball = false;                  // as it knew it then
  int32_t ball_zone = kOwnBall;              // ShapeSight::ball_zone
  int32_t won_at = kLongAgo;                 // the match frame in which it won the ball last
  std::array<ManPlay, kShapeMen> men;
  TeamOrders orders;                         // what it has told its men to do,
  MarkMemory marks;                          // whom they look after,
  MarkerMemories markers;                    // and where they stand for that,
  CoverMemory cover;                         // who covers the first man at the ball,
  HelperMemory helps;                        // who helps him,
  std::array<int32_t, kShapeMen> shuts_out = nobody();   // and to whom of the others each closes the way, 0 to 21; 255: to nobody
  // shortcut: one a side; when two of a side decide at once (the one who kicks and the one who is next), one for each man.
  BallManPlay at_ball;
  RunMemory runs;
  MatchRandom draws;                         // HolderSight::luck and ::percent

 private:
  static constexpr std::array<int32_t, kShapeMen> nobody() {
    std::array<int32_t, kShapeMen> none{};
    none.fill(kNobodyInShape);
    return none;
  }
};
static_assert(sizeof(ManPlay) == 5 * sizeof(int32_t) + sizeof(WayPlan) + sizeof(Vec3) + sizeof(MoveOrder) + sizeof(DelayMemory) + sizeof(TeamPressMemory) + sizeof(GetBallMemory) + sizeof(WaitMemory) + sizeof(RunPastMemory) + sizeof(RunIntoBoxMemory) + sizeof(float));
static_assert(sizeof(ShapeMemory) == sizeof(TeamShape) + sizeof(DefendingRows) + sizeof(Turnover) + 2 * sizeof(ShapePlaces));
static_assert(sizeof(TeamShape) == 5 * sizeof(ShapePlaces) + 4 * kShapeMen * sizeof(int32_t) + 6 * (4 * sizeof(float) + sizeof(int32_t)) + 2 * kShapeMen * 2 * sizeof(int32_t) + 7 * sizeof(float) + 6 * sizeof(int32_t));
static_assert(sizeof(Turnover) == 2 * kShapeMen * sizeof(float) + 2 * sizeof(int32_t));
static_assert(sizeof(TeamPlay) == sizeof(ShapeMemory) + 3 * sizeof(int32_t) + kShapeMen * sizeof(ManPlay) + sizeof(TeamOrders) + sizeof(MarkMemory) + sizeof(MarkerMemories) + sizeof(CoverMemory) + sizeof(HelperMemory) + kShapeMen * sizeof(int32_t) + sizeof(BallManPlay) + sizeof(RunMemory) + sizeof(MatchRandom));
static_assert(std::has_unique_object_representations_v<MatchRandom> && sizeof(BallManPlay) == sizeof(int32_t) + sizeof(HolderMind) + sizeof(HolderOrder) + sizeof(Vec3) + 2 * sizeof(float));

}  // namespace pes::match
