// Where to a goalkeeper sends the ball that he holds: by a punt, by a throw, by a throw into space, or down to his own feet.
// Source: PES2021.exe 1.01.00, 0x1409F5260 (which of them a user's kick button means), 0x1409CE630 with 0x1409CE370 and 0x1409784D0 (punt), 0x1409D04A0 with 0x1409CF430 (throw),
// 0x1409D0E80 with 0x1409D0A20 and 0x1409CEFE0 (throw into space), 0x1409D1520 with 0x1409D1460 (drops it).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (keeper_sends_check.py), but for what HandOrder::missing tells.
// placeholder (PH-15): where to he throws the ball into space for somebody (0x140974690, as a through pass); it goes to his feet. HandOrder::missing tells it.
// shortcut: whom a user's kick means, and the free spots for a short throw past an opponent, are not here; add them with whom a user passes to.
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
  // For whom he looks when he decides for himself: how far away, and how far from the nearest opponent.
  float far_throw_least = 0, far_throw_room = 0;
  float low_punt_least = 0, low_punt_most = 0, low_punt_room = 0;
};
HandReach decode_hand_reach(std::span<const uint8_t> gk, std::span<const uint8_t> goal_kick);

// What he has decided for himself (keeper_hands.h), kept until he changes his mind. Part of the match state: no padding.
struct HandsPlan {
  int32_t next = 0;                      // his work in the next frame; 0: nothing yet
  int32_t to = kNoPlayer;
  int32_t low = false, high = false;     // a punt
};
// Who is to get the ball.
struct HandsReceiver {
  int32_t player = kNoPlayer;
  Vec3 stops;                            // stop_offset()
  bool runs = false;                     // his task is a run up the pitch
};
bool is_run(int32_t task);               // 0x1405A4790

struct HandsView {
  const MatchBoard& board;
  int32_t player = 0;
  float attack_side = 1;
  const HandReach& reach;
  bool throws_far = false, low_punts = false, high_punts = false;   // his skills
  bool told = true;                                                 // in this frame. Later a throw has only its aim left, a punt also its way and power
  int32_t throw_style = 0;                                          // of the throw that he is in the middle of (FromHands::style)
  HandsReceiver to;
  bool low = false, high = false;                                   // HandsPlan
};

// A kick button while he has the ball in his hands: 64 punt, 65 throw, 66 throw into space; other tasks stay.
int32_t task_from_hands(int32_t task);

// What he is to do with it, kept until it is done. Part of the match state: no padding.
struct HandsAsked {
  AskedKick kick;                        // its task: one of those three or 79, he drops it; 0 nothing. A punt without power is the computer's
  int32_t aimed = false, over = false;   // he has begun with it: a throw into space keeps the aim of its first frame, and whether it goes over somebody
  Vec3 aim;
};

struct HandOrder {
  std::optional<ReleaseOrder> release;   // nothing: he has to walk first
  Vec3 target, look_at;                  // where to
  int32_t pace = 0;                      // MoveOrder::speed
  bool missing = false;                  // the original would aim elsewhere
};
HandOrder send_from_hands(const HandsView& v, HandsAsked& asked);

}  // namespace pes::match
