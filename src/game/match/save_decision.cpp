#include "match/save_decision.h"

#include <cmath>

#include "match/action_groups.h"

namespace pes::match {
namespace {

constexpr int32_t kAirPass = 8, kSlides = 11, kDribbles = 4, kTraps = 7, kBlocks = 71, kBlocksLate = 72;

constexpr bool plays_ball(int32_t action) { return action >= kDribbles && action <= kTraps; }

// Movements of a save without a touch that he may still leave. 0x140A6E220
constexpr bool leaves_untouched(int32_t clip) {
  return (clip >= 1887 && clip <= 1891) || clip == 1897 || clip == 1898 || clip == 1901 || (clip >= 1905 && clip <= 1933) || clip == 4212 || clip == 4357 || clip == 4358;
}
class Decision {
 public:
  Decision(const SaveDecisionView& view, SaveWays& ways, KeeperDecision& decision)
      : v(view), b(view.board), he(view.board.players[static_cast<size_t>(view.player)]), ways(ways), d(decision), rate(static_cast<int32_t>(view.board.rate)), side(side_of(view.player)) {}

  void decide() {
    look_ahead();
    if (at_the_ball(v.asked_action) && he.clip != 2013) {
      if (v.asked_action != kAirPass) return;
      if (!v.steered) {
        if (const auto kick = ways.clears(last); kick.can) {
          if (!throws_himself_at_line()) clears(kick);
          return;
        }
      }
    }
    if (!v.may_handle) return without_hands();
    if (v.bound) return;
    if (b.phase == 2) {
      const SavePlan& plan = ways.plan(3 * rate, false);
      if (plan.catching.settled) catches(plan, plan.catching.frame);
      return;
    }
    if (b.frames_of(v.player) > static_cast<float>(rate) * 3.0f && !(v.from_ball_squared <= 30.25f)) return from_afar();
    if (!open()) return;
    if (!is_player(b.owner)) return nobody_has_it();
    if (side_of(b.owner) != side || (!passes && (last < rate || (he.work == static_cast<int32_t>(KeeperTask::presses) && last < static_cast<int32_t>(b.rate * 1.5f))))) somebody_has_it();
  }

 private:
  const SaveDecisionView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  SaveWays& ways;
  KeeperDecision& d;
  const int32_t rate;
  const int32_t side;
  int32_t last = 0;        // when the ball crosses his goal line, or 1.1 seconds
  bool passes = false;     // it goes past the goal
  bool beaten = false;     // somebody else gets there first, by the last question that told it

  const Vec3& ball(int32_t frame) const { return b.ball.point(frame).position; }
  bool presses() const { return he.work == static_cast<int32_t>(KeeperTask::presses); }
  bool open() const { return d.task == KeeperTask::none || d.task == KeeperTask::presses || d.task == KeeperTask::saving_move; }
  const Arrival& first(int32_t of) const { return b.arrivals[static_cast<size_t>(of)][0]; }
  const Arrival& first_opponent() const { return first(1 - side); }

  void look_ahead() {
    const GoalFrame& goal = b.pitch.goal;
    last = static_cast<int32_t>(b.rate * 1.1f);
    if (!(std::fabs(ball(BallPath::kPoints - 1).x) > goal.line)) return;
    for (int32_t n = 0; n < BallPath::kPoints; ++n) {
      const Vec3& at = ball(n);
      if (!(std::fabs(at.x) > goal.line - (goal.half_width - std::fabs(at.z) <= 1.2f ? 0.8f : 0.0f))) continue;
      passes = at.y > goal.height + 1.0f || std::fabs(at.z) > goal.half_width + 1.0f;
      last = n;
      return;
    }
  }

  void take(KeeperTask task, int32_t frame) { d.task = task, d.frame = frame & 0xFF; }
  void catches(const SavePlan& plan, int32_t frame) {
    take(KeeperTask::catches, frame);
    d.close = plan.catching.close, d.other_close = plan.catching.other_close;
  }
  void parries(const SavePlan& plan) {
    take(plan.parrying.scoops ? KeeperTask::scoops_out : KeeperTask::deflects, plan.parrying.frame);
    if (plan.parrying.scoops) d.loose = false;
  }
  void clears(const SaveWays::Clearance& kick) { d.task = KeeperTask::clears, d.close = kick.ahead_of_other; }
  bool blocks() {
    if (!ways.blocks()) return false;
    d.task = KeeperTask::blocks;
    return true;
  }
  void blocks_late(const SaveWays::Late& way) {
    take(KeeperTask::blocks_late, way.frame);
    d.close = way.close, d.late = way.block;
  }

