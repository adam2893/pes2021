#include "match/keeper_press.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/high_ball.h"
#include "match/next_play.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kRuns = 2, kWatches = 3;                       // KeeperPlaceOrder::action
constexpr int32_t kRunsWithBall = 4, kShoots = 10, kSkill = 18;   // BoardPlayer::action
constexpr int32_t kLast = BallPath::kPoints - 1;
constexpr float kSprint = 22.5f, kRun = 32.7f;                   // seconds for 100 m, 0x140A756F0

constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
float off(float from, float to) { return std::fabs(turn_between(from, to)); }

class Pressing {
 public:
  Pressing(const KeeperPressView& view, KeeperQuestions& questions, KeeperPressMemory& memory)
      : v(view), b(view.place.board), he(b.players.at(static_cast<size_t>(view.place.player))), own(b.arrivals[static_cast<size_t>(side_of(view.place.player))]), others(b.others_of(view.place.player)), pitch(b.pitch),
        ask(questions), m(memory), side(view.place.attack_side), rate(b.rate), second(static_cast<int32_t>(b.rate)), attack(side > 0.0f ? 90.0f : 270.0f), to_ball(direction(he.place, ball())), listed_to_ball(b.kept.to_ball(view.place.player)),
        ball_way(math::direction_degrees(b.ball.step(0, b.rate))), pace_now(view.place.way.pace_now()), before(memory.stage != 0 && memory.waits != 0), high(high_ball(b, view.place.player)) {}

  KeeperPressOrder order() {
    m.on_line = nearest_on_line();
    m.waits = m.beside = false;
    o.target = m.target = kept_in(high ? under_high_ball() : at_ball());
    if (!high) bends();
    how_fast();
    if (m.stage == 0) m.stage = 1;
    o.look_at = looks_at();
    o.early_turn = m.at_edge != 0 || m.waits != 0 || high;
    return o;
  }

 private:
  const BoardPlayer& player(int32_t p) const { return b.players[static_cast<size_t>(p)]; }
  const Vec3& ball(int32_t n = 0) const { return b.ball.point(n).position; }
  Vec3 goal(float behind = 0.0f) const { return {-((pitch.goal.line + behind) * side), 0.0f, 0.0f}; }
  bool urgent() const { return v.comes_at_once || v.steered; }
  bool is_mate(int32_t p) const { return side_of(p) == side_of(v.place.player); }
  float own_frames() const { return b.frames_of(v.place.player); }
  float listed_squared() const { return b.kept.squared[static_cast<size_t>(v.place.player)]; }   // of his distance from the ball
  float own_kmh() const { return kmh_from(math::length(he.expected), rate); }
  float own_way() const { return math::direction_degrees(he.expected); }
  int32_t frames_to(const Vec3& place, bool stops = false) { return ask.frames_to(place, 3, stops, true); }
  float covers(float per_hundred, float frames) const { return frames * (100.0f / (rate * per_hundred)); }   // metres
  void keep_before_line(Vec3& place) const {
    if (const float most = pitch.goal.line - 0.3f; std::fabs(place.x) > most) place.x = most * sign(place.x);
  }

  Vec3 nearest_on_line() const {   // 0x140A90FD0
    const Vec3 &from = b.next_place, to = goal(1.0f);
    const float x = to.x - from.x, z = to.z - from.z, squared = z * z + x * x;
    const float share = ((x * he.place.x + he.place.y * 0.0f) + z * he.place.z - ((x * from.x + 0.0f) + z * from.z)) / squared;
    if (squared < 0.00000011920929f || share < 0.0f || share > 1.0f) return from;
    const Vec3 at{x * share + from.x, (to.y - from.y) * share + from.y, z * share + from.z};
    return at.y > 0.0f ? at : from;
  }

  // Where whoever is the first at it means to meet the ball, if that is sooner than he could.
  std::optional<Vec3> sooner(const Arrival& first) const {
    if (is_player(first.player) && player(first.player).soon < he.soon) return player(first.player).meets_ball;
    return {};
  }
  const Arrival& first_of_all() const { return others[0].frames <= own[0].frames ? others[0] : own[0]; }

  // 0x1409D16A0: the ball leaves the reach of his hands in so many frames; he meets it there if nobody is sooner.
  bool meets_at_edge(int32_t his, Vec3& at) const {
    const float edge = pitch.penalty_area_x + 2.0f;
    if (std::fabs(at.x) > edge || sign(at.x) * sign(b.ball.step(0, rate).x) < 0.0f || edge > std::fabs(ball(kLast).x)) return false;
    int32_t n = 0;
    while (n < kLast && !(std::fabs(ball(n).x) > edge)) ++n;
    if ((m.at_edge != 0 ? 0 : second) + n > his) return false;
    at = ball(n);
    return true;
  }

