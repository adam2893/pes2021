#include "match/save_request.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "match/action_groups.h"
#include "match/pitch_math.h"
#include "match/save_block.h"
#include "match/save_dive.h"

namespace pes::match {

namespace {

constexpr int32_t byte(int32_t n) { return n & 255; }   // the original keeps these times in bytes: 255 when there is no time left
constexpr int32_t kDived = 5;                          // SaveWork::stage: he cannot catch the penalty and throws himself there
constexpr int32_t kGetsReady = 71, kHopsAside = 1894, kHopsAtFirst = 1642;   // an action; two of its movements

class Request {
 public:
  Request(const SaveSituation& situation, const SaveJudgeView& view, const KeeperDecision& decision, bool may_handle, int32_t last_touch, const PenaltyDive& penalty, SaveWork& work)
      : s(situation), v(view), d(decision), b(view.board), he(b.players.at(static_cast<size_t>(view.player))), rate(static_cast<int32_t>(s.rate)), may_handle(may_handle), last_touch(last_touch), penalty(penalty), w(work) {}

  SaveRequest of_catch();
  SaveRequest of_punch();
  SaveRequest of_parry();
  SaveRequest of_dive();
  SaveRequest of_tackle();
  SaveRequest of_scoop();
  SaveRequest of_snap();
  SaveRequest of_block();
  SaveRequest of_late_block();

 private:
  const Vec3& ball(int32_t n) const { return s.ball.point(n).position; }
  bool meets_at(int32_t n) const { return level(w.meets, ball(n)) < 0.1f; }
  SaveRequest ask(SaveKind kind, int32_t until) const {
    SaveRequest r{.order = SaveOrder{}};
    r.order->kind = kind, r.order->meets = w.meets, r.order->until = until;
    return r;
  }
  void begins(int32_t n) { w.meets = ball(n), ++w.stage; }
  bool at_penalty() const { return (b.phase == 3 && b.restart.kind == kPenaltyRestart) || s.restart == kPenaltyRestart; }
  int32_t frames_to_line() const;
  Vec3 nearest_along_pitch(int32_t& frame) const;
  bool looks_on_whole_way(int32_t& until, bool& leaves);

