#include "match/match_board.h"

#include <algorithm>
#include <numeric>

#include "match/action_groups.h"
#include "match/ball_plans.h"
#include "match/gait.h"
#include "match/match_state.h"
#include "match/player_contacts.h"
#include "match/player_frame.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kTraps = 7, kSkill = 18, kStaggers = 21;
constexpr Vec3 kAway{0.0f, 0.0f, 1000.0f};   // somebody who does not play is near nothing
constexpr bool has_touch(int32_t action) { return action != 0 && action != 2 && action != 3; }

// The original keeps one way for all of them (byte 284 of the action's record).
float ball_way(const PlayerAction& a) { return kicks_in_play(a.kind) ? a.kick.direction : a.kind == kTraps ? math::wrapped_degrees(a.trap.way_after) : a.dribble.asked_way; }
Vec3 watched(const Gaze& gaze, const Vec3& ball) { return gaze.steps_kind == Gaze::place ? gaze.steps_at : ball; }

}  // namespace

MatchBoard board_of(const MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting) {
  const BallPath& ball = state.ball_path.published;
  const int32_t owner = state.control.owner;
  MatchBoard b{.ball = ball, .pitch = match.pitch, .rate = match.rate, .owner = owner, .next = state.next_play.expected, .next_place = state.next_play.place, .phase = match.phase, .frame = match.frame};
  for (size_t p = 0; p < b.players.size(); ++p) {
    BoardPlayer& o = b.players[p];
    const auto number = static_cast<int32_t>(p);
    Arrival& arrival = b.arrivals[static_cast<size_t>(side_of(number))][p % 11];
    o.place = o.aim = kAway;
    arrival = {kNoPlayer, static_cast<float>(BallPath::kPoints)};
    const PlayerMovement& motion = state.motion[p];
    const PlayerAction& action = state.actions[p];
    if (state.bodies[p].now.clip < 0) continue;
    o.place = motion.position, o.step = motion.position - motion.position_before, o.facing = motion.facing, o.gait = gait_of(state, p, setting.animation, match.rate);
    o.expected = expected_step(o.step, o.facing, o.gait, match.rate), o.aim = action.target;
    o.action = action.kind, o.clip = motion.clip, o.row = action.kind == kTraps ? action.trap.row : action.kind == kSkill ? action.skill.row : -1;
    o.played = frames_played(state.bodies[p], motion.clip, {setting.animation, 1.0f, match.rate});
    if (has_touch(action.kind)) o.touch = shown_touch_frame(state, p, setting.animation, match.rate), o.limb = limb_at_ball(setting.animation.info, motion, action.touch);
    o.sent_way = level_squared(motion.position_before, action.target) == 0.0f ? motion.facing : direction(motion.position_before, action.target);
    o.way = motion.way, o.kmh = kmh_from(level(o.step, {}), match.rate), o.ball_way = ball_way(action), o.looks_at = watched(state.gazes[p], ball.point(0).position);
    if (const PlayerBody::Glide& glide = state.bodies[p].glide; glide.frames != 0) o.glides = glide.frames - glide.frame;
    o.touched = state.control.touch_player == number && match.frame - state.control.touch_frame < action.frames;
    o.gave_up = is_open_play_kick(action.kind) && action.kick.step == KickStep::broken_off;
    o.lies = action.kind == kStaggers && action.stagger.step == 1;
    o.work = action.task, o.height_cm = static_cast<int32_t>(traits[p].height), o.jump = traits[p].jump;
    o.meets_ball = state.plans[p].at, o.newest_meeting = state.plans[p].newest, o.soon = state.plans[p].soon, o.run_frames = state.plans[p].run_frames;
    arrival = {number, state.plans[p].listed};
  }
  for (auto& side : b.arrivals) std::ranges::stable_sort(side, {}, &Arrival::frames);
  for (size_t side = 0; side < 2; ++side) {   // with nobody else on the pitch the line is the halfway line
    const float up = side == 0 ? 1.0f : -1.0f, own_goal = match.pitch.goal.line;
    float last = own_goal;
    for (size_t p = 11 * side; p < 11 * side + 11; ++p)
      if (state.bodies[p].now.clip >= 0 && static_cast<int32_t>(p) != match.goalkeepers[side]) last = std::min(last, up * b.players[p].place.x);
    b.last_line[side] = last == own_goal ? 0.0f : up * last;
  }
  return b;
}

std::array<int32_t, 3> nearest_to_ball(const MatchBoard& board, int32_t side) {
  std::array<int32_t, 11> men;
  std::iota(men.begin(), men.end(), 11 * side);
  std::ranges::stable_sort(men, {}, [&](int32_t p) { return level_squared(board.players[static_cast<size_t>(p)].place, board.ball.point(0).position); });
  return {men[0], men[1], men[2]};
}

}  // namespace pes::match
