#include "match/reach_time.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/clip_times.h"
#include "match/kick_motion.h"
#include "match/move_tables.h"
#include "match/pitch_math.h"
#include "match/player_frame_slide.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kStyle = 2;             // of the clips he is timed with, whoever he is
constexpr float kNothing = 0.00000011920929f;
constexpr float kThere = 0.5f, kCloseBy = 0.35f;  // metres

float way_between(float from, float to) {   // -180 to 180
  const float way = to - from;
  return std::fabs(way) > 180.0f ? way - (way >= 0.0f ? 1.0f : -1.0f) * 360.0f : way;
}
Vec3 of_length_one(const Vec3& v) {
  const float length = std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z);
  return length != 0.0f ? Vec3{v.x / length, v.y / length, v.z / length} : v;
}
float direction_of(const Vec3& v) { return math::direction_degrees(v); }

class Estimate {
 public:
  Estimate(const Reacher& he, const ReachQuestion& ask)
      : he_(he), ask_(ask), s_(he.around), p_(he.motion), m_(he.motion.memory), now_(he.motion, he.around, he.motion.clip), rate_(he.around.match.rate), body_(s_.runner.body),
        highest_(highest_pace(s_.runner)), playback_(step_playback_speed(body_, acceleration_share(s_.runner, false))), place_(p_.position), facing_(p_.facing), state_(p_.state),
        gait_(m_.now.speed_class), asked_(std::clamp((ask.pace >= 1 && ask.pace <= 4 ? ask.pace : 1) - 1, 0, 3)), pace_(s_.playing_pace) {}

  ReachTime result() {
    if (!waits_for_touch() && !passes_now()) {
      if (std::fabs(p_.position.x - place_.x) > kNothing || std::fabs(p_.position.z - place_.z) > kNothing) aim();
      rest_ = distance_ = level(place_, ask_.place);
      if (!starts()) {
        pace_ = pace_ > highest_ ? highest_ : std::max(pace_, 0.0f);
        if (!(ask_.stops && stops())) runs();
      }
    }
    return time_;
  }

 private:
  // 0x140705250: the rest of an action with the ball or against somebody. True: he has yet to touch the ball, and that is his answer.
  bool waits_for_touch() {
    if (!one_of(action(), {2, 3})) {
      const int32_t played = now_.played(), out = now_.blend_out(), touches = now_.touches(), touch = std::min(he_.touch, touches - 1), cancels = static_cast<int32_t>(now_.cancels());
      const int32_t touch_at = touch < 0 ? 0 : now_.touch_frame(touch);
      if ((one_of(action(), {4, 5, 7, 18}) || is_open_play_kick(action())) && played < touch_at && (he_.touched_last || he_.since_touch > frames_of(12.0f, rate_))) {
        time_.on_the_way = false, time_.seconds = static_cast<float>(touch_at - played) / rate_;
        return true;
      }
      int32_t until = 0;
      switch (action()) {
        case 13: until = cancels > 0 ? now_.cancel_frame(0) : 0; break;
        case 16: until = cancels > 0 ? now_.cancel_frame(static_cast<size_t>(cancels - 1)) : out; break;
        case 17: case 20: case 80: case 82: case 87: until = out; break;
        case 72: break;
        default:
          if (cancels == 0) {
            until = out;
          } else if (touch_at > 0) {
            until = now_.cancel_frame(static_cast<size_t>(cancels - 1));
            if (until < touch_at) until = out;
          }
      }
      if (out > 0 && until > 0 && played <= until) {
        const float frames = static_cast<float>(until - played), half = frames * 0.5f;
        time_.seconds = frames / rate_ + time_.seconds;
        place_ = {(half * he_.step.x + 0.0f) + place_.x, place_.y + (half * he_.step.y + 0.0f), (half * he_.step.z + 0.0f) + place_.z};
      }
      const int32_t turned = std::min(until, now_.turn_to());
      float turn = now_.turn_angle();
      while (std::fabs(turn) > 360.0f) turn = turn - (turn > 0.0f ? 360.0f : -360.0f);   // some skill moves spin more than once
      if (played < turned) facing_ = wrapped_sum(facing_, ramp_down(static_cast<float>(played - now_.turn_from()), 0.0f, static_cast<float>(turned)) * turn);
      const bool slides_on = slides(action());
      gait_ = slides_on ? 1 : 2, pace_ = slides_on ? 0.3f : 0.6f;
      state_ = slides_on ? MoveState::entering : ask_.looks_elsewhere ? MoveState::walking : MoveState::running;
    }
    aim();
    distance_ = level_squared(place_, ask_.place);
    return false;
  }
  void aim() { way_ = direction(place_, ask_.place), turn_ = way_between(facing_, way_); }

