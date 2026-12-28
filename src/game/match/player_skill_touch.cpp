// What the touches of a skill move do to the ball: from one touch of the movement to the next, and with the last one into the steps that follow.
#include <algorithm>
#include <cmath>

#include "match/player_skill_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kOwnRunRecord = 6;  // KickRecord::kind of a player who keeps the ball

bool one_leg_first(int32_t trick) { return (trick >= 45 && trick <= 48) || trick == 61 || trick == 62; }
int32_t frame_of_60(const anim::Touch& touch) { return anim::match_frames(touch.frame, 1.0f, 60.0f); }
}  // namespace

KickRecord SkillPlay::given(float way, float metres) const {
  KickRecord kick;
  kick.method = KickMethod::Given;
  kick.given_velocity = math::turned({0.0f, 0.0f, metres}, way);
  return kick;
}

std::optional<KickRecord> SkillPlay::rolled() {
  const int32_t lacks = 99 - view.tight_possession;
  switch (m.trick) {
    case 15: case 16: {
      const float far = static_cast<float>(random.below(lacks / 2 + 30)) / 100.0f + (static_cast<float>(lacks) * 0.004f + 1.0f);
      return given(p.way, (column_in(4, 13) ? 0.12f : 0.1f) * far);
    }
    case 101: case 102: {
      const float drawn = static_cast<float>(random.below(lacks / 2 + 30)) / 1000.0f;
      return given(p.way, per_frame(drawn + (math::ramp_up(static_cast<float>(view.tight_possession), 40.0f, 99.0f) * 0.1f + 12.0f), rate()));
    }
    case 67: case 68: case 107: case 108: case 111: case 112: {
      if (m.row == 1119 || m.row == 1120) return given(wrapped_sum(p.facing, p.mirrored ? -45.0f : 45.0f), per_frame(3.456f, rate()));
      const float way = wrapped_sum(p.facing, m.turn);
      if (m.row == 1107 || m.row == 1108) return given(way, -per_frame(5.0f, rate()));
      const Vec3 step = now.ball_in(2) - now.ball_in(1);
      const float kmh = kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate());
      float metres = per_frame(1.728f, rate());
      if (!now.owner() && kmh > 30.0f) metres = metres + per_frame(kmh > 80.0f ? 8.64f : kmh > 50.0f ? 4.32f : 1.728f, rate());
      return given(way, metres);
    }
    default: return {};
  }
}

// Of a movement with one touch, and of a step-over.
SkillPlay::Touch SkillPlay::length_of_touch(float stick) {
  const bool slow = stick < 0.7f, stands = m.pace == SkillPace::standing, sprints = m.pace == SkillPace::sprinting;
  switch (m.trick) {
    case 22: case 23: {
      const float more = next.manner == 1 ? 0.5f : 0.0f;
      return now.clip == 3560 ? Touch{1.0f + more, 10} : Touch{1.2f + more, 30};
    }
    case 49: case 50: return {m.took_over ? 1.25f : 1.1f, 10};
    case 53: case 54: case 55: case 56: case 57: case 58: case 73: case 74: case 75: case 76: case 77: case 78:
      if (!column_in(4, 13)) return {0.9f, 15};
      return m.column == 4 || m.column == 13 ? Touch{1.0f, 20} : Touch{1.1f, 20};
    case 59: case 60:
      if (stands) return {column_in(5, 12) ? slow ? 1.0f : 0.9f : slow ? 0.7f : 0.8f, 5};
      if (slow) return view.has(Skill::CrossOverTurn) ? Touch{1.0f, 5, 17.0f} : Touch{1.1f, 15, 17.0f, 8};
      return view.has(Skill::CrossOverTurn) ? Touch{1.1f, 5, 22.0f, 5} : Touch{1.2f, 20, 22.0f, 10};
    case 71: case 72: case 103: case 104: {
      const bool over = m.took_over != 0;
      if (!column_in(4, 13)) return {!stands ? over ? 1.4f : 0.6f : over ? 1.25f : 1.0f, 10, 10.0f};
      if (stick >= 1.0f) return sprints ? Touch{over ? 1.4f : 1.3f, 20, 10.0f} : Touch{over ? 1.35f : 1.3f, 10, 10.0f};
      return sprints ? Touch{over ? 1.6f : 1.5f, 20, 10.0f} : Touch{over ? 1.45f : 1.4f, 10, 10.0f};
    }
    case 93: case 94: return {1.0f, 30};
    case 133: case 134: case 135: case 136: {
      const float off = math::turn(p.facing, asked_way());
      if (off >= 90.0f) m.aim = std::min(std::fabs(off), 145.0f) + p.facing;
      const bool aside = std::fabs(column_angle(m.column)) > 0.0f;
      if (!aside) m.aim = p.facing;
      d.asked_way = math::wrapped_degrees(m.aim);
      return {aside ? 1.1f : 0.8f, 0};
    }
    case 137: case 138: case 139: case 140: case 141: case 142: d.asked_way = math::wrapped_degrees(m.aim); return {0.8f, 0};
    case 149: case 150: return {0.7f, 20};
    default: return {1.3f, 30};
  }
}

