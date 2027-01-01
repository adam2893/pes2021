// The working values of one frame of a dribble out of the table and the rules that change them, for the *table_dribble*.cpp files only.
// Every rule names the original function it ports; the numbers inside are the original's.
#pragma once

#include <array>
#include <optional>

#include "match/player_dribble_rules.h"
#include "match/player_table_dribble.h"

namespace pes::match {

float stance_angle(TableStance stance);          // 0x14081E460
TableStance stance_for(float turn);              // 0x14081E2F0
TableStance mirrored_stance(TableStance stance);      // 0x14081FC00
// The side of a row: 18 of 22.5 degrees, 8 and 9 both straight on. Not the borders of turn_class(). 0x14081E270
int32_t sector_for(float turn);
inline bool backwards(TableStance v) { return std::fabs(stance_angle(v)) >= 150.0f; }  // 0x1407FD520
inline bool along(TableStance v) { return std::fabs(stance_angle(v)) <= 5.0f; }        // 0x1407FBA60
inline bool other_side(TableStance a, TableStance b) { return (a < 8) != (b < 8); }
inline bool starts(int32_t pace) { return pace == anim::DribbleClip::starts || pace == anim::DribbleClip::starts_sprint; }
inline bool stops(int32_t pace) { return pace == anim::DribbleClip::stops || pace == anim::DribbleClip::stops_sprint; }
inline bool into_sprint(int32_t pace) { return one_of(pace, {anim::DribbleClip::starts_sprint, anim::DribbleClip::into_sprint, anim::DribbleClip::sprints_on}); }  // 0x1407FCFA0
float ways_of_late_share(float turns);      // the end of 0x1407F4EA0
bool plays_with_sole(int32_t clip);         // 0x14081ED30
bool reaches_far(int32_t clip);             // 0x14081F3B0
bool plays_behind_leg(int32_t clip);        // 0x14081EC60, 0x14081ED20
inline float apart(float a, float b) { return std::fabs(turn_between(a, b)); }
Vec3 step_along(float way);                 // one metre
Vec3 part_along(const Vec3& v, float way);  // of `v` in this direction. 0x140A8F990 after 0x140A8F7C0

class TableRules : protected DribbleView {
 public:
  TableRules(const TableWish& wish, TableDribbleMemory& memory, const PlayerMovement& motion, const TableSituation& situation)
      : DribbleView(motion, situation.dribble), w(wish), m(memory), t(situation) {}

  // The rows that fit, best first, as places in anim::DribbleClips::all(). `mirrored`: of the last group that was looked at, for all of them.
  struct RowList {
    std::array<int32_t, 100> rows{};
    int32_t count = 0;
    int32_t groups = 0, most_groups = 4;    // ones that gave no row do not count
    bool mirrored = false, second = false;
  };
  RowList first{}, second{.most_groups = 1, .second = true};

  enum class Foot : int32_t { any, one, other };
  // The rows for a movement from one stance into another, in both lists; how many. `faces_after`: degrees between the way he wants to go and where he wants to
  // look. `left`: match frames until he has to play the ball, below 0 without such a limit. 0x140806F00
  int32_t find_rows(TableStance from, TableStance to, int32_t sector, float faces_after, Foot foot, int32_t left);

  struct Stances {
    TableStance from = 0, to = 0;
    bool aside = false;        // `to` is across only because of where he wants to look
  };
  Stances stances() const;     // 0x1407FA2C0

  struct Found {
    bool found = false;        // a row, now in the memory; or TableDribbleMemory::goes_along
    bool rows = false;         // there were rows that fit, whether he can reach their touches or not
    bool ends_ahead = false;   // the number of the row says that he then looks along his way
    int32_t reason = 0;        // why the row that told most did not do: ReachResult::reason, 8 for a ball too high
    int32_t shown_as() const { return rows ? ends_ahead ? 4 : 5 : 2; }   // TableDribbleMemory::shown_as until its clip begins
  };
  // The first match frame in which the present clip may be left: for a way of about the last one's not before it is over. `way` below 0: any. 0x1407F9BC0
  int32_t earliest_leave(float way) const;

  // Looks for a row and keeps the plan of its clip in the memory. `goes_on`: while such a dribble is under way and its clip may still go on. `left` as for
  // find_rows. 0x1407FD110
  Found look(bool goes_on, int32_t left);

 private:
  Found search(bool goes_on, int32_t left);  // 0x140802B60
  TableWish w;
  TableDribbleMemory& m;
  const TableSituation& t;

