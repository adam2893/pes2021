#include "match/keeper_play.h"

#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/ease_off.h"
#include "match/gait.h"
#include "match/hands_law.h"
#include "match/keeper_out.h"
#include "match/keeper_place.h"
#include "match/keeper_press.h"
#include "match/keeper_reaction.h"
#include "match/keeper_run.h"
#include "match/keeper_work.h"
#include "match/next_play.h"
#include "match/player_frame_save.h"
#include "match/player_move_rules.h"
#include "match/reach_time.h"
#include "match/save_ways.h"
#include "match/way_plan.h"

namespace pes::match {
namespace {

constexpr int32_t kStands = 2, kWatches = 3;   // PlayerOrder::action
constexpr int32_t kHeld = 8, kTraps = 7;       // MoveMatch::touch_kind; PlayerAction::kind
constexpr int32_t kNoStyle = 8, kUpright = 5, kWithBall = 7;   // MoveOrder::style
constexpr std::array<float, 5> kPaceKmh{0.0f, 5.0f, 11.0f, 16.0f, 28.0f};

// 0x1406F6CE0. He counts as beside the goal, or in it again, only once he is a metre further.
int32_t behind_line(int32_t before, const Vec3& at, const PitchMeasures& pitch) {
  constexpr float kMargin = 1.0f;
  const float x = std::fabs(at.x), z = std::fabs(at.z), half = pitch.goal.half_width, back = pitch.net_back_at_ground;
  if (pitch.goal.line > x) return 0;
  if (before == 0) return half <= z ? 2 : 1;
  if (before == 1) return x > back + kMargin || z > half + kMargin ? 2 : 1;
  return back - kMargin > x && half - kMargin > z ? 1 : 2;
}

class Runs final : public KeeperRuns {   // 0x14210AA30: he keeps his eyes on the ball
 public:
  explicit Runs(const Reacher& he) : he_(he) {}
  float frames_to(const Vec3& place) override {
    const auto time = time_to_reach(he_, {.place = place, .looks_elsewhere = true});
    return time ? static_cast<float>(time->frames(he_.around.match.rate)) : 0.0f;
  }

 private:
  const Reacher he_;
};

int32_t frames_to(const Reacher& he, const Vec3& place, int32_t pace, bool stops, bool looks_elsewhere) {
  const auto time = time_to_reach(he, {.place = place, .pace = pace, .looks_elsewhere = looks_elsewhere, .stops = stops});
  return time ? time->frames(he.around.match.rate) : 0;
}

class PressQuestions final : public KeeperQuestions {
 public:
  PressQuestions(const Reacher& he, KeeperPlans& plans) : he_(he), plans_(plans) {}
  int32_t frames_to(const Vec3& place, int32_t pace, bool stops, bool looks_elsewhere) override { return match::frames_to(he_, place, pace, stops, looks_elsewhere); }
  bool others_first() override { return plans_.others_first(); }

 private:
  const Reacher he_;
  KeeperPlans& plans_;
};

class RunQuestions final : public KeeperRunQuestions {
 public:
  RunQuestions(const Reacher& he, KeeperPlans& plans, KeeperWays& ways, const SaveSituation& situation, const SaveJudgeView& look) : he_(he), plans_(plans), ways_(ways), s_(situation), look_(look) {}
  int32_t frames_to(const Vec3& place, int32_t pace, bool stops, bool looks_elsewhere) override { return match::frames_to(he_, place, pace, stops, looks_elsewhere); }
  bool others_first() override { return plans_.others_first(); }
  SavePlan::Catch catches_now(int32_t last) override { return ways_.plan(last, false).catching; }
  LaterCatch catches(const SaveFrom& from, int32_t waits, int32_t last) override { return judge_later_catch(s_, look_, from, waits, last); }
  SaveChance punches(const SaveFrom& from, int32_t waits, int32_t last) override { return judge_later_punch(s_, look_, from, waits, last); }
  SaveChance parries(const SaveFrom& from, int32_t waits, int32_t last) override { return judge_later_parry(s_, look_, from, waits, last); }