KickRecord SkillPlay::touch_on() {
  const Vec3 place = place_for_ball(animation, now.clip, p.mirrored, 0, from_here(), math::wrapped_degrees(m.touch_facing), now.ball_in(1));
  d.asked_way = p.way;
  if (const auto kick = rolled()) return *kick;
  const float stick = std::max(0.56f, next.speed);
  Touch touch = length_of_touch(stick);
  if (out_of_kick(m.trick)) touch.length = touch.length + math::ramp_up(m.strength, 0.4f, 0.9f) * (stick >= 1.0f ? 0.075f : 0.25f);
  if (stick >= 0.7f) touch.spread = 5;
  const int32_t lacks = 99 - view.tight_possession;
  float length = static_cast<float>(lacks) * 0.004f + touch.length;
  if (length >= touch.length) length = length + static_cast<float>(random.below(touch.spread + lacks / 2)) / 100.0f;
  return hand_over(place, stick, length, touch.rise + static_cast<float>(random.below(touch.rise_spread)));
}

KickRecord SkillPlay::hand_over(const Vec3& place, float stick, float length, float rise) {
  DribbleMemory as = d;               // the dribble's rule with the values of this movement
  as.touch_place = place, as.play_speed = m.play_speed;
  d.touched = 0;
  const DribbleRules::BallTouch touch{.level = stick >= 0.71f ? 2 : stick >= 0.55f ? 1 : 0, .from = m.touch_facing, .length = length, .rise = rise, .way = d.asked_way};
  return DribbleRules(next, as, p, around.dribbling, random).touch_for(touch);
}

// To where the next touch of the movement has the ball.
KickRecord SkillPlay::touch_to_next() {
  const int32_t number = touch();
  if (number > 0 && (m.trick == 91 || m.trick == 92 || m.trick == 127 || m.trick == 128)) {   // the ball comes down on the foot and goes up from it
    KickRecord kick;
    kick.method = KickMethod::Given;
    kick.given_velocity = math::turned({0.0f, per_frame(19.008f, rate()) * body(), per_frame(5.184f, rate()) * body()}, m.touch_facing);
    return kick;
  }
  const auto touches = animation.info.touches.of(now.clip);
  const int32_t between = frame_of_60(touches[static_cast<size_t>(number) + 1]) - frame_of_60(touches[static_cast<size_t>(number)]);
  KickRecord kick;
  kick.method = KickMethod::ReachInTime;
  kick.rise = number == 0 ? 2.0f : one_leg_first(m.trick) || (m.trick >= 123 && m.trick <= 126) ? 0.0f : 10.0f;
  kick.frames = static_cast<int32_t>(rate() * static_cast<float>(between) / 60.0f / m.play_speed + 0.5f);
  if (number == 0 && (m.trick == 133 || m.trick == 134)) kick.frames = static_cast<int32_t>(static_cast<float>(kick.frames) * 1.5f);
  kick.note.aim = now.ball_in(1) + math::turned(way_to_next_touch(animation, now.clip, p.mirrored, number, body()), m.touch_facing);
  if (number > 0) kick.note.aim.y = 0.0f;
  return kick;
}

KickRecord SkillPlay::flick_up() {
  if (touch() > 0) return touch_to_next();
  const auto touches = animation.info.touches.of(now.clip);
  KickRecord kick;
  kick.method = KickMethod::BounceInTime;
  kick.bounces = 0;
  kick.bounce_frames = static_cast<int32_t>(rate() * static_cast<float>(frame_of_60(touches[1]) - frame_of_60(touches[0])) / 60.0f / m.play_speed + 0.5f);
  kick.note.aim = now.ball_in(1) + math::turned(way_to_next_touch(animation, now.clip, p.mirrored, 0, body()), p.facing);
  return kick;
}