  // What one search works with.
  struct Search {
    bool goes_on = false, owns = false;
    int32_t left = -1;
    TableStance from = 0, to = 0;         // asked for
    bool aside = false;                   // Stances::aside
    bool way_cut = false;
    int32_t sector = 9;
    float way = 0;                        // on the pitch, of the sector of the list in work
    float kmh = 0, ball_kmh = 0, ball_way = 0, step_way = 0;
    float off_way = 0, off_step = 0;      // from his front to the way he wants to go, and to the way of his last step
    float off_stance = 0;                 // from the way he goes by his stance to the way he wants to go
    Vec3 ball_14;                         // the ball in 14/60 s
    bool just_touched = false;            // by him in the last 0.2 s
    // For the rows.
    float play_speed = 1.0f;
    float control = 0;                    // the ability, 0 to 1
    float slow = 0, unhurried = 0;        // 1 below 4 and 8.8 km/h, 0 from 8 and 15.4 on
    float body_ahead = 0;                 // more speed allowed, km/h, for a foot or head ahead of the trunk
    float off_line = 0;                   // -1 to 1: the ball lies beside the way he wants to go, and to which side he may move less
    float fresh = 1.0f;                   // 0 when he has turned the ball about too often of late
    int32_t turning = 0;                  // -1, 1: moves less to that side
    int32_t telling = 3;                  // side_of_miss() that is remembered first
    bool along = true;                    // BallReach::along_way
    bool turns_back = false, crosses = false, new_way = false, feints = false, near = false, clip_ends = false;
    int32_t failures = 0, reason = 0;
    bool missed_facing = false;           // a row that keeps his facing did not do
  };
  struct Bend { float faster = 0, backwards = 0, slower = 0, sideways = 0, sideways_slower = 0, play_speed = 1.0f; };
  enum class Second { no, yes, goes_along };
  TableStance across() const;                                             // 0x1407F9DB0
  bool cut_way(const Stances& n, Search& k);
  Search begin_search(bool goes_on, int32_t left);
  Foot foot_for(const Search& k) const;
  void judge_rows(Search& k) const;
  Bend bend_for(const anim::DribbleClip& row, const Search& k) const;
  int32_t later_for(const anim::DribbleClip& row, float turn, const Search& k) const;
  int32_t side_of_miss(float way, int32_t reason) const;                  // 0x1407FA150
  bool leaves_early(TableStance from, TableStance to) const;              // 0x1407FBA90
  bool try_row(int32_t index, bool mirrored_list, Search& k);
  void take(int32_t index, bool mirrored_list, const Search& k);
  Second second_list(const Search& k) const;

  struct RowKey {
    TableStance from = 0, to = 0;              // of the group
    TableStance asked_from = 0, asked_to = 0;  // before a rule replaced them
    int32_t sector = 9;
    bool any_end = false;                 // he need not face what he wants to at the end
    bool far = false;                     // of the second list: also clips that reach far
    Foot foot = Foot::any;
    int32_t left = -1;
  };
  // What the filter finds out once for all rows of a key.
  struct Filter {
    RowKey key;
    float way = 0;                        // of the sector, on the pitch
    bool mirrored = false;
    float turn_of_way = 0;                // from the way he goes by his stance to the way he wants
    float off_ball = 0;                   // from the ball's way to the way he wants
    bool backwards_now = false, backwards_after = false, may_start = false, may_go_over = false;  // the last two: rows out of standing count
    bool keeps_way = false;               // he goes on with the ball the way it goes
    bool against_ball = false, moves_ahead = false, other_end = false, far = false, feints = false;
    float kmh = 0, ball_kmh = 0;
    float ball_way = 0, to_line = 0;
    float nearest_ball = -1.0f;           // the least ball_ahead of the rows, for those that go on with the ball
  };
  struct Scored { int32_t row = -1; float score = 100000.0f; };

  float kmh() const { return kmh_from(std::sqrt(last_step().z * last_step().z + last_step().x * last_step().x), rate()); }
  float ball_kmh_now() const { return kmh_from(level(ball_in(1), ball_in(0)), rate()); }
  bool has_ball() const { return s.around.match.ball_owner == s.around.player; }
  bool in_action() const { return t.in_action; }
  bool in_other(int32_t action) const { return !t.in_action && t.other_action == action; }
  int32_t played() const { return t.played; }
  bool plays_step_2() const { return in_action() && m.step == TableStep::following; }
  float share_played() const { return static_cast<float>(played()) / static_cast<float>(blend_out(p.clip)); }  // 0x1407F9B40
  bool clip_over() const { return played() >= blend_out(p.clip); }                                            // 0x1407FB010
  bool near_ball(float off_ball) const;                                                                       // 0x1407FB470
  int32_t add_rows(RowList& list, const RowKey& key);                                                         // 0x140808790
  Filter filter_for(const RowKey& key, float way, bool mirrored) const;
  std::optional<float> score(Filter& f, const anim::DribbleClip& row, bool same_stance) const;
  float facing_for(const anim::DribbleClip& row, bool mirrored, float turn, float way) const;  // 0x1407FAF00
};

// One frame of such a dribble, or its begin out of another action.
class TableDribble : protected DribbleView {
 public:
  TableDribble(const TableOrder& order, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation)
      : DribbleView(motion, situation.dribble), o(order), m(memory), d(dribble), t(situation) {}