  Vec3 under_high_ball() {
    Vec3 at = v.meets;
    const float way = direction(he.place, at);
    const int32_t third = second / 3;
    if (frames_to(at) < frames_to_pass(b.ball, at) + (before ? third : 0) + third) m.waits = true, m.at_edge = meets_at_edge(static_cast<int32_t>(others[0].frames), at);
    if (m.at_edge == 0 && angle(he.facing, to_ball) > 90.0f) {   // he turns, and leaves it to one side of him
      const float turns = turned_towards(he.facing, attack, 20.0f);
      at = v.meets;
      go_on(at, off(turns, way - 90.0f) > off(turns, way + 90.0f) ? way - 90.0f : way + 90.0f, 0.7f);
    }
    const float metres = level(he.place, at) - 0.5f, to_other_goal = turn_between(he.facing, b.kept.from_goal(v.place.player, side) + 180.0f);
    if (level_squared(at, ball()) < 4.0f) {
      at = he.place;
      go(at, way, metres);
    } else if (!(std::fabs(math::turn(way, he.facing)) <= 135.0f) && !v.place.other_way && pace_now != 4 && std::fabs(to_other_goal) > 45.0f) {
      at = he.place;
      go(at, turned_round(he.facing, way, sign(to_other_goal) * 120.0f), metres);
    }
    if (urgent()) at = sooner(first_of_all()).value_or(at);
    if (m.stage != 0 && level_squared(at, m.target) > 0.1f) m.stage = 0;
    return at;
  }

  Vec3 at_ball() {
    const bool alone = v.place.alone && !urgent(), owned = is_player(b.owner);
    if (alone && owned) return listed_squared() < 81.0f ? before_near(player(b.owner)) : before_far();
    if (alone && others[0].frames <= own[0].frames) if (const auto his = sooner(others[0])) return *his;
    if (!urgent()) return lets_it_come();
    if (owned) return ball(20 * second / 48);
    return sooner(first_of_all()).value_or(he.meets_ball);
  }

  // The man with the ball comes at him: he gets between it and the goal, or to where it is touched to next.
  Vec3 before_near(const BoardPlayer& o) const {
    const Vec3 soon = ball(second / 6);
    Vec3 at = he.meets_ball;
    if (off(direction(soon, goal()), direction(soon, at)) > 30.0f) at = soon;
    if (o.action != kRunsWithBall || o.touch == 0 || !o.before_touch() || o.rest() > second / 12) return at;
    at = off(he.facing, o.ball_way) < 145.0f ? he.place : ball();
    go_on(at, o.ball_way, per_frame(o.kmh, rate) * rate * 0.5f);
    return at;
  }
  Vec3 before_far() const {
    const float way = direction(goal(), ball());
    return ball((way > 40.0f && way < 140.0f) || (way > 220.0f && way < 320.0f) ? second / 3 : second / 12);
  }

  // Nobody presses him.
  Vec3 lets_it_come() {
    const Vec3 there = before ? v.place.way.end : he.meets_ball;
    const int32_t his = v.place.beaten ? v.place.beaten_from : static_cast<int32_t>(others[0].frames), hurry = pace_now == 4 ? second / 10 : 0;
    const int32_t mine = frames_to(there), pass = frames_to_pass(b.ball, there);
    if (!(mine + 2 * second + hurry < his + (before ? second : 0))) return he.meets_ball;
    if (mine + hurry + (second >> 2) < (before ? second / 3 : 0) + pass) m.waits = true;
    Vec3 at = he.meets_ball;
    if (comes_across()) stands_beside(at, pass);
    if (m.waits == 0) return at;
    m.at_edge = meets_at_edge(his, at);
    return m.at_edge != 0 && m.beside == 0 ? there : at;
  }
  // It rolls or flies past him, outside his area, rather across the pitch than along it.
  bool comes_across() const {
    const float aside = off(ball_way, b.kept.from_ball[static_cast<size_t>(v.place.player)]);
    return aside > 5.0f && std::fabs(he.place.x) > pitch.penalty_area_x && aside < 90.0f && ((ball_way > 45.0f && ball_way < 135.0f) || (ball_way > 225.0f && ball_way < 315.0f)) &&
           kmh_from(level(b.ball.step(0, rate), {}), rate) > 10.0f;
  }
  // From which of his hands, as he faces now, the ball is there with him.
  Vec3 hand_beside(const Vec3& place) const {   // 0x140A6D560
    constexpr float kAside = 0.8999990224838257f, kHigh = 0.11550000309944153f, kAhead = 0.2999995946884155f;
    const Vec3 one = place - math::turned({kAside, kHigh, kAhead}, he.facing), two = place - math::turned({-kAside, kHigh, kAhead}, he.facing);
    return level_squared(he.place, two) <= level_squared(he.place, one) ? two : one;
  }
  void stands_beside(Vec3& at, int32_t pass) {
    const int32_t spare = before ? 0 : second / 24;
    if (before) pass = frames_to_pass(b.ball, m.beside_ball);
    Vec3 meets = before ? m.beside_ball : ball(pass), stands = hand_beside(meets);
    if (const int32_t needs = frames_to(stands, true); spare + needs >= pass) {
      if (needs >= BallPath::kPoints) return;
      meets = ball(needs), stands = hand_beside(meets);
      if (spare + frames_to(stands, true) >= needs) return;
    }
    m.waits = m.beside = o.lets_come = true, m.beside_ball = meets, at = stands;
  }

