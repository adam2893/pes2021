// One frame of a player's movement as a whole: his pace, how sharply he steers and leans into a curve, then the rule of his state of movement, and what
// he keeps of it for the next frame.
#include <cmath>

#include "match/player_move_rules.h"
#include "match/section_reader.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

using math::ramp_down;
using math::ramp_up;

namespace {
constexpr int32_t kBallControlAction = 74;  // the slow ball control of a held button (name probable)
constexpr int32_t kLeaningClip = 3038;      // a standing clip that leans like a run

// The clips that take at least 0.3 seconds to blend in (0x140A6E290).
constexpr std::initializer_list<int32_t> kSoftClips = {2247, 2251, 2895, 3045, 3047, 3049, 3080, 3087};
constexpr std::initializer_list<int32_t> kOtherHeldClips = {3056, 3081, 3082, 3085, 3086, 3089, 3090, 3091};  // 0x140A6E2E0, 0x140A6E4D0

// From 0 to 1: how much of his energy is gone.
float weariness(uint8_t energy) { return ramp_down(static_cast<float>(energy), 20.0f, 80.0f); }
}  // namespace

MoveConstants decode_move_constants(std::span<const uint8_t> section) {
  MoveConstants c;
  bool unknown = false;
  int32_t near_what = 0;
  std::array<float, 3> lean{};
  SectionReader in(section);
  in.read_flags(unknown, c.watches_wide), in.skip(1), in.read(lean), in.skip(14), in.read(c.watches_near), in.read(near_what);
  if (near_what != 0) throw std::runtime_error("freemove.o: only the distance to the next play is supported for watching the ball");
  c.lean = {lean[0], lean[1]}, c.lean_steer = lean[2];
  return c;
}

// How much of his highest pace he may use: nobody but a goalkeeper runs at full pace all the time.
float MoveRules::usable_pace() const {
  const float top = highest_pace(s.runner);
  if (s.goalkeeper || s.unlimited || s.action == kBallControlAction) return top;
  float share = 0.93f;
  if (s.player <= 21) {
    const float tired = weariness(s.runner.energy) * 100.0f;
    if (s.match.ball_owner == s.player || s.by_user || s.covers || s.runner.work == 50 || s.wanted) {
      share = 1.0f - tired * 0.040000021f / 100.0f;
    } else if (!s.team_has_ball) {
      const float careless = ramp_down(static_cast<float>(s.runner.defence), 55.0f, 65.0f) * 100.0f;
      share = share - careless * 0.050000012f / 100.0f;
      share = share + tired * (0.88f - share) / 100.0f;
    } else {
      share = share - tired * 0.030000031f / 100.0f;
    }
  }
  return top * share;
}

// 1, or less when a stronger opponent stands right in front of him.
float MoveRules::slowed_by_opponent() const {
  if (s.player > 21 || (m.run_set != RunSet::guard_side && m.run_set != RunSet::guard_side_far)) return 1.0f;
  const int32_t other = s.opponents.front().player;
  if (other > 21) return 1.0f;
  const MoveNeighbour &he = s.players[static_cast<size_t>(other)], &me = s.players[static_cast<size_t>(s.player)];
  if (!he.holds_up || he.physical <= s.physical) return 1.0f;
  const float soon = static_cast<float>(frames(4.0f)), strength = static_cast<float>(he.physical);
  const Vec3 mine = plus(me.position, soon, me.step), his = plus(he.position, soon, he.step);
  const float reach = ramp_up(strength, 50.0f, 99.0f) * 0.2f + 0.7f, stronger = ramp_up(strength - static_cast<float>(s.physical), 0.0f, 40.0f);
  if (!(reach > level(mine, his))) return 1.0f;
  return 1.0f - ramp_down(std::fabs(turn_between(facing, direction(mine, his))), 90.0f, 157.5f) * stronger * 0.2f;
}

bool MoveRules::runs_into_somebody() const {
  const MoveContact& c = s.contact;
  if (c.player > 21 || !c.pushes || !(c.push.y * c.push.y + c.push.x * c.push.x + c.push.z * c.push.z > 0.0f)) return false;
  const Vec3 there = from_body(s.players[static_cast<size_t>(c.player)].position);
  return std::fabs(there.x) < 0.3f && there.z > 0.3f && kmh_from(math::turned(c.push, p.facing * -1.0f).z, rate()) < -5.0f;
}

