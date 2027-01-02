#include "match/reaction_time.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/keeper_mind.h"
#include "match/level_rows.h"
#include "match/player_frame.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

using math::ramp_down;
using math::ramp_up;

enum TouchKind : int32_t { kPass = 1, kThroughPass = 2, kLoftedPass = 3, kClearance = 4, kShot = 5, kDribble = 6, kTrap = 7, kHandled = 9, kTouch10 = 10, kTouch11 = 11, kTouch12 = 12, kTouch13 = 13, kTouch14 = 14, kTouch16 = 16 };   // meanings of the last ones not established
constexpr int32_t kTraps = 7, kIntoTheWay = 14, kSkillMove = 18, kAction72 = 72;                          // kinds of action
constexpr int32_t kDelays51 = 51, kPresses52 = 52, kPresses53 = 53, kWork54 = 54;                                      // works

// By how much the computer's level delays a goalkeeper, forty-eighths of a second: row 32.
float delay_of_level(int32_t level) { return by_level({10, 10, 5, 3, 3, 0, 0}, level); }
// And the others.
float delay_of_others(int32_t level) {
  constexpr std::array<float, 5> kDelays{30, 30, 25, 15, 10};
  const int32_t step = level / 100;
  return step >= 5 ? 0.0f : kDelays[static_cast<size_t>(std::max(step, 0))];
}

class Reaction {
 public:
  Reaction(const ReactionScene& scene, const ReactionView& view)
      : s(scene), v(view), b(scene.board), he(b.players.at(static_cast<size_t>(view.player))), side(static_cast<size_t>(side_of(view.player))), last(s.history.touches[0]), before(s.history.touches[1]),
        by(last_player(s.history)), left(view.left), rate(static_cast<int32_t>(b.rate)), side_has_ball(is_player(b.owner) ? of_his(b.owner) : s.history.side == static_cast<int32_t>(side)) {}

  int32_t next() {
    if (s.ball_placed) left = 0;
    else if (!side_has_ball) tricked();
    if (b.phase != 1) return 0;
    if (last.restart != 0 || last.frame != b.frame) return left - (left != 0);
    int32_t kind = last.kind;
    if (kind == kDribble && is_player(last.player)) {
      const BoardPlayer& o = b.players[static_cast<size_t>(last.player)];
      if (o.action == kSkillMove && (o.row == 15 || o.row == 16)) kind = kPass;
    }
    if (kind == kDribble) sees_touch(false, false);
    else if ((kind >= kPass && kind <= kShot) || kind == kTrap || kind == kHandled || kind == kTouch16) kicked();
    else if (kind >= kTouch10 && kind <= kTouch14) deflected();
    return left;
  }

 private:
  const ReactionScene& s;
  const ReactionView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const size_t side;
  const BallHistory::Touch &last, &before;
  const int32_t by;                          // the last player who touched the ball; after that it may have met a post
  int32_t left;
  const int32_t rate;
  const bool side_has_ball;

  static int32_t last_player(const BallHistory& history) {
    const auto touch = std::ranges::find_if(history.touches, is_player, &BallHistory::Touch::player);
    return touch == history.touches.end() ? kNoPlayer : touch->player;
  }
  bool of_his(int32_t player) const { return is_player(player) && side_of(player) == static_cast<int32_t>(side); }
  bool his(const BallHistory::Touch& touch) const { return touch.player == v.player; }
  static bool deflection(const BallHistory::Touch& touch) { return touch.kind >= kHandled && touch.kind <= kTouch14; }
  float whole_rate() const { return static_cast<float>(rate); }
  float share_of_rate(float share) const { return static_cast<float>(static_cast<int32_t>(whole_rate() * share)); }
  float from_ball() const { return std::sqrt(b.kept.squared[static_cast<size_t>(v.player)]); }

