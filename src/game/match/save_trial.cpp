#include "match/save_trial.h"

#include <algorithm>
#include <cmath>

#include "match/ball_reach.h"
#include "match/player_move_rules.h"
#include "match/save_kick.h"
#include "match/save_start.h"

namespace pes::match {
namespace {

using math::turned;
using math::wrapped_degrees;
using enum SaveFlag;

constexpr float kBallRadius = 0.10868593f, kTwoRadii = 0.21737187f, kThreeRadii = 0.3260578f, kFourRadii = 0.43474373f;   // metres
constexpr int32_t kNever = BallPath::kPoints - 1;
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
float to_ball(const SaveSituation& s) { return wrapped_degrees(s.from_ball + 180.0f); }

// Whether the movement that has been found suits the ball. One rule that says no is enough.
class Suits {
 public:
  Suits(const SaveSituation& situation, const SaveTrialView& view, const SaveChoice& choice, bool out_of_run)
      : s(situation), v(view), c(choice), out_of_run_(out_of_run), rate_(static_cast<int32_t>(s.rate)), down_(has(c.flags, from_ground)), kmh_(ball_kmh(s, 0)),
        reach_(c.wanted.reach), height_(c.wanted.height), depth_(c.wanted.depth), start_(c.ball_from_start), ball_(c.ball_after_step), x_(std::fabs(ball_.x)) {}

  bool search_result() const {   // 0x14075CF50
    if (timing() || (down_ && !has(c.flags, turns_away) ? from_the_ground() : reach_ <= 0 && depth_ <= 1 && s.clip == 2013)) return false;
    if (s.kind != SaveKind::deflects && out_of_run_ && !has(c.flags, runs_across)) return false;
    bool refused = false;
    switch (s.kind) {
      case SaveKind::scoops_out: refused = scoop(); break;
      case SaveKind::snaps_under: refused = snap(); break;
      case SaveKind::punches: refused = punch(); break;
      case SaveKind::catches: refused = catching(); break;
      case SaveKind::deflects: refused = deflection(); break;
      case SaveKind::blocks: break;
    }
    return !refused && !far_ahead() && !turned_wrongly();
  }

  bool movement(const SavePace& pace) const {   // 0x14075CDB0
    const bool catches = s.kind == SaveKind::catches, reacts = s.kind == SaveKind::blocks;
    if (catches && std::fabs(c.target.y - ball_from_body(s.animation, c.clip, has(c.flags, mirrored), 0, s.body).y) > 0.4f) return false;
    const bool beside = depth_ == 1 && (catches || s.kind == SaveKind::deflects || s.kind == SaveKind::scoops_out), ahead = depth_ == 2 && catches && !s.close;
    if ((beside || ahead) && ball_.z > (reach_ > 0 ? 3.0f : ahead ? 2.8f : 2.5f)) return false;
    if (!s.late_block && !reacts && pace.wanted > pace.most + 0.6f) return false;
    if (down_ || (catches && (s.other_close || s.at_pace))) {
      const float more = reacts ? 0.4f : 0.2f;
      if (pace.least - more > pace.wanted || pace.wanted > more + pace.most) return false;
    }
    return !(ball_.z > 5.5f) && !(ball_.z < -3.0f);
  }

 private:
  // Where the ball is now for him as he stands after the step.
  Vec3 seen_now() const { return turned(s.ball.point(0).position - s.place, -(c.step.frames <= 0 ? s.begins_facing : c.step.facing)); }
  bool goes_wide() const {
    if (!(ball_.z > s.body * 2.2f) && !(x_ > s.body * 2.3f)) return false;
    if (s.opponent_time <= rate_ / 2) return false;
    const Vec3& out = s.ball.point(frame_out()).position;
    return s.half_length > std::fabs(out.x) || std::fabs(out.z) > s.goal_half;
  }
  // The frame in which the ball leaves the pitch, if that is within a second and before an opponent has it. 0x1407516E0
  int32_t frame_out() const {
    if (v.ball_dead) return 0;
    for (int32_t n = 0; n < std::min(rate_, s.opponent_time); ++n)
      if (const Vec3& at = s.ball.point(n).position; std::fabs(at.x) - v.pitch.goal.line > kBallRadius || std::fabs(at.z) - v.pitch.half_width > kBallRadius) return n;
    return kNever;
  }