SkillPlay::Touch SkillPlay::length_of_last_touch(float stick) const {
  const bool slow = stick < 0.7f;
  const float rise = 8.0f;
  switch (m.trick) {
    case 45: case 46: case 47: case 48: case 61: case 62: return {slow ? 1.0f : 0.9f, 20, 0.0f, 0};
    case 63: case 64: case 129: case 130: case 131: case 132: case 137: case 138:
      if ((p.mirrored ? m.column >= 13 : m.column <= 4) && m.pace != SkillPace::standing) return {0.6f, 20, rise, 8};
      return {!column_in(5, 12) ? 1.0f : slow ? 1.3f : 1.1f, 20, rise, 8};
    case 79: case 80: case 83: case 84: case 85: case 86: case 99: case 100: case 147: case 148: return {0.6f, 20, rise, 8};
    case 95: case 96: return slow ? Touch{column_in(7, 10) ? 1.3f : 1.0f, 15, rise, 8} : Touch{1.1f, 5, rise, 8};
    case 97: case 98: case 141: case 142: return slow ? Touch{ahead() ? 1.3f : 1.0f, 10, rise, 8} : Touch{1.0f, 5, rise, 8};
    case 119: case 120: return {slow ? 1.5f : 1.0f, 30, rise, 8};
    case 123: case 124: return {slow ? 1.2f : 1.1f, 20, 0.0f, 0};
    case 125: case 126: {
      Touch touch{slow ? 1.1f : 1.0f, 20, 10.0f, 5};
      if (!view.has(Skill::MarseilleTurn)) touch.length = touch.length + 0.2f, touch.spread = 40;
      if (next.long_touch) touch.rise = view.has(Skill::Sombrero) ? 50.0f : 30.0f;
      return touch;
    }
    case 91: case 92: return now.clip == 4004 ? Touch{1.4f, 40, 55.0f, 8} : Touch{1.2f, 40, 45.0f, 8};
    case 127: case 128: return {1.2f, 40, 56.0f, 8};
    default: return {1.0f, 20, rise, 8};
  }
}

KickRecord SkillPlay::last_touch() {
  Vec3 place = place_for_ball(animation, now.clip, p.mirrored, touch(), from_here(), math::wrapped_degrees(m.touch_facing), now.ball_in(1));
  d.asked_way = p.way;
  float stick = std::max(0.56f, next.speed);
  Touch touch = length_of_last_touch(stick);
  const int32_t lacks = 99 - view.tight_possession;
  float length = static_cast<float>(lacks) * 0.004f + touch.length;
  int32_t spread = touch.spread + lacks / 2;
  const bool lifted = m.trick == 91 || m.trick == 92 || m.trick == 127 || m.trick == 128;
  if (lifted) {                       // over an opponent: it does not always go where it should
    const bool behind = m.trick <= 92;
    stick = 0.55f;
    int32_t skill = view.tight_possession, base = 10;
    if (view.has(Skill::Sombrero)) skill = limited(skill + 10, 40, 99), base = 5;
    float off = static_cast<float>(random.below(base + lacks / 2)) * 2.0f;
    if (!random.chance(50)) off = -off;
    const bool first = random.chance(skill), second = first && random.chance(skill);
    d.asked_way = wrapped_sum(p.way, off);
    if (!second) {                    // it goes back over him
      d.asked_way = wrapped_sum(d.asked_way, 180.0f);
      touch = first ? behind ? Touch{0.2f, 5, 70.0f, 5} : Touch{1.5f, 5, 70.0f, 5} : behind ? Touch{1.0f, 5, 65.0f, 5} : Touch{2.7f, 5, 55.0f, 5};
      length = 1.0f, spread = 5;
    }
  }
  float more = static_cast<float>(random.below(spread)) / 100.0f, higher = static_cast<float>(random.below(touch.rise_spread));
  if (touch.length > length) more = 0.0f;
  if (lifted) {
    more = more * 0.5f, higher = higher * 0.5f;
    if (!random.chance(50)) more = -more;
    if (!random.chance(50)) higher = -higher;
  }
  length = length + more;
  if (m.trick == 139 || m.trick == 140) result.missing = true, length = 1.0f, place = now.ball_in(1);   // the touch of action 5 comes here
  return hand_over(place, stick, length, touch.rise + higher);
}

