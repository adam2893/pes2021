#include "match/get_ball.h"

#include <cmath>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/get_ball_rules.h"
#include "match/pitch_lines.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using namespace getting;
using State = GetBallMemory::State;
using Wish = GetBallMemory::Wish;

constexpr int32_t kThroughBall = 2, kPresses = 52, kPressesAsKeeper = 62;   // a touch; works

class Mind : Getting {
 public:
  using Getting::wanted_way;

  Mind(const GetBallSight& sight, GetBallMemory& memory, GetBallQuestions& questions) : Getting{sight, memory, questions} {}

  // 0x14094E0E0
  void think() {
    first_of_others();
    if (!m.begun) begin(), m.begun = true;
    const bool contested = m.contests;
    m.contested = kNoPlayer;
    m.order.free = true;
    frame();
    using enum GetBallKind;
    if (m.at.state == static_cast<int32_t>(State::contest)) m.contested = m.whom, m.kind = contests, m.contests = true;
    else if (m.aside.active) m.kind = steps_aside;
    else if (m.stop.active && (m.stop.turns || m.stop.comes_to_stop)) m.kind = m.stop.turns ? turns_to_it : comes_to_a_stop;
    else m.kind = runs;
    if (m.at.frame >= 0 && m.at.frame < BallPath::kPoints) m.meets = point(m.at.frame);
    if (contested && m.at.state != static_cast<int32_t>(State::contest)) m.contests = false, m.contested = kNoPlayer;
  }

  // No further than just over a line, along his way to it. 0x14094E3A0
  Vec3 inside(const Vec3& to) const {
    if (s.ball_out) return to;
    constexpr float kOver = 0.1630289f;
    const Vec3& from = he().place;
    Vec3 in = to;
    if (std::fabs(to.x) > pitch().goal.line + kOver) {
      in.x = to.x >= 0.0f ? pitch().goal.line : -pitch().goal.line;
      in.z = to.z - ((to.z - from.z) * (to.x - in.x)) / (to.x - from.x);
    }
    if (std::fabs(in.z) > pitch().half_width + kOver) {
      const float line = in.z >= 0.0f ? pitch().half_width : -pitch().half_width;
      in.x = to.x - ((to.z - line) * (to.x - from.x)) / (to.z - from.z), in.z = line;
    }
    return in;
  }

 private:
  const Vec3& place() const { return he().place; }
  const Vec3& start() const { return point(0); }
  Vec3& there() { return m.at.place; }
  bool side_moves() const { return (board().frame & 1) == own_side(); }   // the two sides take turns
  // His step, and the way of it; 0 while he stands.
  Vec3 own_step() const { return step_if_moves(he().step, he().gait, rate()); }

  // 0x140945110
  void first_of_others() {
    int32_t least = -1, who = kNoPlayer;
    for (int32_t k = 10; k >= 0; --k) {
      const int32_t p = (1 - own_side()) * 11 + k;
      if (man(p).plays && (least < 0 || least > of(p).meets_in)) least = of(p).meets_in, who = p;
    }
    m.other_frames = is_player(who) ? frame_at(of(who).newest_meeting) : least, m.other = who;
  }

  void forget_routes() {
    // What the original leaves as it is in the run: 0x140921D30.
    GetBallMemory::Run run;
    run.cut_to = m.run.cut_to, run.place = m.run.place, run.steps = m.run.steps, run.turns_to_way = m.run.turns_to_way, run.at_leisure = m.run.at_leisure;
    m.run = run;
    forget_stop(m), forget_opponent(m), forget_aside(m);
  }

  // 0x14094DF40
  void note_touch() {
    m.touched = s.touch.frame;
    const int32_t ago = board().frame - m.touched, line = last_inside(0.0f);
    m.lands_in = ago + down_in(), m.stays_in = line == kLast ? -1 : ago + line;
  }

  // 0x14094DAD0. The original may then take a place nearer to him on a pass that is about to arrive, but asks for one behind the other way round: it never does.
  void begin() {
    m.state = State::fresh, m.frames = m.wished = 0, m.renews_in = -1;
    note_touch();
    m.wished_way = 0, m.had_none = !has_wish();
    m.turned_away = m.near_goal = m.flag_10989 = false, m.wish_way = -1.0f, m.no_wish = 0, m.wish = Wish::none, m.newest = he().newest_meeting;
    forget_routes();
    there() = choose();
    prepare(there());
    m.aside.has_time = has_time_aside(*this);
  }

  // 0x140934DA0, 0x140934C10, 0x140934D40
  void look() {
    m.at.since = static_cast<float>(static_cast<uint32_t>(board().frame - s.touch.frame)) / rate();
    m.at.newest = he().newest_meeting, m.at.to_pass = frames_to_pass(ball(), m.at.newest), m.at.newest_frames = frames_to(m.at.newest, 4, false);
    m.at.nearest_frame = nearest_frame(ball(), place()), m.at.nearest = point(m.at.nearest_frame);
  }

