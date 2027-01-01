#include "match/duel_run.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/pitch_math.h"

namespace pes::match {
namespace {

constexpr int32_t kPushesAside = 3309, kTurnsAway = 2290;

constexpr bool on_ground(int32_t action) { return action == 16 || action == 17; }
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
Vec3 seen(const Vec3& v, float facing) { return math::turned(v, math::wrapped_degrees(facing * -1.0f)); }

// Clips that are versions of one movement: he does not change from one to the other in the middle.
constexpr int32_t movement(int32_t clip) {
  if (clip == 2280 || clip == 2286 || within(clip, 3836, 3840) || within(clip, 3844, 3845)) return 1;
  if (clip == 2291 || within(clip, 3846, 3850)) return 2;
  return within(clip, 3841, 3843) ? 3 : 0;
}

class Run {
 public:
  Run(const DuelSituation& situation, const DuelNow& now, const anim::AnimationData& animation, MatchRandom& random, const Led& led)
      : s(situation), now(now), info(animation.info), animation(animation), random(random), led(led), speed(now.play_speed) {}
  DuelOutcome frame();

 private:
  DuelSituation s;
  const DuelNow& now;
  const anim::MotionInfo& info;
  const anim::AnimationData& animation;
  MatchRandom& random;
  const Led& led;
  DuelOutcome out;
  DuelBody& own = s.own;
  float speed;

  const Vec3& ball(int32_t frames) const { return s.ball.point(frames).position; }
  int32_t second() const { return static_cast<int32_t>(s.rate); }
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, s.rate); }
  int32_t ends() const { return frame_of(info.ends.at(own.clip).blend_out); }
  bool can_be_left() const { return !info.cancels.of(own.clip).empty(); }
  int32_t leaves_at() const { return frame_of(info.cancels.at(own.clip, 0).frame); }
  float ball_heads() const { return math::direction_degrees(s.ball.step(1, s.rate)); }
  float ball_kmh(int32_t step) const { return kmh_from(level({}, s.ball.step(step, s.rate)), s.rate); }
  bool arrives_with_ball_gone() const { return own.work == 5 && angle(ball_heads(), own.ball_way) > 90.0f && ball_kmh(2) > 10.0f; }
  DuelSituation against(const DuelBody& other) const { DuelSituation his = s; his.other = other; return his; }

  bool may_touch() const;
  bool leaner_lets_go() const;
  bool owner_lets_go(const Vec3& place) const;

  void start(DuelMove move);
  void next_round(bool new_version = false);
  void turn_towards(float way, float seen_from, float per_second, float least);
  float turn_with_clip(float to, int32_t left, float per_second) const;
  Vec3 share_of_way(const Vec3& place, int32_t until) const;
  int32_t frames_until(int32_t frame) const { return static_cast<int32_t>(static_cast<float>(frame - own.frame) / speed + 0.5f); }

  Vec3 pushed_along() const;
  DuelMove walk() const;
  DuelMove get_between(const Vec3& wanted);
  void leans(bool on_owner);
  void ahead();
  void gets_between();
  void shields();
  void meets();
  void breaks_away();
  void shields_again();
};

bool Run::may_touch() const {
  return s.constants.touches > 0 && (own.duel_step == 6 || within(own.duel_step, 11, 15)) && !s.hurries && now.touches < s.constants.touches;
}

