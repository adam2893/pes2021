// How a goalkeeper moves over the pitch without playing the ball: he keeps his front to the play and goes in any direction, with clips of his own.
// From what the decision asks (go there, look there, this fast) to the next body clip, the pace and the step of the frame.
// Source: PES2021.exe 1.01.00, 0x140714AD0 and what it calls; whether he moves like this: 0x140708750. Called by 0x1406B8340 in the place of the movement
// states in player_move.h.
// fidelity: exact against the original functions run in the emulation oracle, see docs/me/slice-c.md. Not here: the planting of his feet (0x1407132D0) and
// gestures of the upper body.
#pragma once

#include <functional>
#include <optional>
#include <span>

#include "formats/anim/motion_info.h"
#include "match/player_move.h"

namespace pes::match {

// What this way of moving keeps from frame to frame. Plain values, without padding.
struct KeeperMovement {
  enum Phase : int32_t { kBegins = 0, kChooses = 1, kPlays = 2 };  // a new clip may start in each frame; one has started and is kept for `hold`
  int32_t phase = kBegins;
  int32_t last_frame = 0;            // of the match, in which he moved like this,
  int32_t began = 0;                 // and in which he began to
  int32_t hold = 0;                  // frames until another clip may follow
  int32_t fits_until = 0;            // frames that count down: the way of the clip is not steered yet
  int32_t changed = -1;              // frame of the last change of clip
  int32_t waited = 0;                // frames in which he could not move like this
  float turn_goal = 0;               // the direction in which the turn of the clip ends
  float way = 0;                     // to the target when the clip started
  float kmh = 0;
  float seconds = 0, seconds_before = 0;   // at which the clips below were entered
  Vec3 drift;                        // where he goes, smoothed: a direction, shorter below 28 km/h
  int16_t clip = anim::kNoClip, clip_before = anim::kNoClip;   // kNoClip: one of another action
  int16_t direction = -1, direction_before = -1;   // of the clip's way in his own axes, 0 ahead, in steps of 45 degrees; -1 unknown
  int16_t gait = -1, gait_before = -1;             // see KeeperRows
  int16_t idle_clip = anim::kNoClip;               // drawn once
  int16_t link_kind = -1;                          // of the clip, when it is a KeeperLink
  uint8_t turns = false;             // the clip turns him: it is kept to its end
  uint8_t turned = false;            // by more than 22.5 degrees
  uint8_t linked = false;            // the clip was found as a KeeperLink
  uint8_t paced = false;             // `kmh` is what this movement made him go in the last frame
  uint8_t ahead_only = false;        // he turns into the run
  uint8_t moves = false;             // in the last frame he moved like this
  std::array<uint8_t, 2> unused{};
};
static_assert(sizeof(KeeperMovement) == 15 * 4 + 8 * 2 + 8);

// What it looks at beyond MoveSituation.
struct KeeperView {
  bool is_goalkeeper = false;        // of his team, now
  int32_t gait = 0;                  // his own, as the others see it since the last frame (gait.h)
  float rival_arrives = 0;           // match frames until the first of the other team is at the ball
  float ball_distance = 0, ball_way = 0;   // from him to the ball
  int32_t touch_flight = 0;          // +28 of the record of the last touch; 5 lets him go as fast as he can. Meaning not established
  bool touch_marked = false;         // +45 of it. Meaning not established
  bool in_play = true;               // 0 at +4520 of the match's time,
  int32_t frames_of_play = 0;        // and +4508: match frames since play began (probable)
  int32_t taker = 255;               // of the restart
  int32_t taker_action = 0;          // kind of what the taker does,
  int32_t taker_frame = 0, taker_touch = 0;   // the match frame it is at and that of its touch; 0 without one
  bool has_way = false;              // his decision has planned a way of several points: within a metre of his target he makes for its end
  bool foot_led = false;             // LimbLead leads a foot to a place
  struct Playing { int32_t clip = -1; bool mirrored = false; float seconds = 0; };
  std::span<const Playing> clips;    // that play now, the newest first
  std::function<Vec3(int32_t clip, float seconds)> step_of;   // of a clip in one frame of the match from there on, in its own axes
};

struct KeeperFrame {
  std::optional<MoveResult> result;   // empty: he moves like everybody else, call move_player
  std::optional<int32_t> speed_class; // the class of speed with which he goes over to that (MoveSituation::speed_class)
};
KeeperFrame move_keeper(const MoveOrder& order, PlayerMovement& motion, const MoveSituation& situation, const KeeperView& view, KeeperMovement& memory, MatchRandom& random);

}  // namespace pes::match