  // He has a new place: whether he goes there or stops for the ball. 0x1409452B0
  void prepare(const Vec3 to) {
    const int32_t n = frame_at(to);
    m.state = State::fresh, m.frames = m.wished = 0;
    m.own_through = s.touch.kind == kThroughBall && s.touch.side == own_side();
    m.at = {.place = to, .newest = m.at.newest, .other_frames = m.at.other_frames, .other = m.at.other, .frame = n};
    look();
    m.order.stands = stops_for_it(to, n);
  }
  bool stops_for_it(const Vec3& to, int32_t n) {
    const float way = direction(place(), to);
    const int32_t soon = soonest(), beside_him = frame_at(place());
    if (!(speed(n) >= 8.0f || n - s.at_run_in >= frames(0.5f))) return level_squared(to, place()) < 1.0f || ball().peak.y > 0.5f;
    if (level_squared(to, place()) > 1.0f && off(direction(place(), point(soon)), way) < 30.0f && off(s.ball_way, way) < 35.0f && level_squared(point(beside_him), place()) > 1.0f) return false;
    if (beside_him == 0 || (m.wish == Wish::behind && beside_him > n)) return false;
    const bool can_stop = m.wish != Wish::towards && plan_stop(*this) && !m.stop.lets_go && (m.stop.watches == 1 || m.stop.pace <= 3);
    const auto runs = plan_to(*this, to);
    const bool stands = !(runs && !can_stop && runs->pace > (runs->watches ? 2 : 1));
    forget_stop(m);
    static_cast<GetBallMemory::Route&>(m.run) = {};
    return stands;
  }

  // Where he would best play it. 0x14094BD20
  Vec3 choose() {
    const bool passed = is_pass(s.touch.kind) && ball().note.second.y >= 0.0f;
    if (disputed_at_goal()) {
      const int32_t first = window(high_jump, leaves()).first, newest = frame_at(he().newest_meeting);
      int32_t n = first;
      if (passed) {
        int32_t given = given_at();
        if (first <= given) {
          const int32_t later = m.other_frames - newest;
          if (later >= 0 ? later > given - first && later > frames(0.3f) : -later > frames(0.5f)) n = given;
        } else {
          given = first_below(reach(chest), given, BallPath::kPoints);
          if (first - given > frames(0.1f) && in_goal_area(point(given))) n = given;
        }
      }
      m.near_goal = true;
      return point(n);
    }
    if (own_pass()) {
      const Vec3 to = s.touch.kind == kThroughBall ? on_his_way() : met_early(leaves());
      int32_t n = frame_at(to);
      if (ball().note.second.y >= 0.0f) n = given(to, n);
      if (level_squared(place(), to) < 0.25f && angle(s.ball_way, direction(to, start())) > 140.0f) n = std::min(n, first_slower(15.0f));
      const Vec3& meets = he().meets_ball;
      const bool at_line = std::fabs(meets.x) > pitch().goal.line - 0.5f || std::fabs(meets.z) > pitch().half_width - 0.5f;
      return point(std::min(n, last_inside(at_line ? 0.0f : 0.5f)));
    }
    const Vec3 to = met_early(leaves());
    return before_others(to, 0.2f) ? to : on_his_way();
  }
  // A pass: rather where it was meant for him, if that is no detour.
  int32_t given(const Vec3& to, int32_t n) {
    const Vec3& second = ball().note.second;
    int32_t meant = frame_at(second);
    if (meant < soonest() || (meant == kLast && !(kLast - n <= frames(2.0f) && level_squared(second, point(kLast)) <= 1.0f))) return n;
    const Vec3& p = point(meant);
    if (p.y > static_cast<float>(he().height_cm) / 100.0f) return n;
    if (!m.near_goal && meant < he().meets_in) meant = he().meets_in;
    if (s.touch.kind == kThroughBall) {
      if (meant - n <= frames(0.2f)) return n;
      if (!(square(per_frame(11.0f, rate()) * static_cast<float>(meant)) <= level_squared(p, place()) || square(per_frame(22.0f, rate())) <= level_squared(step(meant), {}))) return n;
      const float way = direction(place(), p);
      if (n > frames(0.5f) && off(s.ball_way, way) > 11.25f && !(off(way, direction(place(), to)) >= 22.5f)) return n;
      const int32_t beside_him = frame_at(place());
      if (beside_him <= meant ? beside_him > n : beside_him < n) return meant;
      return frames_to(p, 4, false) + static_cast<int32_t>(rate()) > meant && meant > n ? meant : n;
    }
    if (n < frames(1.5f) && he().kmh >= 16.0f) {
      const float goes = moves_to();
      if (angle(goes, direction(point(n), place())) > 22.5f && angle(goes, direction(place(), to)) > angle(goes, direction(place(), p))) return meant;
    }
    return n;
  }

