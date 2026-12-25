// The phases in which one clip changes the pace: starting, speeding up, slowing down, stopping out of a run and out of steps.
#include <cmath>

#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
// Clips that turn the body late: until then he follows the target slowly.
bool turns_late(int32_t clip) { return one_of(clip, {2247, 2251, 2895, 3045, 3047, 3049, 3080, 3081, 3085, 3086, 3087, 3089, 3090}); }
}  // namespace

MoveRules::ClipPhases MoveRules::clip_phases() const {
  const auto frame = [&](int32_t clip_frame) { return anim::match_frames(clip_frame, 1.0f, rate()); };
  const anim::BodyTurn body = s.animation.info.turns.at(p.clip);
  ClipPhases c;
  c.now = s.clip_frames;
  c.from = frame(body.from), c.to = frame(body.to);
  c.angle = static_cast<float>(p.mirrored ? -body.angle : body.angle);
  c.out = c.first = c.second = c.third = c.last = blend_out(p.clip);
  const auto leaves = s.animation.info.cancels.of(p.clip);
  if (!leaves.empty()) c.first = frame(leaves[0].frame), c.last = frame(leaves.back().frame);
  if (leaves.size() > 1) c.second = frame(leaves[1].frame);
  if (leaves.size() > 2) c.third = frame(leaves[2].frame);
  c.play = p.play_speed < 0.85f ? 1.0f : p.play_speed;
  return c;
}

// The clip turns the body to `goal`, corrected by at most `most` degrees towards the present target.
void MoveRules::spin_to_goal(const ClipPhases& c, float most) {
  if (p.spins) return;
  const int32_t left = static_cast<int32_t>(static_cast<float>(c.to - c.now) / c.play + 0.5f);
  float goal = m.goal;
  if (std::fabs(turn_between(goal, to_target)) < 90.0f) goal = turned_towards(goal, to_target, most);
  const float side = turn_between(facing, goal);
  if (!(std::fabs(side) / static_cast<float>(left) < 45.0f)) return;
  result.spin = MoveResult::Spin{goal, left, std::fabs(c.angle) > 90.0f && !same_side(c.angle, side) && std::fabs(side) > 22.5f};
  m.goal = goal;
  result.way = goal;
}

// The body follows the target itself, so many degrees per second.
void MoveRules::face_target(float per_second) {
  const float most = per_second / rate();
  result.facing = result.way = math::wrapped_degrees(math::wrapped_degrees(p.facing) + limited(turn_between(p.facing, to_target), -most, most));
}

void MoveRules::take_pace(float pace) {
  m.pace = pace;
  m.now.speed_class = pace < 0.29000002f ? 0 : pace < 0.59000003f ? 1 : pace < 0.7f ? 2 : 3;
  m.now.speed = speed_of_pace(pace, s.runner.body) * 3.6f;
}

// Runs on out of the clip at the speed he has.
void MoveRules::run_on(float jogs, float runs) {
  judge_speed(last_kmh(), jogs, runs);
  take_pace(pace_of_class(limited(m.now.speed_class, 0, 2), style));
  start_run(last_foot(), false);
}

// Stops from the speed he has; at 19 km/h and more the class stays as it is.
void MoveRules::stop_at_speed(float kmh) {
  if (kmh < 8.0f) m.now.speed_class = 0, m.now.speed = 5.0f;
  else if (kmh < 14.75f) m.now.speed_class = 1, m.now.speed = 11.0f;
  else if (kmh < 19.0f) m.now.speed_class = 2, m.now.speed = 16.0f;
  stop_run();
}

// Stops in steps, which go on in the direction he moves in.
void MoveRules::stop_in_steps() {
  m.before.direction = m.now.direction;
  m.now.direction = direction_index(turn_between(facing, running));
  stop_steps();
}