bool Run::leaner_lets_go() const {                   // 0x14077B1F0
  if (now.reaction > 0) {                            // he has not seen yet what happened to the ball: stays with the nearest one, touched or not
    if (s.other.player > 21) return false;
    const Vec3 at = seen(s.other.place - own.place, own.facing);
    return std::fabs(at.x) > 1.5f || at.z < -0.1f || at.z > 1.5f;
  }
  const DuelBody& him = now.touched;
  if (!own.in_contact || !now.in_play || him.player > 21) return true;
  const float way = direction(own.place, s.wanted);
  float least = 360.0f;
  for (const Vec3* part : {&him.place, &him.right_foot, &him.left_foot, &him.hand, &him.other_hand}) least = std::min(least, std::fabs(math::turn(way, direction(own.place, *part))));
  if (still_on_the_way(own, s.wanted) && least > 60.0f) return true;
  const Vec3 to = seen(him.place - own.place, own.body_facing);
  if (std::fabs(to.x) > 1.5f || to.z < -0.1f || to.z > 1.5f || angle(own.facing, him.facing) > 120.0f || arrives_with_ball_gone()) return true;
  return kmh_from(level({}, him.expected), s.rate) > 19.0f || (s.owner != him.player && on_ground(him.action));
}

bool Run::owner_lets_go(const Vec3& place) const {   // 0x1407788E0
  if (!now.in_play) return true;
  if (own.work == 43) return level_squared(own.place, s.other.place) > 2.25f;   // that work: going for the ball (guess)
  DuelSituation again = s;
  again.wanted = place, again.pressed = false, again.hurries = false;
  if (int32_t way = 0; first_duel_step(again, way) != DuelStep::none) return false;
  const DuelBody& him = now.touched;
  if (!own.in_contact || him.player > 21) return true;
  const bool leaned_on = own.work == 5 && him.action == kDuel && (within(him.duel_step, 1, 2) || within(him.duel_step, 7, 8));
  if (!may_touch() && !leaned_on && still_on_the_way(own, place) && angle(direction(own.place, place), direction(own.place, him.place)) > 45.0f) return true;
  const Vec3 to = seen(him.place - own.place, own.facing);
  Vec3 before_him = him.place;
  go(before_him, him.body_facing, 1.0f);
  if (std::fabs(to.x) > 1.5f || to.z < -1.5f || to.z > 0.0f || angle(own.facing, him.facing) > 80.0f || level_squared(before_him, own.place) > 1.21f) return true;
  if (s.owner == own.player && level_squared(own.place, ball(frames_of(10.0f, s.rate))) > 4.0f) return true;
  if (on_ground(him.action) || him.action == 20 || arrives_with_ball_gone()) return true;
  if ((own.duel_step == 6 || within(own.duel_step, 11, 15)) && now.since_touch < own.frame && !(s.last_touch == own.player && within(now.touch_kind, 6, 7))) return true;
  // Half a second in the struggle with the ball at his feet is enough.
  return within(own.duel_step, 11, 13) && static_cast<float>(own.close_frames) >= s.rate * 0.5f && own.ball_distance < 0.75f * 0.75f;
}

void Run::start(DuelMove move) {
  own.clip = move.clip, own.mirrored = move.mirrored, own.frame = 0, own.duel_step = static_cast<int32_t>(move.step), speed = move.play_speed;
  out.starts = move;
}

void Run::next_round(bool new_version) {
  if (own.frame < ends()) return;
  start({.step = static_cast<DuelStep>(own.duel_step), .clip = new_version ? any_version(own.clip, random) : own.clip, .mirrored = own.mirrored});
}

void Run::turn_towards(float way, float seen_from, float per_second, float least) {
  const float off = math::turn(seen_from, way), most = per_second / s.rate;
  if (std::fabs(off) > least) out.facing = math::wrapped_degrees(own.facing + std::clamp(off, -most, most));
}

// The clip's own turn goes on; what it leaves to `to` is spread over the frames that are left.
float Run::turn_with_clip(float to, int32_t left, float per_second) const {
  const anim::BodyTurn turn = info.turns.at(own.clip);
  const float from = static_cast<float>(frame_of(turn.from)), over = static_cast<float>(frame_of(turn.to)), played = static_cast<float>(own.frame);
  const float whole = static_cast<float>(turn.angle) * (own.mirrored ? -1.0f : 1.0f), most = per_second / s.rate;
  const float share = from >= played ? 1.0f : played >= over ? 0.0f : (played - over) / (from - over);
  const float rest = math::turn(math::wrapped_degrees(own.facing + whole * share), to) / static_cast<float>(left);
  const float own_turn = played >= from && played <= over ? whole / static_cast<float>(frame_of(turn.to - turn.from)) : 0.0f;
  return math::wrapped_degrees(math::wrapped_degrees(own.facing + own_turn) + std::clamp(rest, -most, most));
}

