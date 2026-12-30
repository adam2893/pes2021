#include "match/keeper_run.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/high_ball.h"
#include "match/next_play.h"

namespace pes::match {
namespace {

using math::turn;
using math::wrapped_degrees;

constexpr int32_t kLast = BallPath::kPoints - 1;
constexpr int32_t kRuns = 2, kWatches = 3;                       // KeeperPlaceOrder::action, BoardPlayer::action
constexpr int32_t kSeesOff = 71;                                 // BoardPlayer::action
constexpr int32_t kShot = 5, kFreeKick = 5, kPenalty = 6;        // KeeperRunView::touch
constexpr auto kSavingMove = static_cast<int32_t>(KeeperTask::saving_move);
constexpr auto kCatches = static_cast<int32_t>(KeeperTask::catches), kPunches = static_cast<int32_t>(KeeperTask::punches), kDeflects = static_cast<int32_t>(KeeperTask::deflects);
constexpr float kSprint = 22.5f, kRun = 32.7f;                   // seconds for 100 m, 0x140A756F0
constexpr float kRunKmh = 16.0f;

float off(float a, float b) { return std::fabs(turn(a, b)); }
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }

// What the plan and the run share.
class Sight {
 public:
  explicit Sight(const KeeperRunView& view)
      : v(view), b(view.board), he(b.players.at(static_cast<size_t>(view.player))), line(b.pitch.goal.line), second(static_cast<int32_t>(b.rate)), body(static_cast<float>(he.height_cm) * 0.01f / 1.8f),
        to_ball(wrapped_degrees(direction(ball(0), he.place) + 180.0f)) {}

 protected:
  const Vec3& ball(int32_t n) const { return b.ball.point(n).position; }
  float height(int32_t part) const { return kBodyHeights[static_cast<size_t>(part)] * body; }
  Vec3 own_goal() const { return {-v.attack_side * line, 0.0f, 0.0f}; }
  float forty_eighths(int32_t frames) const { return static_cast<float>(frames) * 48.0f / static_cast<float>(second); }
  float covers(int32_t frames, float per_hundred) const { return 100.0f / (b.rate * per_hundred) * static_cast<float>(frames); }   // metres

  const KeeperRunView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const float line;
  const int32_t second;                      // frames of it
  const float body, to_ball;
};

class Planner : Sight {
 public:
  Planner(const KeeperRunView& view, KeeperRunQuestions& questions, SavingRun& plan) : Sight(view), ask(questions), run(plan) {}

  void plan() {
    look_again();
    if (!run.valid && !v.dips && comes_over_him()) {
      run.valid = true, run.to = v.meets, run.waits = forty_eighths(1), run.touch_frame = v.touch.frame;
      return;
    }
    if (run.valid) {   // he is there, and the ball is about to be past him
      if (level_squared(run.to, he.place) < 0.5f && off(to_ball, direction(he.place, ball(second >> 1))) > 90.0f) run.waits = 0.0f;
      return;
    }
    run.valid = find();
    // While he runs elsewhere he goes on looking.
    if ((v.way.pace_now() != 0 ? v.way.pace_now() >= 2 : kmh_from(length(he.expected), b.rate) >= 5.0f) && off(direction(he.place, v.way.end), direction(he.place, run.to)) > 30.0f) run.valid = false, run.waits = forty_eighths(1);
    run.touch_frame = v.touch.frame;
  }

 private:
  // Whether the plan of the frame before still holds.
  void look_again() {
    if (he.work != kSavingMove && !run.begun) {
      run = {};
    } else if (v.dips) {
      if (run.again != 0) --run.again;
      else run.valid = false, run.again = static_cast<int32_t>(b.rate * 0.2f + 0.5f);
    } else if (is_player(b.owner) || run.touch_frame != v.touch.frame) {
      run.valid = false;
    } else if (run.valid && v.way.pace_now() >= 3 && off(direction(he.place, v.way.end), math::direction_degrees(he.step)) > 30.0f) {
      run.valid = false;
    }
  }
  bool comes_over_him() const {
    return static_cast<float>(v.soon) > b.rate && level_squared(own_goal(), v.meets) > level_squared(own_goal(), he.place) && !ask.others_first() && stays_high(b, v.player);
  }

