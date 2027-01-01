// One frame of a sliding tackle: he goes down for the ball, meets it or not, and gets up again, sometimes straight into his next steps.
// Source: PES2021.exe 1.01.00, the action 0x1425E1878: 0x140789A70 with 0x140788760 (begins), 0x140786C60 (on the way), 0x1407860C0 with 0x140787C00 (the touch),
// 0x140786850 (gets up), 0x140787EC0 (gives way); where and whether with the ball: 0x140973570.
// fidelity: the parts as their headers say; the frame itself only read, not compared with a running original. Not ported: slides that nobody asked for with a button.
#pragma once

#include <optional>

#include "match/body_parts.h"
#include "match/player_frame.h"
#include "match/slide_aim.h"

namespace pes::match {

constexpr int32_t kSlides = 11, kSlidesAndKeepsBall = 12;   // PlayerAction::kind
constexpr bool slides(int32_t action) { return action == kSlides || action == kSlidesAndKeepsBall; }

SlideOpponent seen_as_opponent(const MatchState& state, const MoveSituation& around, const PlayerSetting& setting, int32_t player);
// The opponent who owns the ball or, with one that is nobody's, really goes for it (is_at_ball). `work`: MoveOrder::kind of the player who looks.
int32_t opponent_at_ball(const MatchState& state, const MoveSituation& around, const PlayerSetting& setting, int32_t work);

class SlideFrame {
 public:
  SlideFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  // Before the action begins: decides where to and returns which of the two it is.
  int32_t aim();
  // He always slides when he is asked to: without a movement that brings him to the ball he takes the one that comes closest.
  void begin();
  void play(const PlayerOrder& order, std::optional<int32_t>& next);  // `next` as in TackleFrame
  bool meets_ball();               // after the pose

 private:
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, s_.match.rate); }
  bool comes_past(int32_t frame) const;
  void get_up(const PlayerOrder& order, std::optional<int32_t>& next);
  void touch_ball(BallTouch touch);

  MatchState& state_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  SlideMemory& slide_;
  BodyOrder asked_;
  bool comes_ = false;             // the touch of his clip is due in this frame
};

}  // namespace pes::match