 private:
  const Reacher he_;
  KeeperPlans& plans_;
  KeeperWays& ways_;
  const SaveSituation& s_;
  const SaveJudgeView& look_;
};

class Play final : public KeeperPlans {
 public:
  Play(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, int32_t level)
      : state_(state), player_(player), traits_(traits[static_cast<size_t>(player)]), match_(with_ball(match, state)), keeper_(state.keepers[static_cast<size_t>(side_of(player))]),
        action_(state.actions[static_cast<size_t>(player)]), motion_(state.motion[static_cast<size_t>(player)]), level_(level), setting_(setting), board_(board_of(state, traits, match_, setting)),
        he_(board_.players[static_cast<size_t>(player)]), around_(situation(state, player, {}, traits_, match_, setting)), save_(save_situation(state, around_, traits_, setting)),
        attack_side_(around_.attack_side), exits_(setting.animation.info.cancels.of(he_.clip)) {
    save_.saving = saves_or_picks_up(action_.kind);
  }

  PlayerDecision order() {
    const int32_t after = next_reaction(reaction_view());   // his side counts it down after everybody has decided: 0x1404F6D58
    const PlayerDecision out = decide();
    keeper_.reaction = after;
    return out;
  }

 private:
  PlayerDecision decide() {
    const bool holds = board_.owner == player_ && state_.control.touch_kind == kHeld && state_.control.touch_frame < board_.frame;   // his side draws its conclusions after everybody has decided
    judge_hands(keeper_.hands, {.keeper = player_, .attack_side = attack_side_, .place = motion_.position, .ball = ball(), .pitch = match_.pitch, .history = state_.history, .phase = match_.phase, .no_steps = match_.staged});
    keeper_.behind_line = behind_line(keeper_.behind_line, motion_.position, match_.pitch);
    asks_.may_handle = keeper_.hands.handles != 0, asks_.may_pick_up = keeper_.hands.picks_up != 0;
    keeper_.side_frames = state_.history.side == keeper_.side_had ? keeper_.side_frames + 1 : 0, keeper_.side_had = state_.history.side;
    KeeperPlaceView place = place_view();
    alone_ = place.alone = left_alone(place, state_.next_play, next_dribble()), place.beaten = look_.beaten_before.is != 0, place.beaten_from = look_.beaten_before.from;

    // shortcut: what his side's tactics want of him is his place, or with the ball in his hands to get up with it; whom he then plays it to comes with those works.
    const KeeperWorkView work{.mind = mind_, .tactics = holds ? KeeperTask::after_catch : KeeperTask::keeps_place, .watchful = place.alone, .thought_before = keeper_.thought != 0};
    if (!keeper_thinks(work, keeper_.mind)) return goes_on();
    keeper_.thought = board_.frame;
    keeper_.decision.caught_fast = keeper_.decision.weighed = false;
    if (board_.owner == player_) keeper_.decision.task = KeeperTask::none;
    else decide_keeper(mind_, *this, keeper_.mind, keeper_.decision);
    KeeperTask task = keeper_work(work, keeper_.decision.task);
    // An order that he is already carrying out is put aside, and until then he goes for the ball. 0x1409F4DB0
    // shortcut: only for bending down; the kept orders of the other actions come with the commands that need them.
    if (task == KeeperTask::picks_up && action_.kind == kPicksUp) task = KeeperTask::presses;
    PlayerDecision out{.order = does(task, place)};
    const auto number = static_cast<int32_t>(task);
    keeper_.task_frames = number == keeper_.task ? keeper_.task_frames + 1 : 0;
    if (number != keeper_.task) keeper_.task_before = keeper_.task;
    keeper_.task = number;
    keeper_.action = out.order.save ? static_cast<int32_t>(out.order.save->kind) : out.order.action, keeper_.move = out.order.move;
    out.missing = missing_ || (ways_ && ways_->asked_missing());
    if (ways_) keeper_.beaten = ways_->beaten();
    return out;
  }

  void choose(KeeperDecision& d) override { decide_save(asks_, ways(), d); }
  bool others_first() override { return match::others_first(save_, seen()); }
  void plan_run(SavingRun& run) override {
    RunQuestions ask(reacher(state_, around_), *this, ways(), save_, seen());
    plan_saving_run(run_view(), ask, run);
  }
  void comes_out(KeeperDecision& d, KeeperMemory& m) override {
    leaves_for_ball({.mind = mind_, .history = state_.history, .next = state_.next_play, .goes_out = traits_.keeping.goes_out, .stays_near = traits_.keeping.stays_near, .alone = alone_,
                     .level = level_, .phase_frames = match_.phase_frames}, d, m);
  }
  void at_penalty(KeeperDecision&) override { missing_ = true; }

