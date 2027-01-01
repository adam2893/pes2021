// One frame of a standing tackle: he goes for the ball of an opponent, meets it or misses it, and finds back into his steps.
// Source: PES2021.exe 1.01.00, the action 0x1425E1A48: 0x14078D2C0 with 0x140791A10, 0x140791590 and 0x140791260 (begins), 0x14078CE90 (on the way), 0x14078C820 (after the
// touch), 0x140790160 (gives way), 0x14078C710; whom he goes for: 0x1407916D0; the touch: 0x1406EDCE0.
// fidelity: the parts as their headers say. Not ported: a leg that meets the ball or the opponent by itself, before or after the touch of the clip.
#pragma once

#include <array>
#include <optional>

#include "match/body_parts.h"
#include "match/player_frame.h"
#include "match/tackle_choice.h"

namespace pes::match {

constexpr int32_t kTackles = 13;   // PlayerAction::kind

// Another player, or himself, as the rules of tackles and duels see him.
TackleBody tackle_body(const MatchState& state, const MoveSituation& around, const PlayerSetting& setting, int32_t player);

// Nearest to the ball first; 255 for each one missing.
std::array<int32_t, 3> nearest_opponents_to_ball(const MoveSituation& around);

class TackleFrame {
 public:
  TackleFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  // Nobody has told him to, but the ball is within his reach (self_tackle.h). `lets_go`: his present action does.
  bool begins_by_himself(bool lets_go);
  // He always tackles when he is asked to: without a movement that brings him to the ball he misses it.
  void begin();
  // `next`: the action that takes over in the next frame. Nothing else that he is asked for does; only a stagger or a fall ends it earlier.
  void play(std::optional<int32_t>& next);
  bool meets_ball();               // after the pose: whether he gets at it, and what comes of it
  int32_t end() const;             // PlayerAction::speed_class

 private:
  int32_t opponent() const;
  TackleBody body_of(int32_t player) const { return tackle_body(state_, s_, setting_, player); }
  TackleSituation situation() const;
  Tackle choose() const;
  int32_t touch() const { return frame_of(setting_.animation.info.touches.at(motion_.clip).frame); }
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, s_.match.rate); }
  bool comes_past(int32_t frame) const;
  bool leaves_now() const;
  bool ran_into_nobody() const;    // and the movement was made for that
  bool go_on_the_way();
  void pull_up();
  void touch_ball(BallTouch touch);

  MatchState& state_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  TackleMemory& tackle_;
  const ContactMemory& contact_;
  BodyOrder asked_;
  bool comes_ = false;             // the touch of his clip is due in this frame
  std::optional<Tackle> chosen_;   // by himself
};

}  // namespace pes::match
