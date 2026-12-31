#include "match/keeper_play.h"

#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/clearance_way.h"
#include "match/ease_off.h"
#include "match/gait.h"
#include "match/hands_law.h"
#include "match/keeper_after_catch.h"
#include "match/keeper_claim.h"
#include "match/keeper_out.h"
#include "match/keeper_place.h"
#include "match/keeper_press.h"
#include "match/keeper_reaction.h"
#include "match/keeper_run.h"
#include "match/keeper_sends.h"
#include "match/keeper_work.h"
#include "match/kick_order.h"
#include "match/next_play.h"
#include "match/player_frame_kick.h"
#include "match/player_frame_save.h"
#include "match/player_frame_stagger.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/reach_time.h"
#include "match/save_clear.h"
#include "match/save_ways.h"
#include "match/way_plan.h"

namespace pes::match {
namespace {

constexpr int32_t kStands = 2, kWatches = 3;   // PlayerOrder::action
constexpr int32_t kTraps = 7;       // PlayerAction::kind
constexpr uint32_t kChipped = 512;               // KeeperMindView::touch, marks
constexpr int32_t kNoStyle = 8, kUpright = 5, kWithBall = 7;   // MoveOrder::style
constexpr std::array<float, 5> kPaceKmh{0.0f, 5.0f, 11.0f, 16.0f, 28.0f};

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
  Play(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, int32_t level, const PlayerCommand* command)
      : command_(command), state_(state), player_(player), traits_(traits[static_cast<size_t>(player)]), match_(with_ball(match, state)), keeper_(state.keepers[static_cast<size_t>(side_of(player))]),
        action_(state.actions[static_cast<size_t>(player)]), motion_(state.motion[static_cast<size_t>(player)]), level_(level), setting_(setting), board_(board_of(state, match_, setting)),
        he_(board_.players[static_cast<size_t>(player)]), around_(situation(state, player, {}, traits_, match_, setting)), save_(save_situation(state, around_, traits_, setting)),
        attack_side_(around_.attack_side), exits_(setting.animation.info.cancels.of(he_.clip)) {
    save_.saving = saves_or_picks_up(action_.kind);
  }

  PlayerDecision order() {
    const int32_t after = next_reaction(reaction_view());   // his side counts it down after everybody has decided: 0x1404F6D58
    keeper_.worked = keeper_.task, keeper_.weighed = keeper_.decision.weighed;
    const PlayerDecision out = decide();
    keeper_.reaction = after;
    return out;
  }

