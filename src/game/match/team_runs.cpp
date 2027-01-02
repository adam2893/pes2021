// Who runs without the ball while his team has it, and how he does it.
// Source: PES2021.exe 1.01.00, 0x1404F6C30 (when the team chooses its runs) and 0x140525530 (the manager).
// fidelity: runs.h and run_past.h are exact for what they are told; that comes from the match state here, and where that knows less than the original, a fixed value stands for it.
// placeholder (PH-21): a full back's run past the man with the ball and the runs into the box for a cross are the only ones. What the plays of a team (its ideas and instructions) would change about a
// run is never set; the moment is always plainly good enough to go forward (RunSight::chance_to_attack); nobody is paired or crowded on a wing.
#include "match/kick_order.h"
#include "match/match_state.h"
#include "match/player_frame.h"
#include "match/player_frame_kick.h"
#include "match/player_move_rules.h"
#include "match/team_play.h"

namespace pes::match {
namespace {

constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }

// How a pass is ordered: RunMan::kicks_how.
int32_t how(const HolderOrder& kick) {
  switch (kick.valid != 0 ? kick.work : 0) {
    case kTaskShortPass: return 0;
    case kTaskLongPass: return 1;
    case kTaskCross: return 2;
    case kTaskThroughPass: return 3;
    default: return 4;
  }
}

// 0x140A760E0
float metres_left(const Walker& he, Vec3 from) {
  float metres = 0;
  for (int32_t n = he.next; n < he.way.count; from = he.way.point[at(n++)]) metres += level(from, he.way.point[at(n)]);
  return metres;
}

}  // namespace

// `before`: the orders by which the men have gone in this frame.
RunSight TeamsInFrame::runs_of(size_t side, const CloserSight& closer, const TeamOrders& before, bool has_ball) const {
  const TeamPlay& team = state_.teams[side];
  const WalkSight& around = closer.around();
  const ShapeSight& t = closer.team();
  RunSight s{.closer = &closer, .before = &before, .touch_place = state_.history.touches[0].place, .their_ball_zone = state_.teams[1 - side].ball_zone, .shape = &team.formed.shape, .has_ball = has_ball,
             .attack_level = t.attack_level, .first_at_ball = t.nearest_to_ball};
  const auto man_of = [&](const TeamPlay& his_team, int32_t player) {
    const ManPlay& plays = his_team.men[at(player % kShapeMen)];
    const PlayerTraits& his = traits_[at(player)];
    const PlayerAction& action = state_.actions[at(player)];
    RunMan man{.stage = action.task == Run::overlap ? plays.past.stage : action.task == Run::to_cross ? plays.box.stage : 0, .way_left = metres_left(around.walker(player), around.place(player)), .next_action = plays.action, .next_way = asked_way_of(action),
               .awareness_listed = his.offensive_awareness, .good_header_listed = his.kicking.has(Skill::Heading), .weak_foot = his.kicking.weak_foot, .foot = his.kicking.left_footed ? 1 : 0};
    if (his_team.at_ball.player != player) return man;
    const HolderOrder &kick = his_team.at_ball.kick, &wants = his_team.at_ball.mind.order;
    if (wants.valid != 0) man.last_order = wants.work;
    if (kick.valid == 0) return man;
    man.kicks_how = how(kick), man.kicks_for = kick.whom;
    if (const CommandMemory& command = state_.commands[at(player)]; command.waiting.kicks()) man.next_action = command.action;
    return man;
  };
  for (size_t n = 0; n < s.men.size(); ++n) {
    const int32_t player = t.player(static_cast<int>(n));
    s.men[n] = man_of(team, player), s.others[n] = man_of(state_.teams[1 - side], (player + kShapeMen) % kPlayersOnPitch);
    s.kinds[n] = around.men[n].kind;
  }
  for (size_t p = 0; p < pitch_.players.size(); ++p)
    for (const size_t other : {0u, 1u}) s.from_touch_line[other][p] = pitch_.players[p].takes_part ? std::fabs((other == 0 ? match_.pitch.half_width : -match_.pitch.half_width) - board_.players[p].place.z) : KeptDistances::kNowhere;
  return s;
}

OpenWays TeamsInFrame::ways_from_ball() const {
  const size_t with = state_.teams[0].has_ball != 0 ? 0 : 1;
  const int32_t receiver = is_player(board_.next) && side_of(board_.next) == static_cast<int32_t>(with) ? board_.next : kNobodyInShape, by = is_player(board_.owner) ? board_.owner : is_player(receiver) ? receiver : sights_[with].nearest_to_ball;
  return is_player(by) ? open_ways(pitch_, by, is_player(board_.owner) ? board_.ball.point(0).position : board_.players[at(by)].place) : OpenWays{};
}

// Into the box for a cross.
RunOrder TeamsInFrame::runs_in(size_t side, int man, const RunSight& seen, RunTimes& times) {
  TeamPlay& team = state_.teams[side];
  ManPlay& mine = team.men[at(man)];
  PitchCells cells(match_.pitch);
  cells.fill(state_.cells, 1 - side);
  RunIntoBoxSight sight{.runs = &seen, .cells = &cells, .ways = ways_from_ball()};
  for (size_t n = 0; n < team.men.size(); ++n) sight.broke_away[n] = team.men[n].broke_away, sight.in_front[n] = team.formed.shape.seats[1][n].row == static_cast<int32_t>(ShapeRow::attack);
  for (size_t p = 0; p < sight.meets_ball.size(); ++p) sight.meets_ball[p] = board_.players[p].meets_ball;
  if (is_player(board_.owner)) sight.holder_since = state_.actions[at(board_.owner)].frames;
  RunOrder order = run_into_box(sight, man, mine.box, times);
  if (order.keeps_way) mine.box.corners = mine.way.corners, mine.box.corner = mine.way.corner, mine.box.arrives_by = mine.way.arrives_by;
  if (order.breaks_away) mine.broke_away = match_.frame;
  return order;
}

PlayerDecision TeamsInFrame::runs(int32_t player, int32_t work, RunTimes& times) {
  const size_t p = at(player), side = at(side_of(player));
  const int man = player % kShapeMen;
  const TeamPlay& team = state_.teams[side];
  ManPlay& mine = state_.teams[side].men[at(man)];
  if (state_.actions[p].task != work) mine.past = {}, mine.box = {};
  const RunSight seen = runs_of(side, closing(side), team.orders, team.has_ball != 0);
  RunOrder order;
  if (work == Run::to_cross) {
    order = runs_in(side, man, seen, times);
  } else {
    RunPastSight sight{.runs = &seen, .ways = ways_from_ball()};
    for (size_t n = 1; n < state_.history.runs.size() && !is_player(sight.had_it_last); ++n)
      if (is_player(state_.history.runs[n].owner)) sight.had_it_last = state_.history.runs[n].owner;
    order = run_past(sight, man, mine.past, times);
  }
  Going goes = closely(work, order);
  goes.eases = order.eases, goes.walk.arrives_by = order.arrives_by;
  if (order.keeps_way) goes.walk.corners = mine.way.corners, goes.walk.corner = mine.way.corner, goes.walk.arrives_by = mine.way.arrives_by;
  goes.walk.target = kept_out_of_goals(board_.players[p].place, goes.walk.target, match_.pitch);
  return goes_as_told(player, goes);
}

}  // namespace pes::match
