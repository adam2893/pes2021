// One frame of a player who staggers or falls because another one ran into him, until he is on his feet again.
// Source: PES2021.exe 1.01.00, the actions 0x1425DF138 and 0x1425DF250: 0x14072C7A0 with 0x14072F3B0 (begin), 0x14072EA00 (runs), 0x1406DE380 (goes on), 0x14072C5C0.
// Not ported: injuries and the kick of a fallen player (reactions 87 and 80), how the height of the body
// comes down after a jump.
#pragma once

#include <optional>

#include "match/player_frame.h"

namespace pes::match {

constexpr bool staggers_or_falls(int32_t action) { return action == 16 || action == 17; }

// PlayerAction::speed_class by his speed straight ahead. 0x14081E340
int32_t speed_class_ahead(const PlayerMovement& motion, float rate);

class StaggerFrame {
 public:
  StaggerFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  bool may_begin(bool falls) const;   // out of his present action
  bool gives_way_to(int32_t action) const;   // that he is asked for
  void begin(const StaggerSituation& hit);
  // `next`: the action that takes over.
  void play(const PlayerOrder& order, std::optional<int32_t>& next);
  int32_t end() const;                // PlayerAction::speed_class

 private:
  bool ended() const;
  bool may_leave(const PlayerOrder& order) const;
  bool rises_into_steps(const PlayerOrder& order) const;
  void get_up(const PlayerOrder& order);

  MatchState& state_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  const ContactMemory& contact_;
  BodyOrder asked_;
};

}  // namespace pes::match