void MoveRules::update_pace() {
  const bool runs = p.state == MoveState::running;
  const float top = highest_pace(s.runner);
  if (runs) {
    // Which class of speed the run counts as. His real speed has a say in it.
    float pace = m.pace >= 0.5f && m.pace <= 0.7f ? 0.6f : m.pace;
    if (pace >= 0.3f) {
      const float kmh = recent_kmh();
      if (kmh < 10.0f && pace > 0.3f) pace = 0.3f;
      else if (kmh > 13.5f && kmh < 22.0f && pace > 0.6f && top * 0.95f > pace) pace = 0.6f;
    }
    const int32_t speed_class = class_of_pace(pace);
    if (speed_class != m.now.speed_class) {
      m.before.speed_class = m.now.speed_class, m.before.speed = m.now.speed;
      m.now.speed_class = speed_class, m.now.speed = speed_of_pace(pace, s.runner.body) * 3.6f;
    }
  }

  float wanted = limited(pace_for(order.exact, want, want_kmh), 0.0f, top);
  if (wanted > 0.5f) {  // slower for a target to the side
    float side = p.state == MoveState::turning_into_run ? turn_between(math::direction_degrees(last_step()), to_target) : target_side;
    if (std::fabs(side) < 11.25f) side = 0.0f;
    wanted = (1.0f - limited(std::fabs(side) / 90.0f, 0.0f, 1.0f)) * (wanted - 0.5f) + 0.5f;
  }
  if (wanted > 0.6f) wanted = wanted * slowed_by_opponent();
  m.pace = next_pace(s.runner, limited(wanted, 0.0f, usable_pace()), m.pace, top, rate());
  if (!runs) return;
  if (m.pace > 0.1f && runs_into_somebody()) m.pace = m.pace * 0.95f;
  const size_t clip = m.pace < 0.225f ? 0 : m.pace < 0.4f ? 1 : m.pace < 0.7f ? 2 : 3;
  p.clip = kRunClips[static_cast<size_t>(m.run_set)][clip];
  clip_frames = s.run_frames[clip];
}

void straighten_up(PlayerMovement& motion, float rate) {
  const float step = 120.0f / rate;
  for (float& lean : motion.lean) {
    const float size = std::fabs(lean);
    lean = size < step || size < 2.5f ? 0.0f : lean - (lean >= 0.0f ? step : -step);
  }
}

void MoveRules::update_lean() {
  const bool curve = p.state == MoveState::running && m.run_set != RunSet::guard_side && m.run_set != RunSet::guard_side_far && m.run_set != RunSet::guard_back &&
                     m.pace >= 0.3f;
  if (!curve && p.clip != kLeaningClip) {
    if (p.state == MoveState::entering) p.lean = {};
    straighten_up(p, rate());
    return;
  }
  float pace = m.pace, steer = m.steer;
  if (p.clip == kLeaningClip) pace = 0.6f, steer = target_side >= 0.0f ? 2.0f : -2.0f;
  if (std::fabs(target_side) < 5.625f) steer = 0.0f;
  const float share = limited(m.turn_scale * steer / s.constants.lean_steer, -1.0f, 1.0f) * (ramp_up(pace, 0.3f, 0.7f) * 0.2f + 0.8f);
  for (size_t i = 0; i < p.lean.size(); ++i) {
    const float most = s.constants.lean[i], step = most / (static_cast<float>(static_cast<uint32_t>(rate())) * 0.5f);
    p.lean[i] = limited(p.lean[i] + limited(-(share * most) - p.lean[i], -step, step), -most, most);
  }
}

void MoveRules::frame() {
  const bool runs = p.state == MoveState::running;
  if (runs || p.state == MoveState::turning_into_run) update_pace();
  m.turn_scale = 60.0f, m.steer = 0.0f;
  if (runs && order.speed != 0 && !(order.look_elsewhere && !order.steers_back && std::fabs(turn) >= 90.0f)) {
    m.steer = steering(m.now.speed_class < 1 && keeper_style(), m.pace, highest_pace(s.runner), target_side, rate());
  }
  update_lean();
  step();
  if (result.clip) {
    ClipStart& c = *result.clip;
    p.clip = c.clip, p.mirrored = c.mirrored, p.play_speed = c.speed;
    if (c.run_set == RunSet::none && c.fade < 0.25f && one_of(c.clip, kSoftClips)) c.fade = 0.3f;
  }
  if (result.clip) result.way = to_target;
  if (result.way) p.way = math::wrapped_degrees(*result.way);
  if (result.state) p.state_before = p.state, p.state = *result.state;
  p.memory = m;
}

MoveResult move_player(const MoveOrder& order, PlayerMovement& motion, const MoveSituation& situation, MatchRandom& random) {
  MoveRules rules(order, motion, situation, random);
  rules.frame();
  return rules.result;
}

bool may_leave_movement(const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate) {
  if (!one_of(clip, kSoftClips) && !one_of(clip, kOtherHeldClips)) return true;
  const auto leaves = animation.info.cancels.of(clip);
  return leaves.empty() || clip_frames >= anim::match_frames(leaves.front().frame, 1.0f, rate);
}

}  // namespace pes::match
