// One frame of a surprise: whether it comes to one, how he begins it, and when he can go on.
// Source: PES2021.exe 1.01.00, 0x140A0B5B0 with 0x140A0B610 (of what he takes notice), 0x1407859B0 (may begin), 0x140783860 (begins; a frame).
// fidelity: the choice as surprise_choice.h says; the rest is behavioural, compared with recorded surprises (docs/me/slice-c.md).
#pragma once

#include <optional>

#include "match/player_frame.h"
#include "match/surprise_choice.h"

namespace pes::match {

class SurpriseFrame {
 public:
  SurpriseFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  // When his present action lets go of him; takes random numbers.
  bool begins();
  void begin(std::optional<int32_t>& next);
  void play(std::optional<int32_t>& next);

 private:
  struct View;
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, s_.match.rate); }
  int32_t reaction() const;
  bool ball_kicked_by_mate() const;

  MatchState& state_;
  const PlayerOrder& order_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  MatchRandom& random_;
  BodyOrder asked_;
};

}  // namespace pes::match
