// What a team tells each of its men once its shape is settled: who looks after whom, who goes at the ball, who helps him, who covers him, who closes the ways of a pass, and where a marker stands.
// Source: PES2021.exe 1.01.00, 0x140535C60 (the order of it) and 0x140536210 (who goes at the ball).
// fidelity: marking.h and mark_place.h are exact for what they are told; that comes from the match state here, and where that knows less than the original, a fixed value stands for it.
// placeholder (PH-11): the rest of 0x140535C60, above all the help for a user (0x140536690), who closes the sides round the ball (0x140536FC0) and who guards the goal (0x1406377F0).
// placeholder (PH-18): nobody knows more or less of the plan than others, nobody has a mark given by it, no captain, wall, restart or press comes in, and everybody sees all around him.
#include <algorithm>

#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/match_state.h"
#include "match/pass_lanes.h"
#include "match/player_frame.h"
#include "match/press_helper.h"
#include "match/team_play.h"

namespace pes::match {
namespace {

constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }
constexpr int32_t kHoldsShape = 48;          // the kind of work that the team gives a man (+46920)

}  // namespace

// The own man who looks after the one with the ball, or after the other team's first at the ball while nobody has it, goes at him. 0x140536210
int32_t TeamsInFrame::send_first_man(size_t side, const MarkMemory& marks, TeamOrders& orders) const {
  const int32_t first = kShapeMen * static_cast<int32_t>(side), keeper = match_.goalkeepers[side], holder = board_.owner;
  if (match_.phase != 1 || (is_player(holder) && (side_of(holder) == side_of(first) || state_.control.held_by(holder)))) return kNobodyInShape;
  for (int n = 0; n < kShapeMen; ++n)                                                                // one of them has just played the ball
    if (const BoardPlayer& he = board_.players[at(first + n)]; he.touch != 0 && he.touch >= he.played && he.action >= 4 && he.action <= 10) return kNobodyInShape;
  if (state_.keepers[side].claims && is_player(keeper) && level(board_.players[at(keeper)].place, board_.next_place) < 6.0f) return kNobodyInShape;
  const int32_t whom = is_player(holder) ? holder : state_.next_play.first[1 - side];
  for (size_t n = 0; n < orders.size(); ++n)
    if (marks.follows[n] == whom && is_player(whom) && pitch_.players[at(first) + n].takes_part) {
      orders[n].give(Task::to_ball, match_.frame);
      return first + static_cast<int32_t>(n);
    }
  for (ManOrders& his : orders)
    if (his.task == Task::to_ball) his.clear(match_.frame);
  return kNobodyInShape;
}

MarkSight TeamsInFrame::marks_of(size_t side, const WalkSight& around, const ShapePlaces& homes, const TeamOrders& others_told, bool has_ball) const {
  const ShapeSight& t = *around.team;
  MarkSight s{.around = &around, .tuning = &tuning_.marks, .frame = match_.frame, .has_ball = has_ball, .last_restart = match_.restart, .homes = homes};
  for (size_t p = 0; p < s.players.size(); ++p) {
    const BoardPlayer& he = board_.players[p];
    const BallManPlay& at_ball = state_.teams[p / kShapeMen].at_ball;
    s.players[p] = {.played = he.played, .touch = he.touch, .wants_to = he.ball_way};
    if (at_ball.player == static_cast<int32_t>(p) && at_ball.kick.valid) s.players[p].next_kick = at_ball.kick.work, s.players[p].kicks_to = at_ball.kick.whom;
  }
  const BallControl& ball = state_.control;
  for (size_t n = 0; n < s.men.size(); ++n) s.men[n] = {.task = state_.teams[side].orders[n].task, .presses = state_.teams[side].helps.presses[n], .has_style_10 = t.men[n].has_style(10)}, s.others[n] = {.told_x = others_told[n].place.x};
  s.kick_for = (ball.touch_kind >= 1 && ball.touch_kind <= 3) || ball.touch_kind == 16 ? state_.ball_report.published.kick.receiver : kNobodyInShape;
  s.touch_side = is_player(ball.touch_player) ? side_of(ball.touch_player) : 2, s.touched_by = ball.touch_player, s.touch_frame = ball.touch_frame;
  s.ball_in_8 = board_.ball.point(8).position, s.deep_wing = (state_.ball_report.published.area & kDeepWing) != 0;
  s.user_helps = match_.user_plays(side), s.at_own_line = at_line_[side];
  return s;
}

void TeamsInFrame::give_tasks(size_t side, const WalkSight& around, const ShapePlaces& homes, const TeamOrders& told, const TeamOrders& others_told, bool has_ball) {
  TeamPlay& team = state_.teams[side];
  TeamOrders& orders = team.orders;
  const ShapeSight& t = *around.team;
  const int32_t first = t.player(0), second = kShapeMen - first, frame = match_.frame;
  if (team.formed.turnover.frames == 0)      // the ball has changed sides: whatever anybody was told is over. 0x1404F78DB
    for (ManOrders& his : orders) his.clear(frame);
  if ((frame & 1) == t.side) {
    Defence before;
    look_at_defence(side, around, homes, others_told, has_ball, before);
    RunSight seen = runs_of(side, before.closer, told, has_ball);
    const std::vector<FreeRoom> rooms = free_rooms(state_.rooms, match_.pitch);
    seen.rooms = rooms, choose_runs(seen, team.runs, orders);
  }
  const bool thinks = (frame & 3) == 0;      // of what a team with the ball does here, one frame in four
  if (has_ball && thinks) team.marks.changes_to.fill(kNobodyInShape), team.marks.changes_since.fill(0);
  const auto drop_first_man = [&] {
    for (ManOrders& his : orders)
      if (his.task == Task::to_ball) his.clear(frame);
  };
  if (!has_ball || thinks) {
    Defence before;
    look_at_defence(side, around, homes, others_told, has_ball, before);
    if (has_ball || (frame & 3) == 1) cover_first_man(before.closer, team.cover, orders);
    if (has_ball) drop_first_man();
    MarkSight s = marks_of(side, around, homes, others_told, has_ball);
    MarkerSight m{.marks = &s, .followed = team.marks.follows, .level = match_.level[side], .since_turnover = static_cast<int32_t>(team.formed.turnover.frames), .attack_level = t.attack_level, .ball_in_tenth = board_.ball.point(5).position};
    for (size_t n = 0; n < m.men.size(); ++n) {
      m.men[n] = {.speed = traits_[at(first) + n].runner.speed, .kind = kHoldsShape, .row = team.formed.shape.seats[0][n].row};
      m.others[n] = {.speed = traits_[at(second) + n].runner.speed};
    }
    assign_marks(s, team.marks);
    order_markers(s, team.marks, orders);
    if (!has_ball) {
      close_lanes(before.closer, team.marks, team.markers, team.shuts_out, orders), drop_first_man();
      const int32_t sent = send_first_man(side, team.marks, orders);
      send_helper({.closer = &before.closer, .now = &m, .shape = &team.formed.shape, .marks = &team.marks, .markers = &team.markers, .shuts_out = &team.shuts_out, .sent = sent, .first_at_ball = t.nearest_to_ball,
                   .peak_height = before.closer.path->peak_height, .line_mode = t.line_mode}, team.helps, orders);
    }
    for (size_t n = 0; n < s.men.size(); ++n) s.men[n].task = orders[n].task;
    place_markers(m, team.marks, team.markers, orders);
    if (has_ball) close_lanes(before.closer, team.marks, team.markers, team.shuts_out, orders);
  }
  for (ManOrders& his : orders) his.written[at(his.newest)].until = frame;
}

}  // namespace pes::match