  // The first point of its flight that he can do something about.
  bool find() {
    const PitchMeasures& pitch = b.pitch;
    const float from_goal = wrapped_degrees(direction(ball(0), own_goal()) + 180.0f), back = v.attack_side > 0.0f ? 270.0f : 90.0f;
    const int32_t late = he.action == kSeesOff ? static_cast<int32_t>(b.rate * 0.2f) : 0;
    Vec3 at = ball(0), step = b.ball.step(0, b.rate);
    int32_t past = BallPath::kPoints;        // since when it is no longer before him
    for (int32_t n = 1; n <= kLast; ++n) {
      if (v.dips) {                          // as if it did not touch the ground
        step.y -= 9.8f / (b.rate * b.rate);
        at = at + step;
      } else {
        at = ball(n);
      }
      const float x = std::fabs(at.x);
      if (pitch.penalty_area_x + 1.0f > x) continue;
      if (x > line - 0.3f && pitch.goal_area_half_width > std::fabs(at.z)) {
        if (x > line && at.y > pitch.goal.height + 0.3f) return run.to = at, true;
        if (height(11) + 0.1f > at.y) return comes_to_him(at, n), true;
      }
      const float way = direction(he.place, at), aside = off(from_goal, way), far = level_squared(he.place, at);
      if (aside > 80.0f) past = std::min(past, n);
      else if (far >= 0.48999998f) continue;
      if (height(10) <= at.y) continue;
      if ((aside > 150.0f || off(back, way) < 45.0f) && at.y > height(9) && far > 1.6899998f && std::abs(n - past) > second >> 3) return flies_past(at, n, late), true;
      if (x > line - 0.3f) at = ball(--n);
      return comes_to_him(at, n), true;
    }
    return false;
  }

  // When it is over his line, from frame n on.
  std::optional<int32_t> crosses_line(int32_t n) const {
    if (!(std::fabs(ball(kLast).x) > line)) return {};
    for (; n <= kLast; ++n) if (std::fabs(ball(n).x) > line - (b.pitch.goal.half_width - std::fabs(ball(n).z) <= 1.2f ? 0.8f : 0.0f)) return n;
    return {};
  }
  int32_t third() const { return static_cast<int32_t>(b.rate / 3.0f); }
  int32_t look() const { return static_cast<int32_t>(b.rate * 1.1f); }
  void goes(const Vec3& to, int32_t stage, float waits) { run.to = to, run.stage = stage, run.waits = waits; }
  SaveFrom arrives(const Vec3& place, float facing, int32_t pace) const {
    SaveFrom from{.place = place, .facing = facing, .gait = pace};
    go(from.step, direction(he.place, place), per_frame(kRunKmh, b.rate));
    return from;
  }

  // 0x14210BE70
  void comes_to_him(const Vec3& meets, int32_t n) {
    int32_t last = look();
    if (const auto crosses = crosses_line(n)) last = *crosses, run.meets = ball(last);
    int32_t there = ask.frames_to(meets, 3, true, true);
    float metres = level(he.place, meets);
    run.stage = 1;
    if (there + third() < n || !(metres >= 2.5f)) return in_time(meets, n, there, last);

    // He stops short of it, the more so the later he would be.
    const float lost = covers(std::max(0, there - n), kSprint), most = body * 3.8f, shorter = between(body * 0.45f, body * 0.9f, 85.0f);
    const auto within = [&](float from, float to) { return between(body * from, body * to, 85.0f) > lost; };
    if (!within(0.9f, 1.55f)) {
      if (within(1.55f, 2.05f)) metres = std::fmax(1.0f, metres - shorter);
      else if (within(2.05f, 3.8f) || most > lost) metres -= shorter;
    }
    if (lost >= most + 1.0f || n < 10 * second / 48) {
      const Vec3 &end = ball(last), &goes_by = he.meets_ball;
      const bool nearer = ask.frames_to(end, 3, false, true) < last && std::fabs(end.x) > std::fabs(goes_by.x);
      return goes(nearer ? goes_by : end, 3, forty_eighths(static_cast<int32_t>(b.frames_of(v.player)) - third()));
    }
    const int32_t pace = metres < 0.0f ? 0 : 3;
    Vec3 place = he.place;
    go(place, direction(he.place, meets), std::max(metres, 0.0f));
    there = std::min(ask.frames_to(place, pace, false, true), kLast);
    if (saves_from(arrives(place, direction(he.place, v.looks_at), pace), there, last) || run.then != 0) return;   // the second also of an older plan

    const int32_t late = std::max(0, there - n), sprints = ask.frames_to(ball(last), 4, true, false);
    if (there < second && late < 12 * second / 10) return goes(meets, 1, forty_eighths(1));
    if ((last <= there + second / 3 || last <= second) && (last <= static_cast<int32_t>(b.rate * 2.8f) || late <= second >> 1)) {
      const SavePlan::Catch now = ask.catches_now(last);
      if (now.settled || now.frame > 0) return goes(meets, 1, forty_eighths(now.frame));
      return goes(meets, 3, forty_eighths(1));
    }
    if (sprints + second / 3 < last) return goes(ball(last), 1, forty_eighths(sprints - 1));
    goes(ball(last), 5, forty_eighths(1));
  }

