// The man whom his team sends at the one with the ball: whether he presses or delays him, and the order that he gets for it.
// Source: PES2021.exe 1.01.00, 0x14092A340 (the last choice of a man's work) and 0x1405141F0 (the part that all decisions of a player share).
// fidelity: what he chooses and how he does it are exact for what they are told (first_defender.h, press.h, delay.h); that comes from the match state here, and where it knows less than the original, a
// fixed value stands for it: who closes the sides round the ball (PH-11), and the minute of the match.
// placeholder (PH-10): what he wants to do with a ball that he wins is not decided before he has it.
#include <algorithm>
#include <numeric>

#include "match/action_groups.h"
#include "match/match_state.h"
#include "match/numbers_at_back.h"
#include "match/player_frame.h"
#include "match/team_play.h"

namespace pes::match {
namespace {

constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }

}  // namespace

const CloserSight& TeamsInFrame::closing(size_t side) {
  std::optional<Defence>& known = defences_[side];
  if (!known) look_at_defence(side, walks_[side], state_.teams[side].formed.of_phase[0], state_.teams[1 - side].orders, state_.teams[side].has_ball != 0, known.emplace());
  return known->closer;
}

void TeamsInFrame::look_at_defence(size_t side, const WalkSight& around, const ShapePlaces& homes, const TeamOrders& others_told, bool has_ball, Defence& d) const {
  const TeamPlay& team = state_.teams[side];
  const ShapeSight& t = *around.team;
  d.marks = marks_of(side, around, homes, others_told, has_ball);
  DefenderSight& men = d.men;
  men.marks = &d.marks, men.memory = &team.marks, men.markers = &team.markers, men.level = match_.level[side], men.user_waits = match_.user_plays(side, 1);
  men.outnumbered = state_.defence.numbers.outnumbered[side] != 0, men.ball_lies = state_.defence.ball_lies, men.gets_ball = state_.next_play.player, men.touch_restart = state_.control.touch_restart;
  men.ball_height = state_.ball.now.position.y, men.ball_in_tenth = board_.ball.point(5).position;
  CloserSight& c = d.closer;
  c.defenders = &men, c.path = &state_.ball_path.published, c.pressing = &setting_.pressing, c.covering = &tuning_.cover, c.last_toucher = state_.control.touch_player, c.keeper_claims = state_.keepers[side].claims != 0;
  c.user_help = match_.user_setting[side] == MoveMatch::kNoUser ? kNobodyInShape : match_.user_setting[side], c.ball_way = match_.ball_way;
  for (size_t p = 0; p < men.men.size(); ++p) {
    const BallPlan& plan = state_.plans[p];
    men.men[p] = {.meets_ball = plan.at, .with_opponent = plan.with_opponent != 0, .soon = plan.soon, .work_frames = state_.actions[p].task_frames, .to_ball = board_.frames_of(static_cast<int32_t>(p))};
    const ManPlay& his = state_.teams[p / kShapeMen].men[p % kShapeMen];
    c.players[p] = {.sends_to = state_.motion[p].way, .bends = his.bends != 0, .way_pace = his.way.pace_now(), .aggression = traits_[p].aggression,
                    .speed = traits_[p].runner.speed, .steered = traits_[p].help.by_user, .has_style_0 = sights_[p / kShapeMen].men[p % kShapeMen].has_style(0), .style = his.move.style};
    c.looks_at[p] = board_.players[p].looks_at;
  }
  for (size_t n = 0; n < c.next_places.size(); ++n) c.next_places[n] = team.orders[n].next_place;
  c.ball_deep = state_.defence.ball_deep[side] != 0, c.shuts_out = team.shuts_out;
  std::array<int32_t, kShapeMen> others;
  std::iota(others.begin(), others.end(), kShapeMen - t.player(0));
  const auto far = [&](int32_t p) { return pitch_.players[at(p)].takes_part ? level_squared(board_.players[at(p)].place, board_.next_place) : 1e9f; };
  std::ranges::stable_sort(others, {}, far);
  std::ranges::copy_n(others.begin(), 3, c.nearest_others.begin());
}