// Hindered by an opponent with the ball, or after it, in front of him.
bool MoveRules::pushed_by_rival(float side) const {
  if (s.player > 21) return false;
  int32_t other = s.match.ball_owner;
  if (other > 21) {
    const int32_t near = nearest_opponent(1.5f, 0.0f, 90.0f);
    if (near <= 21 && s.players[static_cast<size_t>(near)].work == 5) other = near;
  }
  if (other > 21 || !(std::fabs(turn_between(facing, running)) < 45.0f)) return false;
  const MoveNeighbour& o = s.players[static_cast<size_t>(other)];
  if (!(level(p.position, o.position) < 1.5f) || (s.player >= 11) == (other >= 11) || !(std::fabs(from_body(o.position).x) < side)) return false;
  const Vec3& push = s.contact.push;
  return s.contact.pushes && push.x * push.x + push.y * push.y + push.z * push.z > 0.0f && s.contact.player == other;
}

void MoveRules::starting() {
  ClipPhases c = clip_phases();
  const int32_t end = std::max(c.out, c.last);
  m.pace = 0.3f;
  const bool low = one_of(p.clip, {2204, 2206, 2208, 2210, 2212}), tired = one_of(p.clip, {2235, 2238, 2240}), slow = tired || p.clip == 2257;
  if (m.now.direction == 0 || m.now.direction == 5) {
    c.to = frames(8.0f);
    if (low) c.second = c.first, c.first = c.to;
  }
  if (c.now >= c.from && c.now < (c.from + 2 * c.to) / 3) spin_to_goal(c, 22.5f);

  const float drifts = std::fabs(turn_between(facing, running)), size = std::fabs(turn);
  if (m.now.speed_class < 1 && m.before.speed_class < 1 && want > 1 && c.now < c.to && s.action != 74 && (drifts > 45.0f || size > 45.0f || order.quick_start_3)) return start_moving(false);
  const float bent = std::fabs(turn_between(m.goal, to_target)), look = turn_between(m.goal, to_look);
  bool looks_back = look * look >= 8100.0f && look_elsewhere;
  if (slow && c.now < c.third) looks_back = false;
  if ((m.before.speed_class == 1 || m.before.speed_class == 2) && want > 2 && !look_elsewhere && bent < 45.0f && s.action != 74 && !slow && start_faster()) return;
  if (!slow && !one_of(p.clip, {2236, 2246, 2254, 2255, 2256})) {
    if (m.time < 0.1f && want != -1 && look_elsewhere && m.before.speed_class == 3 && want < 2) {
      m.now.speed_class = 0, m.now.speed = 5.0f;
      return start_moving(false);
    }
    if (p.state_before != MoveState::standing || m.clip_time > m.fade || order.kind == 5) {
      const float share = m.now.direction == 0 || m.now.direction == 5 ? 0.6f : 0.3f;
      if ((static_cast<float>(c.to) * share > static_cast<float>(c.now) || c.now < c.from) && (bent >= 56.25f || looks_back)) {
        m.now.speed_class = 0, m.now.speed = 5.0f;
        return stop_in_steps();
      }
    }
  }
  const float side = std::fabs(turn_between(p.facing, to_target));
  if (c.now < c.first && !low) {
    if (c.now >= c.to) {
      end_spin();
      if (side < 112.5f) face_target(slow ? 135.0f : 180.0f), m.goal = *result.facing;
    }
    return;
  }
  const bool along = c.now >= c.to || drifts < 45.0f;
  if (want == -1) return along && m.before.speed_class >= 1 ? stop_run() : stop_in_steps();
  if (bent < math::ramp_up(route_distance, 2.0f, 4.0f) * 45.0f + 45.0f && !looks_back) {
    int32_t turns = (c.from + 2 * c.to) / 3;
    if (one_of(p.clip, {2217, 2218, 2219, 2222, 2224, 2225, 2231, 2232, 2233, 2239, 2241, 2242, 2243, 2244, 2245, 2248, 2250, 2251, 2252, 2253})) {
      turns = same_side(c.angle, target_side) ? c.to : 75 * c.to / 100;
    }
    if (c.now >= c.to || (c.now >= c.first && c.now >= turns && bent > 16.875f)) {
      end_spin();
      if (side < 112.5f) {
        const float ahead = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
        face_target(low || slow ? 135.0f : ahead > 13.5f ? 112.5f : 157.5f);
        if (c.now >= c.to) m.goal = *result.facing;
      }
    }
    // Whether he may run on before the end of the clip.
    const int32_t was = m.before.speed_class;
    const bool ready = c.now >= c.second && c.now >= c.to;
    bool early = false, tests_sprint = m.now.speed_class == 2 && want == 3;
    if (want > 2 && !slow) {
      early = was < 3 || (c.now >= c.third && p.clip == 3176) || (c.now >= c.second && p.clip == 2248);
    } else {
      if (was > 2 && ready && (!slow || want < 0)) early = true;
      else if (was >= 1 && was <= 2 && want > 1 && ready && !slow) early = true;
      else if (was == 0 && want > 0 && !slow) early = true;
      else if (was > 0 && want == 0 && c.now >= c.first && (c.now >= c.to || (c.now >= 8 * c.to / 10 && size < 45.0f)) && !slow) early = true;
      tests_sprint = tests_sprint || tired;
    }
    if (tests_sprint && c.now >= end && speed_up()) return;
    if (c.now < end && (!early || (c.now < c.second && (!along || c.now < c.first)))) return;
    if (was == 2 || m.now.speed_class == 2) m.pace = 0.5f;
    else if (was == 1) m.pace = 0.3f;
    else m.pace = limited(pace_for(m.now.exact, m.now.speed_class, m.now.speed), 0.0f, highest_pace(s.runner));
    return start_run(last_foot(), false);
  }
  if (!along) {
    judge_speed(last_kmh(), 5.0f, 11.0f);
    if (!side_to_run()) stop_in_steps();
    return;
  }
  if ((look_elsewhere && std::fabs(turn_between(to_target, to_look)) > 45.0f) || (route_distance < 3.0f && size < 112.5f) || route_distance < 1.0f) {
    const float top = highest_pace(s.runner), kmh = last_kmh();
    take_pace(kmh < 8.0f ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? top : 0.6f);
    if (!run_to_side((top - 0.6f) * 0.5f)) start_run(last_foot(), false);
    return;
  }
  const float ahead = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
  judge_speed(ahead, 8.0f, 11.0f);
  if (ahead < 8.0f) return start_moving(false);
  turn_run();
}

