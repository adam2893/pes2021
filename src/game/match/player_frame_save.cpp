#include "match/player_frame_save.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "anim/animation_data.h"
#include "match/action_groups.h"
#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/ball_plans.h"
#include "match/player_frame_stagger.h"
#include "match/player_frame_tackle.h"
#include "match/player_move_rules.h"
#include "match/save_judge.h"
#include "match/save_kick.h"
#include "match/save_trial.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::ramp_up;
using math::turned;
using math::wrapped_degrees;

constexpr int32_t kMoves = 2, kWatches = 3;
constexpr int32_t kPlayedAsShot = 5, kCaught = 8;   // MoveMatch::touch_kind
constexpr float kNobodyNear = 1e6f;                   // square metres
constexpr uint32_t kSpecialKeeper = 33185;            // the one player that the original treats apart
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
constexpr bool was_saving(int32_t action) { return saves(action) || action == 69; }

}  // namespace

// 0x1407556C0
// shortcut: out of another save (0x140753AD0), a fall and a slide he does not begin a new one; add it with the second save of a rebound.
bool may_begin_save(const MatchState& state, int32_t player, const Performer& performer) {
  if (state.control.owner == player && state.control.touch_kind == kCaught) return false;
  const int32_t action = state.actions[static_cast<size_t>(player)].kind;
  if (action != kGetsReady) return action == kMoves || action == kWatches;
  const int32_t clip = state.motion[static_cast<size_t>(player)].clip;
  const float seconds = seconds_played(state.bodies[static_cast<size_t>(player)], clip, performer);
  switch (clip) {
    case 1892: return seconds <= 0.1f || seconds >= static_cast<float>(performer.animation.info.ends.at(clip).blend_out) / 30.0f;
    case 2022: return seconds >= 0.6f;
    case 1642: case 2021: return false;
    default: return true;
  }
}

// shortcut: the state does not tell the score (he never plays for time), what a restart was (penalties, slice E), and the marks of a clip (that he is near the ground).
SaveSituation save_situation(const MatchState& state, const MoveSituation& around, const PlayerTraits& traits, const PlayerSetting& setting) {
  SaveSituation s{.animation = setting.animation, .ball = around.ball, .constants = setting.saving};
  const MoveMatch& match = around.match;
  const size_t me = static_cast<size_t>(around.player);
  const PlayerMovement& motion = state.motion[me];
  const PlayerBody& body = state.bodies[me];
  const Vec3 ball = around.ball.point(0).position, own_goal{-around.attack_side * match.pitch.goal.line, 0.0f, 0.0f}, other_goal{-own_goal.x, 0.0f, 0.0f};
  s.place = s.begins = motion.position, s.step = motion.position - motion.position_before, s.facing = s.begins_facing = motion.facing, s.body_facing = motion.body_facing, s.body = traits.size();
  s.clip = motion.clip, s.frame = around.clip_frames, s.mirrored = motion.mirrored, s.clip_seconds = seconds_played(body, motion.clip, traits.performer(setting.animation, match.rate)), s.recent_step = mean_step(body, 10);
  s.no_steps = match.staged, s.saving = was_saving(state.actions[me].before);
  const KeeperAbilities& able = traits.keeping;
  s.sure = able.sure, s.quick = able.quick, s.ability_22 = able.ability_22, s.ability_34 = able.ability_34, s.ability_35 = able.ability_35, s.ability_44 = traits.jump, s.stops_penalties = able.stops_penalties;
  s.special = traits.number == kSpecialKeeper;
  s.from_ball = direction(ball, motion.position), s.from_own_goal = direction(own_goal, motion.position), s.from_other_goal = direction(other_goal, motion.position);
  s.ball_to_goal = direction(ball, own_goal), s.own_goal = own_goal.x, s.head_at = around.head;
  s.half_length = match.pitch.goal.line, s.goal_half = match.pitch.goal.half_width, s.post = match.pitch.goal.post_thickness;
  s.far_from_ball = level(motion.position, ball), s.opponent_time = first_at_ball(state, 1 - team_of(around.player)), s.own_time = first_at_ball(state, team_of(around.player));
  s.match_frames = match.frame, s.since_touch = match.frame - match.touch_frame, s.touch_kind = match.touch_kind, s.own_touch = match.touch_player == around.player, s.rate = match.rate;
  s.touch_place = state.history.touches[0].place, s.touch_before = state.history.touches[1].place;
  if (on_pitch(match.ball_owner)) {
    const MoveNeighbour& owner = around.players[static_cast<size_t>(match.ball_owner)];
    s.owner = SeenOwner{level(owner.position, motion.position), owner.facing}, s.attacker = owner.position;
  }
  for (const MoveOpponent& o : around.opponents) {
    if (!on_pitch(o.player)) break;
    const MoveNeighbour& him = around.players[static_cast<size_t>(o.player)];
    if (!s.nearest_opponent) s.nearest_opponent = std::sqrt(o.distance_squared);
    if (!s.rival && !o.down && angle(motion.facing, o.way) < setting.saving.near_angle) s.rival = Rival{him.position, him.step};
    if (!s.attacker && within(him.action, 8, 10)) s.attacker = him.position;
  }
  if (const int32_t first = nearest_opponents_to_ball(around).front(); on_pitch(first)) s.opponent_from_ball = level(around.players[static_cast<size_t>(first)].position, ball);
  // 0x1406F9350
  const Vec3 flies = around.ball.step(1, match.rate);
  s.ball_flight = level({}, flies) * match.rate < 0.69444442f ? direction(ball, motion.position) : math::direction_degrees(flies);
  return s;
}