  // Whom of the others he minds: the one who is at the ball or goes for it. 0x140944D10
  int32_t other_at_ball() const {
    int32_t other = s.first_other;
    if (s.side_has_ball) {
      if (!is_player(other)) other = s.sent_other;
      if (!is_player(other)) other = m.at.other;
      if (const int32_t keeper = s.other_keeper; is_player(keeper)) {
        if (is_player(other) ? of(other).soon > of(keeper).soon : of(keeper).soon - he().soon < frames(0.5f)) other = keeper;
      }
    } else if (!is_player(other)) {
      other = s.sent_other;
    }
    if (!is_player(other)) return other;
    const int32_t work = of(other).work;
    const bool goes = work == 2 || work == kGetTheBall || work == 17 || (work >= 51 && work <= 54) || work == kPressesAsKeeper;
    return goes || man(other).work_before == kGetTheBall || at_the_ball(of(other).action) ? other : kNoPlayer;
  }

  // 0x140945EC0
  void frame() {
    if (m.renews_in == 0) begin(), m.renews_in = -1;
    if (m.renews_in > 0) --m.renews_in;
    if (s.ball_collided) m.renews_in = frames(0.1f);
    if (!has_wish()) m.had_none = true, m.wished_way = 0;
    else ++m.wished_way;
    look();
    m.at.frame = frame_at(there());
    m.at.other_frames = m.other_frames, m.at.other = m.other, m.at.leaves = leaves();
    decide(false);
    m.at.state = static_cast<int32_t>(m.state), m.at.whom = m.whom, m.at.how = 0;
    if (m.state == State::contest) m.at.offset = {};
    m.at.frame = frame_at(there());
    take_route();
    ++m.frames;
  }

  void take_route() {
    for (;;) {
      m.at.turned_away = m.turned_away;
      if (aside(*this)) return;
      if (!may_stop(*this) && opponent(*this)) return;
      if (m.order.stands == 0) {
        run(*this);
        if (!m.order.free) m.at.how = 3;
        return;
      }
      stop(*this);
      if (!m.stop.lets_go) return;
      forget_stop(m);
    }
  }

  // Of the man he minds: whether they meet at the ball. 0x140945970, 0x14094A690
  bool still_contests() {
    const BoardPlayer& o = of(m.whom);
    const bool plays_it = kicks_in_play(o.action) || sends_ball(o.action) || o.action == kTrap || runs_with_ball(o.action) || o.action == 18;
    if (plays_it && o.touch != 0 && o.touch >= o.played) return true;
    return (o.work == kGetTheBall || o.work == kPresses || o.work == kPressesAsKeeper) && comes_second();
  }
  bool comes_second() const {
    const int32_t own = has_it_in(s.player), his = has_it_in(m.whom);
    const Vec3& newest = he().newest_meeting;
    return (pitch_area(pitch(), newest.x, newest.z, s.up) & kOtherPenaltyArea) != 0 ? own >= his : own - his > frames(0.25f);
  }
  // 0x140945AB0
  bool may_go_at(int32_t other) const {
    if (!in_play()) return false;
    const BoardPlayer& o = of(other);
    const bool far = level_squared(place(), m.at.place) >= 225.0f, turn_ours = side_moves() || s.next_action != 0;
    if (!stands_or_goes(o.action) && !at_the_ball(o.action)) return false;
    if (!far && off(o.facing, direction(o.place, o.aim)) >= 110.0f) return false;
    if (s.side_has_ball ? !(level_squared(o.place, o.aim) < 156.25f) : !far && !(off(he().facing, direction(place(), o.aim)) < 80.0f)) return false;
    if (man(other).kind == GetBallKind::turns_to_it && m.stop.active && m.stop.comes_to_stop) return false;
    if (!turn_ours && !(m.frames == 0 && !s.side_has_ball)) return false;
    const int32_t his = has_it_in(other), n = nearest_frame(ball(), m.at.place);
    if (n <= his || !(n - his > frames(0.2f) || level_squared(point(n), point(his)) > 1.0f)) return false;
    return has_it_in(s.player) > his && (!s.side_has_ball || !gait_stands(o.gait));
  }

