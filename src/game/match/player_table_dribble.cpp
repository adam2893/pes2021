// One frame of a dribble whose steps come out of the table: a row's clip begins, his body and feet are led to its touch, and at every frame it is asked whether
// another row, the plain dribble or a walk along with the ball takes over. The touch itself is in table_dribble_touch.cpp.
// Source: PES2021.exe 1.01.00, 0x1407F7030, 0x1407C44A0 and what they call; the single rules in player_table_dribble_rules.h.
#include <algorithm>
#include <cmath>

#include "match/player_table_dribble_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
// Which of three clips goes with a speed: from `second` and from `third` on the next ones.
int32_t by_speed(float second, float third, float kmh) { return kmh < second ? 0 : kmh < third ? 1 : 2; }
}  // namespace

// What he is asked.

float TableDribble::facing_wanted() const { return (o.move.speed != 0 ? !o.move.look_elsewhere : o.move.kind == 9) ? p.facing : s.around.to_line; }

float TableDribble::way_wanted(int32_t kind) const {
  if (kind != 0) return direction(p.position, o.ball.target);
  if (o.ball.looks == 1) return p.facing;
  if (o.ball.looks == 2) return direction(p.position, {s.around.attack_side * s.around.match.pitch.goal.line, 0.0f, 0.0f});
  return idle() ? -1.0f : math::wrapped_degrees(t.ball_to_him + 180.0f);
}

TableWish TableDribble::wish(float way, float facing, int32_t kind, bool faces) const {
  return {.way = math::wrapped_degrees(way), .facing = math::wrapped_degrees(facing), .kind = kind, .looks = o.ball.looks, .faces = faces, .slides = o.slides, .more_ways = o.more_ways,
          .by_skill = skill_asked()};
}

TableRules::Stances TableDribble::stances_for(float way, int32_t kind, bool faces) const {
  return rules({.to = faces ? TableWish::Look::across : TableWish::Look::along, .way = math::wrapped_degrees(way), .facing = math::wrapped_degrees(faces ? facing_wanted() : way), .kind = kind}).stances();
}

float TableDribble::ball_kmh_in(int32_t match_frames) const {
  const Vec3 v = s.around.ball.step(match_frames, rate());
  return kmh_from(std::sqrt(v.z * v.z + v.x * v.x), rate());
}

TableDribble::Beside TableDribble::beside_ball() const {
  Beside b;
  const Vec3 ball = ball_in(0), u = step_along(ball_way());
  b.off = {p.position.x - ball.x, 0.0f, p.position.z - ball.z};
  b.along = part_along(b.off, ball_way());
  b.metres = std::sqrt(b.along.z * b.along.z + b.along.x * b.along.x);
  const Vec3 v = math::unit(b.along);
  b.ahead = (u.y * v.y + u.x * v.x) + u.z * v.z;
  return b;
}

// Clips.

int32_t TableRules::earliest_leave(float way) const {
  const int32_t out = blend_out(p.clip);
  const auto cancels = animation.info.cancels.of(p.clip);
  const int32_t may = cancels.empty() ? out : frame_of(cancels.front().frame);
  if (way < 0.0f || angle(t.asked_way, way) > 15.0f || (m.to == 0 && m.asked_to != 0) || m.asked_to == 7 || m.asked_to == 12) return may;
  return out;
}

void TableDribble::play(const ClipStart& clip) {
  result.clip = clip;
  p.clip = clip.clip, p.mirrored = clip.mirrored, p.play_speed = clip_speed = clip.speed;
  t.seconds = clip.from, t.played = static_cast<int32_t>(clip.from * rate() + 0.5f), t.since_start = 0, t.touch = 0;
}

// Longer where his body is low or stands across.
float TableDribble::start_fade() const {
  const float seconds = static_cast<float>(m.frames) / rate(), across = std::fabs(math::turn(p.facing, p.body_facing));
  float fade = 0.16666667f, least = 0.1f;
  if (body_low(5)) least = 0.13333334f, fade = std::min(0.23333333f, seconds);
  if (across > 45.0f) fade = std::min(0.26666668f, seconds);
  else if (across > 33.75f) fade = std::min(0.2f, seconds);
  else if (across > 22.5f) least = 0.13333334f;
  const float usual = seconds <= fade ? std::max(least, seconds) : fade, longest = std::max(seconds, fade);
  return usual <= longest ? std::max(std::min(seconds, least), usual) : longest;
}

