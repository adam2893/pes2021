#include "match/body_parts.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/pitch_math.h"
#include "match/player_contacts.h"
#include "match/player_move_rules.h"
#include "math/crt_math.h"

namespace pes::match {
namespace {
constexpr int kNeighbours = 4;          // so many players have a plain body for the ball. That it has to be nearer than 3.85 m needs no rule: no ball gets there in a frame
constexpr int kMostFiner = 3;
constexpr float kFinerWithin = 1.7f, kTeamMatesApart = 1.5625f;  // metres; the second one is added to the square
constexpr float kLater = 0.08f;         // seconds: how far ahead the distances are taken
constexpr float kComes = 0.1f, kGoes = 0.075f;  // how much of the finer body, each frame

struct BoneRod {
  uint8_t part;
  uint8_t bone;
  float radius, half;                  // metres
  Vec3 middle;                         // from the bone
  anim::Rotation turned;
};

// The plain body; the same for a tall and a short player. The original's list begins with the last number, too, until some parts have been off for a while.
constexpr std::array<BoneRod, 11> kPlain = {{
    {16, 17, 0.055f, 0.145f, {-0.143f, -0.0071f, -0.0202f}, {0, 0, -0.7071f, 0.7071f}},
    {12, 13, 0.055f, 0.145f, {0.143f, -0.0071f, -0.0202f}, {0, 0, 0.7071f, 0.7071f}},
    {10, 11, 0.095f, 0.075f, {0, 0.0499f, 0.0181f}, {}},
    {8, 9, 0.16f, 0.1f, {0, 0.1173f, 0.0391f}, {}},
    {7, 8, 0.16f, 0.115f, {0, -0.0311f, 0.0533f}, {}},
    {6, 7, 0.0475f, 0.075f, {-0.0095f, -0.0514f, 0.0855f}, {-0.6725f, -0.0072f, 0.0051f, 0.7401f}},
    {5, 6, 0.06f, 0.1625f, {-0.0177f, -0.2407f, -0.041f}, {0.026f, 0.0033f, 0, 0.9997f}},
    {4, 5, 0.095f, 0.195f, {0.0091f, -0.2127f, 0.0305f}, {0, 0.003f, 0, 1}},
    {3, 4, 0.0475f, 0.075f, {0.0095f, -0.0513f, 0.0854f}, {-0.6723f, -0.0023f, -0.0022f, 0.7403f}},
    {2, 3, 0.06f, 0.1625f, {0.0178f, -0.2406f, -0.041f}, {0.0263f, -0.0033f, 0, 0.9997f}},
    {1, 2, 0.095f, 0.195f, {-0.0091f, -0.2126f, 0.0305f}, {0, -0.003f, 0, 1}},
}};

// With a goalkeeper's forearms and hands. The rod of a forearm reaches to his fingers.
constexpr std::array<BoneRod, kPlain.size() + 4> kKeeper = [] {
  std::array<BoneRod, kPlain.size() + 4> all{{
      {18, 19, 0.05f, 0.04f, {-0.0484f, -0.0021f, -0.0048f}, {0.0462f, -0.0462f, 0.7056f, -0.7056f}},
      {17, 18, 0.04f, 0.185f, {-0.1889f, -0.0021f, 0.0237f}, {0.0432f, -0.0432f, 0.7058f, -0.7058f}},
      {14, 15, 0.05f, 0.04f, {0.0485f, -0.0021f, -0.0048f}, {-0.0462f, -0.0462f, 0.7056f, 0.7056f}},
      {13, 14, 0.04f, 0.185f, {0.1889f, -0.0021f, 0.0237f}, {-0.0432f, -0.0432f, 0.7058f, 0.7058f}},
  }};
  std::ranges::copy(kPlain, all.begin() + 4);
  std::ranges::sort(all, std::ranges::greater{}, &BoneRod::part);
  return all;
}();
std::span<const BoneRod> plain_body(bool goalkeeper) { return goalkeeper ? std::span<const BoneRod>(kKeeper) : std::span<const BoneRod>(kPlain); }

// The finer one. Its middles are the same for everybody, too; `half` grows with him.
constexpr std::array<BoneRod, 16> kFiner = {{
    {0, 0, 0.12f, 0.05f, {0, -0.052f, -0.0092f}, {0.0617f, 0.0617f, -0.7044f, 0.7044f}},
    {7, 8, 0.127f, 0.1399f, {0, 0.1311f, 0.0395f}, {0.0295f, -0.7065f, -0.0295f, 0.7065f}},
    {11, 12, 0.075f, 0.0302f, {-0.0246f, -0.0108f, 0}, {0.5f, -0.5f, 0.5f, 0.5f}},
    {12, 13, 0.0635f, 0.1179f, {0.1443f, 0, -0.0139f}, {0.5236f, -0.4752f, 0.4752f, 0.5236f}},
    {13, 14, 0.0508f, 0.1298f, {0.143f, 0, 0.024f}, {0.4569f, -0.5397f, 0.5397f, 0.4569f}},
    {15, 16, 0.075f, 0.0302f, {0.0246f, -0.0108f, 0}, {-0.5f, -0.5f, -0.5f, 0.5f}},
    {16, 17, 0.0635f, 0.1179f, {-0.1443f, 0, -0.0139f}, {-0.4752f, -0.5236f, -0.5236f, 0.4752f}},
    {17, 18, 0.0508f, 0.1298f, {-0.143f, 0, 0.024f}, {-0.5397f, -0.4569f, -0.4569f, 0.5397f}},
    {9, 10, 0.0571f, 0.0103f, {0, 0.054f, 0.0105f}, {-0.7071f, 0, 0.7071f, 0}},
    {10, 11, 0.0952f, 0.0424f, {0, 0.05f, 0}, {-0.7071f, 0, 0.7071f, 0}},
    {1, 2, 0.0952f, 0.1653f, {0, -0.2099f, 0.0176f}, {-0.0295f, -0.7065f, 0.0295f, 0.7065f}},
    {2, 3, 0.0635f, 0.2094f, {0, -0.2197f, -0.023f}, {0.0375f, -0.7061f, -0.0375f, 0.7061f}},
    {3, 4, 0.0635f, 0.0843f, {0, -0.0166f, 0.1175f}, {-0.5f, -0.5f, 0.5f, 0.5f}},
    {4, 5, 0.0952f, 0.1653f, {0, -0.2099f, 0.0176f}, {-0.0295f, -0.7065f, 0.0295f, 0.7065f}},
    {5, 6, 0.0635f, 0.2094f, {0, -0.2197f, -0.023f}, {0.0375f, -0.7061f, -0.0375f, 0.7061f}},
    {6, 7, 0.0635f, 0.0843f, {0, -0.0166f, 0.1175f}, {-0.5f, -0.5f, 0.5f, 0.5f}},
}};
constexpr uint8_t kChestPart = 8;      // of the plain body: it stays beside the finer one
constexpr uint8_t kThrough = 3, kTakes = 1, kFoot = 5, kFootTakes = 6;  // Contact::state

using Joints = std::array<anim::Joint, anim::kBones>;

anim::Rotation yaw(float facing) {
  const float half = facing / kDegrees / 2;
  return {0, math::crt_sin(half), 0, math::crt_cos(half)};
}

BodyPart::Place place_of(const BoneRod& rod, const Joints& joints, const PlayerBody::Shown& shown, float size) {
  const anim::Joint& bone = joints[rod.bone];
  const anim::Point at = anim::turned(bone.turned, {rod.middle.x, rod.middle.y, rod.middle.z});
  const anim::Rotation r = anim::after(yaw(shown.facing), anim::after(bone.turned, rod.turned));
  const float n = 1.0f / std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
  return {shown.at + math::turned(Vec3{size * bone.at.x + at.x, size * bone.at.y + at.y, size * bone.at.z + at.z}, shown.facing), {n * r.x, n * r.y, n * r.z, n * r.w}};
}

bool plays(const MatchState& state, size_t player) { return state.bodies[player].now.clip >= 0; }

float to_ball(const MatchState& state, size_t player) { return level_squared(state.motion[player].position, state.ball.now.position); }

// 0x1FC0400 of 0x1426484F0
bool never_finer(int32_t action) { return (action >= 26 && action <= 54) || action == 65; }

struct InClip {
  int32_t played = 0, touch = 0;       // match frames: he has moved for so long, and his next or last touch of the ball; 0 without one
};
InClip in_clip(const MatchState& state, size_t player, const Cast& cast) {
  const int32_t clip = state.motion[player].clip;
  InClip now{.played = frames_played(state.bodies[player], clip, cast.performer(player))};
  if (const auto touches = cast.animation.info.touches.of(clip); !touches.empty())
    now.touch = anim::match_frames(touches[std::min(static_cast<size_t>(state.actions[player].touch), touches.size() - 1)].frame, 1.0f, cast.rate);
  return now;
}

// A goalkeeper who saves or picks up the ball has the plain body until his hands are nearly there, and again when he gets up with it. 0x140770290
bool out_of_save(MatchState& state, size_t player, const InClip& now, const Cast& cast) {
  constexpr float kHandsApart = 0.4f;
  constexpr size_t kLeftHand = 15, kRightHand = 19;   // bones
  PlayerAction& action = state.actions[player];
  const int32_t clip = state.motion[player].clip, rate = static_cast<int32_t>(cast.rate);
  bool out = false;
  if (action.caught.hand != 0) {
    const auto exits = cast.animation.info.cancels.of(clip);
    const bool short_one = one_of(clip, {1701, 1702, 1704});
    if (now.touch <= 0 && !short_one) return false;
    const int32_t end = short_one ? static_cast<int32_t>(cast.rate * 0.1f + 0.5f)
                                  : anim::match_frames(exits.empty() ? cast.animation.info.ends.at(clip).blend_out : exits.back().frame, 1.0f, cast.rate);
    out = now.played < end;
    if (action.kind == 56) {
      const Joints joints = anim::joints_of(state.bodies[player].shown.pose, cast.performer(player).skeleton());
      const anim::Point& left = joints[kLeftHand].at;
      const anim::Point& right = joints[kRightHand].at;
      if (cast.performer(player).body * math::length(Vec3{left.x - right.x, left.y - right.y, left.z - right.z}) > kHandsApart) action.save.hands_apart = true;
    }
  } else {
    out = action.save.step > 1 && now.played > now.touch - rate / 10;
    if (action.kind == 57 && one_of(clip, {1936, 1937, 1939, 1940, 1944, 1945})) out = out || now.played > now.touch - rate / 8;
  }
  return out && !action.save.hands_apart;
}

}  // namespace

Performer Cast::performer(size_t player) const { return traits[player].performer(animation, rate); }

void share_finer_bodies(MatchState& state, const Cast& cast) {
  constexpr float kAtIt = 0.2f, kStillAtIt = 0.4f;   // seconds: how soon somebody at the ball counts as there, and for how long after his touch
  struct Candidate {
    size_t player = 0;
    bool near = false;                 // somebody
    float order = 0;                   // frames until he can have the ball
  };
  std::array<Vec3, kPlayers> hips;     // where they soon will be
  for (size_t p = 0; p < kPlayers; ++p) {
    if (!plays(state, p)) continue;
    const PlayerBody::Shown& shown = state.bodies[p].shown;
    const anim::Point at = anim::sum(cast.animation.skeleton[0].at, shown.pose.hips);
    const float frames = cast.rate * kLater;
    hips[p] = shown.at + math::turned(cast.performer(p).body * Vec3{at.x, at.y, at.z}, shown.facing) + frames * (state.motion[p].position - state.motion[p].position_before);
  }
  std::array<Candidate, kPlayers> all;
  for (size_t p = 0; p < kPlayers; ++p) {
    // shortcut: of two who are as soon there the one with the lower number comes first; the original's sorting (qsort) may turn them round. Matters when more than three are close to somebody.
    const int32_t action = state.actions[p].kind;
    all[p] = {.player = p, .order = state.plans[p].listed};
    if (!plays(state, p) || never_finer(action)) continue;
    const InClip now = in_clip(state, p, cast);
    if (saves_or_picks_up(action) && !out_of_save(state, p, now, cast)) continue;
    const bool plays_it = at_the_ball(action) && now.touch != 0 && static_cast<float>(now.touch) + cast.rate * kStillAtIt > static_cast<float>(now.played);
    if (plays_it || action == 16 || action == 17) all[p].order = cast.rate * kAtIt;   // also when he staggers or falls
    for (size_t other = 0; other < kPlayers && !all[p].near; ++other)
      all[p].near = other != p && plays(state, other) &&
                    level_squared(hips[p], hips[other]) + (team_of(static_cast<int>(p)) == team_of(static_cast<int>(other)) ? kTeamMatesApart : 0.0f) < kFinerWithin * kFinerWithin;
  }
  std::ranges::stable_sort(all, [](const Candidate& a, const Candidate& b) { return a.near != b.near ? a.near : a.order < b.order; });
  auto free = kMostFiner - std::ranges::count_if(state.finer_body, [](float share) { return share > 0; });
  for (size_t i = 0; i < all.size(); ++i) {
    float& finer = state.finer_body[all[i].player];
    if (!all[i].near || i >= static_cast<size_t>(kMostFiner)) finer = std::max(finer - kGoes, 0.0f);
    else if (finer > 0) finer = std::min(finer + kComes, 1.0f);
    else if (free > 0) finer = 1.0f, --free;
  }
}

void follow_limbs(MatchState& state, const MoveMatch& match, const Cast& cast) {
  constexpr float kFollows = 14.848f, kLeaves = 16.0f;                       // square metres
  constexpr float kTooHigh = 4.5f, kLowEnough = 4.34f, kForKeepers = 0.3f;   // metres: the ball
  if (match.frame % 3 == 2)
    for (size_t p = 0; p < kPlayers; ++p) state.limbs[p].ball_squared = level_squared(state.motion[p].position_before, state.ball.now.position);
  for (size_t p = 0; p < kPlayers; ++p) {
    LimbMotion& limbs = state.limbs[p];
    if (!plays(state, p)) continue;
    if (limbs.followed) {
      const PlayerBody& body = state.bodies[p];
      const Joints joints = anim::joints_of(body.shown.pose, cast.performer(p).skeleton());
      for (size_t i = 0; i < kPlain.size(); ++i) {
        const Vec3 at = place_of(kPlain[i], joints, body.shown, cast.performer(p).body).middle;
        limbs.parts[i] = {.at = at, .step = at - limbs.parts[i].at};
      }
    }
    int nearer = 0;
    for (size_t other = 0; other < kPlayers; ++other) nearer += other != p && plays(state, other) && state.limbs[other].ball_squared < limbs.ball_squared;
    const bool keeper = std::ranges::count(match.goalkeepers, static_cast<int32_t>(p)) > 0;
    const float height = state.ball.now.position.y - (keeper ? kForKeepers : 0.0f), far = limbs.ball_squared;
    if (nearer >= kNeighbours || height >= kTooHigh || (height < kLowEnough && (far == 0 || far >= kLeaves))) limbs.followed = false;
    else if (height < kLowEnough && far < kFollows) limbs.followed = true;
  }
}

Vec3 limb_step(const LimbMotion& limbs, int32_t part) {
  const auto rod = std::ranges::find(kPlain, part, &BoneRod::part);
  return rod == kPlain.end() ? Vec3{} : limbs.parts[static_cast<size_t>(rod - kPlain.begin())].step;
}

Vec3 limb_step_in_touch(const MatchState& state, size_t player, const Performer& performer, int32_t part) {
  const LimbMotion& limbs = state.limbs[player];
  const auto rod = std::ranges::find(kPlain, part, &BoneRod::part);
  if (!limbs.followed || rod == kPlain.end()) return limb_step(limbs, part);
  const PlayerBody::Shown& shown = state.bodies[player].shown;
  return place_of(*rod, anim::joints_of(shown.pose, performer.skeleton()), shown, performer.body).middle - limbs.parts[static_cast<size_t>(rod - kPlain.begin())].at;
}

namespace {
struct RodsWanted {
  bool plain = true, finer = false;
  bool finer_is_new = false;           // since this frame: it has not moved yet
  bool lets_through = false;           // somebody else has the ball in his hands
};

void add_rods(std::vector<BodyPart>& rods, const BallBody& him, const BallParts& parts, const RodsWanted& wanted, int16_t player) {
  const float size = him.performer.body;
  const anim::Skeleton skeleton = him.performer.skeleton();
  const Joints now = anim::joints_of(him.body.shown.pose, skeleton), before = anim::joints_of(him.body.shown_before.pose, skeleton);
  const auto add = [&](const BoneRod& rod, ContactKind kind, uint8_t state_of_part, float half, bool new_here) {
    if (wanted.lets_through || (parts.through >> rod.part & 1) != 0) state_of_part = kThrough;
    BodyPart& r = rods.emplace_back(BodyPart{.kind = kind, .part = rod.part, .state = state_of_part, .player = player, .radius = rod.radius, .half = half});
    r.now = place_of(rod, now, him.body.shown, size);
    r.before = new_here ? r.now : place_of(rod, before, him.body.shown_before, size);
  };
  const std::span<const BoneRod> plain = plain_body(him.goalkeeper);
  if (wanted.plain)
    for (const BoneRod& rod : plain)
      if (!wanted.finer || rod.part == kChestPart) add(rod, ContactKind::Body, parts.takes_with(rod.part) ? kTakes : uint8_t{0}, rod.half, false);
  if (wanted.finer)
    for (const BoneRod& rod : kFiner) {
      const bool foot = rod.part == 3 || rod.part == 6, plain_too = std::ranges::any_of(plain, [&](const BoneRod& other) { return other.part == rod.part; });
      const bool plays_it = plain_too && parts.takes_with(rod.part);
      add(rod, ContactKind::OtherBody, foot ? (plays_it ? kFootTakes : kFoot) : plays_it ? kTakes : uint8_t{0}, rod.part == 0 ? rod.half : size * rod.half, wanted.finer_is_new);
    }
}
}  // namespace

std::vector<BodyPart> rods_at_ball(const MatchState& state, const std::array<float, kPlayers>& finer_before, const Cast& cast, const std::array<int32_t, 2>& goalkeepers, int holder) {
  std::vector<BodyPart> rods;
  for (size_t p = 0; p < kPlayers; ++p) {
    if (!plays(state, p)) continue;
    int nearer = 0;
    for (size_t other = 0; other < kPlayers; ++other) nearer += other != p && plays(state, other) && to_ball(state, other) < to_ball(state, p);
    const RodsWanted wanted{.plain = nearer < kNeighbours, .finer = state.finer_body[p] > 0, .finer_is_new = finer_before[p] <= 0, .lets_through = holder != kNoPlayer && holder != static_cast<int>(p)};
    if (!wanted.plain && !wanted.finer) continue;
    add_rods(rods, {state.bodies[p], cast.performer(p), std::ranges::count(goalkeepers, static_cast<int32_t>(p)) > 0}, state.actions[p].parts, wanted, static_cast<int16_t>(p));
  }
  return rods;
}

// shortcut: whether he has the finer body is told by the last frame, and he counts as one of the four at the ball; both are settled only once everybody has moved.
uint32_t parts_met(const BallBody& him, const BallParts& parts, const Vec3& from, const Vec3& to, float rate) {
  std::vector<BodyPart> rods;
  add_rods(rods, him, parts, {.finer = him.finer}, 0);
  std::erase_if(rods, [](const BodyPart& rod) { return rod.state != kTakes && rod.state != kFootTakes; });
  uint32_t met = 0;
  for (const Contact& contact : find_body_contacts(from, to, rods, rate)) met |= part_bit(contact.part);
  return met;
}

Vec3 BodyJoint::with(const Vec3& spot) const {
  const anim::Point p = anim::turned(turned, {spot.x, spot.y, spot.z});
  return at + Vec3{p.x, p.y, p.z};
}

namespace {
const anim::Rotation* axes_of(int32_t part) {
  // From the axes of the clips' bones to the original's: measured on its joints in recorded saves.
  constexpr float kHalf = 0.70710678f;
  static constexpr anim::Rotation kPelvis{0.5418f, 0.4546f, 0.5416f, 0.4545f}, kShin{0.5256f, -0.4729f, -0.5258f, 0.4729f}, kFootJoint{0.1874f, -0.6818f, -0.1875f, 0.6818f}, kTrunk{-0.4786f, -0.5206f, 0.4784f, 0.5207f}, kHead{-0.5f, -0.5f, 0.5f, 0.5f},
      kLeft{kHalf, 0, 0, kHalf}, kRight{0, kHalf, kHalf, 0};
  switch (part) {
    case 0: return &kPelvis;
    case 2: case 5: return &kShin;
    case 3: case 6: return &kFootJoint;
    case 7: case 8: return &kTrunk;
    case 10: return &kHead;
    case 14: return &kLeft;
    case 18: return &kRight;
    default: return nullptr;
  }
}
}  // namespace

bool has_joint(int32_t part) { return axes_of(part) != nullptr; }

std::optional<BodyJoint> joint_of(const PlayerBody::Shown& shown, int32_t part, const Performer& performer) {
  const anim::Rotation* axes = axes_of(part);
  if (!axes) return {};
  const anim::Joint joint = anim::joints_of(shown.pose, performer.skeleton())[static_cast<size_t>(part) + 1];
  return BodyJoint{shown.at + math::turned(performer.body * Vec3{joint.at.x, joint.at.y, joint.at.z}, shown.facing), anim::after(anim::after(yaw(shown.facing), joint.turned), *axes)};
}

Vec3 palm_of(const PlayerBody::Shown& shown, bool left, const Performer& performer) { return joint_of(shown, left ? 14 : 18, performer)->with({0.2f, 0, left ? 0.05f : -0.05f}); }

std::array<Rod, 2> plain_shins(const PlayerBody::Shown& shown, const Performer& performer) {
  constexpr float kMiddle = 0.24053f, kHalf = 0.1625f, kRadius = 0.075f;   // metres along the bone
  const auto shin = [&](int32_t part, float aside) {
    const BodyJoint knee = *joint_of(shown, part, performer);
    return Rod{knee.with({kMiddle - kHalf, -0.00644f - 0.00368f * kHalf, aside}), knee.with({kMiddle + kHalf, -0.00644f + 0.00368f * kHalf, aside}), kRadius};
  };
  return {shin(2, -0.01f), shin(5, 0.01f)};
}

std::optional<TouchPlace> touch_place(const PlayerBody::Shown& shown, const PlayerMovement& motion, int32_t touch, const Vec3& spot, const Performer& performer) {
  const anim::MotionInfo& info = performer.animation.info;
  if (static_cast<size_t>(touch) >= info.touches.of(motion.clip).size()) return {};
  const int32_t part = limb_at_ball(info, motion, touch);
  if (const auto joint = joint_of(shown, part, performer)) return TouchPlace{joint->with({spot.x, spot.y, motion.mirrored ? -spot.z : spot.z})};
  if (part == 1 || part == 4) return TouchPlace{joint_of(shown, part + 1, performer)->at, false};   // a thigh: his knee. 0x141EB5F00
  return {};
}

Vec3 touch_spot(const anim::MotionInfo& info, int32_t clip, int32_t touch) {
  const anim::Point p = info.touches.at(clip, static_cast<size_t>(touch)).offset;
  return 0.01f * Vec3{p.x, p.y, p.z};
}

bool brings_to_ball(const PlayerBody::Shown& shown, const PlayerMovement& motion, int32_t touch, float share, const Vec3& ball, float within, const Performer& performer) {
  const auto there = touch_place(shown, motion, touch, share * touch_spot(performer.animation.info, motion.clip, touch), performer);
  return there && there->on_joint && math::length(there->at - ball) < within;
}

bool dribble_brings_to_ball(const PlayerBody::Shown& shown, const PlayerMovement& motion, int32_t touch, const Vec3& ball, float within, const Performer& performer) {
  constexpr float kUpwards = 0.5f;   // metres
  const auto there = touch_place(shown, motion, touch, 0.5f * touch_spot(performer.animation.info, motion.clip, touch), performer);
  return there && level(there->at, ball) < within && std::fabs(there->at.y - ball.y) < kUpwards;
}

BallTouch ball_touch(const MatchState& state, const MoveSituation& s, const Performer& performer, bool near_enough) {
  const auto player = static_cast<size_t>(s.player);
  if (state.held_ball.held && state.held_ball.player != s.player) return BallTouch::none;
  const BallParts& parts = state.actions[player].parts;
  if (parts.takes != 0 && parts_met({state.bodies[player], performer, s.goalkeeper, state.finer_body[player] > 0}, parts, state.ball_body, s.ball.point(1).position, s.match.rate) != 0) return BallTouch::hits;
  return near_enough && !(on_pitch(s.ball.holder) && s.ball.holder != s.player) ? BallTouch::drawn : BallTouch::none;
}

PartAtBall part_at_ball(const BallBody& him, int32_t part, const Vec3& ball) {
  PartAtBall out;
  float length = 0.15f;
  const PlayerBody::Shown &shown = him.body.shown, &last = him.body.shown_before;
  const std::span<const BoneRod> rods = plain_body(him.goalkeeper);
  if (const auto rod = std::ranges::find(rods, static_cast<uint8_t>(part), &BoneRod::part); rod != rods.end()) {
    const anim::Skeleton skeleton = him.performer.skeleton();
    out.step = place_of(*rod, anim::joints_of(shown.pose, skeleton), shown, him.performer.body).middle - place_of(*rod, anim::joints_of(last.pose, skeleton), last, him.performer.body).middle;
    length = 2.0f * rod->half;
  }
  if (const auto joint = joint_of(shown, part, him.performer)) {
    const Vec3 end = joint->with({length, 0, 0}), along = end - joint->at, to = ball - joint->at;
    const float share = (to.x * along.x + to.y * along.y + to.z * along.z) / (along.x * along.x + along.y * along.y + along.z * along.z);
    out.normal = math::unit(share > 0.0f ? share < 1.0f ? to - share * along : ball - end : to);
  } else {
    out.normal = math::unit(shown.at + math::turned(him.body.stance.belly, shown.facing) - ball);   // the other way round, as the original has it
  }
  return out;
}

Limbs limbs_of(const PlayerBody& body) {
  // Belly and chest: x along the bone, y to his back; the feet in the axes of their own bones. Measured on the original's poses.
  constexpr anim::Rotation kBellyAxes{-0.4782f, -0.5196f, 0.4796f, 0.5208f}, kLeftFootAxes{-0.1874f, 0.6841f, 0.1879f, -0.6794f}, kRightFootAxes{0.1877f, -0.6819f, -0.1875f, 0.6817f};
  const anim::Pose& pose = body.shown.pose;
  const auto chain = [&](std::initializer_list<size_t> bones, const anim::Rotation& axes) {
    anim::Rotation r = yaw(body.shown.facing);
    for (const size_t bone : bones) r = anim::after(r, pose.turns[bone]);
    r = anim::after(r, axes);
    return Quaternion{r.x, r.y, r.z, r.w};
  };
  return {.part3 = chain({0, 1, 2, 3, 4}, kLeftFootAxes), .part6 = chain({0, 1, 5, 6, 7}, kRightFootAxes), .part7 = chain({0, 8}, kBellyAxes), .part8 = chain({0, 8, 9}, kBellyAxes)};
}

Hips hips_of(const PlayerBody& body, const Performer& performer) {
  constexpr anim::Rotation kAxes{0.5417f, 0.4545f, 0.5417f, 0.4545f};  // x up the trunk, y to the front; measured on the original's poses, too
  const anim::Joint pelvis = anim::joints_of(body.shown.pose, performer.skeleton())[anim::kPelvis];
  const anim::Rotation r = anim::after(anim::after(yaw(body.shown.facing), pelvis.turned), kAxes);
  return {body.shown.at + math::turned(performer.body * Vec3{pelvis.at.x, pelvis.at.y, pelvis.at.z}, body.shown.facing), {r.x, r.y, r.z, r.w}, performer.body};
}

}  // namespace pes::match
