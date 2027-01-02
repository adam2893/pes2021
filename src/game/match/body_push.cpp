#include "match/body_push.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/kick_motion.h"
#include "match/player_move_rules.h"
#include "math/crt_math.h"

namespace pes::match {
namespace {

constexpr float kComputed = -1.0f;
// Share by footing: row his own, column the other's. 0x142648900.
constexpr std::array<std::array<float, 7>, 7> kShares{{{kComputed, 1.0f, 0.8f, 0.1f, 1.0f, kComputed, kComputed},
                                                       {0, 0, 0, 0, 0, 0, 0},
                                                       {0.2f, 1.0f, kComputed, 0.1f, 1.0f, 0.2f, 0.2f},
                                                       {0.9f, 1.0f, 0.9f, 1.0f, 1.0f, 0.9f, 0.9f},
                                                       {0, 1.0f, 0, 0, kComputed, kComputed, kComputed},
                                                       {kComputed, 1.0f, 0.8f, 0.1f, kComputed, kComputed, kComputed},
                                                       {kComputed, 1.0f, 0.8f, 0.1f, kComputed, kComputed, kComputed}}};

float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// 0 at 5 km/h, 1 at 13.5.
float hurry(const Vec3& step, float rate) {
  const float kmh = rate * 60.0f * 60.0f / 1000.0f * std::sqrt(step.z * step.z + step.x * step.x);
  if (!(kmh > 5.0f)) return 0;
  return kmh >= 13.5f ? 1.0f : (kmh - 5.0f) / 8.5f;
}

float strength_of(const BodyInContact& b) {
  float s = static_cast<float>(b.strength);
  s += b.dodges ? -20.0f : b.off_balance ? -15.0f : 0.0f;
  return b.footing == Footing::in_the_air ? s + -15.0f : s;
}

// How deep two trunks may be in each other before one pushes.
float room_between(const BodyInContact& own, const BodyInContact& other) {
  return own.team == other.team ? 0.0f : (kTrunkRadius - other.radius) + (kTrunkRadius - own.radius);
}

// From the way of the push to another way, -180 to 180.
float turn_to(const Vec3& push, float way) { return math::turn(math::direction_degrees(push), way); }
float against(const Vec3& run) { return wrapped_sum(math::direction_degrees(run), 180.0f); }

// Nearly from the front, seen from the two runs together: a little aside.
Vec3 turned_for_owner(const Vec3& push, const BodyInContact& own, const BodyInContact& other) {
  const float to = turn_to(push, against(own.expected - other.expected)), by = std::fabs(to);
  if (!(by < 90.0f)) return push;
  const float aside = (1.0f - (1.0f - by / 90.0f) * 0.5f) * by - by;
  return math::turned(push, math::wrapped_degrees(to < 0 ? -1.0f * aside : aside));
}

// Straight against his own run, or else along with the other's.
Vec3 turned_early(const Vec3& push, const BodyInContact& own, const BodyInContact& other) {
  float to = turn_to(push, against(own.expected - own.shifted));
  if (std::fabs(to) > 90.0f) to = turn_to(push, math::direction_degrees(other.expected));
  const float by = std::fabs(to);
  if (!(by < 90.0f)) return push;
  return math::turned(push, math::wrapped_degrees((by <= 45.0f ? 1.0f : (by - 90.0f) / (45.0f - 90.0f)) * to));
}

}  // namespace

Trunk trunk_at(const anim::Joint& belly, float size, const Vec3& place, float facing) {
  // The capsule on its joint. 0x1437F1D00, metres.
  constexpr anim::Point kOffset{0.11207391738891602f, -0.004964900016784668f, 0};
  constexpr anim::Rotation kTurned{-0.4695180058479309f, -0.5287280082702637f, -0.4695180058479309f, 0.5287280082702637f};
  const anim::Point at = anim::turned(belly.turned, kOffset);
  const float half = facing / kDegrees / 2;
  return {place + math::turned({size * belly.at.x + at.x, size * belly.at.y + at.y, size * belly.at.z + at.z}, facing), anim::after({0, math::crt_sin(half), 0, math::crt_cos(half)}, anim::after(belly.turned, kTurned))};
}

Rod rod(const Trunk& trunk) {
  const anim::Point p = anim::turned(trunk.turned, {0, kTrunkLength / 2, 0});
  const Vec3 half{p.x, p.y, p.z};
  return {trunk.middle - half, trunk.middle + half, kTrunkRadius};
}

std::optional<Overlap> overlap(const Rod& own, const Rod& other) {
  const Vec3 a = 0.5f * (own.to - own.from), b = 0.5f * (other.to - other.from), middle = 0.5f * (own.from + own.to), between = middle - 0.5f * (other.from + other.to);
  const float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), am = dot(a, between), bm = dot(b, between);
  const auto within = [](float v) { return std::clamp(v, -1.0f, 1.0f); };
  // Nearest points of the two lines, in halves of their length from the middle.
  const float apart = aa * bb - ab * ab;
  float s = apart > 1e-9f ? within((ab * bm - bb * am) / apart) : 0.0f;
  const float t = within((ab * s + bm) / bb);
  s = within((ab * t - am) / aa);
  const Vec3 way = plus(plus(between, s, a), -t, b);
  const float distance = std::sqrt(dot(way, way)), depth = own.radius + other.radius - distance;
  if (depth <= 0 || distance == 0) return {};
  const Vec3 nearest = plus(middle, s, a);
  return Overlap{depth, scaled(way, 1 / distance), plus(nearest, -0.5f, way)};
}