// The clip of the row that was found begins: his way to the place of its touch, the turn of his body, his feet.
void TableDribble::start(bool by_skill) {
  m.feints_now = m.feints;
  m.feints = m.by_skill = false, m.trick = 151;
  m.since = s.around.match.frame;
  m.bent = 0.0f, m.with_ball = m.holds_on = m.keeps_row = false, m.turns_at = -1;
  if (m.goes_along) {
    m.goes_along = false;
    return follow(false, false);
  }
  const float way = m.wish.way, way_now = m.facing + m.turn, way_after = wrapped_sum(m.facing, m.turn);
  const int32_t column = turn_class(turn_between(way_after, way));
  m.by_skill = (by_skill || t.skill_waits) && m.to == 0, m.counts_as_standing = m.may_leave_early;
  const anim::Touch touch = animation.info.touches.at(m.clip, static_cast<size_t>(m.touch));
  d.turn_class = static_cast<int8_t>(column), d.meant_way = t.asked_way = way, d.way_before_step = t.way_before = way_now;
  m.way_at_touch = way_now, m.facing_at_touch = way_now + (m.mirrored ? -touch.body_angle : touch.body_angle);

  // His body turns to the way of the touch; where the clip turns him by then too, only until that begins.
  const float turn = turn_angle(m.clip, m.mirrored);
  const int32_t from = turn_from(m.clip), meets = touch_frame(m.clip, m.touch);
  BodyOrder::Spin spin{.to = m.facing_at_touch, .frames = m.frames};
  if (m.start_frame != from && m.start_frame - 1 != from && meets > from) {
    if (m.start_frame < from) spin.to = way_now, spin.frames = static_cast<int32_t>(static_cast<float>(from - m.start_frame) / m.play_speed + 0.5f);
    else if (std::fabs(turn) > 0.001f) m.turns_at = m.start_frame;
  }
  spin.frames = std::max(1, spin.frames);
  const float first_turn = math::turn(p.facing, way_after);
  spin.long_way = std::fabs(first_turn) >= 135.0f && std::fabs(first_turn + turn) >= 180.0f;
  result.spin = spin;

  BodyOrder::Glide glide{.to = m.place, .frames = m.frames, .first = last_step()};
  if (m.turns_itself) {
    glide.last = math::turned(step_at_touch(animation, m.clip, m.mirrored, m.touch, m.play_speed, body(), rate()), way_after);
  } else {
    const float now = s.around.kmh, kmh = now >= 13.5f ? now - 2.0f > 16.0f ? 16.0f : std::max(13.5f, now - 2.0f) : now + 2.0f > 13.5f ? 13.5f : std::max(0.0f, now + 2.0f);
    glide.last = per_frame(kmh, rate()) * math::unit(last_step());
  }
  result.glide = glide;
  t.glide_extra = glide.frames > 1 ? std::optional(start_glide(glide, p.position).extra) : std::nullopt;
  result.step.reset(), result.leads.reset();   // of the walk along with the ball that it ends

  result.feet = {.stands = FeetOrder::Stand{math::wrapped_degrees(m.facing_at_touch), FeetOrder::Stand::Turn::with_clip_and_rest}, .lets_go = true};
  if (m.foot_follows && touch.reach_to != 0) result.feet.meets = {.ball = m.ball, .facing = math::wrapped_degrees(m.facing_at_touch), .touch = m.touch, .takes_spot = true};

  play({m.clip, m.mirrored != 0, start_fade(), m.play_speed, static_cast<float>(m.start_frame) / rate()});
  result.touch = t.touch = m.touch;
  d.asked_way = d.goal_way = math::wrapped_degrees(way), d.touch_place = m.ball;
  lead_foot();
  enter(TableStep::playing);
  m.shown_as = m.to != 0 ? 5 : 4;
  result.kick.reset();   // as in the original a touch of this very frame does not send the ball then
  if (!m.wish.slides) {
    m.may_change = false;
    return;
  }
  m.holds_on = (along(m.to) && std::fabs(column_angle(column)) <= 30.0f) || m.to != 0 || along(m.asked_to);
  m.keeps_row = !m.holds_on, m.may_change = m.holds_on && m.wish.more_ways;
}

void TableDribble::lead_foot() {
  if (!m.foot_follows) return;
  const anim::Touch touch = animation.info.touches.at(p.clip, static_cast<size_t>(t.touch));
  if (touch.reach_to != 0 && played() >= frame_of(touch.reach_from)) result.feet.starts = FeetOrder::Start{.swings = true};
}

