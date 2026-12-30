#include "match/keeper_reaction.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::ramp_down;
using math::ramp_up;

enum TouchKind : int32_t { kPass = 1, kThroughPass = 2, kLoftedPass = 3, kClearance = 4, kShot = 5, kDribble = 6, kTrap = 7, kHandled = 9, kTouch10 = 10, kTouch11 = 11, kTouch12 = 12, kTouch13 = 13, kTouch14 = 14, kTouch16 = 16 };   // meanings of the last ones not established
constexpr int32_t kTraps = 7, kIntoTheWay = 14, kSkillMove = 18, kAction72 = 72;                          // kinds of action
constexpr int32_t kDelays51 = 51, kPresses52 = 52, kPresses53 = 53;                                      // works

// By how much the computer's level delays him, forty-eighths of a second: row 32 of the table 0x142645A40. 0x140A603C0
float delay_of_level(int32_t level) {
  constexpr std::array<float, 7> kDelays{10, 10, 5, 3, 3, 0, 0};
  const int32_t step = std::clamp(level / 100, 0, 6), rest = level - level / 100 * 100;
  const float delay = kDelays[static_cast<size_t>(step)];
  if (step == 0 || step == 6 || rest == 0) return delay;
  return ((kDelays[static_cast<size_t>(step) + 1] - delay) * (ramp_up(static_cast<float>(rest), 0.0f, 100.0f) * 100.0f)) / 100.0f + delay;
}

class Reaction {
 public:
  explicit Reaction(const ReactionView& view)
      : v(view), mind(view.mind), b(mind.asks.board), he(b.players.at(static_cast<size_t>(mind.asks.player))), last(v.history.touches[0]), before(v.history.touches[1]), left(mind.asks.reaction),
        rate(static_cast<int32_t>(b.rate)), side_has_ball(is_player(b.owner) ? of_his(b.owner) : v.history.side == side_of(mind.asks.player)) {}

  int32_t next() {
    if (v.ball_placed) left = 0;
    else if (!side_has_ball) tricked();
    if (b.phase != 1) return 0;
    if (mind.touch.restart != 0 || last.frame != b.frame) return left - (left != 0);
    int32_t kind = last.kind;
    if (kind == kDribble && is_player(last.player)) {
      const BoardPlayer& o = b.players[static_cast<size_t>(last.player)];
      if (o.action == kSkillMove && (o.row == 15 || o.row == 16)) kind = kPass;
    }
    if (kind == kDribble) dribbled();
    else if ((kind >= kPass && kind <= kShot) || kind == kTrap || kind == kHandled || kind == kTouch16) kicked();
    else if (kind >= kTouch10 && kind <= kTouch14) deflected();
    return left;
  }

 private:
  const ReactionView& v;
  const KeeperMindView& mind;
  const MatchBoard& b;
  const BoardPlayer& he;
  const BallHistory::Touch &last, &before;
  int32_t left;
  const int32_t rate;
  const bool side_has_ball;

  bool of_his(int32_t player) const { return is_player(player) && side_of(player) == side_of(mind.asks.player); }
  bool his(const BallHistory::Touch& touch) const { return touch.player == mind.asks.player; }
  static bool deflection(const BallHistory::Touch& touch) { return touch.kind >= kHandled && touch.kind <= kTouch14; }
  float whole_rate() const { return static_cast<float>(rate); }

  void kicked() {
    if (!is_player(last.player)) return;
    if (of_his(last.player) && last.kind != kClearance) return his_side_passed();
    set(from_kick(level(he.place, b.players[static_cast<size_t>(last.player)].place)));
  }

  // A pass of his own side: he follows it at once unless it has gone wrong.
  void his_side_passed() {
    if (!(last.kind <= kLoftedPass || last.kind == kTouch16) || his(last)) return;
    auto most = static_cast<float>(static_cast<int32_t>(b.rate * 0.5f + 0.5f));
    if (v.pass_flies && !b.ball.bounced) {
      // Longer for one that is still high up shortly before it comes down.
      const int32_t lands = b.ball.drops.frames[0];
      int32_t n = lands;
      while (n >= 0 && b.ball.point(n + 1).position.y <= 3.0f) --n;
      const int32_t high = lands > 0 && n >= 0 ? n : lands;
      if (static_cast<float>(high) > most) most += std::min(static_cast<float>(static_cast<int32_t>(b.rate * 0.3f + 0.5f)), static_cast<float>(high) - most);
    }
    const float from = last.kind == kThroughPass && !v.pass_flies ? 0.049999997f : 0.02f;
    left = static_cast<int32_t>(ramp_up(b.ball.note.deviation.off_centre, from, 0.15f) * most);
  }

