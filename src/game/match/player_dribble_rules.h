// The working values of one frame with the ball and the rules that change them, for the player_dribble*.cpp files only.
// Every rule names the original function it ports; the numbers inside are the original's.
#pragma once

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/player_body.h"
#include "match/player_dribble.h"
#include "match/player_move_rules.h"

namespace pes::match {

// The spin a touch gives follows from how far it turns the ball's way: the share of the most, when he plays it to a side. 0x1405C6560
float spin_share(float off, float from = 11.25f, float full = 45.0f, float until = 135.0f, float to = 168.75f);

inline constexpr float kBallAtFeet = 0.4f;  // of his height / 180 cm: higher up a step does not reach the ball

// What the rules of an action with the ball read of the player and his surroundings.
class DribbleView {
 protected:
  DribbleView(const PlayerMovement& motion, const DribbleSituation& situation) : p(motion), s(situation), animation(situation.around.animation) {}

  PlayerMovement p;                   // as this frame has changed him so far
  const DribbleSituation& s;
  const anim::AnimationData& animation;

  float rate() const { return s.around.match.rate; }
  int32_t frames(float of_60) const { return static_cast<int32_t>(rate() * of_60 / 60.0f + 0.5f); }  // 0x141E532E0
  int32_t played() const { return s.around.clip_frames; }
  int32_t clip_frames(int32_t of_60, float speed = 1.0f) const;  // 0x1406E8320
  int32_t frame_of(int32_t of_30, float speed = 1.0f) const;     // 0x1406B03D0
  Vec3 ball_in(int32_t match_frames) const { return s.around.ball.point(match_frames).position; }
  float ball_kmh() const;             // 0x140A57650
  float ball_rise_kmh() const { return kmh_from(s.around.ball.step(1, rate()).y, rate()); }
  float ball_way() const;             // 0x140A57710
  float ball_height() const { return s.around.height / 180.0f * kBallAtFeet; }
  float body() const { return s.around.height / 180.0f; }
  Vec3 from_body(const Vec3& place) const { return math::turned(place - p.position, p.facing * -1.0f); }
  Vec3 last_step() const { return p.position - p.position_before; }
  float ahead_kmh() const;            // of the last frames, in his direction
  int32_t opponent(float metres, float from, float to) const { return nearest_opponent(s.around, p.facing, metres, from, to); }
  static float ability_share(float ability, float most = 100.0f);
  float highest_pace() const;         // 0x1406E7C30
  float side_of_steps() const;        // from his front to the way he moves
  float last_kmh_ahead() const;       // of the last frame
  bool body_low(int32_t part) const;  // his head is not higher than this entry of 0x142648668
  int32_t touch_frame(int32_t clip, int32_t touch = 0, float speed = 1.0f) const;  // match frames
  int32_t blend_out(int32_t clip, float speed = 1.0f) const;
  int32_t turn_from(int32_t clip) const;
  int32_t turn_to(int32_t clip) const;
  float turn_angle(int32_t clip, bool mirrored) const;
  bool passes(int32_t frame) const;   // 0x1406EC260
  int32_t last_foot() const;          // 0 to 3, as MoveRules
  float play_speed(uint8_t ability, int32_t pace, bool wide = false) const;  // 0x1407B4A60
  int32_t reach_from(const anim::Touch& touch) const { return touch.reach_from != 0 ? frame_of(touch.reach_from) : frames(12); }  // from then on his foot goes to the ball
  int32_t last_change(int32_t pace, int32_t turn_class) const;   // 0x1407F9FC0
  bool touch_meets() const;           // a touch in this frame counts: the ball is not still on its way from another one
};

class DribbleRules : DribbleView {
 public:
  DribbleRules(const DribbleOrder& order, DribbleMemory& memory, const PlayerMovement& motion, const DribbleSituation& situation, MatchRandom& random)
      : DribbleView(motion, situation), order(order), d(memory), random(random) {}

  void frame();                       // 0x1407B37D0
  DribbleResult result;

