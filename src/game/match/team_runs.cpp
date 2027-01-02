// Who runs without the ball while his team has it, and how he does it.
// Source: PES2021.exe 1.01.00, 0x1404F6C30 (when the team chooses its runs) and 0x140525530 (the manager).
// fidelity: runs.h and run_past.h are exact for what they are told; that comes from the match state here, and where that knows less than the original, a fixed value stands for it.
// placeholder (PH-21): a full back's run past the man with the ball is the only one. Nobody is sent into the box for a cross, because the behaviour for it is not there yet; what the plays of a team
// (its ideas and instructions) would change about a run is never set; the moment is always plainly good enough to go forward (RunSight::chance_to_attack); nobody is paired, crowded on a wing, or
// known to have an open way to his side.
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
  RunSight s{.closer = &closer, .before = &before, .touch_place = state_.history.touches[0].place, .their_ball_zone = state_.teams[1 - side].ball_zone, .into_the_box = false, .shape = &team.formed.shape, .has_ball = has_ball,
             .attack_level = t.attack_level, .first_at_ball = t.nearest_to_ball};
  for (size_t n = 0; n < s.men.size(); ++n) {
    const int32_t player = t.player(static_cast<int>(n));
    const PlayerTraits& his = traits_[at(player)];
    const PlayerAction& action = state_.actions[at(player)];
    RunMan& man = s.men[n];
    man = {.stage = action.task == Run::overlap ? team.men[n].past.stage : 0, .way_left = metres_left(around.walker(player), around.place(player)), .next_action = team.men[n].action, .next_way = asked_way_of(action),
           .awareness_listed = his.offensive_awareness, .good_header_listed = his.kicking.has(Skill::Heading), .weak_foot = his.kicking.weak_foot, .foot = his.kicking.left_footed ? 1 : 0};
    s.kinds[n] = around.men[n].kind;
    if (team.at_ball.player != player) continue;
    const HolderOrder &kick = team.at_ball.kick, &wants = team.at_ball.mind.order;
    if (wants.valid != 0) man.last_order = wants.work;
    if (kick.valid == 0) continue;
    man.kicks_how = how(kick), man.kicks_for = kick.whom;
    if (const CommandMemory& command = state_.commands[at(player)]; command.waiting.kicks()) man.next_action = command.action;
  }
  for (size_t p = 0; p < pitch_.players.size(); ++p)
    for (const size_t other : {0u, 1u}) s.from_touch_line[other][p] = pitch_.players[p].takes_part ? std::fabs((other == 0 ? match_.pitch.half_width : -match_.pitch.half_width) - board_.players[p].place.z) : KeptDistances::kNowhere;
  return s;
}

PlayerDecision TeamsInFrame::runs(int32_t player, RunTimes& times) {
  const size_t p = at(player), side = at(side_of(player));
  const int man = player % kShapeMen;
  const TeamPlay& team = state_.teams[side];
  ManPlay& mine = state_.teams[side].men[at(man)];
  if (state_.actions[p].task != Run::overlap) mine.past = {};
  const RunSight seen = runs_of(side, closing(side), team.orders, team.has_ball != 0);
  RunPastSight sight{.runs = &seen};
  for (size_t n = 1; n < state_.history.runs.size() && !is_player(sight.had_it_last); ++n)
    if (is_player(state_.history.runs[n].owner)) sight.had_it_last = state_.history.runs[n].owner;
  const RunOrder order = run_past(sight, man, mine.past, times);
  Going goes = closely(Run::overlap, order);
  if (order.keeps_way) goes.walk.corners = mine.way.corners, goes.walk.corner = mine.way.corner;
  goes.walk.target = kept_out_of_goals(board_.players[p].place, goes.walk.target, match_.pitch);
  return goes_as_told(player, goes);
}

}  // namespace pes::match