SaveFrame::SaveFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), order_(order), traits_(traits), s_(around), setting_(setting), info_(setting.animation.info), performer_(traits.performer(setting.animation, around.match.rate)),
      rate_(around.match.rate), size_(traits.size()), motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]),
      action_(state.actions[static_cast<size_t>(around.player)]), save_(action_.save) {}

bool SaveFrame::holds_ball() const { return s_.match.ball_owner == s_.player && s_.match.touch_kind == kCaught; }

bool SaveFrame::begins() const { return may_begin_save(state_, s_.player, performer_); }
int32_t SaveFrame::opponent_time() const { return first_at_ball(state_, 1 - team_of(s_.player)); }

// 0x14075C7C0: what of the movement's beginning is left out because there is no time for it, seconds; and how fast it shows.
float SaveFrame::cut(const SaveChoice& c, bool quick_start) const {
  const FirstStep& step = save_.before;
  const int32_t touch = save_.start.touch, over = std::max(0, touch + step.frames - c.until);
  const float late = static_cast<float>(over) / rate_, until = static_cast<float>(touch) / rate_;
  const auto whole_frames = [&](float seconds) { return static_cast<float>(static_cast<int32_t>(rate_ * (1.0f / rate_ * 0.3f + seconds))) / rate_; };
  if (over == 0 || step.clip == 1933) return 0.0f;
  const bool late_block = save_.late_block != 0;
  if (step.frames > 0) {
    float left_out = late;
    if (late_block) {
      if ((c.wanted.height >= 6 || c.wanted.reach > 3) && (c.wanted.height >= 8 || c.wanted.reach > 1)) left_out = step.clip == 1932 && over > part_of_second(10) ? late * 0.4f : 0.0f;
      else if (c.wanted.height >= 4) left_out *= 0.5f;
      if (step.clip == 1923) left_out = 0.0f;
    }
    float most = until * (quick_start ? 0.25f : 0.1f);
    if (c.manner == 5 && step.clip == 1932 && c.wanted.reach == 4 && c.wanted.height >= 4) most = until * 0.3f;
    most = std::min(most, 0.1f);
    return whole_frames(left_out <= most ? std::max(0.0f, left_out) : most);
  }
  if (c.manner != 6 && save_.at_feet == 0) return 0.0f;
  return whole_frames(late_block ? std::min(late, std::min(until / 5.0f, 0.1f)) : 0.0f);
}

void SaveFrame::start_movement(float speed) {
  asked_.clip = ClipStart{.clip = save_.start.clip, .mirrored = save_.start.mirrored != 0, .fade = save_.fade, .speed = speed, .from = save_.cut};
  action_.caught.mirrored = save_.start.mirrored;
}

// 0x140747210
void SaveFrame::start_step(int32_t other, float speed, float from) {
  const FirstStep& step = save_.before;
  if (step.clip == motion_.clip) return;
  const float by = math::turn(motion_.facing, motion_.way), far = std::fabs(by), own = clip_turn(step.clip, step.mirrored != 0);
  float fade = one_of(step.clip, {1907}) ? 0.25f : one_of(step.clip, {1913, 1918, 1926}) ? 0.2f : 0.15f;
  if (save_.wanted.reach >= 5 || other == 1845 || far > 20.0f) fade = std::max(0.2f, fade);
  if (far > 40.0f && !same_side(by, own) && std::fabs(own) > 45.0f) fade = std::max(0.3f, fade);
  if (step.clip == 1925) fade = std::max(same_side(by, own) ? 0.2f : 0.3f, fade);
  if (std::fabs(body_.stance.left_foot.z - body_.stance.right_foot.z) > 0.6f) fade *= 0.8f;
  asked_.clip = ClipStart{.clip = step.clip, .mirrored = step.mirrored != 0, .fade = fade, .speed = speed, .from = one_of(step.clip, {1885, 1889}) ? from : 0.0f};
}

void SaveFrame::turn_with_step(const SaveChoice& c) {
  const FirstStep& step = save_.before;
  if (!has(c.flags, SaveFlag::turns_first)) {
    asked_.spin = {.to = step.facing, .frames = 2 * step.frames / 3 + 1};
    return;
  }
  const float to_way = math::turn(motion_.facing, motion_.way), by = math::turn(motion_.facing, step.facing), far = std::fabs(by), own = clip_turn(step.clip, step.mirrored != 0);
  int32_t frames = step.frames;
  bool long_way = false;
  if (same_side(to_way, by) && far > std::fabs(to_way) && one_of(step.clip, {1914, 1922})) frames = 2 * step.frames / 3;
  if (one_of(step.clip, {1905, 1919, 1924})) {
    if (far > 60.0f) frames = static_cast<int32_t>(static_cast<float>(step.frames) * 1.5f);
  } else if (one_of(step.clip, {1906, 1911, 1925})) {
    if (far > 80.0f) frames = static_cast<int32_t>(static_cast<float>(step.frames) * 1.9f);
  } else if (one_of(step.clip, {1913, 1927})) {
    long_way = !same_side(by, own);
  }
  if (far > 135.0f && !same_side(by, own)) long_way = true;
  asked_.spin = {.to = step.facing, .frames = frames + 1, .long_way = long_way};
}