  // Whether he could begin to dribble now, towards `aim`, out of an action he leaves at this class of speed: 0 when he can, else the reason. 0x1407BA840
  int32_t can_begin(float aim, int32_t speed_class, bool traps) const;
  bool ball_comes_to_him() const;     // 0x1406EBF90

  // What a touch does to the ball.
  struct BallTouch {
    int32_t level = 0;                // 0 to 2 as a pace: the step it is meant for
    float from = 0;                   // the ball's way seen from the step
    float length = 0;                 // times the length of that step
    float rise = 0;
    float way = 0;
    bool lifted = false, stops = false;
  };
  // The touch with which another action hands him over to the dribble. Reads of the memory: touch_place, play_speed, asked_way, way_before_step, turn_class.
  KickRecord touch_for(const BallTouch& touch) { return kick_to(touch), *result.kick; }

 private:
  const DribbleOrder& order;
  DribbleMemory& d;
  MatchRandom& random;

  // What the rules of all steps start from (0x1407A4D30).
  struct Wish {
    int32_t pace = 0;                 // as DribbleMemory::pace
    float way = 0, asked_way = 0;     // the second one before it was cut
    float from = 0;                   // the way he counts turns from
    Vec3 ball;                        // where it is when a step from now would touch it
    float turn = 0;
    int32_t turn_class = 9;
    int32_t looks = 0;
    Vec3 look_at;
    bool shields = false, stops = false, stops_at_first = false, faces = false, small_turns = false, next_26 = false, long_touch = false;
  };
  Wish w;

  // A step that is looked at: where its clip begins and where the ball is touched.
  struct Plan {
    int32_t clip = 0;
    int32_t start = 0;                // match frame of the clip it begins with
    int32_t frames = 0;               // until the touch
    Vec3 ball;
    Vec3 place;                       // where he stands then
    float way = 0;                    // his direction then
    float play_speed = 1.0f, kmh = 0;
    bool mirrored = false, reaches = false, steady = false;
  };
  struct ClipSet {                    // where a step's clip is taken from
    int32_t row = 0;
    DribbleSeries series = DribbleSeries::normal;
    bool swapped = false;
    int32_t pace = 0;                 // of the step
  };

  // Surroundings.
  std::optional<Vec3> glide_extra() const {   // also of the way of a step that was begun and is replaced in the same frame
    if (result.glide && result.glide->frames > 1) return start_glide(*result.glide, p.position).extra;
    return result.glide || result.ends_glide ? std::nullopt : s.glide_extra;
  }
  bool gliding() const { return result.glide || (s.glide_extra && !result.ends_glide); }   // 0x141EB3320; a way ordered earlier in the same frame counts
  float present_pace() const { return s.pace < 0.0f ? s.pace : result.pace.value_or(s.pace); }   // a rule before this one may have changed it
  int32_t pace_asked() const { return order.speed >= 0.71f ? 2 : order.speed >= 0.55f ? 1 : 0; }
  anim::Choice choice(int32_t row, int32_t column) const { return animation.choices.at(row, column); }

  // Angles.
  float cut_turn(float turn) const;                              // 0x1407B3CB0
  float rest_of_turn(int32_t clip, bool mirrored, float turn, bool any_side) const;  // 0x1406E8390
  float way_of_step(int32_t clip, bool mirrored, int32_t turn_class, float turn, float from, bool any_side) const;  // 0x1407B3F30
  static bool settled(DribbleSeries v) { return series_is(v, {1, 2, 7, 11, 12}); }  // out of standing: the clip's own way counts
  static bool series_is(DribbleSeries v, std::initializer_list<int32_t> list) { return one_of(static_cast<int32_t>(v), list); }

  int32_t frames_to_touch(float speed, int32_t start_of_60, int32_t clip) const;  // 0x1407B6080

  void judge_pace();                  // 0x1407B6D80
  void prepare();                     // 0x1407A4D30
  void set_turn(float turn);
  bool ball_gets_high();              // 0x1407B71D0
  bool takes_high_ball();             // such a ball with a trap: leaves this action when there is one for it. 0x1407B3470
  bool too_high(const Vec3& ball) const;  // when he would touch it, or already now and at his body
  bool may_turn_little(float turn) const;  // 0x1407BB140
  bool turns_freely() const;          // 0x1407BB030