// During the first steps of a walk or a jog he is asked to sprint.
bool MoveRules::start_faster() {
  if (want == -1) want = 1;
  if (look_elsewhere || !one_of(p.clip, {2220, 2221, 2222, 2224, 2225})) return false;
  const float play = step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers));
  bool swapped = choose_start_side(-1.0f), low = false;
  const bool quick = order.quick_start || order.quick_start_2;
  if (!quick && std::fabs(target_side) > 112.5f && want > 1 && (target_index == 3 || target_index == 8)) {
    const float side = math::turn(p.facing, attention(true));
    if (std::fabs(side) > 45.0f && !same_side(target_side, side)) swapped = low = true;
  }
  int32_t row = kWalkStartRows[static_cast<size_t>(want)][static_cast<size_t>(style)], column = kDirectionColumn[static_cast<size_t>(target_index)];
  if (low) row = 1394;
  else if (s.player <= 21 && (row == 1377 || row == 1380) && straight(column) && s.runner.energy < 20 && s.frames_left > rate() * 3.0f) row = 1381;
  anim::Choice clip = choice(row, column);
  if (quick && want > 1) clip = quick_start_clip(swapped, low);
  else if (in_play() && want > 0 && s.player <= 21 && !low && slips_at_start(false, false)) clip = choice(1393, column), m.foot = kFootAfterStart[static_cast<size_t>(target_index)];
  else m.foot = kFootAfterStart[static_cast<size_t>(target_index)];
  begin_start(clip, 0, 0.16666667f, play, static_cast<float>(s.clip_frames + 1) / rate());
  return true;
}

