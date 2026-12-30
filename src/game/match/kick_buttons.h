// The kick buttons of a user: how long one is held gives the power, and the command to kick goes out while it is still held and again whenever it changes,
// until the player has taken it and has kicked.
// Source: PES2021.exe 1.01.00, the think units of the kicks (tables 0x14260FC88 short pass, 0x14260FD20 long pass, 0x14260FDB8 through pass, 0x14260FB58
// shot, 0x14260FEE8 clearance) in 0x1408B35A0, 0x1408AC500 and 0x1408B3220; which of them are open to him 0x1408B08A0 and 0x1408B0160. Of a goalkeeper with the ball in
// his hands: 0x14260F0A8 drops it, 0x14260F1D8 the punt that comes by itself.
// fidelity: exact in open play against the original's units (docs/me/slice-b.md, B6). Not here: the one-two, the super cancel, and the user's settings that turn a unit into another (manual shots and passes by default).
#pragma once

#include <cstdint>
#include <span>

#include "match/action_groups.h"
#include "match/kick_motion.h"
#include "match/player_command.h"

namespace pes::match {

// Seconds to hold a button for full power. Read from the section pes15Test.o of constant_match.
struct KickGauge {
  float cross = 0, long_pass = 0, shot = 0, short_pass = 0, through_pass = 0;
};
KickGauge decode_kick_gauge(std::span<const uint8_t> section);

inline constexpr int32_t kSkillMove = 18;  // number of the action

// What the buttons have to know about the player and the ball, as they stood at the end of the last frame.
struct KickMoment {
  bool owner = false;             // of the ball
  bool may_kick = false;          // the kick buttons are open: he has the ball, or his side may get it
  float forward = 0;              // his place along the pitch, positive in the opponents' half
  bool crosses = false;           // a long pass from here is a cross (crosses_from)
  float facing = 0;
  int32_t action = 0;             // the player's, with the frame of his clip and that of its touch, 0 without one
  int32_t clip_frames = 0, touch_frame = 0;
  bool pretends = false;          // his skill move is the pretended kick
  bool waits = false;             // the command has reached him, but he cannot follow it yet
  bool other_touched = false;     // somebody else has touched the ball in the last frame
  int32_t team_touch_kind = 0;    // the last touch, when it was one of his own side (BallControl::touch_kind) and the ball is loose; else 0
  int32_t frames_since_touch = 0;
  // Of a goalkeeper: he has the ball in his hands, so he neither shoots nor clears; a stretched save shuts all kick buttons until it is over; the sprint button has
  // been pressed twice (pressed_twice), and he drops the ball; and the way to the other goal, for the punt that comes by itself.
  bool in_hands = false, stretched = false, lets_go = false;
  float attack = 0;

  bool kicks() const { return is_open_play_kick(action); }
  bool meets_ball() const { return stays(action == kSkillMove); }  // has yet to
  bool keeps_the_word() const { return stays(pretends); }
  bool has_kicked() const { return sends_ball(action) && touch_frame != 0 && clip_frames >= touch_frame; }

 private:
  // A kick button's word stays with him up to the touch; `before`: only until the frame before it.
  bool stays(bool before) const {
    if (touch_frame == 0) return action == kPunt || action == kKeeperThrow;
    return before ? touch_frame > clip_frames : (sends_ball(action) || action == kSkillMove || action == 35) && touch_frame >= clip_frames;
  }
};
// Whether a long pass from there becomes a cross: `side` 1 or -1, the end he attacks.
bool crosses_from(const Vec3& place, float side, const PitchMeasures& pitch);

// The command to kick of this frame. `none`: no kick button has anything to say, and the command is that of the sticks.
PlayerCommand kick_command_from(const Pad& pad, const KickMoment& moment, const KickGauge& gauge, float rate, KickPress& press, uint32_t buttons_before);

}  // namespace pes::match
