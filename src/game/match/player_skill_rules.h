// The working values of one frame of a skill move and the rules that change them, for the player_skill*.cpp files only.
// Every rule names the original function it ports; the numbers inside are the original's.
#pragma once

#include "match/clip_times.h"
#include "match/player_dribble_rules.h"
#include "match/player_skill.h"
#include "match/skill_rules.h"

namespace pes::match {

class SkillPlay {
 public:
  SkillPlay(SkillMemory& memory, DribbleMemory& last, const PlayerMovement& motion, const SkillAround& around, MatchRandom& random)
      : m(memory), d(last), p(motion), around(around), view(around.view), next(around.next), s(around.view.around), animation(s.animation), now(motion, s, motion.clip), random(random) {}

  void frame();                       // 0x1407D2630
  SkillResult result;

 private:
  SkillMemory& m;
  DribbleMemory& d;
  const PlayerMovement& p;
  const SkillAround& around;
  const SkillView& view;
  const DribbleOrder& next;
  const MoveSituation& s;
  const anim::AnimationData& animation;
  const ClipTimes now;                // of the clip that plays when the frame begins
  MatchRandom& random;

  float rate() const { return s.match.rate; }
  float body() const { return s.height / 180.0f; }
  int32_t played() const { return now.played(); }
  int32_t touch() const { return around.dribbling.touch; }  // number of the next one
  bool passes(int32_t frame) const { return comes_past(frame, around.dribbling.clip_seconds, around.dribbling.clip_speed, rate()); }  // 0x1406EC260
  int32_t clip_frames(int32_t match_frames) const { return static_cast<int32_t>(static_cast<float>(match_frames) / m.play_speed + 0.5f); }  // at his play speed
  float asked_way() const { return level_squared(p.position, next.target) == 0.0f ? p.facing : direction(p.position, next.target); }
  bool plays_ball() const { return m.has_ball || m.took_over; }
  bool ahead() const { return straight(m.column); }
  bool column_in(int32_t from, int32_t to) const { return m.column >= from && m.column <= to; }
  ReachStart from_here() const { return {p.position, p.facing, now.last_step(), body(), rate()}; }
  SkillRules rules(int32_t column) { return {m.pace, column, m.play_speed, p, view, m.draw, random}; }
  void enter(SkillStep step) { m.step_before = m.step, m.step = step; }
  void leave_for(int32_t action);

  // The movement.
  void begin();                       // 0x1407E0970
  void start(anim::Choice clip, int32_t begins, int32_t in, const Vec3& ball, float rest, float fade);
  void draw_to_ball(anim::Choice clip, int32_t in, const Vec3& ball);
  void turn_on();                     // the second part of a turn of the body
  void one_touch();                   // 0x1407D3E30
  void several_touches();             // 0x1407D29A0
  void step_over();                   // 0x1407D4D00
  bool step_again();                  // 0x1407D5810
  bool repeat();                      // 0x1407D5AE0
  bool turn_out(int32_t column, float turn);  // 0x1407D5EB0
  int32_t turned_out_row() const;     // the other half of 0x1407DBA00
  int32_t may_dribble() const { return DribbleRules(next, d, p, around.dribbling, random).can_begin(asked_way(), s.speed_class, false); }
  bool dribbles_on(int32_t reason, int32_t leave, int32_t turned, int32_t last_touch, float distance) const;
  void turn_to_ball();

  // The touches.
  struct Touch {                      // the last one, that hands him over to the dribble
    float length = 1.0f;              // times the length of the step that follows
    int32_t spread = 20;              // centimetres it may be too long
    float rise = 8.0f;
    int32_t rise_spread = 4;
  };
  KickRecord given(float way, float metres) const;  // a velocity, metres per frame
  KickRecord touch_on();              // 0x1407DFAC0
  KickRecord touch_to_next();         // 0x1407DF840, 0x1406EF970
  KickRecord flick_up();              // 0x1407DF5E0 and the touch after it
  KickRecord last_touch();            // the last of several
  std::optional<KickRecord> rolled(); // the ones that do not hand him over: with a velocity of their own
  Touch length_of_touch(float stick);
  Touch length_of_last_touch(float stick) const;
  KickRecord hand_over(const Vec3& place, float stick, float length, float rise);
};

}  // namespace pes::match