  // What a phase of movement leaves to be done. True: the place lies within it.
  bool there() { return time_.on_the_way = true; }
  bool near(float metres) { return level(place_, ask_.place) < metres && there(); }
  float asks_pace(int32_t speed_class) const { return pace_of_class(speed_class, kStyle); }
  bool goes_on() { return pace_ = asks_pace(gait_), false; }
  bool goes_on_unless_near() { return near(kThere) || goes_on(); }
  void waits_for_phase() {
    if (m_.limit > m_.time) time_.seconds = (m_.limit - m_.time) + time_.seconds;
  }
  void slows(const Vec3& way, float share) {   // over a share of the way of a stop
    const float metres = share * m_.stop_way;
    place_ = {way.x * metres + place_.x, way.y * metres + place_.y, way.z * metres + place_.z};
    time_.seconds = share * m_.stop_seconds + time_.seconds;
    state_ = MoveState::standing;
  }
  // The original compares metres with a square here, and in the share of the time.
  bool stops_beyond(const Vec3& way) {
    if (!(m_.stop_way > 0.0f && m_.stop_way > distance_ && m_.stop_way - distance_ < 1.5f && angle(way_, direction_of(way)) < 11.25f)) return false;
    time_.seconds = distance_ / m_.stop_way * m_.stop_seconds + time_.seconds;
    return there();
  }

  // 0x140706350
  bool passes_now() {
    const Vec3 way = of_length_one(he_.step);
    const MoveState state = state_;
    switch (state) {
      case MoveState::standing: waits_for_phase(); return goes_on();
      case MoveState::running: return runs_on(way);
      case MoveState::walking: return walks_on(way);
      case MoveState::changing_walk: case MoveState::turning_into_run: case MoveState::run_to_walk: {
        const float left = angle(m_.goal, way_), off = angle(p_.facing, way_);
        if (stops_beyond(way)) return true;
        if (gait_ < 1) return waits_two_frames(), goes_on_unless_near();
        if (left > 45.0f) return slows(way, ramp_up(left, 45.0f, 67.5f)), goes_on_unless_near();
        if (state != MoveState::turning_into_run) waits_for_phase(), time_.seconds = left * 0.125f / rate_ + time_.seconds;
        time_.seconds = off * 0.125f / rate_ + time_.seconds;
        return goes_on_unless_near();
      }
      case MoveState::stopping_run: case MoveState::stopping_walk: {
        state_ = MoveState::standing, pace_ = asks_pace(gait_);
        if (m_.limit == 0.0f) return false;
        if (state == MoveState::stopping_run && std::fabs(turn_) < 45.0f && m_.limit * 0.3f > m_.time) return runs_again();
        if (stops_beyond(way)) return true;
        slows(way, 1.0f - std::min(1.0f, m_.time / m_.limit));
        return near(kThere);
      }
      case MoveState::starting: return starts_already(way);
      case MoveState::speeding_up: case MoveState::slowing_down: case MoveState::sharp_turn: case MoveState::walk_to_run: case MoveState::run_to_side_steps: case MoveState::falling:
      case MoveState::other_side_steps: return ends_clip(of_length_one(s_.player <= 21 ? he_.own_step : he_.step));
      default: return goes_on();
    }
  }
  void waits_two_frames() { time_.seconds = 2.0f / rate_ + time_.seconds, state_ = MoveState::standing; }
  bool runs_again() { return state_ = MoveState::running, pace_ = asks_pace(m_.now.speed_class), false; }