  // He was to kick, but the ball rolls behind him towards the goal line: he goes for it with his body.
  bool throws_himself_at_line() {
    const GoalFrame& goal = b.pitch.goal;
    const Vec3& now = ball(0);
    if (!(std::fabs(he.place.x) > goal.line - 1.0f && goal.half_width > std::fabs(he.place.z) && std::fabs(now.x) > goal.line - 1.0f && goal.half_width > std::fabs(now.z))) return false;
    if (!(std::sqrt(v.from_ball_squared) < 1.0f && std::fabs(now.x) > std::fabs(he.place.x) && kmh_from(length(b.ball.step(0, b.rate)), b.rate) > 10.0f)) return false;
    if (d.task != KeeperTask::none || !(he.work == 0 || presses())) return false;
    const auto way = ways.blocks_late();
    if (way.can) blocks_late(way);
    return way.can;
  }

  void without_hands() {
    if (!v.steered) {
      if (const auto kick = ways.clears(last); kick.can) return clears(kick);
      if (ways.makeshift(last)) {
        d.task = KeeperTask::makeshift;
        return;
      }
    }
    if (blocks() || !is_player(b.owner)) return;
    if (const auto way = ways.blocks_late(); way.can) blocks_late(way);
  }

  void from_afar() {
    if (blocks()) return;
    const auto way = ways.blocks_late();
    if (way.can) return blocks_late(way);
    if (ways.sees_off(false, way.frame & 0xFF)) d.task = KeeperTask::sees_off;
  }

  // Another is about to play the ball, but not before his own kick or slide meets it.
  void goes_on(int32_t other, bool when_it_has_a_touch) {
    if (d.task != KeeperTask::none || !(he.action == kAirPass || he.action == kSlides)) return;
    const BoardPlayer& o = b.players[static_cast<size_t>(other)];
    if (!plays_ball(o.action)) return;
    const int32_t rest = when_it_has_a_touch && !(o.touch != 0 && o.touch >= o.played) ? static_cast<int32_t>(b.rate * 0.4f) : o.rest();
    if (he.rest() >= rest) d.task = KeeperTask::clears, d.hurried = true;
  }

  // 0x142113390
  void somebody_has_it() {
    if (v.user) return steered();
    int32_t frame = 0;
    if (const auto way = ways.tackles(); way.can) {
      take(KeeperTask::tackles, way.frame);
    } else {
      const SavePlan& plan = ways.plan(last, passes);
      if (plan.catching.settled) {
        catches(plan, frame = plan.catching.frame);
        if (!ways.keeps_hold(frame & 0xFF) && !passes) {
          frame = plan.parrying.frame;
          if (plan.parrying.settled) parries(plan);
        }
      } else if ((frame = plan.catching.frame) <= 0) {
        if (ball(0).y <= 0.5f) {
          if (const auto way = ways.scoops_loose(); way.can) take(KeeperTask::scoops_out, frame = way.frame), d.loose = true;
        } else {
          frame = plan.punching.frame;
          if (plan.punching.settled) take(KeeperTask::punches, frame);
        }
      }
      if ((d.task == KeeperTask::none || d.task == KeeperTask::presses) && frame <= 0 && !v.steered) {
        if (const auto kick = ways.clears(last); kick.can) clears(kick);
        else if (ways.makeshift(last)) d.task = KeeperTask::makeshift;
      }
    }
    if (open() && !blocks()) {
      if (const auto way = ways.blocks_late(); way.can) blocks_late(way);
    }
    goes_on(b.owner, true);
  }

