#include "match/keeper_kicks.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_math.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kLongFlight = 3, kOutOfHands = 16;      // KickRecord::kind
constexpr int32_t kLowPunt = 1, kHighPunt = 3;            // styles of a punt
constexpr int32_t kThroughThrow = 66;                     // KickScene::aim_kind of a throw into the way of a mate
constexpr int32_t kRightFoot = 6;                         // Contact::part

// Seen from the ball, which he still holds: the wanted place, brought in front of him.
struct HandAim {
  Vec3 ball, place;
  float asked = 0, way = 0;   // degrees
  float metres = 0;

  void at(float far) { place = ball, go(place, way, far); }
};
HandAim aim_from_hands(const KickScene& s, float most_aside) {
  HandAim aim{.ball = s.error.kick.speed.path.point(0).position, .place = s.command.wish.note.aim};
  aim.metres = level(aim.ball, aim.place), aim.asked = aim.way = direction(aim.ball, aim.place);
  const float facing = s.pitch.players[static_cast<size_t>(s.player)].facing;
  if (angle(aim.asked, facing) > most_aside) aim.way = math::wrapped_degrees((math::turn(facing, aim.asked) >= 0.0f ? most_aside : -most_aside) + facing), aim.at(aim.metres);
  return aim;
}

// The nearest player of a side between so many metres from a place, in a sector. As in the original, one who takes no part counts too, except among the mates on the way.
int32_t nearest_in_sector(const PitchView& pitch, int32_t team, const Vec3& from, float way, float width, float least, float most, bool who_plays = false) {
  int32_t nearest = kNoPlayer;
  float best = most * most;
  for (int32_t p = 11 * team, last = p + 11; p < last; ++p) {
    const PitchPlayer& him = pitch.players[static_cast<size_t>(p)];
    const float far = level_squared(from, him.position);
    if ((him.takes_part || !who_plays) && far > least * least && far < best && angle(direction(from, him.position), way) <= width * 0.5f) nearest = p, best = far;
  }
  return nearest;
}

// Whether a ball that comes down early, and goes on along the ground, gets there: 0x140A4FEA0, 0x140A4E720 and 0x140A4F160. `to_mate`: the metres to the receiver, if he is closer than the aim.
struct LowWay {
  const Vec3& from;               // where his mates and those in the wider sector are seen from
  float to_mate = 0, metres = 0;
  float opponents_from = 0;       // metres: closer ones do not count in the narrow sector
};
bool low_way_is_free(const KickScene& s, const HandAim& aim, const LowWay& v, bool mates_beside) {
  constexpr float kNarrow = 30.0f, kWide = 50.0f;
  const int32_t own = team_of(s.player), other = 1 - own;
  if (on_pitch(nearest_in_sector(s.pitch, own, v.from, aim.way, kNarrow, v.metres * 0.6f, v.to_mate * 0.9f, true))) return false;
  if (on_pitch(nearest_in_sector(s.pitch, other, s.pitch.players[static_cast<size_t>(s.player)].position, aim.way, kNarrow, v.opponents_from, v.to_mate * 1.05f))) return false;
  int32_t there = nearest_in_sector(s.pitch, other, v.from, aim.asked, kWide, 0.0f, v.metres);
  if (!on_pitch(there) && mates_beside) there = nearest_in_sector(s.pitch, own, v.from, aim.asked, 8.0f, 0.0f, 5.0f);
  return !on_pitch(there) || there == s.command.wish.receiver;
}

float to_receiver(const KickScene& s, const HandAim& aim) {
  const int32_t receiver = s.command.wish.receiver;
  return on_pitch(receiver) ? std::min(aim.metres, level(aim.ball, s.pitch.players[static_cast<size_t>(receiver)].position)) : aim.metres;
}

}  // namespace

KickRecord punt(const KickScene& s) {
  KickRecord r = s.command.wish;
  HandAim aim = aim_from_hands(s, 30.0f);
  const int32_t style = s.from_hands.style;
  float peak = 12.0f, least_peak = 5.0f, far = 60.0f, lowest = 1.2f;
  r.lob_least_speed = 30.0f, r.roll = -4.0f, r.side_spin = 0.0f;
  if (style == kLowPunt) {
    peak = 5.0f, least_peak = 1.0f, r.lob_least_speed = 40.0f, r.roll = -2.0f;
    if (low_way_is_free(s, aim, {.from = aim.ball, .to_mate = to_receiver(s, aim), .metres = aim.metres}, false)) {
      r.note.second = aim.place, aim.metres *= 0.7f;
      aim.at(aim.metres), aim.place.y = 0.0f;
    }
  } else if (style == kHighPunt) {
    const float side = aim.place.x - aim.ball.x >= 0.0f ? 1.0f : -1.0f;
    const float wants = aim.metres >= 33.0f || s.command.power >= 1.0f ? (s.kicker.abilities.has(Skill::HighPunt) ? 60.0f : 50.0f) : aim.metres;
    aim.place.x += (wants - aim.metres) * side;
    aim.metres = level(aim.ball, aim.place);
    peak = 16.0f, far = 65.0f, lowest = 2.0f, r.roll = -3.0f, r.side_spin = s.from_hands.limb == kRightFoot ? 1.0f : -1.0f;
  }
  aim.place.y = std::max(aim.place.y, lowest);
  r.kind = kLongFlight, r.method = KickMethod::Lob, r.note.aim = aim.place, r.has_roll = r.has_side_spin = true;
  r.lob_peak = between(least_peak, peak, math::ramp_up(aim.metres, 5.0f, far) * 100.0f), r.lob_most_speed = 115.0f;
  return r;
}