  bool timing() const {
    if (s.restart == 6 && s.close) return true;
    if (c.step.frames > s.until && !s.late_block) return true;
    if (c.step.frames <= 0 && reach_ >= 5) return true;
    return c.clip != anim::kNoClip && s.kind != SaveKind::blocks && !has(c.flags, SaveFlag::late_block) && !down_ && c.step.frames + c.touch_frame > rate_ / 6 + s.until;
  }

  bool from_the_ground() const {
    if (s.until >= rate_ || height_ >= 8 || std::fabs(c.off.z) > 1.0f || std::fabs(c.off.x) > 1.0f) return true;
    if (s.far_from_ball < 0.8f && angle(to_ball(s), s.facing) > 110.0f) return true;
    return s.kind == SaveKind::deflects && ball_.z < -0.3f && std::fabs(ball_.z) * 0.5f > x_;
  }

  bool slow_to_begin() const { return c.step.least + rate_ / 4 < c.step.frames; }
  bool beside_in_time(float behind, float ahead) const { return depth_ != 1 || has(c.flags, turns_first) || !(start_.z < behind || start_.z > ahead); }

  bool scoop() const {
    if (slow_to_begin()) return true;
    if (!s.more_ways && scoop_misplaced()) return true;
    if (one_of(c.clip, {1541, 1550}) && (height_ == 1 || (height_ == 0 && kmh_ > 60.0f))) return true;
    return goes_wide();
  }
  bool scoop_misplaced() const {
    if (depth_ >= 2 && !down_ && one_of(c.clip, {1627, 1628, 1630}) && angle(s.facing, wrapped_degrees(s.from_own_goal + 180.0f)) > 60.0f) return true;
    if (reach_ >= 1) {
      if ((ball_.z > 0.5f && !down_) || (ball_.z < -1.3f && x_ < 1.0f)) return true;
      if (reach_ == 1 && height_ <= 6) {
        const float aside = seen_now().x;
        if (ball_.x >= 0.0f ? !(aside >= 0.1f) : !(aside <= -0.1f)) return true;
        if (c.from_flight >= 0.0f ? !(ball_.x >= 0.0f) : !(ball_.x <= 0.0f)) return true;
      }
      return kmh_ > 40.0f && 180.0f - std::fabs(c.from_flight) > 20.0f && (reach_ == 1 ? 60.0f : 50.0f) > angle(direction(s.begins, c.target), s.ball_flight);
    }
    if (x_ > 3.0f) return true;
    if (c.clip == 1568 && !(s.ball.point(0).position.y <= s.body * 0.3f)) return true;
    if ((within(c.clip, 1569, 1570) || within(c.clip, 1627, 1628)) && !(kmh_ <= 60.0f)) return true;
    if (depth_ < 2 || c.nearest == anim::kNoClip) return false;
    if (std::fabs(c.off.x) > s.body * 0.6f || std::fabs(c.off.z) > s.body * 0.7f) return true;
    return std::fabs(c.from_flight) < 35.0f && height_ <= 4 && turned(s.ball.point(0).position - s.begins, -s.begins_facing).z < 0.0f;
  }

  bool snap() const {
    if (((height_ > 0 || reach_ > 4) && height_ <= 3) || reach_ >= 5 || height_ >= 11) return true;
    const float runs = kmh_from(level({}, s.step), s.rate);
    return runs > 16.0f || (depth_ == 0 && runs < 5.0f) || !beside_in_time(-3.0f, 2.0f) || ball_.z > 2.0f;
  }