KickRecord skill_kick(const KickRecord& planned, int32_t player, const Vec3& place, const BallPath& ball, float ball_way, float rate) {
  KickRecord kick;
  kick.kind = kOwnRunRecord, kick.receiver = player, kick.method = planned.method;
  if (planned.has_roll) kick.has_roll = true, kick.roll = planned.roll;
  if (planned.method == KickMethod::Given) {
    kick.given_velocity = planned.given_velocity;
    kick.contact.spin_transfer = planned.contact.spin_transfer, kick.contact.real_kick_only = false;
    return kick;
  }
  kick.note.aim = planned.note.aim;
  if (planned.method == KickMethod::BounceInTime) {
    kick.bounces = planned.bounces, kick.bounce_frames = planned.bounce_frames;
    return kick;
  }
  kick.rise = planned.rise, kick.frames = planned.frames;
  kick.has_side_spin = true, kick.side_spin = planned.side_spin;
  if (!planned.has_side_spin) {
    const Vec3 step = ball.point(2).position - ball.point(1).position;
    const float fast = math::ramp_up(kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate), 5.0f, 16.0f), turn = turn_between(ball_way, direction(place, planned.note.aim));
    kick.side_spin = spin_share(std::fabs(turn)) * (fast + 2.0f) * (turn < 0.0f ? -1.0f : 1.0f);
  }
  return kick;
}

bool meet_foreign_ball(Kick& kick, const SkillView& view, const PlayerMovement& motion, float clip_speed, int32_t trick, float way_before_step,
                       int32_t last_toucher, MatchRandom& random) {
  constexpr std::array<int32_t, 11> kInto = {12, 49, 50, 67, 68, 71, 72, 93, 94, 103, 104};   // 0x1407DCA40, with 107 to 114
  constexpr float kOnGround = 0.15868594f;
  constexpr int32_t kStepsOnBall = 1155;
  const MoveSituation& s = view.around;
  if ((std::find(kInto.begin(), kInto.end(), trick) == kInto.end() && (trick < 107 || trick > 114)) || last_toucher == s.player) return false;
  const float rate = s.match.rate, skill = math::ramp_up(static_cast<float>(view.tight_possession), 40.0f, 99.0f), good = skill * skill;
  const bool sure = motion.clip == kStepsOnBall && view.has(Skill::StepOnSkillControl);
  const Vec3 ball = s.ball.step(0, rate);
  const Vec3 comes = ball - math::turned(first_step(s.animation, motion.clip, motion.mirrored, clip_speed, s.height / 180.0f, rate), way_before_step);
  const float fast = std::sqrt((comes.y * comes.y + comes.x * comes.x) + comes.z * comes.z), easy = per_frame(good * 20.0f + (sure ? 30.0f : 20.0f), rate);
  const float share = std::max(fast / ((fast - easy) * 0.5f + easy), 1.0f);
  Vec3& v = kick.velocity;
  const Vec3 meant = v;
  v = {(v.x - comes.x / share) + comes.x, (v.y - comes.y / share) + comes.y, (v.z - comes.z / share) + comes.z};

  const float steps = std::sqrt((ball.x * ball.x + ball.y * ball.y) + ball.z * ball.z);
  const float quiet = per_frame(((kOnGround > s.ball.point(1).position.y || sure ? 50.0f : 25.0f) - 16.0f) * good + 16.0f, rate);
  if (steps > quiet) {                // it jumps up
    constexpr int32_t kParts = 27277;
    float drawn = 0;
    for (int n = 0; n < 2; ++n) drawn = drawn + static_cast<float>(random.below(kParts)) / static_cast<float>(kParts);
    v.y = ((drawn * 0.5f) * 0.1f + 0.3f) * (steps - quiet) + v.y;
  }
  const Vec3 change = v - ball, lost = meant - v;
  const float kmh = ((rate * 60.0f) * 60.0f / 1000.0f) * std::sqrt((lost.y * lost.y + lost.x * lost.x) + lost.z * lost.z);
  kick.spin = math::turned({-std::min(6.0f, kmh * 0.3f), 0.0f, 0.0f}, math::turn(math::direction_degrees(change), math::direction_degrees(v))) + kick.spin;
  return share > 1.1f;
}

}  // namespace pes::match
