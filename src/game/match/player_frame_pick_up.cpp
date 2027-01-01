// A goalkeeper bends down for a ball that lies still or rolls slowly and takes it in his hands: PES2021.exe 1.01.00, action 69 (PickupBall), 0x1407447F0 (may begin), 0x140744270 (its frames),
// 0x140744680 (may still change his mind).
// fidelity: the choice as ball_pick_up.h says; the rest is behavioural, compared with recorded shots (docs/me/slice-c.md).
#include "anim/animation_data.h"
#include "match/action_groups.h"
#include "match/ball_in_hands.h"
#include "match/ball_plans.h"
#include "match/ball_reach.h"
#include "match/player_frame_save.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kWatches = 3, kRunsWithBall = 4;   // PlayerAction::kind
constexpr uint32_t kHands = part_bit(14) | part_bit(18);

}  // namespace

PickUpSituation pick_up_situation(const MatchState& state, const MoveSituation& around, const PlayerTraits& traits, const PlayerSetting& setting) {
  const size_t me = static_cast<size_t>(around.player);
  const PlayerMovement& motion = state.motion[me];
  return {.animation = setting.animation, .ball = around.ball, .place = motion.position, .step = mean_step(state.bodies[me], 2), .facing = motion.facing, .body = traits.size(),
          .left_footed = traits.with_ball.left_footed, .others_time = first_at_ball(state, 1 - team_of(around.player)), .rate = around.match.rate};
}

bool SaveFrame::begins_pick_up() const { return ((action_.kind >= kMoves && action_.kind <= kRunsWithBall) || action_.kind == kGetsReady) && !holds_ball(); }

void SaveFrame::pick_up(std::optional<int32_t>& next) {
  if (save_.step == 0) {
    const PickUp p = choose_pick_up(pick_up_situation(state_, s_, traits_, setting_));
    save_ = {.step = 1, .began = s_.match.frame, .touched = s_.match.touch_frame, .meets = p.meets};
    asked_.clip = ClipStart{.clip = p.clip, .mirrored = p.mirrored, .fade = 0.2f, .speed = kPickUpSpeed};
    asked_.glide = BodyOrder::Glide{.to = p.place, .frames = p.touch, .first = mean_step(body_, 1),
                                    .last = math::turned(step_at_touch(setting_.animation, p.clip, p.mirrored, 0, 1.0f, size_, rate_), motion_.facing)};
    asked_.spin = {.to = p.way, .frames = p.touch};
    asked_.hands = HandsOrder{};
    action_.parts.let_through(kHands | part_bit(2) | part_bit(3) | part_bit(5) | part_bit(6) | part_bit(13) | part_bit(17));
    motion_.clip = p.clip, motion_.mirrored = p.mirrored, motion_.play_speed = kPickUpSpeed;
    action_.caught.clip = -1, action_.caught.mirrored = p.mirrored;
  } else {
    const auto exits = info_.cancels.of(motion_.clip);
    const int32_t touch = anim::match_frames(info_.touches.at(motion_.clip).frame, kPickUpSpeed, rate_);
    const int32_t first = exits.empty() ? 0 : anim::match_frames(exits.front().frame, kPickUpSpeed, rate_), last = exits.empty() ? blend_out(motion_.clip) : frame_of(exits.back().frame);
    if (order_.leaves_save && (s_.clip_frames >= first || s_.clip_frames < touch / 2)) next = kMoves;
    else if (s_.clip_frames >= last) next = kWatches;
    else if (!holds_ball() && comes_past(touch, seconds(), motion_.play_speed, rate_)) action_.parts.take_with(kHands), save_.may_hold = true;
    if (next) action_.speed_class = 0, asked_.ends_action(), asked_.hands = HandsOrder{};
    else if (const auto step = stays_in_area(action_, motion_, s_.ball.point(0).position, s_.match.pitch, 0)) asked_.glide = step;
  }
  move_body(body_, motion_, asked_, false, performer_);
}

}  // namespace pes::match
