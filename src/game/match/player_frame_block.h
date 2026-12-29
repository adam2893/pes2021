// One frame of a player who throws himself into the way of a kick: whether he does, how he begins, and when he goes on in steps or moves freely again.
// Source: PES2021.exe 1.01.00, the action 0x140A08EA0 (whether), 0x14072A180 (out of which actions), 0x14072C200 with 0x14072AEC0 and 0x14072A890 (begins), 0x14072A210 with 0x140728100
// (a frame), 0x140729750 (gives way).
// fidelity: the choice as block_choice.h says; the rest is behavioural, compared with a recorded block (docs/me/slice-c.md). Not ported: a player who may not leave his movement (a mark of the
// action object that no recording sets), and what a team thinks about its reactions (a counter that is 0 in every recording).
#pragma once

#include <array>
#include <optional>

#include "match/block_choice.h"
#include "match/player_frame.h"

namespace pes::match {

class BlockFrame {
 public:
  BlockFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  bool begins();                          // when his present action lets go of him; takes random numbers
  void begin();
  void play(std::optional<int32_t>& next);
  bool may_leave() const;                 // for anything but a stagger or a fall
  int32_t end() const;                    // PlayerAction::speed_class

 private:
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, s_.match.rate); }
  int32_t touch() const { return frame_of(setting_.animation.info.touches.at(motion_.clip).frame); }
  bool awaited(const std::array<int32_t, 3>& opponents) const;
  void look(BlockSituation& situation) const;
  float dive_goes_on() const;
  bool leaves_now();                      // may turn the rest of his way into steps
  void slide_on();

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
  std::array<BlockPlayer, kPlayers> players_;
  BlockSituation situation_;
  Block chosen_;
  BodyOrder asked_;
};

}  // namespace pes::match
