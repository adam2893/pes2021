#include "match/player_contacts.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/body_height.h"
#include "match/gait.h"
#include "match/player_frame_kick.h"
#include "match/player_frame_slide.h"
#include "match/player_frame_stagger.h"
#include "match/player_frame_tackle.h"
#include "match/player_move_rules.h"
#include "match/surprise_choice.h"

namespace pes::match {
namespace {

constexpr int32_t kStaggers = 16, kFalls = 17, kDodges = 21;
constexpr int32_t kNoPart = 20;           // of a blow that did not push him
constexpr float kFreeDepth = 0.46f;       // bodies this deep in each other come apart at once
constexpr float kPushSpeed = 10.0f;       // km/h, else
constexpr float kLegRadius = 0.0635f;     // metres, of shins and feet
constexpr float kNoPush = 0.000001f;     // square metres in a frame
constexpr float kLegsMeet = 1.7f, kTeamMatesApart = 1.5625f;  // metres between two places, and square metres more for one of his own; 0x140463DB0, 0x140463E80

bool legs_meet(const MatchState& state, size_t a, size_t b) {
  const bool same = team_of(static_cast<int32_t>(a)) == team_of(static_cast<int32_t>(b));
  return level_squared(state.motion[a].position, state.motion[b].position) + (same ? kTeamMatesApart : 0) < kLegsMeet * kLegsMeet;
}

}  // namespace

bool near_ground(const PlayerMovement& motion, const PlayerBody& body, float size) {
  const float belly = motion.position.y + body.stance.belly.y, head = motion.position.y + body.stance.head.y;
  const float low = kBodyHeights[1] * size, knee = kBodyHeights[2] * size;
  return (knee >= belly && knee >= head) || low >= belly || low >= head;
}

bool is_in_the_air(const anim::MotionInfo& info, const PlayerMovement& motion, const PlayerAction& action, int32_t frame, float rate) {
  constexpr int32_t kStyle = 9;   // Dodge::style, the only one in which the clip counts
  const int32_t kind = action.by_table ? kTableDribble : action.kind;
  if (kind == 0 || (kind >= 2 && kind <= 3) || kind == 5 || kind == 6 || slides(kind) || kind == 73 || kind == 74 || (kind >= 87 && kind <= 89)) return false;
  if (kind == kDodges && action.dodge.style != kStyle) return false;
  if (staggers_or_falls(kind)) return action.stagger.place == 2 || action.stagger.place == 3;
  const auto jumps = info.jumps.of(motion.clip);
  return !jumps.empty() && anim::match_frames(jumps.front().from, 1.0f, rate) <= frame && frame <= anim::match_frames(jumps.front().to, 1.0f, rate);
}

int32_t limb_at_ball(const anim::MotionInfo& info, const PlayerMovement& motion, int32_t touch) {
  const auto touches = info.touches.of(motion.clip);
  if (touches.empty()) return kNoLimb;
  const int32_t part = touches[std::min(static_cast<size_t>(touch), touches.size() - 1)].part;
  return motion.mirrored ? anim::mirrored_part(part) : part;
}

int32_t limb_with_ball(const anim::MotionInfo& info, const PlayerMovement& motion) {
  const int32_t part = limb_at_ball(info, motion, 0);
  return part != kNoLimb ? part : motion.mirrored ? anim::mirrored_part(1) : 1;
}

bool reaches_out(const anim::MotionInfo& info, const PlayerMovement& motion, const PlayerAction& action, int32_t frame, float rate) {
  if (slides(action.kind) && action.slide.step == 4) return frame < frames_of(6, rate);   // 0x140789D00
  const auto danger = info.dangers.of(motion.clip);
  return !danger.empty() && frame >= anim::match_frames(danger.front().from, 1.0f, rate) && frame <= anim::match_frames(danger.front().to, 1.0f, rate);
}

Vec3 PlayerContacts::joint(size_t player, const Vec3& in_body) const {
  const PlayerMovement& motion = state_.motion[player];
  return motion.position + math::turned(in_body, motion.facing);
}

int32_t PlayerContacts::frame(size_t player) const {
  return frames_played(state_.bodies[player], state_.motion[player].clip, traits_[player].performer(setting_.animation, match_.rate));
}

Collider PlayerContacts::collider(size_t player) const {
  const PlayerMovement& motion = state_.motion[player];
  const PlayerAction& action = state_.actions[player];
  const ContactMemory& contact = state_.contacts[player];
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, match_.rate); };
  Collider c{.action = action.kind, .action_before = action.before, .clip = motion.clip, .frame = frame(player), .work = action.task, .in_air = state_.bodies[player].lift.frame > 0};
  const anim::MotionInfo& info = setting_.animation.info;
  if (const auto touches = info.touches.of(motion.clip); !touches.empty()) {
    const anim::Touch& next = touches[std::min(static_cast<size_t>(action.touch), touches.size() - 1)];   // the last one stays when it is over
    c.last_touch = frame_of(touches.back().frame), c.touch = frame_of(next.frame);
  }
  c.limb = limb_at_ball(info, motion, action.touch), c.reaches = reaches_out(info, motion, action, c.frame, match_.rate);
  c.lunges = action.since_tackle < frames_of(12, match_.rate), c.held = action.since_ball_action < frames_of(12, match_.rate);
  if (action.kind == kTackles) c.phase = action.tackle.kind, c.let_go = action.tackle.missed != 0, c.reaches_to = action.tackle.aim;
  if (slides(action.kind)) c.let_go = action.slide.missed != 0, c.reaches_to = action.slide.aim;
  if (const auto jumps = info.jumps.of(motion.clip); !jumps.empty()) c.jumps_from = frame_of(jumps.front().from), c.lands = frame_of(jumps.front().to);
  if (action.kind == kSurprise) c.duel_form = action.surprise.kind;   // the two share their place in the original's record
  if (action.kind == kDuel) c.duel_frames = action.duel.leant_frames;
  if (action.kind == kStaggers || action.kind == kFalls) c.brought_down_by = action.stagger.by[action.kind == kFalls];
  c.strength = traits_[player].with_ball.physical;
  c.still_mixing = crossfades(state_.bodies[player], traits_[player].performer(setting_.animation, match_.rate));
  c.owns_ball = state_.control.owner == static_cast<int32_t>(player);
  c.keeper = std::ranges::count(match_.goalkeepers, static_cast<int32_t>(player)) > 0;
  c.facing = motion.facing, c.place = motion.position, c.run = expected_step(step(player), motion.facing, gait_of(state_, player, setting_.animation, match_.rate), match_.rate);
  c.speed = kmh_from(level(motion.position, motion.position_before), match_.rate);
  c.head = motion.position.y + state_.bodies[player].stance.head.y;
  if (contact.pushed) c.run = c.run - contact.shift;
  return c;
}

