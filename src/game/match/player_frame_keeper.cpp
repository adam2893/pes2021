#include "match/player_frame_keeper.h"

#include <algorithm>
#include <array>

#include "match/gait.h"
#include "match/keeper_move.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {
constexpr float kNobodyArrives = 500.0f;   // KeeperView::rival_arrives
}

std::optional<MoveResult> move_as_keeper(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, MoveSituation& around, const PlayerSetting& setting) {
  if (!around.goalkeeper) return {};
  const size_t i = static_cast<size_t>(around.player);
  PlayerMovement& motion = state.motion[i];
  const PlayerBody& body = state.bodies[i];
  const Performer performer = traits.performer(setting.animation, around.match.rate);
  const Vec3& ball = around.ball.point(0).position;

  // shortcut: nobody is ever about to reach the ball, his way has one point, no restart is taken, and what the last touch says of the ball's flight is not known; when the
  // decisions (slice D) and the restarts (slice E) are here, they give KeeperView its other values.
  KeeperView view{.is_goalkeeper = true, .gait = gait_of(state, i, setting.animation, around.match.rate), .rival_arrives = kNobodyArrives, .ball_distance = level(motion.position, ball), .ball_way = direction(motion.position, ball)};
  view.in_play = around.match.phase == 1;
  view.frames_of_play = view.in_play ? around.match.phase_frames : 0;
  view.foot_led = std::ranges::any_of(body.feet.legs, [](const FootLead& leg) { return leg.leads(); });
  std::array<KeeperView::Playing, 2> clips;
  size_t count = 0;
  for (const PlayingClip* playing : {&body.now, &body.before})
    if (playing->clip >= 0 && playing->run_set == RunSet::none && (playing == &body.now || crossfades(body, performer))) clips[count++] = {playing->clip, playing->mirrored, playing->seconds()};
  view.clips = std::span(clips).first(count);
  view.step_of = [&](int32_t clip, float seconds) { return step_of_clip(clip, seconds, performer); };

  KeeperFrame frame = move_keeper(order.move, motion, around, view, state.actions[i].keeper, state.random[i]);
  if (frame.speed_class) around.speed_class = *frame.speed_class;
  return std::move(frame.result);
}

}  // namespace pes::match