  void kicked() {
    if (!is_player(by)) return;
    if (of_his(by) && last.kind != kClearance) return his_side_passed();
    const float far = level(he.place, b.players[static_cast<size_t>(by)].place);
    if (takes_no_notice(far)) return;
    if (v.goalkeeper) set(from_kick(far));
    else sees_touch(last.kind != kTrap && !strays(), false);
  }

  // A pass of his own side: he follows it at once unless it has gone wrong.
  void his_side_passed() {
    if (!(last.kind <= kLoftedPass || last.kind == kTouch16) || his(last)) return;
    const bool flies = s.high && !s.cross;
    auto most = static_cast<float>(static_cast<int32_t>(b.rate * 0.5f + 0.5f));
    if (flies && !b.ball.bounced) {
      // Longer for one that is still high up shortly before it comes down.
      const int32_t lands = b.ball.drops.frames[0];
      int32_t n = lands;
      while (n >= 0 && b.ball.point(n + 1).position.y <= 3.0f) --n;
      const int32_t high = lands > 0 && n >= 0 ? n : lands;
      if (static_cast<float>(high) > most) most += std::min(static_cast<float>(static_cast<int32_t>(b.rate * 0.3f + 0.5f)), static_cast<float>(high) - most);
    }
    const float from = last.kind == kThroughPass && !flies ? 0.049999997f : 0.02f;
    left = static_cast<int32_t>(ramp_up(b.ball.note.deviation.off_centre, from, 0.15f) * most);
  }

  void deflected() {
    if (!is_player(by)) return;
    if ((last.kind == kTouch11 || last.kind == kTouch12) && by == v.player) return;
    if (last.kind == kTouch13) {
      if (by == v.player && before.kind == kTrap && his(before)) return;
      if (static_cast<uint32_t>(last.frame - before.frame) < static_cast<uint32_t>(b.rate + 0.5f) && before.kind >= kTouch10 && before.kind <= kTouch14) return;
      if (is_player(b.owner)) return;
    }
    const float far = from_ball();
    if (takes_no_notice(far)) return;
    if (!v.goalkeeper) return sees_touch(false, true);
    float time = from_kick(far);
    float least = (b.rate * (ramp_down(far, 3.0f, 10.0f) * 14.0f + 4.0f)) / 60.0f;
    if (last.kind == kTouch13 && his(last) && he.action == kIntoTheWay && angle(he.facing, b.kept.to_ball(v.player)) <= 100.0f) least *= 0.5f;
    time = std::max(least, time);
    if (he.work == kDelays51 && watches(he.action)) time = 0;
    else if (he.work == kWork54 || he.work == static_cast<int32_t>(KeeperTask::catches)) time *= 0.15f;
    set(time);
  }

  void set(float time) { left = he.action == kAction72 ? 0 : static_cast<int32_t>(time); }

  // Too far from a goalkeeper: what he has to wait for stays as it was. Outside his box that goes for passes only. `far`: how far off it happened, metres.
  bool takes_no_notice(float far) const {
    if (!v.goalkeeper || !(far > 20.0f) || !(std::fabs(he.place.x) < b.pitch.penalty_area_x || (last.kind >= kPass && last.kind <= kLoftedPass))) return false;
    return !is_player(b.next) || level(he.place, b.players[static_cast<size_t>(b.next)].place) >= 7.0f;
  }

  // Off somebody, or touched while nobody has it. 0x140A6CE10
  bool strays() const { return deflection(last) || ((last.kind == kDribble || last.kind == kTrap) && !is_player(b.owner)); }

