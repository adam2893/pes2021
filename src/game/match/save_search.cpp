#include <algorithm>
#include <cmath>

#include "match/ball_reach.h"
#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "match/save_choice.h"
#include "match/save_start.h"

namespace pes::match {
namespace {

using math::turn;
using math::wrapped_degrees;
using enum SaveFlag;

constexpr int32_t kNone = anim::kNoClip;
constexpr float sign(float v) { return 0.0f > v ? -1.0f : 1.0f; }
constexpr int32_t kAll = 2;  // SaveChoice::third: no special movement for a run to the side
float size_of(const Vec3& v) { return std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z); }
Vec3 turned_by(const Vec3& v, float degrees) { return math::turned(v, wrapped_degrees(degrees)); }   // 0x1404BCAD0
Vec3 in_his_axes(const Vec3& v, float facing) { return turned_by(v, -1.0f * wrapped_degrees(facing)); }
int32_t touch_frame(const SaveSituation& s, int32_t clip) { return anim::match_frames(s.animation.info.touches.at(clip).frame, 1.0f, s.rate); }
bool head_left(const SaveSituation& s) { return 0.0f > turn(s.facing, direction(s.place, s.head_before)); }

// What a goalkeeper sees before he looks for a movement. The same for both looks.
struct Look {
  Vec3 ball;                                 // where he meets it, in his axes of now
  int32_t height = 0;                        // its part of the body
  float from_flight = 0, kmh = 0;            // from his front to where the ball flies; its speed then
  Vec3 step;                                 // his own, in his axes
  uint64_t flags = 0;
  SaveTurn turn;
  bool may_step = false, at_ball = false;    // at_ball: he throws himself straight at it
};

Look look_at(const SaveSituation& s, bool runs_out, bool commits) {
  Look look;
  const bool exactly = commits || s.kind == SaveKind::blocks || s.late_block;
  look.ball = exactly ? in_his_axes(s.meets - s.begins, s.begins_facing) : s.seen.place;
  look.height = exactly ? save_height(look.ball.y, s.body) : s.seen.part;
  look.step = in_his_axes(s.step, s.begins_facing);
  look.from_flight = turn(s.begins_facing, s.ball_flight);
  look.kmh = ball_kmh(s, s.until + 1);
  const float off_flight = std::fabs(look.from_flight);
  look.flags = save_flags(s, {0, look.height, 0}, {look.ball, off_flight, look.kmh, kmh_from(look.step.x, s.rate), runs_out});
  if (off_flight < 30.0f) look.flags &= ~bit(turns_away);

  const bool down = has(look.flags, from_ground);
  look.may_step = !down || has(look.flags, turns_away);
  if (!down && s.kind == SaveKind::scoops_out && !has(look.flags, turns_first)) look.at_ball = look.ball.z > s.body * 0.5f;
  if (!down && s.kind == SaveKind::deflects && (s.late_block || s.until < static_cast<int32_t>(s.rate) / 3))
    look.at_ball = look.ball.z > s.body * 1.2f && s.body * 1.5f > std::fabs(look.ball.x) && std::fabs(s.meets.x) + 0.5f > std::fabs(s.begins.x);
  if (s.close || (s.kind == SaveKind::punches && look.ball.z > s.body)) look.at_ball = true;
  if (s.other_close && !down && (s.kind == SaveKind::catches || s.late_block)) look.at_ball = true;
  look.turn = save_turn(s, look.ball, look.flags, look.at_ball);
  return look;
}

// One look: from the step before the save to the movement. 0x140769FE0
class Search {
 public:
  Search(const SaveSituation& situation, const Look& look, bool commits, bool first, SaveChoice& choice)
      : s(situation), look_(look), commits_(commits), first_(first), c(choice), flags_(look.flags), ball_now_(in_his_axes(s.ball.point(0).position - s.place, s.facing)) {}

  // `available`, `step_manner`: as first_step(). `group`: of the movement that the first look has found.
  void run(int32_t available, int32_t step_manner, int32_t group);

 private:
  int32_t rate() const { return static_cast<int32_t>(s.rate); }
  bool is(SaveKind kind) const { return s.kind == kind; }
  void clear(SaveFlag f) { flags_ &= ~bit(f); }

