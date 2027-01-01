// The touches of a dribble out of the table: where he plays the ball so that the next step meets it, and how fast it goes. solve_kick makes the kick of it.
// Source: PES2021.exe 1.01.00, 0x1407F5E70, 0x140801CD0, 0x1407FFD20.
#include <algorithm>
#include <cmath>

#include "match/kick_solver.h"
#include "match/player_table_dribble_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_down;
using math::ramp_up;

namespace {
constexpr float kNearFoot = 0.3f;   // metres: nearer a touch does not send the ball
constexpr int32_t kTurnsRound = 798;  // the clip whose way counts for a touch while he goes backwards
float roll_of(float rise) { return 3.2f - ramp_up(rise, 1.0f, 20.0f) * 3.0f; }  // of a ball he plays so high, revolutions a second. 0x1407F51D0
float over_ground(const Vec3& v) { return std::sqrt(v.z * v.z + v.x * v.x); }
}  // namespace

void TableDribble::touch_ball() {
  result.touches = true;
  result.meets = touch_meets();
  if (t.touch != touches() - 1) {
    kick_to_next_touch();
  } else {
    const int32_t speed = o.move.speed;
    float next = o.next_way;
    if (m.to == 0 || m.has_stopped || stops(m.pace)) {
      if (speed == 0) next = -1.0f;
    } else if (speed == 0) {
      m.has_stopped = true, next = -1.0f;
    }
    bool aside = m.asked_to != 0;
    if (speed != 0) {
      if (o.move.look_elsewhere) aside = true;
      else if (o.ball.work == 4) aside = false;
    }
    kick(next, aside, next >= 0.0f && speed == 4);
  }
  if (result.meets && m.holds_on && t.touch != m.touch + 1) m.holds_on = false;
}

// Not the clip's last touch: the ball goes to where the next one meets it.
void TableDribble::kick_to_next_touch() {
  KickRecord kick;
  const float frame = 1.0f / rate();
  kick.method = KickMethod::ReachInTime;
  kick.rise = 2.0f, kick.has_roll = true, kick.roll = roll_of(kick.rise);
  kick.frames = static_cast<int32_t>((static_cast<float>(touch_frame(p.clip, t.touch + 1)) / rate() - (t.seconds + frame)) / (frame * p.play_speed) + 0.5f);
  kick.note.aim = ball_in(1) + math::turned(way_to_next_touch(animation, p.clip, p.mirrored, t.touch, body()), m.way_at_touch);
  m.ball = kick.note.aim;
  result.touch = ++t.touch;
  result.kick = kick;
}