  // A goalkeeper.
  float from_kick(float far) const {
    auto skill = static_cast<float>(v.gk_awareness);
    if (skill >= 40.0f && skill <= 90.0f) skill = (skill - 40.0f) / 3.0f + 73.0f;
    float sixtieths = ((s.constants.slowest_reaction - s.constants.quickest_reaction) * (99.0f - skill)) / 100.0f + s.constants.quickest_reaction + 8.0f;
    if (last.kind == kShot && v.dips) sixtieths += 2.0f;
    float time = std::min(whole_rate(), sixtieths * (b.rate / 60.0f));
    if (far > 8.0f && last.kind != kShot) time *= 0.5f;
    if (!side_has_ball) time += (b.rate / 48.0f) * delay_of_level(s.level[side]);
    if (strays() && (before.kind == kDribble || before.kind == kTrap)) {
      if (his(before)) time += static_cast<float>((he.gait == 1 ? 15 : 25) * rate / 100);
      if (angle(he.facing, direction(he.place, b.ball.point(8).position)) > 160.0f) time += whole_rate();
    } else if (!strays() && (last.kind == kDribble || last.kind == kTrap) && he.work == kDelays51) {
      time = 0;
    }
    return time;
  }

  // An opponent does a skill move, or takes the ball with a trick, and is at a touch of it. The original asks once for each of his side whom that takes in, and each time everybody's time
  // may change.
  void tricked() {
    const int32_t who = is_player(b.owner) ? b.owner : s.first[1 - side];
    if (!is_player(who)) return;
    const BoardPlayer& o = b.players[static_cast<size_t>(who)];
    const ReactionScene::AtBall& does = s.at_ball[static_cast<size_t>(who)];
    if (!does.touches_now || o.touch == 0) return;
    const bool all = o.action == kTraps && does.trap == 3;
    if (!all && o.action != kSkillMove && !(o.action == kTraps && does.trap == 4)) return;
    for (size_t i = 11 * side; i < 11 * side + 11; ++i) if (all || (b.players[i].work >= kDelays51 && b.players[i].work <= kPresses53)) sees_touch(false, false);
  }

  // An opponent has the ball at his feet: the nearer he is and the more he turns the ball, the longer it takes. `kick`: he plays it away, and this is not a goalkeeper; `deflected`: the ball is off
  // somebody.
  void sees_touch(bool kick, bool deflected) {
    const bool has = is_player(b.owner) || !kick ? side_has_ball : (is_player(by) ? side_of(by) : 0) == static_cast<int32_t>(side);
    if (has && !deflected) return;
    const float far = from_ball(), fifth = share_of_rate(0.2f), more = longer(far, kick, deflected);
    float time = (((share_of_rate(0.6f) - (fifth + more)) * by_turn(kick)) * by_distance(kick)) + more;
    if (!kick) time *= 0.5f;
    if (s.cross) time *= 0.5f;
    if (deflected && !of_his(by)) time += static_cast<float>(static_cast<int32_t>(b.rate * 0.2f + 0.5f));
    if (time > 0.0f) time += static_cast<float>(static_cast<int32_t>((99.0f - std::min(99.0f, std::max(50.0f, static_cast<float>(has ? v.offensive_awareness : v.defensive_awareness)))) / (49.0f / fifth)));
    const std::optional<int32_t> loser = who_had_it();
    if (loser && (is_player(*loser) ? side_of(*loser) : 0) == static_cast<int32_t>(side) && is_player(by) && !of_his(by)) time = std::max(whole_rate() * (loser == v.player ? 0.7f : 0.2f), time);
    time = std::min(whole_rate(), time);
    const int32_t level = s.level[side];
    if (kick && !has) time += (b.rate / 48.0f) * (v.goalkeeper ? delay_of_level(level) : delay_of_others(level));
    if (s.cross && s.expects_cross[side]) time *= 0.3f;
    if (last.kind == kThroughPass && s.expects_through_pass[side]) time *= 0.3f;
    if (is_player(v.follows)) {
      const bool good = level / 100 >= 4;
      if (he.work == kDelays51) time *= kick ? 0.4f : 0.5f;
      if (kick) {
        if (s.receiver == v.follows && (v.intercepts || good)) time *= 0.5f;
        // A pass to the one to whom he closes the way, while the team is set on that one. As a rule there is nobody like that, and the original takes a kick to nobody for a pass to him.
        const auto same = [](int32_t a, int32_t other) { return a == other || (!is_player(a) && !is_player(other)); };
        if (same(s.receiver, v.shuts_out) && same(v.shuts_out, v.set_on)) time *= 0.2f;
        if (by == v.follows && good) time *= 0.5f;
      }
    } else if (kick && he.work == kDelays51) {
      time *= 0.8f;
    }
    if (level / 100 == 6) time *= 0.3f;
    else if (level / 100 == 5 && !v.goalkeeper && before_own_goal()) time *= kick ? 0.2f : 0.8f;
    time = std::max(static_cast<float>(left), time <= 0.0f || time >= 1.0f ? time + 0.5f : 1.0f);
    if (he.work == static_cast<int32_t>(KeeperTask::waits)) {
      // Not longer altogether than so.
      const float already = static_cast<float>(left + v.waited), most = whole_rate() * (loser == v.player ? 0.5f : 0.2f);
      if (already + time >= most) time = most - already;
      time = std::max(0.0f, time);
    }
    left = static_cast<int32_t>(time);
  }