  StepSituation step_situation() const;
  bool take_step(int32_t available, int32_t step_manner);
  void go_on_from_step(int32_t clip_before);
  void go_on_from_here();
  void straighten_class();
  void set_manner();
  void set_third();
  int32_t pick(int32_t group, const Vec3& place);
  int32_t pick(int32_t group) { return pick(group, ball_); }
  int32_t from_the_ground();
  int32_t nearest_instead(int32_t clip);
  int32_t on_his_feet(int32_t group);
  int32_t catch_it(int32_t group);
  int32_t dive();
  int32_t dive_for_a_runner(float kmh);
  int32_t dive_by_manner(int32_t clip);
  int32_t dive_plain(int32_t clip);
  int32_t dive_unsure();
  int32_t dive_shortly();
  int32_t dive_at_last(int32_t clip, float kmh);
  int32_t parry();
  int32_t react();
  int32_t run_out();
  void finish(int32_t clip);
  void set_target();
  void set_side(int32_t& clip);

  const SaveSituation& s;
  const Look& look_;
  const bool commits_, first_;
  SaveChoice& c;
  uint64_t flags_;
  SaveClass wanted_;
  Vec3 ball_, ball_now_;                     // where he meets it, seen from where the movement begins; and now, in his axes of now
  float aside_ = 0;                          // his step to his right, in the axes of the movement
  int32_t code_ = 0;                         // of the step
  int32_t nearest_ = kNone;
  Vec3 off_;
};

StepSituation Search::step_situation() const {
  return {.animation = s.animation, .kind = s.kind, .no_steps = s.no_steps, .place = s.place, .begins = s.begins, .step = s.step, .ball = s.meets, .head = s.head_before, .facing = s.facing, .begins_facing = s.begins_facing, .body_facing = s.body_facing,
          .recent_step = s.recent_step, .ahead_kmh = c.ahead_kmh, .aside_kmh = c.aside_kmh, .clip = s.clip, .body = s.body, .skill = save_skill(s, s.late_block ? 1 : 0), .half_length = s.half_length, .frames = s.until,
          .close = s.close, .other_close = s.other_close, .rate = s.rate, .wanted = c.wanted, .flags = c.flags, .turn = c.turn, .new_facing = c.wanted_facing,
          .from_start = c.ball_from_start, .from_turned = c.ball_turned};
}

// Finds the step and says whether he makes it.
bool Search::take_step(int32_t available, int32_t step_manner) {
  const Vec3 ball = turned_by(look_.ball, -look_.turn.turn);
  aside_ = turned_by(look_.step, -look_.turn.turn).x;
  c.turn = look_.turn.turn;
  c.wanted = {0, look_.height, 2};
  if (!look_.at_ball) {
    c.wanted.reach = save_reach(s.kind, std::fabs(ball.x), s.body, has(flags_, slow_aside), has(flags_, SaveFlag::late_block));
    c.wanted.depth = save_depth(s.kind, ball.z, static_cast<int32_t>(ball.y), ball_kmh(s, 1), s.body, flags_);
  }
  if (s.restart == 6 || has(flags_, SaveFlag::late_block)) c.wanted.reach = std::min(c.wanted.reach, 4);
  c.ball_turned = c.ball_after_step = ball;
  c.until = s.until;
  if (save_to_left(s, c, ball)) c.flags |= bit(mirrored);
  const FirstStep step = first_step(step_situation(), available, step_manner);
  code_ = step.code;
  if (step.clip == kNone) clear(turns_away);
  if (one_of(step.clip, {1887, 1901, 1916})) clear(turns_first);
  if (look_.at_ball && has(flags_, turns_first) && std::fabs(ball.x) > std::fabs(look_.ball.x)) return false;
  if (step.frames == 0 || step.clip == kNone) return false;
  c.step = step;
  return true;
}

void Search::go_on_from_step(int32_t clip_before) {
  if ((is(SaveKind::catches) || is(SaveKind::deflects)) && c.nearest != kNone && !first_ && (clip_before == c.step.clip || angle(c.dive_facing, c.step.facing) <= 30.0f)) {
    float most = 10.0f;
    if (is(SaveKind::catches)) most = has(flags_, turns_away) ? 25.0f : has(flags_, turns_first) ? std::fabs(look_.turn.turn) / 10.0f + 20.0f : 15.0f;
    c.step.facing = wrapped_degrees(turned_towards(c.step.facing, c.dive_facing, most));
  }
  ball_ = turned_by(look_.ball, turn_between(s.begins_facing, c.step.facing) * -1.0f) - in_his_axes(c.step.way, c.step.facing);
  c.ball_after_step = ball_;
  settle_class(s, ball_, wanted_, flags_);
  const bool turns = has(flags_, turns_first);
  if (turns) {
    wanted_.depth = 1, wanted_.reach = std::min(wanted_.reach, 4);
  } else if (wanted_.depth == 0 && std::fabs(look_.turn.turn) > 90.0f) {
    wanted_.depth = 1;
  }
  if (code_ == 43 && wanted_.reach < 5) ++wanted_.reach;
  if (code_ == 10 || code_ == 11) wanted_.reach = 4;
  if (turns && c.step.clip != 1907 && c.step.clip != 1908 && wanted_.reach == 0) wanted_.reach = 1;
}

void Search::go_on_from_here() {
  ball_ = look_.ball;
  if (!look_.at_ball && !is(SaveKind::punches)) {
    float to = wrapped_degrees(save_facing(s));
    if (c.nearest != kNone) to = wrapped_degrees(turned_towards(look_.turn.facing, c.dive_facing, is(SaveKind::catches) ? 15.0f : 10.0f));
    ball_ = turned_by(ball_, turn(s.begins_facing, to) * -1.0f);
  } else if (c.nearest != kNone) {
    ball_ = turned_by(ball_, limited(turn(s.begins_facing, wrapped_degrees(c.dive_facing)), -20.0f, 20.0f) * -1.0f);
  }
  settle_class(s, ball_, wanted_, flags_);
}

void Search::straighten_class() {
  if (s.close || look_.at_ball) clear(no_time), wanted_.reach = 0, wanted_.depth = 2;
  if (wanted_.reach == 0) {
    if (one_of(code_, {24, 35, 37, 38})) wanted_.reach = 1;
    else if (wanted_.depth >= 1 && std::fabs(turn(s.begins_facing, direction(s.begins, s.ball.point(s.now + 1).position))) < 45.0f && std::fabs(turn(s.begins_facing, s.ball_flight)) < 45.0f) clear(turns_first);
  }
  if (s.clip == 2013 && wanted_.reach == 0) wanted_.reach = wanted_.depth <= 1;
}

void Search::set_manner() {
  int32_t& manner = c.manner;
  manner = save_manner(s, wanted_, look_.kmh, flags_);
  if (s.plain) wanted_ = {wanted_.reach >= 1, 0, 1}, manner = 0;
  c.third = kAll;
  if (s.late_block) {
    if (manner == 3 && (ball_.x > 0.0f) != head_left(s)) manner = 6;
    if (wanted_.reach == 1 && wanted_.height <= 1 && look_.ball.z < -0.5f) manner = 0;
    if (manner == 4 && wanted_.reach == 0 && (wanted_.height == 4 || wanted_.height == 5) && look_.ball.z < 0.1f) manner = 1;
  }
  if (has(flags_, SaveFlag::late_block)) {
    const float to_goal = wrapped_degrees(s.from_own_goal + 180.0f), to_ball = wrapped_degrees(s.from_ball + 180.0f), wide = std::fabs(s.meets.x);
    const int32_t left = s.until - c.step.frames;
    if (std::fabs(turn_between(to_goal, to_ball)) < 45.0f && std::fabs(turn_between(to_goal, s.ball_to_goal)) < 45.0f) manner = 5;
    if (wide > std::fabs(s.place.x) && wide > s.half_length - 1.0f && ball_.z < -0.2f) manner = 5;
    if (ball_.z < -0.5f && ((wanted_.reach == 3 && left > rate() / 5) || (wanted_.reach >= 4 && left >= rate() / 3))) manner = 5;
    if (manner == 5 && ball_.z < 0.3f && std::fabs(ball_.x) < 0.6f) manner = 0;
  }
  if (s.late_free && wanted_.reach >= 3 && std::fabs(s.meets.x) > s.half_length - 0.5f && std::fabs(s.meets.z) > s.goal_half) manner = 8;
  if (s.plain) manner = 0;
  if (is(SaveKind::deflects) && manner == 4 && wanted_.reach == 2) wanted_.reach = 3;
}

// A run to the side that a dive can go on from.
void Search::set_third() {
  if (s.close || look_.at_ball || !is(SaveKind::deflects) || wanted_.reach > 2 || (has(flags_, looks_away) && c.step.frames <= 0)) return;
  const float kmh = kmh_from(size_of(s.step), s.rate);
  if (s.until - c.step.frames <= rate() / 15 || !(kmh > 13.5f) || !(look_.kmh > 35.0f)) return;
  if (sign(ball_.x) != sign(aside_) || !(c.ball_after_step.z > -1.0f)) return;
  if (!(has(c.flags, mirrored) ? aside_ < 0.0f : aside_ > 0.0f)) return;
  if (kmh > 16.0f && wanted_.reach <= 1) c.third = 1;
  else if (wanted_.reach == 2) c.third = 0;
}

int32_t Search::pick(int32_t group, const Vec3& place) {
  const SavePick found = pick_save({s.animation.info, group, wanted_, place, ball_now_.z, s.body, flags_, s.until, s.restart == 6, s.rate});
  nearest_ = found.nearest;
  if (nearest_ != kNone) off_ = found.off;
  if (!found.clip) return kNone;
  wanted_ = {found.clip->reach, found.clip->height, found.clip->depth};
  return found.clip->clip;
}

// Nothing fits: the movement whose hands come closest, unless he only asks whether he could and it is too far off.
int32_t Search::nearest_instead(int32_t clip) {
  if (clip != kNone) {
    flags_ |= bit(found);
    return clip;
  }
  if (!commits_ && wanted_.depth == 2 && (std::fabs(off_.x) > 1.5f || ball_.z < 0.0f)) return kNone;
  const SaveClip* row = save_clip(nearest_);
  wanted_.reach = row ? row->reach : -1;
  return nearest_;
}

// He is still down after something else and has no time to get up.
int32_t Search::from_the_ground() {
  bool left = head_left(s), crosses = false;  // crosses: the ball is on the other side than his head
  if (c.manner == 3 && is(SaveKind::deflects)) left = !left, crosses = true;
  if (c.manner == 6 && is(SaveKind::scoops_out) && !has(flags_, parries_low) && ((ball_.x > 0.0f && left) || (ball_.x < 0.0f && !left))) crosses = true;
  c.flags = left ? c.flags | bit(mirrored) : c.flags & ~bit(mirrored);
  const Vec3 place{left ? ball_.x * -1.0f : ball_.x, ball_.y, ball_.z};
  int32_t clip = kNone;
  if (is(SaveKind::catches)) clip = pick(50, place);
  if (is(SaveKind::deflects)) clip = pick(29, place);
  if (is(SaveKind::scoops_out)) clip = pick(has(flags_, parries_low) ? 51 : crosses ? 52 : 42, place);
  if (is(SaveKind::blocks)) {
    if (s.far_from_ball < 2.0f) clip = pick(48, place);
    if (clip == kNone) clip = pick(47, place);
  }
  clip = nearest_instead(clip);
  if ((clip == 1636 || clip == 1638) && ball_now_.z < 0.4f && (left ? ball_now_.x > 0.0f : ball_now_.x < 0.0f)) clip = kNone;
  return clip;
}

int32_t Search::on_his_feet(int32_t group) {
  if (c.third != kAll) {
    if (c.step.code == 4) {
      const int32_t least = c.step.least, whole = c.step.whole;
      c.step = {.clip = 0, .least = least, .whole = whole};
    }
    return pick(37);
  }
  switch (s.kind) {
    case SaveKind::catches: return catch_it(group);
    case SaveKind::deflects: return dive();
    case SaveKind::scoops_out: return parry();
    case SaveKind::blocks: return react();
    case SaveKind::punches: return run_out();
    case SaveKind::snaps_under: return pick(wanted_.depth ? 39 : 38);
  }
  return kNone;
}

int32_t Search::catch_it(int32_t group) {
  int32_t clip = kNone;
  const auto or_else = [&](int32_t other) { if (clip == kNone) clip = pick(other); };
  if (wanted_.depth == 0) {
    clip = pick(7);
    if (clip == kNone && nearest_ == kNone) clip = pick(13);
  }
  if (wanted_.depth == 1) {
    if (has(flags_, quick_ball)) clip = pick(15);
    else if (has(flags_, very_slow_ball)) clip = pick(16);
    else if (has(flags_, slanting)) clip = pick(14);
    const float kmh = ball_kmh(s, s.until);
    if ((group == 18 || group == 0) && kmh < 60.0f) or_else(18);
    if (kmh > 80.0f) or_else(17);
    or_else(13);
  }
  if (wanted_.depth != 2) return clip;
  if (!has(flags_, close)) {
    clip = pick(8);
    if (wanted_.reach >= 1) or_else(13);
    return clip;
  }
  if (has(flags_, marked)) {
    clip = pick(11);
    if (first_ || clip != kNone) return clip;
  }
  if (has(flags_, opponent_near)) {
    clip = pick(12);
    or_else(9);
    return clip;
  }
  or_else(9);
  // Ahead in the match and with nobody near he takes his time.
  const int32_t with_time = c.until + 2 * rate() / 3;
  if (!s.leads || !(ball_kmh(s, 0) < 40.0f) || with_time >= s.opponent_time || with_time >= s.own_time) return clip;
  const int32_t nearest = nearest_, slow = pick(10);
  if (slow != kNone) {
    c.touch_frame = touch_frame(s, slow);
    const int32_t frames = c.touch_frame - 1;
    if (c.until >= (one_of(slow, {1369, 1381, 1383, 1385, 1387}) ? 8 * frames / 10 : frames)) return slow;
  }
  nearest_ = nearest;
  return clip;
}

// Somebody comes for a slow ball: he throws himself at it, or gets there first.
int32_t Search::dive_for_a_runner(float kmh) {
  int32_t clip = kNone;
  if (kmh < 60.0f && !has(flags_, SaveFlag::late_block) && s.until <= rate() / 2 && ((s.nearest_opponent && *s.nearest_opponent < 2.0f) || s.touch_kind == 5) && !has(flags_, faces_own_goal)) clip = pick(28);
  if (clip == kNone && wanted_.height >= 10 && kmh > 40.0f && std::fabs(s.meets.x) > s.half_length - 1.0f && s.goal_half + 1.0f > std::fabs(s.meets.z)) clip = pick(22);
  if (clip != kNone) return clip;
  // shortcut: the original also leaves these two groups out when the switch +48 of its constants section 78 is 6; it is 0 in the game's data. Read the section if a mod changes it.
  if (!has(flags_, SaveFlag::late_block) && kmh < 40.0f && s.opponent_time <= 2 * rate() / 3 && s.until <= s.opponent_time - rate() / 4) {
    if (c.ahead_kmh > 11.0f) clip = pick(36);
    if (clip == kNone) clip = pick(34);
  }
  if (clip == kNone && has(flags_, no_time)) {
    const SaveClass before = wanted_;
    clip = pick(33);
    if (clip == 1541 && !has(flags_, at_his_feet)) clip = kNone, wanted_ = before;
  }
  return clip;
}

int32_t Search::dive() {
  const float kmh = ball_kmh(s, 0);
  return dive_at_last(dive_by_manner(dive_for_a_runner(kmh)), kmh);
}

int32_t Search::dive_by_manner(int32_t clip) {
  int32_t& manner = c.manner;
  if (clip == kNone && manner == 4) clip = pick(32);
  if (clip == kNone) {
    if (manner == 5) clip = pick(40);
    else if (manner == 9) clip = pick(5);
    else if (manner == 1 || (manner == 4 && s.until >= rate() / 6)) clip = dive_unsure();
    else if (manner == 0) clip = dive_plain(clip);
    else return clip;
  }
  if (clip == 1616 && (std::fabs(s.place.x - s.half_length) > 2.0f || std::fabs(s.place.z) > s.goal_half + 0.3f)) clip = kNone;
  return clip;
}

int32_t Search::dive_plain(int32_t clip) {
  if (ball_.z < 0.0f && c.ahead_kmh < 0.0f) clip = pick(20);
  if (clip == kNone && s.ability_44 >= 85 && wanted_.depth <= 1) clip = pick(27);
  if (has(flags_, at_feet) && clip == kNone) {
    if (std::fabs(c.aside_kmh) > 11.0f) clip = pick(31);
    if (clip == kNone) clip = pick(30);
  }
  if (clip != kNone) return clip;
  if (wanted_.depth == 0 && wanted_.reach <= 1) clip = pick(23);
  if (wanted_.depth <= 1) clip = pick(25);
  if (wanted_.depth == 2) clip = pick(24);
  if (has(flags_, SaveFlag::late_block) && nearest_ == kNone && wanted_.depth == 1) clip = pick(32);
  return clip;
}

int32_t Search::dive_unsure() {
  if (c.manner == 4 && std::fabs(off_.x) > s.body * 0.2f) c.manner = 0;
  const float far = level(s.touch_place, s.meets);
  const bool elsewhere = !(std::fabs(s.touch_place.x - s.touch_before.x) < 10.0f && std::fabs(s.touch_place.z - s.touch_before.z) < 10.0f);
  if (far <= 11.0f && s.touch_kind == 5 && elsewhere && wanted_.reach == 1 && wanted_.depth == 1 && wanted_.height >= 3 && wanted_.height <= 9 && kmh_from(level({}, s.step), s.rate) < 5.0f && ball_kmh(s, 1) > 50.0f) return pick(21);

  int32_t clip = kNone;
  if (ball_.z < 0.0f && c.ahead_kmh < 0.0f) {
    clip = pick(20);
  } else if (!has(flags_, SaveFlag::late_block)) {
    const int32_t since = s.since_touch + s.now;
    if (far < 15.0f && wanted_.reach <= 0 && (s.late_block ? since <= rate() / 8 && s.until > rate() / 4 : since <= rate() / 6)) {
      const SaveClass before = wanted_;
      clip = pick(30);
      if (wanted_.reach > 0 && !has(flags_, at_feet)) clip = kNone, wanted_ = before;
    }
    if (has(flags_, at_feet) && clip == kNone) {
      if (std::fabs(c.aside_kmh) > 11.0f) clip = pick(31);
      if (clip == kNone) clip = pick(30);
    }
  }
  return clip == kNone ? dive_shortly() : clip;
}

int32_t Search::dive_shortly() {
  if (!has(flags_, SaveFlag::late_block) || wanted_.reach < 4 || s.until > rate() / 3) {
    if (const int32_t clip = pick(19); clip != kNone) return clip;
  }
  const int32_t nearest = nearest_;
  const Vec3 off = off_;
  int32_t clip = kNone;
  if (wanted_.depth == 0 && wanted_.reach <= 1) clip = pick(23);
  if (wanted_.depth <= 1) clip = pick(25);
  if (wanted_.depth == 2) clip = pick(24);
  if (nearest_ == kNone) nearest_ = nearest, off_ = off;
  return clip;
}

int32_t Search::dive_at_last(int32_t clip, float kmh) {
  if (has(flags_, SaveFlag::late_block) || s.restart == 6) {
    if (clip != kNone) {
      flags_ |= bit(found);
    } else if (wanted_.depth != 2 || (std::fabs(off_.x) <= 1.5f && ball_.z >= 0.0f)) {
      clip = nearest_, wanted_.reach = -1;
      for (const SaveClip& row : save_clips())
        if (row.clip == clip) wanted_ = {row.reach, row.height, row.depth};
    }
    return clip;
  }
  const bool good = s.ability_35 >= 80 && wanted_.height <= 0 && wanted_.reach <= 3 && kmh > 60.0f;
  if ((clip != kNone && !good) || static_cast<float>(s.since_touch + s.now) > s.rate * 0.2f + 0.5f) return clip;
  const int32_t nearest = nearest_;
  const Vec3 off = off_;
  if (const int32_t quick = pick(26); quick != kNone) return quick;
  nearest_ = nearest, off_ = off;
  return clip;
}

int32_t Search::parry() {
  const bool aside = wanted_.reach > 0;
  int32_t clip = pick(aside || wanted_.depth == 1 ? 40 : wanted_.depth == 0 ? 41 : 24);
  if (clip == 1568 && !aside && s.until > s.opponent_time) clip = kNone;
  if (!s.more_ways || clip != kNone) return clip;
  if (c.ahead_kmh > 11.0f) clip = pick(36);
  if (clip == kNone) clip = pick(34);
  if (clip == kNone && s.owner && s.far_from_ball > s.owner->far && angle(s.facing, s.owner->facing) < 90.0f) clip = pick(35);
  return clip;
}

// Always the nearest movement, never one for its room.
int32_t Search::react() {
  const bool odd = has(flags_, special);
  if (odd && (wanted_.depth >= 2 || wanted_.reach >= 4)) {
    const bool ahead = wanted_.depth >= 2;
    pick(ahead ? 3 : 6);
    const int32_t nearest = nearest_;
    const Vec3 off = off_;
    if (pick(ahead ? 2 : 5) == kNone && size_of(off_) >= size_of(off)) nearest_ = nearest, off_ = off;
  } else {
    pick(wanted_.depth == 2 ? 2 : 5);
  }
  if (wanted_.depth == 2 ? std::fabs(off_.x) > 1.5f : off_.y > s.body * 0.8f) return kNone;
  const SaveClip* row = save_clip(nearest_);
  wanted_.reach = row ? row->reach : -1;
  return nearest_;
}

int32_t Search::run_out() {
  const bool ahead = wanted_.depth == 1 || wanted_.depth == 2;
  int32_t clip = pick(ahead ? 46 : 43);
  if (clip == kNone && (ahead || wanted_.height < 8)) clip = pick(44);
  if (clip == kNone) {
    const int32_t nearest = nearest_;
    const Vec3 off = off_;
    clip = pick(45);
    if (clip == kNone && (size_of(off_) > size_of(off) || nearest_ == kNone)) nearest_ = nearest, off_ = off;
  }
  if (std::fabs(std::fabs(s.place.x) - s.half_length) < 2.0f && std::fabs(s.place.z) > s.goal_half + 0.3f && wanted_.height >= 11) clip = kNone;
  return clip;
}

void Search::set_target() {
  c.target = s.meets;
  if (c.manner == 8) {  // at the post
    const float half = s.post * 0.5f;
    c.target.x = (s.half_length - half) * sign(s.meets.x), c.target.z = (half + s.goal_half) * sign(s.meets.z);
  } else if (s.late_block && wanted_.reach == 4 && wanted_.height > 8) {
    c.target.y = kBodyHeights[8] * s.body * s.body;  // twice his size: as the original has it
  }
}

void Search::set_side(int32_t& clip) {
  c.flags &= ~bit(mirrored);
  bool left = save_to_left(s, c, ball_);
  if (clip == 1408) {
    left = ball_now_.x < 0.0f;
  } else if (clip != kNone && c.wanted.reach >= 1) {
    const int32_t was = clip;
    if (sign(ball_from_start(s.animation, clip, left, 0, s.body).x) != sign(ball_.x)) clip = kNone;
    if (clip != kNone && was >= 1652 && was <= 1656) left = !(c.aside_kmh < 0.0f);
  } else if (c.wanted.reach == 0 && one_of(clip, {1617, 1618, 1619, 1620, 2313, 3953, 3974, 3975, 3976})) {
    left = c.aside_kmh < 0.0f;
  }
  if (left) c.flags |= bit(mirrored), c.off.x *= -1.0f;
}

void Search::finish(int32_t clip) {
  c.flags = flags_ | (c.flags & bit(mirrored));
  c.wanted = wanted_, c.clip = clip, c.ball_after_step = ball_;
  const auto left = static_cast<uint16_t>(s.until - s.now);
  c.until = std::max<int32_t>(left, 1);
  const float most = s.body * kBodyHeights[11] - 0.10868593f, height = s.meets.y - 0.10868593f;
  c.height_share = height <= most ? std::fmax(0.0f, height) / most : 1.0f;                       // 0x1406E3D70
  set_target();
  c.second = !is(SaveKind::catches) ? 0 : has(flags_, marked) ? 1 : has(flags_, opponent_near) ? 2 : 0;
  if (c.second == 2 && s.rate * (s.far_from_ball > s.opponent_from_ball ? 0.55f : 0.34f) > static_cast<float>(s.opponent_time)) c.second = 0;
  if (!has(flags_, from_ground) || has(flags_, turns_away)) set_side(clip);
  if (look_.ball.z >= s.body + s.body && c.wanted.height >= 8 && c.wanted.reach == 0 && !s.late_block) c.flags |= bit(high_ahead);
  if (clip == 1631 && ball_now_.z < -1.0f && (has(c.flags, mirrored) ? ball_now_.x < 0.0f : ball_now_.x > 0.0f)) clip = kNone;
  c.clip = clip;
}

void Search::run(int32_t available, int32_t step_manner, int32_t group) {
  const int32_t clip_before = c.step.clip;
  c.step.clip = kNone, c.step.frames = 0, c.step.whole = 0;
  c.flags = flags_, c.from_flight = look_.from_flight, c.ball_from_start = look_.ball, c.wanted_facing = look_.turn.facing;
  wanted_ = {0, look_.height, 0};
  aside_ = look_.step.x;
  if (look_.may_step && take_step(available, step_manner)) go_on_from_step(clip_before);
  else go_on_from_here();
  straighten_class();
  set_manner();
  set_third();

  const bool down = has(flags_, from_ground) && !has(flags_, turns_away);
  int32_t clip = down ? from_the_ground() : on_his_feet(group);
  c.nearest = nearest_, c.off = off_;
  if (clip != kNone) {
    if (!down && has(c.flags, SaveFlag::late_block) && wanted_.reach >= 5) clip = kNone, wanted_.reach = 4;
    else c.touch_frame = touch_frame(s, clip);
  }
  if (nearest_ != kNone) c.nearest_touch = touch_frame(s, nearest_);
  finish(clip);
}

// How the step begins when he already knows the movement after it: 0 to 5, the original's numbers.
int32_t manner_of_step(const SaveSituation& s, const SaveChoice& first) {
  const int32_t reach = first.wanted.reach;
  if (reach == 0) return 4;
  if (reach == 5) return 3;
  if (first.step.clip == 1932 && reach <= 3) return 1;
  if (first.step.clip == 1933 && reach <= 4) return 2;
  if (reach > 5) return 5;
  const anim::BodyTurn t = s.animation.info.turns.at(s.clip);
  const float from = static_cast<float>(t.from) / 30.0f, to = static_cast<float>(t.to) / 30.0f;
  const bool turning = s.clip_seconds > from && to > s.clip_seconds && (to + from) * 0.5f > s.clip_seconds;
  return turning && static_cast<float>(t.angle) > 45.0f ? 5 : 0;
}

// Is the nearest movement of the first look too far from the ball to go on with?
bool too_far(const SaveSituation& s, const SaveChoice& first) {
  const bool down = has(first.flags, from_ground), reacts = s.kind == SaveKind::blocks;
  bool far = false;
  if (s.close || s.other_close || (first.wanted.depth >= 2 && !reacts)) {
    far = std::fabs(first.ball_from_start.x) > 2.0f && std::fabs(first.ball_after_step.x) > 2.0f;
    if (first.nearest != kNone && !reacts && (level({}, first.off) > 1.5f || std::fabs(first.off.y) > 1.0f || std::fabs(first.off.z) > 0.8f)) far = true;
  }
  if (!has(first.flags, SaveFlag::late_block) && !reacts && std::fabs(first.ball_after_step.z) > 3.0f) far = true;
  if (!down) return far;
  return s.other_close ? far || first.step.clip == kNone : far && s.close;
}

}  // namespace