  Vec3 kept_in(Vec3 at) const {
    keep_before_line(at);
    if (std::fabs(he.place.x) > pitch.goal.line) {   // out of the goal first
      const float way = turned_towards(attack, direction(he.place, at), 30.0f);
      at = he.place;
      go(at, way, 2.0f);
    }
    return he.action == kGetsReady && (he.played <= v.first_exit || v.first_exit == 0) ? he.place : at;
  }

  // 0x1409D36B0
  void bends() {
    if (level_squared(he.place, o.target) < 0.1f) return;
    if (const auto corner = covers_goal()) return lead_over(*corner);
    const float to_target = direction(goal(), o.target), aside = off(attack, to_target);
    const bool angled = !(aside < 35.0f) && !(aside > 70.0f) && !(off(attack, direction(he.place, b.next_place)) < 70.0f);
    if (const auto corner = !is_player(b.owner) && angled ? out_of_goal() : keeps_running()) lead_over(*corner);
  }
  void lead_over(const Vec3& corner) { const auto on_ground = [](const Vec3& p) { return Vec3{p.x, 0.0f, p.z}; }; o.corners = 3, o.corner = {on_ground(he.place), on_ground(corner), on_ground(o.target)}; }

  // He goes back between the ball and the goal before he goes for it, when he is off that line or on the wrong side of it.
  std::optional<Vec3> covers_goal() const {
    const float to_goal = direction(b.next_place, goal()), opening = off(to_goal, direction(b.next_place, {goal().x, 0.0f, pitch.goal.half_width}) + 5.0f);
    const bool open = opening > 3.5f && off(direction(b.next_place, he.place), to_goal) > opening;
    if (others[0].frames >= own_frames() || !(open || (level(he.place, m.on_line) > 1.5f && sign(ball().z) * sign(o.target.z) > 0.0f))) return {};
    Vec3 at = o.target;
    go(at, direction(o.target, goal(1.0f)), level(he.place, o.target) * 0.5f);
    const float runs = direction(he.place, next_point(v.place.way)), way = direction(he.place, at);
    if (off(runs, way) > 90.0f) {
      const float metres = level(he.place, at);
      at = he.place;
      go(at, turned_towards(runs, way, 90.0f), metres);
    }
    keep_before_line(at);
    return at;
  }
  // The next man of the match is almost at it: he comes a little more along his line.
  std::optional<Vec3> out_of_goal() const {
    if (!is_player(b.next) || b.next == v.place.player || b.frames_of(b.next) > rate) return {};
    const Vec3 &from = he.place, &to = o.target;
    Vec3 at{from.x * 0.6f + to.x * 0.39999998f, from.y * 0.6f + to.y * 0.39999998f, from.z * 0.6f + to.z * 0.39999998f};
    at.x += sign(to.x) * 0.9f;
    if (std::fabs(at.x) > std::fabs(from.x) && std::fabs(from.x) > std::fabs(to.x)) at.x = from.x;
    return at;
  }
  // He runs across the way that he has to go.
  std::optional<Vec3> keeps_running() const {
    const float metres = level(he.place, o.target), by = turn_between(own_way(), direction(he.place, o.target)), turn = std::fabs(by);
    if (metres < 0.1f || turn < 85.0f || turn > 120.0f || !(kmh_from(math::length(step_if_moves(he.step, he.gait, rate)), rate) > 11.0f)) return {};
    Vec3 at = he.place;
    go_on(at, own_way() + sign(by) * 85.0f, metres);
    keep_before_line(at);
    return at;
  }