Vec3 Run::share_of_way(const Vec3& place, int32_t until) const {
  const int32_t frames = frames_until(until) - 1;
  const float parts = frames <= second() ? std::max(1.0f, static_cast<float>(frames)) : static_cast<float>(second());
  const Vec3 way = place - own.place;
  return {way.x / parts + own.place.x, way.y / parts + own.place.y, way.z / parts + own.place.z};
}

void Run::leans(bool on_owner) {
  if (leaner_lets_go()) { out.over = true; return; }
  next_round(true);
  const DuelSituation with = against(now.standing);
  bool runs_on = false;
  const Vec3 place = leaning_place(with, runs_on);
  if (on_owner && runs_on && s.hurries) { out.over = true; return; }
  const DuelMove move = leaning_move(with, place, on_owner, random);
  const int32_t kind = movement(move.clip);
  if (!(kind != 0 && kind == movement(own.clip)) && (move.clip != own.clip || move.mirrored != own.mirrored)) start(move);
  led(place, out.starts);
  if (!on_owner) turn_towards(math::wrapped_degrees(own.ball_way + 180.0f), own.facing, 60.0f, 20.0f);
  else if (s.other.player <= 21) turn_towards(direction(own.place, ball(1)), own.body_facing, 120.0f, 20.0f);
}

// Each of the two who lean on each other pushes where he wants to go; the stronger one has his way.
Vec3 Run::pushed_along() const {
  const DuelBody& him = now.touched;
  if (!own.in_contact || him.player > 21 || him.action != kDuel || !within(him.duel_step, 1, 2)) return s.wanted;
  const auto pushes = [](const DuelBody& who, const Vec3& to, const DuelBody& against) {
    return still_on_the_way(who, to) && std::fabs(math::turn(direction(who.place, to), direction(who.place, against.place))) < 60.0f;
  };
  const bool i = pushes(own, s.wanted, him), he = pushes(him, him.target, own);
  if (!i && !he) return s.wanted;
  const float stronger = static_cast<float>(own.physical_contact - him.physical_contact);
  Vec3 way = i ? s.wanted - own.place : him.target - him.place;
  float share = std::clamp(i ? (stronger + 20.0f) / 40.0f : (stronger - 20.0f) / -40.0f, 0.0f, 1.0f);
  if (i && he) {
    if (stronger < 0.0f) way = him.target - him.place;
    else if (stronger == 0.0f) way = {};
    share = std::min(std::fabs(stronger) / 20.0f, 1.0f);
  }
  return plus(own.place, per_frame(i && he ? 4.0f : 6.0f, s.rate) * share, math::unit(way));
}

DuelMove Run::walk() const {                         // 0x140776450
  if (level_squared(own.place, s.wanted) < 0.0025000002f) return {.step = DuelStep::ahead, .clip = 2271};
  const float to = math::turn(own.facing, direction(own.place, s.wanted)), off = std::fabs(to);
  return {.step = DuelStep::ahead_running, .clip = off > 135.0f ? 2267 : off > 45.0f ? kTurnsAway : 2279, .mirrored = to < 0.0f};
}

DuelMove Run::get_between(const Vec3& wanted) {
  bool there = false, missed = false;
  const Vec3 place = place_between(against(now.standing), 2 * second() / 5, there);
  DuelSituation with = s;
  with.wanted = wanted;
  const DuelMove move = shielding_move(with, animation, place, DuelStep::gets_between, missed);
  out.missed |= missed;
  return move;
}