  bool runs_on(const Vec3& way) {
    pace_ = std::max(pace_, 0.3f);
    const float side = std::fabs(turn_), wide = gait_ > 2 ? 2.5f : 1.25f, wider = gait_ > 2 ? 2.0f : 1.0f, bend = wide + wider * ramp_up(side, 22.5f, 78.75f);
    if (side > 22.5f && bend * bend > distance_) {
      time_.on_the_way = true;
    } else if (side <= 78.75f) {
      time_.seconds = (side + side) / 6.0f / rate_ + time_.seconds;
      return false;
    }
    slows(way, 1.0f);
    return near(kCloseBy);
  }

  bool walks_on(const Vec3& way) {
    if (gait_ < 1) return waits_two_frames(), goes_on();
    const float left = std::fabs(way_between(wrapped_sum(facing_, kDirectionAngle[static_cast<size_t>(m_.now.direction)]), way_));
    if (left > 22.5f) return slows(way, ramp_up(left, 45.0f, 67.5f)), goes_on_unless_near();
    time_.seconds = left * 0.25f / rate_ + time_.seconds;
    if (!ask_.looks_elsewhere) time_.seconds = ramp_up(angle(facing_, way_), 45.0f, 112.5f) * 0.3f + time_.seconds;
    return goes_on();
  }

  bool starts_already(const Vec3& way) {
    const int32_t played = now_.played(), out = now_.cancels() > 0 ? now_.cancel_frame(now_.cancels() - 1) : now_.blend_out();
    const float off = angle(p_.facing, way_), left = played >= now_.turn_to() && played >= out ? off : angle(m_.goal, way_), across = angle(p_.facing, direction_of(way));
    if (stops_beyond(way)) return true;
    if (gait_ < 1) return state_ = MoveState::standing, goes_on_unless_near();
    const float most = off < 45.0f ? 78.75f : 45.0f;
    if (left > most || across > 45.0f) return slows(way, ramp_up(left, most, most + 22.5f)), goes_on_unless_near();
    waits_for_phase();
    time_.seconds = left * 0.125f / rate_ + time_.seconds;
    return goes_on_unless_near();
  }

