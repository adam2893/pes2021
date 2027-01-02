// Where to a player kicks the ball when he only wants it away: to a team mate far ahead of him, along a line, or simply where nobody stands.
// Source: PES2021.exe 1.01.00, 0x140979AC0, 0x142108630, and 0x14063CD90 for who stands in the way; 0x14097A330 for the ball that rolls into his own goal.
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (clearance_way_check.py).
#pragma once

#include "match/match_board.h"
#include "match/match_state.h"
#include "match/pitch_measures.h"

namespace pes::match {

struct ClearanceView {
  const MatchBoard& board;
  int32_t player = kNoPlayer;
  int32_t goalkeeper = kNoPlayer;   // of his side
  float attack_side = 1;
  Vec3 from;                        // where he will kick the ball
  bool has_ball = false;
  // shortcut: a task that his team's plan gives (number 4 at +0xC698 of the original's player, meaning not established) narrows it; always false until slice D brings that plan.
  bool stays_ahead = false;
};
// Degrees, not wrapped.
float clearance_way(const ClearanceView& view);
float best_clearance(const ClearanceView& view);   // the same, but -1 when no way is a good one: 0x142108630

struct OwnGoalView {
  const MatchBoard& board;
  const BallHistory::Touch& last_touch;
  const PitchMeasures& pitch;
  int32_t player = kNoPlayer;
  int32_t expected = kNoPlayer;     // NextPlay::expected
  int32_t goalkeeper = kNoPlayer;   // of his side
  float attack_side = 1;
  int32_t task = 0;                 // what he was about in the frame before
  int32_t reaction = 0;             // match frames
  bool keeper_claims = false;       // KeeperPlay::claims of his side
  bool may_use_hands = false;       // the goalkeeper of his side
};
// The ball is about to roll into his own goal, and he is the one to kick it away, without being asked. Never right after a pass of his own side.
// shortcut: his team's plan can send somebody without the ball too (its entries 60 and 109); add it with that plan (slice D).
bool saves_own_goal(const OwnGoalView& view);

}  // namespace pes::match