Footing footing_of(const ContactStance& s, float rate) {
  const bool before_touch = s.frame < s.last_touch;
  if ((s.play == 3 && s.keeper) || s.scripted || in(s.action, 26, 54) || s.action == 65 || s.action == 90 || s.action == 92) return Footing::immovable;
  if (before_touch && (in(s.action, 56, 61) || s.action == 69)) return Footing::immovable;
  if (s.keeper && s.behind_own_line) return Footing::keeper_in_goal;
  if (before_touch && (in(s.action, 4, 10) || s.action == 18)) {
    if (in(s.action, 8, 10) && s.only_feint) return Footing::usual;
    return s.touched_last || s.since_ball_touched > s.last_touch ? Footing::plays_ball : Footing::usual;
  }
  if (s.in_the_air) return s.owns_ball ? Footing::usual : Footing::in_the_air;
  if (in(s.action, 11, 13) || in(s.action, 56, 61) || s.action == 69 || s.since_tackle < frames_of(12, rate)) return Footing::tackles;
  return Footing::usual;
}

float room_of(const ContactStance& s, float before, float rate) {
  const auto room = [&] {
    if (s.action == 72) return 0.14999999f;  // as the original has it
    if (in(s.action, 26, 54) || s.action == 65 || in(s.action, 73, 76) || in(s.action, 79, 89)) return kTrunkRadius;
    if (s.wrestles || s.wrestled_with) return 0.3f;
    if (s.in_the_air) return 0.175f;
    if (s.work == 1 || s.work == 30 || s.work == 37 || s.work == 63 || s.takes_room) return 0.3f;
    if (s.action == 13) return s.stands_tackle ? 0.215f : 0.195f;
    if (s.action == 16 || s.action == 17) return 0.275f;
    if (s.action == 7 && s.jumps_from >= 0 && s.frame >= s.jumps_from && s.frame <= s.lands) return 0.195f;
    if (s.action != 0 && s.action != 2 && s.action != 3) return 0.225f;
    return !s.finer_body ? 0.25f : s.guards ? 0.275f : 0.375f;
  }();
  return before < room ? before + std::min(room - before, 0.48f / rate) : room;
}