  // The save that he could make from there, a catch before a punch before a parry.
  bool saves_from(const SaveFrom& from, int32_t there, int32_t last) {
    const auto will = [&](int32_t save, int32_t meets, int32_t begins) { return run.then = save, run.to = from.place, run.meets = ball(there + meets), run.waits = forty_eighths(there + begins), true; };
    const LaterCatch c = ask.catches(from, there, last);
    if (c.can) return will(kCatches, c.frame, -2);
    if (c.frame > 0) return will(kCatches, c.meets, c.frame - 2);
    if (c.beaten) return false;
    if (const SaveChance p = ask.punches(from, there, last); p.can || p.frame > 0) return p.can ? will(kPunches, p.frame, -1) : will(kPunches, c.meets, p.frame - 1);
    if (const SaveChance p = ask.parries(from, there, last); p.can || p.frame > 0) return p.can ? will(kDeflects, p.frame, -2) : will(kDeflects, c.meets, p.frame - 2);
    return false;
  }

  // He is there before the ball, or near enough.
  void in_time(const Vec3& meets, int32_t n, int32_t there, int32_t last) {
    const int32_t rest = n - there - third(), half = second >> 1;
    const bool pressed = std::ranges::any_of(b.opponents_of(v.player), [&](const BoardPlayer& o) { return level_squared(meets, o.place) < 64.0f; });
    run.to = meets;
    if (pressed || n + second > static_cast<int32_t>(b.others_of(v.player)[0].frames)) {
      run.stage = 2;
      if (const int32_t later = n + half - rest; rest > half && later <= kLast && height(11) + 0.1f > ball(later).y) run.to = ball(later);
      return;
    }
    if (meets.y <= height(6) || rest <= 0) return goes(meets, 2, forty_eighths(1));
    // It is still high: he may wait until it has come down.
    const auto most = static_cast<uint8_t>(rest - half);
    for (int32_t k = n; k - n <= most && k <= kLast; ++k) {
      if (k < last && height(6) < ball(k).y) continue;
      if (third() + ask.frames_to(ball(k), 3, true, true) + half < n) run.to = ball(k), run.waits = forty_eighths(1);
      break;
    }
  }

  // 0x14210B890
  void flies_past(const Vec3& meets, int32_t n, int32_t late) {
    int32_t there = late + ask.frames_to(meets, 3, true, true);
    if (there + third() < n || n < second / 10) return goes(meets, 1, forty_eighths(there - 1));
    there = late + ask.frames_to(meets, 4, true, false);
    if (there + static_cast<int32_t>(b.rate * 0.4f) < n) return goes(meets, 3, forty_eighths(there - 1));
    const int32_t last = crosses_line(n).value_or(look());
    there = std::min(there, kLast);
    const SaveChance parry = ask.parries(arrives(meets, direction(he.place, meets), 4), there, last);
    if (!parry.can && parry.frame <= 0) return goes(ball(last), 3, forty_eighths(1));
    run.then = kDeflects, run.meets = ball(there + (parry.can ? parry.frame : 0));
    goes(meets, 3, forty_eighths(there + (parry.can ? 0 : parry.frame) - 1));
  }

  KeeperRunQuestions& ask;
  SavingRun& run;
};

class RunsForSave : Sight {
 public:
  RunsForSave(const KeeperRunView& view, const SavingRun& plan, int32_t& past) : Sight(view), run(plan), lets_past(past), left(static_cast<int32_t>(b.rate * plan.waits / 48.0f)) {}

  KeeperPlaceOrder order() {
    KeeperPlaceOrder o{.action = kWatches, .target = target(), .look_at = looks_at(), .pace = 3};
    const float far = level(he.place, o.target);
    how_fast(o, far);
    if (o.pace <= 2 && far >= 3.0f && off(direction(he.place, o.target), math::direction_degrees(he.expected)) >= 10.0f) o.pace = 3;
    return o;
  }

