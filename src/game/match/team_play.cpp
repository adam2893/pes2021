#include "match/team_play.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "match/action_groups.h"
#include "match/ease_off.h"
#include "match/follow_opponent.h"
#include "match/gait.h"
#include "match/keeper_hands.h"
#include "match/keeper_play.h"
#include "match/match_state.h"
#include "match/pass_lanes.h"
#include "match/pitch_math.h"
#include "match/player_frame_kick.h"
#include "match/player_move_rules.h"
#include "match/reach_time.h"
#include "match/run_rules.h"
#include "match/shape_team.h"
#include "match/stand_behind.h"
#include "match/wait_to_react.h"
#include "match/walk_to_place.h"
#include "match/way_plan.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kWatches = 3, kHighKick = 9, kThrows = 66, kPunts = 65;    // kinds of action
constexpr int32_t kBasePosition = 1, kHoldsShape = 48;                      // kinds of work: of a man, and that the team gives him
constexpr int32_t kNoStyle = 8;                                             // MoveOrder::style: he has no wish
constexpr int32_t kPassTouch = 3, kHighPass = 3, kRestartTouch = 5;

constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }
int32_t of_side(int32_t player, int32_t side) { return is_player(player) && side_of(player) == side ? player : kNobodyInShape; }

// The men in the order of one of their distances, the nearest first.
template <typename Value>
std::array<uint8_t, kShapeMen> ranks(Value value) {
  std::array<int, kShapeMen> order;
  std::iota(order.begin(), order.end(), 0);
  std::ranges::stable_sort(order, {}, value);
  std::array<uint8_t, kShapeMen> rank{};
  for (size_t n = 0; n < order.size(); ++n) rank[at(order[n])] = static_cast<uint8_t>(n);
  return rank;
}

// How long he runs to somewhere, as he is now.
class OwnTimes final : public RunTimes {
 public:
  explicit OwnTimes(const MatchState& state, const MoveSituation& around) : he_(reacher(state, around)) {}
  std::optional<float> seconds_to(const Vec3& place, int32_t pace) override {
    const auto time = time_to_reach(he_, {.place = place, .pace = pace});
    return time ? std::optional(time->seconds) : std::nullopt;
  }

 private:
  const Reacher he_;
};

// The ball where it can be expected in a moment: whoever plays it, where he plays it to. 0x14063FDC0
Vec3 ball_soon(const MatchState& state, const MatchBoard& board) {
  const int32_t who = is_player(board.owner) ? board.owner : board.next;
  if (is_player(who) && kicks_in_play(board.players[at(who)].action) && board.players[at(who)].played > static_cast<int32_t>(board.rate) / 10) {
    const PlayerAction& action = state.actions[at(who)];
    const float way = asked_way_of(action), metres = action.kind == kHighKick ? 30.0f : 10.0f;
    return board.ball.point(0).position + Vec3{math::table_sine(way, metres), 0.0f, math::table_sine(way + 90.0f, metres)};
  }
  const int32_t kind = state.control.touch_kind;
  return ((kind >= 1 && kind <= 3) || kind == 16) && std::abs(board.frame - state.control.touch_frame) <= 5 ? board.ball.note.aim : board.next_place;
}

// 0x1406F7383
bool lies(const Stance& body, float size) {
  const auto [low, high] = std::minmax(body.pelvis.y, body.head.y);
  return high < 0.56f * size || low < 0.335f * size;
}

// The line of a team's midfield as it defends. 0x140A513A0
float midfield_line(const ShapeSight& s, const std::array<Seat, kShapeMen>& seats) {
  float low = 200.0f, high = 0.0f;
  for (size_t i = 0; i < s.men.size(); ++i)
    if (s.men[i].on_pitch && seats[i].row == static_cast<int32_t>(ShapeRow::midfield)) low = std::min(low, s.men[i].place.x), high = std::max(high, s.men[i].place.x);
  const float middle = (low - high) * 50.0f / 100.0f + high, least = s.up * 7.8f + s.own_lines().back;
  return s.up * middle > s.up * least ? middle : least;
}

}  // namespace

