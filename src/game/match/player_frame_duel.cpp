#include "match/player_frame_duel.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/clip_times.h"
#include "match/duel_hands.h"
#include "match/pitch_math.h"
#include "match/player_contacts.h"
#include "match/player_frame_stagger.h"
#include "match/player_frame_tackle.h"

namespace pes::match {
namespace {

constexpr int32_t kMoves = 2, kDribbles = 4;
constexpr int32_t kMostFrames = 255, kPushesAside = 3309;
constexpr float kMostBend = 20.0f;                                               // degrees
constexpr int32_t kKickedAhead = 6;                                              // KickRecord::kind and MoveMatch::touch_kind
constexpr float kReachOfFoot = 0.3f;                                             // metres, 0x1406DEB20
constexpr float kMostChange = 2.0f, kMostCorrection = 1.5f, kMostOfBoth = 2.5f;  // km/h in a frame

constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
Vec3 at_most(const Vec3& v, float most) {
  const float size = math::length(v);
  return size < most ? v : most / size * v;
}

}  // namespace

DuelFrame::DuelFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting)
    : state_(state), order_(order), traits_(traits), s_(around), setting_(setting), performer_(traits.performer(setting.animation, around.match.rate)),
      motion_(state.motion[static_cast<size_t>(around.player)]), body_(state.bodies[static_cast<size_t>(around.player)]), action_(state.actions[static_cast<size_t>(around.player)]),
      duel_(action_.duel), situation_{.ball = around.ball, .constants = setting.dueling} {
  for (const MoveOpponent& him : s_.opponents)
    if (on_pitch(him.player) && near_ < opponents_.size()) opponents_[near_++] = body_of(him.player);
  situation_.own = body_of(s_.player);
  if (near_ > 0) situation_.other = opponents_[0];
  situation_.others = std::span<const DuelBody>(opponents_).first(near_);
  situation_.wanted = order_.move.target;
  situation_.owner = on_pitch(s_.match.ball_owner) ? s_.match.ball_owner : 255;
  situation_.last_touch = on_pitch(s_.match.touch_player) ? s_.match.touch_player : 255;
  situation_.hurries = order_.move.speed == 4;
  situation_.since_duel = action_.since_duel;
  situation_.body = traits_.size(), situation_.rate = s_.match.rate;
  situation_.half_length = s_.match.pitch.goal.line, situation_.half_width = s_.match.pitch.half_width, situation_.half_goal = s_.match.pitch.goal.half_width;
}

DuelBody duel_body(const MatchState& state, const MoveSituation& around, const PlayerSetting& setting, int32_t player) {
  const size_t p = static_cast<size_t>(player);
  const PlayerMovement& motion = state.motion[p];
  const PlayerAction& action = state.actions[p];
  const PlayerBody& body = state.bodies[p];
  const ContactMemory& contact = state.contacts[p];
  DuelBody b;
  static_cast<TackleBody&>(b) = tackle_body(state, around, setting, player);
  b.player = player, b.before = action.before, b.duel_step = action.duel.step, b.kind = action.kind == kTackles ? action.tackle.kind : 0;
  b.ball_use = around.players[p].ball_use;
  b.closed_frames = action.duel.held_frames - action.since_duel, b.close_frames = action.duel.held_frames;
  b.physical_contact = setting.builds[p].physical;
  b.mirrored = motion.mirrored;
  const float size = setting.builds[p].size();
  b.falls = staggers_or_falls(action.kind);
  b.chest_up = body.stance.head.y > size && body.stance.belly.y > size * 0.5f;
  b.in_contact = contact.pushed != 0;
  b.body_facing = motion.body_facing, b.pushed_way = direction({}, contact.away);
  b.ball_way = around.kept.from_ball[p], b.ball_distance = around.kept.squared[p];
  b.nearest = nearest_of_team(state, player), b.first_at_ball = state.next_play.first[static_cast<size_t>(team_of(player))] == player;
  b.contact = on_pitch(contact.other) ? contact.other : 255;
  const auto joint = [&](const Vec3& in_body) { return motion.position + math::turned(in_body, motion.facing); };
  b.right_foot = joint(body.stance.right_foot), b.left_foot = joint(body.stance.left_foot), b.hand = joint(body.stance.right_hand), b.other_hand = joint(body.stance.left_hand);
  b.belly = joint(body.stance.belly);
  b.target = action.target;
  return b;
}

bool DuelFrame::on_ground(int32_t player) const { return staggers_or_falls(state_.actions[static_cast<size_t>(player)].kind); }

