// One frame of a struggle for the ball: who may begin it, what he does, how he is led, and when it ends.
// Source: PES2021.exe 1.01.00, the action 72: 0x14077A150 and 0x14077C310 (may begin), 0x1407763C0 (a frame), 0x140780E10 (led to a place), 0x140781440 (counters), 0x140776310 (the end).
// fidelity: the rules as duel_start.h and duel_run.h say; the join is behavioural. Not ported: breaking away with the ball (step 15) is reported as missing and he goes on with the ball;
// the arm on the opponent; an order to press. Not known to the port: what the others are about to do (DuelBody::asked, wants), so a duel answers another one a frame late.
#pragma once

#include <optional>

#include "match/duel_run.h"
#include "match/player_frame.h"

namespace pes::match {

// A player as his opponent in a duel sees him; `around`: of the one who acts, `order`: his.
DuelBody duel_body(const MatchState& state, const PlayerOrder& order, const MoveSituation& around, const PlayerSetting& setting, int32_t player);

class DuelFrame {
 public:
  DuelFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  bool begins(bool leaves_dodge) const;   // the situation calls for a duel, whatever he is asked for. `leaves_dodge`: he is in a dodge that lets go of him
  void begin();
  PlayerFrame play(std::optional<int32_t>& next);
  int32_t end() const;             // PlayerAction::speed_class

 private:
  DuelBody body_of(int32_t player) const { return duel_body(state_, order_, s_, setting_, player); }
  bool on_ground(int32_t player) const;
  Vec3 lead(const Vec3& place, const std::optional<DuelMove>& starts);
  void start(const DuelMove& move);
  void break_away();
  bool reaches_ball() const;
  void touch_ball(PlayerFrame& out);

  MatchState& state_;
  const PlayerOrder& order_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  DuelMemory& duel_;
  std::array<DuelBody, 11> opponents_{};   // nearest first
  size_t near_ = 0;
  DuelSituation situation_;
  BodyOrder asked_;
};

}  // namespace pes::match