void MoveRules::speeding_up() {
  ClipPhases c = clip_phases();
  if (p.clip == 3040) {
    // The first step of a sprint: the clip of the sprint itself follows with the foot he is on.
    bool mirrored = !p.mirrored;
    float from = 0.25f;
    const float now = static_cast<float>(c.now);
    if (c.now < frames(15.0f)) {
      if (rate() * 0.45f >= now) c.out = static_cast<int32_t>(rate() * 0.45f);
      else c.out = static_cast<int32_t>(rate() * (rate() * 0.65f >= now ? 0.65f : 1.2f)), from = 0.5f, mirrored = p.mirrored;
    }
    if (c.now >= c.out) {
      start({choice(1475, 9).clip, mirrored}, 0, 0.2f, 1.0f, from);
      m.before.speed_class = 2, m.before.speed = 16.0f;
      m.now.speed_class = 3, m.now.speed = 28.0f;
      return end_spin();
    }
  }
  const bool turns = c.angle != 0.0f;
  if (!turns) c.to = c.first, c.from = 0;
  c.to = std::min(c.to, c.out);
  if (turns && c.now >= c.from && c.now <= (c.to + c.from) / 2) spin_to_goal(c, 22.5f);

  const float bent = std::fabs(turn_between(m.goal, to_target)), look = turn_between(m.goal, to_look), size = std::fabs(turn);
  const bool looks_back = look * look >= 8100.0f && look_elsewhere, late = turns_late(p.clip);
  if (order.kind != 17 && (s.action != 74 || order.kind != 114) && !late) {
    const bool early = c.now < frames(6.0f);
    if ((early && (c.now <= c.from + 1 || p.clip == 3050)) || static_cast<float>(c.first) * 0.1f > static_cast<float>(c.now)) {
      if (bent >= 56.25f || looks_back) return run_on(5.0f, 11.0f);
      if (std::fabs(target_side) > 90.0f && m.now.speed_class < 2 && want == 3) {
        judge_speed(last_kmh(), 5.0f, 11.0f);
        return turn_run();
      }
    }
  }
  if (c.now < c.first && !one_of(p.clip, {3038, 3039, 3041})) return;
  const float drifts = std::fabs(turn_between(facing, running));
  const bool along = c.now >= c.to || drifts < 45.0f;
  if (want == -1) {
    if (!along || m.now.speed_class < 1) return stop_in_steps();
    m.now.speed_class = 3, m.now.speed = 28.0f;
    return stop_at_speed(last_kmh());
  }
  const float widest = turns ? math::ramp_up(route_distance, 2.0f, 4.0f) * 22.5f + 45.0f : c.now >= c.third ? 56.25f : 78.75f;
  if (bent < widest && !looks_back) {
    if (m.now.speed_class < 1 && m.before.speed_class < 1 && ((want > 1 && !keeper_style()) || want > 2)) return start_moving(false);
  } else if (!along) {
    judge_speed(last_kmh(), 5.0f, 11.0f);
    if (side_to_run()) return;
    stop_in_steps();  // and goes on with the rule below, as the original does
  } else {
    if (!look_elsewhere || ((route_distance >= 3.0f || size >= 112.5f) && route_distance >= 1.0f)) return run_on(5.0f, 11.0f);
    const float kmh = last_kmh();
    m.pace = kmh < 5.0f ? 0.15f : kmh < 11.0f ? 0.3f : 0.6f;
    if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
    if (bent >= widest) return stop_at_speed(kmh);
  }

  int32_t from = (c.to + c.from) / 2;
  if (p.clip >= 3044 && p.clip <= 3049) from = same_side(c.angle, target_side) ? c.to : 75 * c.to / 100;
  if (c.now >= c.to || (c.now >= from && bent > 11.25f && drifts < 22.5f) || !turns) {
    end_spin();
    if (std::fabs(turn_between(p.facing, to_target)) < 112.5f) {
      const float kmh = last_kmh();
      float most = turns ? 180.0f : 135.0f;
      if (c.now >= c.third && kmh > 19.0f) most = 67.5f;
      else if (c.now >= c.to && c.now >= c.second && kmh > 14.75f) most = 135.0f;
      if (late && c.now < c.to) most = 22.5f;
      if (c.now < c.second && turns && !same_side(c.angle, target_side)) most = most * 0.25f;
      face_target(most);
      if (c.now >= c.to) m.goal = *result.facing;
    }
  }
  bool early = false;
  if ((c.now >= c.second || ((p.clip == 3038 || p.clip == 3041) && c.now >= c.first)) && drifts < 45.0f) {
    if (want < m.now.speed_class) early = true;
    else if (m.now.speed_class < 1 && want > 1) {
      m.now.speed_class = 0, m.now.speed = 5.0f;
      return start_moving(false);
    } else if (want > m.now.speed_class && !late) {
      early = (m.now.speed_class > 1 ? 22.5f : 45.0f) > size || bent > 67.5f;
    }
  }
  const bool pushed = !early && pushed_by_rival(1.0f);
  if (c.now < c.out && !early && !pushed) return;
  const Vec3& v = s.recent_step;
  const float kmh = kmh_from(std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z), rate()), top = highest_pace(s.runner);
  if (early || pushed || kmh <= 16.0f) {
    const float less = c.now > c.third ? 3.0f : 0.0f;
    take_pace((turns ? 8.0f : 5.0f) - less > kmh ? 0.15f : (turns ? 13.5f : 11.0f) - less > kmh ? 0.3f : kmh > 22.0f - less ? top * 0.95f : 0.6f);
  }
  start_run(last_foot(), false);
  if (m.now.speed_class == 3 && kmh < 28.0f && kmh > 16.0f) {
    float pace = (top + 0.6f) * 0.5f;
    if (p.clip == 3038 || p.clip == 3041) {
      if (kmh > 25.0f) pace = (top + top + 0.6f) / 3.0f;
      else if (kmh > 22.0f) pace = (top + (top + top) + 0.6f + 0.6f) / 5.0f;
    }
    m.pace = limited(pace, 0.0f, top);
  }
}

