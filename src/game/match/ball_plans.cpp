#include "match/ball_plans.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/gait.h"
#include "match/kick_order.h"
#include "match/next_play.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/possession.h"
#include "match/reach_time.h"
#include "match/reaction_time.h"
#include "match/tackle_choice.h"
#include "match/trap_rules.h"
#include "match/way_plan.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kSprints = 4, kRuns = 3;
constexpr int32_t kDribbleTouch = 6, kLoftedTouch = 3, kHighPass = 3;

// What all players see alike.
struct Scene {
  MatchState& state;
  std::span<const PlayerTraits, 22> traits;
  const MoveMatch& match;
  const PlayerSetting& setting;
  MatchBoard board;
  int32_t since = 0;
};

class Look final : public BallLook, RunTimes {
 public:
  Look(const Scene& scene, int32_t player, const BallPlan& plan)
      : plan_(plan), around_(situation(scene.state, player, {}, scene.traits[static_cast<size_t>(player)], scene.match, scene.setting)),
        he_(reacher(scene.state, around_)), view_(view(scene, player)) {}

  BallMeeting meets(int32_t pace, int32_t not_before) override {
    view_.before = pace == kSprints ? plan_.at : plan_.at_run, view_.how_before = static_cast<BallSource>(plan_.how);
    return match::meets(view_, *this, pace, not_before);
  }
  int32_t frames_to(const Vec3& place) override {
    const auto time = time_to_reach(he_, {.place = place});
    return time ? time->frames(he_.around.match.rate) : 0;
  }
  std::optional<float> seconds_to(const Vec3& place, int32_t pace) override {
    const auto time = time_to_reach(he_, {.place = place, .pace = pace});
    return time ? std::optional(time->seconds) : std::nullopt;
  }

 private:
  BallMeetingView view(const Scene& c, int32_t player) const {
    const MatchState& state = c.state;
    const BallControl& last = state.control;
    const auto i = static_cast<size_t>(player);
    BallMeetingView v{.board = c.board, .player = player, .holder = state.next_play.holder, .first = state.next_play.first, .goalkeepers = c.match.goalkeepers, .attack_side = {attack_sign(0), attack_sign(11)},
                      .side_has = state.history.side, .plays_next = state.next_play.player, .touch_kind = last.touch_kind, .since = c.since,
                      .pass_kind = state.history.touches[0].cross ? kHighPass : 0, .receiver = state.ball_report.published.kick.receiver};
    const Vec3 step = mean_step(state.bodies[i], 1);
    v.trap_frames = TrapRules::soonest(around_.runner, c.board.rate), v.tackle_frames = soonest_tackle(step, state.motion[i].facing, c.setting.tackling, c.board.rate);
    if (const KeeperPlay& keeper = state.keepers[i / 11]; c.match.goalkeepers[i / 11] == player) v.hands = keeper.hands.handles != 0;
    v.stop_offset = plan_.stops, v.reacts_in = state.reactions.published[i];
    for (size_t p = 0; p < v.soon.size(); ++p) v.soon[p] = state.plans[p].soon;
    if (is_player(v.holder)) v.pace = state.actions[static_cast<size_t>(v.holder)].pace, v.has_way = v.pace != 0;
    return v;
  }

  const BallPlan& plan_;
  const MoveSituation around_;
  const Reacher he_;
  BallMeetingView view_;
};

Vec3 expected(const MatchState& state, size_t p, const PlayerSetting& setting, float rate) {
  const PlayerMovement& motion = state.motion[p];
  return expected_step(motion.position - motion.position_before, motion.facing, gait_of(state, p, setting.animation, rate), rate);
}

}  // namespace

bool looks_anew(const BallPlanView& v) {
  if (!v.dribbles_on && (v.since == 0 || (v.since == 2 && !v.side_has) || v.jumped)) return true;
  const int32_t every = static_cast<int32_t>(5 * static_cast<uint32_t>(v.rate) / 48);
  return v.since > 1 && (v.since - 1) % every == v.player % every;
}

void count_down(BallPlan& plan) { plan.fooled -= plan.fooled != 0; }

void renew_plan(BallPlan& plan, const BallPlanView& v, BallLook& look) {
  constexpr float kElsewhere = 80.0f;
  count_down(plan);
  if (plan.known != 0 && !looks_anew(v)) return;
  plan.known = true;
  const BallMeeting sprint = look.meets(kSprints, 0);
  plan.newest = sprint.place, plan.frames = sprint.frames;
  if (angle(v.facing, direction(v.place, sprint.place)) > kElsewhere) plan.fooled = 0;
  if (plan.fooled == 0) plan.at = sprint.place, plan.with_opponent = sprint.with_opponent, plan.how = static_cast<int32_t>(sprint.how);
  plan.soon = sprint.how == BallSource::to_his_action ? sprint.frames : look.frames_to(plan.at);
  plan.run_frames = sprint.frames;
  if (plan.fooled != 0) return;
  const BallMeeting run = look.meets(kRuns, sprint.frames);
  plan.at_run = run.place, plan.run_frames = run.frames;
  if (run.sees_skill) plan.fooled = static_cast<int32_t>(35 * static_cast<uint32_t>(v.rate) / 100);
}

