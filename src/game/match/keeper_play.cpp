#include "match/keeper_play.h"

#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/gait.h"
#include "match/hands_law.h"
#include "match/keeper_reaction.h"
#include "match/keeper_work.h"
#include "match/player_frame_save.h"
#include "match/player_move_rules.h"
#include "match/save_ways.h"

namespace pes::match {
namespace {

constexpr int32_t kStands = 2, kWatches = 3;   // PlayerOrder::action
constexpr int32_t kHeld = 8, kTraps = 7;       // MoveMatch::touch_kind; PlayerAction::kind
constexpr int32_t kNoStyle = 8, kUpright = 5;  // MoveOrder::style

// 0x1406F6CE0. He counts as beside the goal, or in it again, only once he is a metre further.
int32_t behind_line(int32_t before, const Vec3& at, const PitchMeasures& pitch) {
  constexpr float kMargin = 1.0f;
  const float x = std::fabs(at.x), z = std::fabs(at.z), half = pitch.goal.half_width, back = pitch.net_back_at_ground;
  if (pitch.goal.line > x) return 0;
  if (before == 0) return half <= z ? 2 : 1;
  if (before == 1) return x > back + kMargin || z > half + kMargin ? 2 : 1;
  return back - kMargin > x && half - kMargin > z ? 1 : 2;
}

class Play final : public KeeperPlans {
 public:
  Play(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, int32_t level)
      : state_(state), player_(player), traits_(traits[static_cast<size_t>(player)]), match_(with_ball(match, state)), keeper_(state.keepers[static_cast<size_t>(side_of(player))]),
        action_(state.actions[static_cast<size_t>(player)]), motion_(state.motion[static_cast<size_t>(player)]), level_(level), board_(board_of(state, traits, match_, setting)),
        he_(board_.players[static_cast<size_t>(player)]), around_(situation(state, player, {}, traits_, match_, setting)), save_(save_situation(state, around_, traits_, setting)),
        attack_side_(around_.attack_side) {
    save_.saving = saves_or_picks_up(action_.kind);
  }

  KeeperOrder order() {
    const bool holds = board_.owner == player_ && state_.control.touch_kind == kHeld;
    judge_hands(keeper_.hands, {.keeper = player_, .attack_side = attack_side_, .place = motion_.position, .ball = ball(), .pitch = match_.pitch, .history = state_.history, .phase = match_.phase, .no_steps = match_.staged});
    keeper_.behind_line = behind_line(keeper_.behind_line, motion_.position, match_.pitch);
    keeper_.reaction = next_reaction(reaction_view());
    asks_.reaction = look_.reaction = keeper_.reaction, asks_.may_handle = keeper_.hands.handles != 0, asks_.may_pick_up = keeper_.hands.picks_up != 0;

    // shortcut: what his side's tactics want of him is his place, or with the ball in his hands to get up with it; whom he then plays it to comes with those works.
    const KeeperWorkView work{.mind = mind_, .tactics = holds ? KeeperTask::after_catch : KeeperTask::keeps_place, .thought_before = keeper_.thought != 0};
    if (!keeper_thinks(work, keeper_.mind)) return goes_on();
    keeper_.thought = board_.frame;
    keeper_.decision.caught_fast = keeper_.decision.weighed = false;
    if (board_.owner == player_) keeper_.decision.task = KeeperTask::none;
    else decide_keeper(mind_, *this, keeper_.mind, keeper_.decision);
    const KeeperTask task = keeper_work(work, keeper_.decision.task);
    const auto number = static_cast<int32_t>(task);
    keeper_.task_frames = number == keeper_.task ? keeper_.task_frames + 1 : 0;
    keeper_.task = number;
    KeeperOrder out{.order = does(task)};
    keeper_.action = out.order.save ? static_cast<int32_t>(out.order.save->kind) : out.order.action, keeper_.move = out.order.move;
    out.missing = missing_ || (ways_ && ways_->asked_missing());
    return out;
  }

  void choose(KeeperDecision& d) override { decide_save(asks_, ways(), d); }
  bool others_first() override { return match::others_first(save_, seen()); }
  // Not ported: no run is planned, so he never waits for the moment to begin one.
  void plan_run(SavingRun& run) override { missing_ = true, run.waits = 0; }
  void comes_out(KeeperDecision&, KeeperMemory&) override {}   // slice C4, KeeperPress: he stays
  void at_penalty(KeeperDecision&) override { missing_ = true; }

 private:
  const Vec3& ball() const { return board_.ball.point(0).position; }

  // With what he has settled about this frame's shot so far.
  const SaveJudgeView& seen() {
    const KeeperMemory& m = keeper_.mind;
    look_.one_height = m.one_height, look_.only_low = m.only_low != 0, look_.only_high = m.only_high != 0, look_.holds_line = m.holds_line != 0;
    return look_;
  }
  KeeperWays& ways() {
    if (!ways_) ways_.emplace(save_, seen(), asks_);
    return *ways_;
  }

