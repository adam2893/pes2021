#include "match/player_frame_surprise.h"

#include <algorithm>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_math.h"
#include "match/player_frame_stagger.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kTraps = 7, kTackles = 13, kStaggers = 16, kSkill = 18;
constexpr int32_t kDodgesMan = 14;                         // the decision that a dodge of an opponent counts as
constexpr int32_t kTurnsLeft = 3237, kTurnsRight = 3242;   // clips after which he runs back to the ball: they glide as far as one of the common turns does (which is which side is not established)
constexpr float kTurnsPerSecond = 60.0f;                   // degrees

}  // namespace

// What the rules look at, put together from the state as the others see it.
struct SurpriseFrame::View {
  MatchBoard board;
  SurpriseSituation situation;
  explicit View(const SurpriseFrame& f)
      : board(board_of(f.state_, f.s_.match, f.setting_)),
        situation{.board = board, .animation = f.setting_.animation, .history = f.state_.history, .player = f.s_.player,
                  .from = {f.motion_.position, f.motion_.facing, mean_step(f.body_, 1), f.traits_.size(), f.s_.match.rate}, .kmh = f.s_.kmh, .ball_way = f.s_.match.ball_way, .recent_step = mean_step(f.body_, 5),
                  .left_foot = f.motion_.position + math::turned(f.body_.stance.left_foot, f.motion_.facing), .right_foot = f.motion_.position + math::turned(f.body_.stance.right_foot, f.motion_.facing),
                  .opponents = f.s_.opponents, .reaction = f.reaction()} {
    for (size_t p = 0; p < situation.others.size(); ++p) {
      const PlayerAction& his = f.state_.actions[p];
      if (his.kind == kTraps) situation.others[p].trap = his.trap.kind;
      else if (his.kind == kSkill) situation.others[p].trick = his.skill.trick;
      else if (his.kind == kTackles) situation.others[p].aim = his.tackle.aim;
    }
  }
};

SurpriseFrame::SurpriseFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), order_(order), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      random_(state.random[static_cast<size_t>(around.player)]) {}

int32_t SurpriseFrame::reaction() const { return state_.reactions.published[static_cast<size_t>(s_.player)]; }

bool SurpriseFrame::begins() {
  if (s_.kept.squared[static_cast<size_t>(s_.player)] > 100.0f || order_.move.kind == kDodgesMan || reaction() == 0 || s_.match.phase != 1) return false;
  const auto& runs = state_.history.runs;
  if (s_.team_has_ball && action_.kind != kDodge && action_.kind != kStaggers && !(runs[0].owner != s_.player && runs[1].owner == s_.player)) return false;
  return is_surprised(View(*this).situation, s_.match.ball_owner, random_);
}

// The caller has made it his action already.
void SurpriseFrame::begin(std::optional<int32_t>& next) {
  const anim::AnimationData& data = setting_.animation;
  const float rate = s_.match.rate;
  const View view(*this);
  const std::optional<Surprise> chosen = choose_surprise(view.situation, on_pitch(s_.match.ball_owner) ? s_.match.ball_owner : s_.opponents.front().player, random_);
  if (!chosen) {
    next = kMoves, action_.speed_class = speed_class_ahead(motion_, rate);
    asked_.ends_action(), move_body(body_, motion_, asked_, false, performer_);
    return;
  }
  const ReachStart& from = view.situation.from;
  action_.surprise = {.kind = chosen->kind, .step_before = from.step};
  action_.dribble.way_before_step = motion_.facing, action_.touch = 0;
  motion_.way = math::wrapped_degrees(motion_.facing + column_angle(chosen->column));
  motion_.clip = chosen->clip, motion_.mirrored = chosen->mirrored, motion_.play_speed = 1.0f;
  asked_.clip = ClipStart{.clip = chosen->clip, .mirrored = chosen->mirrored, .fade = 1.0f / 6.0f, .speed = 1.0f};
  if (chosen->kind == Surprise::lost) action_.parts.let_through(BallParts::kLegs);
  if (chosen->clip == kTurnsLeft || chosen->clip == kTurnsRight) {
    const int32_t like = chosen->clip == kTurnsLeft ? 24 : 28;
    const bool mirrored = !chosen->mirrored;
    const int32_t frames = frame_of(data.info.touches.at(like).frame);
    asked_.glide = BodyOrder::Glide{.to = place_by_clip({.clip = like, .mirrored = mirrored, .frames = frames}, from, data), .frames = frames, .first = from.step,
                                    .last = math::turned(step_at_touch(data, like, mirrored, 0, 1.0f, from.body, rate), motion_.facing), .slide = frames_of(8, rate)};
  }
  move_body(body_, motion_, asked_, false, performer_);
}

// Since the movement began.
bool SurpriseFrame::ball_kicked_by_mate() const {
  const BallHistory::Touch& last = state_.history.touches[0];
  return last.frame > s_.match.frame - s_.clip_frames && last.kind >= 1 && last.kind <= 5 && (on_pitch(last.player) ? team_of(last.player) : 0) == team_of(s_.player);
}

void SurpriseFrame::play(std::optional<int32_t>& next) {
  const anim::MotionInfo& info = setting_.animation.info;
  const float rate = s_.match.rate;
  const int32_t clip = motion_.clip, now = s_.clip_frames, over = frame_of(info.ends.at(clip).blend_out);
  const auto cancels = info.cancels.of(clip);
  int32_t first = cancels.empty() ? over : frame_of(cancels.front().frame), last = cancels.empty() ? over : frame_of(cancels.back().frame);
  if (clip == 2822 || clip == 2825 || clip == 2826) last = first;
  else if (clip == kTurnsLeft) first += frames_of(15, rate);
  else if (clip == kTurnsRight) first += frames_of(18, rate);
  else if (clip >= 3243 && clip <= 3246) {
    const Vec3 step = mean_step(body_, 1), &before = action_.surprise.step_before;
    if (step.y * before.y + step.x * before.x + step.z * before.z < 0.0f) first += frames_of(8, rate);
  }
  if (now >= over || (now >= first && ball_kicked_by_mate())) {
    next = kMoves;
  } else {
    if (now >= last && reaction() <= 0) next = kMoves;
    const Vec3& target = order_.move.target;
    if (const auto turns = info.turns.of(clip); !turns.empty() && level_squared(motion_.position, target) > 1.0f && now > frame_of(turns.front().to)) {
      const float most = kTurnsPerSecond / rate;
      asked_.facing = math::wrapped_degrees(motion_.facing + std::clamp(turn_between(motion_.facing, direction(motion_.position, target)), -most, most));
    }
  }
  if (next) asked_.ends_action(), action_.speed_class = speed_class_ahead(motion_, rate);
  move_body(body_, motion_, asked_, false, performer_);
}

}  // namespace pes::match
