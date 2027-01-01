// How the ball flies when a goalkeeper plays it out of his hands: his punt, his throw, and when he drops it to go on with his feet.
// Source: PES2021.exe 1.01.00, 0x140816590 (punt), 0x140813C10 (throw), 0x140810650 (drops it), out of the choice for every action 0x1406E47A0, and 0x140749B00 (from the hand to the foot).
// fidelity: exact against the original functions run in the emulation oracle (port_check.py: choose_kick, play_kick), up to the last digits of places on the pitch.
#pragma once

#include "match/kick_choice.h"

namespace pes::match {

// Where his order sends the ball stands in the scene's command: the aim of its wish, the receiver, the power. The style is KickScene::from_hands.
KickRecord punt(const KickScene& scene);
KickRecord keeper_throw(const KickScene& scene);
KickRecord drops_ball(const KickScene& scene);
// In a punt the ball leaves his hand first: it reaches `foot` after so many match frames.
KickRecord from_hand_to_foot(int32_t player, const Vec3& foot, int32_t frames);

}  // namespace pes::match