 private:
  PlayerDecision decide() {
    const bool holds = state_.control.held_by(player_) && state_.control.touch_frame < board_.frame;   // his side draws its conclusions after everybody has decided
    judge_hands(keeper_.hands, {.keeper = player_, .attack_side = attack_side_, .place = motion_.position, .ball = ball(), .pitch = match_.pitch, .history = state_.history, .phase = match_.phase, .no_steps = match_.staged});
    asks_.may_handle = keeper_.hands.handles != 0, asks_.may_pick_up = keeper_.hands.picks_up != 0;
    keeper_.side_frames = state_.history.side == keeper_.side_had ? keeper_.side_frames + 1 : 0, keeper_.side_had = state_.history.side;
    KeeperPlaceView place = place_view();
    alone_ = place.alone = left_alone(place, state_.next_play, next_dribble()), place.beaten = look_.beaten_before.is != 0, place.beaten_from = look_.beaten_before.from;

    // shortcut: what his side's tactics want of him is his place, or with the ball in his hands to get up with it; whom he then plays it to comes with those works.
    const KeeperWorkView work{.mind = mind_, .tactics = command_ ? told(*command_) : holds ? KeeperTask::after_catch : KeeperTask::keeps_place, .watchful = place.alone, .claims = keeper_.claims != 0, .throw_over = past_last_touch(), .thought_before = keeper_.thought != 0};
    if (!keeper_thinks(work, keeper_.mind)) return goes_on();
    keeper_.thought = board_.frame;
    keeper_.decision.caught_fast = keeper_.decision.weighed = false;
    if (board_.owner == player_) keeper_.decision.task = KeeperTask::none;
    else decide_keeper(mind_, *this, keeper_.mind, keeper_.decision);
    KeeperTask task = keeper_work(work, keeper_.decision.task);
    // An order that he is already carrying out is put aside, and until then he goes for the ball. 0x1409F4DB0
    // shortcut: only for bending down; the kept orders of the other actions come with the commands that need them.
    if (task == KeeperTask::picks_up && action_.kind == kPicksUp) task = KeeperTask::presses;
    const std::optional<KickOrder> kick = kicks(task);
    PlayerDecision out{.order = does(task, place, kick)};
    const auto number = static_cast<int32_t>(task);
    keeper_.task_frames = number == keeper_.task ? keeper_.task_frames + 1 : 0;
    if (number != keeper_.task) keeper_.task_before = keeper_.task;
    keeper_.task = number;
    if (!from_hands(task)) keeper_.sends = {};
    keeper_.action = out.order.save ? static_cast<int32_t>(out.order.save->kind) : out.order.release ? out.order.release->kick.action : kick ? kick->action : out.order.action, keeper_.move = out.order.move;
    out.missing = missing_;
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
  // shortcut: that a user of his side plays with much help, who then does not guess, is not told; add it with the users' settings.
  void at_penalty(KeeperDecision& d) override { decide_at_penalty(mind_, false, ways(), keeper_.penalty, keeper_.decides, d); }

  const Vec3& ball() const { return board_.ball.point(0).position; }

  static bool from_hands(KeeperTask t) { return t == KeeperTask::punts || t == KeeperTask::throws || t == KeeperTask::throws_into_space || t == KeeperTask::drops_ball; }
  // What a user has him do with the ball in his hands; without a word he stands. 0x14092C9F0
  KeeperTask told(const PlayerCommand& c) {
    if (c.kind == CommandKind::drops_ball) return KeeperTask::drops_ball;
    if (c.kicks()) {
      AskedKick kick = asked_kick(c);
      kick.task = task_from_hands(kick.task);
      if (const auto task = static_cast<KeeperTask>(kick.task); from_hands(task)) return keeper_.sends = {.kick = kick}, task;
      missing_ = true;   // a shot or a cross, from the other half
    }
    return c.kind >= CommandKind::second_stick && c.kind <= CommandKind::dribble_steady ? KeeperTask::after_catch : KeeperTask::has_ball;
  }
  bool past_last_touch() const {
    const auto touches = setting_.animation.info.touches.of(he_.clip);
    return !touches.empty() && he_.played >= anim::match_frames(touches.back().frame, 1.0f, board_.rate);
  }
  bool has_mates() const {
    for (int32_t p = 11 * side_of(player_); p < 11 * side_of(player_) + 11; ++p)
      if (p != player_ && state_.bodies[static_cast<size_t>(p)].now.clip >= 0) return true;
    return false;
  }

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
    if (!ways_) ways_.emplace(save_, seen(), asks_, reaches_down(), [this](const KickOrder& order) { return KickFrame(state_, traits_, around_, setting_).tries(order); });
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
                      .touch = {mind_.touch.kind, mind_.touch.side, mind_.touch.frame, mind_.touch.place, mind_.touch.his, mind_.touch.restart}, .other_way = keeper_.move.look_elsewhere, .looks_at = keeper_.move.look_at,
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
    return {.place = place, .meets = state_.plans[static_cast<size_t>(player_)].at, .steered = asks_.steered, .comes_at_once = mind_.comes_at_once, .may_handle = asks_.may_handle, .reaction = keeper_.reaction,
            .first_exit = exits_.empty() ? 0 : anim::match_frames(exits_.front().frame, 1.0f, board_.rate)};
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
    const bool with_ball = task == KeeperTask::after_catch || task == KeeperTask::has_ball || from_hands(task), dives = task == KeeperTask::deflects;   // the penalty that he waits for
    if (saving ? run_eases_off(he_.place, p.target) : !presses && !with_ball && !dives) ease_off(board_, {.player = player_, .target = p.target, .looks_at = p.look_at, .metres = metres, .pace_now = keeper_.way.pace_now(), .work = keeper_.task, .side_has = v.side_has,
                      .first = state_.next_play.first[own] == player_, .attack_side = attack_side_}, o.action, pace);
    lay({.work = static_cast<int32_t>(saving || presses || with_ball || dives ? task : KeeperTask::keeps_place), .action = o.action, .target = p.target, .pace = pace, .sharp = early_turn, .corners = p.corners, .corner = p.corner});
    o.move.target = next_point(keeper_.way), o.move.speed = keeper_.way.pace_now(), o.move.kmh = kPaceKmh[static_cast<size_t>(o.move.speed)];
    o.move.exact = keeper_.way.corners == 0, o.move.early_turn = early_turn, o.move.style = with_ball ? kWithBall : dives ? kNoStyle : keeper_bearing(v, o.move.target, saving);
    if (o.move.style == kWithBall || o.move.speed == 0) o.action = kWatches;
    o.move.look_elsewhere = o.action == kWatches;
  }
  void lay(const WayWish& wish) {
    keeper_.stops = stop_offset(motion_, state_.bodies[static_cast<size_t>(player_)], keeper_.way, he_.expected, action_.kind, board_.rate);
    plan_way(keeper_.way, {.place = he_.place, .expected = he_.expected, .stops = keeper_.stops, .action = action_.kind, .before = action_.before, .work = keeper_.task, .style = keeper_.move.style,
                           .asked = keeper_.action, .rate = board_.rate}, wish);
  }