  // 0x1409D45E0
  void goes(int32_t action, int32_t pace) { o.action = action, o.pace = pace; }
  void how_fast() {
    goes(kWatches, 3);
    // It is behind him on its way to the goal.
    if (b.kept.goal_squared(v.place.player, -side) > b.kept.goal(-side).ball_squared && listed_squared() > 9.0f && off(ball_way, b.kept.goal(-side).ball_way) < 90.0f &&
        off(ball_way, attack + 180.0f) < 90.0f && !high)
      return goes(kRuns, 4);
    const auto outside = [&](const Vec3& at) { return pitch.penalty_area_x > -side * at.x || std::fabs(at.z) > pitch.penalty_area_half_width; };
    if (outside(he.place) || outside(o.target)) return m.waits != 0 ? waits_outside() : runs_outside();
    if (high) return under_high_ball_fast();
    in_area();
  }

  void waits_outside() {
    goes(kRuns, 2);
    const float far = level(he.place, o.target);
    if (off(ball_way, own_way()) > 60.0f || off(listed_to_ball, he.facing) > 60.0f) o.pace = far > 1.5f ? 3 : 2;
    if ((m.beside != 0 || m.at_edge != 0) && far < 3.0f) o.action = kWatches;
  }
  void runs_outside() {
    goes(kRuns, 4);
    if (level_squared(he.place, o.target) < 12.25f && own_frames() > rate * 0.5f && math::length(b.ball.velocity) * 3.6f > 25.0f && off(ball_way, listed_to_ball) > 140.0f) o.pace = 3;
  }

  void under_high_ball_fast() {
    if (m.stage == 0) {
      m.stage = 1;
      const int32_t needs = ask.frames_to(o.target, 4, false, true) + static_cast<int32_t>(rate * 0.25f) + (second >> 1);
      m.down = frames_down(b, v.place.player), m.has_time = m.down > needs;
    } else if (m.down != 0) {
      --m.down;
    }
    const float far = level(he.place, o.target), squared = level_squared(he.place, o.target), frames = static_cast<float>(m.down);
    goes(kRuns, 4);
    if (m.has_time != 0) {
      const float less = pace_now == 4 ? 0.5f : 0.0f;
      if (far <= 2.1f - less) goes(kWatches, far > 1.5f - less ? 3 : 2);
      else o.pace = 3;
    } else {
      under_it_in_time(squared, frames);
      if (off(direction(he.place, o.target), listed_to_ball) > 90.0f && o.pace <= 2) o.action = kWatches;
    }
    // The original adds metres per second to metres per frame.
    const float reach = std::fmin(5.0f, (own_kmh() * 0.2777778f + per_frame(13.5f, rate)) * 0.5f * frames);
    if (v.may_handle && (rate * 0.83f > frames || (reach * reach > squared && rate > frames)) && o.pace != 4) o.action = kWatches;
  }
  void under_it_in_time(float squared, float frames) {
    const Vec3 rests = he.place + v.place.stops;
    const float run = covers(kRun, frames), half = run * 0.5f, most = run * 0.9f, sprint = covers(kSprint, frames);
    if (level(o.target, rests) < 0.24f) {
      o.pace = 0;
    } else if (half * half >= squared) {
      o.pace = 1;
    } else if (most * most >= squared) {
      o.pace = m.down > second && off(direction(he.place, o.target), listed_to_ball) < 90.0f ? 3 : 2;
    } else if (sprint * sprint < squared) {
      if (!(squared > 6.25f)) goes(kWatches, 3);
    } else if (m.down <= (own_kmh() >= 22.0f ? second / 3 : 0) + ((3 * second) >> 1)) {
      o.pace = 3;
    }
  }