  bool ends_clip(const Vec3& way) {
    const int32_t played = now_.played(), out = now_.blend_out(), cancels = static_cast<int32_t>(now_.cancels()), last = cancels > 0 ? now_.cancel_frame(static_cast<size_t>(cancels - 1)) : out;
    const int32_t third = cancels > 3 ? now_.cancel_frame(2) : out;
    const float turned_at = static_cast<float>(now_.turn_to()), across = angle(p_.facing, direction_of(way)), goal = angle(m_.goal, way_);
    const float off = across < 33.75f ? angle(way_, p_.facing) : angle(way_, direction_of(way));
    const float left = static_cast<float>(played) >= turned_at * 0.7f && played >= last ? off : goal;
    if (m_.limit * 0.1f > m_.time && goal > 45.0f) {
      if (off < 45.0f) return runs_again();
      slows(way, ramp_up(off, 45.0f, 67.5f) * 0.4f + 0.6f);
      return near(kCloseBy);
    }
    if (stops_beyond(way)) return true;
    float most = 33.75f;
    if (now_.turn_angle() == 0.0f || static_cast<float>(played) > turned_at * 0.9f) {
      const float bend = (gait_ <= 2 ? 2.0f : 4.0f) + (gait_ <= 2 ? 1.0f : 2.0f) * ramp_up(left, 22.5f, 67.5f);
      if (across < 22.5f && distance_ > bend * bend) most = gait_ <= 2 ? 67.5f : 45.0f;
    }
    if (left <= most) {
      if (m_.limit > m_.time) {
        waits_for_phase(), place_ = p_.clip_ends_at;
        if (near(kThere)) return true;
      }
      if (level(place_, ask_.place) > 1.5f && (state_ == MoveState::run_to_side_steps || state_ == MoveState::other_side_steps) && !ask_.looks_elsewhere)
        time_.seconds = ramp_up(angle(facing_, way_), 22.5f, 135.0f) * 0.5f + time_.seconds;
      time_.seconds = left * 0.125f / rate_ + time_.seconds;
      if (played < last && (gait_ != 3 || played < third)) {
        const Vec3& v = he_.step;
        const float kmh = kmh_from(std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z), rate_);
        gait_ = kmh < 5.0f ? 0 : kmh < 11.0f ? 1 : 2;
      }
    } else {
      if (m_.limit > m_.time) time_.seconds = (1.0f / rate_ + (m_.limit - m_.time)) + time_.seconds, place_ = p_.clip_ends_at;
      slows(way, ramp_up(left, 45.0f, 67.5f) * 0.4f + 0.6f);
      if (near(kThere)) return true;
    }
    if (near(kThere)) return true;
    pace_ = gait_ == 3 ? (asks_pace(2) + highest_) * 0.5f : asks_pace(gait_);
    return false;
  }

  // 0x140705BF0
  bool starts() {
    float metres = 0, seconds = 0;
    if (state_ == MoveState::starting) {
      const float share = 1.0f - std::min(1.0f, m_.time / m_.limit);
      metres = share * m_.start_way, seconds = share * m_.start_seconds;
    } else if (state_ > MoveState::turning_on_the_spot && state_ != MoveState::standing_differently) {
      return false;
    } else if (ask_.looks_elsewhere) {
      const float pace = std::min(asks_pace(std::clamp(asked_, 0, 1)), highest_), even = speed_of_pace(pace, body_) * 0.15f;
      seconds = 0.15f, metres = even - even * 0.5f, pace_ = pace;
    } else {
      const int32_t clip = clip_for(kWalkStartRows, turn_);
      seconds = seconds_of(clip, 1), metres = metres_of(clip, 1);
      pace_ = asked_ == 2 ? 0.3f : asked_ == 3 ? 0.5f : asks_pace(asked_);
    }
    rest_ = rest_ - metres;
    if (rest_ < 0.0f) {
      time_.seconds = distance_ / metres * seconds + time_.seconds;
      return there();
    }
    time_.seconds = seconds + time_.seconds;
    if (state_ == MoveState::starting) pace_ = gait_ == 1 || gait_ == 2 ? 0.5f : m_.now.speed_class == 1 ? 0.3f : asks_pace(gait_);
    return false;
  }

  // 0x140705F50
  bool stops() {
    const float look = direction(ask_.place, ask_.then_faces);
    const int32_t clip = asked_ == 2 ? row_clip(1410, angle(way_, look)) : clip_for(kStopRows, angle(way_, look));
    const float seconds = seconds_of(clip, 0), metres = metres_of(clip, 0);
    if (metres > rest_) return time_.seconds = rest_ / metres * seconds + time_.seconds, there();
    rest_ = rest_ - metres, time_.seconds = seconds + time_.seconds;
    return false;
  }

  // 0x1407057F0: up to a run, from there to a sprint, and on at that speed.
  void runs() {
    const Change first = asked_ > 2 && speed_of_pace(pace_, body_) - speed_of_pace(paced(2), body_) > kNothing ? Change{} : change(pace_, paced(std::min(asked_, 2)));
    const Change second = asked_ > 2 ? change(std::max(pace_, 0.6f), paced(asked_)) : Change{};
    const float more = asked_ > 2 ? second.more : first.more, even = asked_ > 2 ? second.even : first.even;
    for (const Change& c : {first, second}) {
      if (c.metres > rest_) {
        const float share = rest_ / c.metres;
        time_.seconds = (more < 0.0f ? share * (1.2f - ramp_up(share, 0.0f, 0.8f) * 0.2f) : share) * c.seconds + time_.seconds;
        there();
        return;
      }
      rest_ = rest_ - c.metres, time_.seconds = c.seconds + time_.seconds;
    }
    if (even > 0.0f) time_.seconds = rest_ / even + time_.seconds;
  }
  struct Change { float seconds = 0, metres = 0, more = 0, even = 0; };   // of pace. more: than `even`, his speed at the end
  Change change(float from, float to) const {
    Change c;
    c.even = speed_of_pace(to, body_), c.more = speed_of_pace(from, body_) - c.even;
    if (std::fabs(c.more) < kNothing) c.more = 0.0f;
    c.seconds = seconds_to_change(s_.runner, to, from, highest_, rate_);
    c.metres = c.seconds * c.more * 0.5f + c.seconds * c.even;
    return c;
  }
  float paced(int32_t speed_class) const { return std::min(ask_.looks_elsewhere && asked_ == 2 ? 0.5f : asks_pace(speed_class), highest_); }

  int32_t row_clip(int32_t row, float turn) const { return s_.animation.choices.at(row, kDirectionColumn[static_cast<size_t>(direction_index(turn))]).clip; }
  int32_t clip_for(const RowsByPace& rows, float turn) const { return row_clip(rows[static_cast<size_t>(asked_)][kStyle], turn); }
  // Until a clip may be left, at its place of this number or the last one it has. 0x1406E7920, 0x1406E7730
  float seconds_of(int32_t clip, size_t number) const {
    if (clip >= anim::kNoClip) return 0.0f;
    const auto cancels = s_.animation.info.cancels.of(clip);
    const int32_t frame = cancels.empty() ? s_.animation.info.ends.at(clip).blend_out : cancels[std::min(number, cancels.size() - 1)].frame;
    return static_cast<float>(now_.frame_of(frame)) / rate_ / playback_;
  }
  float metres_of(int32_t clip, size_t number) const {
    if (clip >= anim::kNoClip) return 0.0f;
    const auto cancels = s_.animation.info.cancels.of(clip);
    const anim::Point& way = cancels.empty() ? s_.animation.info.ends.at(clip).way_at_blend_out : cancels[std::min(number, cancels.size() - 1)].way;
    const float x = way.x * 0.01f, z = way.z * 0.01f;
    return std::sqrt(z * z + x * x) * body_;
  }

  int32_t action() const { return s_.action; }

  const Reacher& he_;
  const ReachQuestion& ask_;
  const MoveSituation& s_;
  const PlayerMovement& p_;
  const MoveMemory& m_;
  const ClipTimes now_;
  const float rate_, body_, highest_, playback_;

  // How far the estimate has come.
  ReachTime time_;
  Vec3 place_;
  float facing_, way_ = 0, turn_ = 0;
  float distance_ = 0;       // to the place: squared until the phase he is in is over, then metres
  float rest_ = 0;           // metres still to go
  MoveState state_;
  int32_t gait_, asked_;     // speed classes: that he has, and that he is asked for
  float pace_;
};
}  // namespace

Reacher reacher(const MatchState& state, const MoveSituation& around) {
  const auto i = static_cast<size_t>(around.player);
  return {.around = around, .motion = state.motion[i], .step = mean_step(state.bodies[i], 1), .own_step = around.players[i].expected_step(around.match.rate), .touch = state.actions[i].touch,
          .touched_last = state.control.touch_player == around.player, .since_touch = around.match.frame - state.control.touch_frame};
}

std::optional<ReachTime> time_to_reach(const Reacher& he, const ReachQuestion& question) {
  const PitchMeasures& pitch = he.around.match.pitch;
  const auto near_pitch = [&](const Vec3& place) { return std::fabs(place.x) <= pitch.goal.line + 20.0f && std::fabs(place.z) <= pitch.half_width + 20.0f; };
  if (!near_pitch(he.motion.position) || !near_pitch(question.place)) return {};
  return Estimate(he, question).result();
}

}  // namespace pes::match
