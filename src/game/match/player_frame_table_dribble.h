// The part of a player's frame that dribbles by the table of movements with the ball: the rules (player_table_dribble.h) see the match through this, the plain
// dribble goes over into it with what this knows, and its touches go to the solver of the ball's flight.
// fidelity: behavioural where the original looks at the posed body: whether he reaches the ball is judged from the place where the clip has the ball at its
// touch. What player_table_dribble.h leaves out comes back as `missing`.
#pragma once

#include "match/body_parts.h"
#include "match/player_frame.h"
#include "match/player_table_dribble.h"

namespace pes::match {

class TableDribbleFrame {
 public:
  // The arguments must outlive the object, except for `ball` and `view`: the order and the surroundings as the plain dribble takes them.
  TableDribbleFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting, const DribbleOrder& ball,
                    const DribbleSituation& view);
  TableDribbleFrame(const TableDribbleFrame&) = delete;
  TableDribbleFrame& operator=(const TableDribbleFrame&) = delete;

  // For a frame of the plain dribble: it may go over into this one, unless the game's file switches that off.
  const DribbleSituation& for_plain_dribble() const { return view_; }
  bool may_leave(int32_t action) const;   // that he is asked for
  // One frame. In `leaves_for`: the action that takes over; the plain dribble does so in this very frame, and then nothing of him has moved yet.
  PlayerFrame play(std::optional<int32_t>& leaves_for);
  bool meets_ball();                      // after the pose, as in SkillFrame
  PlayerFrame take_over();                // the first one, out of a skill move that has just ended

 private:
  void move(DribbleResult& r, bool leaves);
  TableSituation situation() const;
  void touch_ball(const KickRecord& planned, BallTouch touch);

  MatchState& state_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  const DribbleOrder ball_;
  const TableOrder order_;
  DribbleSituation view_;
  const TableSituation now_;
  const TableEntry entry_;
  std::optional<KickRecord> due_;         // the touch of his movement in this frame
  int32_t due_touch_ = 0, shown_as_ = 0;  // which one, and PlayerAction::kind until then
};

}  // namespace pes::match
