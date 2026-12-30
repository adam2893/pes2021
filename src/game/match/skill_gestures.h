// The skill moves a user asks for: gestures of the second stick and of buttons, looked for in what he has held during the last frames.
// Source: PES2021.exe 1.01.00, the think unit Feint (0x1408B5400, table 0x14260DD10), its search 0x140A5F5B0, the kinds of gestures in the tables
// 0x1434A2D70 (buttons) and 0x1434A2DC0 (a stick), circles of a stick 0x140A5F9C0 and 0x140A5CC80, who may use what 0x1408B52F0 and the table
// 0x1434A0F50. The gestures themselves come from the section feintCommand.o of constant_match, where they stand with their names; the run-time form of all
// 25 of them was compared with an image of the game.
// fidelity: see docs/me/slice-b.md, B8. Not here: kinds that no gesture of the game uses (PAD_RECORD_INDEX_BACK, PAD_PULL_INTERVAL, STICK_CLICK_INTERVAL);
// a gesture with one of them is left out by the reader and named.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "match/player_command.h"

namespace pes::match {

// What a user has held in the last frames, the newest first.
class PadHistory {
 public:
  static constexpr int32_t kFrames = 100;
  void add(const Pad& pad) {
    newest_ = (newest_ + 1) % kFrames;
    frames_[static_cast<size_t>(newest_)] = pad;
  }
  const Pad& ago(int32_t frames) const { return frames_[static_cast<size_t>((newest_ - frames + kFrames) % kFrames)]; }
  bool pressed(Pad::Button b, int32_t frames) const { return ago(frames).holds(b) && !ago(frames + 1).holds(b); }   // so many frames ago
  // In this frame and once before it, at most 13 frames ago. 0x140A5F290
  bool pressed_twice(Pad::Button b) const {
    constexpr int32_t kLongest = 13;
    if (!pressed(b, 0)) return false;
    for (int32_t ago = 1; ago <= kLongest; ++ago)
      if (pressed(b, ago)) return true;
    return false;
  }

 private:
  std::array<Pad, kFrames> frames_{};
  int32_t newest_ = 0;
};

struct SkillGesture {
  enum class Kind : int32_t { press, click, pull, press_interval, click_interval, push_pull, neutral, circle_begins, circle_left, circle_right };
  struct Step {
    int32_t stick = -1;          // 0 or 1; -1: buttons
    uint32_t buttons = 0;
    Kind kind = Kind::press;
    int32_t most_frames = 0;     // 0: as long as he likes, or, for a moment, in this very frame
    float way = 0;               // from where the player faces, for the side to the right
    float low = 0, high = 0;     // and how far beside it still counts
    float strength = 0;          // the stick is out beyond this
  };
  int32_t number = 0;
  bool both_sides = false;       // also mirrored
  std::vector<Step> steps;       // in the order of time
};
struct SkillGestures {
  std::vector<SkillGesture> list;  // the first that fits counts
  std::vector<std::string> left_out;
};
// The section feintCommand.o. `rate`: frames in a second of the match.
SkillGestures decode_skill_gestures(std::span<const uint8_t> section, float rate);

// Around the user's player in a frame.
struct SkillMoment {
  float facing = 0;
  bool left_footed = false;
  bool ball_near = false;        // the ball is his, lies still or rolls on ahead of him: step overs and moves without a touch need that
  bool stands = false;           // the slide with a rabona needs that
  bool one_stick = false;        // the user's setting: only the short commands (numbers 2 to 5 and a few others; the name is probable)
  int32_t action = 0;            // the player's
  int32_t frames_since_touch = 0;
};
// How far back the search may look, at most 100 frames.
struct SkillSearch {
  int32_t frames = 0;
  int32_t frames_steps_on = 0;   // the same for the steps on the ball: since the last one, or since he stumbled or was fouled
};
// The command for a skill move that the frames held so far make, the newest one included.
std::optional<PlayerCommand> skill_command_from(const PadHistory& held, const SkillGestures& gestures, const SkillMoment& moment, const SkillConstants& constants, SkillSearch& search);

}  // namespace pes::match