void TableDribble::turn_on() {
  const int32_t meets = touch_frame(p.clip, t.touch);
  if (meets > m.turns_at && passes(m.turns_at + 1))
    result.spin = BodyOrder::Spin{m.facing_at_touch, static_cast<int32_t>(static_cast<float>(meets - m.turns_at) / p.play_speed + 0.5f) + 1};
}

// Along with the ball.

void TableDribble::follow(bool with_it, bool out_of_skill) {
  m.follows_ball = with_it, m.bent = 0.0f, m.waits = false;
  const float look = facing_wanted(), ball_goes = ball_way();
  const Vec3 u = step_along(ball_goes), off = math::unit(beside_ball().off);
  if (std::fabs((u.y * off.y + u.x * off.x) + u.z * off.z) > 0.7f && along(m.to)) {
    if (!m.wish.slides || m.to != 0) {
      if (apart(p.facing, look) <= 17.5f && apart(p.facing, math::direction_degrees(last_step())) <= 15.0f) m.follows_ball = true;
    } else if ((ball_kmh_soon() > 11.0f || t.ball_distance > 0.7f || apart(p.facing, ball_goes) < 30.0f) && (o.move.speed != 0 || angle(ball_goes, look) < 45.0f)) {
      m.follows_ball = true;
    }
  }
  if (m.follows_ball) go_along(true);
  else wait_for_ball(true, out_of_skill);
}

// He runs with the ball, a clip by its speed.
void TableDribble::go_along(bool begins) {
  static constexpr std::array<int32_t, 3> kClips = {3769, 3770, 3772};
  const float ball_goes = ball_way(), soon = ball_kmh_soon(), own = kmh();
  const Beside b = beside_ball();
  if (!begins && o.move.speed != 0) {
    if (look_for(wish(way_wanted(o.move.speed), facing_wanted(), o.move.speed, faces_by_work()), false).found) {
      m.has_stopped = false;
      return start(skill_asked());
    }
    if (!(idle() || (soon < 5.0f && t.ball_distance <= 1.0f))) return hand_over();
  }
  const int32_t clip = kClips[static_cast<size_t>(by_speed(8.0f, 14.0f, soon))];
  if (own >= ball_kmh_in(0) && t.ball_distance <= 0.5f) m.with_ball = true;
  if (begins || played() >= blend_out(p.clip)) {
    play({clip, p.mirrored, 0.2f});
    result.spin = BodyOrder::Spin{ball_goes, static_cast<int32_t>(rate() * 0.3f + 0.5f)};
  }
  result.glide.reset(), t.glide_extra.reset(), result.ends_glide = true;
  if (m.with_ball) {
    const float share = !(b.ahead <= 1.0f) ? 0.6f : b.metres >= 0.3f ? 1.0f : (b.metres > 0.0f ? b.metres / 0.3f : 0.0f) * 0.4f + 0.6f;
    result.step = scaled(s.around.ball.step(0, rate()), share);
  } else {
    result.leads = ball_goes;
  }
  if (begins) m.shown_as = 4, enter(TableStep::following);
}