  void steered() {
    const SavePlan& plan = ways.plan(last, passes);
    if (plan.catching.settled) return catches(plan, plan.catching.frame);
    int32_t frame = plan.catching.frame;
    if (frame > 0) return;
    if (presses()) {
      const auto way = ways.tackles();
      if (way.can) return take(KeeperTask::tackles, way.frame);
      frame = way.frame;
    }
    if (frame > 0) return;
    if (const auto kick = ways.clears(last); kick.can) return clears(kick);
    if (open() && b.players[static_cast<size_t>(b.owner)].action == kDribbles) blocks();
  }

  // 0x1421139A0
  void nobody_has_it() {
    const bool asked_before = ways.planned();
    bool done = false;   // his present save has met the ball, or never will
    if (saves_or_picks_up(he.action)) done = he.played > he.touch || (he.touch == 0 && !leaves_untouched(he.clip));
    const bool stands = he.action == 2 || he.action == 3 || he.action == 55;
    if ((!stands || (he.work >= 67 && he.work <= 75)) && he.action != kBlocks && he.action != kBlocksLate && he.action != kTraps && d.task != KeeperTask::saving_move && !done) {
      if (d.task == KeeperTask::none && (he.action == kAirPass || he.action == kSlides)) {
        if (is_player(b.next) && b.next != v.player && side_of(b.next) != side) goes_on(b.next, false);
      } else if (saves_or_picks_up(he.action)) {
        ways.plan(last, passes);
      }
      return;
    }
    if (!v.steered && v.may_pick_up && ball(0).y < 0.2f && 6500.0f / (b.rate * 3600.0f) > length(b.ball.step(0, b.rate))) {
      const int32_t other = first_opponent().player;
      if (!(is_player(other) && sends_ball(b.players[static_cast<size_t>(other)].action)) && ways.picks_up()) {
        d.task = KeeperTask::picks_up;
        return;
      }
    }
    const SavePlan& plan = ways.plan(last, passes);
    d.beaten = plan.beaten, d.beaten_from = plan.beaten_from & 0xFF;
    if (plan.catching.settled && ways.catches_fast(plan.catching.frame & 0xFF)) {
      catches(plan, plan.catching.frame);
      d.caught_fast = true;
      return;
    }
    beaten = plan.beaten;
    int32_t frame = in_time(chooses(plan));   // later the last answer to the question in how many frames
    if (frame > 0) return while_he_waits(frame);
    // None of the saves: what else could he do?
    if ((!beaten || (presses() && ball(0).y < 0.2f)) && !v.lets_come) {
      const auto way = ways.tackles();
      if (way.can) {
        take(KeeperTask::tackles, way.frame);
        if (!plan.beaten && plan.catching.frame > rate / 2) d.weighed = true;
        return;
      }
      frame = way.frame;
    }
    if (blocks()) return;
    if (!asked_before) {
      const auto way = ways.blocks_late();
      if (way.can) {
        blocks_late(way);
        if (ways.sees_off(true, way.frame & 0xFF)) d.task = KeeperTask::sees_off;
        return;
      }
      frame = way.frame;
    }
    if (!beaten && ways.sees_off(false, frame & 0xFF)) {
      d.task = KeeperTask::sees_off;
      return;
    }
    if (v.steered) return;
    if (const auto kick = ways.clears(last); kick.can) clears(kick);
    else if (ways.makeshift(last)) d.task = KeeperTask::makeshift;
  }

  // The saves, by what suits the speed of the ball. Returns the frame of the way he has chosen or of the one he waits for; 0 or less: none.
  int32_t chooses(const SavePlan& plan) {
    const auto timing = ways.timing(plan.catching.meets);
    int32_t frame = plan.catching.frame;
    if (timing.suits == KeeperTask::catches && (plan.catching.settled || frame > 0)) return catches_or_punches(plan);
    if (timing.suits == KeeperTask::catches || timing.suits == KeeperTask::punches) {
      const auto snap = ways.snaps(passes);
      if (snap.can) {
        take(KeeperTask::snaps_under, snap.frame);
        d.weighed = true;
        return snap.frame;
      }
      if (snap.frame > 0) return snap.frame;
      if (plan.punching.settled) {
        take(KeeperTask::punches, plan.punching.frame);
        return plan.punching.frame;
      }
      frame = plan.punching.frame;
    }
    if (timing.waits != 0 && v.reaction == 0) {
      const auto later = ways.later_catch(timing.waits, last, passes);
      frame = later.frame, beaten = later.beaten;
      if (later.can || (plan.catching.settled && plan.catching.frame > rate / 2)) return frame;
    }
    const auto snap = ways.snaps(passes);
    if (snap.can) {
      take(KeeperTask::snaps_under, snap.frame);
      return snap.frame;
    }
    if (beaten || (passes && !plan.parrying.under_threat && !presses())) return snap.frame;
    beaten = plan.beaten;
    if (plan.parrying.settled && he.action != kTraps) parries(plan);
    return plan.parrying.frame;
  }