int32_t ball_zone_of(const ShapeSight& s, const std::array<Seat, kShapeMen>& seats, int32_t before) {
  const Vec3& ball = s.ball;
  const TeamLines &own = s.own_lines(), &other = s.lines[at(1 - s.side)];
  const float along = s.up * ball.x;
  const auto line = [&](float x, float metres) { return s.up * (s.up * metres + x); };
  // It stays where it is until the ball is two metres past the border.
  float stays = before == 0 ? -2.0f : before == 1 || before == 2 ? 2.0f : 0.0f;
  if (along > line((other.middle - other.back) * 50.0f / 100.0f + other.back, stays)) return 0;
  if (before == 4) stays = 2.0f;
  else if (before == 2 || before == 3) stays = -2.0f;
  if (along <= line(own.back, stays)) return 4;
  if (before == 2) stays = -2.0f;
  else if (before == 1 || before == 3) stays = 2.0f;
  if (std::fabs(ball.z) > s.pitch.penalty_area_half_width + stays) return 2;
  if (before == 1) stays = -2.0f;
  else if (before == 3) stays = 2.0f;
  return along > line(midfield_line(s, seats), stays) ? 1 : 3;
}

TeamsInFrame::TeamsInFrame(MatchState& state, const std::array<TeamSheet, 2>& sheets, const TeamTuning& tuning, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting)
    : state_(state), sheets_(sheets), tuning_(tuning), traits_(traits), match_(with_ball(match, state)), setting_(setting), board_(board_of(state, match, setting)), pitch_(view_of(state, setting, match)), going_for_it_(going_for_it()) {
  for (size_t side = 0; side < 2; ++side) lines_[side] = lines_of(state, match, side, &at_line_[side]);
  for (size_t side = 0; side < 2; ++side) sights_[side] = look(side, sheets[side], tuning), walks_[side] = look_around(side, sheets[side], tuning);
  if ((match_.frame & 3) == 3) {             // the original fills them in every fourth frame, before the teams think
    state_.cells = PitchCells(match_.pitch).men(pitch_, state_.distances, match_.rate);
    state_.rooms = room_cells(pitch_, match_.pitch, lines_[0].offside, lines_[1].offside, match_.rate);
  }
}