// He lets the ball come to him, or steps beside it, turned across its way.
void TableDribble::wait_for_ball(bool begins, bool out_of_skill) {
  struct Row { int32_t turning, clip, other; };
  static constexpr std::array<Row, 3> kRows = {{{531, 2836, 3146}, {531, 2838, 3150}, {597, 2839, 3196}}};
  const int32_t kind = o.move.speed;
  const float ball_goes = ball_way(), soon = ball_kmh_soon(), look = facing_wanted(), asked = kind != 0 && !begins ? way_wanted(kind) : -1.0f;
  const Beside b = beside_ball();
  const Vec3 ball = ball_in(0);
  float way = ball_goes;
  bool mirrored = p.mirrored, again = begins;
  const auto by_side = [&] {   // the side on which he then has the ball
    const Vec3 point = b.along + ball;
    const float off = level(point, p.position) < 0.3f ? math::wrapped_degrees(look) - way : way - math::wrapped_degrees(direction(point, p.position));
    mirrored = math::turn(0.0f, off) > 0.0f;
  };
  if (begins) {
    if (t.in_action && !out_of_skill && one_of(m.to, {5, 6, 10, 11})) again = false, mirrored = turn_between(d.meant_way, p.facing) > 0.0f;
    else by_side();
  } else if (b.ahead >= 0.0f && soon < 2.5f && asked >= 0.0f && angle(ball_goes, asked) >= 130.0f) {
    way = math::wrapped_degrees(way + 180.0f);
    if (apart(d.meant_way, way) >= 45.0f) again = true, by_side();
  }
  float aim = ball_goes + (mirrored ? 90.0f : -90.0f);

  // How fast he goes.
  int32_t index = 0;
  bool usual = true;
  if (asked >= 0.0f && !t.other_skill_waits) {
    const TableRules::Found found = look_for(wish(asked, look, kind, faces_by_work()), true);
    if (found.found) {
      m.has_stopped = false;
      return start(skill_asked());
    }
    if (b.ahead > 0.0f && b.metres > 1.2f) return hand_over();
    if (one_of(found.reason, {4, 10})) usual = b.ahead >= 0.0f && b.metres < 0.15f, index = usual ? 0 : 2;
    else if (one_of(found.reason, {5, 6, 11, 12})) usual = false;
  }
  if (usual) {
    index = by_speed(6.0f, 10.0f, soon);
    if (m.with_ball) {
      for (int32_t i = 0; i < 3; ++i)
        if (const Row& row = kRows[static_cast<size_t>(i)]; one_of(p.clip, {row.clip, row.other}) && index > i) {
          index = i;
          break;
        }
    } else {
      bool close = true;
      if (b.ahead <= 0.0f) {
        close = idle() && b.metres < 0.3f;
        index = idle() && b.metres <= 0.4f ? std::min(2, std::max(index, 1)) : 2;
      } else if (index > 0) {
        --index;
      }
      if (close && index < 2 && (b.ahead >= 0.0f || b.metres <= 0.125f)) m.with_ball = true;
    }
  }

  // His clip and the turn of his body.
  const Row& row = kRows[static_cast<size_t>(index)];
  int32_t clip = row.clip, how = 2;
  bool starts_clip = true;
  const auto turn_with = [&](float to, float frames) { result.spin = BodyOrder::Spin{to, static_cast<int32_t>(frames)}; };
  if (begins) {
    if (t.other_action == 4 && std::fabs(math::turn(p.facing, math::direction_degrees(last_step()))) < 15.0f && std::fabs(math::turn(p.facing, way)) <= 30.0f && ball_kmh_in(0) >= 13.200001f)
      m.waits = true, clip = row.turning, how = 0, result.spin.reset(), result.ends_spin = true;
  } else if (m.waits) {
    const auto cancels = animation.info.cancels.of(p.clip);
    const int32_t may = cancels.empty() ? 0 : frame_of(cancels.front().frame), from = turn_from(clip);
    if (const float turn = turn_angle(clip, p.mirrored); from <= 0 && std::fabs(turn) >= 5.0f && passes(from))
      aim = p.facing + turn, turn_with(aim, static_cast<float>(turn_to(clip) - from) / rate());
    starts_clip = !((may <= 0 || played() < may) && played() < blend_out(p.clip));
    if (starts_clip) m.waits = false;
  } else {
    starts_clip = clip != p.clip || (again && mirrored != p.mirrored);
  }
  if (starts_clip) {
    play({clip, mirrored, 0.2f, 1.0f, 0.0f, how});
    if (m.waits) {
      const float turn = turn_angle(clip, mirrored);
      const int32_t from = turn_from(clip);
      m.from = 0, m.to = turn <= 0.0f ? 5 : 10;
      if (from <= 0 && std::fabs(turn) >= 5.0f) aim = p.facing + turn, turn_with(aim, static_cast<float>(turn_to(clip) - from) / rate());
    } else if (std::fabs(math::turn(d.goal_way, math::wrapped_degrees(aim))) > 3.0f) {
      m.from = m.to = math::turn(math::wrapped_degrees(ball_goes), math::wrapped_degrees(aim)) > 0.0f ? 10 : 5;
      turn_with(aim, rate() * 0.3f + 0.5f);
    }
    d.goal_way = math::wrapped_degrees(aim);
  }

  // His way: beside the line of the ball, not on it.
  float least = idle() && !looks_at_point() ? 0.45f : 0.2f, share = 0.0f, side_way = 0.0f;
  bool bends = false, back = false;
  const float off = level(b.off, b.along);
  const Vec3 to_ball = ball - p.position;
  Vec3 front;
  go(front, math::wrapped_degrees(aim), 1.0f);
  if ((to_ball.y * front.y + to_ball.x * front.x) + to_ball.z * front.z < 0.05f) {
    share = 1.0f, bends = back = true;
  } else if (least > off) {
    share = off <= 0.0f ? 1.0f : (off - least) / (0.0f - least), bends = back = true;
  } else {
    least = least + 0.1f;
    if (off > least) share = off < least + 0.1f ? (off - least) / ((least + 0.1f) - least) : 1.0f, bends = true;
  }
  if (bends) {
    side_way = way + (p.mirrored != back ? 90.0f : -90.0f);
    const float towards = turned_towards(way, side_way, 50.0f);
    m.bent = (share * 1.25f + 0.25f) + m.bent;
    way = math::wrapped_degrees(turned_towards(way, towards, m.bent));
  }
  result.glide.reset(), t.glide_extra.reset(), result.ends_glide = true;
  if (!m.with_ball) {
    result.leads = way;
  } else {
    Vec3 step = s.around.ball.step(0, rate());
    step.y = 0.0f;
    if (b.ahead > 0.0f) step = scaled(step, 0.7f);
    else if (const float fast = std::max(ball_kmh_in(0), kmh()); !idle() && fast < 13.5f) step = scaled(math::unit(step), per_frame(fast + 3.0f, rate()));
    if (bends) go(step, math::wrapped_degrees(side_way), 2000.0f / (rate() * 3600.0f));
    result.step = step;
  }
  d.turn_class = static_cast<int8_t>(turn_class(turn_between(p.facing, way))), d.meant_way = t.asked_way = way;
  if (begins) m.shown_as = 5, enter(TableStep::following);
}