  void frame();                       // 0x1407F7030
  bool begin(const TableBegin& how);  // 0x1407C44A0
  bool leads_on(float way);           // the beginning of 0x1407D29A0
  void take_over();                   // 0x1407F4D90
  bool may_leave(int32_t action) const;  // 0x1407FD030
  DribbleResult result;

 private:
  const TableOrder& o;
  TableDribbleMemory& m;
  DribbleMemory& d;
  TableSituation t;

  // What he is asked.
  bool idle() const { return o.asked_way < 0.0f && !t.command_waits; }
  bool skill_ordered() const { return o.move.kind == 27 && o.ball.next >= 14 && o.ball.next <= 16; }     // 0x1407FD550
  bool skill_asked() const { return t.skill_waits || skill_ordered(); }
  bool faces_by_work() const { return !skill_ordered() && one_of(o.ball.work, {3, 5, 6}); }              // 0x1407FD5E0
  bool looks_at_point() const { return o.ball.looks == 1 || o.ball.looks == 2; }
  float facing_wanted() const;                 // 0x1407F9ED0
  float way_wanted(int32_t kind) const;        // 0x1407FADB0; below 0: none
  TableWish wish(float way, float facing, int32_t kind, bool faces) const;
  bool takes(const TableWish& w);              // 0x1406B4580 from outside of this action
  TableRules rules(const TableWish& w) const { return TableRules(w, m, p, t); }
  TableRules::Stances stances_for(float way, int32_t kind, bool faces) const;
  TableRules::Found look_for(const TableWish& w, bool goes_on, int32_t left = -1) { return rules(w).look(goes_on, left); }

  // Of his clip.
  int32_t played() const { return t.played; }
  bool passes(int32_t frame) const { return comes_past(frame, t.seconds, clip_speed, rate()); }
  int32_t touch_before(float speed = 1.0f) const { return t.touch > 0 ? touch_frame(p.clip, t.touch - 1, speed) : 0; }
  int32_t touches() const { return static_cast<int32_t>(animation.info.touches.of(p.clip).size()); }
  bool feint_plays() const { return m.feints_now && animation.dribbles.all()[static_cast<size_t>(m.row)].use == anim::DribbleClip::feint; }
  int32_t earliest_leave(float way) const { return rules(m.wish).earliest_leave(way); }
  float clip_speed = s.clip_speed;

  // Of the ball.
  float kmh() const { return kmh_from(std::sqrt(last_step().z * last_step().z + last_step().x * last_step().x), rate()); }
  float ball_kmh_in(int32_t match_frames) const;
  float ball_kmh_soon() const { return ball_kmh_in(static_cast<int32_t>(rate() * 0.15f)); }  // 0x1407F9D10
  struct Beside { Vec3 off, along; float metres = 0, ahead = 0; };  // from the ball to him; the part of it on the ball's line; 1: he is ahead of it, -1 behind
  Beside beside_ball() const;

  void play(const ClipStart& clip);
  void start(bool by_skill);                   // 0x140801FB0
  float start_fade() const;
  void lead_foot();                            // 0x1407F6F00
  void turn_on();                              // 0x1407F5710
  void hand_over() { result.leaves_for = 4; }
  void enter(TableStep step) { m.step_before = m.step, m.step = step; }

  void next_step();                            // 0x1407F5930
  int32_t may_change_row(int32_t kind, float way, bool for_skill) const;  // 0x1407FC810: 0 no, 1 yes, 2 whatever the way
  bool may_go_over(int32_t kind, float way, bool faces) const;            // 0x1407FC670
  void go_over(int32_t kind, float way, bool faces);                      // 0x1407F6BB0
  bool clip_lets_go(int32_t kind, bool for_skill) const;                  // 0x1407FC100
  bool may_go_on(int32_t kind, float way, bool faces) const;              // 0x1407FBCB0
  void leave_or_go_on(int32_t kind, float way, bool faces);               // 0x1407F6290
  void look_aside();                                                      // 0x1407FF950

  // Along with the ball.
  void follow(bool with_it, bool out_of_skill);      // 0x1407FDFD0
  void go_along(bool begins);                        // 0x1407FD680
  void wait_for_ball(bool begins, bool out_of_skill);  // 0x1407FE3A0

  // The touch.
  void touch_ball();                           // 0x1407F5E70
  void kick_to_next_touch();                   // 0x140801CD0
  void kick(float next, bool aside, bool sprints);   // 0x1407FFD20
};

}  // namespace pes::match