ShapeSight TeamsInFrame::look(size_t side, const TeamSheet& sheet, const TeamTuning& tuning) const {
  const TeamPlay &team = state_.teams[side], &others = state_.teams[1 - side];
  const auto own = static_cast<int32_t>(side);
  const int32_t first = kShapeMen * own, second = kShapeMen - first;
  const KeptDistances::Goal& goal = state_.distances.goal(attack_sign(second));   // the own one
  ShapeSight s{.pitch = match_.pitch, .tuning = tuning.shape, .side = own, .up = attack_sign(first), .phase = team.has_ball ? Phase::attacking : Phase::defending, .has_ball = team.has_ball != 0,
               .in_play = match_.phase == 1, .restart = match_.restart, .lines = lines_, .instructions = sheet.instructions, .numbers = sheet.numbers, .advanced = sheet.advanced,
               .roles = team.formed.shape.roles, .before = &team.formed.shape, .rate = match_.rate};
  const int32_t has_it = state_.history.runs[0].owner;
  s.nearest_to_ball = state_.next_play.first[side], s.other_nearest = state_.next_play.first[1 - side];
  s.has_ball_now = of_side(has_it, own), s.who_has_ball = is_player(has_it) ? has_it : kNobodyInShape, s.since_touch = match_.frame - state_.control.touch_frame;
  s.receiver = board_.next, s.holder = board_.owner, s.in_hands = is_player(board_.owner) && state_.control.held_by(board_.owner);
  s.real_ball = board_.ball.point(0).position, s.ball_height = state_.ball.now.position.y, s.ball = board_.next_place, s.ball_soon = ball_soon(state_, board_);
  s.ball_velocity = match_.ball_velocity;
  s.front_tier = match_.level[side] / 100, s.fluid = sheet.fluid, s.plan = sheet.plan, s.plan_forwards = sheet.plan_forwards;
  s.long_kick_out = state_.control.touch_kind == kPassTouch && state_.history.touches[0].cross != 0;
  if (s.in_play && s.restart == Restart::kick_off) s.since_kick_off = static_cast<uint32_t>(match_.phase_frames);
  s.only_restarted = state_.control.touch_kind == kRestartTouch;
  s.restart_side = match_.restart_side, s.part = match_.phase, s.part_frames = match_.phase_frames;
  s.ball_zone = team.ball_zone, s.line_pushes = !s.has_ball;
  for (size_t p = 0; p < s.facing.size(); ++p) s.facing[p] = board_.players[p].facing;

  const auto line_rank = ranks([&](int i) { return goal.along[at(first + i)]; }), goal_rank = ranks([&](int i) { return goal.squared[at(first + i)]; });
  for (int i = 0; i < kShapeMen; ++i) {
    const size_t p = at(first + i);
    const BoardPlayer& he = board_.players[p];
    const SheetMan& listed = sheet.men[at(i)];
    const WayPlan& way = team.men[at(i)].way;
    s.men[at(i)] = {.on_pitch = pitch_.players[p].takes_part, .styles = listed.styles[static_cast<size_t>(s.roles[at(i)])], .place = he.place, .steered = traits_[p].help.by_user, .runs_to = way.corners != 0 ? next_point(way) : he.aim,
                    .sent_to_support = true, .rank_from_line = line_rank[at(i)], .rank_from_goal = goal_rank[at(i)], .from_line = goal.along[p], .goal_squared = goal.squared[p],
                    .in_air = listed.in_air, .in_air_listed = listed.in_air, .defending = listed.defending, .switches_at_once = listed.switches_at_once};
    ShapeMan& man = s.men[at(i)];
    const ManOrders& told = team.orders[at(i)];
    const ManOrders::Entry& last = told.written[at(told.newest)];
    man.task = told.task, man.told_x = told.place.x, man.next_task = told.next_task, man.next_x = told.next_place.x, man.task_frames = last.until - last.since;
    if (man.follows = team.marks.follows[at(i)]; is_player(man.follows)) man.followed_squared = level_squared(he.place, board_.players[at(man.follows)].place);
    s.others[at(i)] = {.on_pitch = pitch_.players[at(second + i)].takes_part, .place = board_.players[at(second + i)].place, .task = others.orders[at(i)].task};
  }
  s.other_roles = others.formed.shape.roles;
  s.other_to_ball = board_.arrivals[1 - side][0].frames;
  s.nearest_to_ball_in = {is_player(s.nearest_to_ball) ? board_.frames_of(s.nearest_to_ball) : board_.arrivals[side][0].frames, is_player(s.other_nearest) ? board_.frames_of(s.other_nearest) : s.other_to_ball};

  // The man at the ball.
  const int32_t at_ball = is_player(s.has_ball_now) ? s.has_ball_now : is_player(s.nearest_to_ball) ? s.nearest_to_ball : first;
  const BoardPlayer& he = board_.players[at(at_ball)];
  s.at_ball = {.can_turn = !gait_stands(he.gait), .wants_to = he.ball_way, .runs_to = math::direction_degrees(he.expected), .ball_way = match_.ball_way};
  if (const int32_t player = of_side(is_player(s.holder) ? s.holder : s.nearest_to_ball, own); is_player(player)) s.holder_level = sheet.men[at(player - first)].wishes[1];
  if (is_player(s.holder)) s.holder_step = board_.players[at(s.holder)].expected;
  return s;
}