void Run::ahead() {
  const Vec3 place = pushed_along();
  if (owner_lets_go(place)) { out.over = true; return; }
  if (own.work == 5 && s.hurries && (ball_kmh(1) < 30.0f || angle(ball_heads(), own.ball_way) > 10.0f) && still_on_the_way(own, s.wanted) && s.other.player <= 21 &&
      std::fabs(math::turn(direction(own.place, s.other.place), direction(own.place, s.wanted))) > 90.0f) { out.over = true; return; }
  next_round();
  DuelMove move = walk();
  if (own.work == 5 && now.standing.action != kDuel) {
    const DuelMove between = get_between(place);
    if (between.step == DuelStep::shields_still) move = {.step = DuelStep::ahead, .clip = between.clip, .mirrored = between.mirrored};
    move.fade = between.fade;   // even when the choice itself is not taken
  }
  if (move.clip != own.clip || move.mirrored != own.mirrored) start(move);
  led(place, out.starts);
  turn_towards(math::wrapped_degrees(own.ball_way + 180.0f), own.facing, 60.0f, own.work == 5 ? -1.0f : 20.0f);
}

void Run::gets_between() {
  const int32_t over = can_be_left() ? leaves_at() : ends();
  if (over <= own.frame) {
    if (owner_lets_go(s.wanted)) { out.over = true; return; }
    DuelMove move = walk();
    if (own.work == 5 && now.standing.action != kDuel) {
      move = get_between(s.wanted);
      move.step = move.step == DuelStep::shields ? DuelStep::ahead_running : move.step == DuelStep::shields_still ? DuelStep::ahead : move.step == DuelStep::meets ? DuelStep::gets_between : DuelStep::none;
    }
    if (move.clip != own.clip || move.mirrored != own.mirrored) start(move);
    own.duel_step = static_cast<int32_t>(move.step);
  }
  if (s.other.player > 21) { out.over = true; return; }
  bool there = false;
  const Vec3 place = place_between(s, can_be_left() ? std::max(frames_until(leaves_at()), 0) : 0, there);
  led(share_of_way(place, over), out.starts);
  const int32_t left = std::clamp(frame_of(info.turns.at(own.clip).to) - own.frame, 1, second());
  out.facing = turn_with_clip(direction(own.place, ball(second() / 5 + 1)), left, 180.0f);
}

void Run::shields_again() {
  bool there = false, missed = false;
  const Vec3 place = place_shielding(against(now.standing), 0, there);
  DuelMove move = shielding_move(s, animation, place, DuelStep::none, missed);
  if (move.step == DuelStep::meets) move.play_speed = 1.2f;
  out.missed |= missed;
  start(move);
}

void Run::shields() {
  if (owner_lets_go(s.wanted)) { out.over = true; return; }
  next_round();
  bool there = false, missed = false;
  const Vec3 place = place_shielding(against(now.standing), 0, there);
  DuelMove move = shielding_move(s, animation, place, DuelStep::none, missed);
  out.missed |= missed;
  if (move.clip != own.clip || move.mirrored != own.mirrored) {
    if (move.step == DuelStep::meets) move.play_speed = 1.2f;
    start(move);
    if (move.step != DuelStep::shields && move.step != DuelStep::shields_still) return;
  }
  led(place, out.starts);
  if (s.other.player > 21) return;
  const float back_to_him = direction(s.other.place, own.place);
  turn_towards(back_to_him, own.facing, std::fabs(math::turn(own.facing, back_to_him)) < 20.0f ? 60.0f : 120.0f, -1.0f);
}