bool DuelFrame::begins(bool lets_go) const {
  if (near_ == 0 || s_.match.phase != 1 || within(action_.kick.type, 148, 149)) return false;   // 0x14077A150
  int32_t way = 0;
  return may_begin_duel(situation_, lets_go) && first_duel_step(situation_, way) != DuelStep::none;
}

void DuelFrame::start(const DuelMove& move) {
  if (move.step >= DuelStep::shields_still && move.step <= DuelStep::breaks_away) action_.parts.let_through(BallParts::kLegs);
  motion_.clip = move.clip, motion_.mirrored = move.mirrored, motion_.play_speed = move.play_speed, action_.touch = 0;
  asked_.clip = ClipStart{.clip = move.clip, .mirrored = move.mirrored, .fade = move.fade, .speed = move.play_speed};
}

void DuelFrame::begin() {
  const DuelMove move = begin_duel(situation_, order_.move.target, setting_.animation, state_.random[static_cast<size_t>(s_.player)]);
  duel_ = {.step = static_cast<int32_t>(move.step)};
  if (move.clip >= 0) start(move);
  move_body(body_, motion_, asked_, false, performer_);
}

// 0x140780E10: the step of the clip, bent towards the place, takes the place of his own; what it may differ from his last one is limited. In the frame in which
// another clip begins it is still the one before that moves him, already on the side of the new one.
Vec3 DuelFrame::lead(const Vec3& place, const std::optional<DuelMove>& starts) {
  PlayerBody trial = body_;
  if (starts) trial.now.mirrored = starts->mirrored;
  const float a_kmh = per_frame(1.0f, s_.match.rate);
  Vec3 own = math::turned(step_of_clip(trial, performer_), motion_.facing);
  own = math::turned(own, std::clamp(math::turn(direction({}, own), direction(motion_.position, place)), -kMostBend, kMostBend));
  Vec3 last = motion_.position - motion_.position_before;
  last.y = 0;
  const Vec3 change = at_most(own - last, kMostChange * a_kmh);
  Vec3 rest = place - (motion_.position + last + change);
  rest.y = 0;
  asked_.step = last + at_most(at_most(rest, kMostCorrection * a_kmh) + change, kMostOfBoth * a_kmh);
  return *asked_.step;
}

void DuelFrame::break_away() {
  Vec3 own = motion_.position - motion_.position_before;
  own.y = 0;
  const Breakaway away = breakaway(setting_.animation, motion_.clip, motion_.mirrored, {motion_.position, motion_.facing, own, traits_.size(), s_.match.rate}, s_.ball);
  asked_.glide = away.glide, asked_.spin = away.spin, action_.dribble.asked_way = away.way;
  ++duel_.touches;
}

bool DuelFrame::reaches_ball() const {
  const HeldBall& held = state_.held_ball;
  if (held.held && held.player != s_.player) return false;
  const float before = motion_.facing - setting_.animation.info.touches.at(motion_.clip).body_angle * (motion_.mirrored ? -1.0f : 1.0f);
  // shortcut: the original measures from the foot as it is, this from where the clip has it; matters when the clip still fades in at the touch.
  const Vec3 there = motion_.position + math::turned(ball_from_body(setting_.animation, motion_.clip, motion_.mirrored, 0, traits_.size()), before);
  return math::length(there - s_.ball.point(1).position) < kReachOfFoot;
}

void DuelFrame::touch_ball(PlayerFrame& out) {
  KickRecord kick;
  kick.kind = kKickedAhead, kick.action = kDuel, kick.method = KickMethod::Given;
  kick.given_velocity = breakaway_touch(action_.dribble.asked_way, motion_.position, s_.ball.point(1).position, situation_.own.target, s_.match.rate);
  kick = as_given(kick, solve_kick(kick, {s_.ball, setting_.ball, setting_.world, traits_.height / 100.0f}));
  kick.touches = true;
  state_.kicks[static_cast<size_t>(s_.player)] = kick;
  keep_ball(state_, s_, traits_, kKickedAhead);
  out.touches = true;
}