  // Whether he already goes the way on which he wants to take the ball along.
  bool goes_as_wished(float wished, float to_place) const {
    const float to_ball = direction(place(), he().meets_ball);
    if (s.hurries && off(to_ball, to_place) <= 15.0f) return true;
    if (m.stop.turns) return false;
    if (he().action != 3) {
      if (!(off(moves_to(), to_ball) < 55.0f)) return false;
    } else {
      const float turned = off(he().facing, to_ball);
      if (!(turned < 40.0f || (turned < 50.0f && level_squared(place(), m.at.place) < 0.25f))) return false;
    }
    const float wish = math::turn(to_ball, math::wrapped_degrees(wished)), from_ball = math::turn(to_ball, direction(place(), start())), wide = std::fabs(wish);
    if (s.hurries && wide <= 22.5f) return true;
    if (from_ball * wish > 0.0f && !(std::fabs(from_ball) < wide)) return true;
    if (wide <= 15.0f) return true;
    if (!(level_squared(place(), m.at.place) > 0.25f)) return false;
    const float by_wish = math::turn(to_place, math::wrapped_degrees(wished)), by_ball = math::turn(to_place, to_ball);
    return std::fabs(by_wish) >= 20.0f && std::fabs(by_ball) > 2.5f && std::fabs(by_wish) > std::fabs(by_ball) && (by_wish >= 0.0f) == (by_ball >= 0.0f);
  }

  // An opponent at the ball in front of his goal counts only if he is in his way to it.
  bool in_my_way(int32_t other) const {
    const float line = pitch().penalty_area_x, half = pitch().penalty_area_half_width * 0.75f;
    const auto before_goal = [&](const Vec3& p) { return static_cast<float>(s.up) * p.x > line && half > std::fabs(p.z); };
    const Vec3 &meets = he().meets_ball, &his = of(other).meets_ball;
    if (!before_goal(m.at.place) && !before_goal(meets)) return true;
    if (!(level_squared(start(), meets) > level_squared(start(), his) && level_squared(meets, his) > 0.5625f)) return true;
    return !(level_squared(place(), his) > level_squared(place(), meets)) && !(angle(direction(place(), meets), direction(place(), his)) > 22.5f);
  }
  // A pass for himself: he leaves it to the opponent only when the ball has been on its way for a while, or goes elsewhere.
  bool minds_at_pass(int32_t other, float to_place) const {
    if (of(other).work == kGetTheBall && man(other).contests) return false;
    if (!is_pass(s.touch.kind) || s.touch.receiver != s.player) return true;
    const int32_t n = nearest_frame(ball(), of(other).aim), frame = m.at.frame;
    if (m.own_through && std::abs(n - frame) > frames(0.3f) && angle(direction(place(), point(frame)), direction(place(), point(n))) > 45.0f &&
        (angle(to_place, board().kept.to_ball(s.player)) > 75.0f || frame < frames(0.8f)))
      return false;
    return s.since >= frames(0.4f);
  }

  // 0x140948FD0
  void decide(bool again) {
    const State was = m.state;
    const float to_place = direction(place(), there());
    if (m.state == State::contest && (s.next_action != 0 || (side_moves() && (!is_player(m.whom) || !still_contests())))) m.state = State::settled, m.whom = kNoPlayer;
    const bool goes_on = m.state == State::contest || m.aside.active, settles = !goes_on && m.wish == Wish::none;
    const float wished = wanted_way();
    const bool as_wished = wished >= 0.0f && settles && goes_as_wished(wished, to_place);
    if (!again) m.wished = as_wished ? m.wished + 1 : 0;
    int32_t other = other_at_ball();
    if (is_player(other) && s.side_has_ball && !in_my_way(other)) other = kNoPlayer;
    renew(other);
    if (settles) settle(was, other);
    if (is_player(other) && !minds_at_pass(other, to_place)) other = kNoPlayer;
    if (!goes_on && is_player(other) && may_go_at(other)) {
      if (!settles) settle(was, other);
      if (settles || may_go_at(other)) {
        there() = he().newest_meeting;
        m.order.stands = true;
        forget_routes();
        prepare(there());
        m.state = State::contest, m.whom = other;
      }
    }
    place_at_opponent();
    const bool takes_over = own_pass() || touched_longer_ago(1.5f);   // 0x14094A460
    if (again || m.aside.has_time || m.state == State::contest || !takes_over) m.wish = Wish::none, m.no_wish = 0;
    else go_by_wish();
  }

  // 0x140946D70
  void renew(int32_t other) {
    Vec3 to;
    if (m.state == State::fresh) {
      if (m.at.frame != 0 && nearest_frame(ball(), m.newest) - m.at.to_pass <= static_cast<int32_t>(rate())) return;
      to = choose();
      if (m.at.frame != 0) m.newest = he().newest_meeting;
    } else {
      if (m.state != State::settled || !m.flag_10989) return;
      to = choose();
      if (is_player(other) && m.at.other_frames <= frame_at(to) - static_cast<int32_t>(rate() * -0.1f)) return;
    }
    const int32_t wished = m.wished;
    prepare(to);
    m.wished = wished, m.flag_10989 = false;
  }

