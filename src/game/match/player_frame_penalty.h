// The frames of a player who takes a penalty: he waits, runs up, strikes, and goes on when the movement lets him.
// Source: PES2021.exe 1.01.00, action 53 (PenaltyKickLoop, 0x140782770) and action 54 (PenaltyKick, 0x1407826F0 with 0x140783700, 0x140782E00 and 0x140782B10).
// fidelity: the choice of movements as penalty_kick.h says; the rest is behavioural, compared with a recorded penalty (docs/me/slice-c.md). Not ported: his gesture afterwards (action 81).
#pragma once

#include <optional>

#include "match/penalty_kick.h"
#include "match/player_frame_kick.h"

namespace pes::match {

inline PenaltyTaker taker_of(const PlayerTraits& traits) { return {traits.number, traits.penalty_style, traits.with_ball.left_footed != 0}; }
constexpr bool takes_penalty(int32_t action) { return action == kWaitsAtPenalty || action == kPenalty; }

class PenaltyFrame {
 public:
  // `kick`: his part that meets the ball. All arguments must outlive the object.
  PenaltyFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting, KickFrame& kick);

  // The ball is played only by somebody who has waited for it.
  bool begins(const KickOrder& order) const { return order.action == kPenalty && action_.kind == kWaitsAtPenalty; }
  void takes_order(const KickOrder& order);
  // `next`: the action that takes over.
  void play(int32_t work, std::optional<int32_t>& next);
  bool meets_ball() { return kick_.meets_penalty(comes_); }   // after the pose

 private:
  void begins_movement(int32_t clip, bool mirrored, float fade);
  void wait(std::optional<int32_t>& next);
  bool strike();        // from his run-up; false: the ball is out of reach of the movement
  bool run_up(std::optional<int32_t>& next);
  bool follow_through(int32_t work, std::optional<int32_t>& next);
  bool meets_now(int32_t touch) const;

  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  KickFrame& kick_;
  BodyOrder asked_;
  bool comes_ = false;   // his movement has its touch in this frame
};

}  // namespace pes::match