  ReactionView reaction_view() const {
    ReactionView v{.mind = mind_, .constants = save_.constants, .history = state_.history, .ability_21 = traits_.reaction, .level = level_, .gait = he_.gait, .waited = keeper_.task_frames,
                   .ball_placed = state_.ball_report.published.cause == FlightCause::Placed, .ball_before = state_.ball.last_velocity, .comes_out_to = keeper_.mind.comes_out_to};
    const KickRecord& kick = state_.ball_report.published.kick;
    v.low_cross = kick.low_cross, v.pass_flies = state_.control.touch_kind == 3 && !kick.low_cross;
    const int32_t has = is_player(board_.owner) ? board_.owner : board_.next;
    if (!is_player(has)) return v;
    const BoardPlayer& o = board_.players[static_cast<size_t>(has)];
    const PlayerAction& does = state_.actions[static_cast<size_t>(has)];
    // shortcut: where a skill move takes the ball before its touch is not published; he then sees only where it goes afterwards.
    v.dribbler = {.player = has, .gait = o.gait, .trap = does.trap.kind, .touches_now = o.touch != 0 && o.played == o.touch, .turned = o.touched, .turns_to = 360.0f,
                  .leaves_to = o.action == kTraps ? does.trap.way_after : does.skill.facing_after};
    return v;
  }

  static MoveOrder still(int32_t style) { return {.look_at = {0.0f, -1.0f, 0.0f}, .style = style}; }

  PlayerOrder does(KeeperTask task) {
    PlayerOrder o{.action = kWatches};
    if (static_cast<int32_t>(task) >= static_cast<int32_t>(KeeperTask::catches) && static_cast<int32_t>(task) <= static_cast<int32_t>(KeeperTask::makeshift)) {
      KeeperDecision goes_on = keeper_.decision;   // also with a save that he has not decided on in this frame but is in the middle of
      goes_on.task = task;
      const SaveRequest r = ask_for_save(save_, seen(), goes_on, state_.control.touch_frame, keeper_.saving);
      o.move = still(kNoStyle), o.save = r.order, o.leaves_save = r.leaves, missing_ |= !r.order;
    } else {
      keeper_.saving = {};
      const bool waits = task == KeeperTask::waits;
      o.move = {.target = motion_.position, .look_at = {ball().x, 0.0f, ball().z}, .look_elsewhere = true, .style = kUpright};
      if (waits) o.move.style = keeper_.move.style, o.move.look_at = keeper_.move.look_at;
      if (waits && within(action_.kind, kStands, kWatches)) o.action = action_.kind;
      missing_ |= !waits && task != KeeperTask::keeps_place;
    }
    o.move.kind = static_cast<int32_t>(task);
    return o;
  }

  // 0x14092A010: while he does not think he does what he was last asked for, but a save or another action with the ball is asked for only once.
  KeeperOrder goes_on() {
    ++keeper_.task_frames;
    KeeperOrder out;
    if (within(keeper_.action, kStands, kWatches)) out.order.action = keeper_.action, out.order.move = keeper_.move;
    else out.order.move = still(kNoStyle), out.order.move.target = motion_.position, out.order.move.kind = keeper_.task, keeper_.action = kStands, keeper_.move = out.order.move;
    return out;
  }

  static constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }

  MatchState& state_;
  const int32_t player_;
  const PlayerTraits& traits_;
  const MoveMatch match_;
  KeeperPlay& keeper_;
  const PlayerAction& action_;
  const PlayerMovement& motion_;
  const int32_t level_;
  const MatchBoard board_;
  const BoardPlayer& he_;
  const MoveSituation around_;
  SaveSituation save_;
  const float attack_side_;
  SaveDecisionView asks_{.board = board_, .player = player_, .asked_action = keeper_.action, .own_kmh = kmh_from(math::length(he_.expected), board_.rate), .from_ball_squared = level_squared(he_.place, ball()),
                         .reaction = keeper_.reaction};
  // shortcut: whom a pass is meant for, the marks of a shot (one that dips is taken for a plain one) and the kinds of restart are not kept in the state; the last come with slice E.
  const KeeperMindView mind_{.asks = asks_,
                             .touch = {.kind = state_.control.touch_kind, .side = is_player(state_.control.touch_player) ? side_of(state_.control.touch_player) : 2, .frame = state_.control.touch_frame,
                                       .place = state_.history.touches[0].place, .his = state_.control.touch_player == player_},
                             .stands = keeper_.move.style, .no_steps = match_.staged, .ability_22 = traits_.keeping.ability_22, .trunk_facing = motion_.body_facing, .attack_side = attack_side_};
  SaveJudgeView look_{.board = board_,
                      .player = player_,
                      .trial = {.pitch = match_.pitch, .pelvis = state_.bodies[static_cast<size_t>(player_)].stance.belly.y, .touch = action_.touch, .ball_dead = match_.ball_dead},
                      .sight = {.place = motion_.position, .facing = motion_.facing, .body = traits_.size(), .pitch = match_.pitch, .attack_side = attack_side_, .may_save = may_begin_save(state_, player_),
                                .behind_line = keeper_.behind_line},
                      .nearest_way = around_.opponents[0].way,
                      .own_touch_last = is_player(state_.control.touch_player) && side_of(state_.control.touch_player) == side_of(player_),
                      .asked_gait = keeper_.move.speed,
                      .looks_at = keeper_.move.look_at,
                      .met_last = keeper_.saving.meets};
  std::optional<KeeperWays> ways_;
  bool missing_ = false;
};

}  // namespace

KeeperOrder keeper_order(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, int32_t level) {
  return Play(state, player, traits, match, setting, level).order();
}

}  // namespace pes::match