  void deflected() {
    if (!is_player(last.player)) return;
    if ((last.kind == kTouch11 || last.kind == kTouch12) && his(last)) return;
    if (last.kind == kTouch13) {
      if (his(last) && before.kind == kTrap && his(before)) return;
      if (static_cast<uint32_t>(last.frame - before.frame) < static_cast<uint32_t>(b.rate + 0.5f) && before.kind >= kTouch10 && before.kind <= kTouch14) return;
      if (is_player(b.owner)) return;
    }
    const float far = std::sqrt(mind.asks.from_ball_squared);
    std::optional<float> time = from_kick(far);
    if (time) {
      float least = (b.rate * (ramp_down(far, 3.0f, 10.0f) * 14.0f + 4.0f)) / 60.0f;
      if (last.kind == kTouch13 && his(last) && he.action == kIntoTheWay && angle(he.facing, direction(he.place, b.ball.point(0).position)) <= 100.0f) least *= 0.5f;
      time = std::max(least, *time);
      if (he.work == static_cast<int32_t>(KeeperTask::catches)) *time *= 0.15f;
    }
    set(time);
  }

  void set(std::optional<float> time) {
    if (time) left = he.action == kAction72 ? 0 : static_cast<int32_t>(*time);
  }

  // None: he takes no notice, and what he has to wait for stays as it was. `far`: how far off it happened, metres.
  std::optional<float> from_kick(float far) const {
    const bool far_from_it = !(b.pitch.penalty_area_x <= std::fabs(he.place.x)) || (last.kind >= kPass && last.kind <= kLoftedPass);
    if (far > 20.0f && far_from_it && (!is_player(b.next) || level(he.place, b.players[static_cast<size_t>(b.next)].place) >= 7.0f)) return std::nullopt;
    auto skill = static_cast<float>(mind.ability_22);
    if (skill >= 40.0f && skill <= 90.0f) skill = (skill - 40.0f) / 3.0f + 73.0f;
    float sixtieths = ((v.constants.slowest_reaction - v.constants.quickest_reaction) * (99.0f - skill)) / 100.0f + v.constants.quickest_reaction + 8.0f;
    if (last.kind == kShot && (shot_dips(mind) || (mind.touch.marks & 0x2E000) != 0)) sixtieths += 2.0f;
    float time = std::min(whole_rate(), sixtieths * (b.rate / 60.0f));
    if (far > 8.0f && last.kind != kShot) time *= 0.5f;
    if (!side_has_ball) time += (b.rate / 48.0f) * delay_of_level(v.level);
    if ((deflection(last) || ((last.kind == kDribble || last.kind == kTrap) && !is_player(b.owner))) && (before.kind == kDribble || before.kind == kTrap)) {
      if (his(before)) time += static_cast<float>((v.gait == 1 ? 15 : 25) * rate / 100);
      if (angle(he.facing, direction(he.place, b.ball.point(8).position)) > 160.0f) time += whole_rate();
    }
    return time;
  }

  // An opponent does a skill move, or takes the ball with a trick, and is at a touch of it. The original asks once for each of his side whom that takes in, and each time everybody's time
  // may change.
  void tricked() {
    const BoardPlayer* o = dribbler();
    if (!o || !v.dribbler.touches_now || o->touch == 0 || of_his(v.dribbler.player)) return;
    const bool all = o->action == kTraps && v.dribbler.trap == 3;
    if (!all && o->action != kSkillMove && !(o->action == kTraps && v.dribbler.trap == 4)) return;
    const size_t first = side_of(mind.asks.player) == 0 ? 0 : 11;
    for (size_t i = first; i < first + 11; ++i) if (all || (b.players[i].work >= kDelays51 && b.players[i].work <= kPresses53)) dribbled();
  }