void MoveRules::slowing_down() {
  ClipPhases c = clip_phases();
  const bool turns = c.angle != 0.0f, tired = p.clip == 3130 || p.clip == 3131, late = turns_late(p.clip);
  if (!turns) c.to = c.first, c.from = 0;
  c.to = std::min(c.to, c.out);
  if (c.now >= c.from && c.now <= (c.to + c.from) / 2) spin_to_goal(c, 22.5f);

  const float bent = std::fabs(turn_between(m.goal, to_target)), look = turn_between(m.goal, to_look), size = std::fabs(turn), ahead = std::fabs(target_side);
  const bool looks_back = look * look >= 8100.0f && look_elsewhere;
  if (order.kind != 17 && (s.action != 74 || order.kind != 114) && !tired && !late) {
    if ((c.now <= c.from + 1 && c.now < frames(6.0f)) || static_cast<float>(c.first) * 0.1f > static_cast<float>(c.now)) {
      if (bent >= 56.25f || (want == 3 && ahead < 11.25f)) return run_on(5.0f, 11.0f);
      if (ahead > 90.0f && m.now.speed_class < 2 && want == 3) {
        judge_speed(last_kmh(), 5.0f, 11.0f);
        return turn_run();
      }
    }
  }
  const float drifts = std::fabs(turn_between(facing, running));
  const bool along = c.now >= c.to || drifts < 45.0f;
  if (tired && !in_play() && c.now < c.out) return;
  if (want == -1) {
    if (!along || m.now.speed_class < 1) return stop_in_steps();
    m.now.speed_class = 3, m.now.speed = 28.0f;
    return stop_at_speed(last_kmh());
  }
  if (turns && (c.now < c.first || (tired && c.now < c.second))) return;
  if (bent < math::ramp_up(route_distance, 2.0f, 4.0f) * 22.5f + 45.0f && !looks_back) {
    if (!(m.now.speed_class >= 1 || m.before.speed_class >= 1 || ((want <= 1 || keeper_style()) && want <= 2))) return start_moving(false);
    if (c.now >= c.to || (c.now >= (c.to + c.from) / 2 && bent > 11.25f && drifts < 22.5f)) {
      end_spin();
      if (std::fabs(turn_between(p.facing, to_target)) < 90.0f) {
        float most = turns ? 180.0f : 90.0f;
        if (late && c.now < c.to) most = 22.5f;
        if (c.now < c.second && turns && !same_side(c.angle, target_side)) most = most * 0.25f;
        face_target(most);
        if (c.now >= c.to) m.goal = *result.facing;
      }
    }
    bool faster = false;
    if (c.now >= c.first && (drifts < 45.0f || p.clip == 3115)) {
      if (want > 2) faster = true;
      else if (m.now.speed_class >= 1) faster = m.now.speed_class < 2 && want > 1;
      else if (want > 1) {
        m.now.speed_class = 0, m.now.speed = 5.0f;
        return start_moving(false);
      }
    }
    if (c.now < c.out && !faster) return;
    if (faster) {
      const float kmh = last_kmh();
      take_pace(kmh < 11.0f ? 0.15f : kmh < 19.0f ? 0.3f : kmh > 22.0f ? highest_pace(s.runner) * 0.95f : 0.6f);
    }
    return start_run(last_foot(), false);
  }
  if (!along) {
    judge_speed(last_kmh(), 5.0f, 11.0f);
    if (!side_to_run()) stop_in_steps();
    return;
  }
  if (!look_elsewhere || ((route_distance >= 3.0f || size >= 112.5f) && route_distance >= 1.0f)) return run_on(11.0f, 22.0f);
  const float kmh = last_kmh();
  m.pace = kmh < 5.0f ? 0.15f : kmh < 11.0f ? 0.3f : 0.6f;
  if (!run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) stop_at_speed(kmh);
}