KickRecord keeper_throw(const KickScene& s) {
  KickRecord r = s.command.wish;
  HandAim aim = aim_from_hands(s, 20.0f);
  const float metres = aim.metres;
  r.kind = kOutOfHands;
  const auto rolls = [&](float slowest, float fastest, float most_rise, float arrives) {
    r.method = KickMethod::ArriveWithSpeed, r.note.aim = aim.place;
    r.least_start_speed = slowest, r.most_start_speed = fastest, r.least_rise = 0.0f, r.most_rise = most_rise, r.arrival_speed = arrives;
    return r;
  };
  const auto turns_back = [&] { r.has_roll = true, r.roll = -2.0f; };
  switch (s.from_hands.style) {
    case 2: case 6: return rolls(60.0f, 80.0f, 5.0f, 30.0f);
    case 3: case 7: return s.from_hands.in_play ? rolls(30.0f, 70.0f, 0.0f, 30.0f) : rolls(20.0f, 30.0f, 0.0f, 20.0f);
    case 4: return s.from_hands.in_play ? rolls(40.0f, 80.0f, 0.0f, 40.0f) : rolls(20.0f, 30.0f, 0.0f, 20.0f);
    case 9: {
      const float time = between(30.0f, 110.0f, math::ramp_up(metres, 3.0f, 25.0f) * 100.0f);
      r.method = KickMethod::BounceInTime, r.note.aim = aim.place, r.bounces = 0, r.rising_arrival = false;
      r.bounce_frames = static_cast<int32_t>(s.error.kick.speed.world.steps_per_second * time / 54.0f);
      turns_back();
      return r;
    }
    default: break;
  }
  const bool strong = s.kicker.abilities.has(Skill::LongKeeperThrow);
  const Vec3& place = s.pitch.players[static_cast<size_t>(s.player)].position;
  const bool low = (metres < 45.0f || strong) && low_way_is_free(s, aim, {.from = place, .to_mate = to_receiver(s, aim), .metres = metres, .opponents_from = metres * 0.5f}, true);
  if (low) {
    aim.metres *= 0.7f, r.note.second = aim.place;
    aim.at(aim.metres);
  }
  if (const float most = strong ? 50.0f : 30.0f; aim.metres > most) aim.metres = most, aim.at(most);
  const float wide = s.error.kick.pitch.half_width;
  if (std::fabs(aim.place.z) > wide) aim.place.z = aim.place.z >= 0.0f ? wide : -wide;
  aim.place.y = 0.0f;
  const float share = math::ramp_up(aim.metres, 5.0f, 50.0f);
  turns_back();
  if (low && s.aim_kind != kThroughThrow) {
    rolls(35.0f, 80.0f, 4.0f, std::min(share * 120.0f + 20.0f, 80.0f));
    r.least_rise = 1.0f;
  } else {
    r.method = KickMethod::Lob, r.note.aim = aim.place;
    r.lob_peak = between(1.0f, low ? 5.0f : 7.0f, share * 100.0f), r.lob_least_speed = low ? 35.0f : 30.0f, r.lob_most_speed = 80.0f, r.arrival_speed = 30.0f;
  }
  return r;
}

KickRecord drops_ball(const KickScene& s) {
  KickRecord r;
  r.kind = kOutOfHands;
  if (s.kicker.clip < 4272 || s.kicker.clip > 4274) {   // he stands: it only falls
    r.method = KickMethod::Falls;
    return r;
  }
  r.method = KickMethod::Given, r.receiver = s.player, r.given_velocity = {};
  const float rate = s.error.kick.speed.world.steps_per_second, runs = kmh_from(level(s.kicker.position, s.kicker.last_position), rate);
  go(r.given_velocity, s.kicker.facing, per_frame(std::min(runs + 10.0f, 30.0f), rate));
  return r;
}

KickRecord from_hand_to_foot(int32_t player, const Vec3& foot, int32_t frames) {
  KickRecord r;
  r.kind = kOutOfHands, r.receiver = player, r.method = KickMethod::BounceInTime;
  r.note.aim = foot, r.bounce_frames = frames, r.bounces = 0, r.rising_arrival = false;
  return r;
}

}  // namespace pes::match
