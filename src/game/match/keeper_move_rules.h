// The working values of one frame of a goalkeeper's movement and the rules that change them, for the keeper_move*.cpp files only.
// Every rule names the original function it ports; the numbers inside are the original's.
#pragma once

#include "match/ball_reach.h"
#include "match/keeper_move.h"
#include "match/keeper_move_tables.h"
#include "match/player_move_rules.h"

namespace pes::match {

class KeeperRules {
 public:
  KeeperRules(const MoveOrder& order, PlayerMovement& motion, const MoveSituation& situation, const KeeperView& view, KeeperMovement& memory, MatchRandom& random)
      : order(order), p(motion), s(situation), v(view), k(memory), random(random) {}

  bool applies(int32_t style, std::optional<int32_t>& speed_class);  // 0x140708750
  void frame();                                                      // 0x140714AD0
  MoveResult result;

 private:
  static constexpr int32_t kNone = anim::kNoClip;
  const MoveOrder& order;
  PlayerMovement& p;
  const MoveSituation& s;
  const KeeperView& v;
  KeeperMovement& k;
  MatchRandom& random;

  // Of this frame. Directions with "own" are seen from his front, 0 to 360.
  KeeperRows rows;
  bool upright = true;                 // style 0 to 3
  int32_t style = 0, gait = 0;         // asked for; gait 0 to 5 as in MoveOrder::speed
  Vec3 target;
  float distance = 0, target_way = 0;
  float plan_distance = 0;             // to MoveSituation::heads_for
  float goes = 0, faces = 0;           // where he is to go and to look
  float faces_own = 0, faces_side = 0, faces_off = 0;   // the same from his front: as a direction, to one side, and its size
  float way_now = 0, way_own = 0;      // of his last step
  float way_off = 0;                   // between it and `goes`
  float kmh = 0;                       // the mean of his last ten steps
  float share = 0;                     // of the speed he may have, 0 to stand
  bool may_sprint = false;
  float opponent = 100.0f;             // metres to the nearest one
  bool was_called = false;             // action 21 ended less than a second ago

  int32_t played = 0, blend_out = 0, cancel = 0, turn_ends = 0;   // of the clip that plays, in match frames; `turn_ends`: 0 without a turn
  float clip_turn = 0;
  bool stands = false, sprints = false, brakes = false, turning_back = false, slow_steps = false;   // what kind of clip it is

  int32_t direction = 0, used = 0;     // the clip looked for: see KeeperMovement
  int32_t used_first = 0;              // before the rules that only correct it
  bool between = false;                // he goes over to it through another direction or gait
  bool turns_first = false, turns_here = false, reverses = false, stops_first = false;

  int32_t next = kNone;                // the clip to start: which, how and at what second
  bool mirrored = false;
  float from = 0, latest = -1.0f;      // `latest`: seconds, below 0 any
  int32_t stepping = kNone, linked = kNone;   // what next_step and find_link proposed
  float linked_faces = 0;
  int32_t next_blend_out = 0, next_turn_ends = 0;
  float next_turn = 0;
  bool at_once = false, near = false, apart = false;
  int32_t column = 0;                  // where a stop or a braking clip was last found in the tables. The original forgets to clear it

  float rate() const { return s.match.rate; }
  int32_t second() const { return static_cast<int32_t>(rate()); }
  const anim::MotionInfo& info() const { return s.animation.info; }
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, rate()); }
  float turn_of(int32_t clip, bool swapped) const { return static_cast<float>(info().turns.at(clip).angle) * (swapped ? -1.0f : 1.0f); }
  int32_t turn_to(int32_t clip) const { return frame_of(info().turns.at(clip).to); }
  int32_t blend_out_of(int32_t clip) const { return frame_of(info().ends.at(clip).blend_out); }
  float body() const { return s.height / 180.0f; }
  float seconds_played() const;        // of the clip that plays; 0 when it is a run or none
  Vec3 last_step() const { return p.position - p.position_before; }
  float kmh_of(const Vec3& step) const { return kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate()); }
  float last_kmh() const { return kmh_of(last_step()); }
  static Vec3 heading(float way, float metres) { Vec3 v; go(v, math::wrapped_degrees(way), metres); return v; }
  Vec3 own(const Vec3& v) const { return math::turned(v, -p.facing); }
  float own(float way) const { return math::direction_degrees(own(heading(way, 1.0f))); }
  static int32_t octant(float way) { const auto i = static_cast<int32_t>((way + 22.5f) / 45.0f); return i < 8 ? i : 0; }
  bool beyond_line(float x) const { return std::fabs(x) > s.match.pitch.goal.line; }
  static bool to_back(int32_t direction) { return direction >= 3 && direction <= 5; }
  bool just_fell() const;              // out of a stagger or fall less than a second ago
  bool keeper_style() const { return style == 3 || style == 6; }

  // Kinds of clips, 0x140711D80.
  static bool idles(int32_t clip);
  bool stops(int32_t clip);
  bool slows(int32_t clip);
  bool steps_slowly(int32_t clip) const { return in(rows.going[0], clip); }
  bool runs_off(int32_t clip) const;
  bool sprints_off(int32_t clip) const;
  bool turns_back(int32_t clip) const { return std::any_of(rows.turning_back.begin(), rows.turning_back.end(), [&](const KeeperRow& row) { return in(row, clip); }); }
  static bool in(const KeeperRow& row, int32_t clip) { return std::find(row.begin(), row.end(), clip) != row.end(); }

  void begin();                        // 0x140708CF0
  void prepare();                      // 0x140712250
  void choose();                       // 0x14070AB60
  void next_step();                    // 0x14070C6F0
  int32_t gait_asked() const;
  bool limits_gait();
  void clip_of_gait(bool tight);
  void go_between();
  void judge_turn(bool tight);
  void judge_reverse(bool tight);
  bool starts_quickly();
  bool run_off();
  void turn_back();
  void turn_here();
  bool passes() const;
  void stop(bool passes);
  bool stand();
  bool find_link(bool closed);         // 0x140708FA0
  bool fits(float& fade);              // 0x14070F990
  bool find_start(bool both_sides);    // 0x1407110B0
  float fade_to_next(float kmh_now);
  void start(float fade);              // 0x14070E610
  int32_t hold_of_next();
  void name_step();
  void turn_with_clip(float fade);
  bool over();                         // the clip that plays has done its part
  void turn_body(float clip_way);
  void step_on(float clip_way);
  float turn_per_frame();
  int32_t ball_passes(const Vec3& place) const;   // 0x140A4D350
};

}  // namespace pes::match
