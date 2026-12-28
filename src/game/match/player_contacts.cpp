#include "match/player_contacts.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/body_height.h"
#include "match/player_frame_kick.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_tackle.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kStaggers = 16, kFalls = 17, kDodges = 21, kTrunkPart = 7, kNoLimb = 19;
constexpr int32_t kNoPart = 20;           // of a blow that did not push him
constexpr float kFreeDepth = 0.46f;       // bodies this deep in each other come apart at once
constexpr float kPushSpeed = 10.0f;       // km/h, else

}  // namespace

bool near_ground(const PlayerMovement& motion, const PlayerBody& body, float size) {
  const float belly = motion.position.y + body.stance.belly.y, head = motion.position.y + body.stance.head.y;
  const float low = kBodyHeights[1] * size, knee = kBodyHeights[2] * size;
  return (knee >= belly && knee >= head) || low >= belly || low >= head;
}

Vec3 PlayerContacts::joint(size_t player, const Vec3& in_body) const {
  const PlayerMovement& motion = state_.motion[player];
  return motion.position + math::turned(in_body, motion.facing);
}

int32_t PlayerContacts::frame(size_t player) const {
  return frames_played(state_.bodies[player], state_.motion[player].clip, {setting_.animation, traits_[player].runner.body, match_.rate});
}

Collider PlayerContacts::collider(size_t player) const {
  const PlayerMovement& motion = state_.motion[player];
  const PlayerAction& action = state_.actions[player];
  const ContactMemory& contact = state_.contacts[player];
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, match_.rate); };
  Collider c{.action = action.kind, .action_before = action.before, .clip = motion.clip, .frame = frame(player)};
  const anim::MotionInfo& info = setting_.animation.info;
  if (const auto touches = info.touches.of(motion.clip); !touches.empty()) {
    const anim::Touch& next = touches[std::min(static_cast<size_t>(action.touch), touches.size() - 1)];   // the last one stays when it is over
    c.last_touch = frame_of(touches.back().frame), c.touch = frame_of(next.frame);
    c.limb = motion.mirrored ? anim::mirrored_part(next.part) : next.part;
  } else {
    c.limb = kNoLimb;
  }
  if (const auto danger = info.dangers.of(motion.clip); !danger.empty()) c.reaches = c.frame >= frame_of(danger.front().from) && c.frame <= frame_of(danger.front().to);
  c.lunges = action.since_tackle < frames_of(12, match_.rate), c.held = action.since_ball_action < frames_of(12, match_.rate);
  if (action.kind == kTackles) c.phase = action.tackle.kind, c.let_go = action.tackle.missed != 0, c.reaches_to = action.tackle.aim;
  if (slides(action.kind)) {
    c.let_go = action.slide.missed != 0, c.reaches_to = action.slide.aim;
    if (action.slide.step == 4) c.reaches = c.frame < frames_of(6, match_.rate);   // 0x140789D00
  }
  if (const auto jumps = info.jumps.of(motion.clip); !jumps.empty()) c.jumps_from = frame_of(jumps.front().from), c.lands = frame_of(jumps.front().to);
  if (action.kind == kStaggers || action.kind == kFalls) c.brought_down_by = action.stagger.by[action.kind == kFalls];
  c.strength = traits_[player].with_ball.physical;
  c.still_mixing = crossfades(state_.bodies[player], {setting_.animation, traits_[player].runner.body, match_.rate});
  c.owns_ball = state_.control.owner == static_cast<int32_t>(player);
  c.facing = motion.facing, c.place = motion.position, c.run = step(player);
  c.speed = kmh_from(level(motion.position, motion.position_before), match_.rate);
  c.head = motion.position.y + state_.bodies[player].stance.head.y;
  if (contact.pushed) c.run = c.run - Vec3{contact.shift.x, 0, contact.shift.z};
  return c;
}

Collision PlayerContacts::collision(size_t player) const {
  const ContactMemory& contact = state_.contacts[player];
  Collision met{.other = contact.other, .own_part = kTrunkPart, .other_part = kTrunkPart, .depth = contact.depth, .place = contact.place, .pushed = contact.pushed != 0};
  if (met.pushed) met.shift = contact.shift, met.bent.fill(length(contact.shift));
  if (on_pitch(met.other)) {
    const Vec3 &own = state_.motion[player].position, &other = state_.motion[static_cast<size_t>(met.other)].position;
    met.towards_other = direction(own, other), met.from_other = direction(other, own);
  }
  return met;
}