// What comes next.

int32_t TableDribble::may_change_row(int32_t kind, float way, bool for_skill) const {
  const int32_t now = played(), meets = touch_frame(p.clip, t.touch), before = touch_before(p.play_speed), from = turn_from(p.clip), to = turn_to(p.clip);
  const bool follows = t.in_action && m.step == TableStep::following;
  if (follows) return 1;
  if (m.wish.to_place || feint_plays()) return 0;
  const float off = angle(d.meant_way, way), ball_off = angle(ball_way(), d.meant_way);
  if (m.by_skill && (kind != 4 || way < 0.0f || off < 20.0f)) return 0;
  if (now >= meets || kind == 0) return 0;
  if (!t.skill_waits && m.touch >= t.touch && !for_skill) {
    if (m.holds_on && ball_off >= 25.0f) return 0;
    if (m.keeps_row && !m.may_change) {
      const float since = static_cast<float>(t.since_start);
      return m.wish.slides && m.to == 0 && way >= 0.0f && off <= 20.0f && since * p.play_speed < 3.0f && (since + 1.0f) * p.play_speed >= 3.0f ? 2 : 0;
    }
  }
  if (now > meets - 1 || (t.since_start > last_change(1, d.turn_class) && now <= before + 6)) return 0;
  if (std::fabs(turn_angle(p.clip, p.mirrored)) >= 120.0f && (std::fabs(stance_angle(m.to)) < 150.0f || ball_off > 15.0f || m.touch >= t.touch)) {
    const float share = off <= 100.0f ? 0.0f : off < 140.0f ? (off - 100.0f) / 40.0f : 1.0f;
    int32_t late = static_cast<int32_t>(static_cast<float>(frames(5.0f)) * share + static_cast<float>(earliest_leave(-1.0f)));
    if (p.clip == 4085 && now > late && off <= 60.0f) late = 40;
    if (now <= late) {
      const bool turns = now >= from && now <= to + frames(2.0f);
      if (turns || (t.touch != 0 && t.touch < touches())) return 0;
    }
  }
  if ((m.to == 7 || m.to == 12) && apart(d.meant_way, p.facing) < 100.0f) return 0;
  if (way < 0.0f) return 1;
  const int32_t left = meets - now;
  const bool sprints = kind == 4 && m.wish.kind != 4;
  if (apart(p.facing, way) < (left <= frames(6.0f) ? 60.0f : 22.5f) && !sprints) return 0;
  if (left < frames(sprints ? 3.0f : 6.0f) || (off < 20.0f && kind == m.wish.kind)) return 0;
  return off < 30.0f && now - m.start_frame > frames(4.0f) && !sprints ? 0 : 1;
}

bool TableDribble::may_go_over(int32_t kind, float way, bool faces) const {
  const int32_t may = may_change_row(o.move.speed, way, false);
  if (may == 0) return false;
  if (may == 2 || (t.in_action && m.step == TableStep::following) || (kind == 4 && m.wish.kind < 4)) return true;
  const float off = angle(d.meant_way, way);
  if (m.asked_to == 0 && !faces && off <= 15.0f) return false;
  if (off >= 15.0f || (m.wish.kind != o.move.speed && o.move.speed == 4)) return true;
  return !m.wish.slides && m.to == 0 && o.slides;
}