int32_t TeamsInFrame::work_at_ball(int32_t player) {
  const size_t side = at(side_of(player));
  const int man = player % kShapeMen;
  const TeamPlay& team = state_.teams[side];
  const int32_t task = team.orders[at(man)].task;
  if (match_.phase != 1 || team.has_ball || (task != Task::to_ball && task != Task::presses && task != Task::delays)) return 0;
  const DefenderSight& sight = *closing(side).defenders;
  if (task == Task::to_ball) {
    const int32_t work = press_or_delay(sight, man);
    return work == Task::presses || work == Task::delays ? work : 0;
  }
  return task == Task::presses && leaves_it_to_another(sight, man) ? Task::delays : task;
}

PlayerDecision TeamsInFrame::goes_at_ball(int32_t player, int32_t work) {
  const size_t p = at(player), side = at(side_of(player));
  const int man = player % kShapeMen;
  ManPlay& mine = state_.teams[side].men[at(man)];
  const CloserSight& sight = closing(side);
  if (state_.actions[p].task != work) mine.delay = {.line_way = mine.delay.line_way}, mine.press = {};

  Going goes{.work = work};
  if (work == Task::presses) {
    const PressOrder order = press(sight, man, mine.press);
    goes.walk = {.target = order.run.target, .corners = order.corners, .corner = order.corner, .pace = order.run.pace, .action = order.run.action};
    goes.looks_at = order.looks_at, goes.style = order.run.style, goes.bends = order.bends;
  } else {
    goes = closely(work, delay(sight, man, mine.delay));
  }
  goes.walk.target = kept_out_of_goals(board_.players[p].place, goes.walk.target, match_.pitch);
  PlayerDecision out = goes_as_told(player, goes);
  PlayerOrder own;                           // the way of his first touch
  own.action = 2, own.move = {.kind = work, .target = board_.players[p].place, .look_at = goes.looks_at, .style = goes.style};
  take_ball(state_, player, {}, own, traits_[p], match_, setting_, out.order);
  return out;
}

// What counts for the men who defend, once both teams have thought. 0x140457070
void TeamsInFrame::count_defence() {
  DefenceCounts& now = state_.defence;
  NumbersSight s{.ball = board_.next_place, .who_has_ball = sights_[0].who_has_ball, .goal_line = match_.pitch.goal.line, .penalty_area_half_width = match_.pitch.penalty_area_half_width, .rate = match_.rate};
  for (size_t side = 0; side < 2; ++side) {
    s.up[side] = sights_[side].up > 0.0f ? 1 : -1, s.attack_level[side] = sights_[side].attack_level, s.goalkeeper[side] = is_player(match_.goalkeepers[side]) ? match_.goalkeepers[side] % kShapeMen : 0;
  }
  for (size_t p = 0; p < s.men.size(); ++p) {
    const auto& follows = state_.teams[1 - p / kShapeMen].marks.follows;
    const auto follower = std::ranges::find(follows, static_cast<int32_t>(p));
    s.men[p] = {.place = board_.players[p].place, .on_pitch = pitch_.players[p].takes_part, .gets_pass = board_.players[p].goes_for_ball(),
                .follower = follower == follows.end() ? kNobodyInShape : static_cast<int32_t>(follower - follows.begin()) + kShapeMen * static_cast<int32_t>(1 - p / kShapeMen)};
  }
  count_at_back(s, now.numbers);
  const Vec3& velocity = match_.ball_velocity;
  for (size_t side = 0; side < 2; ++side) now.ball_deep[side] = s.up[side] * board_.ball.point(0).position.x <= -28.0f;   // 0x14045D810
  now.ball_lies = velocity.x == 0.0f && velocity.z == 0.0f ? now.ball_lies + 1 : 0;
}

}  // namespace pes::match
