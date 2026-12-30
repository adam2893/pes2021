#include "match/match_board.h"

#include <algorithm>

#include "match/gait.h"
#include "match/match_state.h"
#include "match/next_play.h"
#include "match/player_frame.h"

namespace pes::match {
namespace {

constexpr int32_t kTraps = 7, kSkill = 18, kStaggers = 21;
constexpr Vec3 kAway{0.0f, 0.0f, 1000.0f};   // somebody who does not play is near nothing
constexpr bool has_touch(int32_t action) { return action != 0 && action != 2 && action != 3; }

}  // namespace

MatchBoard board_of(const MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting) {
  const BallPath& ball = state.ball_path.published;
  const int32_t owner = state.control.owner;
  MatchBoard b{.ball = ball, .pitch = match.pitch, .rate = match.rate, .owner = owner, .next = is_player(owner) ? owner : state.next_play.player, .next_place = state.next_play.place, .phase = match.phase, .frame = match.frame};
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
    if (has_touch(action.kind)) o.touch = touch_frame(state, p, setting.animation, match.rate);
    o.touched = state.control.touch_player == number && match.frame - state.control.touch_frame < action.frames;
    o.lies = action.kind == kStaggers && action.stagger.step == 1;
    o.work = action.task, o.height_cm = static_cast<int32_t>(traits[p].height), o.jump = traits[p].jump;
    arrival = {number, static_cast<float>(frames_to_ball(ball, o.place, match.rate))};
  }
  for (auto& side : b.arrivals) std::ranges::stable_sort(side, {}, &Arrival::frames);
  return b;
}

}  // namespace pes::match