  bool punch() const {
    if (height_ >= 11 && reach_ > 0) return true;
    if (depth_ != 0 ? !(start_.z <= 4.0f) : height_ <= 6 || !(start_.z <= 3.0f)) return true;
    return (reach_ == 0 && std::fabs(start_.x) > 2.0f) || s.ball.drops.frames[0] < c.until;
  }

  bool catching() const {
    const bool high_dive = (height_ >= 10 && reach_ >= 3) || reach_ >= 5;
    if (depth_ == 2 ? reach_ == 0 && (std::fabs(start_.x) > 1.1f || start_.z > 4.0f || c.off.z > 0.6f) : std::fabs(ball_.z) > 3.0f) return true;
    if (s.other_close) {
      const Vec3 now = seen_now();
      if ((std::fabs(now.x) > 5.0f && now.z < 5.0f) || now.z < 0.0f || s.since_touch + s.now <= rate_ / 4) return true;
      if (reach_ == 0 && x_ > 0.8f) return true;
    }
    if ((s.close || s.other_close) && kmh_ > 80.0f) return true;
    if (!beside_in_time(-3.0f, 4.0f)) return true;
    if (depth_ == 0 && reach_ == 0 && height_ == 0 ? !(kmh_ <= 50.0f) : height_ >= 2 && depth_ == 1 && !(ball_.z >= -1.5f)) return true;
    if ((reach_ >= 4 || height_ >= 10 || (reach_ >= 3 && height_ >= 8)) && kmh_ > 75.0f) return true;
    if (reach_ <= 3 && depth_ == 1 && ball_.z > 2.5f) return true;
    if (kmh_ > 80.0f && reach_ > 3 && c.off.z > 0.4f) return true;
    if (reach_ == 0 && depth_ == 2 && ball_.z < 0.6f) return true;
    if (depth_ == 1 && ((height_ >= 11 && std::fabs(ball_.z) > 3.0f) || (high_dive && (c.ball_turned.z > 0.8f || kmh_ > 70.0f)))) return true;
    // He does not catch a ball right under the bar.
    const GoalFrame& goal = v.pitch.goal;
    return std::fabs(c.target.x) > goal.line - goal.bar_thickness && goal.half_width > std::fabs(c.target.z) && std::fabs(goal.height - c.target.y) < kBallRadius;
  }

  bool deflection() const {
    const int32_t frames = c.step.frames;
    if (slow_to_begin() || !beside_in_time(-3.0f, 3.0f)) return true;
    if (c.clip == 1616 && (s.half_length - 1.5f > std::fabs(c.target.x) || (frames > 0 && c.step.least < frames) || rate_ / 5 + s.until <= frames + c.touch_frame)) return true;
    if (depth_ == 1 && height_ >= 11 && std::fabs(ball_.z) > 3.0f) return true;
    if (frames > 0 && c.step.least + 1 < frames && c.off.z > 0.3f && ball_.z > 0.3f && kmh_ < 50.0f) return true;
    return goes_wide();
  }

  // The dives that bring him far off his line.
  bool far_ahead() const {
    const bool running = one_of(c.clip, {3670, 3878, 3954, 3955, 3956});
    if (!running && !within(c.clip, 1627, 1635)) return false;
    if (ball_.z > s.body * 3.0f) {
      const int32_t out = frame_out();
      if (s.opponent_time > rate_ / 2 && (std::fabs(s.ball.point(out).position.z) > s.goal_half + 1.0f || out > 3 * rate_)) return true;
      if (static_cast<uint32_t>(s.opponent_time) < static_cast<uint32_t>(c.until - rate_ / 10)) return true;
    }
    return running && c.ahead_kmh < 8.0f;
  }

  bool turned_wrongly() const {
    if (out_of_run_ && !has(c.flags, at_feet) && height_ >= 10) return true;
    if (c.step.clip == 1933 && std::fabs(math::turn(c.wanted_facing, c.step.facing)) > 90.0f) return true;
    if (reach_ >= 5 && s.kind != SaveKind::catches && has(c.flags, turns_first)) return true;
    return c.manner == 3 && s.kind == SaveKind::deflects && std::fabs(math::turn(c.wanted_facing, s.begins_facing)) > 100.0f;
  }