void TableDribble::go_over(int32_t kind, float way, bool faces) {
  if (!may_go_over(kind, way, faces) || touches() == 0 || t.touch > touches() - 1) return;
  int32_t left = -1;
  if (t.touch <= m.touch && angle(d.meant_way, way) < 70.0f) left = static_cast<int32_t>(static_cast<float>(touch_frame(p.clip, t.touch) - played()) / p.play_speed + 0.5f);
  if (look_for(wish(way, facing_wanted(), kind, faces), false, left).found) start(skill_asked());
}

bool TableDribble::clip_lets_go(int32_t kind, bool for_skill) const {
  const int32_t now = played(), count = touches(), may = earliest_leave(-1.0f), last = t.touch - 1;
  if (count < 1 || now >= blend_out(p.clip)) return true;
  const int32_t touched = touch_before(), touched_at_speed = touch_before(p.play_speed);
  const bool follows = t.in_action && m.step == TableStep::following;
  if (!follows && feint_plays() && static_cast<float>(now) / static_cast<float>(blend_out(p.clip)) <= 0.8f) return false;
  if (m.by_skill && !stops(m.pace)) return false;
  const float turn = turn_angle(p.clip, p.mirrored), ball_goes = ball_way();
  if (std::fabs(turn) >= 150.0f && (std::fabs(stance_angle(m.to)) < 150.0f || apart(p.facing, ball_goes) < 150.0f)) {
    if (t.touch != 0 && t.touch != count) return false;
    if (now < may + 4 || std::fabs(stance_angle(m.to) + turn) > 180.0f) return false;
  }
  if (touched_at_speed == 0 || now <= touched) return false;
  int32_t next = touch_frame(p.clip, t.touch);
  if (next < touched_at_speed) next = touched;
  if (!for_skill) {
    if (t.touch == count) {
      if (now <= touched_at_speed + frames(4.0f)) return false;
    } else if (t.touch != last && now >= touched_at_speed + 4 && now < next - 6) {
      return true;
    }
    if (m.feints ? now < touched + static_cast<int32_t>(rate() * 0.1f + 0.5f) : now < may) return false;
  }
  if (m.feints) return true;
  if (kind == 0) return !follows && reaches_far(animation.dribbles.all()[static_cast<size_t>(m.row)].clip);
  return !(!follows && m.to == 0 && !stops(m.pace) && std::fabs(turn) > 50.0f && angle(ball_goes, d.meant_way) <= 30.0f && angle(ball_goes, math::direction_degrees(last_step())) >= 40.0f);
}

bool TableDribble::may_go_on(int32_t kind, float way, bool faces) const {
  if (!clip_lets_go(o.move.speed, false)) return false;
  if (played() >= blend_out(p.clip) || m.feints) return true;
  const bool turned = angle(d.meant_way, way) >= 30.0f;
  const TableStance to = stances_for(way, kind, faces).to;
  if (m.from != m.to && m.from == 0 && !turned) return false;
  const float ball_goes = ball_way();
  if (angle(ball_goes, way) <= 30.0f && kmh() <= 6.8f && one_of(m.pace, {1, 5, 6, 9})) return false;
  if (m.to != 0 || (m.asked_to == 0 && !m.wish.slides) || m.leaves_late) {
    if ((m.to != 0) == faces && (m.wish.kind != 0 || o.move.speed <= 0) && !turned && to == m.to) return angle(d.meant_way, ball_goes) >= 15.0f;
    return true;
  }
  if (way >= 0.0f && angle(ball_goes, way) <= 15.0f) return false;
  return played() >= earliest_leave(way) && played() >= frames(6.0f) + touch_frame(p.clip, m.touch);
}