Collision PlayerContacts::collision(size_t player) const {
  const ContactMemory& contact = state_.contacts[player];
  Collision met{.other = contact.other, .own_part = contact.part, .other_part = contact.other_part, .shin_3 = (contact.legs & 2) != 0, .shin_6 = (contact.legs & 4) != 0,
                .depth = contact.depth, .place = contact.place, .touched = (contact.legs & 1) != 0, .pushed = contact.pushed != 0};
  if (met.pushed) {
    const Vec3& s = contact.shift;
    const float over_pitch = std::sqrt(s.x * s.x + s.z * s.z);
    met.shift = s, met.bent = {std::fabs(s.y), over_pitch, over_pitch, over_pitch};   // the hips: what of the push they did not follow, he stays on the ground
  }
  if (on_pitch(met.other)) {
    const Vec3 &own = state_.motion[player].position, &other = state_.motion[static_cast<size_t>(met.other)].position;
    met.towards_other = direction(own, other), met.from_other = direction(other, own);
    met.finer = state_.finer_body[player] >= 1.0f && state_.finer_body[static_cast<size_t>(met.other)] > 0;
  }
  return met;
}

Reach PlayerContacts::reach(size_t player, size_t other) const {
  const Stance &own = state_.bodies[player].stance, &his = state_.bodies[other].stance;
  const BallPath& ball = state_.ball_path.published;
  // On a side that a user plays it is the tackle or slide of the one he steers, who has a mark for it (0x14092D735 sets it, 0x140A58830), and nobody else's.
  const int32_t does = state_.actions[other].kind;
  const bool tackles = match_.user_plays(other / 11) ? traits_[other].help.by_user && (does == kTackles || slides(does)) : does == kTackles;
  return {.hands = {joint(other, his.left_hand), joint(other, his.right_hand)}, .tackles = tackles, .pulls = reaches(state_.actions[other].arm.use),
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
  const float rate = match_.rate, size = traits_[me].size();
  const Stance& stance = state_.bodies[me].stance;
  Upset upset;
  bool by_ball = false;
  const BallReport& ball = state_.ball_report.published;
  if (on_pitch(met.other) && notices_collision(collider(static_cast<size_t>(met.other)), met, team_of(met.other) == team_of(player))) {
    ColliderPose pose{.foot_3 = joint(me, stance.left_foot).y, .foot_6 = joint(me, stance.right_foot).y, .head = own.head, .pelvis = joint(me, stance.pelvis).y,
                      .foot_3_ahead = stance.left_foot.z, .foot_6_ahead = stance.right_foot.z, .size = size};
    for (size_t i = 0; i < pose.standing.size(); ++i) pose.standing[i] = kBodyHeights[i] * size;
    const int32_t hard = collision_result(own, collider(static_cast<size_t>(met.other)), met, pose, setting_.contacts, rate);
    upset = {hard == 0 ? Upset::Kind::kNone : hard < 3 ? Upset::Kind::kStagger : Upset::Kind::kFall, hard, met.other};
  } else if (ball.touched_body && ball.body_player == player && staggers_from_ball(own, {.part = ball.body_detail, .velocity = ball.last_velocity, .at_hips = ball.at_hips, .ball_use = ball_use(action)})) {
    by_ball = true;
    upset = {Upset::Kind::kStagger, 1, kNoPlayer};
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

  const PlayerBody& body = state_.bodies[me];
  StaggerSituation s{.own = own, .has_other = !by_ball, .falls = upset.kind == Upset::Kind::kFall, .cause = upset.cause, .met = met};
  s.met.other = upset.by;
  if (met.pushed) s.shift = met.shift;
  s.last_step = step(me), s.earlier_step = mean_step(body, 10), s.centre = body.pelvis_before;
  s.foot_3 = joint(me, stance.left_foot), s.foot_6 = joint(me, stance.right_foot), s.head = joint(me, stance.head);
  s.size = size, s.frames_moving = action.frames;
  if (const auto touches = setting_.animation.info.touches.of(own.clip); !touches.empty()) s.clip_touch = anim::match_frames(touches.front().frame, 1.0f, rate);
  if (by_ball) {
    const BallPath& path = state_.ball_path.published;
    s.met.own_part = ball.body_detail;
    go(s.from, direction(path.point(0).position, own.place), 1.0f);
    s.ball_part = ball.body_detail, s.ball_way = math::direction_degrees(ball.last_velocity), s.ball_at_hips = ball.at_hips;
    s.ball_near = length(path.point(1).position - s.head) < 0.4f;
  } else {
    const size_t by = static_cast<size_t>(upset.by);
    const PlayerMovement& his = state_.motion[by];
    const PlayerBody& his_body = state_.bodies[by];
    s.other = collider(by), s.met.towards_other = direction(own.place, his.position);
    if (!met.pushed) s.met.own_part = kNoPart;
    const float soon = rate * 0.04f;
    go(s.from, direction(soon * s.other.run + his.position, soon * own.run + own.place), 1.0f);
    s.other_speed = kmh_from(length(step(by)), rate);
    s.other_step = expected_step(step(by), his.facing, gait_of(state_, by, setting_.animation, rate), rate);
    s.other_head = joint(by, his_body.stance.head), s.other_centre = his_body.pelvis_before;
    s.other_swapped = his.mirrored, s.other_marked = state_.actions[by].kind == kBlock && (his.clip == 86 || his.clip == 87), s.other_near_ground = near_ground(his, his_body, traits_[by].size());
    s.other_touched = ball_use(state_.actions[by]);
  }
  const int32_t last = action.stagger.by[s.falls];
  s.last_other_duels = on_pitch(last) && state_.actions[static_cast<size_t>(last)].kind == 72;
  s.recovery = traits_[me].balance;
  s.match_frame = match_.frame, s.low = s.head.y <= size * kBodyHeights[5], s.rate = rate;
  return s;
}

namespace {
// He does not hold his ground: surprised, or in some of the dodges.
bool wrestles(const PlayerAction& action) { return action.kind == kSurprise || (action.kind == kDodges && action.dodge.style >= 5 && action.dodge.style <= 10); }
}  // namespace

ContactStance PlayerContacts::stance(const MatchState& state, size_t player) const {
  const PlayerAction& action = state.actions[player];
  const Collider c = PlayerContacts(state, traits_, match_, setting_).collider(player);
  const BallControl& ball = state.control;
  // As everybody sees them at the beginning of the frame.
  const PlayerAction& seen = state_.actions[player];
  const ContactMemory& before = state_.contacts[player];
  const Vec3& at = state.motion[player].position;
  return {.action = action.kind, .frame = c.frame, .last_touch = c.last_touch, .jumps_from = c.jumps_from, .lands = c.lands, .since_tackle = action.since_tackle, .since_ball_touched = match_.frame - ball.touch_frame, .work = seen.task,
          .play = match_.phase, .touched_last = ball.touch_player == static_cast<int32_t>(player), .only_feint = action.kick.step == KickStep::broken_off, .owns_ball = c.owns_ball, .in_the_air = action.in_the_air != 0, .keeper = c.keeper,
          .behind_own_line = attack_sign(static_cast<int32_t>(player)) * at.x < -match_.pitch.goal.line && std::fabs(at.z) < match_.pitch.goal_area_half_width,
          .wrestles = wrestles(seen), .wrestled_with = before.pushed != 0 && on_pitch(before.other) && wrestles(state_.actions[static_cast<size_t>(before.other)]),
          .stands_tackle = action.kind == kTackles && action.tackle.kind == 2, .takes_room = reaches(action.arm.use), .finer_body = state_.finer_body[player] >= 1.0f,
          .guards = guards(state.motion[player].memory.run_set)};
}

BodyInContact PlayerContacts::body(size_t player) const {
  const PlayerAction& action = state_.actions[player];
  const PlayerMovement& motion = state_.motion[player];
  const ContactMemory& contact = state_.contacts[player];
  const bool owns = state_.control.owner == static_cast<int32_t>(player);
  BodyInContact b{.footing = footing_of(stance(state_, player), match_.rate), .team = team_of(static_cast<int32_t>(player)), .strength = traits_[player].with_ball.physical,
                  .frame = frame(player), .in_touch = ball_use(action) != 0, .off_balance = action.kind >= 15 && action.kind <= kFalls, .dodges = action.kind == kDodges && !owns,
                  .gives_no_way = action.kind == 52, .at_ball = owns || state_.next_play.first[static_cast<size_t>(team_of(static_cast<int32_t>(player)))] == static_cast<int32_t>(player), .owns_ball = owns, .radius = contact.room, .step = step(player)};
  b.expected = expected_step(b.step, motion.facing, gait_of(state_, player, setting_.animation, match_.rate), match_.rate);
  if (contact.pushed) b.shifted = {contact.shift.x, 0, contact.shift.z};
  return b;
}

// What others meet of his legs. The finer body: shins and feet (2 and 3 left, 5 and 6 right) at the end of the last frame, before he was pushed. The plain one: only
// shins, where they are now.
std::vector<PlayerContacts::Limb> PlayerContacts::legs(const MatchState& state, size_t player) const {
  if (state_.finer_body[player] <= 0) {
    const std::array<Rod, 2> shins = plain_shins(state.bodies[player].shown, traits_[player].performer(setting_.animation, match_.rate));
    return {{2, shins[0]}, {5, shins[1]}};
  }
  constexpr float kFromKnee = 0.0346f, kToAnkle = 0.9785f;  // how far a shin reaches from knee to ankle
  const Stance& s = state_.bodies[player].stance;
  const ContactMemory& contact = state_.contacts[player];
  const Vec3 pushed = contact.pushed ? Vec3{contact.shift.x, 0, contact.shift.z} : Vec3{};
  const auto line = [&](const Vec3& from, const Vec3& to) { return Rod{joint(player, from) - pushed, joint(player, to) - pushed, kLegRadius}; };
  const auto shin = [&](const Vec3& knee, const Vec3& ankle) { return line(knee + kFromKnee * (ankle - knee), knee + kToAnkle * (ankle - knee)); };
  return {{2, shin(s.left_knee, s.left_foot)}, {3, line(s.left_heel, s.left_toes)}, {5, shin(s.right_knee, s.right_foot)}, {6, line(s.right_heel, s.right_toes)}};
}

// Whatever of the others touches him, in the original's order.
ContactRecord PlayerContacts::meet(const MatchState& state, size_t me, std::span<const TrunkContact> trunks) const {
  ContactRecord record(collider(me).reaches);
  const Rod own_trunk = rod(state.bodies[me].capsule);
  for (const TrunkContact& c : trunks) {
    const size_t p = static_cast<size_t>(c.player);
    record.on_trunk({c.player, kTrunkPart, kTrunkPart, c.with, collider(p).reaches, slides(state_.actions[p].kind)});
  }
  std::array<bool, kPlayers> near{};
  std::array<std::vector<Limb>, kPlayers> leg;
  const bool plain = state_.finer_body[me] <= 0;
  const auto touch = [&](size_t p, int32_t own_part, int32_t part, const Rod& own, const Rod& his) -> std::optional<BodyTouch> {
    const std::optional<Overlap> with = overlap(own, his);
    if (!with) return {};
    return BodyTouch{static_cast<int32_t>(p), own_part, part, *with, collider(p).reaches, slides(state_.actions[p].kind), plain && state_.finer_body[p] <= 0};
  };
  for (size_t p = 0; p < kPlayers; ++p) {
    near[p] = p != me && plays(p) && legs_meet(state, me, p);
    if (!near[p]) continue;
    leg[p] = legs(state, p);
    for (const Limb& his : leg[p])
      if (const auto met = touch(p, kTrunkPart, his.part, own_trunk, his.rod)) record.on_trunk(*met);
  }
  const std::vector<Limb> own = legs(state, me);
  // Pairs of legs from the last to the first, by those of the one with the lower number and then the other's; the trunks after them.
  for (size_t p = kPlayers; p-- > 0;)
    for (size_t pair = near[p] ? own.size() * leg[p].size() : 0; pair-- > 0;) {
      const size_t inner = me < p ? leg[p].size() : own.size(), lower = pair / inner, higher = pair % inner;
      const Limb &mine = own[me < p ? lower : higher], &his = leg[p][me < p ? higher : lower];
      if (const auto met = touch(p, mine.part, his.part, mine.rod, his.rod)) record.on_leg(*met);
    }
  for (size_t p = kPlayers; p-- > 0;)
    for (size_t limb = near[p] ? own.size() : 0; limb-- > 0;)
      if (const auto met = touch(p, own[limb].part, kTrunkPart, own[limb].rod, rod(state.bodies[p].capsule))) record.on_leg(*met);
  return record;
}

std::vector<BodyPart> PlayerContacts::rods(MatchState& state, int holder) const {
  const Cast cast{traits_, setting_.animation, match_.rate};
  share_finer_bodies(state, cast);
  follow_limbs(state, match_, cast);
  return rods_at_ball(state, state_.finer_body, cast, match_.goalkeepers, holder);
}

// `state`: he has moved, but not been pushed yet or only by others; his contact is still that of the frame before.
Vec3 PlayerContacts::set_back_by_contact(const MatchState& state, size_t me) const {
  if (state_.finer_body[me] <= 0) return {};   // 0x141EB54F0: his plain body does not know it
  const PlayerMovement& motion = state.motion[me];
  const PlayerBody& now = state.bodies[me];
  const ContactMemory& before = state.contacts[me];
  const Collider him = PlayerContacts(state, traits_, match_, setting_).collider(me);
  const bool plays_ball = (him.action >= 8 && him.action <= 13) || him.action == 18 || him.action == kDodges;
  RunIntoSomebody own{.action = him.action, .frame = him.frame, .touch = plays_ball ? him.touch : 0, .footing = footing_of(stance(state, me), match_.rate), .size = traits_[me].size()};
  own.pelvis_before = now.pelvis_before, own.pelvis = motion.position + math::turned(now.stance.pelvis, motion.facing);
  if (before.pushed) own.share = share_of_push(body(me), body(static_cast<size_t>(before.other)), match_.rate);
  return set_back(own, match_.rate);
}

void PlayerContacts::push(MatchState& state) const {
  const float rate = match_.rate;
  const bool early = match_.phase == 3 || static_cast<float>(match_.phase_frames) < rate * 5.0f;
  for (size_t me = 0; me < kPlayers; ++me) {
    if (!plays(me)) continue;
    std::array<TrunkContact, kPlayers> contacts;
    size_t trunks = 0;
    ContactMemory& memory = state.contacts[me];
    const Vec3 carried = memory.carried;
    for (size_t p = 0; p < kPlayers; ++p) {
      if (p == me || !plays(p)) continue;
      if (const std::optional<Overlap> with = overlap(rod(state.bodies[me].capsule), rod(state.bodies[p].capsule))) contacts[trunks++] = {body(p), *with, static_cast<int32_t>(p)};
    }
    const BodyInContact own = trunks != 0 ? body(me) : BodyInContact{};
    std::array<TrunkContact, kPlayers> pushes = contacts;
    for (size_t i = 0; i < trunks; ++i) pushes[i].with.away = way_of_push(own, contacts[i], early);
    ContactMemory met = meet(state, me, {pushes.data(), trunks}).met();
    Vec3 pushed;
    if (trunks != 0) {
      Vec3 shift = pushed_by(own, {contacts.data(), trunks}, early, rate).value_or(Vec3{});
      const bool gives_all_way = std::any_of(contacts.begin(), contacts.begin() + static_cast<std::ptrdiff_t>(trunks),
                                             [&](const TrunkContact& c) { return c.other.team != own.team && share_of_push(own, c.other, rate) == 1.0f; });
      if (!gives_all_way) {
        const float most = std::max(met.depth - kFreeDepth, kPushSpeed * 1000.0f / (rate * 3600.0f));
        shift.x = std::clamp(shift.x, -most, most), shift.z = std::clamp(shift.z, -most, most);
      }
      shift.y = std::max(shift.y, 0.0f);
      met.shift = shift, pushed = {shift.x, 0, shift.z};
    }
    if (met.other != kNoPlayer) {
      state.bodies[me].set_back = set_back_by_contact(state, me);   // before he is pushed
      met.frame = match_.frame, met.pushed = 1, met.room = memory.room, met.balance = memory.balance;
      memory = met;
    } else {
      memory.pushed = 0;   // the rest stays until he meets the next one
    }
    state.motion[me].position = state.motion[me].position + pushed;
    const Vec3 shift = memory.pushed != 0 ? memory.shift : Vec3{};
    memory.carried = square(shift.x) + square(shift.z) < kNoPush ? Vec3{} : carried + shift;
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