 private:
  Vec3 target() {   // 0x1409E77E0
    Vec3 to = run.to;
    const int32_t then = left < 0 || left > kLast ? kLast : left;
    if (ball(then).y > height(8)) go(to, math::direction_degrees(b.ball.step(0, b.rate)), 0.2f);
    if (std::fabs(to.x) > line - kBallRadius * 2.0f) to.x = (line - kBallRadius) * sign(to.x);
    if (angle(he.facing, direction(he.place, own_goal())) < 45.0f) return to;
    if (!stays_high(b, v.player)) {
      const int32_t arrives = static_cast<int32_t>(b.frames_of(v.player)), early = arrives - 2 * second / 3;
      if (lets_past == 0 && level(he.place, to) < 0.3f && left <= 0 && early > 0 && off(to_ball, he.facing) < 5.0f) lets_past = 1;
      if (lets_past != 0) return comes_into_area(early);
    }
    if (he.action != kSeesOff) return to;
    // Between a ball that goes past the post and the post he stays where he is. The original always takes the goal at one end, whichever is his.
    const Vec3 post{line, 0.0f, b.pitch.goal.half_width * sign(he.place.z)};
    const float way = direction(he.place, to);
    if (level(he.place, post) >= 1.5f || off(direction(he.place, post), way) >= 45.0f) {
      if (const float side = angle(he.facing, way); side >= 60.0f && side <= 120.0f) return to;
    }
    return he.place;
  }
  // Where the ball is in the area from frame n on, before it is at his place.
  Vec3 comes_into_area(int32_t n) const {
    const int32_t until = frames_to_pass(b.ball, he.place);
    if (n < 0) return he.place;
    for (; n <= kLast && n < until; ++n) if (std::fabs(ball(n).x) >= b.pitch.penalty_area_x + 1.0f) return ball(n);
    return he.place;
  }

  void how_fast(KeeperPlaceOrder& o, float far) {   // 0x1409E80F0
    const int32_t wait = std::max(0, left);
    if (run.stage == 2) {
      const float now = v.way.pace_now() == 4 ? 1.0f : 0.0f;
      o.pace = far > 3.0f - now ? 4 : far > 1.5f - now ? 3 : far > 0.8f ? 2 : 1;
      return;
    }
    if (run.stage == 5) {
      if (far >= 2.0f) o.action = kRuns, o.pace = 4;
      return;
    }
    if (run.stage == 3) {
      o.action = kRuns, o.pace = 4;
      if (wait == 0 ? far > 2.0f : wait > static_cast<int32_t>(b.rate * 0.6f)) return;
    }
    if (wait > second && covers(wait, kRun) >= far && far < 1.0f) return void(o.pace = 1);
    if (wait > second && covers(wait, kSprint) >= far && far < 2.0f) return void(o.pace = 2);
    if (far <= 1.0f) return void(o.pace = far > 0.6f ? 2 : 1);
    if (wait > second || (wait == 0 && b.frames_of(v.player) > static_cast<float>(second) * 0.95f)) return void((o.action = kRuns, o.pace = 4));
    if (far >= 4.0f && (wait > 3 * second / 5 || wait == 0)) o.action = kRuns, o.pace = 3;
  }

  Vec3 looks_at() const {   // 0x1409E75E0
    if (v.no_steps || v.touch.restart == kPenalty) return {};
    if (!run.valid) return v.touch.kind == kShot && v.touch.restart == kFreeKick ? Vec3{} : ball(0);
    const bool comes = level(he.place, run.meets) < 0.5f && off(wrapped_degrees(to_ball - 180.0f), math::direction_degrees(b.ball.step(0, b.rate))) < 8.0f;
    return comes || run.touch_frame == b.frame ? ball(0) : v.looks_at;
  }

  const SavingRun& run;
  int32_t& lets_past;
  const int32_t left;                        // frames until his save begins
};

}  // namespace

void plan_saving_run(const KeeperRunView& v, KeeperRunQuestions& ask, SavingRun& run) { Planner(v, ask, run).plan(); }
KeeperPlaceOrder saving_run(const KeeperRunView& v, const SavingRun& run, int32_t& lets_past) { return RunsForSave(v, run, lets_past).order(); }
bool run_eases_off(const Vec3& place, const Vec3& target) { return level_squared(place, target) <= 0.25f; }

}  // namespace pes::match