  // The ball that he clears. The order waits until he finds a movement for it, whatever else he decides on his way; meanwhile he goes for the ball (`task`). 0x1409F4DB0, 0x1409F72C0
  std::optional<KickOrder> kicks(KeeperTask& task) {
    KeptKick& kept = keeper_.kept;
    const Vec3& at = board_.ball.point(0).position;
    if (kept.waits && task != KeeperTask::clears && drops_kick(task)) kept = {};
    if (task == KeeperTask::makeshift) {   // the look with which he has decided on it counts
      kept = {};
      return clearing_kick(direction(he_.place, at), true);
    }
    if (task == KeeperTask::clears) {
      const float way = clearance_way({.board = board_, .player = player_, .goalkeeper = player_, .attack_side = attack_side_, .from = he_.meets_ball});
      kept = {.waits = true, .since = board_.frame, .direction = way, .ignores_opponents = keeper_.decision.close, .fetches = kept.fetches};
    }
    if (!kept.waits) return {};
    KickOrder order = clearing_kick(kept.direction);
    order.command.wish.note.aim = aim_of_clearance({.direction = kept.direction, .stick = 1.0f}, {.place = he_.place, .facing = he_.facing, .side = attack_side_, .pitch = match_.pitch, .next = board_.next_place}, false);
    order.ignores_opponents = kept.ignores_opponents != 0;
    const bool under_way = action_.kind == order.action && he_.rest() > 0;
    if (under_way || (!saves_or_picks_up(action_.kind) && KickFrame(state_, traits_, around_, setting_).begins(order))) {
      kept = {}, task = KeeperTask::clears;
      return order;
    }
    const bool pressed = keeper_.task == static_cast<int32_t>(KeeperTask::presses) && kept.fetches == 0;
    // placeholder: running to meet the ball (KeeperTask::gets_pass) comes with slice D; until then he goes for it as for one that somebody else has.
    kept.fetches = !goes_for_ball(pressed);
    missing_ |= kept.fetches != 0;
    task = KeeperTask::presses;
    if (staggers_or_falls(action_.kind)) kept = {};
    return {};
  }
  // Asked while he decides on something else than to clear it. 0x1409323D0, 0x1409F7CF0
  bool drops_kick(KeeperTask task) const {
    constexpr float kStillHis = 2.0f;   // metres
    const auto& touch = mind_.touch;
    const bool deflected = touch.frame >= keeper_.kept.since && touch.kind >= 9 && touch.kind <= 14;
    const auto number = static_cast<int32_t>(task);
    return (deflected && (touch.kind == 11 || touch.kind == 12 || level_squared(touch.place, he_.place) > kStillHis * kStillHis)) ||
           (number >= static_cast<int32_t>(KeeperTask::catches) && number <= static_cast<int32_t>(KeeperTask::makeshift)) || task == KeeperTask::picks_up ||
           (action_.frames <= 1 && action_.before == kAirPass && !kicks_in_play(action_.kind)) || (is_player(board_.owner) && board_.owner != player_);
  }
  // Whether he goes for the ball as for one that somebody else has while his kick waits, or only runs to meet it.
  bool goes_for_ball(bool pressed) const {
    constexpr float kHigh = 0.6f, kInside = 1.0f;
    const bool on_way = keeper_.way.corners != 0 || he_.meets_ball.y > kHigh;
    if (!goes_on_waiting({.place = he_.place, .height = static_cast<float>(he_.height_cm) / 100.0f, .on_way = on_way}, board_.ball, board_.rate)) return false;
    if (is_player(board_.owner)) return true;
    const auto& touch = mind_.touch;
    const bool passed = ((touch.kind >= 1 && touch.kind <= 3) || touch.kind == 16) && touch.side == side_of(player_);
    if (!passed) return pressed;
    const Vec3& meets = he_.meets_ball;
    return asks_.may_handle && std::fabs(meets.z) <= board_.pitch.penalty_area_half_width - kInside && board_.pitch.penalty_area_x + kInside <= -(attack_side_ * meets.x);
  }