WalkSight TeamsInFrame::look_around(size_t side, const TeamSheet& sheet, const TeamTuning& tuning) const {
  const ShapeSight& t = sights_[side];
  const TeamPlay& team = state_.teams[side];
  const int32_t first = t.player(0), keeper = match_.goalkeepers[side], theirs = match_.goalkeepers[1 - side], holder = t.holder, nearest = t.nearest_to_ball;
  const auto action = [&](int32_t player) { return is_player(player) ? board_.players[at(player)].action : 0; };
  WalkSight w{.team = &t, .pitch = &pitch_, .kept = &state_.distances, .tuning = tuning.walk, .play_frames = match_.phase_frames, .restart_frames = match_.phase_frames,
              .touch_kind = state_.control.touch_kind, .touch_detail = state_.history.touches[0].cross ? kHighPass : 0, .quickest_to_ball = board_.arrivals[side][0].frames,
              .receiver_to_ball = board_.frames_of(t.receiver), .at_their_line = at_line_[1 - side]};
  w.keeper = is_player(keeper) ? keeper : kNobodyInShape, w.their_keeper = is_player(theirs) ? theirs : kNobodyInShape, w.keeper_kicks_out = action(keeper) == kPunts;
  const auto in_own_area = [&](const Vec3& p) { return std::fabs(p.x) > t.pitch.penalty_area_x && std::fabs(p.z) < t.pitch.penalty_area_half_width && !(t.up * p.x > 0.0f); };   // 0x140A72E70
  w.keeper_has_it = is_player(keeper) && holder == keeper && (t.in_hands || in_own_area(board_.players[at(keeper)].place));
  w.run_frames = state_.history.runs[0].frames;
  if (is_player(keeper) && holder == keeper && action(keeper) == kThrows) w.throws_to = state_.keepers[side].plan.to;
  w.holder_about_to_pass = (action(holder) == 27 || action(holder) == 28 || action(holder) == kThrows) && board_.players[at(holder)].before_touch();
  w.nearest_goes_to_it = at_the_ball(action(nearest));
  if (const int32_t player = of_side(is_player(holder) ? holder : nearest, t.side); is_player(player)) w.holder_wishes = sheet.men[at(player - first)].wishes;
  for (const int32_t who : {nearest, t.receiver, holder})                                                  // 0x1405969B0
    if (of_side(who, t.side) == who && is_player(who)) w.at_ball = who;
  w.at_ball_frames = board_.frames_of(w.at_ball);
  const BallHistory::Touch& played = state_.history.touches[state_.history.touches[0].player == holder];
  w.played_from = played.place, w.played_frames = std::abs(match_.frame - played.frame);
  w.won_frames = match_.frame - team.won_at;
  w.followed = state_.teams[1 - side].marks.follows;
  for (size_t i = 0; i < w.men.size(); ++i) {
    WalkMan& man = w.men[i];
    const ManPlay& mine = team.men[i];
    man.share = team.formed.turnover.share[i], man.kind = kHoldsShape, man.offers_himself = team.formed.shape.supports[i] != 0;
    const ManOrders& told = team.orders[i];
    man.told = told.place, man.hurries = told.manner[4] == 1, man.at_once = told.manner[16] != 0, man.watches_less = told.manner[19] != 0, man.curves = told.manner[24] != 0, man.to_ball_side = told.manner[28] == 1;
    man.last_run = told.written[at((told.newest + 3) % 4)].task, man.marks_closely = team.markers[i].alone != 0;
    man.looks_at = board_.players[at(first) + i].looks_at, man.way_pace = mine.way.pace_now(), man.may_hurry = true, man.joined = mine.joined != 0;
  }
  for (size_t p = 0; p < w.walkers.size(); ++p) {
    const PlayerAction& now = state_.actions[p];
    const WayPlan& way = match_.goalkeepers[p / kShapeMen] == static_cast<int32_t>(p) ? state_.keepers[p / kShapeMen].way : state_.teams[p / kShapeMen].men[p % kShapeMen].way;
    w.walkers[p] = {.action = now.kind, .pace = now.pace, .work = now.task, .is_down = lies(state_.bodies[p].stance, traits_[p].size()), .way = way_points(way), .next = way.at, .way_end = way.corners != 0 ? way.end : now.target};
  }
  return w;
}

PlayerDecision TeamsInFrame::keeps_goal(int32_t player) {
  const size_t side = at(side_of(player));
  std::optional<KeeperTask> in_hands;
  if (state_.control.held_by(player) && state_.control.touch_frame < match_.frame) {
    const KickAbilities& his = traits_[at(player)].kicking;
    HandsSight sight{.around = walks_[side], .reach = setting_.from_hands, .player = player, .held_frames = walks_[side].run_frames, .throws_far = his.has(Skill::LongKeeperThrow), .low_punts = his.has(Skill::LowPunt)};
    for (int32_t n = 0; n < kShapeMen; ++n) sight.heights[at(n)] = static_cast<int32_t>(traits_[at(sights_[side].player(n))].height);
    in_hands = static_cast<KeeperTask>(play_from_hands(sight, state_.keepers[side].plan));
  }
  return keeper_order(state_, player, traits_, match_, setting_, nullptr, in_hands);
}