  // How much of the time does not depend on the ball's turn: for a kick by how far the ball goes in the next two seconds.
  float longer(float far, bool kick, bool deflected) const {
    float more = 0;
    const auto goes = [&](int32_t percent) { return level(b.ball.point(0).position, b.ball.point(static_cast<int32_t>(static_cast<uint32_t>(percent * rate) / 100)).position); };
    if (kick) more = s.high ? share_of_rate(0.4f) : share_of_rate(0.3f) * ramp_down(far, goes(50), goes(200));
    if (deflected) more = std::max(more, ramp_down(far, 5.0f, 25.0f) * 5.0f);
    return more;
  }

  bool before_own_goal() const { return 10.0f - b.pitch.penalty_area_x > s.attack_side[side] * b.next_place.x && b.pitch.penalty_area_half_width > std::fabs(b.next_place.z); }

  // Before the present touch, seen through deflections by his own side; nothing when the ball came from a shot. The original takes nobody for a player of side 0.
  std::optional<int32_t> who_had_it() const {
    for (size_t i = 1; i < s.history.touches.size(); ++i) {
      const BallHistory::Touch& touch = s.history.touches[i];
      if (!deflection(touch)) return touch.kind == kShot ? std::nullopt : std::optional(touch.player);
      if (!of_his(touch.player)) return std::nullopt;
    }
    return kNoPlayer;
  }

  int32_t dribbler() const { return is_player(b.owner) ? b.owner : s.plays_next; }
  int32_t rival() const { return is_player(dribbler()) ? dribbler() : s.first[1 - side]; }
  bool traps() const {
    if (!is_player(rival())) return false;
    const auto who = static_cast<size_t>(rival());
    return b.players[who].action == kTraps && (s.at_ball[who].trap == 3 || s.at_ball[who].trap == 4);
  }
  bool closes_down() const { return he.work == kPresses53 || (he.work == kPresses52 && !(s.helped[side] && !v.user)); }
  float speed(bool kick) const {
    const float kmh = kmh_from(math::length({he.expected.x, 0.0f, he.expected.z}), b.rate);
    return kick || traps() ? ramp_up(kmh, 10.0f, 22.0f) : ramp_up(kmh, 15.0f, 20.0f);
  }
  float by_distance(bool kick) const {
    const float far = from_ball(), fast = speed(kick);
    if (kick || traps()) return ramp_down(far, (fast + fast) + 5.0f, fast * 5.0f + 20.0f);
    return closes_down() ? ramp_down(far, fast * 3.5f + 1.5f, 7.0f) : ramp_down(far, fast, (fast + fast) + 5.0f);
  }
  float by_turn(bool kick) const {
    const BoardPlayer* o = is_player(dribbler()) ? &b.players[static_cast<size_t>(dribbler())] : nullptr;
    if (!kick && o && o->action == kTraps && o->gait == 5) return 0.0f;
    float to = math::direction_degrees(b.ball.velocity);
    if (is_player(rival())) {
      const auto who = static_cast<size_t>(rival());
      const BoardPlayer& r = b.players[who];
      const ReactionScene::AtBall& does = s.at_ball[who];
      if (const bool skill = r.action == kSkillMove; skill || traps()) to = skill && !r.touched && r.played <= r.touch && std::fabs(does.turns_to) <= 180.0f ? does.turns_to : does.leaves_to;
    }
    const float fast = speed(kick);
    float share = ramp_up(std::fabs(turn_between(math::direction_degrees(s.ball_before), to)), 20.0f - fast * 5.0f, (kick ? 50.0f : 45.0f) - fast * 15.0f);
    if (!o || closes_down()) return share;
    // Less for one behind the dribbler when the ball does not go to the goal that his side attacks.
    const float to_him = direction(o->place, he.place), beside = angle(o->facing, to_him), attack = s.attack_side[side] == 1.0f ? 90.0f : 270.0f;
    if (beside < 60.0f) return share;
    float ahead = ramp_down(std::fabs(turn_between(attack, to)), 70.0f, 140.0f);
    const auto left_of = [&](float way) { return turn_between(attack, way) >= 0.0f; };
    if (beside >= 140.0f && ahead < 0.2f && left_of(to_him) == left_of(direction(b.ball.point(0).position, he.meets_ball))) ahead = 0.2f;
    return ahead * share;
  }
};

}  // namespace