void SaveFrame::turn_without_step() {
  const SaveStart& start = save_.start;
  int32_t frames = start.whole + 1;
  const int32_t turns_from = frame_of(info_.turns.at(start.clip).from);
  if (action_.kind == static_cast<int32_t>(SaveKind::blocks) && std::fabs(clip_turn(start.clip, start.mirrored != 0)) > 20.0f && turns_from - 1 <= frames)
    frames = std::max(turns_from - 1, 2 * start.whole / 3);
  asked_.spin = {.to = wrapped_sum(save_.late_block ? motion_.way : motion_.facing, start.turn), .frames = frames};
}

void SaveFrame::begin(std::optional<int32_t>& next) {
  const SaveOrder& wanted = *order_.save;
  save_ = {.began = s_.match.frame, .touched = s_.match.touch_frame, .meets = wanted.meets, .late_block = wanted.late_block};
  const KeeperSight sight{.place = motion_.position, .facing = motion_.facing, .body = size_, .pitch = s_.match.pitch, .attack_side = s_.attack_side};
  SaveSituation s = save_situation(state_, s_, traits_, setting_);
  static_cast<SaveOrder&>(s) = wanted;
  s.seen = seen_ball(sight, s_.ball.point(wanted.until + 1 < BallPath::kPoints ? wanted.until + 1 : 0).position);
  const SaveChoice c = find_save(s, breaks_off_run(s), true);
  if (c.manner == 8) save_.meets = c.target;
  if (c.clip == anim::kNoClip) {
    stops(next);
    return finish(next);
  }
  save_.wanted = c.wanted, save_.before = c.step, save_.start = start_save(s, c), save_.skill = save_skill(s, 0), save_.manner = c.manner, save_.until = wanted.until;
  save_.found = has(c.flags, SaveFlag::found), save_.at_feet = has(c.flags, SaveFlag::at_feet), save_.out_of_run = has(c.flags, SaveFlag::out_of_run);
  save_.from_ground = has(c.flags, SaveFlag::from_ground), save_.close = has(c.flags, SaveFlag::close), save_.no_time = has(c.flags, SaveFlag::no_time);
  save_.may_give_up = ((wanted.kind == SaveKind::punches || c.wanted.reach != 0 || c.wanted.depth <= 1) && !has(c.flags, SaveFlag::close) && !save_.out_of_run && !save_.at_feet &&
                       !has(c.flags, SaveFlag::from_ground)) ||
                      (wanted.kind == SaveKind::catches && c.wanted.reach == 0 && c.wanted.depth > 1 && wanted.other_close) || c.clip == 1325;
  const int32_t steps = save_.before.frames = std::max(0, save_.before.frames);
  save_.cut = cut(c, motion_.clip == 1886 || motion_.clip == 1893);
  if (steps > 0) save_.fade = std::max(0.2f, static_cast<float>(blend_out(c.step.clip)) / rate_);
  save_.fade = std::min(motion_.clip == 3896 ? 0.3f : std::min(save_.fade, 0.3f), c.wanted.reach == 5 && wanted.kind != SaveKind::scoops_out ? 0.1f : 0.2f);
  save_.left = static_cast<int32_t>(static_cast<float>(save_.start.touch) - (rate_ * save_.cut - 0.00001f));
  save_.hands.misjudged = misjudged_height(wanted.kind, wanted.late_block, state_.ball_report.published.kick.no_spin_kind, c.wanted.reach, save_.start.touch + steps - c.until, save_.found != 0, rate_,
                                           state_.random[static_cast<size_t>(s_.player)]);

  // shortcut: a penalty's shot counts as any other ball, because the state does not tell what a restart was; add it with the restarts (slice E).
  save_.may_hold = parts_as_save_begins({.kind = wanted.kind, .clip = save_.start.clip, .mirrored = save_.start.mirrored != 0, .wanted = c.wanted, .first_step = steps > 0 ? c.step.clip : anim::kNoClip,
                                         .may_hold = wanted.may_hold, .late_block = wanted.late_block, .ball_metres = s.far_from_ball, .ball_kmh = kmh_from(math::length(s_.ball.step(0, rate_)), rate_)},
                                        action_.parts);

  if ((save_.out_of_run || save_.at_feet) && !has(c.flags, SaveFlag::runs_across)) {
    save_.step = 2;
    start_movement(save_.start.play_speed);
    if (wanted.kind == SaveKind::deflects) asked_.spin = {.to = wrapped_sum(motion_.facing, save_.start.turn), .frames = save_.start.whole};
  } else if (steps > 0) {
    save_.step = 1;
    start_step(save_.start.clip);
    // The original means the half for a reach below 3 only, but looks at the state of the save before this one, which is empty.
    asked_.glide = BodyOrder::Glide{.to = motion_.position + c.step.way, .frames = steps > 1 ? steps : steps + 1, .first = mean_step(body_, 1),
                                    .last = scaled(c.step.way, (steps > 1 ? 0.5f : 1.0f) / static_cast<float>(steps))};
    turn_with_step(c);
  } else {
    save_.step = 2;
    start_movement(save_.start.play_speed);
    turn_without_step();
  }
  finish(next);
}

// 0x140754C20
// shortcut: a penalty that a team-mate has played on, and for kind 61 a ball that is about to roll out of play, are not told apart.
bool SaveFrame::gives_up(bool only_away) const {
  if (!save_.may_give_up) return false;
  if (order_.leaves_save) return true;
  const int32_t last = s_.match.touch_frame;
  if (s_.match.touch_player == s_.player) return false;
  if (last < save_.touched || last + (last == save_.touched ? 1 : 0) < save_.began) return false;
  const Vec3 beside{motion_.position.x, 0.0f, 0.0f};   // on the line from goal to goal: away from his own one
  return !only_away || angle(direction(beside, {}), math::direction_degrees(s_.ball.step(1, rate_))) < 60.0f;
}