PlayerDecision TeamsInFrame::goes_to_place(int32_t player) {
  const size_t p = at(player), side = at(side_of(player));
  const int man = player % kShapeMen;
  if (state_.teams[side].at_ball.player == player) state_.teams[side].at_ball = {};
  const WalkSight& sight = walks_[side];
  const Vec3 ball = board_.ball.point(0).position;
  if (!can_walk_to_place(sight)) {
    state_.teams[side].men[at(man)] = {};
    PlayerDecision out{.missing = true};
    out.order.move = {.kind = kBasePosition, .target = board_.players[p].place, .look_at = ball, .style = kNoStyle, .exact = true}, out.order.action = kWatches;
    return out;
  }
  if (has_to_wait(player)) return waits(player);
  if (const int32_t work = work_at_ball(player); work != 0) return goes_at_ball(player, work);
  const MoveSituation around = situation(state_, player, {}, traits_[p], match_, setting_);
  OwnTimes times(state_, around);
  const int32_t task = state_.teams[side].orders[at(man)].task;
  if (task == Run::overlap || task == Run::to_cross) return runs(player, task, times);
  if (task == Task::marks || task == Task::covers || task == Task::shuts_out) {
    const auto decide = task == Task::marks ? follow_opponent : task == Task::covers ? stand_behind : stand_in_lane;
    Going goes = closely(task, decide(closing(side), man, times));
    goes.eases = task == Task::covers && goes.early;
    goes.walk.target = kept_out_of_goals(board_.players[p].place, goes.walk.target, match_.pitch);
    return goes_as_told(player, goes);
  }
  const RunSight around_him = runs_of(side, closing(side), state_.teams[side].orders, state_.teams[side].has_ball != 0);
  const RunRules rules(around_him);
  const WalkOrder walk = walk_to_place(sight, man, times, &rules);
  return goes_as_told(player, {.work = kBasePosition, .walk = walk, .looks_at = ball, .style = kNoStyle, .early = turns_early(sight, man, walk), .eases = may_ease_off(sight, man, walk)});
}

bool TeamsInFrame::has_to_wait(int32_t player) const { return state_.reactions.published[at(player)] != 0 && !traits_[at(player)].help.by_user; }
int32_t TeamsInFrame::since_touch() const { return is_player(state_.control.owner) ? state_.history.runs[0].frames : std::min(match_.phase_frames, match_.frame - state_.control.touch_frame); }

PlayerDecision TeamsInFrame::waits(int32_t player) {
  const size_t p = at(player), side = at(side_of(player));
  const int man = player % kShapeMen;
  ManPlay& mine = state_.teams[side].men[at(man)];
  const PlayerAction& action = state_.actions[p];
  const BoardPlayer& he = board_.players[p];
  const ManOrders& told = state_.teams[side].orders[at(man)];
  const CloserSight& sight = closing(side);
  if (action.task != kWaitsToReact) mine.waits = {};
  const WaitOrder goes = wait_to_react({.board = board_, .player = player, .since = since_touch(), .had_it = state_.history.runs[1].owner, .touches = state_.history.touches, .receiver = state_.ball_report.published.kick.receiver,
                                        .plays_now = he.touch != 0 && he.played == he.touch, .way = mine.way, .task = told.task, .next_task = told.next_task, .task_frames = action.task_frames,
                                        .covers = covered_place(sight, man), .keeps_eyes = setting_.pressing.given}, mine.waits);
  CloserOrder order{.target = kept_out_of_goals(he.place, goes.target, match_.pitch), .early = true, .pace = goes.pace, .action = goes.action, .looks_at = goes.looks_at};
  order.style = plain_style(sight, man, order);
  return goes_as_told(player, closely(kWaitsToReact, order));
}