// His hands on the opponent he leans on. In the other steps they go on with what they do until they cannot.
void DuelFrame::hold_him() {
  const bool leans = within(duel_.step, 1, 2) || within(duel_.step, 7, 8);
  if (leans) duel_.holds = situation_.other.player, duel_.hands = {true, true};
  if (!on_pitch(duel_.holds) || (duel_.hands[0] == 0 && duel_.hands[1] == 0)) return;
  const auto trunk = [&](int32_t player) {
    const PlayerMovement& his = state_.motion[static_cast<size_t>(player)];
    const Stance& stance = state_.bodies[static_cast<size_t>(player)].stance;
    return HoldingTrunk{his.position + math::turned(stance.belly, his.facing), his.position + math::turned(stance.head, his.facing), his.body_facing};
  };
  HoldSituation s{.own = trunk(s_.player), .other = trunk(duel_.holds), .step = mean_step(body_, 1), .rate = s_.match.rate};
  const auto joints = anim::joints_of(body_.shown.pose, performer_.skeleton());
  for (const bool left : {true, false}) {
    HoldSituation::Hand& hand = s.hands[left ? 0 : 1];
    const anim::Point& collar = joints[left ? anim::kLeftCollar : anim::kRightCollar].at;
    hand.holds = duel_.hands[left ? 0 : 1] != 0;
    hand.collar = motion_.position + math::turned(performer_.body * Vec3{collar.x, collar.y, collar.z}, motion_.facing);
    hand.now = left ? situation_.own.other_hand : situation_.own.hand, hand.led = leans ? hand.now : body_.hands[left ? 0 : 1].target;
  }
  const auto led = hold_opponent(s);
  asked_.hands = HandsOrder{.fade = kHandComesAndGoes, .weights = {1.0f, 1.0f}};
  for (size_t i = 0; i < led.size(); ++i) {
    duel_.hands[i] = asked_.hands->leads[i] = led[i].has_value();
    if (led[i]) asked_.hands->targets[i] = *led[i];
  }
}

PlayerFrame DuelFrame::play(std::optional<int32_t>& next) {
  PlayerFrame out;
  DuelNow now{.touches = duel_.touches, .since_touch = s_.match.frame - s_.match.touch_frame, .touch_kind = s_.match.touch_kind, .reaction = state_.reactions.published[static_cast<size_t>(s_.player)], .play_speed = motion_.play_speed, .in_play = s_.match.phase == 1};
  for (size_t i = near_; i-- > 0;)
    if (!on_ground(opponents_[i].player)) now.standing = opponents_[i];
  if (situation_.own.contact != 255) now.touched = body_of(situation_.own.contact);
  const Led led = [&](const Vec3& place, const std::optional<DuelMove>& starts) { return lead(place, starts); };
  const bool touches = duel_.step == static_cast<int32_t>(DuelStep::breaks_away) &&
                       comes_past(anim::match_frames(setting_.animation.info.touches.at(motion_.clip).frame, 1.0f, s_.match.rate), seconds_played(body_, motion_.clip, performer_), motion_.play_speed, s_.match.rate);
  const DuelOutcome done = run_duel(situation_, now, setting_.animation, state_.random[static_cast<size_t>(s_.player)], led);
  duel_.touches += done.missed;
  if (done.over) {
    asked_ = {}, asked_.ends_action(), asked_.hands = HandsOrder{.fade = kHandComesAndGoes};
    action_.speed_class = end();
    next = s_.match.ball_owner == s_.player ? kDribbles : kMoves;
    move_body(body_, motion_, asked_, false, performer_);   // the clip goes on for this frame
    return out;
  }
  if (done.starts) {
    start(*done.starts), duel_.step = static_cast<int32_t>(done.starts->step);
    if (done.starts->step == DuelStep::breaks_away) break_away();
  }
  asked_.facing = done.facing;
  if (duel_.step == static_cast<int32_t>(DuelStep::shields_still) || duel_.step == static_cast<int32_t>(DuelStep::shields)) {   // he is where he wants to be
    const float near = situation_.own.work == 52 ? 0.25f : 1.0f;
    if (level_squared(situation_.own.place + situation_.own.step, situation_.wanted) <= near) action_.parts = {};
  }
  if (within(duel_.step, 11, 13) && situation_.own.in_contact && now.touched.player <= 21 && !still_on_the_way(situation_.own, situation_.own.target) && still_on_the_way(now.touched, now.touched.target))
    duel_.held_frames = std::min(duel_.held_frames + 1, kMostFrames);
  if (within(duel_.step, 7, 9)) duel_.leant_frames = situation_.other.player <= 21 && on_ground(situation_.other.player) ? 0 : std::min(duel_.leant_frames + 1, kMostFrames);
  hold_him();
  move_body(body_, motion_, asked_, false, performer_);
  if (touches && reaches_ball()) touch_ball(out);
  return out;
}

int32_t DuelFrame::end() const { return motion_.clip == kPushesAside ? 2 : duel_.step == 2 || duel_.step == 8 ? 3 : speed_class_ahead(motion_, s_.match.rate); }

}  // namespace pes::match