  // Beside the ball's way, on the side of his goal, when the opponent has it first. 0x140946FB0
  void place_at_opponent() {
    if (m.state != State::contest) return;
    const bool their_pass = is_pass(s.touch.kind) && s.touch.side != own_side();
    const BoardPlayer& o = of(m.whom);
    if (point(frame_at(o.aim)).y >= reach(jump)) return;
    const auto own_area = [&] { return (pitch_area(pitch(), m.at.place.x, m.at.place.z, s.up) & kOtherPenaltyArea) != 0; };
    if (!(own_area() && their_pass) && level_squared(place(), point(frame_at(place()))) < 2.25f) return;
    if (!comes_second()) return;
    const bool by_himself = stands_or_goes(o.action) && !(o.work == kGetTheBall && man(m.whom).kind == GetBallKind::steps_aside);
    there() = by_himself ? o.newest_meeting : board().next_place;
    m.at.frame = frame_at(there());
    way_to_opponent(*this);
    const float way = direction(place(), there());
    const int32_t own = frames_to(there(), 4, false), his = m.other_frames;
    if (own_area() && their_pass ? own >= his : rate() * 0.2f > static_cast<float>(own - his)) return;   // the original's sense: the later one in his own area goes straight at it
    const float late = static_cast<float>(own - his) / rate(), line = pitch().goal.line, up = static_cast<float>(s.up);
    const float home = direction(there(), {s.up == -1 ? line : -line, 0.0f, 0.0f});
    const float ahead = math::ramp_down(off(math::wrapped_degrees(board().kept.goal(-s.up).ball_way), way), 40.0f, 120.0f);
    const float by_time = (ahead * 4.0f + 1.0f) * late;
    float metres = 1.0f;
    if (ahead > 0.0f) {
      metres = std::fmax(ahead * 1.5f + 0.5f, 1.0f);
      const float box = -pitch().goal_area_x, along = up * there().x;
      if (along > box) {
        const float half = -(line * 0.5f) - ((pitch().penalty_area_x - line * 0.5f) * 50.0f) / 100.0f;
        const float out = along < half ? (along - box) / (half - box) : 1.0f, past_him = up * place().x - up * o.place.x;
        metres = metres + (past_him > 0.0f ? past_him < 1.5f ? past_him / 1.5f : 1.0f : 0.0f) * out;
      }
    }
    metres = std::fmin(std::fmax(metres, by_time), 3.0f);
    if (m.opponent.closes) metres = std::fmin(0.5f, metres);
    Vec3& to = there();
    go(to, home, metres);
    // Not over a line: back along his way to it.
    const Vec3 from = place();
    if (const float x = to.x; std::fabs(x) > line) {
      const float at = x <= 0.0f ? -line : line;
      to.x = at, to.z = ((to.z - from.z) * (at - from.x)) / (x - from.x) + from.z;
    }
    if (const float z = to.z; std::fabs(z) > pitch().half_width) {
      const float at = z <= 0.0f ? -pitch().half_width : pitch().half_width, x = to.x;
      to.z = at, to.x = ((x - from.x) * (at - from.z)) / (z - from.z) + from.x;
    }
  }

  // Whether he now takes the ball the way he wants to go. 0x14094A790
  bool turns_to_wish() const {
    const int32_t ago = board().frame - m.touched;
    if (ago < m.lands_in || !has_wish()) return false;
    if (m.had_none) return true;
    if (m.at.frame > static_cast<int32_t>(rate()) && ago < frames(0.6f)) return false;
    const float turned = off(direction(start(), point(kLast)), math::wrapped_degrees(wanted_way()));
    if (m.order.stands) return ago >= static_cast<int32_t>(rate() * ((math::table_sine(turned + 90.0f, 0.5f) + 0.5f) * 0.5f) + 0.3f);
    return ago > m.at.frame || ago >= frames(0.6f);
  }
  // 0x140947800
  void go_by_wish() {
    if (m.wish == Wish::none && !turns_to_wish()) return;
    if (const auto to = wished_place()) {
      if (level_squared(m.wish_place, *to) >= 0.040000003f) {
        m.wish_place = *to;
        const bool keeps = m.aside.active != 0;
        const GetBallMemory::Aside kept = m.aside;
        forget_routes();
        if (keeps) m.aside = kept;
        prepare(m.wish_place);
      }
      there() = m.wish_place;
      m.at.by_wish = true;
    } else {
      if (m.wish != Wish::none) m.wish = Wish::none, m.no_wish = 0, begin(), decide(true);
      m.at.by_wish = false;
    }
  }

