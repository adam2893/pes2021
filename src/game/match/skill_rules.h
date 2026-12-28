// The rules behind skill_choice.h and player_skill.h, for the skill_*.cpp and player_skill*.cpp files only. Every rule names the original function it
// ports; the numbers inside are the original's.
#pragma once

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/player_move_rules.h"
#include "match/skill_choice.h"

namespace pes::match {

// Players of the game's data who have movements of their own; the numbers stand in the executable. kStrongPlayer: 0x140A641D0
inline constexpr uint32_t kStrongPlayer = 1631, kDragsBack = 40352, kDragsBackToo = 34908, kOwnElastico = 4522, kQuickTurns[] = {102618, 1630};
// Kinds of anim::PersonalTricks; the names are guesses.
enum PersonalKind : int32_t { kBallRoulette = 1, kStepOvers = 17, kLongTurn = 18, kShortTurn = 23 };

inline bool is_scissors(int32_t trick) { return (trick >= 53 && trick <= 58) || (trick >= 73 && trick <= 78); }  // step-overs (probable)
bool out_of_kick(int32_t trick);     // 0x1407DCA40: turns and fakes that may take over from the swing of a kick
bool with_long_start(int32_t trick);  // 0x1407E1410
int32_t trick_row(int32_t trick, SkillPace pace);  // table 0x1425EC290
// His front at the touch without what the clip turns him until then; not wrapped. 0x1407D7A70
float skill_touch_facing(const anim::AnimationData& animation, int32_t trick, SkillPace pace, int32_t clip, bool mirrored, float turn, float facing);

class SkillRules {
 public:
  SkillRules(const SkillOrder& order, const PlayerMovement& motion, const SkillView& view, SkillDraw& draw, MatchRandom& random)
      : o(order), p(motion), view(view), s(view.around), animation(view.around.animation), draw(draw), random(random) {}
  // For another movement of a skill move that is under way.
  SkillRules(SkillPace at, int32_t column, float speed, const PlayerMovement& motion, const SkillView& view, SkillDraw& draw, MatchRandom& random)
      : SkillRules(SkillOrder{}, motion, view, draw, random) { pace = at, this->column = column, this->speed = speed; }

  SkillDecision decide();             // 0x1407DDD10

  float play_speed(int32_t trick) const;  // 0x1407D72C0
  float ball_kmh() const;             // over the ground; 0x140A57650
  // The row of a step-over. `side`: 0 or 1, the foot. 0x1407DBA00
  int32_t scissors_row(int32_t trick, SkillPace at, size_t side) const;
  // Whether the movement meets the ball, `in` frames from now at `ball`. 0x1407DCE20
  ReachResult fits(int32_t trick, anim::Choice clip, const Vec3& ball, float facing, int32_t in) const;

 private:
  SkillOrder o;
  const PlayerMovement& p;
  const SkillView& view;
  const MoveSituation& s;
  const anim::AnimationData& animation;
  SkillDraw& draw;
  MatchRandom& random;

  float turn = 0;
  int32_t column = 9;
  SkillPace pace = SkillPace::standing;
  float speed = 1.0f;                 // of playing

  float rate() const { return s.match.rate; }
  float body() const { return s.height / 180.0f; }
  int32_t frames(float of_60, float at_speed) const { return frames_at(of_60, at_speed, rate()); }  // 0x1406E8320
  Vec3 ball_in(int32_t n) const { return s.ball.point(n).position; }
  bool owns_ball() const { return s.match.ball_owner == s.player; }  // 0x1406EC5F0
  bool has(Skill skill) const { return view.has(skill); }
  bool special() const { return view.number == kStrongPlayer || view.constants.everyone_special; }
  bool stands() const { return pace == SkillPace::standing; }
  int32_t touch_frame(int32_t clip) const { return anim::match_frames(animation.info.touches.at(clip).frame, 1.0f, rate()); }
  bool has_clip(int32_t row, int32_t col) const { return animation.choices.at(row, col).clip >= 0; }
  float facing_to(float way) const { return math::turn(p.facing, math::wrapped_degrees(way)); }
  struct Near { int32_t player = 255; float distance = 100.0f; };
  bool listed(int32_t kind) const { return animation.personal_tricks.has(view.number, kind); }  // 0x1406B3920
  Near opponent_soon(float within) const;  // the nearest one between his front and so many degrees, and how far off he is in the next frame

  // What is meant.
  SkillPace present_pace() const;     // 0x1407D9210
  void draw_combination();            // 0x1407D8E20
  int32_t special_foot(int32_t number, bool side);  // 0x1407D81A0
  int32_t trick_for();                // 0x1407D9F90
  int32_t turning_trick();            // 0x1407DA3C0
  int32_t passing_trick() const;      // 0x1407D8290
  int32_t better_trick(int32_t trick) const;  // 0x1407D9570
  bool possible(int32_t trick) const;  // 0x1407DD8D0

  // Its movement.
  int32_t row_for(int32_t trick, SkillPace at) const;  // 0x1407D8A70
  int32_t stepping_row(int32_t trick) const;  // 0x1407DC650
  SkillPace carried(int32_t trick, SkillPace at, float slack) const;  // the pace whose movement does not carry him past the ball
  void aim_movement(int32_t trick, int32_t row);  // only some directions are possible for a trick
  bool leaves_kick(int32_t trick) const;  // out of the swing of a kick he can only do it well before the touch

  // Whether it meets the ball.
  struct Skipped { int32_t least = 0, most = 0; };
  Skipped skipped_frames(int32_t trick, int32_t clip) const;  // 0x1407D7BA0
  bool ball_too_high(int32_t touch) const;  // on its way to the touch, in front of him
};

}  // namespace pes::match