int32_t next_reaction(const ReactionScene& scene, const ReactionView& view) { return Reaction(scene, view).next(); }

void renew_reactions(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting) {
  const MatchBoard board = board_of(state, match, setting);
  const BallHistory::Touch& last = state.history.touches[0];
  ReactionScene scene{.board = board, .history = state.history, .constants = setting.saving, .level = match.level, .first = state.next_play.first, .plays_next = state.next_play.player,
                      .receiver = last.kind <= kLoftedPass || last.kind == kTouch16 ? state.ball_report.published.kick.receiver : kNoPlayer,
                      .cross = last.cross != 0, .ball_placed = state.ball_report.published.cause == FlightCause::Placed, .ball_before = state.ball.last_velocity,
                      .helped = {match.user_plays(0, 2), match.user_plays(1, 2)}};
  const KickRecord& kick = state.ball_report.published.kick;
  scene.high = (last.kind == kThroughPass && kick.low_loft == 0) || (last.kind == kLoftedPass && !(scene.cross && kick.low_loft == 1));
  for (size_t p = 0; p < scene.at_ball.size(); ++p) {
    const BoardPlayer& o = board.players[p];
    const PlayerAction& does = state.actions[p];
    scene.at_ball[p] = {.trap = does.trap.kind, .touches_now = o.touch != 0 && o.played == o.touch, .turns_to = 360.0f, .leaves_to = o.action == kTraps ? does.trap.way_after : does.skill.facing_after};
  }
  for (size_t p = 0; p < traits.size(); ++p) {
    if (state.bodies[p].now.clip < 0) continue;
    const auto player = static_cast<int32_t>(p);
    const bool keeps_goal = match.goalkeepers[p / 11] == player;
    state.reactions.next[p] = next_reaction(scene, {.player = player, .left = state.reactions.published[p], .goalkeeper = keeps_goal, .user = traits[p].help.by_user,
                                                    .dips = keeps_goal && last.kind == TouchKind::kShot && dips_before(board, player, last.place), .offensive_awareness = traits[p].offensive_awareness, .defensive_awareness = traits[p].defensive_awareness,
                                                    .gk_awareness = traits[p].keeping.awareness, .waited = keeps_goal ? state.keepers[p / 11].task_frames : state.actions[p].task_frames, .follows = state.teams[p / 11].marks.follows[p % 11],
                                                    .intercepts = traits[p].kicking.has(Skill::Interception), .shuts_out = state.teams[p / 11].shuts_out[p % 11]});
  }
}

}  // namespace pes::match