SaveChoice find_save(const SaveSituation& s, bool runs_out, bool commits) {
  Look look = look_at(s, runs_out, commits);
  SaveChoice first;
  first.ahead_kmh = kmh_from(look.step.z, s.rate), first.aside_kmh = kmh_from(look.step.x, s.rate);
  SaveChoice c = first;
  Search(s, look, commits, true, first).run(std::max(0, s.until - static_cast<int32_t>(s.rate) / 4), 0, 0);

  if (has(first.flags, from_ground) && s.other_close && first.step.clip == kNone) first.clip = kNone;
  const bool only_running = runs_out && ((s.kind != SaveKind::deflects && !has(look.flags, runs_across)) || s.close);
  if ((only_running || too_far(s, first)) && !commits && first.clip == kNone) {
    first.cannot = true;
    return first;
  }

  int32_t available = 0;
  if (first.clip != kNone) {
    available = first.until - first.touch_frame - 2;
    if (first.clip == 1470 && first.step.clip != 1890 && first.step.clip != 1887) available = std::min(available, static_cast<int32_t>(s.rate) / 6);
  } else if (first.nearest != kNone) {
    available = first.until - first.nearest_touch - 2;
  }
  if (first.step.least > available + first.nearest_touch / 3) available = 0;
  c.nearest = first.nearest, c.nearest_touch = first.nearest_touch, c.off = first.off;
  if (c.nearest != kNone) {
    // Turned so that the hands of the movement point at the ball.
    const float hands = math::direction_degrees(ball_from_start(s.animation, c.nearest, has(first.flags, mirrored), 0, s.body));
    const bool steps = first.step.frames > 0;
    c.dive_facing = wrapped_degrees(turn(hands, math::direction_degrees(steps ? first.ball_after_step : first.ball_from_start)) + (steps ? first.step.facing : s.begins_facing));
  }
  c.step.clip = first.step.clip;
  if (s.body * -0.5f > first.ball_after_step.z) look.flags |= bit(ball_behind);
  else look.flags &= ~bit(ball_behind);
  const SaveClip* row = save_clip(first.clip);
  Search(s, look, commits, false, c).run(available, manner_of_step(s, first), row ? row->group : 53);

  if (one_of(s.clip, {1642, 1894, 1895})) {
    const auto as_now = [&] { c.flags = s.mirrored ? c.flags | bit(mirrored) : c.flags & ~bit(mirrored); };
    if (runs_out || has(c.flags, out_of_run)) {
      as_now();
      c.flags = (c.flags & ~bit(at_feet)) | bit(goes_on);
    } else {
      if (s.mirrored ? c.ball_after_step.x > 0.0f : c.ball_after_step.x < 0.0f) c.cannot = true, as_now();
      if (c.wanted.reach <= 0) c.cannot = true, as_now();
    }
  }
  bool missed = !(s.kind == SaveKind::blocks || s.late_block || runs_out);
  if ((s.close || s.other_close) && c.nearest != kNone) missed = level({}, c.off) > (s.close ? 1.5f : 0.6f) || std::fabs(c.off.y) > 1.0f;
  if (missed && c.clip == kNone) c.cannot = true;
  return c;
}

}  // namespace pes::match