PlayerDecision TeamsInFrame::goes_as_told(int32_t player, const Going& going) {
  const size_t p = at(player), side = at(side_of(player));
  ManPlay& mine = state_.teams[side].men[at(player % kShapeMen)];
  const WalkSight& sight = walks_[side];
  const BoardPlayer& he = board_.players[p];
  const WalkOrder& walk = going.walk;
  PlayerDecision out;
  PlayerOrder& o = out.order;
  o.move = {.kind = going.work, .target = he.place, .look_at = going.looks_at, .style = going.style, .exact = true};
  int32_t pace = walk.pace;
  float metres = level(he.place, walk.target);
  o.action = walk.action;
  if (walk.corners != 0) {
    const WayPoints points = way_points({.corners = walk.corners, .corner = walk.corner, .arrives_by = walk.arrives_by});
    o.move.route_points = points.count, o.move.route_end = points.point[at(points.count - 1)];
    Vec3 from = he.place;
    metres = 0.0f;
    for (int32_t i = 0; i < points.count; from = points.point[at(i++)]) metres += level(from, points.point[at(i)]);
  }
  const PlayerAction& action = state_.actions[p];
  if (going.eases)
    ease_off(board_, {.player = player, .target = walk.target, .looks_at = o.move.look_at, .metres = metres, .pace_now = mine.way.pace_now(), .work = action.task, .side_has = sight.team->has_ball,
                      .first = sight.team->nearest_to_ball == player, .attack_side = sight.team->up}, o.action, pace);
  mine.stops = stop_offset(state_.motion[p], state_.bodies[p], mine.way, he.expected, action.kind, match_.rate);
  plan_way(mine.way, {.place = he.place, .expected = he.expected, .stops = mine.stops, .action = action.kind, .before = action.before, .work = action.task, .style = mine.move.style, .asked = mine.action, .rate = match_.rate},
           {.work = going.work, .action = o.action, .target = walk.target, .pace = pace, .sharp = going.early, .corners = walk.corners, .corner = walk.corner, .arrives_by = walk.arrives_by});
  o.move.target = next_point(mine.way), o.move.speed = mine.way.pace_now(), o.move.kmh = kPaceKmh[at(o.move.speed)], o.move.exact = mine.way.corners == 0, o.move.early_turn = going.early;
  if (o.move.speed == 0) o.action = kWatches;
  o.move.look_elsewhere = o.action == kWatches;
  mine.decides = true, mine.move = o.move, mine.action = o.action, mine.joined = walk.joins, mine.bends = going.bends, mine.heads_to = direction(he.place, walk.target);
  return out;
}

void TeamsInFrame::think() {
  struct Published { TeamShape shape; ShapePlaces homes; TeamOrders orders; };
  const auto published = [&](size_t side) { const TeamPlay& team = state_.teams[side]; return Published{team.formed.shape, team.formed.of_phase[0], team.orders}; };
  const std::array<Published, 2> before{published(0), published(1)};
  for (size_t side = 0; side < 2; ++side) {
    TeamPlay& team = state_.teams[side];
    ShapeSight s = sights_[side];
    const bool has = state_.history.side == static_cast<int32_t>(side), changed = has != (team.has_ball != 0), mixes = match_.phase == 1 && match_.phase_frames > 1;
    s.before = &before[side].shape, s.has_ball = has;
    if (!can_place_block(s)) continue;
    follow_turnover(s, team.formed.shape, mixes, changed, match_.frame, team.formed.turnover);
    run_team_shape(s, mixes, match_.frame, team.formed);
    team.ball_zone = has ? TeamPlay::kOwnBall : ball_zone_of(s, before[side].shape.seats[0], team.ball_zone);
    if (has && changed) team.won_at = match_.frame;
    team.has_ball = has;
    if (match_.phase != 1) {
      if (!has && (match_.frame & 3) == 1) team.cover.plan = {};
      continue;
    }
    ShapeSight known = sights_[side];
    WalkSight around = walks_[side];
    known.before = &before[side].shape, around.team = &known;
    give_tasks(side, around, before[side].homes, before[side].orders, before[1 - side].orders, has);
  }
  count_defence();
}

}  // namespace pes::match