  bool passes_other_by() const {   // 0x140949F40
    if (!is_player(m.other) || m.other_frames < 0) return false;
    const Vec3& his = of(m.other).place;
    if (level_squared(point(m.other_frames), m.at.place) > 1.0f || level_squared(place(), his) > 9.0f) return false;
    return level_squared(point(frame_at(place())), place()) <= level_squared(point(frame_at(his)), his);
  }
  std::optional<Vec3> as(Wish wish, const Vec3& to, float way) {
    m.wish = wish, m.wish_way = way;
    return to;
  }
  // 0x14094C850
  std::optional<Vec3> wished_place() {
    float wished = wanted_way();
    if (wished < 0.0f) {
      ++m.no_wish;
      if (m.wish == Wish::along || m.no_wish >= frames(0.1f)) return {};
      wished = m.wish_way;
    }
    m.wish_way = -1.0f;
    const Wish mode = m.wish;
    const float flies = direction(start(), point(kLast)), turned = off(flies, math::wrapped_degrees(wished));
    const int32_t line = leaves(), soon = soonest(), part = s.next_kick != kTrap ? high_jump : chest;
    int32_t n = frame_at(place());
    if (line > 0) n = std::min(n, line);
    n = first_below(reach(s.next_kick != kTrap ? head : chest), n, BallPath::kPoints);
    if (mode != Wish::towards) {
      const float room = m.order.stands || mode == Wish::behind || mode == Wish::along ? 1.5f : 0.75f, beside = level_squared(point(n), place());
      if (square(room) > beside && off(flies, he().facing) > 135.0f) {
        n = std::max(n, soon);
        const int32_t half = frames(0.5f);
        const float to_ball = direction(place(), start());
        const int32_t early = n < half && off(he().facing, to_ball) > 90.0f ? 0 : half;
        // The first frame, from so many before this one, in which he can reach up to the ball.
        const auto sooner = [&](int32_t at, int32_t by) {
          const int32_t from = std::max(at - by, soon);
          return at <= from ? from : first_below(reach(part), from, at);
        };
        if (angle(to_ball, wished) < 60.0f) {
          Vec3 to = he().newest_meeting;
          int32_t at = frame_at(to);
          if (beside < 0.122499995f) at = sooner(at, early), to = point(at);
          if (at >= soon && n > at && level_squared(place(), to) > 4.0f) return as(Wish::behind, to, wished);
          if (const int32_t first = std::max(soon, window(part, line, false).first); n > first) return as(Wish::behind, point(first), wished);
        }
        if (turned > 180.0f - (mode == Wish::behind ? 67.5f : 45.0f)) {
          Vec3 to = s.hurries ? he().newest_meeting : s.at_run;
          int32_t at = frame_at(to);
          if (s.hurries && beside < 0.122499995f) at = sooner(at, static_cast<int32_t>(rate() * static_cast<float>(early))), to = point(at);   // by seconds times frames: the original's own slip
          return as(Wish::behind, at >= soon && n > at ? to : point(n), wished);
        }
        if ((mode == Wish::along ? 45.0f : 30.0f) <= turned) return {};
        const float fast = speed(n);
        const int32_t on = std::min(kLast, n + static_cast<int32_t>(fast == 0.0f ? rate() * 0.2f : 1.0f / fast));
        int32_t at = last_below(reach(s.next_kick != kTrap ? head : chest), on, n);
        if (at < n || on < at) at = n;
        at = std::min({at, on, first_slower(20.0f)});
        if (line >= 0) at = std::min(at, line);
        return as(Wish::along, at <= frame_at(there()) ? there() : point(at), wished);
      }
    }
    return towards(wished, turned, flies, n, line);
  }
  std::optional<Vec3> towards(float wished, float turned, float flies, int32_t n, int32_t line) {
    if (angle(direction(place(), point(n)), wished) > 150.0f) return {};
    const int32_t least = line >= 0 ? std::max(0, line - frames(0.5f)) : kLast;
    if (turned < 10.0f && least < m.at.frame) return {};
    const float way = turned < 15.0f ? flies : turned > 120.0f ? direction(place(), start()) : wished;
    const int32_t on_it = crosses(place(), math::wrapped_degrees(way));
    if (on_it < 0) return {};
    int32_t to = slowed_to(11.0f);
    to = std::min(to, passes_other_by() ? m.other_frames : on_it);
    const int32_t newest = frame_at(he().newest_meeting), now = frame_at(there());
    const auto arrive = [&](int32_t at) { return as(Wish::towards, point(std::max(at, soonest())), wished); };
    if (s.hurries) {
      const Window w = window(s.next_kick == kTrap ? chest : !first_by(0.4f) ? high_jump : head, line);
      const int32_t last = level_squared(step(newest), {}) <= square(per_frame(22.0f, rate())) ? w.last : std::max(w.last, now);
      to = to >= w.first ? std::min(to, last) : w.first;
      if (m.near_goal && now < to) to = now;
      const float beside = math::turn(math::wrapped_degrees(way), direction(place(), point(to)));
      if (std::fabs(beside) <= 22.5f) return arrive(to);
      const int32_t other = crosses(place(), math::wrapped_degrees((beside <= 0.0f ? -22.5f : 22.5f) + way));
      to = w.first;
      if (w.first <= other) {
        if (other <= last) return arrive(other);
        to = last;
      }
    }
    const int32_t part = s.next_kick != kTrap ? head : chest;
    const Window late = late_window(part, line), w = window(part, line);
    const int32_t first = std::min(w.first, late.first);
    int32_t last = std::max(now, late.last);
    if (newest < n) last = std::max(last, n);
    to = to >= first ? std::min(to, last) : first;
    if (to - now > frames(2.0f)) return {};
    if (m.near_goal && now < to) to = now;
    return arrive(to);
  }

