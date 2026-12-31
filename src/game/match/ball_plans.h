// When a player looks anew where he meets the ball, and what he keeps in mind of it in between (BallPlan): after every touch but the next one of the same dribble, and otherwise every
// tenth of a second, not all players in the same frame.
// Source: PES2021.exe 1.01.00, 0x14092ED30 with 0x140928120 and 0x1406788B0; the times that the others know 0x14045E0D0 (board +149568).
// fidelity: equal to the original's functions (ball_plans_check.py) while the match runs. Not ported: restarts (phases 2 and 3, slice E),
// and a number that he draws at a touch which leaves the ball to nobody: nothing read so far uses it, and it comes from a channel of his generator that no ported decision draws from.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/ball_meeting.h"
#include "match/match_board.h"
#include "match/match_state.h"
#include "match/player_frame.h"

namespace pes::match {

struct BallPlanView {
  int32_t player = 0;
  int32_t since = 0;               // frames that its owner has had the ball, BallHistory::Run; while nobody owns it, since the last touch. 0x140A51320
  bool dribbles_on = false;        // the last touch was the next one of a dribble: by the player who made the one before, too
  bool side_has = false;           // the ball counts for his side
  bool jumped = false;             // NextPlay::jumped
  Vec3 place;
  float facing = 0;
  float rate = 54.0f;
};
bool looks_anew(const BallPlanView& v);

// What he asks when he does.
class BallLook {
 public:
  virtual ~BallLook() = default;
  virtual BallMeeting meets(int32_t pace, int32_t not_before) = 0;   // match::meets() with what the plan now says
  virtual int32_t frames_to(const Vec3& place) = 0;                  // at a sprint; 0 when no time is known
};
// Once a frame, whether he looks or not.
void renew_plan(BallPlan& plan, const BallPlanView& v, BallLook& look);
void count_down(BallPlan& plan);   // all that happens when he does not

// Frames until a player can have the ball, as the others know it: what he last found himself (`soon`), but for the owner how long he needs to where the ball will be in a quarter of a second.
constexpr float kNeverThere = 1000000.0f;
float arrival_of(const BoardPlayer& he, int32_t soon, bool owns, const BallPath& ball, float rate);
int32_t first_in_line(const MatchState& state, int32_t side);   // the first of a side,
int32_t first_at_ball(const MatchState& state, int32_t side);   // and his frames
int32_t second_at_ball(const MatchState& state, int32_t side);  // those of the one after him
// BallPlan::listed of all players. It is not renewed in every frame: in the first and third after a touch, or after the ball has got an owner, and otherwise when the distances from the ball
// are measured anew (`measured`, keep_ball_distances). 0x140457070
void list_arrivals(MatchState& state, const MoveMatch& match, const PlayerSetting& setting, bool measured);

// The order of a frame. After settle_possession() or remember_ball(): where the ball is played next, who is first there and whom everybody expects at it.
void look_ahead(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);
// Then all players decide what to do, and look anew where they meet the ball (0x140928FC0). Nobody goes by what he or another has found in the same frame: what everybody knows of everybody is
// handed out at the start of a frame.
// shortcut: what a player goes for, whom he looks after and a way that he has just begun come with the decisions (slice D), and only a goalkeeper is slow to see a touch (KeeperPlay::reaction).
void renew_plans(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);
// When all have decided, settle_side() (possession.h) says whose ball it is, and they move.

}  // namespace pes::match
