// Where to a goalkeeper sends the ball that he holds: by a punt, by a throw, by a throw into space, or down to his own feet.
// Source: PES2021.exe 1.01.00, 0x1409F5260 (which of them a user's kick button means), 0x1409CE630 with 0x1409CE370 and 0x1409784D0 (punt), 0x1409D04A0 with 0x1409CF430 (throw),
// 0x1409D0E80 with 0x1409D0A20 and 0x1409CEFE0 (throw into space), 0x1409D1520 with 0x1409D1460 (drops it).
// fidelity: exact without a receiver against the original functions run in the emulation oracle, with made-up situations (keeper_sends_check.py).
// shortcut: receivers, the mate whom the side's plan names, and the free spots for a short throw past an opponent are not here; add them with whom a player passes to (slice D).
#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "match/kick_order.h"
#include "match/match_board.h"
#include "match/player_command.h"

namespace pes::match {

// Metres, from the sections gk.o and goalKick.o of the game's constant_player.bin.
struct HandReach {
  float punt_least = 0, punt_more = 0;                              // with no power, and what full power adds
  float throw_least = 0, throw_most = 0, throw_most_far = 0;        // the last one: who has the skill of throwing far
};
HandReach decode_hand_reach(std::span<const uint8_t> gk, std::span<const uint8_t> goal_kick);

struct HandsView {
  const MatchBoard& board;
  int32_t player = 0;
  float attack_side = 1;
  const HandReach& reach;
  bool throws_far = false, low_punts = false, high_punts = false;   // his skills
  bool told = true;                                                 // in this frame. Later a throw has only its aim left, a punt also its way and power
  int32_t throw_style = 0;                                          // of the throw that he is in the middle of (FromHands::style)
};

// A kick button while he has the ball in his hands: 64 punt, 65 throw, 66 throw into space; other tasks stay.
int32_t task_from_hands(int32_t task);

// What he is to do with it, kept until it is done. Part of the match state: no padding.
struct HandsAsked {
  AskedKick kick;                        // its task: one of those three or 79, he drops it; 0 nothing. A punt without power is the computer's
  int32_t aimed = false, over = false;   // a throw into space keeps the aim of its first frame, and whether it goes over somebody
  Vec3 aim;
};

struct HandOrder {
  std::optional<ReleaseOrder> release;   // nothing: he has to walk first
  Vec3 target, look_at;                  // where to
  int32_t pace = 0;                      // MoveOrder::speed
  bool missing = false;                  // the original would look for a free spot beside the opponent
};
HandOrder send_from_hands(const HandsView& v, HandsAsked& asked);

}  // namespace pes::match