// The original has one more rule, for one player close behind the other; its two conditions exclude each other, so it never counts.
float share_of_push(const BodyInContact& own, const BodyInContact& other, float rate) {
  const float fixed = kShares[static_cast<size_t>(own.footing)][static_cast<size_t>(other.footing)];
  if (fixed >= 0) return own.footing == Footing::immovable && other.footing == Footing::immovable && other.gives_no_way ? 1.0f : fixed;
  const bool mates = own.team == other.team;
  if (mates && own.footing == Footing::in_the_air && other.footing == Footing::usual) return 0;
  if (mates && own.footing == Footing::usual && other.footing == Footing::in_the_air) return 1;
  if (own.footing == Footing::plays_ball && other.footing == Footing::plays_ball) {
    const auto done = [&](const BodyInContact& b) { return !b.in_touch && b.frame >= 4 * static_cast<int32_t>(rate) / 10; };
    if (done(own) != done(other)) return done(own) ? 0.0f : 1.0f;
  }
  const float mine = strength_of(own), theirs = strength_of(other);
  if (!mates && (own.at_ball || other.at_ball)) return theirs / (theirs + mine);
  const float better = std::max(-30.0f, std::min(mine - theirs, 30.0f)) / 30.0f;
  const float slower = hurry(other.step - other.shifted, rate) - hurry(own.step - own.shifted, rate);
  return 0.5f - slower * 0.35f - (1.0f - std::fabs(slower) * 0.5f) * 0.3f * better;
}

Vec3 way_of_push(const BodyInContact& own, const TrunkContact& contact, bool early) {
  const Vec3& away = contact.with.away;
  if (own.team == contact.other.team || !(contact.with.depth > room_between(own, contact.other))) return away;
  if (own.owns_ball || contact.other.owns_ball) return turned_for_owner(away, own, contact.other);
  return early ? turned_early(away, own, contact.other) : away;
}

std::optional<Vec3> pushed_by(const BodyInContact& own, std::span<const TrunkContact> contacts, bool early, float rate) {
  Vec3 sum{};
  int32_t count = 0;
  for (const TrunkContact& contact : contacts) {
    const float room = room_between(own, contact.other);
    if (contact.with.depth <= room) continue;
    const Vec3 way = way_of_push(own, contact, early);
    const float by = contact.with.depth - room, share = share_of_push(own, contact.other, rate);
    sum = {sum.x + way.x * by * share, sum.y + way.y * by * share, sum.z + way.z * by * share};
    ++count;
  }
  if (count == 0) return {};
  const float n = static_cast<float>(count);
  return Vec3{sum.x / n, sum.y / n, sum.z / n};
}

Vec3 set_back(const RunIntoSomebody& own, float rate) {
  const Vec3 &from = own.pelvis_before, &to = own.pelvis, way = to - from;
  const bool touch_to_come = own.frame < own.touch;
  if ((in(own.action, 56, 61) || own.action == 69) && own.frame <= own.touch) return {};
  // shortcut: at a lower speed the original also sets him back if a limb of his was touched in the frame before without its counting as a contact; that is not known here.
  const float went = std::sqrt(way.y * way.y + way.x * way.x + way.z * way.z), level_way = std::sqrt(way.z * way.z + way.x * way.x);   // metres in a frame
  if (!own.share && went < 0.1f) return {};
  float part = 0.5f;
  if (own.share) part = in(own.action, 4, 7) || touch_to_come || went <= 0.1f ? 0.0f : std::min((went < 0.2f ? (went - 0.1f) / 0.1f * 2.0f : 2.0f) * *own.share, 1.0f);
  if (own.footing == Footing::plays_ball && went > 0.2f) part = std::max(part, (level_way <= 0.2f ? 0.0f : level_way < 0.5f ? (level_way - 0.2f) / 0.3f : 1.0f) * 0.25f);
  Vec3 back{to.x * (1.0f - part) + from.x * part - to.x, 0, to.z * (1.0f - part) + from.z * part - to.z};
  const float far = std::sqrt(back.x * back.x + back.z * back.z);
  if (rate * 60.0f * 60.0f / 1000.0f * far >= 10.0f) back = 10000.0f / (rate * 3600.0f) / far * back;
  return !own.share && square(own.size * 0.025f) > back.x * back.x + back.z * back.z ? Vec3{} : back;
}

}  // namespace pes::match