  const Vec3& ball() const { return board_.ball.point(0).position; }

  static SaveJudgeView::Marks marks_of(const KeeperMemory& m) { return {m.one_height, m.only_low != 0, m.only_high != 0, m.holds_line != 0}; }
  // With what he has settled about this frame's shot so far.
  const SaveJudgeView& seen() {
    look_.marks = marks_of(keeper_.mind);
    return look_;
  }
  // A ball that lies there: he could bend down for it now.
  bool reaches_down() const {
    return SaveFrame(state_, {}, traits_, around_, setting_).begins_pick_up() && choose_pick_up(pick_up_situation(state_, around_, traits_, setting_)).refusal == PickUp::Refusal::none;
  }
  KeeperWays& ways() {
    if (!ways_) ways_.emplace(save_, seen(), asks_, reaches_down());
    return *ways_;
  }

  ReactionView reaction_view() const {
    ReactionView v{.mind = mind_, .constants = save_.constants, .history = state_.history, .ability_21 = traits_.reaction, .level = level_, .gait = he_.gait, .waited = keeper_.task_frames,
                   .ball_placed = state_.ball_report.published.cause == FlightCause::Placed, .ball_before = state_.ball.last_velocity};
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

  // Where the owner of the ball touches it next while he runs with it.
  Vec3 next_dribble() const {
    if (!is_player(board_.owner)) return {};
    return board_.ball.point(std::min(board_.players[static_cast<size_t>(board_.owner)].rest(), BallPath::kPoints - 1)).position;
  }

  KeeperPlaceView place_view() const {
    const auto own = static_cast<size_t>(side_of(player_));
    KeeperPlaceView v{.board = board_, .player = player_, .attack_side = attack_side_, .ability_22 = traits_.keeping.ability_22, .goes_out = traits_.keeping.goes_out, .stays_near = traits_.keeping.stays_near,
                      .side_has = state_.history.side == side_of(player_), .side_frames = keeper_.side_frames, .phase_frames = match_.phase_frames,
                      .touch = {mind_.touch.kind, mind_.touch.side, mind_.touch.frame, mind_.touch.place, mind_.touch.his}, .other_way = keeper_.move.look_elsewhere, .looks_at = keeper_.move.look_at,
                      .style = keeper_.move.style, .stops = keeper_.stops, .work = keeper_.task, .work_before = keeper_.task_before, .hands = keeper_.hands.handles != 0, .held = state_.held_ball.held,
                      .way = keeper_.way};
    for (size_t p = 0; p < v.plays.size(); ++p) v.plays[p] = state_.bodies[p].now.clip >= 0, v.in_field[p] = static_cast<int32_t>(p) != match_.goalkeepers[p / 11];
    // shortcut: where the tactics want the line is where it is; the two come apart with the others' decisions (slice D).
    v.last_line = board_.last_line[own], v.defence_line = attack_side_ * v.last_line;
    return v;
  }

  KeeperRunView run_view() const {
    const BallPlan& plan = state_.plans[static_cast<size_t>(player_)];
    return {.board = board_, .player = player_, .attack_side = attack_side_, .way = keeper_.way, .looks_at = keeper_.move.look_at, .meets = plan.at, .soon = plan.soon,
            .touch = {mind_.touch.kind, mind_.touch.frame, mind_.touch.restart}, .dips = shot_dips(mind_), .no_steps = mind_.no_steps};
  }

  KeeperPressView press_view(const KeeperPlaceView& place) const {
    return {.place = place, .meets = state_.plans[static_cast<size_t>(player_)].at, .steered = asks_.steered, .comes_at_once = mind_.comes_at_once, .may_pick_up = asks_.may_pick_up, .reaction = keeper_.reaction,
            .gets_up = exits_.empty() ? 0 : anim::match_frames(exits_.front().frame, 1.0f, board_.rate)};
  }

  static MoveOrder still(int32_t style) { return {.look_at = {0.0f, -1.0f, 0.0f}, .style = style}; }

  // The way for what he decided, and what he asks his body for on it.
  void goes(PlayerOrder& o, const KeeperPlaceView& v, const KeeperPlaceOrder& p, KeeperTask task, bool early_turn = true) {
    const bool saving = task == KeeperTask::saving_move, presses = task == KeeperTask::presses;
    int32_t pace = p.pace;
    float metres = level(he_.place, p.target);
    o.action = p.action, o.move.look_at = p.look_at;
    if (p.corners != 0) {
      const WayPoints points = way_points({.corners = p.corners, .corner = p.corner});
      o.move.route_points = points.count, o.move.route_end = points.point[static_cast<size_t>(points.count - 1)];
      Vec3 from = he_.place;
      metres = 0.0f;
      for (int32_t i = 0; i < points.count; from = points.point[static_cast<size_t>(i++)]) metres += level(from, points.point[static_cast<size_t>(i)]);
    }
    const auto own = static_cast<size_t>(side_of(player_));
    if (saving ? run_eases_off(he_.place, p.target) : !presses) ease_off(board_, {.player = player_, .target = p.target, .looks_at = p.look_at, .metres = metres, .pace_now = keeper_.way.pace_now(), .work = keeper_.task, .side_has = v.side_has,
                      .first = state_.next_play.first[own] == player_, .attack_side = attack_side_}, o.action, pace);
    lay({.work = static_cast<int32_t>(saving || presses ? task : KeeperTask::keeps_place), .action = o.action, .target = p.target, .pace = pace, .sharp = early_turn, .corners = p.corners, .corner = p.corner});
    o.move.target = next_point(keeper_.way), o.move.speed = keeper_.way.pace_now(), o.move.kmh = kPaceKmh[static_cast<size_t>(o.move.speed)];
    o.move.exact = keeper_.way.corners == 0, o.move.early_turn = early_turn, o.move.style = keeper_bearing(v, o.move.target, saving);
    if (o.move.style == kWithBall || o.move.speed == 0) o.action = kWatches;
    o.move.look_elsewhere = o.action == kWatches;
  }
  void lay(const WayWish& wish) {
    keeper_.stops = stop_offset(motion_, state_.bodies[static_cast<size_t>(player_)], keeper_.way, he_.expected, action_.kind, board_.rate);
    plan_way(keeper_.way, {.place = he_.place, .expected = he_.expected, .stops = keeper_.stops, .action = action_.kind, .before = action_.before, .work = keeper_.task, .style = keeper_.move.style,
                           .asked = keeper_.action, .rate = board_.rate}, wish);
  }

  PlayerOrder does(KeeperTask task, const KeeperPlaceView& place) {
    PlayerOrder o{.action = kWatches};
    if (static_cast<int32_t>(task) >= static_cast<int32_t>(KeeperTask::catches) && static_cast<int32_t>(task) <= static_cast<int32_t>(KeeperTask::makeshift)) {
      KeeperDecision goes_on = keeper_.decision;   // also with a save that he has not decided on in this frame but is in the middle of
      goes_on.task = task, goes_on.caught_fast = decided_before_.caught_fast;
      const SaveRequest r = ask_for_save(save_, seen(), goes_on, asks_.may_handle, state_.control.touch_frame, keeper_.saving);
      o.move = still(kNoStyle), o.save = r.order, o.leaves_save = r.leaves, missing_ |= !r.order;
      lay({.work = static_cast<int32_t>(task), .action = r.order ? static_cast<int32_t>(r.order->kind) : kWatches, .target = he_.place, .pace = 0});
    } else if (task == KeeperTask::picks_up) {
      keeper_.saving = {};
      o.move = still(kNoStyle), o.action = kPicksUp;
      lay({.work = static_cast<int32_t>(task), .action = kPicksUp, .target = he_.place, .pace = 0});
    } else if (task == KeeperTask::waits || task == KeeperTask::after_catch) {
      const bool waits = task == KeeperTask::waits;
      keeper_.saving = {};
      o.move = {.target = motion_.position, .look_at = {ball().x, 0.0f, ball().z}, .look_elsewhere = true, .style = kUpright};
      if (waits) o.move.style = keeper_.move.style, o.move.look_at = keeper_.move.look_at;
      if (waits && within(action_.kind, kStands, kWatches)) o.action = action_.kind;
      missing_ |= !waits;
      lay({.work = static_cast<int32_t>(task), .action = o.action, .target = he_.place, .pace = 0});
    } else {
      keeper_.saving = {};
      if (static_cast<int32_t>(task) != keeper_.task) keeper_.place = {}, keeper_.lets_past = false, keeper_.press.stage = 0;
      if (task == KeeperTask::saving_move) {
        goes(o, place, saving_run(run_view(), before_.run, keeper_.lets_past), task);
      } else if (task == KeeperTask::presses) {
        PressQuestions ask(reacher(state_, around_), *this);
        const KeeperPressOrder p = press_ball(press_view(place), ask, keeper_.press);
        goes(o, place, p, task, p.early_turn);
        keeper_.lets_come = p.lets_come;
      } else {
        Runs runs(reacher(state_, around_));
        goes(o, place, keep_place(place, runs, keeper_.place, keeper_.decides), task);
        missing_ |= task != KeeperTask::keeps_place;
      }
    }
    o.move.kind = static_cast<int32_t>(task);
    return o;
  }

  // 0x14092A010: while he does not think he does what he was last asked for, but a save or another action with the ball is asked for only once.
  PlayerDecision goes_on() {
    ++keeper_.task_frames;
    PlayerDecision out;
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
  // What he does goes by his memory as the frame before left it: what he has just worked out he acts on in the next frame. Only the decision itself is of this frame.
  const KeeperMemory before_ = keeper_.mind;
  const KeeperDecision decided_before_ = keeper_.decision;
  const PlayerAction& action_;
  const PlayerMovement& motion_;
  const int32_t level_;
  const PlayerSetting& setting_;
  const MatchBoard board_;
  const BoardPlayer& he_;
  const MoveSituation around_;
  SaveSituation save_;
  const float attack_side_;
  const std::span<const anim::Cancel> exits_;   // where another movement may follow his present one
  SaveDecisionView asks_{.board = board_, .player = player_, .asked_action = keeper_.action, .own_kmh = kmh_from(math::length(he_.expected), board_.rate), .from_ball_squared = level_squared(he_.place, ball()),
                         .reaction = keeper_.reaction, .lets_come = keeper_.lets_come != 0};
  // shortcut: whom a pass is meant for, the marks of a shot (one that dips is taken for a plain one) and the kinds of restart are not kept in the state; the last come with slice E.
  const KeeperMindView mind_{.asks = asks_,
                             .touch = {.kind = state_.control.touch_kind, .side = is_player(state_.control.touch_player) ? side_of(state_.control.touch_player) : 2, .frame = state_.control.touch_frame,
                                       .place = state_.history.touches[0].place, .his = state_.control.touch_player == player_},
                             .stands = keeper_.move.style, .busy = action_.save.ended == board_.frame - 1, .no_steps = match_.staged, .ability_22 = traits_.keeping.ability_22, .trunk_facing = motion_.body_facing, .attack_side = attack_side_};
  SaveJudgeView look_{.board = board_,
                      .player = player_,
                      .trial = {.pitch = match_.pitch, .pelvis = state_.bodies[static_cast<size_t>(player_)].stance.belly.y, .touch = action_.touch, .ball_dead = match_.ball_dead},
                      .sight = {.place = motion_.position, .facing = motion_.facing, .body = traits_.size(), .pitch = match_.pitch, .attack_side = attack_side_, .may_save = may_begin_save(state_, player_),
                                .behind_line = keeper_.behind_line},
                      .nearest_way = around_.opponents[0].way,
                      .own_touch_last = is_player(state_.control.touch_player) && side_of(state_.control.touch_player) == side_of(player_),
                      .asked_gait = keeper_.move.speed,
                      .looks_at = keeper_.move.look_at,
                      .met_last = keeper_.saving.meets,
                      .lets_come = keeper_.lets_come != 0,
                      .marks_before = marks_of(before_),
                      .beaten_before = keeper_.beaten};
  std::optional<KeeperWays> ways_;
  bool missing_ = false;
  bool alone_ = false;                       // KeeperPlaceView::alone
};

}  // namespace

PlayerDecision keeper_order(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, int32_t level) {
  return Play(state, player, traits, match, setting, level).order();
}

}  // namespace pes::match