void SaveFrame::stops(std::optional<int32_t>& next) {
  const bool runs = within(motion_.clip, 1973, 1975) || within(motion_.clip, 2008, 2010);
  next = runs ? kMoves : kWatches, action_.speed_class = runs ? 3 : 0, save_.ended = s_.match.frame;
}

// 0x14074AD00: the step before the movement.
void SaveFrame::first_step(std::optional<int32_t>& next) {
  const SaveStart& start = save_.start;
  const int32_t steps = save_.before.frames, since = s_.match.frame - save_.began, over = blend_out(motion_.clip);
  int32_t lead = std::max(0, std::min(over / 2 + 1, part_of_second(6)));
  if (start.clip == 1645 || save_.wanted.reach == 5 || one_of(motion_.clip, {1890, 1911, 1913, 1926, 1928, 1929, 1932, 1933})) {
    lead /= 2;
  } else if (motion_.clip == 1916 && save_.wanted.reach == 0) {
    lead /= 2;
    if (lead <= steps) lead = steps - 1;
  }
  if (gives_up(action_.kind == static_cast<int32_t>(SaveKind::blocks)) && ((s_.clip_frames <= frames(10.0f) && motion_.play_speed > 0.2f) || s_.clip_frames >= over - 1)) return stops(next);
  const int32_t code = save_.before.code;
  if (since >= steps) {
    if (new_touch() && s_.match.touch_frame >= save_.began && within(code, 44, 47)) return stops(next);
    save_.step = 2;
    start_movement(start.play_speed);
    asked_.clip_speed = 0.5f;
    int32_t turning = save_.left + 1;
    const int32_t turns_from = frame_of(info_.turns.at(start.clip).from);
    if (std::fabs(clip_turn(start.clip, start.mirrored != 0)) > 20.0f && turning >= turns_from) turning = std::max(turns_from - 1, 8 * turning / 10);
    asked_.spin = {.to = wrapped_sum(start.facing_before, start.turn), .frames = turning};
  } else if (s_.clip_frames >= steps - lead && motion_.clip != start.clip && !save_.shows) {
    // The movement shows already, nearly still.
    const Stance& stance = body_.stance;
    float fade = std::max(static_cast<float>(steps - s_.clip_frames) / rate_ * 1.5f, within(code, 10, 11) ? 0.3f : 0.12f);
    if (one_of(start.clip, {1596, 1380, 1514, 1604, 1605, 1606, 1682}) || save_.wanted.depth >= 2 || std::fabs(stance.left_foot.z - stance.right_foot.z) > 0.3f || steps <= 2) fade = std::max(fade, 0.2f);
    if (level(stance.head, stance.pelvis) > 0.4f) fade = std::max(fade, 0.25f);
    asked_.clip = ClipStart{.clip = start.clip, .mirrored = start.mirrored != 0, .fade = fade, .speed = 0.1f};
    save_.shows = true;
  }
}