void MoveRules::stopping_run() {
  const ClipPhases c = clip_phases();
  if (!p.spins && c.now >= c.from && c.now < (c.from + 2 * c.to) / 3) {
    const int32_t left = static_cast<int32_t>(static_cast<float>(c.to - c.now) / c.play + 0.5f);
    if (std::fabs(turn_between(facing, m.goal)) / static_cast<float>(left) < 45.0f) result.spin = MoveResult::Spin{m.goal, left, false};
  }
  m.pace = m.pace * 0.9f;
  const float kmh = last_kmh(), moves = turn_between(facing, math::direction_degrees(last_step())), ahead = std::fabs(turn_between(facing, to_target)), size = std::fabs(turn);
  const bool first = 1.0f / rate() * 10.0f > m.time;
  if (first && (ahead < 22.5f || math::ramp_up(target_distance, 2.0f, 5.0f) * 45.0f + 22.5f > ahead) && std::fabs(moves) < 22.5f && may_start() && !turns_sharply()) {
    take_pace(kmh < 8.0f ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? highest_pace(s.runner) * 0.95f : 0.6f);
    return start_run(last_foot(), false);
  }
  if (first && want > 0 && m.now.speed_class > 0) {
    const float straight_on = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
    if (look_elsewhere && std::fabs(moves) < 28.125f) {
      if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
    } else if (look_elsewhere || (turn_index != 0 && turn_index != 5)) {
      if (look_elsewhere || std::fabs(moves) >= 22.5f) {
        judge_speed(kmh, 8.0f);
        if (side_to_run()) return;
      } else if (straight_on > 8.0f && target_distance > 0.5f && sharp != 0) {
        if (straight_on < 11.0f && m.now.speed_class > 1) m.now.speed_class = 1, m.now.speed = 11.0f;
        else if (straight_on >= 11.0f && straight_on < 16.0f && m.now.speed_class > 2) m.now.speed_class = 2, m.now.speed = 16.0f;
        return turn_run();
      }
    }
  }
  if (want > 1 && m.now.speed_class < 1 && may_start()) return start_moving(false);
  if (want > -1 && look_elsewhere && target_distance > 1.5f && std::fabs(turn_between(facing, to_look)) < 45.0f && std::fabs(turn_between(running, to_target)) < 45.0f) {
    return steps_after_stop(kmh);
  }
  const bool waits = (s.match.phase == 2 && s.match.restart != 1 && !s.match.restart_waits) || s.action == 74;
  if (m.clip_time < m.fade || m.time < m.limit * 0.6f) return;
  const float limit = waits ? static_cast<float>(c.out) / rate() : m.limit;
  const int32_t leave = anim::match_frames(s.animation.info.cancels.at(p.clip).frame, 1.0f, rate());
  const bool early = !waits && (want > 1 || m.now.speed_class < 3 || c.now >= (c.out + leave) / 2);
  if (want > 0 && m.now.speed_class > 0) {
    if (std::fabs(moves) >= 22.5f) {
      judge_speed(kmh, 13.5f, 22.0f);
      if (side_to_run()) return;
    } else if (look_elsewhere && run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) {
      return;
    }
  }
  const auto start_again = [&] {
    m.now.speed_class = -1, m.now.speed = 0.0f;
    start_moving(false);
  };
  if (early && may_start()) {
    if (!look_elsewhere && std::fabs(turn_between(facing, to_target)) < 67.5f && std::fabs(turn_between(running, to_target)) < 45.0f) {
      int32_t foot = last_foot();
      if (s.animation.info.steps.of(p.clip).empty()) {
        const float left = from_body(s.left_foot).z, right = from_body(s.right_foot).z;
        if (!(left >= 0.0f || right <= left)) foot = 2;
      }
      start_run(foot, false);
      m.pace = 0.3f;
      return;
    }
    if (m.time < limit && size >= 22.5f) return;
    return start_again();
  }
  if (m.time < limit) return;
  if (may_start()) return start_again();
  if (looks_away()) return turn_on_the_spot();
  if (c.now >= c.out) stand_again(0.2f, 0.2f), end_spin();
}