  const SaveSituation& s;
  const SaveJudgeView& v;
  const KeeperDecision& d;
  const MatchBoard& b;
  const BoardPlayer& he;
  const int32_t rate;
  const bool may_handle;
  const int32_t last_touch;
  const PenaltyDive& penalty;
  SaveWork& w;
};

// The ball has taken another way than he thought. If it leaves the pitch near where he wanted to meet it, he takes it at the line; otherwise he gives up.
// False: it still comes there, or stays on the pitch.
bool Request::looks_on_whole_way(int32_t& until, bool& leaves) {
  const float line = b.pitch.goal.line;
  int32_t at_line = 0;
  for (int32_t n = 1; n < BallPath::kPoints; ++n) {
    const float x = std::fabs(ball(n).x);
    if (x > line) break;
    if (meets_at(n)) return false;
    if (std::fabs(x - line) < 2.0f) at_line = n;
  }
  if (at_line == 0) return false;
  until = 1;
  const Vec3& there = ball(at_line);
  if (level_squared(there, w.meets) < 12.25f) {
    if (std::fabs(w.meets.z) > std::fabs(there.z)) w.meets = there, until = at_line - 1;
  } else {
    leaves = !at_penalty();
  }
  return true;
}

// A shot from the spot: until just before it is at the line, a little earlier beside a post.
int32_t Request::frames_to_line() const {
  const GoalFrame& goal = b.pitch.goal;
  if (std::fabs(ball(BallPath::kPoints - 1).x) > goal.line) {
    for (int32_t n = 0; n < BallPath::kPoints; ++n) {
      if (std::fabs(ball(n).x) > goal.line - (goal.half_width - std::fabs(ball(n).z) <= 1.2f ? 0.8f : 0.0f)) return n;
    }
  }
  return static_cast<int32_t>(s.rate * 1.1f);
}

SaveRequest Request::of_catch() {
  if (w.stage == kDived) return ask(SaveKind::deflects, 0);
  const bool saving = saves_or_picks_up(he.action), again = w.stage == 1 && !saving;
  if (again) w.stage = 0;
  int32_t until = 0;
  bool leaves = false, close = false, other_close = false;
  if (w.stage == 0) {
    int32_t frame = d.frame;
    close = d.close, other_close = d.other_close;
    if (b.staged || s.restart == kPenaltyRestart) {
      const int32_t line = frames_to_line();
      const LaterCatch now = judge_later_catch(s, v, goes_on(s, v, 0), 0, line);
      if (!now.can) return w.meets = ball(line), w.stage = kDived, ask(SaveKind::deflects, byte(line - 1));
      frame = now.frame, close = now.close, other_close = now.other_close;
    }
    until = byte(frame - 1);
    begins(frame);
    w.may_hold = !d.caught_fast, w.began = b.frame;
    if (!again && saving) w.stage = 0;
  } else if (w.stage != 2 || !looks_on_whole_way(until, leaves)) {
    for (int32_t n = 1; n < BallPath::kPoints; ++n) if (meets_at(n)) { until = n - 1; break; }
    if (b.frame - w.began >= 4) w.stage = 2;
  }
  if (d.beaten && rate / 12 + byte(d.beaten_from) < until) leaves = true;
  if (last_touch > w.began) leaves = true;
  SaveRequest r = ask(SaveKind::catches, until);
  r.order->close = close, r.order->other_close = other_close, r.order->may_hold = w.may_hold, r.leaves = leaves;
  return r;
}

SaveRequest Request::of_punch() {
  if (w.stage == 0) {
    w.waits = d.frame;
    begins(d.frame);
    return ask(SaveKind::punches, byte(d.frame - 1));
  }
  w.waits = std::max(0, w.waits - 1);
  const bool there = meets_at(w.waits);
  SaveRequest r = ask(SaveKind::punches, there ? std::max(0, w.waits - 1) : 0);
  r.leaves = !there;
  return r;
}

// Where the ball is as far up the pitch as he stands, or as near to that as it comes before it turns back.
Vec3 Request::nearest_along_pitch(int32_t& frame) const {
  Vec3 nearest;
  float far = 100.0f;
  for (int32_t n = 0, last = static_cast<int32_t>(s.rate * 1.1f); n < last; ++n) {
    const float off = std::fabs(ball(n).x - he.place.x);
    if (!(far > off)) break;
    nearest = ball(n), far = off, frame = n;
  }
  return nearest;
}

// The dive at a penalty, to the side that he has guessed.
SaveRequest Request::of_dive() {
  constexpr float kNear = 1.5f, kBehind = 5.0f;   // metres
  const bool waited = std::exchange(w.waits_there, false) != 0;
  float way = direction(he.place, penalty.towards);
  if (he.action == kGetsReady) {
    if (he.clip == kHopsAside) way = math::direction_degrees(he.expected);
  } else if (waited) {
    way = w.way;
  }
  int32_t until = 0;
  const auto dives = [&] { return w.stage = 2, w.began = b.frame, ask(SaveKind::deflects, byte(until)); };
  if ((way >= 80.0f && way <= 100.0f) || (way >= 260.0f && way <= 280.0f)) {
    for (int32_t n = 0, last = static_cast<int32_t>(s.rate * 1.1f); n < last; ++n) {
      if (level_squared(ball(n), he.place) < kNear * kNear) { w.meets = ball(n), until = n - 1; break; }
    }
    return dives();
  }
  if (he.action == kGetsReady && he.clip == kHopsAtFirst) return {.hops_on = true};
  const std::optional<int32_t> there = meets_on_dive(s, v, way, false);
  if (!there && !waited) return w.meets = dive_point(b, he, way, true), dives();
  const DiveParry parry = parries_on_dive(s, v);
  if (parry.frame) return w.meets = ball(*parry.frame), until = *parry.frame - 1, dives();
  const auto walks = [&] {
    w.way = way, w.waits_there = true;
    return SaveRequest{.walks = SaveRequest::Walk{ball(there.value_or(0)), {he.place.x - (he.place.x < 0.0f ? -kBehind : kBehind), he.place.y, he.place.z}}};
  };
  if ((parry.spare > 0 || penalty.chipped) && last_touch <= b.frame) return walks();
  int32_t beside = 0;
  const Vec3 nearest = nearest_along_pitch(beside);
  w.meets = dive_point(b, he, way, true);
  if (beside < 22 * rate / 48) w.meets = nearest, until = beside - 1;
  else if (last_touch < b.frame || !penalty.chipped) return walks();
  return dives();
}

SaveRequest Request::of_parry() {
  if (w.stage == 0 && at_penalty()) return of_dive();
  if (w.stage == 0) {
    const int32_t n = d.frame > BallPath::kPoints - 1 ? 0 : d.frame;
    begins(n), w.began = b.frame;
    return ask(SaveKind::deflects, byte(n - 1));
  }
  int32_t until = 1;
  bool leaves = false;
  if (w.stage != 2 || !looks_on_whole_way(until, leaves)) {
    const int32_t last = static_cast<int32_t>(s.rate * 1.1f);
    for (int32_t n = 1; n < last; ++n) if (meets_at(n)) { until = n - 1; break; }
    if (b.frame - w.began >= rate / 15) w.stage = 2;
  }
  SaveRequest r = ask(SaveKind::deflects, until);
  r.leaves = leaves;
  return r;
}

// Goes to meet somebody who comes with the ball.
SaveRequest Request::of_tackle() {
  bool close = true;
  if (w.stage == 0) {
    int32_t n = rate / 2;
    Vec3 meets = s.place;
    const float goes = math::direction_degrees(he.expected);
    if (std::fabs(math::turn(s.facing, math::wrapped_degrees(s.from_ball + 180.0f))) > 100.0f) {
      go(meets, math::wrapped_degrees(goes), 2.0f);
    } else {
      const SaveChance chance = judge_tackle(s, v);
      n = chance.can ? chance.frame : 22;
      SaveSituation of = s;
      static_cast<SaveOrder&>(of) = {.kind = SaveKind::catches, .meets = ball(n), .until = n - 1, .close = true};
      of.seen = seen_ball(v.sight, ball(n));
      if (chance.can && try_save(of, v.trial).can) {
        meets = ball(n);
      } else {
        const float far = chance.can ? level(s.place, ball(n)) : 2.0f;
        close = far >= 1.0f;
        go(meets, kmh_from(math::length(he.expected), s.rate) > 8.0f ? goes : s.facing, std::min(far, 2.0f));
        meets.y = std::min(ball(n).y, 0.5f);
      }
    }
    w.meets = meets, w.waits = byte(n), ++w.stage;
  } else {
    w.waits = byte(w.waits - 1);
  }
  if (w.waits < BallPath::kPoints) w.may_hold = true;
  SaveRequest r = ask(SaveKind::catches, byte(w.waits - 1));
  r.order->close = close, r.order->may_hold = w.may_hold;
  return r;
}

SaveRequest Request::of_scoop() {
  bool more_ways = false;
  if (w.stage == 0) {
    if (d.loose && !is_player(b.owner)) return {};
    const int32_t n = !d.loose && d.frame > BallPath::kPoints - 1 ? 0 : d.frame;
    begins(n), w.waits = byte(n - 1), more_ways = d.loose;
  } else if (w.waits > 0 && w.waits < BallPath::kPoints) {
    --w.waits;
  }
  SaveRequest r = ask(SaveKind::scoops_out, w.waits);
  r.order->low_parry = s.rate > b.others_of(v.player)[0].frames, r.order->more_ways = more_ways;
  return r;
}

SaveRequest Request::of_snap() {
  int32_t until = d.frame - 1;
  if (w.stage == 0) w.waits = d.frame, begins(d.frame);
  else until = --w.waits;
  return ask(SaveKind::snaps_under, byte(until));
}

// Where he goes down stays as it was at first; when, and how, he settles anew in every frame.
SaveRequest Request::of_block() {
  const SaveBlock at = place_block(s, v);
  if (w.stage == 0) w.meets = at.meets, w.began = b.frame, ++w.stage;
  SaveRequest r = ask(SaveKind::blocks, byte(at.frame - 1));
  r.order->close = at.close;
  return r;
}

SaveRequest Request::of_late_block() {
  const bool at_first = w.stage == 0;
  int32_t until = 0;
  if (at_first) {
    w.meets = d.late.at, until = w.waits = byte(d.frame - 1), ++w.stage;
    if (level(s.place, w.meets) > 4.0f && w.meets.y > 2.0f) w.meets.y -= 0.5f;
  } else {
    w.waits = byte(w.waits - 1);
  }
  SaveRequest r = ask(SaveKind::deflects, until);
  r.order->late_block = true;
  if (at_first) r.order->close = d.close, r.order->other_close = d.late.other_close, r.order->late_free = d.late.late_free, r.order->plain = !may_handle;
  return r;
}

}  // namespace

SaveRequest ask_for_save(const SaveSituation& s, const SaveJudgeView& v, const KeeperDecision& d, bool may_handle, int32_t last_touch, const PenaltyDive& penalty, SaveWork& work) {
  if (work.task != d.task) work = {.task = d.task};
  Request request(s, v, d, may_handle, last_touch, penalty, work);
  switch (d.task) {
    case KeeperTask::catches: return request.of_catch();
    case KeeperTask::punches: return request.of_punch();
    case KeeperTask::deflects: return request.of_parry();
    case KeeperTask::tackles: return request.of_tackle();
    case KeeperTask::scoops_out: return request.of_scoop();
    case KeeperTask::snaps_under: return request.of_snap();
    case KeeperTask::blocks: return request.of_block();
    case KeeperTask::blocks_late: return request.of_late_block();
    default: return {};
  }
}

}  // namespace pes::match