void Run::meets() {
  const Vec3 step = own.step, &next_ball = ball(2);
  if (seen(next_ball - (step + own.place), own.facing).z < 0.0f) { out.over = true; return; }
  int32_t over = can_be_left() ? leaves_at() - (s.pressed ? second() >> 3 : 0) : ends();
  if (own.clip == kPushesAside) over = 5 * over / 3;
  if (own.clip == kTurnsAway) over = 38 * second() / 100;
  if (over <= own.frame) {
    if (s.pressed || owner_lets_go(s.wanted)) out.over = true;
    else shields_again();
    return;
  }
  if (const DuelBody& him = now.standing; him.player <= 21) {
    if (kmh_from(seen(him.step, math::wrapped_degrees(him.ball_way + 180.0f)).z, s.rate) < -11.0f || him.ball_distance > 25.0f || angle(him.facing, him.ball_way + 180.0f) > 90.0f) { out.over = true; return; }
  }
  bool there = false;
  const int32_t left_in_clip = can_be_left() ? std::max(frames_until(leaves_at()), 0) : 0;
  const Vec3 place = place_shielding(against(now.standing), own.clip == kTurnsAway ? over : left_in_clip, there);
  const Vec3 goes = led(share_of_way(place, over), out.starts);
  const int32_t half = static_cast<int32_t>(static_cast<float>(frame_of(info.turns.at(own.clip).to) - own.frame) / speed * 0.5f), left = std::clamp(half, 1, second());
  // Between the way he has to go and the ball.
  const float to_ball = direction(place, ball(left + 1));
  const float straight = math::wrapped_degrees(own.facing + math::turn(math::direction_degrees(goes), direction(own.place, place)));
  out.facing = turn_with_clip(math::wrapped_degrees(straight + math::turn(straight, to_ball) * 0.5f), left, 90.0f);
}

void Run::breaks_away() {
  const int32_t over = can_be_left() ? leaves_at() : ends();
  if (over > own.frame) return;
  if (owner_lets_go(s.wanted)) out.over = true;
  else shields_again();
}

DuelOutcome Run::frame() {
  switch (static_cast<DuelStep>(own.duel_step)) {
    case DuelStep::leans: case DuelStep::leans_running: leans(false); break;
    case DuelStep::ahead: case DuelStep::ahead_running: ahead(); break;
    case DuelStep::gets_between: gets_between(); break;
    case DuelStep::leans_on_owner: case DuelStep::leans_and_runs: leans(true); break;
    case DuelStep::shields_still: case DuelStep::shields: shields(); break;
    case DuelStep::meets: meets(); break;
    case DuelStep::breaks_away: breaks_away(); break;
    case DuelStep::none: out.over = true; break;
  }
  return out;
}

}  // namespace

DuelOutcome run_duel(const DuelSituation& situation, const DuelNow& now, const anim::AnimationData& animation, MatchRandom& random, const Led& led) {
  return Run(situation, now, animation, random, led).frame();
}

Breakaway breakaway(const anim::AnimationData& animation, int32_t clip, bool mirrored, const ReachStart& from, const BallPath& ball) {
  const anim::Touch touch = animation.info.touches.at(clip);
  const int32_t frames = anim::match_frames(touch.frame, 1.0f, from.rate) + 1;
  const float side = mirrored ? -1.0f : 1.0f;
  return {.glide = {.to = place_for_ball(animation, clip, mirrored, 0, from, from.facing, ball.point(frames).position), .frames = frames, .first = from.step,
                    .last = math::turned(step_at_touch(animation, clip, mirrored, 0, 1.0f, from.body, from.rate), from.facing)},
          .spin = {.to = math::wrapped_degrees(from.facing + touch.body_angle * side), .frames = frames},
          .way = math::wrapped_degrees(from.facing + side * (clip == 775 ? 45.0f : clip == 796 ? 90.0f : 0.0f))};
}

Vec3 breakaway_touch(float way, const Vec3& place, const Vec3& ball, const Vec3& wanted, float rate) {
  const Vec3 goes = math::turned({0.0f, 0.0f, per_frame(10.0f, rate)}, way);
  if (level_squared(place, wanted) <= 1.0f) return goes;
  const float off = math::turn(math::direction_degrees(goes), direction(ball, wanted));
  return std::fabs(off) < 90.0f ? math::turned(goes, std::clamp(off, -10.0f, 10.0f)) : goes;
}

}  // namespace pes::match