  const SaveSituation& s;
  const SaveTrialView& v;
  const SaveChoice& c;
  const bool out_of_run_;
  const int32_t rate_;
  const bool down_;                      // he is still on the ground
  const float kmh_;                      // the ball's, now
  const int32_t reach_, height_, depth_;
  const Vec3 &start_, &ball_;            // the ball when he meets it: seen from now, and once he has turned and made the step
  const float x_;
};

// Whether his present movement lets go of him for that save. 0x14074BF50
bool lets_go(const SaveSituation& s, const SaveTrialView& v, const SaveChoice& c) {
  const auto cancels = s.animation.info.cancels.of(s.clip);
  const auto frames_of_clip = [&](size_t n) { return n < cancels.size() ? anim::match_frames(cancels[n].frame, 1.0f, s.rate) : 0; };
  const auto part = [&](float of_second) { return static_cast<int32_t>(s.rate * of_second + 0.5f); };
  const bool left = has(c.flags, mirrored), same = left == s.mirrored, down = is_down_clip(s.clip);
  const float ran = s.clip_seconds;
  const int32_t reach = c.wanted.reach, height = c.wanted.height;
  const auto low = [&](float head, float pelvis) { return s.body * head > s.head_at.y || s.body * pelvis > v.pelvis; };

  bool leaves = s.saving;
  if (s.clip == 2021) {
    leaves = true;
    if (ran < 0.5f || c.wanted.depth > 1 || s.kind == SaveKind::catches) return false;
    if (reach >= 1 && (s.mirrored ? c.ball_after_step.x > 0.0f : c.ball_after_step.x < 0.0f)) return false;
  }
  if (s.restart == 6 && down) leaves = true;
  if (!leaves) return true;
  if (v.holds_ball) return false;
  if (down && has(c.flags, turns_away) && s.clip != 2987) return true;

  // On his feet again after a movement: he has to stand high enough for the ball, and still.
  const auto stands = [&] {
    if (std::fabs(kmh_from(turned(s.step, against(s.facing)).z, s.rate)) > 11.0f) return false;
    if (low(0.6f, 0.4f)) return height <= 3 && reach >= 1;
    return !low(0.8f, 0.5f) || height <= 6;
  };
  const int32_t first = frames_of_clip(0);
  switch (s.clip) {
    case 2014: return ran > 0.2f && stands();
    case 2015: case 2016: case 2018: case 2022: return ran > 0.3f && stands();
    case 2019:
      if (ran <= 0.7f) return false;
      if (same || reach == 0 || ran > 0.9f) return stands();
      break;
    case 2023: return ran > 1.0f && stands();
    case 2987:
      if (ran <= 0.4f) return false;
      break;
    default: break;
  }
  if (!down && s.frame >= first && s.clip != 2013 && s.clip != 1738) return (same || reach == 0) && stands();

  if (!s.near_ground || (s.clip == 2013 && ran > 0.2f)) {
    if (height >= 8 ? s.frame < frames_of_clip(cancels.size() - 1) - part(0.1f) || low(1.0f, 0.5f) : height >= 5 && low(0.7f, 0.4f)) return false;
    if (same) {
      if (reach != 0 || ran > 0.1f) return true;
    } else {
      if (down && s.frame > first - part(0.2f) && reach <= 4) return true;
      if (!cancels.empty() && s.frame >= first) return true;
      if (low(1.0f, 0.5f)) return false;
    }
  }
  if (!has(c.flags, from_ground)) return false;
  if (one_of(s.clip, {1984, 1987, 2010}) && ran > 0.3f && 0.70000005f > ran) return false;
  if (s.kind != SaveKind::catches && s.kind != SaveKind::blocks && ((s.kind != SaveKind::scoops_out && c.manner != 6) || has(c.flags, parries_low))) {
    if (has(c.flags, parries_low) && same) return true;
    if (s.kind != SaveKind::deflects || (same && reach != 0)) return false;
    return c.ball_after_step.x <= 0.0f ? left : !left;
  }
  return same || s.frame >= first - part(0.2f);
}

// Whether a ball that he catches would leave his area with him, or is over a line already. 0x14074CA30
bool leaves_area(const SaveSituation& s, const PitchMeasures& pitch, const Vec3& meets, const SaveStart& start, float facing) {
  const Vec3 end = meets + turned(way_to_let_go(s.animation, start.clip, start.mirrored != 0, s.body), facing);
  const float x = std::fabs(meets.x), z = std::fabs(meets.z), end_x = std::fabs(end.x), end_z = std::fabs(end.z), line = pitch.goal.line, side = pitch.penalty_area_half_width;
  if (pitch.penalty_area_x + kBallRadius > x || z > side - kBallRadius || x > line) return true;
  if (pitch.penalty_area_x - kFourRadii > end_x || end_z > side + kFourRadii || end_x > line + kFourRadii) return true;
  if (end_x > line + kBallRadius && end.y > s.body + s.body) return true;
  const bool out = std::fabs(s.ball.point(0).position.x) > line + kBallRadius;
  if (x <= line - kThreeRadii) return out;
  if (x > line - kTwoRadii && std::fabs(meets.y) > pitch.goal.height && pitch.goal.half_width + kTwoRadii > z) return true;
  if (z > pitch.goal.half_width && pitch.goal.half_width - 0.5f > std::fabs(s.place.z) && std::fabs(s.place.x) > line - 1.0f) return true;
  return out;
}

// Whether the ball that he parries would go into his own goal.
bool into_goal(const SaveSituation& s, const PitchMeasures& pitch, const SaveChoice& c, const SaveStart& start, const SavePace& pace, float parried_to) {
  const GoalFrame& goal = pitch.goal;
  if (!s.late_block && c.wanted.reach >= 1) {
    const float far = (goal.line - std::fabs(s.meets.x)) * 1.5f;
    Vec3 at = s.meets;
    go(at, parried_to, far);
    if (std::fabs(at.x) > goal.line - 0.1f && ((pace.least + pace.most) * 0.5f > start.play_speed ? goal.half_width + 0.4f : goal.half_width) > std::fabs(at.z)) return true;
    go(at, parried_to, far);
    if (std::fabs(at.x) > goal.line && goal.half_width > std::fabs(at.z)) return true;
  }
  return within(c.clip, 1569, 1570) && std::fabs(s.meets.x) > goal.line - 0.5f;
}

}  // namespace

bool breaks_off_run(const SaveSituation& s) {
  const Vec3 step = turned(s.step, -s.begins_facing);
  const float aside = kmh_from(std::fabs(step.x), s.rate), ahead = kmh_from(std::fabs(step.z), s.rate), least = ahead > 13.5f ? 90.0f : 105.0f;
  if (s.saving) return s.meets_now && angle(direction(s.begins, *s.meets_now), direction(s.begins, s.meets)) >= least;
  if (!(aside >= 8.0f) && !(s.late_block && ahead >= 13.5f)) return false;
  const float way = math::direction_degrees(s.step), across = std::fabs(math::turn(s.begins_facing, way));
  if (!(across < 135.0f) || !(across > (s.late_block ? 40.0f : 45.0f))) return false;
  return angle(way, direction(s.begins, s.meets)) >= least;
}

SaveTrial try_save(const SaveSituation& s, const SaveTrialView& v) {
  const bool reacts = s.kind == SaveKind::blocks;
  SaveTrial t{.why_not = reacts ? 0 : s.seen.why_not, .spare = s.until - s.now};
  if (reacts) t.spare = std::max(1, t.spare);
  if (t.why_not == 0 && s.kind == SaveKind::snaps_under && s.own_touch) t.why_not = kNoSuchSave;
  if (t.why_not != 0) {
    t.spare -= static_cast<int32_t>(s.rate * 24.0f / 60.0f + 0.5f);
    return t;
  }
  if (t.spare <= 0) {
    t.why_not = kNoSuchSave;
    return t;
  }

  t.out_of_run = breaks_off_run(s);
  const SaveChoice c = find_save(s, t.out_of_run, false);
  const Suits suits(s, v, c, t.out_of_run);
  t.wanted = c.wanted, t.meets_elsewhere = c.manner == 8;
  bool refused = c.cannot || !suits.search_result();
  Vec3 meets = s.meets;
  if (t.meets_elsewhere) {
    refused = refused || level(s.meets, c.target) > 3.0f || s.meets.y > 2.0f || std::fabs(s.place.z) > std::fabs(c.target.z) ||
              std::fabs(math::turn(direction(s.place, s.meets), direction(s.place, c.target))) > 30.0f;
    meets = c.target;
  }
  t.why_not = kNoSuchSave;
  if (refused) {
    t.clip = c.nearest, t.step_clip = c.step.clip;
    return t;
  }
  if (!lets_go(s, v, c) || c.clip == anim::kNoClip) return t;
  t.clip = c.clip, t.step_clip = c.step.clip, t.ball = c.ball_after_step;
  const SavePace pace = save_pace(s, c);
  if (!suits.movement(pace)) return t;

  const SaveStart start = start_save(s, c);
  const int32_t steps = c.step.frames, touch = static_cast<int32_t>(static_cast<float>(anim::match_frames(s.animation.info.touches.at(c.clip).frame, start.play_speed, 60.0f)) * s.rate / 60.0f + 0.5f);
  t.hands = start.hands, t.spare -= steps + touch, t.frames = steps + touch;
  const float turned_to = (steps != 0 ? c.step.facing : s.begins_facing) + start.turn;
  t.why_not = 0;
  if (!reacts) {
    if (s.kind == SaveKind::catches && leaves_area(s, v.pitch, meets, start, wrapped_degrees(turned_to))) {
      t.why_not = kLeavesArea;
    } else if (!start.reaches) {
      t.why_not = s.late_block && c.manner == 3 && start.reason == 8 ? kNoSuchSave : start.reason;
    } else if (t.spare == 0) {
      if (pace.wanted > pace.most && !s.late_free) t.spare = -1;
      else if (!(pace.least <= pace.wanted)) t.spare = 1;
    }
  }
  t.can = t.spare == 0 && t.why_not == 0;

  if (s.kind != SaveKind::catches) {
    const anim::Touch now = s.animation.info.touches.at(s.clip, static_cast<size_t>(v.touch));
    const SaveWay way = way_of_save({.ball = s.ball, .pitch = v.pitch, .kind = s.kind, .clip = c.clip, .early = static_cast<float>(now.frame) / 30.0f - 1.0f / s.rate * 0.8f >= s.clip_seconds,
                                     .place = s.place, .facing = s.facing, .to_own_goal = wrapped_degrees(s.from_own_goal + 180.0f), .to_other_goal = wrapped_degrees(s.from_other_goal + 180.0f),
                                     .ability_35 = s.ability_35, .rate = s.rate});
    t.parried_to = wrapped_degrees(wrapped_degrees(turned_to + (start.mirrored != 0 ? way.side * -1.0f : way.side)));   // twice in the original, too
    if (into_goal(s, v.pitch, c, start, pace, t.parried_to)) t.can = false, t.why_not = kNoSuchSave;
  }
  t.speed = pace.wanted, t.steps_first = c.wanted.reach >= 5 ? std::optional(c.step.clip != anim::kNoClip) : std::nullopt;
  t.awkward = t.can && ((steps > 0 && std::fabs(c.turn) > 165.0f && steps == c.step.least) || has(c.flags, from_ground) || save_clip(c.clip)->group == 34);
  return t;
}

}  // namespace pes::match