  // 0x140947A00
  void settle(State was, int32_t other) {
    const int32_t margin = frames(s.hurries ? 0.05f : 0.2f), wished = m.wished;
    bool again = false, by_window = false;
    if (m.near_goal) {
      if (m.at.frame > 0) return;
      if (wished <= margin && !s.hurries && m.frames >= frames(0.7f) && board().frame - m.touched >= m.lands_in && s.kick_work == 0 && reach(head) < point(m.at.frame).y)
        m.near_goal = false, again = true;
    }
    Vec3 to;
    if (m.near_goal || wished > margin || s.hurries) {
      const int32_t part = s.next_kick == kTrap ? chest : m.near_goal || kicks_it_high() ? high_jump : head;
      to = point(window(part, leaves()).first), by_window = true;
    } else {
      to = on_his_way();
      if (kicks_it_high()) {   // 0x14094D9D0
        again = true;
        if (level_squared(to, start()) > level_squared(he().meets_ball, start())) to = he().meets_ball;
      }
    }
    const int32_t at = frame_at(to);
    const bool turned = m.turned_away != 0, arrived = is_on_it();
    bool renews = m.flag_10989, through = m.own_through != 0;
    m.turned_away = false;
    if (!turned && !(!m.near_goal && m.state == State::settled && (!s.side_has_ball || (other == m.whom && is_player(other)))) && !arrived) {
      const Choice choice = weigh(to, at, other, again, by_window);
      if (choice == Choice::keeps) return;
      if (choice == Choice::minds_other) {
        renews = true;
      } else if (choice == Choice::open && !decides_anyway(at, to, wished > margin)) {
        const auto ahead = m.order.stands || !s.side_has_ball || m.own_through ? std::optional<Vec3>{} : runs_onto_it();
        if (!ahead) return;
        to = *ahead, through = true;
      }
    }
    if (m.state == State::settled && in_play() && was == State::settled && as_good_as_settled(to)) return;
    const int32_t n = frame_at(to);
    if (m.at.frame == n || point(n).y > 5.0f) return;
    if (!slower(n, 5.0f) && !arrived && !turned && n < m.at.frame && n < soonest()) return;
    forget_routes();
    prepare(to);
    m.whom = kNoPlayer, m.state = State::settled, m.settled = to, m.flag_10989 = renews, m.own_through = through, m.wished = wished;
  }

  // He stands in its way, or goes along it. The name is a guess.
  bool is_on_it() const {
    if (level_squared(place(), m.at.place) <= 1.0f || level_squared(ball().velocity, {}) <= 1.9290125f) return frame_at(place()) == 0;
    const float way = direction(place(), m.at.place);
    return off(s.ball_way, way) <= 20.0f && off(way, he().facing) <= 20.0f && angle(way, board().kept.to_ball(s.player)) <= 20.0f;
  }

