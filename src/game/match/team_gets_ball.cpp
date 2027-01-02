// The man of a side who goes and gets the ball: what get_ball.h is told about the match, and its order as a movement.
// Source: PES2021.exe 1.01.00, 0x14094E0E0 (the frame of his work), 0x14092D580 (what the others, and he himself a frame later, can read of it) and 0x142106110 (his way; 0x140A76370: with the speed in km/h that he
// has asked for).
// fidelity: what he decides is exact for what he is told (get_ball.h). What he wants to do with the ball is published only when it is a kick: the original leaves his other wishes out as well, unless a user has them.
#include <algorithm>

#include "match/ball_ahead.h"
#include "match/gait.h"
#include "match/get_ball.h"
#include "match/holder_kick.h"
#include "match/match_state.h"
#include "match/pitch_math.h"
#include "match/player_frame.h"
#include "match/player_frame_trap.h"
#include "match/player_move_rules.h"
#include "match/reach_time.h"
#include "match/team_play.h"
#include "match/way_plan.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kWatches = 3, kTrap = 7;   // kinds of action

constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }

class OwnQuestions final : public GetBallQuestions {
 public:
  OwnQuestions(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
      : motion_(state.motion[at(around.player)]), he_(reacher(state, around)), trap_(state, traits, around, setting) {}
  std::optional<ReachTime> to(const ReachQuestion& question) override { return time_to_reach(he_, question); }
  std::optional<Vec3> ahead(int32_t action, const AheadQuestion& question) override { return ball_ahead(motion_, trap_.view(), action, question); }

 private:
  const PlayerMovement& motion_;
  const Reacher he_;
  const TrapFrame trap_;
};

// The pace of a way that is run at so many km/h. 0x140A76020
int32_t pace_of(float kmh) { return kmh > 22.0f ? 4 : kmh > 13.5f ? 3 : kmh > 8.0f ? 2 : kmh > 0.05f ? 1 : 0; }

}  // namespace

std::array<GetBallSight::Man, 22> TeamsInFrame::going_for_it() const {
  std::array<GetBallSight::Man, 22> men;
  for (size_t p = 0; p < men.size(); ++p) {
    const PlayerAction& action = state_.actions[p];
    const GetBallMemory& his = state_.teams[p / kShapeMen].men[p % kShapeMen].gets;
    men[p] = {.plays = pitch_.players[p].takes_part, .work_before = action.task_before, .contests = his.contests != 0, .kind = action.task == kGetTheBall ? his.kind : GetBallKind::runs};
  }
  return men;
}

PlayerDecision TeamsInFrame::gets_ball(int32_t player, const HolderOrder& order, const HolderOrder& kick, int32_t kick_action) {
  const size_t p = at(player), side = at(side_of(player)), other = 1 - side;
  const BoardPlayer& he = board_.players[p];
  const PlayerMovement& motion = state_.motion[p];
  const PlayerAction& action = state_.actions[p];
  ManPlay& mine = state_.teams[side].men[at(player % kShapeMen)];
  if (action.task != kGetTheBall) mine.gets = {.contests = mine.gets.contests};
  const MoveSituation around = situation(state_, player, {}, traits_[p], match_, setting_);

  const BallControl& ball = state_.control;
  const bool passed = (ball.touch_kind >= 1 && ball.touch_kind <= 3) || ball.touch_kind == 16;
  const TeamOrders& theirs = state_.teams[other].orders;
  const auto sent = std::ranges::find(theirs, Task::to_ball, &ManOrders::task);
  GetBallSight s{.board = board_, .player = player, .up = sights_[side].up > 0.0f ? 1 : -1, .side_has_ball = state_.teams[side].has_ball != 0, .men = going_for_it_,
                 .first_other = state_.next_play.first[other], .sent_other = sent == theirs.end() ? kNoPlayer : sights_[other].player(static_cast<int32_t>(sent - theirs.begin())), .other_keeper = match_.goalkeepers[other]};
  s.touch = {.kind = ball.touch_kind, .side = is_player(ball.touch_player) ? side_of(ball.touch_player) : 2, .frame = ball.touch_frame, .receiver = passed ? state_.ball_report.published.kick.receiver : kNoPlayer};
  s.since = since_touch();
  s.ball_way = match_.ball_way, s.ball_out = (state_.ball_report.published.area & kOutside) != 0, s.ball_collided = state_.ball_report.published.collided;
  for (size_t n = 0; n < s.sends_to.size(); ++n) s.sends_to[n] = state_.motion[n].way;
  s.runner = &around.runner, s.at_run = state_.plans[p].at_run, s.at_run_in = state_.plans[p].run_frames;
  s.next_action = kick_action, s.next_kick = kick_action != 0 ? kick_action : kTrap, s.kick_work = kick_action != 0 ? kick.work : 0, s.kick_way = mine.heads_to;
  s.ordered = s.hurries = order.valid != 0, s.ordered_to = order.to;
  s.body_facing = motion.facing, s.runs_to = motion.way, s.mean_step = mean_step(state_.bodies[p], 5), s.body_size = traits_[p].size(), s.stops = mine.stops, s.way = mine.way;
  OwnQuestions asks(state_, traits_[p], around, setting_);
  const GetBallOrder goes = get_ball(s, mine.gets, asks);
  const int32_t asked_pace = goes.speed < 0.0f ? goes.pace : pace_of(goes.speed);

  PlayerDecision out;
  PlayerOrder& o = out.order;
  o.action = goes.action;
  mine.stops = stop_offset(motion, state_.bodies[p], mine.way, he.expected, action.kind, match_.rate);
  plan_way(mine.way, {.place = he.place, .expected = he.expected, .stops = mine.stops, .action = action.kind, .before = action.before, .work = action.task, .style = mine.move.style, .asked = mine.action, .rate = match_.rate},
           {.work = kGetTheBall, .action = o.action, .target = goes.target, .pace = asked_pace, .sharp = goes.early});
  const int32_t pace = mine.way.pace_now();
  o.move = {.kind = kGetTheBall, .target = next_point(mine.way), .look_at = goes.looks_at, .style = goes.style, .speed = pace, .kmh = pace != 0 && goes.speed > 0.0f ? goes.speed : kPaceKmh[at(pace)],
            .exact = mine.way.corners == 0, .early_turn = goes.early};
  if (pace == 0) o.action = kWatches;
  o.move.look_elsewhere = o.action == kWatches;
  return out;
}

}  // namespace pes::match
