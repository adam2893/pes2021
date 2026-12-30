#include "match/keeper_work.h"

#include <cmath>

#include "match/action_groups.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kShot = 5, kHandled = 8, kPenalty = 6;     // kinds of touch; a kind of restart
constexpr int32_t kRuns = 3, kPunts = 65, kThrows = 66, kDropsBall = 68;

struct Work {
  explicit Work(const KeeperWorkView& view) : w(view), v(view.mind), b(v.asks.board), he(b.players.at(static_cast<size_t>(v.asks.player))) {}

  const KeeperWorkView& w;
  const KeeperMindView& v;
  const MatchBoard& b;
  const BoardPlayer& he;

  bool in(KeeperTask task) const { return he.work == static_cast<int32_t>(task); }
  bool saves() const { return saves_or_picks_up(he.action); }
  // In every n-th frame, not all players in the same one.
  bool turn_of(int32_t n) const { return b.frame % n == v.asks.player % n; }

  bool thinks(const SavingRun& run) const {
    if (v.asks.steered && he.work != 51 && !in(KeeperTask::presses_outside) && !in(KeeperTask::presses)) return true;
    if ((b.phase == 3 && v.taker == v.asks.player) || b.phase == 2 || w.thinks_always || !w.thought_before || v.busy) return true;
    if (in(KeeperTask::waits) && v.asks.reaction == 0) return true;
    const auto since = static_cast<uint32_t>(b.frame - v.touch.frame);
    if (since <= 1 && !saves() && !in(KeeperTask::clears)) return false;
    if (he.action == kThrows || he.action == kPunts || (in(KeeperTask::punts) && he.action == kRuns)) return true;
    const bool comes = in(KeeperTask::saving_move) || in(KeeperTask::presses) || run.begun;
    const float far = level_squared(he.place, b.next_place);
    if (!saves() && he.action != kGetsReady && !comes) {
      if (w.wakes || in(KeeperTask::after_catch) || v.no_steps) return true;
      const float x = b.next_place.x;
      const auto rate = static_cast<int32_t>(b.rate);
      if (!(std::fabs(x) >= b.pitch.goal.line / 3.0f) || (x >= 0.0f ? 1.0f : -1.0f) == v.attack_side) return turn_of(rate / 5);
      if (v.touch.kind == kShot || std::sqrt(far) < 5.0f) return true;
      return turn_of(static_cast<float>(3 * rate) <= b.frames_of(v.asks.player) ? 2 : 1);
    }
    if (!v.touch.his && std::abs(v.touch.frame - b.frame) <= 1) return true;
    if (v.touch.kind == kShot || comes || w.watchful || (saves() && he.touch < he.played) || !(far >= 42.25f)) return true;
    if (v.asks.from_ball_squared >= 900.0f) return turn_of(9);
    const float to_him = b.kept.from_ball[static_cast<size_t>(v.asks.player)];
    if (std::fabs(turn_between(to_him, math::direction_degrees(b.ball.step(0, b.rate)))) < 45.0f || std::fabs(turn_between(to_him, math::direction_degrees(he.expected))) > 135.0f) return true;
    return turn_of(9);
  }

  // 0x140509E50; for a work without an action of its own everything belongs.
  bool belongs() const {
    switch (static_cast<KeeperTask>(he.work)) {
      case KeeperTask::catches: return he.action == 56;
      case KeeperTask::punches: return he.action == 57;
      case KeeperTask::deflects: case KeeperTask::blocks_late: return he.action == 58;
      case KeeperTask::blocks: return he.action == 61;
      case KeeperTask::scoops_out: return he.action == 60;
      case KeeperTask::snaps_under: return he.action == 59;
      default: return true;
    }
  }
  bool punting() const { return he.touch == 0 || !w.throw_over; }

  // He is in the middle of it.
  bool goes_on() const {
    if (!saves() && he.action != kThrows && !in(KeeperTask::ready) && !in(KeeperTask::punts)) {
      if (he.action == kPunts) return punting();
      if (in(KeeperTask::drops_ball) && he.action != kDropsBall) return true;
      const bool penalty = v.touch.restart == kPenalty || (b.phase == 3 && v.restarts == kPenalty);
      return penalty && he.action == kRuns && (in(KeeperTask::catches) || in(KeeperTask::deflects) || in(KeeperTask::saves_penalty));
    }
    const bool leaves = leaves_untouched(he.clip);
    if (!belongs() && !leaves) return false;
    if (he.before_touch() || (he.action == kThrows && he.touch == 0)) return true;
    if (he.touch >= he.played && ((in(KeeperTask::snaps_under) && !v.busy) || in(KeeperTask::blocks))) return true;
    if (leaves && (he.action == 0 || he.action == 2 || he.action == kRuns)) return true;
    if (in(KeeperTask::ready) && he.action != kGetsReady) return !w.leaves_ready;
    if (in(KeeperTask::punts) && he.action == kRuns) return true;
    return he.action == kPunts && punting();
  }

  KeeperTask work(KeeperTask decided) const {
    // shortcut: that his next action is already to get ready counts as well as that he does (byte 3 of his action); add it when a case is found.
    const bool at_once = does_at_once(v, decided) || (v.comes_at_once && !v.asks.steered && decided == KeeperTask::presses);
    if (v.asks.reaction != 0 && !at_once && !(decided == KeeperTask::saving_move && (he.action == kGetsReady || in(KeeperTask::saving_move)))) decided = KeeperTask::none;
    if (b.phase == 2) decided = KeeperTask::keeps_place;
    KeeperTask now = w.tactics;
    const bool only_moves = decided == KeeperTask::gets_pass || decided == KeeperTask::presses_outside || decided == KeeperTask::presses || decided == KeeperTask::keeps_place;
    if (decided != KeeperTask::none && (w.claims || now == KeeperTask::none || now == KeeperTask::keeps_place || !only_moves)) now = decided;
    if (goes_on()) now = static_cast<KeeperTask>(he.work);
    // With the ball in his hands he does not kick it from the ground.
    if (v.touch.kind == kHandled && he.action != kDropsBall && now == KeeperTask::clears) now = KeeperTask::punts;
    return v.asks.reaction != 0 && !does_at_once(v, now) ? KeeperTask::waits : now;
  }
};

}  // namespace

bool keeper_thinks(const KeeperWorkView& v, const KeeperMemory& m) { return Work(v).thinks(m.run); }
KeeperTask keeper_work(const KeeperWorkView& v, KeeperTask decided) { return Work(v).work(decided); }

}  // namespace pes::match