  // An opponent has the ball at his feet: the nearer he is and the more he turns the ball, the longer it takes.
  void dribbled() {
    if (side_has_ball) return;
    float time = ((static_cast<float>(static_cast<int32_t>(whole_rate() * 0.6f)) - static_cast<float>(static_cast<int32_t>(whole_rate() * 0.2f))) * by_turn() * by_distance()) * 0.5f;
    if (v.low_cross) time *= 0.5f;
    if (time > 0.0f) time += static_cast<float>(static_cast<int32_t>((99.0f - std::min(99.0f, std::max(50.0f, static_cast<float>(v.ability_21)))) / (49.0f / static_cast<float>(static_cast<int32_t>(whole_rate() * 0.2f)))));
    const std::optional<int32_t> loser = who_had_it();
    if (loser && (is_player(*loser) ? side_of(*loser) : 0) == side_of(mind.asks.player) && is_player(last.player) && !of_his(last.player)) time = std::max(whole_rate() * (loser == mind.asks.player ? 0.7f : 0.2f), time);
    time = std::min(whole_rate(), time);
    if ((v.low_cross && v.expects_low_cross) || (last.kind == kThroughPass && v.expects_through_pass)) time *= 0.3f;
    if (v.level / 100 == 6) time *= 0.3f;
    time = std::max(static_cast<float>(left), time <= 0.0f || time >= 1.0f ? time + 0.5f : 1.0f);
    if (he.work == static_cast<int32_t>(KeeperTask::waits)) {
      // Not longer altogether than so.
      const float already = static_cast<float>(left + v.waited), most = whole_rate() * (loser == mind.asks.player ? 0.5f : 0.2f);
      if (already + time >= most) time = most - already;
      time = std::max(0.0f, time);
    }
    left = static_cast<int32_t>(time);
  }

  // Before the present touch, seen through deflections by his own side; nothing when the ball came from a shot. The original takes nobody for a player of side 0.
  std::optional<int32_t> who_had_it() const {
    for (size_t i = 1; i < v.history.touches.size(); ++i) {
      const BallHistory::Touch& touch = v.history.touches[i];
      if (!deflection(touch)) return touch.kind == kShot ? std::nullopt : std::optional(touch.player);
      if (!of_his(touch.player)) return std::nullopt;
    }
    return kNoPlayer;
  }

  const BoardPlayer* dribbler() const { return is_player(v.dribbler.player) ? &b.players[static_cast<size_t>(v.dribbler.player)] : nullptr; }
  bool traps() const { return dribbler() && dribbler()->action == kTraps && (v.dribbler.trap == 3 || v.dribbler.trap == 4); }
  bool closes_down() const { return he.work == kPresses53 || (he.work == kPresses52 && !(v.helped && !mind.asks.user)); }
  float speed() const {
    const float kmh = kmh_from(math::length({he.expected.x, 0.0f, he.expected.z}), b.rate);
    return traps() ? ramp_up(kmh, 10.0f, 22.0f) : ramp_up(kmh, 15.0f, 20.0f);
  }
  float by_distance() const {
    const float far = std::sqrt(mind.asks.from_ball_squared), fast = speed();
    if (traps()) return ramp_down(far, (fast + fast) + 5.0f, fast * 5.0f + 20.0f);
    return closes_down() ? ramp_down(far, fast * 3.5f + 1.5f, 7.0f) : ramp_down(far, fast, (fast + fast) + 5.0f);
  }
  float by_turn() const {
    const BoardPlayer* o = dribbler();
    if (o && o->action == kTraps && v.dribbler.gait == 5) return 0.0f;
    float to = math::direction_degrees(b.ball.velocity);
    if (const bool skill = o && o->action == kSkillMove; skill || traps()) to = skill && !v.dribbler.turned && o->played <= o->touch && std::fabs(v.dribbler.turns_to) <= 180.0f ? v.dribbler.turns_to : v.dribbler.leaves_to;
    const float fast = speed();
    float share = ramp_up(std::fabs(turn_between(math::direction_degrees(v.ball_before), to)), 20.0f - fast * 5.0f, 45.0f - fast * 15.0f);
    if (!o || closes_down()) return share;
    // Less for one behind the dribbler when the ball does not go to the goal that his side attacks.
    const float to_him = direction(o->place, he.place), beside = angle(o->facing, to_him), attack = mind.attack_side == 1.0f ? 90.0f : 270.0f;
    if (beside < 60.0f) return share;
    float ahead = ramp_down(std::fabs(turn_between(attack, to)), 70.0f, 140.0f);
    const auto left_of = [&](float way) { return turn_between(attack, way) >= 0.0f; };
    if (beside >= 140.0f && ahead < 0.2f && left_of(to_him) == left_of(direction(b.ball.point(0).position, v.comes_out_to))) ahead = 0.2f;
    return ahead * share;
  }
};

}  // namespace

int32_t next_reaction(const ReactionView& v) { return Reaction(v).next(); }

}  // namespace pes::match