// He need not stop: steps in the direction he still moves in.
void MoveRules::steps_after_stop(float kmh) {
  const int32_t index = direction_index(turn_between(facing, running));
  judge_speed(kmh, 5.0f, 11.0f);
  const int32_t speed = limited(m.now.speed_class, 0, 2);
  const float v = limited(m.now.speed, 5.0f, 16.0f);
  const int32_t row = kWalkRows[static_cast<size_t>(speed)][static_cast<size_t>(style)];
  const anim::Choice clip = choice(row == 1326 ? 1328 : row, kDirectionColumn[static_cast<size_t>(index)]);
  m.foot = kWalkFoot[static_cast<size_t>(index)];
  m.now = {m.now.exact, v, style, speed, index};
  m.before = {m.before.exact, v, m.before.style, speed, index};
  start(clip, 0, 0.13333334f, start_playback_speed(s.runner.body), entry_seconds(clip.clip));
  m.time = m.limit = 0.0f;
  enter(MoveState::walking);
  end_spin();
}

void MoveRules::stopping_walk() {
  const ClipPhases c = clip_phases();
  const float moves = math::direction_degrees(last_step()), kmh = last_kmh(), size = std::fabs(turn);
  m.pace = m.pace - 0.05f;
  if (!look_elsewhere && (order.quick_start || order.quick_start_2 || order.quick_start_3) && m.now.speed_class < 3 && kmh < 16.0f && may_start()) return start_moving(false);
  if (c.now < frames(6.0f) && want > 0 && m.now.speed_class > 0 && side_to_run()) return;
  const float bent = std::fabs(turn_between(moves, to_target));
  if (!(m.time < m.limit * math::ramp_up(bent, 67.5f, 135.0f) || bent >= 135.0f)) {
    const float share = bent >= 22.5f ? 0.5f : 0.8f;
    if ((m.limit * share > m.time || (look_elsewhere && std::fabs(look_side) > 67.5f)) && (want == 1 || want == 2) && m.now.speed_class > 0) {
      if (std::fabs(turn_between(facing, moves)) >= 22.5f) {
        if (side_to_run()) return;
      } else if (look_elsewhere) {
        if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
      } else if (turns_sharply()) {
        return turn_run();
      }
    }
    if (may_start() && !must_turn(false)) {
      if (!look_elsewhere && std::fabs(turn_between(p.facing, to_target)) < 67.5f && std::fabs(turn_between(p.facing, moves)) < 67.5f) {
        run_on(5.0f, 11.0f);
        result.facing = math::wrapped_degrees(m.fade > m.clip_time ? facing + m.drift : facing);
        return;
      }
      if (m.now.speed_class < 2 || m.time >= share * m.limit) {
        if (m.time >= m.limit * 0.3f) m.now.speed_class = 0, m.now.speed = 5.0f;
        return start_moving(false);
      }
    }
  }
  if (m.fade > m.clip_time) result.facing = math::wrapped_degrees(facing + m.drift);
  const float late = (want == -1 ? 0.0f : math::ramp_up(size, 67.5f, 135.0f)) * 0.2f + (m.now.speed_class == 2 ? 0.8f : 0.7f);
  if (!(m.time > late * m.limit && m.clip_time > late * m.fade)) return;
  if (may_start()) {
    m.now.speed_class = -1, m.now.speed = 0.0f;
    return start_moving(false);
  }
  if (looks_away()) return turn_on_the_spot();
  if (c.now >= c.out) stand_again(0.2f, 0.2f), end_spin();
}

}  // namespace pes::match