void TableDribble::leave_or_go_on(int32_t kind, float way, bool faces) {
  const bool over = played() >= blend_out(p.clip), may = played() >= earliest_leave(way);
  const bool far = angle(d.meant_way, way) >= (along(m.from) && m.to != 0 ? 37.5f : 30.0f);
  const float look = faces ? facing_wanted() : way;
  const TableStance to = stances_for(way, kind, faces).to;
  if (!may_go_on(kind, way, faces)) return;
  if (over) m.feints = false, m.trick = 151;
  const bool by_skill = skill_asked(), across = m.to != 0;
  if (!((!looks_at_point() && kind == 0) || (o.move.speed == 0 && o.ball.looks == 0)) && !(m.to == 0 && over)) {
    const bool same = !over && !far && kind == m.wish.kind && ((faces == across && m.keeps_facing) || (faces && m.wish.faces)) && along(m.asked_to) == along(m.to) && along(m.asked_to) == along(to) &&
                      (m.asked_to != 0) == across && (m.asked_to != 0) == (to != 0);
    if (!same && (!over || !t.feint_waits) && look_for(wish(way, look, kind, faces), true).found) return start(by_skill);
  }
  if (!over) {
    if (by_skill && may && stops(m.pace)) hand_over();
    return;
  }

  // Nothing follows the clip: he stays with the ball, or the plain dribble takes over.
  bool stays = t.feint_waits && across;
  if (!stops(m.pace) && !into_sprint(m.pace) && m.to != 7 && m.to != 12) {
    bool by_stance = !idle();
    if (faces) {
      if (!m.wish.slides && across) stays = true;
      else if (m.asked_to != 0 && idle()) stays = true;
      else if (m.asked_to != 0 && ball_kmh_soon() <= 5.0f && t.ball_distance <= 0.8f) stays = true;
    }
    if (by_stance && !along(m.to) && std::fabs(stance_angle(m.to)) < 150.0f) {
      stays = true;
    } else {
      if (m.wish.slides && ((std::fabs(stance_angle(m.asked_to)) <= 30.0f && apart(p.facing, math::direction_degrees(last_step())) <= 10.0f) || across)) stays = true;
      if (across && idle()) stays = true;
    }
  }
  if (stays && angle(ball_way(), math::direction_degrees(last_step())) < 100.0f) follow(false, false);
  else hand_over();
}

void TableDribble::next_step() {
  int32_t kind = o.move.speed;
  bool faces = faces_by_work();
  float way = way_wanted(kind);
  if (m.feints) way = m.trick_way, faces = false;
  const int32_t now = played(), out = blend_out(p.clip);
  if (kind == 0) {
    const bool sideways = m.to != 7 && m.to != 12;
    if (sideways && !m.has_stopped) {
      faces = true, kind = 3, way = ball_way();
    } else {
      if (sideways && m.step != TableStep::following && m.to != 0 && now >= out && m.wish.kind != 0) {
        int32_t leave = earliest_leave(way);
        if (now > leave) {
          const int32_t before = touch_before(p.play_speed);
          leave = (before == 0 ? touch_frame(p.clip, t.touch) : before) + 2;
        }
        if (std::fabs(stance_angle(m.to)) < 180.0f && now >= leave) return follow(false, false);
      }
      if (m.wish.kind == 0 && now < out) return;
    }
  }
  go_over(kind, way, faces_by_work());
  leave_or_go_on(kind, way, faces);
}

// Looking at a place he was told, he may take a step that turns him to it; and he comes to rest with a ball that hardly rolls.
void TableDribble::look_aside() {
  const bool follows = m.step == TableStep::following;
  float look = -1.0f;
  if (looks_at_point()) {
    look = facing_wanted();
    if ((follows ? !m.follows_ball : m.to != 0) && o.ball.looks == 2 && apart(p.facing, look) <= 45.0f) look = p.facing;
  }
  if (!follows && stops(m.pace) && !(look >= 0.0f && apart(m.wish.facing, look) > 30.0f)) return;
  if (looks_at_point() && look >= 0.0f) {
    TableWish w = wish(ball_way(), look, 0, true);
    w.slides = w.more_ways = false;
    if (look_for(w, false).found) return start(skill_asked());
  }
  if (!follows || o.move.speed != 0 || !(ball_kmh_soon() <= (m.follows_ball ? 3.0f : 0.8f))) return;
  if (m.follows_ball || !(beside_ball().metres > 0.4f)) hand_over();
}

bool TableDribble::may_leave(int32_t action) const {
  if (action != 18) return !m.holds_on && !(t.in_action && (action == 4 || action == 5));
  const bool follows = t.in_action && m.step == TableStep::following;
  return follows || may_change_row(3, -1.0f, true) == 0 || !clip_lets_go(3, true);
}