Reach PlayerContacts::reach(size_t player, size_t other) const {
  const Stance &own = state_.bodies[player].stance, &his = state_.bodies[other].stance;
  const BallPath& ball = state_.ball_path.published;
  // shortcut: whether he goes for the ball is told by his action; for a team steered with little help the original asks a mark of his order (+308), not known here.
  return {.hands = {joint(other, his.left_hand), joint(other, his.right_hand)}, .tackles = state_.actions[other].kind == kTackles, .pulls = reaches(state_.actions[other].arm.use),
          .nimble = (traits_[player].kicking.skills >> 21 & 1) != 0, .since_stagger = state_.actions[player].since_stagger, .own_speed = kmh_from(length(step(player)), match_.rate),
          .foot_3 = joint(player, own.left_foot), .foot_6 = joint(player, own.right_foot), .belly = joint(player, own.belly), .chest = joint(player, own.chest),
          .head = joint(player, own.head), .step = step(player), .ball_next = ball.point(1).position, .ball_later = ball.point(frames_of(8, match_.rate) + 1).position};
}

std::optional<StaggerSituation> PlayerContacts::judge(int player) const {
  const size_t me = static_cast<size_t>(player);
  const PlayerAction& action = state_.actions[me];
  if (match_.phase != 1 || !plays(me) || action.kind == 15 || action.kind == kFalls) return {};
  const Collider own = collider(me);
  const Collision met = collision(me);
  const float rate = match_.rate, size = traits_[me].runner.body;
  const Stance& stance = state_.bodies[me].stance;
  Upset upset;
  if (on_pitch(met.other) && notices_collision(collider(static_cast<size_t>(met.other)), met, team_of(met.other) == team_of(player))) {
    ColliderPose pose{.foot_3 = joint(me, stance.left_foot).y, .foot_6 = joint(me, stance.right_foot).y, .head = own.head, .pelvis = joint(me, stance.pelvis).y,
                      .foot_3_ahead = stance.left_foot.z, .foot_6_ahead = stance.right_foot.z, .size = size};
    for (size_t i = 0; i < pose.standing.size(); ++i) pose.standing[i] = kBodyHeights[i] * size;
    const int32_t hard = collision_result(own, collider(static_cast<size_t>(met.other)), met, pose, setting_.contacts, rate);
    upset = {hard == 0 ? Upset::Kind::kNone : hard < 3 ? Upset::Kind::kStagger : Upset::Kind::kFall, hard, met.other};
  } else if (state_.contacts[me].balance < 0 && on_pitch(met.other)) {
    upset = {Upset::Kind::kStagger, static_cast<int32_t>(Upset::Cause::kPull), met.other};
  }
  if (upset.kind == Upset::Kind::kNone) {
    size_t nearest = kPlayers;
    for (size_t p = 0; p < kPlayers; ++p)
      if (plays(p) && team_of(static_cast<int32_t>(p)) != team_of(player) &&
          (nearest == kPlayers || level_squared(own.place, state_.motion[p].position) < level_squared(own.place, state_.motion[nearest].position))) nearest = p;
    if (nearest == kPlayers) return {};
    upset = reached_by(own, collider(nearest), reach(me, nearest), rate);
    upset.by = static_cast<int32_t>(nearest);
  }
  if (upset.kind == Upset::Kind::kNone) return {};

  const size_t by = static_cast<size_t>(upset.by);
  const PlayerMovement& his = state_.motion[by];
  const PlayerBody &body = state_.bodies[me], &his_body = state_.bodies[by];
  StaggerSituation s{.own = own, .other = collider(by), .has_other = true, .falls = upset.kind == Upset::Kind::kFall, .cause = upset.cause, .met = met};
  s.met.other = upset.by, s.met.towards_other = direction(own.place, his.position);
  if (!met.pushed) s.met.own_part = kNoPart, s.met.place = {};
  const float soon = rate * 0.04f;
  go(s.from, direction(soon * s.other.run + his.position, soon * own.run + own.place), 1.0f);
  if (met.pushed) s.shift = met.shift;
  s.last_step = step(me), s.earlier_step = mean_step(body, 10);
  s.other_speed = kmh_from(length(step(by)), rate);
  s.other_step = MoveNeighbour{.step = step(by), .facing = his.facing, .kmh = std::max(s.other_speed, MoveNeighbour::kStandingKmh)}.expected_step(rate);
  s.other_head = joint(by, his_body.stance.head);
  s.centre = body.pelvis_before, s.other_centre = his_body.pelvis_before;
  s.foot_3 = joint(me, stance.left_foot), s.foot_6 = joint(me, stance.right_foot), s.head = joint(me, stance.head);
  s.size = size, s.frames_moving = action.frames;
  if (const auto touches = setting_.animation.info.touches.of(own.clip); !touches.empty()) s.clip_touch = anim::match_frames(touches.front().frame, 1.0f, rate);
  s.other_swapped = his.mirrored, s.other_near_ground = near_ground(his, his_body, traits_[by].runner.body);
  s.other_touched = ball_use(state_.actions[by]);
  const int32_t last = action.stagger.by[s.falls];
  s.last_other_duels = on_pitch(last) && state_.actions[static_cast<size_t>(last)].kind == 72;
  s.recovery = traits_[me].balance;
  s.match_frame = match_.frame, s.low = s.head.y <= size * kBodyHeights[5], s.rate = rate;
  return s;
}