// `next`: the way he is to go afterwards, below 0 without one. `aside`: he then looks elsewhere.
void TableDribble::kick(float next, bool aside, bool sprints) {
  const anim::DribbleClip& row = animation.dribbles.all()[static_cast<size_t>(m.row)];
  const auto cancels = animation.info.cancels.of(p.clip);
  const int32_t out = blend_out(p.clip), last = cancels.empty() ? 0 : frame_of(cancels.back().frame), at = touch_frame(p.clip, t.touch);
  const int32_t rest = static_cast<int32_t>(static_cast<float>(out - at) / p.play_speed + 0.5f), after_touch = std::max(4, rest);
  const float turn = turn_angle(p.clip, p.mirrored), wide = std::fabs(turn);
  const bool goes_back = m.to == 7 || m.to == 12, skill = t.skill_waits, moves = m.wish.kind != 0, ahead = m.to == 0, asked_ahead = m.asked_to == 0;
  float way = d.asked_way;
  m.leaves_late = ahead && !asked_ahead && last > at + 8;

  bool new_way = false;
  if (wide < 150.0f && next >= 0.0f) {
    const float off = angle(way, next);
    new_way = off > (m.from == m.to && m.from == 0 ? 65.0f : 30.0f) || (ahead && aside && off >= 30.0f);
  }
  if (stops(m.pace)) new_way = false;
  if (m.wish.kind == 4 && ahead) way = turned_towards(turn + d.way_before_step, way, 45.0f);
  const Vec3 after = math::turned(way_after_touch(animation, p.clip, p.mirrored, body()), d.way_before_step), ball = ball_in(1);

  // How fast the ball has to go: by the clip's own pace at its end.
  const anim::Clip& clip = animation.clips.at(static_cast<size_t>(p.clip));
  const float end = static_cast<float>(out - 1) / rate() * 30.0f;
  const anim::Point one = clip.way_at(end), two = clip.way_at(end + 30.0f / rate());
  const float clip_kmh = kmh_from(std::sqrt((two.x - one.x) * (two.x - one.x) + (two.z - one.z) * (two.z - one.z)), rate());
  float speed = clip_kmh;
  if (asked_ahead) speed = !m.keeps_facing ? speed + 2.0f : m.wish.slides ? speed - 1.0f : speed;
  speed = std::max(5.0f, speed);
  bool steady = true, close = false;   // at a steady speed, else to a place in time; close: the aim is brought nearer to him
  if (next >= 0.0f && new_way) {
    close = (m.wish.slides || starts(m.pace)) && !asked_ahead && along(m.to);
    if (angle(way, next) > 100.0f && speed >= 5.0f) speed = std::max((row.keeps_facing ? 0.6f : 0.8f) * speed, 5.0f);
  } else if (m.wish.kind == 4) {
    if (skill) m.by_skill = true;
    speed = speed + 2.5f;
  } else {
    if (ahead && !asked_ahead && speed >= 5.0f) speed = std::max(speed * 0.85f, 5.0f);
    if (!new_way) {
      if (!m.wish.slides) {
        if (m.keeps_facing && !ahead) speed = speed + (m.from == m.to ? 1.0f : 2.5f);
      } else if (speed <= 11.0f) {
        speed = std::min(speed + (plays_with_sole(row.clip) && starts(m.pace) ? 1.5f : 4.0f), 11.0f);
      }
    }
  }

  // And how much further than his own way.
  const float roll = ramp_up(m.ball_kmh, 10.0f, 35.0f);
  float push = 0.0f, more = roll * (ahead ? 0.4f : 0.15f) + 0.0f;
  int32_t extra = 0;   // match frames
  if (speed <= clip_kmh) {
    if (row.clip == 787 || clip_kmh <= kmh() + 5.0f) push = 0.2f;
    else steady = false;
  } else {
    if (row.word_5 < -0.1f && !starts(m.pace)) steady = wide < 90.0f;
    if (m.keeps_facing && !ahead && m.from == m.to && !(m.holds_on && next < 0.0f)) {
      if (along(m.from)) steady = false, push = roll * 0.4f + 0.0f;
      else if (goes_back) extra = touch_frame(p.clip), push = over_ground(clip_way(animation, p.clip, p.mirrored, 0, body())), steady = false;
    }
  }
  if (ahead && m.wish.slides) steady = false;

  // Where to.
  const auto ahead_of = [&](float metres) { return math::turned({0.0f, 0.0f, metres}, way); };
  const Vec3 there = after + p.position;   // he himself, when the clip is over
  Vec3 aim;
  if (goes_back) {
    steady = false, extra = touch_frame(kTurnsRound);
    aim = after + ball + ahead_of(over_ground(clip_way(animation, kTurnsRound, p.mirrored, 0, body())));
  } else if (new_way && !skill) {
    const Vec3 on = after + ball;
    const float to_there = direction(ball, there), to_on = direction(ball, on), near = level(ball, there), far = level(ball, on);
    float share = 25.0f;
    if (!(ahead && m.wish.slides && aside)) {
      if (m.way_was_cut) share = 70.0f;
      else if (near <= 0.65f && far <= 0.65f) share = 80.0f;
      else if (near <= 1.0f && far <= 1.0f) share = 50.0f;
      else if (!aside || next < 0.0f || !ahead) share = angle(next, to_there) <= angle(next, to_on) ? 20.0f : 80.0f;
      else share = apart(m.wish.facing, to_on) > apart(m.wish.facing, to_there) ? 10.0f : 70.0f;
    }
    extra = 0;
    const Vec3 between{(on.x - there.x) * share / 100.0f + there.x, 0.0f, (on.z - there.z) * share / 100.0f + there.z};
    const Vec3 longer = ahead_of(more);
    aim = between + (row.to != 0 ? scaled(longer, 0.75f) : longer);   // without `push`
  } else {
    Vec3 from = p.position, on = after;
    if (moves) {
      // Along his way from the ball on, up to beside where he will be; a little towards him when that is far.
      from = ball, on = part_along({there.x - ball.x, 0.0f, there.z - ball.z}, way);
      const Vec3 beside = on + ball;
      if (const float reach = apart(p.facing, way) < 120.0f ? 0.425f : 0.3f; level(there, beside) >= reach) {
        Vec3 nearer = there;
        go(nearer, math::wrapped_degrees(direction(there, beside)), reach);
        way = turned_towards(way, direction(ball, nearer), 12.5f);
        on = part_along({there.x - ball.x, 0.0f, there.z - ball.z}, way);
      }
      if (steady) {
        if (ahead) steady = wide < 120.0f && !(on.x * on.x + on.z * on.z >= 1.5625f);
        if (next >= 0.0f && !m.holds_on && m.from != m.to && !ahead) steady = false;
        if (!steady && push >= 0.6f) push = 0.6f;
      }
    }
    if (stops(m.pace)) steady = false, push = more = 0.0f, extra = 0;
    aim = ((on + from) + ahead_of(push)) + ahead_of(more);
  }
  if (!goes_back && !moves) aim = aim + math::turned({0.0f, 0.0f, 0.43474373f}, (m.facing + m.turn) + turn);

  const bool behind_leg = plays_behind_leg(row.clip);
  if (close && !behind_leg) {
    if (const float off = level(there, aim); off >= 0.3f) aim.x = (aim.x - there.x) * 70.0f / 100.0f + there.x, aim.z = (aim.z - there.z) * 70.0f / 100.0f + there.z;
    else if (ahead && wide <= 120.0f) go(aim, math::wrapped_degrees(direction(ball, aim)), 0.3f - off);
  }
  const float heading = math::wrapped_degrees(level(ball, aim) >= kNearFoot ? direction(ball, aim) : way);
  if (moves && ahead && !steady)
    if (const float length = level(ball, aim); length <= kNearFoot) go(aim, heading, kNearFoot - length);

  if (moves) {
    const bool slow = clip_kmh < 6.0f || m.from != 0 || (starts(m.pace) && !aside);
    if (one_of(row.clip, {4079, 4082, 4097})) speed = 9.2f;
    if (slow && clip_kmh < 11.0f) {
      const float share = ramp_down(clip_kmh, 5.0f, 8.0f);
      if (!steady) {
        go(aim, heading, (ramp_down(clip_kmh, 2.5f, 3.75f) * 0.25f + 0.125f) * share);
      } else {
        if (!(angle(ball_way(), way) < 120.0f)) speed = speed + share * 3.0f;
        else if (speed < 12.1f && ahead) speed = speed + 2.5f;
        if (clip_kmh < 7.0f) speed = std::min(speed, 9.0f);
      }
    }
    if (!asked_ahead) {
      if (m.wish.slides && clip_kmh <= 13.200001f && !new_way && !steady && wide <= 120.0f && after_touch >= frames(12.0f)) go(aim, heading, 0.21737187f);
    } else {
      float longer = 0.0f;
      if (skill || sprints) {
        if (steady) {
          longer = skill ? 4.5f : 3.5f;
          const float sum = longer + speed;
          if (into_sprint(m.pace)) longer = sum < 20.8f ? longer + (20.8f - sum) : longer;
          else if (sum != 0.0f && sum < 16.0f) longer = longer + 2.5f;
        } else {
          longer = (skill ? 0.9f : 0.7f) - ramp_down(clip_kmh, 7.7f, 11.0f) * 0.2f;
        }
      } else if (!backwards(m.from) && !along(m.asked_from) && !behind_leg) {
        longer = steady ? 1.5f : 0.3f;
      }
      if (longer > 0.0f && steady) speed = speed + longer;
      else if (longer > 0.0f) go(aim, heading, longer);
      if (m.wish.slides && reaches_far(row.clip)) {
        if (steady) speed = speed + 3.5f;
        else go(aim, heading, 0.3f);
      }
    }
    if (!steady && !new_way) {
      const float to_aim = direction(ball, aim);
      if (angle(to_aim, way) < 150.0f && ahead && std::fabs(column_angle(d.turn_class)) <= 30.0f) go(aim, math::wrapped_degrees(to_aim), 0.1630289f);
    }
    if (!steady && std::fabs(stance_angle(m.to)) < 150.0f && after_touch <= frames(10.0f)) steady = true;
  }

  KickRecord kick;
  if (moves && !steady) {
    kick.method = KickMethod::ReachInTime;
    kick.has_roll = true, kick.roll = roll_of(0.0f);
    kick.frames = extra + after_touch;
  } else {
    kick.method = KickMethod::ArriveWithSpeed;
    kick.least_start_speed = moves ? speed : 0.5f, kick.arrival_speed = moves ? speed : 0.1f;
    kick.most_start_speed = 50.0f, kick.least_rise = 0.0f, kick.most_rise = 10.0f;
    aim.y = std::max(aim.y, 0.10868593f);
  }
  kick.note.aim = aim;
  result.touch = ++t.touch;
  if ((m.pace & ~2) != 0 || ball_kmh_in(1) > 0.0f) result.kick = kick;
}

}  // namespace pes::match