void TableDribble::frame() {
  static constexpr uint32_t kFeints = 0x302003C;   // the numbers of skill moves that are rows of the table
  const MoveMatch& match = s.around.match;
  if ((match.touch_player != s.around.player && match.touch_frame == match.frame) || match.phase != 1 || !s.around.team_has_ball) {
    result.leaves_for = 2;
    return;
  }
  if (!m.feints && t.feint_waits && t.trick >= 0 && t.trick <= 25 && (kFeints >> t.trick & 1) != 0 && m.step != TableStep::entering && (m.to == 0 || m.touch < t.touch))
    m.feints = true, m.trick = t.trick, m.trick_way = t.trick_way;
  if (m.counts_as_standing && t.touch > m.touch) m.counts_as_standing = false;
  if (m.step == TableStep::entering) return start(false);
  const bool followed = m.step == TableStep::following;
  if (!followed) {
    lead_foot();
    turn_on();
    if (s.touch_counts && passes(touch_frame(p.clip, t.touch))) touch_ball();
    next_step();
  } else if (m.follows_ball) {
    go_along(false);
  } else {
    wait_for_ball(false, false);
  }
  if (!result.leaves_for && (followed || m.step == TableStep::playing)) look_aside();
  else if (result.leaves_for && looks_at_point()) result.missing = true;   // the original asks the rules of look_aside() even then, for the first frame of the dribble that took over
}

bool TableDribble::begin(const TableBegin& how) {
  int32_t kind = o.move.speed;
  float facing = facing_wanted();
  bool to_place = false;
  if (how.stops) {
    kind = 0;
    if (!how.stops_at_first) facing = direction(p.position, how.look_at), to_place = true;
  }
  TableWish w = wish(way_wanted(kind), facing, kind, faces_by_work());
  w.begins = true, w.to_place = to_place;
  if (t.skill_waits && kind != 0) w.kind = 4, w.slides = false;
  // Asked to go away from the goal while he faces it at speed: he looks back over his way first (probable).
  const MoveNeighbour& self = s.around.players[static_cast<size_t>(s.around.player)];
  const bool looks_back = !how.stops_at_first && w.faces && angle(s.around.to_line, how.way) >= 150.0f && apart(p.facing, how.way) >= 150.0f && self.kmh >= 18.4f;
  if (looks_back) w.looks = 1, w.kind = 0, w.facing = p.facing;
  else if (kind == 0 && !how.also_slow) return false;
  if (!takes(w)) return false;
  take_over();
  return true;
}

bool TableDribble::leads_on(float way) {
  TableWish w = wish(way, facing_wanted(), o.move.speed, faces_by_work());
  w.begins = w.feints = true;
  return takes(w);
}

bool TableDribble::takes(const TableWish& w) {
  int32_t left = -1;
  if (!t.in_action && t.touch + 1 <= touches())
    if (const int32_t meets = touch_frame(p.clip, t.touch); played() < meets) left = static_cast<int32_t>(static_cast<float>(meets - played()) / p.play_speed + 0.5f);
  const TableRules::Found found = look_for(w, false, left);
  if (found.found) m.shown_as = found.shown_as();
  return found.found;
}

void TableDribble::take_over() {
  m.step = m.step_before = TableStep::entering, m.bent = 0.0f;
  m.holds_on = m.may_change = m.with_ball = m.has_stopped = false;
  t.in_action = true;
  if (t.other_action == 18 && !m.wish.feints) {
    m.keeps_row = m.goes_along = false;
    follow(std::fabs(column_angle(d.turn_class)) < 5.0f, true);
  }
}

DribbleResult table_dribble(const TableOrder& order, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation) {
  TableDribble frame(order, memory, dribble, motion, situation);
  frame.frame();
  return frame.result;
}

bool turns_by_table(const TableDribbleMemory& m) {
  if (m.step == TableStep::following) return !m.follows_ball;
  if (m.step != TableStep::playing || m.turns_itself || m.from != m.to) return false;
  const float off = std::fabs(stance_angle(m.to));
  return off >= 30.0f && off <= 150.0f;
}

std::optional<DribbleResult> begin_table_dribble(const TableOrder& order, const TableBegin& how, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion,
                                                 const TableSituation& situation) {
  TableDribble frame(order, memory, dribble, motion, situation);
  if (!frame.begin(how)) return {};
  return frame.result;
}

bool leads_on_by_table(const TableOrder& order, float way, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation) {
  return TableDribble(order, memory, dribble, motion, situation).leads_on(way);
}

DribbleResult take_over_by_table(const TableOrder& order, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation) {
  TableDribble frame(order, memory, dribble, motion, situation);
  frame.take_over();
  return frame.result;
}

bool may_leave_table_dribble(int32_t action, const TableOrder& order, const TableDribbleMemory& memory, const DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation) {
  TableDribbleMemory m = memory;
  DribbleMemory d = dribble;
  return TableDribble(order, m, d, motion, situation).may_leave(action);
}

}  // namespace pes::match