  enum class Choice { keeps, takes, minds_other, open };
  // What speaks for the new place.
  Choice weigh(const Vec3& to, int32_t at, int32_t other, bool again, bool by_window) {
    const GetBallMemory::Plan& plan = m.run.plan;
    const bool fresh_through = m.state == State::fresh && s.touch.kind == kThroughBall && s.touch.side == own_side();
    bool compares = false;
    if (!m.order.stands) {
      if (!fresh_through && m.at.other_frames - m.at.frame < frames(0.2f) && off(direction(place(), m.at.place), direction(place(), to)) < 6.0f) return Choice::takes;
      compares = (plan.pace == 0 || plan.pace == 3 || plan.pace == 4) && plan.watches != 1;
    }
    if (compares || again) {
      const Vec3& mine = !by_window && he().meets_in <= at ? he().newest_meeting : to;
      if (level(start(), mine) - level(start(), m.at.place) > 0.3f) {
        const int32_t n = frame_at(m.at.place);
        const auto foot = beside(point(std::max(0, n - frames(0.5f))), point(std::min(kLast, n - static_cast<int32_t>(rate() * -0.2f))), to);
        if (!foot || level_squared(place(), *foot) <= 16.0f) return Choice::takes;
      }
      const int32_t before_it = frames_to_pass(ball(), m.newest), now = frames_to_pass(ball(), he().newest_meeting);
      const auto second = static_cast<int32_t>(rate());
      if ((!fresh_through || level_squared(m.at.place, he().newest_meeting) < 9.0f) && m.at.frame > second && std::abs(now - before_it) > static_cast<int32_t>(static_cast<float>(second) * 0.25f) &&
          level_squared(he().newest_meeting, m.newest) > 2.25f) {
        m.newest = he().newest_meeting;
        return Choice::takes;
      }
    }
    if (!fresh_through && m.order.stands && is_player(other) && m.at.other_frames >= 0 && touched_longer_ago(0.2f) && m.at.frame > at && m.at.frame > m.at.other_frames && at <= m.at.other_frames) {
      const auto foot = beside(of(other).place, point(m.at.other_frames), place());
      if (!foot || level_squared(*foot, place()) > 0.25f) return Choice::minds_other;
    }
    return Choice::open;
  }
  bool decides_anyway(int32_t at, const Vec3& to, bool wishes) const {
    if (level_squared(start(), m.at.place) >= 0.25f && angle(s.ball_way, direction(start(), m.at.place)) >= 130.0f) return true;
    if (!wishes || !(s.hurries || !m.own_through)) return false;
    const bool looks_there = he().action == 3 && angle(he().facing, direction(place(), he().looks_at)) < 22.5f;
    return (looks_there || level_squared(place(), to) > 9.0f) && (!m.near_goal || at <= m.at.frame);
  }
  // His side has the ball, and it crosses the pitch before him: further on, where he takes it on his way to the goal.
  std::optional<Vec3> runs_onto_it() const {
    const float wished = wanted_way(), to_goal = board().kept.goal(s.up).ball_way;
    if (wished < 0.0f) return {};
    const float away = off(to_goal, wished);
    if (!(away <= 30.0f) || !(math::ramp_up(away, 10.0f, 15.0f) * 15.0f + 15.0f <= off(direction(place(), m.at.place), wished))) return {};
    const float across = std::fabs(math::turn(90.0f, s.ball_way));   // 0x140A92C00
    if (!(across < 30.0f || across > 150.0f) || angle(to_goal, s.ball_way) > 90.0f) return {};
    if ((ball().velocity.z >= 0.0f) != (place().z - start().z >= 0.0f) || !(level_squared(m.at.place, s.at_run) > 25.0f)) return {};
    Vec3 from = place();
    go(from, moves_to(), rate() * 0.15f * level(own_step(), {}));
    Vec3 far = from;
    go(far, math::wrapped_degrees(to_goal), 25.0f);
    const auto there = crossing(from, far, start(), s.at_run);
    if (!there || std::fabs(there->x) > pitch().goal.line - 1.5f) return {};
    const int32_t n = frame_at(*there);
    if (n < m.at.frame || n > frames(1.5f) || n > s.at_run_in) return {};
    Vec3 to = point(n);
    if (m.other_frames >= 0 && m.other_frames > m.at.frame && m.other_frames < n) {
      to = point(m.other_frames);
      to.x = ((to.x - m.at.place.x) * 60.0f) / 100.0f + m.at.place.x, to.z = ((to.z - m.at.place.z) * 60.0f) / 100.0f + m.at.place.z;
    }
    return frame_at(to) >= m.at.frame && level_squared(m.at.place, to) >= 25.0f ? std::optional(to) : std::nullopt;
  }
  // The new place is hardly further on than the one he settled on, and the opponent goes further.
  bool as_good_as_settled(const Vec3& to) const {
    if (level(start(), to) - level(start(), m.settled) >= 0.5f || std::fabs(m.settled.y - to.y) >= 0.2f || !is_player(m.whom)) return false;
    return level(start(), of(m.whom).aim) - level(start(), m.at.place) > 0.5f;
  }
};

}  // namespace

// 0x14094E0E0 with what the behaviour makes of the order: 0x14094E3A0, 0x14094E550, 0x14094E6D0
GetBallOrder get_ball(const GetBallSight& sight, GetBallMemory& memory, GetBallQuestions& ask) {
  Mind mind(sight, memory, ask);
  mind.think();
  const GetBallMemory::Order& o = memory.order;
  const BoardPlayer& he = sight.board.players[static_cast<size_t>(sight.player)];
  GetBallOrder out{.target = mind.inside(o.target), .looks_at = o.look, .second = o.second, .pace = o.pace, .action = 2 + (o.watches != 0 ? 1 : 0), .speed = o.speed, .early = o.stands != 0, .wanted = mind.wanted_way()};
  if (is_player(memory.other) && level_squared(he.place, sight.board.players[static_cast<size_t>(memory.other)].place) < 9.0f) out.style = 2;
  return out;
}

}  // namespace pes::match