  PlayerOrder does(KeeperTask task, const KeeperPlaceView& place, const std::optional<KickOrder>& kick) {
    PlayerOrder o{.action = kWatches};
    if (kick) {
      keeper_.saving = {};
      o.move = still(kNoStyle), o.kick = kick, o.kick_found = true;
      lay({.work = static_cast<int32_t>(task), .action = kick->action, .target = he_.place, .pace = 0});
    } else if (static_cast<int32_t>(task) >= static_cast<int32_t>(KeeperTask::catches) && static_cast<int32_t>(task) <= static_cast<int32_t>(KeeperTask::makeshift)) {
      KeeperDecision goes_on = keeper_.decision;   // also with a save that he has not decided on in this frame but is in the middle of
      goes_on.task = task, goes_on.caught_fast = decided_before_.caught_fast;
      const SaveRequest r = ask_for_save(save_, seen(), goes_on, asks_.may_handle, state_.control.touch_frame, {keeper_.penalty.towards, (mind_.touch.marks & kChipped) != 0}, keeper_.saving);
      if (r.walks) return goes(o, place, {.action = kWatches, .target = r.walks->towards, .look_at = r.walks->look_at, .pace = 1}, task), o;
      o.move = still(kNoStyle), o.save = r.order, o.leaves_save = r.leaves, missing_ |= !r.order && !r.hops_on;
      if (r.hops_on) o.action = kGetsReady, o.move.target = motion_.position;
      lay({.work = static_cast<int32_t>(task), .action = r.order ? static_cast<int32_t>(r.order->kind) : o.action, .target = he_.place, .pace = 0});
    } else if (from_hands(task)) {
      keeper_.saving = {};
      const auto number = static_cast<int32_t>(task);
      if (keeper_.sends.kick.task != number) keeper_.sends = {.kick = {.task = number}};
      const KickAbilities& his = traits_.kicking;
      const HandOrder sent = send_from_hands({.board = board_, .player = player_, .attack_side = attack_side_, .reach = setting_.from_hands, .throws_far = his.has(Skill::LongKeeperThrow),
                                              .low_punts = his.has(Skill::LowPunt), .high_punts = his.has(Skill::HighPunt), .told = command_ && command_->kicks(), .throw_style = action_.release.style}, keeper_.sends);
      missing_ |= sent.missing || has_mates();   // to which of them (slice D)
      if (sent.release) {
        o.move = still(kNoStyle), o.release = sent.release;
        lay({.work = number, .action = sent.release->kick.action, .target = he_.place, .pace = 0});
      } else {
        goes(o, place, {.action = kWatches, .target = sent.target, .look_at = sent.look_at, .pace = sent.pace}, task);
      }
    } else if (task == KeeperTask::has_ball) {   // he stands with it and looks up the pitch
      keeper_.saving = {};
      CaughtWay stands{.target = he_.place, .pace = 0};
      keep_in_area(stands, he_.place, attack_side_, board_.pitch);
      goes(o, place, {.action = kWatches, .target = stands.target, .look_at = stands.look_at, .pace = stands.pace}, task);
    } else if (task == KeeperTask::picks_up) {
      keeper_.saving = {};
      o.move = still(kNoStyle), o.action = kPicksUp;
      lay({.work = static_cast<int32_t>(task), .action = kPicksUp, .target = he_.place, .pace = 0});
    } else if (task == KeeperTask::ready) {
      keeper_.saving = {};
      if (static_cast<int32_t>(task) != keeper_.task) keeper_.ready = {};
      o.move = still(kNoStyle), o.move.target = motion_.position;
      if (const std::optional<ReadyOrder> r = get_ready(board_, player_, attack_side_, keeper_.penalty, keeper_.ready)) o.action = r->stands ? kStands : kGetsReady, o.move.target = r->target, o.move.look_at = r->looks_at, o.shot_in = r->frames;
      else if (action_.kind == kStands) o.action = kStands;
      lay({.work = static_cast<int32_t>(task), .action = o.action, .target = he_.place, .pace = 0});
    } else if (task == KeeperTask::waits) {
      keeper_.saving = {};
      o.move = {.target = motion_.position, .look_at = keeper_.move.look_at, .look_elsewhere = true, .style = keeper_.move.style};
      if (within(action_.kind, kStands, kWatches)) o.action = action_.kind;
      lay({.work = static_cast<int32_t>(task), .action = o.action, .target = he_.place, .pace = 0});
    } else {
      keeper_.saving = {};
      if (static_cast<int32_t>(task) != keeper_.task) keeper_.place = {}, keeper_.lets_past = false, keeper_.press.stage = 0;
      if (task == KeeperTask::saving_move) {
        goes(o, place, saving_run(run_view(), before_.run, keeper_.lets_past), task);
      } else if (task == KeeperTask::after_catch) {
        // shortcut: whom he then plays the ball to, and when, his side's tactics decide (slice D); until then he keeps it, unless a user tells him.
        CaughtWay up = command_ ? way_by_stick(board_, player_, attack_side_, math::wrapped_degrees(static_cast<float>(command_->degrees)), command_->kind == CommandKind::dribble_sprint)
                                      : way_after_catch(board_, player_, attack_side_, keeper_.way.pace_now(), static_cast<int32_t>(task) == keeper_.task);
        keep_in_area(up, he_.place, attack_side_, board_.pitch);
        goes(o, place, {.action = kWatches, .target = up.target, .look_at = up.look_at, .pace = up.pace}, task);
        missing_ |= !command_;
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
    if (within(keeper_.action, kStands, kWatches) || (keeper_.action == kGetsReady && (action_.kind == kGetsReady || keeper_.ready.moves == 0))) out.order.action = keeper_.action, out.order.move = keeper_.move;
    else out.order.move = still(kNoStyle), out.order.move.target = motion_.position, out.order.move.kind = keeper_.task, keeper_.action = kStands, keeper_.move = out.order.move;
    return out;
  }

  static constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }

  const PlayerCommand* const command_;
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
  SaveDecisionView asks_{.board = board_, .player = player_, .asked_action = keeper_.action, .kept_work = keeper_.kept.waits ? static_cast<int32_t>(KeeperTask::clears) : 0, .meant_for = state_.ball_report.published.kick.receiver, .own_kmh = kmh_from(math::length(he_.expected), board_.rate), .from_ball_squared = board_.kept.squared[static_cast<size_t>(player_)],
                         .reaction = keeper_.reaction, .user = command_ != nullptr, .steered = command_ != nullptr, .lets_come = keeper_.lets_come != 0};
  // shortcut: of the marks of a shot only that of a chipped penalty is told, while its taker is still at it; one that dips is taken for a plain one. The others are not kept in the state.
  uint32_t marks() const {
    const int32_t by = state_.control.touch_player;
    return state_.control.touch_restart == kPenaltyRestart && is_player(by) && state_.actions[static_cast<size_t>(by)].kick.command.through_air() ? kChipped : 0;
  }
  const KeeperMindView mind_{.asks = asks_,
                             .touch = {.kind = state_.control.touch_kind, .side = is_player(state_.control.touch_player) ? side_of(state_.control.touch_player) : 2, .frame = state_.control.touch_frame, .restart = state_.control.touch_restart,
                                       .meant_for = asks_.meant_for, .marks = marks(), .place = state_.history.touches[0].place, .his = state_.control.touch_player == player_},
                             .stands = keeper_.move.style, .restarts = match_.restart, .taker = match_.taker, .busy = action_.save.ended == board_.frame - 1, .no_steps = match_.staged, .ability_22 = traits_.keeping.ability_22, .trunk_facing = motion_.body_facing, .attack_side = attack_side_};
  SaveJudgeView look_{.board = board_,
                      .player = player_,
                      .trial = {.pitch = match_.pitch, .pelvis = state_.bodies[static_cast<size_t>(player_)].stance.belly.y, .touch = action_.touch, .holds_ball = state_.control.held_by(player_), .ball_dead = match_.ball_dead},
                      .sight = {.place = motion_.position, .facing = motion_.facing, .body = traits_.size(), .pitch = match_.pitch, .attack_side = attack_side_, .may_save = action_.kind <= 1 || may_begin_save(state_, player_, SaveKind::catches, traits_.performer(setting_.animation, match_.rate)),
                                .behind_line = action_.behind_line},
                      .nearest_way = around_.opponents[0].way,
                      .reaction = keeper_.reaction,
                      .own_touch_last = is_player(state_.control.touch_player) && side_of(state_.control.touch_player) == side_of(player_),
                      .claims = keeper_.claims != 0,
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

void settle_claims(MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  const MatchBoard board = board_of(state, match, setting);
  // shortcut: that his side's tactics name him the first man at the ball (KeeperClaimView::first) is left out; in recorded shots they never did. Add it with the first men (slice D).
  for (size_t side = 0; side < 2; ++side) {
    KeeperPlay& keeper = state.keepers[side];
    KeeperClaimView v{.keeper = match.goalkeepers[side], .phase = match.phase, .first_there = board.arrivals[side][0].player,
                      .side_has = state.history.side == static_cast<int32_t>(side), .owner = board.owner, .work = keeper.worked, .weighed = keeper.weighed != 0};
    if (is_player(v.keeper)) {
      const BoardPlayer& he = board.players[static_cast<size_t>(v.keeper)];
      v.action = he.action, v.clip = he.clip, v.played = he.played, v.touch = he.touch;
    }
    keeper.claims = claims_ball(keeper.claims != 0, v);
  }
}

PlayerDecision keeper_order(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, int32_t level, const PlayerCommand* command) {
  return Play(state, player, traits, match, setting, level, command).order();
}

}  // namespace pes::match