// 0x140755C50, first half: he is brought to where his hands meet the ball, a little in every step while a foot stands, or in one glide.
void SaveFrame::steer() {
  SaveStart& start = save_.start;
  const auto equal = [](const Vec3& a, const Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
  if (body_.glide.frame < body_.glide.frames || (equal(start.own_place, start.place) && equal(start.hands, save_.meets))) return;
  const int32_t left = save_.began + start.touch + save_.before.frames - s_.match.frame;
  if (left <= 0) return;
  const int32_t cut_frames = static_cast<int32_t>(rate_ * save_.cut), over_in = left - (left > cut_frames ? cut_frames : left - 1), now = s_.clip_frames;
  const float n = static_cast<float>(left), share = ramp_up(static_cast<float>(start.whole - start.touch), 1.0f, rate_ * 4.0f / 54.0f) * 0.1f;
  const bool reacts = action_.kind == static_cast<int32_t>(SaveKind::blocks), late_block = save_.late_block != 0;
  const int32_t reach = save_.wanted.reach;
  const auto to_ball = [&](float by) {
    const Vec3 far = save_.meets - motion_.position;
    return scaled(math::unit(far), by);
  };
  const auto kmh = [&](const Vec3& step) { return kmh_from(level({}, step), rate_); };

  bool forced = reacts;
  Vec3 change = scaled(save_.meets - start.hands, 1.0f / n), extra;
  if (reacts) {
    if (level(save_.meets, motion_.position) > level(start.hands, motion_.position)) change = change + to_ball(share + 0.1f);
  } else {
    if (late_block) {
      const float speed = kmh(change);
      if ((speed >= 2.0f || left < part_of_second(10) || on_pitch_at(body_.stance.belly).y <= size_ * 0.4f) && (!save_.found || speed >= 15.0f)) forced = true;
      if (reach > 1 && s_.match.pitch.goal.half_width > std::fabs(start.hands.z)) extra = to_ball(share);
    }
    change = scaled(extra + start.place - start.own_place, 1.0f / n);
  }
  if (late_block) change = scaled(change, 2.0f);
  const float speed = kmh(change);
  if (speed > 10.0f) change = scaled(change, 10.0f / speed);

  const float left_foot = on_pitch_at(body_.stance.left_foot).y, right_foot = on_pitch_at(body_.stance.right_foot).y;
  const auto& planted = body_.feet.planting.feet;
  const bool stands = planted[0].share > 0.5f || planted[1].share > 0.5f;
  const bool on_feet = stands || (!(start.jumps_from != 0 && now > start.jumps_from) && left_foot < 0.2f && right_foot < 0.2f);
  if (stands && speed < 18.0f && left > part_of_second(5)) forced = true;
  if (on_feet && (reacts || late_block)) {   // how much of it, by how good he is; all of what brings him back
    const float way = math::direction_degrees(mean_step(body_, 1));
    Vec3 along = turned(change, -way);
    const float back = along.z, skill = ramp_up(static_cast<float>(save_.skill), 40.0f, 100.0f) * 0.2f;
    const float base = reach == 1 ? 0.9f : speed >= 5.0f ? 0.6f : (speed <= 2.5f ? 1.0f : (speed - 10.0f) / -7.5f) * 0.9f;
    along = scaled(along, limited(base + skill, 0.4f, 1.0f));
    if (back < 0.0f) along.z = back;
    change = turned(along, way);
  }

  bool in_air = false;
  if (start.jumps_from != 0) {
    in_air = (start.jumps_from <= now && now < start.lands) || start.clip == 1375;
    if (start.clip == 1375 || (start.clip == 1635 && !in_air && (now < part_of_second(10) || start.jumps_from <= now - part_of_second(10)))) forced = false;
  } else {
    in_air = true;
  }
  if (!on_feet && save_.at_feet && left_foot > 0.2f && right_foot > 0.2f) in_air = true;
  const Vec3 rest = start.place - motion_.position;
  const float needs = kmh(scaled(rest, 1.0f / static_cast<float>(over_in))), goes = level({}, scaled(mean_step(body_, 1), n));
  if (late_block && reach >= 1 && kmh_from(turned(rest, -wrapped_sum(start.facing_before, start.turn)).z, rate_) > (reach == 1 ? 10.0f : reach == 2 ? 5.0f : 2.0f)) forced = true;
  if (forced || (left > part_of_second(10) && !in_air && (left > part_of_second(4) || (needs >= 6.0f && needs <= 25.0f && needs - speed <= 15.0f && goes <= 0.4f)))) {
    change.y = 0.0f;
    start.own_place = start.own_place + change, start.hands = start.hands + change, body_.set_back = body_.set_back + change;
    return;
  }
  const Vec3 goal = late_block && needs > 26.0f ? motion_.position + scaled(rest, 26.0f / needs) : start.place;
  asked_.glide = BodyOrder::Glide{.to = {goal.x, 0.0f, goal.z}, .frames = over_in, .first = mean_step(body_, 10), .last = turned(start.last_step, wrapped_sum(start.facing_before, start.turn))};
  start.own_place = start.place, start.hands = save_.meets;
}

// The second half: the ball has come.
void SaveFrame::follow_through() {
  const int32_t clip = motion_.clip, reach = save_.wanted.reach;
  const auto kind = static_cast<SaveKind>(action_.kind);
  const float half_line = s_.match.pitch.goal.line, posts = s_.match.pitch.goal.half_width, now = seconds();
  const SaveClip* const row = save_clip(clip);
  const auto first_exit = [&] {
    const int32_t cancel = info_.cancels.of(clip).empty() ? 0 : frame_of(info_.cancels.at(clip).frame);
    return cancel != 0 ? cancel : blend_out(clip);
  };
  const bool stays = one_of(clip, {1350, 1823}) || (row != nullptr && one_of(row->group, {14, 18})), faster_than_ball = s_.kmh * 1.2f > kmh_from(level({}, s_.ball.step(1, rate_)), rate_);
  const int32_t rest = first_exit() - s_.clip_frames;
  if (!stays && !(kind == SaveKind::snaps_under && faster_than_ball) && rest > 0) {
    const Vec3 step = mean_step(body_, 10);
    float frames = static_cast<float>(rest), slows = 0.6f, less = 1.0f;
    if (kind == SaveKind::snaps_under) frames = rate_ * 0.4f, slows = 0.2f;
    else if (frames > rate_ * 0.6f) frames = rate_ * 0.6f, slows = 0.2f, less = 0.8f;
    else if (frames > rate_ * 0.3f) frames = rate_ * 0.3f, slows = 0.4f;
    if (save_.hurries) frames *= 0.5f, slows = 0.3f;
    const float length = level({}, step), speed = std::min(kmh_from(length, rate_), reach == 0 ? 8.0f : 16.0f);
    const Vec3 along = length != 0.0f ? scaled(scaled(step, less), 1.0f / length) : scaled(step, less);
    Vec3 way = scaled(scaled(along, frames * per_frame(speed, rate_)), 0.8f);
    const float ahead = within(clip, 1596, 1601) ? motion_.body_facing : motion_.facing;
    Vec3 own = turned(way, -ahead);
    own.z = limited(own.z, -1.0f, 0.3f);
    way = turned(own, ahead);
    const anim::Jump jump = info_.jumps.at(clip);
    const bool flies = (now > static_cast<float>(jump.from) / 30.0f && static_cast<float>(jump.to) / 30.0f > now) || kind == SaveKind::blocks;
    way = scaled(way, clip == 1524 ? 0.6f : flies ? 1.0f : reach < 3 || save_.wanted.height > 6 ? 0.6f : reach > 3 ? 0.9f : 0.8f);
    Vec3 goal = motion_.position + way;
    if (kind == SaveKind::catches) {
      if (std::fabs(goal.x) + 0.4f > half_line) goal.x = way.x * 0.5f + motion_.position.x;
    } else if (kind == SaveKind::deflects && reach >= 4 && std::fabs(goal.x) > half_line - 0.3f && std::fabs(goal.z) > posts - 0.2f) {
      goal.x = way.x * 0.5f - sign(motion_.position.x) * 0.15f + motion_.position.x;
    }
    // Around the post, where another movement of his ends.
    const Vec3 post{sign(motion_.position.x) * half_line, 0.0f, sign(motion_.position.z) * posts};
    const Vec3 beside = post - turned(ball_from_start(setting_.animation, 390, motion_.mirrored, 0, size_), wrapped_sum(motion_.facing, clip_turn(clip, motion_.mirrored)));
    if (level(beside, goal) < 0.5f) goal = beside, frames = static_cast<float>(rest);
    if (reach != 0) asked_.glide = BodyOrder::Glide{.to = {goal.x, 0.0f, goal.z}, .frames = static_cast<int32_t>(frames), .first = step, .last = scaled(step, slows)};
  }
  if (kind != SaveKind::snaps_under) return;
  int32_t turning = (info_.cancels.of(clip).empty() ? 0 : frame_of(info_.cancels.at(clip).frame)) - s_.clip_frames;
  const Vec3 there = motion_.position + scaled(mean_step(body_, 1), static_cast<float>(turning) * 0.5f);
  if (turning < 0 || turning >= BallPath::kPoints) turning = 0;
  const float to_ball = direction(there, s_.ball.point(turning).position);
  if (reach <= 1) turning = 2 * turning / 3;
  if (turning > static_cast<int32_t>(rate_ * 0.1f + 0.5f)) asked_.spin = {.to = turned_towards(motion_.facing, to_ball, 45.0f), .frames = turning};
  action_.parts.let_through(BallParts::kLegs);
}

// He has thrown himself at a ball that somebody else has played since.
bool SaveFrame::leaves_ball() const {
  static constexpr std::array<int16_t, 23> kOnTheGround{1354, 1355, 1357, 1359, 1361, 1362, 1363, 1364, 1365, 1370, 1371, 1372, 1373, 1374, 1375, 1405, 1407, 1351, 1352, 1353, 1366, 1367, 1368};
  const MoveMatch& match = s_.match;
  return !holds_ball() && new_touch() && match.touch_frame > save_.began && match.touch_player != s_.player && std::ranges::find(kOnTheGround, motion_.clip) != kOnTheGround.end();
}

RecoilSituation SaveFrame::recoil() const {
  const MoveMatch& match = s_.match;
  const anim::Touch touch = info_.touches.at(motion_.clip);
  const int32_t steps = save_.late_block ? 0 : save_.before.frames;
  const PitchMeasures& pitch = match.pitch;
  const Vec3 post{sign(motion_.position.x) * pitch.goal.line, 0.0f, sign(motion_.position.z) * pitch.goal.half_width}, step = mean_step(body_, 1);
  RecoilSituation r{.kind = static_cast<SaveKind>(action_.kind), .wanted = save_.wanted, .clip = motion_.clip, .part = motion_.mirrored ? anim::mirrored_part(touch.part) : touch.part,
                    .manner = save_.manner, .late_block = save_.late_block != 0, .to_touch = static_cast<float>(touch.frame) / 30.0f - seconds(),
                    .planned = static_cast<float>(steps + save_.start.touch - (match.frame - save_.began - 2)) / rate_ / motion_.play_speed, .higher = save_.start.place.y, .head = s_.head,
                    .belly = on_pitch_at(body_.stance.belly), .to_post = level(s_.head, post), .behind_line = std::fabs(s_.head.x) > pitch.goal.line,
                    .meets = turned(save_.meets - motion_.position, -motion_.facing), .ball_height = s_.ball.point(0).position.y,
                    .ball_kmh = kmh_from(math::length(s_.ball.step(0, rate_)), rate_),
                    .ball_goes_along = angle(math::direction_degrees(step), math::direction_degrees(s_.ball.step(0, rate_))) < 45.0f, .size = size_, .rate = rate_};
  if (match.touch_player == s_.player) r.since_touch = match.frame - match.touch_frame, r.touched = state_.control.touch_part;
  r.off_palm = turned(s_.ball.point(1).position - palm_of(body_.shown, r.part == 14, performer_), -motion_.facing);
  return r;
}

HandsSituation SaveFrame::hands(const RecoilSituation& save) const {
  const MoveMatch& match = s_.match;
  const PlayerBody::Shown& shown = body_.shown;
  const auto on_pitch = [&](const Vec3& of_body) { return shown.at + turned(of_body, shown.facing); };
  HandsSituation h{.save = save, .ball = s_.ball, .step = save_.step, .since = match.frame - save_.began, .until = save_.until, .planned = save_.before.frames + save_.start.touch,
                   .touched = match.touch_player == s_.player && match.touch_frame == match.frame, .mirrored = motion_.mirrored != 0,
                   .touch = static_cast<float>(info_.touches.at(motion_.clip).frame) / 30.0f, .arms_way = save_.recoil.arms_way, .place = motion_.position, .facing = motion_.facing, .meets = save_.meets,
                   .hands_then = save_.start.hands, .hands = {on_pitch(body_.stance.left_hand), on_pitch(body_.stance.right_hand)}, .chest = on_pitch(body_.stance.chest)};
  const bool left = within(save.part, 12, 14);
  if (!left && !within(save.part, 16, 18)) return h;
  const anim::Rotation wrist = anim::joints_of(shown.pose, performer_.skeleton())[left ? anim::kLeftHand : anim::kRightHand].turned;
  // The original's axes of a hand: x to the fingers, z out of its back, for the left one into the palm.
  const auto of_hand = [&](const Vec3& v) {
    const anim::Point p = anim::turned(wrist, left ? anim::Point{v.x, -v.z, v.y} : anim::Point{-v.x, v.z, v.y});
    return turned({p.x, p.y, p.z}, shown.facing);
  };
  const anim::Point offset = info_.holds.at(motion_.clip).offset;   // centimetres
  h.holds = of_hand(0.01f * size_ * Vec3{offset.x, offset.y, motion_.mirrored ? -offset.z : offset.z});
  h.palm_above = of_hand({0.2f, 0.0f, left ? 0.05f : -0.05f}).y;
  return h;
}

void SaveFrame::movement(std::optional<int32_t>& next) {
  const Stance& stance = body_.stance;
  const int32_t steps = save_.before.frames, reach = save_.wanted.reach;
  if (gives_up(true) && steps < part_of_second(3) && s_.clip_frames <= frames(10.0f) && (reach < 4 || steps < part_of_second(4)) && level(stance.head, stance.left_foot) <= size_ * 0.8f &&
      level(stance.head, stance.right_foot) <= size_ * 0.8f)
    return stops(next);
  steer();
  const RecoilSituation gives = recoil();
  move_trunk(save_.recoil, gives), begin_hands(save_.hands, hands(gives)), move_arms(save_.recoil, gives, state_.random[static_cast<size_t>(s_.player)]);
  const float now = seconds(), touch = static_cast<float>(info_.touches.at(motion_.clip).frame) / 30.0f, last_step = std::fmax(0.0f, body_.now.went_on);
  const int32_t part = timing().part();
  times_touch();
  if (action_.kind == static_cast<int32_t>(SaveKind::scoops_out) && touch - last_step * 5.0f > now) action_.parts.let_through(part_bit(part));
  if (now > (s_.match.touch_frame == s_.match.frame ? 0.0f : last_step) + touch || save_.hurries) {
    save_.step = 3;
    action_.parts = {};
    if (s_.match.touch_player == s_.player && action_.kind != static_cast<int32_t>(SaveKind::blocks)) {
      if (!save_.late_block || one_of(part, {14, 18})) save_.arms_pass = true, action_.parts.let_through(BallParts::kArms);
      if (motion_.clip == 1568) action_.parts.let_through(part_bit(7));
    }
    if (!holds_ball()) save_.may_hold = false;
    if (action_.kind == static_cast<int32_t>(SaveKind::deflects) && reach >= 4 && save_.wanted.height <= 6 && !one_of(motion_.clip, {1683, 1684, 1503, 1506})) save_.long_dive = true;
    follow_through();
  }
  if (!holds_ball() && new_touch() && s_.match.touch_frame > save_.began && s_.match.touch_kind == kPlayedAsShot) action_.parts = {};
  if (leaves_ball() && static_cast<float>(info_.jumps.at(motion_.clip).from) / 30.0f > now) stops(next);
}

void SaveFrame::play(std::optional<int32_t>& next) {
  switch (save_.step) {
    case 1: first_step(next); break;
    case 2: movement(next); break;
    case 3:
      after_touch(next);
      if (asked_.clip) action_.parts = {};   // the clip that he gets up with has no touch
      else times_touch();
      lets_own_touch_pass();
      break;
    case 4: up_with_ball(next); break;
    default: lies(next); break;
  }
  finish(next);
}

void SaveFrame::finish(std::optional<int32_t>& next) {
  if (!next) asked_.bends = next_bends(save_.recoil, motion_.clip);
  if (asked_.clip) motion_.clip = action_.caught.clip = asked_.clip->clip, motion_.mirrored = asked_.clip->mirrored, motion_.play_speed = asked_.clip->speed;
  else if (asked_.clip_speed) motion_.play_speed = *asked_.clip_speed;
  if (next) asked_.ends_action(), asked_.hands = HandsOrder{};
  else asked_.hands = lead_hands(save_.hands, hands(recoil()));
  move_body(body_, motion_, asked_, false, performer_);
}

SaveInTime SaveFrame::timing() const {
  const MoveMatch& match = s_.match;
  return {.info = info_, .kind = static_cast<SaveKind>(action_.kind), .clip = motion_.clip, .mirrored = motion_.mirrored, .late_block = save_.late_block != 0, .seconds = seconds(),
          .step = std::fmax(0.0f, body_.now.went_on), .rate = rate_, .frame = match.frame, .began = save_.began, .until = save_.until, .touched = save_.touched,
          .touch = {.own = match.touch_player == s_.player, .frame = match.touch_frame, .kind = match.touch_kind}};
}

// 0x1406EDCE0: a part of him that is to play the ball meets it, or the ball is near enough to the place that the clip has for it.
PlayerFrame SaveFrame::meets_ball() {
  if (action_.parts.takes == 0 || (state_.held_ball.held && state_.held_ball.player != s_.player)) return {};
  const Vec3 ball = s_.ball.point(1).position;
  const BallBody him{body_, performer_, true, state_.finer_body[static_cast<size_t>(s_.player)] > 0};
  const uint32_t met = parts_met(him, action_.parts, state_.ball_body, ball, rate_);
  const SaveInTime now = timing();
  int32_t part = std::countr_zero(met);
  if (met == 0) {
    if (on_pitch(s_.ball.holder) && s_.ball.holder != s_.player) return {};
    part = now.part();
    const auto joint = joint_of(body_.shown, part, performer_);
    if (!joint || !near_enough(now, *joint, ball)) return {};
  }
  if (save_.may_hold && one_of(part, {14, 18})) catches_ball();
  else plays_ball_away(met == 0);
  return {.touches = true};
}

void SaveFrame::catches_ball() {
  const uint8_t hand = info_.holds.at(motion_.clip).part;
  action_.caught.hand = (motion_.mirrored ? anim::mirrored_part(hand) : hand) == 14 ? 14 : 18;
  state_.control = {.owner = s_.player, .touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = kCaught};
}

// `drawn`: the ball comes to the part without having hit it.
void SaveFrame::plays_ball_away(bool drawn) {
  const Vec3 ball = s_.ball.point(1).position;
  const MoveNeighbour& seen = s_.players[static_cast<size_t>(s_.player)];
  const float line = s_.match.pitch.goal.line;
  const int32_t part = timing().part();
  const PartAtBall surface = part_at_ball({body_, performer_, true}, part, ball);
  SaveKickSituation k{.animation = setting_.animation, .ball = s_.ball, .world = setting_.world, .pitch = s_.match.pitch, .kind = static_cast<SaveKind>(action_.kind), .clip = motion_.clip,
                      .mirrored = motion_.mirrored, .part = part, .clip_seconds = seconds(), .wanted = save_.wanted, .drawn = drawn, .size = size_, .ability_34 = traits_.keeping.ability_34,
                      .ability_35 = traits_.keeping.ability_35, .place = motion_.position, .step = motion_.position - motion_.position_before, .facing = motion_.facing,
                      .palms = {palm_of(body_.shown, true, performer_), palm_of(body_.shown, false, performer_)}, .seen_place = seen.position, .expected_step = seen.expected_step(rate_),
                      .seen_facing = seen.facing, .looks_at = s_.ball.point(0).position, .to_own_goal = direction(seen.position, {-s_.attack_side * line, 0.0f, 0.0f}),
                      .to_other_goal = direction(seen.position, {s_.attack_side * line, 0.0f, 0.0f}), .opponent_squared = kNobodyNear, .body_normal = surface.normal, .body_velocity = surface.step, .rate = rate_};
  if (const int32_t first = nearest_opponents_to_ball(s_).front(); on_pitch(first)) k.opponent_squared = level_squared(s_.players[static_cast<size_t>(first)].position, s_.ball.point(0).position);
  size_t others = 0;
  for (const MoveOpponent& o : s_.opponents)
    if (on_pitch(o.player) && std::ranges::find(s_.match.goalkeepers, o.player) == s_.match.goalkeepers.end()) k.others[others++] = {true, s_.players[static_cast<size_t>(o.player)].position};
  KickRecord kick = save_kick(k);
  kick.touches = true, kick.contested = drawn, kick.action = action_.kind;
  kick.contact.body_normal = surface.normal, kick.contact.body_velocity = surface.step;
  kick = as_given(kick, solve_kick(kick, {s_.ball, setting_.ball, setting_.world, traits_.height / 100.0f}));
  state_.kicks[static_cast<size_t>(s_.player)] = kick;
  state_.control = {.owner = kNoPlayer, .touch_player = s_.player, .touch_frame = s_.match.frame + 1, .touch_kind = kick.kind};
  draw_next_foot(traits_.with_ball.weak_foot_use, traits_.with_ball.left_footed, state_.random[static_cast<size_t>(s_.player)]);
}

// 0x1406EF340: the ball stays where his hand has it.
// shortcut: the movements with which he kicks it out of his hands or throws it (1718, 1720, 1727, 1731, 1735) have it elsewhere; add them with those.
void carry_ball(MatchState& state, int player, const PlayerTraits& traits, const anim::AnimationData& animation, float rate) {
  const PlayerBody& body = state.bodies[static_cast<size_t>(player)];
  const CaughtBall& caught = state.actions[static_cast<size_t>(player)].caught;
  if (caught.hand == 0) {
    if (state.held_ball.player == player) state.held_ball = {};
    return;
  }
  int32_t hand = caught.hand;
  Vec3 spot = hand == 18 ? Vec3{0.10039222f, -0.00043896f, -0.11666356f} : Vec3{0.10039335f, -0.00044028f, 0.11666183f};
  if (const auto holds = animation.info.holds.of(caught.clip); !holds.empty()) {
    const anim::Hold& hold = holds.front();
    hand = caught.mirrored ? anim::mirrored_part(hold.part) : hold.part;
    spot = traits.size() * 0.01f * Vec3{hold.offset.x, hold.offset.y, caught.mirrored ? -hold.offset.z : hold.offset.z};
  }
  const Performer performer = traits.performer(animation, rate);
  const auto now = joint_of(body.shown, hand, performer), before = joint_of(body.shown_before, hand, performer);
  if (!now) return;
  const anim::Rotation turn = anim::after(now->turned, anim::inverse(before->turned));   // since the last frame
  state.held_ball = {.player = player, .held = true, .place = {now->with(spot), {turn.x, turn.y, turn.z, turn.w}}};
}

}  // namespace pes::match