float arrival_of(const BoardPlayer& he, int32_t soon, bool owns, const BallPath& ball, float rate) {
  if (he.action == 82 || he.action == 87 || he.action == 88 || he.work == 123) return kNeverThere;   // what these are is not established but for 87
  if (!owns) return static_cast<float>(soon);
  const float step = std::sqrt((he.expected.y * he.expected.y + he.expected.x * he.expected.x) + he.expected.z * he.expected.z), slowest = per_frame(16.0f, rate), fastest = per_frame(25.0f, rate);
  return level(he.place, ball.point(static_cast<int32_t>(rate * 0.25f + 1.0f)).position) / (step <= fastest ? std::fmax(slowest, step) : fastest);
}

int32_t first_in_line(const MatchState& state, int32_t side) {
  int32_t first = kNoPlayer;
  for (int32_t p = 11 * side; p < 11 * side + 11; ++p) {
    const auto i = static_cast<size_t>(p);
    if (state.bodies[i].now.clip >= 0 && (!is_player(first) || state.plans[i].listed < state.plans[static_cast<size_t>(first)].listed)) first = p;
  }
  return first;
}

int32_t first_at_ball(const MatchState& state, int32_t side) {
  const int32_t first = first_in_line(state, side);
  return static_cast<int32_t>(is_player(first) ? state.plans[static_cast<size_t>(first)].listed : kNeverThere);
}

int32_t second_at_ball(const MatchState& state, int32_t side) {
  const int32_t first = first_in_line(state, side);
  float second = kNeverThere;
  for (int32_t p = 11 * side; p < 11 * side + 11; ++p)
    if (const auto i = static_cast<size_t>(p); p != first && state.bodies[i].now.clip >= 0) second = std::min(second, state.plans[i].listed);
  return static_cast<int32_t>(second);
}

void list_arrivals(MatchState& state, const MoveMatch& match, const PlayerSetting& setting, bool measured) {
  const BallPath& ball = state.ball_path.published;
  const int32_t owner = state.control.owner, since = is_player(owner) ? state.history.runs[0].frames : match.frame - state.control.touch_frame;
  if (!measured && since != 1 && since != 3) return;
  for (size_t p = 0; p < state.plans.size(); ++p) {
    if (state.bodies[p].now.clip < 0) continue;
    const PlayerMovement& motion = state.motion[p];
    BoardPlayer he{.place = motion.position, .action = state.actions[p].kind, .work = state.actions[p].task};
    const bool owns = static_cast<int32_t>(p) == owner;
    if (owns) he.expected = expected(state, p, setting, match.rate);
    state.plans[p].listed = arrival_of(he, state.plans[p].soon, owns, ball, match.rate);
  }
}

void renew_plans(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& given, const PlayerSetting& setting) {
  if (given.phase != 1) return;
  const BallHistory::Touch &last = state.history.touches[0], &before = state.history.touches[1];
  const int32_t since_touch = std::min(given.phase_frames, given.frame - state.control.touch_frame);
  const MoveMatch match = with_ball(given, state);
  std::optional<Scene> scene;   // only in frames in which somebody looks
  std::array<BallPlan, kPlayers> renewed = state.plans;
  for (size_t i = 0; i < renewed.size(); ++i) {
    if (state.bodies[i].now.clip < 0) continue;
    const auto player = static_cast<int32_t>(i);
    BallPlan& plan = renewed[i];
    const ManPlay& man = state.teams[i / 11].men[i % 11];
    const Vec3 stops = match.goalkeepers[i / 11] == player ? state.keepers[i / 11].stops : man.decides ? man.stops : stop_offset(state.motion[i], state.bodies[i], {}, expected(state, i, setting, match.rate), state.actions[i].kind, match.rate);
    if (plan.known == 0) plan.stops = stops;
    const BallPlanView v{.player = player, .since = is_player(state.control.owner) ? state.history.runs[0].frames : since_touch, .dribbles_on = last.kind == kDribbleTouch && last.player == before.player,
                         .side_has = state.history.side == team_of(player), .jumped = state.next_play.jumped != 0, .place = state.motion[i].position, .facing = state.motion[i].facing, .rate = given.rate};
    if (plan.known != 0 && !looks_anew(v)) {
      count_down(plan);
    } else {
      if (!scene) scene.emplace(Scene{state, traits, match, setting, board_of(state, match, setting), since_touch});
      Look look(*scene, player, plan);
      renew_plan(plan, v, look);
    }
    plan.stops = stops;
  }
  state.plans = renewed;
}

void look_ahead(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting) {
  keep_goal_ways(state, match);
  place_next_play(state, match, setting);
  const bool measured = keep_ball_distances(state, match);
  if (match.phase == 1) list_arrivals(state, match, setting, measured);
  name_first_men(state, match, setting);
  expect_next_man(state, match, setting);
  renew_reactions(state, traits, match, setting);
}

}  // namespace pes::match