  int32_t earliest_start() const;     // 0x1407B5FF0: 60ths of a second that a first step leaves out at most

  // Clips.
  enum class Foot { natural, near_ball, free };                   // how the foot of a step is chosen
  bool swapped_for(int32_t turn_class, const Vec3& ball, Foot by) const;  // 0x1407B6470
  bool runs_at_opponent(int32_t pace, int32_t turn_class) const { return pace == 2 && ahead_of_opponent(turn_class); }
  bool ahead_of_opponent(int32_t turn_class) const;               // 0x1407B9030
  bool shields_from_opponent(int32_t pace, int32_t turn_class, bool same_side) const;  // 0x1407B6FD0
  int32_t speeding_row(int32_t from, bool swapped, int32_t turn_class, float turn, bool from_side, bool at_opponent) const;  // 0x1407B4810
  int32_t running_row(int32_t pace, bool swapped, int32_t turn_class, float turn, bool dodges) const;                         // 0x1407B5AE0
  int32_t touching_row(int32_t pace, bool swapped, int32_t touches, int32_t turn_class, float turn) const;                    // 0x1407B5200
  int32_t starting_row(int32_t pace, bool swapped, float turn, const Vec3& ball, bool long_touch) const;                      // 0x1407B4C50
  ClipSet next_set(int32_t pace, float turn, bool same_side, std::optional<bool> swapped) const;                             // 0x1407BB560
  ClipSet changed_set(int32_t pace, float turn, bool other_side) const;                                                      // 0x1407BB950
  std::optional<int32_t> beside_opponent(bool swapped) const;     // degrees to an opponent within 1.25 m on the side of the foot

  // Steps.
  // 0x1407B96A0: 0 when it reaches, else the reason. Out of a trap he may speed up more.
  int32_t judge(Plan& plan, DribbleSeries series, int32_t turn_class, int32_t pace, bool changes, bool traps = false) const;
  void begin(const Plan& plan, float way, int32_t turn_class, float turn, float from, int32_t pace, bool any_side, bool swapped);  // 0x1407C2AE0
  float keep_step(const Plan& plan, float way, int32_t turn_class, float turn, float from, int32_t pace, bool any_side, bool swapped);
  void finish_step(const Plan& plan, float facing, float seconds, bool across_way, float fade, float least);
  bool new_step(bool stay, bool enters = false);  // 0x1407AD150
  void begin_step(const ClipSet& set, const Plan& plan);  // 0x1407BF3F0
  bool other_start(const ClipSet& set, int32_t reason, int32_t start, Plan& plan);  // 0x1407ADFD0
  bool in_the_way(int32_t frames, int32_t turn_class, float turn, int32_t pace) const;  // 0x1407B7AA0
  bool reachable() const;             // 0x1407BA780
  void stepping();                    // 0x1407B05F0
  int32_t earliest_leave() const;
  void turn_with_clip(int32_t touch, int32_t from, int32_t to, float angle);
  void touch_ball();                  // 0x1407A6F30

  float touch_length(int32_t pace, float at_best) const;
  int32_t touch_spread(int32_t at_best) const;
  float running_length(int32_t level, bool room, bool turns) const;
  bool opponent_at_feet() const;
  void kick_ahead();
  void kick_to(const BallTouch& touch);
  void kick_to_second_touch();
  void kick_to_stop();
  bool wants_new_step() const;        // 0x1407B8AA0
  void exchange_clip(int32_t touch);
  bool change_step();                 // 0x1407AA4E0
  bool may_change(int32_t last, int32_t turn_class, int32_t pace) const;             // 0x1407B8BB0
  int32_t first_exit() const {        // 0x1406AF8E0; 0 without one
    const auto cancels = animation.info.cancels.of(p.clip);
    return cancels.empty() ? 0 : frame_of(cancels.front().frame);
  }
  bool find_other_start(Plan& plan, DribbleSeries series, int32_t turn_class, int32_t pace, int32_t reason) const;  // 0x1407B3F90