  void in_area() {
    const auto pass = static_cast<float>(frames_to_pass(b.ball, o.target));
    o.pace = 4;
    if (is_player(b.owner)) with_owner(player(b.owner), pass);
    else if (m.waits != 0) waits_in_area();
    else if (!is_player(b.next) || is_mate(b.next) || others[0].frames > own_frames() || others[0].frames > rate * 0.6f) o.action = kRuns;
    if (!is_player(b.owner) && v.may_handle && own_frames() < rate * 0.83f && !v.place.beaten && !ask.others_first()) picks_it_up();

    const int32_t kicker = is_player(b.owner) ? b.owner : is_player(b.next) && !is_mate(b.next) ? b.next : others[0].player;
    if (is_player(kicker)) if (const BoardPlayer& o_ = player(kicker); (o_.action == kShoots || o_.action == kSkill) && o_.played != 0 && o_.before_touch()) o.action = kWatches;
    if (v.comes_at_once) return goes(kRuns, 4);
    if (o.pace == 4 && o.action != kWatches) slows_down();
  }
  void with_owner(const BoardPlayer& he_has, float pass) {
    o.action = kWatches;
    if (is_mate(b.owner)) return goes(kRuns, 3);
    if (others[0].frames > pass) return;
    if (listed_squared() > 49.0f) return void(o.action = kRuns);
    if (sends_ball(he_has.action)) return;
    if (he_has.action == kRunsWithBall && he_has.before_touch() ? static_cast<float>(he_has.glides) > rate * 0.4f : others[0].frames > rate * 0.6f) o.action = kRuns;
  }
  void waits_in_area() {
    goes(kRuns, 2);
    const float far = level(he.place, o.target);
    if (off(ball_way, own_way()) > 60.0f || off(listed_to_ball, he.facing) > 60.0f) o.pace = far > 3.0f ? 4 : far > 1.5f ? 3 : far > 0.5f ? 2 : 1;
    if ((m.beside != 0 || m.at_edge != 0) && far < 3.0f) o.action = kWatches;
  }
  void picks_it_up() {
    const float faces = off(he.facing, to_ball);
    if (faces < 15.0f && off(ball_way, to_ball) > 170.0f) return goes(kWatches, std::min(o.pace, 3));
    if (off(ball_way, own_way()) < 80.0f && faces > 80.0f && off(ball_way, to_ball) < 80.0f) goes(kWatches, 3);
  }
  // Near the ball he does not sprint, unless he runs with it or meets it square.
  void slows_down() {
    const float along = off(ball_way, direction(he.place, o.target)), far = level(he.place, o.target);
    if ((off(he.facing, listed_to_ball) < 60.0f && along < 60.0f) || (along > 80.0f && along < 100.0f)) return;
    if (std::sqrt(listed_squared()) < 3.0f || (far < 4.0f && own_kmh() > 22.0f) || far < 3.0f) o.pace = 3;
  }

  // 0x1409D1860
  Vec3 looks_at() const {
    if (v.reaction > 0) return v.place.looks_at;
    if (level_squared(he.place, o.target) < 0.25f) return ball();
    Vec3 at = ball(10 * second / 48);
    if (high) {
      const float to_next = direction(he.place, b.next_place), between = off(to_next, to_ball);
      if (between > 120.0f) return beside_high_ball();
      if (between < 90.0f) at.x = at.x * 0.1f + b.next_place.x * 0.9f, at.z = b.next_place.z * 0.9f + at.z * 0.1f;
    } else if (is_player(b.next) && !is_mate(b.next) && player(b.next).before_touch()) {
      return ball(player(b.next).rest());
    }
    if (off(he.facing, direction(he.place, ball(second >> 2))) < 45.0f && off(he.facing, listed_to_ball) > 30.0f && angle(ball_way, he.facing) > 45.0f) {
      at = he.place;
      go_on(at, turned_towards(he.facing, ball_way + 180.0f, 90.0f), 10.0f);
    }
    return at;
  }
  Vec3 beside_high_ball() const {
    const float to_target = direction(he.place, o.target), most = level(he.place, o.target) > 1.5f && rate * 0.83f > static_cast<float>(m.down) ? 75.0f : 45.0f;
    const float one = turned_round(to_ball, to_target, most), two = turned_round(to_ball, to_target, -most), aside = off(he.facing, attack), turns = turned_towards(he.facing, attack, aside > 1.0f ? aside - 1.0f : aside);
    Vec3 at = he.place;
    go(at, off(two, turns) <= off(one, turns) ? two : one, 10.0f);
    return at;
  }

  const KeeperPressView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const std::array<Arrival, 11>&own, &others;   // who is first at the ball
  const PitchMeasures& pitch;
  KeeperQuestions& ask;
  KeeperPressMemory& m;
  const float side, rate;
  const int32_t second;                         // frames of it
  const float attack, to_ball;
  const float listed_to_ball;                   // the same as the match keeps it
  const float ball_way;
  const int32_t pace_now;
  const bool before;                            // he let it come in the last frame
  const bool high;
  KeeperPressOrder o;
};

}  // namespace

KeeperPressOrder press_ball(const KeeperPressView& v, KeeperQuestions& ask, KeeperPressMemory& m) { return Pressing(v, ask, m).order(); }

}  // namespace pes::match