// placeholder: who goes for the ball is a decision of his team; until then the nearest one counts.
bool PlayerContacts::nearest_to_ball(size_t player) const {
  const Vec3& ball = state_.ball_path.published.point(0).position;
  const auto far = [&](size_t p) { return level_squared(state_.motion[p].position, ball); };
  for (size_t p = 0; p < kPlayers; ++p)
    if (p != player && plays(p) && team_of(static_cast<int32_t>(p)) == team_of(static_cast<int32_t>(player)) && far(p) < far(player)) return false;
  return true;
}

ContactStance PlayerContacts::stance(const MatchState& state, size_t player) const {
  const PlayerAction& action = state.actions[player];
  const Collider c = PlayerContacts(state, traits_, match_, setting_).collider(player);
  const BallControl& ball = state.control;
  return {.action = action.kind, .frame = c.frame, .last_touch = c.last_touch, .jumps_from = c.jumps_from, .lands = c.lands, .since_tackle = action.since_tackle, .since_ball_touched = match_.frame - ball.touch_frame,
          .play = match_.phase, .touched_last = ball.touch_player == static_cast<int32_t>(player), .only_feint = action.kick.step == KickStep::broken_off, .owns_ball = c.owns_ball,
          .stands_tackle = action.kind == kTackles && action.tackle.kind == 2, .takes_room = reaches(action.arm.use)};
}

BodyInContact PlayerContacts::body(size_t player) const {
  const PlayerAction& action = state_.actions[player];
  const PlayerMovement& motion = state_.motion[player];
  const ContactMemory& contact = state_.contacts[player];
  const bool owns = state_.control.owner == static_cast<int32_t>(player);
  const float kmh = kmh_from(length(step(player)), match_.rate);
  BodyInContact b{.footing = footing_of(stance(state_, player), match_.rate), .team = team_of(static_cast<int32_t>(player)), .strength = traits_[player].with_ball.physical,
                  .frame = frame(player), .in_touch = ball_use(action) != 0, .off_balance = action.kind >= 15 && action.kind <= kFalls, .dodges = action.kind == kDodges && !owns,
                  .gives_no_way = action.kind == 52, .at_ball = owns || nearest_to_ball(player), .owns_ball = owns, .radius = contact.room, .step = step(player)};
  b.expected = MoveNeighbour{.step = b.step, .facing = motion.facing, .kmh = std::max(kmh, MoveNeighbour::kStandingKmh)}.expected_step(match_.rate);
  if (contact.pushed) b.shifted = {contact.shift.x, 0, contact.shift.z};
  return b;
}

void PlayerContacts::push(MatchState& state) const {
  const float rate = match_.rate;
  const bool early = match_.phase == 3 || static_cast<float>(match_.phase_frames) < rate * 5.0f;
  for (size_t me = 0; me < kPlayers; ++me) {
    if (!plays(me)) continue;
    std::array<TrunkContact, kPlayers> contacts;
    size_t met = 0;
    ContactMemory& memory = state.contacts[me];
    float deepest = 0;
    for (size_t p = 0; p < kPlayers; ++p) {
      if (p == me || !plays(p)) continue;
      const std::optional<Overlap> with = overlap(state.bodies[me].capsule, state.bodies[p].capsule);
      if (!with) continue;
      contacts[met++] = {body(p), *with};
      if (with->depth > deepest) deepest = with->depth, memory.other = static_cast<int32_t>(p), memory.depth = deepest, memory.place = with->place, memory.away = with->away;
    }
    memory.pushed = met != 0;
    if (met != 0) {
      const BodyInContact own = body(me);
      Vec3 shift = pushed_by(own, {contacts.data(), met}, early, rate).value_or(Vec3{});
      const bool gives_all_way = std::any_of(contacts.begin(), contacts.begin() + static_cast<std::ptrdiff_t>(met),
                                             [&](const TrunkContact& c) { return c.other.team != own.team && share_of_push(own, c.other, rate) == 1.0f; });
      if (!gives_all_way) {
        const float most = std::max(deepest - kFreeDepth, kPushSpeed * 1000.0f / (rate * 3600.0f));
        shift.x = std::clamp(shift.x, -most, most), shift.z = std::clamp(shift.z, -most, most);
      }
      shift.y = std::max(shift.y, 0.0f);
      memory.shift = shift;
      Vec3& place = state.motion[me].position;
      place.x += shift.x, place.z += shift.z;
    }
    if (const ContactMemory& before = state_.contacts[me]; before.pushed && on_pitch(before.other)) {
      Collider own = collider(me);
      own.action = state.actions[me].kind;
      const size_t other = static_cast<size_t>(before.other);
      memory.balance = next_balance(memory.balance, own, collider(other), collision(me), step(me), step(other), rate);
    } else {
      memory.balance = next_balance(memory.balance, {}, {}, {}, {}, {}, rate);
    }
    memory.room = room_of(stance(state, me), memory.room, rate);
  }
}

}  // namespace pes::match