  // Answers to an opponent or a change of mind (player_dribble_opponent.cpp).
  bool check_step(int32_t turn_class, bool free, bool halts);
  bool still_runs(float least) const;  // forwards, at so many km/h or, when he turns back, 11
  void checking();
  void slow_checking();
  bool step_after_check(bool slow);
  bool opponent_to_pass(int32_t turn_class) const;
  bool cut_past_opponent();
  bool opponent_at_side() const;
  bool step_close();
  bool step_across();
  int32_t draw_own_touch();
  bool take_on();

  // Turns on the spot (player_dribble_turns.cpp).
  bool pressed_from_behind() const;
  int32_t stopping_row() const;
  std::optional<int32_t> start_for_low_ball(int32_t clip) const;
  void begin_turn(anim::Choice clip, int32_t start_at, float way, int32_t turn_class, float turn);
  bool stop_coming_ball();
  bool turn_to_point(bool rolls, bool whole);
  void turning_to_point();
  void stopping_turn();
  bool wait_for_opponent(float distance, float ball_speed);

  // Without a step: he stands, runs after the ball or stops it.
  void begin_dribble();               // 0x1407B68B0
  void wait(bool stay);               // 0x1407ABBF0
  void end_wait();                    // 0x1407ACD70
  void end_reception();               // 0x1407A8790
  void go_on_from_reception();        // 0x1407AF9B0
  void stand();                       // 0x1407C18B0
  void start_stepping(bool stay);     // 0x1407A8F60
  void turn_after();                  // 0x1407A9EC0
  int32_t nearest_column(int32_t row, float side) const { return match::nearest_column(animation.choices, row, side); }
  void turn_to_ball(float side, float distance, float play_speed);
  float running_pace(int32_t asked) const;  // 0x1407B6140
  void run_after();                   // 0x1407BEC50
  void lead_feet(const Plan& plan, float facing);                     // the end of 0x1407C2AE0 and 0x1407C3690
  float run_fade(float fade) const { return slow_fade(p, s.around, s.frames_since, fade); }
  bool catch_up(bool any_way);        // 0x1407C1F40
  void catching_up();                 // 0x1407A5CC0
  bool held_back();  // whether he stumbles over it
  void running_after();               // 0x1407ACED0
  void closing_in();                  // 0x1407B2450
  void near_ball(bool low);           // 0x1407A68D0
  bool ball_is_close(float distance, float limit, float ball_kmh);  // 0x1407A43A0
  void steer_after_ball();            // 0x1407A3A30
  void stop(bool stay);               // 0x1407B6B50
  bool stop_step(bool only_try);      // 0x1407A7E40
  // Whether the dribble by the table takes over now; `missing` where that is switched off. 0x1407C44A0
  bool go_over_to_table(bool also_slow);
  bool runs_too_fast_to_shield() const;  // 0x1407B8240: at that speed he shields the ball only while he goes about straight on or back
  void show_run();
  void judge_run();                   // 0x1407C5010
  void look_as_asked() { d.looks = static_cast<int8_t>(w.looks), d.look_at = w.look_at; }

  void enter(DribbleStep step) { d.step_before = d.step, d.step = step; }
  bool step_is(std::initializer_list<int32_t> list) const { return one_of(static_cast<int32_t>(d.step), list); }
  void start(const ClipStart& clip);  // a clip begins; the rest of this frame already sees it
  void face(float way) { result.facing = p.facing = way, p.spins = true; }  // 0x141EB56D0: a turn of one frame
  // Also of a turn asked for a moment before: his body then stays as it was, and only the rest of this frame's rules see him turned.
  void end_spin() { result.ends_spin = true, result.spin.reset(), result.facing.reset(), p.spins = false; }
  // 0x141AF5100. Only a run that is playing takes it: one that begins in this frame keeps the pace it begins with.
  void change_pace(float pace) {
    if (s.around.playing_pace >= 0.0f && !(result.clip && result.clip->run_set != RunSet::none)) result.pace = pace;
  }
  float nearest_distance() const;     // to the nearest opponent, 0 without one; 0x1406E7AF0
  void missing() { result.missing = true; }

  bool looked_for_trap = false;       // in this frame
};

}  // namespace pes::match
