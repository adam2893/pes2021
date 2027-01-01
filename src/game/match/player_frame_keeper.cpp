#include "match/player_frame_keeper.h"

#include <algorithm>
#include <array>

#include "match/action_groups.h"
#include "match/ball_plans.h"
#include "match/gait.h"
#include "match/keeper_move.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {
}

std::optional<MoveResult> move_as_keeper(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, MoveSituation& around, const PlayerSetting& setting) {
  if (!around.goalkeeper) return {};
  const size_t i = static_cast<size_t>(around.player);
  PlayerMovement& motion = state.motion[i];
  const PlayerBody& body = state.bodies[i];
  const Performer performer = traits.performer(setting.animation, around.match.rate);

  KeeperView view{.is_goalkeeper = true, .gait = gait_of(state, i, setting.animation, around.match.rate), .rival_arrives = static_cast<float>(first_at_ball(state, 1 - team_of(around.player))), .ball_distance = around.kept.metres(around.player), .ball_way = around.kept.to_ball(around.player)};
  view.in_play = around.match.phase == 1;
  view.frames_of_play = view.in_play ? around.match.phase_frames : 0;
  view.has_way = order.move.route_points != 0, view.taker = around.match.taker;
  if (on_pitch(view.taker)) {
    const auto taker = static_cast<size_t>(view.taker);
    view.taker_action = state.actions[taker].kind, view.taker_frame = frames_played(state.bodies[taker], state.motion[taker].clip, {setting.animation, 1.0f, around.match.rate});
    if (has_touch(view.taker_action)) view.taker_touch = shown_touch_frame(state, taker, setting.animation, around.match.rate);
  }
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