  int32_t catches_or_punches(const SavePlan& plan) {
    int32_t frame = plan.catching.frame, kept = 0;   // kept: goes before the answers that follow
    const auto or_kept = [&] { return kept != 0 ? kept : frame; };
    if (plan.catching.settled) {
      kept = frame;
      if (ways.keeps_hold(frame & 0xFF)) {
        catches(plan, frame);
        d.weighed = true;
        return or_kept();
      }
      if (passes && !presses()) return or_kept();
      const auto snap = ways.snaps(passes);
      frame = snap.frame;
      if (snap.can && snap.reach <= 1) {
        take(KeeperTask::snaps_under, frame);
        return or_kept();
      }
      frame = plan.punching.frame;
      if (plan.punching.settled) {
        take(KeeperTask::punches, frame);
        return or_kept();
      }
      if (frame <= 0) {
        catches(plan, kept);
        d.weighed = true;
        return or_kept();
      }
    }
    const float margin = v.own_kmh < 5.0f ? 1.0f : 1.6f;
    if (!ways.keeps_hold(plan.catching.meets & 0xFF)) {
      kept = frame;
      frame = plan.punching.frame;
      if (plan.punching.settled) take(KeeperTask::punches, frame);
      return or_kept();
    }
    if (!v.steered && (margin + b.pitch.penalty_area_x > std::fabs(he.aim.x) || std::fabs(he.aim.z) > b.pitch.penalty_area_half_width - margin)) {
      if (const auto kick = ways.clears(last); kick.can) {
        clears(kick);
        return or_kept();
      }
    }
    if (!presses() && (he.work != static_cast<int32_t>(KeeperTask::saving_move) || first(side).player != v.player)) return or_kept();
    if (saves_or_picks_up(he.action) && first_opponent().frames <= b.rate + b.frames_of(v.player)) return or_kept();
    if (3 * rate / 2 < frame && frame < 3 * rate / 2 + 2 && v.own_kmh < 10.0f) d.slows = 25;
    d.weighed = true;
    return or_kept();
  }

  // Before he may react he does nothing, and a ball that is in the goal or at him by then is too late for him.
  int32_t in_time(int32_t frame) const {
    if (frame <= 0 || v.reaction == 0) return frame;
    if (v.reaction + frame >= BallPath::kPoints) return -1;
    if (std::fabs(ball(v.reaction + frame).x) > b.pitch.goal.line - 0.10868593f) frame = -1;
    return frame - v.reaction <= static_cast<int32_t>(b.rate * 0.2f + 0.5f) ? -1 : frame;
  }

  // A save comes, or will be possible: does he rather clear the ball or throw himself in its way?
  void while_he_waits(int32_t frame) {
    const PitchMeasures& pitch = b.pitch;
    if (!is_player(b.next)) {
      if (pitch.penalty_area_x + 1.0f <= std::fabs(ball(frame).x)) return;
      if (const auto kick = ways.clears(last); kick.can) clears(kick);
      return;
    }
    const float margin = v.own_kmh < 5.0f ? 1.0f : 2.5f;
    const bool outside = !(margin + pitch.penalty_area_x <= std::fabs(he.place.x) && std::fabs(he.place.z) <= pitch.penalty_area_half_width - margin - 0.5f);
    if (outside && v.may_handle && !(static_cast<float>(frame + 3 * rate) <= first_opponent().frames)) {
      if (const auto kick = ways.clears(last); kick.can) return clears(kick);
    }
    blocks();
  }
};

}  // namespace

void decide_save(const SaveDecisionView& v, SaveWays& ways, KeeperDecision& d) { Decision(v, ways, d).decide(); }

}  // namespace pes::match
