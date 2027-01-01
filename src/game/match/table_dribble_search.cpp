// The search for the row of the table with which a player goes on: how he stands to his way, with which foot, and the first row, best first, whose touch he can
// reach by bending his speed a little.
// Source: PES2021.exe 1.01.00, 0x140802B60 with 0x1407FA2C0, 0x1407F9DB0, 0x1407FBA90, 0x1407FA150, 0x1407F4EA0.
#include <algorithm>
#include <cmath>

#include "match/player_table_dribble_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using anim::DribbleClip;

namespace {
constexpr int32_t kLetHimRun = 6;   // MoveMatch::touch_kind after a touch of a dribble
constexpr float kBallOnGround = 0.3260578f;  // the ball counts as low below this height
constexpr float kReachableHeight = 0.8f;  // metres: above it no row is looked for

float signed_as(float v, float length) { return (v >= 0.0f ? 1.0f : -1.0f) * length; }
}  // namespace

Vec3 step_along(float way) {
  Vec3 d;
  go(d, math::wrapped_degrees(way), 1.0f);
  if (const float length = std::sqrt((d.x * d.x + 0.0f) + d.z * d.z); length != 0.0f) d.x = d.x / length, d.z = d.z / length;
  return d;
}
Vec3 part_along(const Vec3& v, float way) {
  const Vec3 d = step_along(way);
  const float whole = std::sqrt((d.x * d.x + d.y * d.y) + d.z * d.z);
  if (!(whole > 0.0f)) return {};
  return scaled(d, ((v.x * d.x + v.y * d.y) + v.z * d.z) / (whole * whole));
}

float ways_of_late_share(float turns) { return turns <= 4.0f ? 1.0f : turns < 6.0f ? (turns - 6.0f) * -0.5f : 0.0f; }

// To which side he turns when he goes across his front.
TableStance TableRules::across() const {
  const float off = turn_between(p.facing, w.way);
  if (std::fabs(off) > 35.0f) return off >= 0.0f ? 5 : 10;
  return turn_between(w.way, w.facing) >= 0.0f ? 10 : 5;
}

TableRules::Stances TableRules::stances() const {
  const float step_way = math::direction_degrees(last_step()), way_of_ball = ball_way(), own_kmh = kmh();
  const float to_ball = math::wrapped_degrees(t.ball_to_him + 180.0f);
  const bool his = has_ball(), waits_on = plays_step_2() && !m.follows_ball;
  float off_step = turn_between(p.facing, step_way);
  Stances n;

  const auto stands_now = [&]() -> TableStance {   // 1: across, whichever way it is
    if (w.from == TableWish::Look::along) return 0;
    if (w.from == TableWish::Look::across) return 1;
    if (in_action()) {
      if (backwards(m.to) && (m.from == m.to || apart(p.facing, step_way) >= 160.0f)) return 1;
      if (waits_on) return 1;
      if (m.wish.kind == 0 && own_kmh <= 11.0f) return 0;
      if (t.skill_waits && (std::fabs(off_step) < 22.5f || apart(p.facing, to_ball) < 22.5f)) return 0;
      if (clip_over()) return m.to;
      if (m.to != 0) return 1;
    }
    float most = 30.0f;
    if (in_other(4)) {
      const float turn = turn_angle(p.clip, p.mirrored);
      most = std::fabs(turn) < 5.0f || share_played() < 0.5f || apart(t.asked_way, way_of_ball) > 15.0f ? 45.0f : 60.0f;
    }
    if (std::fabs(off_step) < most || own_kmh <= 6.0f) return 0;
    if (!his && !(own_kmh > 11.0f) && apart(p.facing, to_ball) <= 65.0f) return 0;
    return 1;
  };
  n.from = stands_now();
  if (in_other(4)) {
    n.from = 0;
  } else if (n.from == 1) {
    if (waits_on) {
      off_step = turn_between(p.facing, way_of_ball);
      if (std::fabs(90.0f - std::fabs(off_step)) <= 40.0f) off_step = signed_as(off_step, 90.0f);
    }
    n.from = stance_for(off_step);
  }
  if (in_action() && t.since_start < 6 && m.from == 0) n.from = 0;

  const float after = turn_between(w.facing, w.way);
  if (w.kind == 0 || m.feints || w.to == TableWish::Look::along) return n;
  if (w.to == TableWish::Look::judged && std::fabs(after) < 22.5f) return n;
  n.to = stance_for(after);
  if (w.slides) {
    const float off_way = apart(p.facing, w.way), off_look = apart(p.facing, w.facing);
    if (off_look >= 112.5f && (his || !(apart(p.facing, to_ball) > 25.0f))) {
      const float wide = std::fabs(after);
      if (off_way >= 30.0f && wide >= 20.0f && wide <= 135.0f) {
        n.to = after >= 0.0f ? 5 : 10, n.aside = true;
        return n;
      }
    }
    if (n.to != 5 && n.to != 10) {
      const bool half_turn = one_of(n.to, {6, 7, 11, 12});
      if ((!half_turn || (apart(p.facing, to_ball) > 30.0f && off_look > 30.0f)) && off_way >= 30.0f) {
        n.to = across();
        if (off_look >= 120.0f) return n.to = 0, n;
      }
    }
    if (off_way >= 30.0f && off_way <= 140.0f) n.to = across();
    if ((n.from == 0 || !his) && apart(w.facing, std::fmod(w.way - stance_angle(n.to), 360.0f)) >= 120.0f) n.to = 0;
  } else if (along(n.to)) {
    // He looks almost where he goes: across only when it is far enough, more so near the opponents' goal.
    n.to = 3;
    const PitchMeasures& pitch = s.around.match.pitch;
    const float aside = std::fabs(p.position.z), wide = pitch.goal_area_half_width, inner = wide * 0.8f;
    const float middle = inner < aside ? aside < wide ? (aside - wide) / (inner - wide) : 0.0f : 1.0f;
    const float from = pitch.goal.line * 0.3f, to = pitch.goal.line * 0.5f, forward = s.around.attack_side * p.position.x;
    const float near_goal = from < forward ? forward < to ? (forward - from) / (to - from) : 1.0f : 0.0f;
    float least = middle * 5.0f + 5.0f;
    if (middle >= 1.0f) least = least + near_goal * 10.0f;
    if (std::fabs(after) >= least) n.to = after >= 0.0f ? 4 : 9;
  }
  return n;
}

// Whether the clip may be left early for another one. 0x1407FBA90
bool TableRules::leaves_early(TableStance from, TableStance to) const {
  if (w.kind == 0) return false;
  const bool early = in_action() && m.step != TableStep::following && starts(m.pace) && played() < touch_frame(p.clip, m.touch) - 6;
  if (backwards(from)) return to != 0 && early;
  return kmh() < 5.0f || (t.gait == 1 && played() < touch_frame(p.clip, t.touch)) || early;
}

// Which of the reasons 3 and 4 a miss to this side counts as; 10: neither. 0x1407FA150
int32_t TableRules::side_of_miss(float way, int32_t reason) const {
  if (reason != 3 && !(reason >= 10 && reason <= 12)) return 10;
  const float off_ball_way = turn_between(math::wrapped_degrees(way), ball_way());
  const float off_ball = turn_between(math::wrapped_degrees(way), math::wrapped_degrees(direction(p.position, ball_in(0))));
  return ((off_ball_way > 0.0f) != (off_ball > 0.0f)) + 3;
}

TableRules::Foot TableRules::foot_for(const Search& k) const {
  const auto one_if = [](bool v) { return v ? Foot::one : Foot::other; };
  const auto of_clip = [&] {
    const uint8_t part = animation.info.touches.at(p.clip, static_cast<size_t>(t.touch)).part;
    return one_if((p.mirrored ? anim::mirrored_part(part) : part) > 3);
  };
  if (k.left >= 0) return of_clip();
  if (w.kind == 0) return Foot::any;
  const float off_way = k.off_way, wide = std::fabs(stance_angle(k.to));
  if (!in_action()) return wide < 150.0f && wide > 5.0f ? one_if(!(off_way < 0.0f)) : Foot::any;

  if (std::fabs(k.off_stance) <= 20.0f && wide < 150.0f && m.to != 0 && k.to != 0 && apart(m.wish.facing, p.facing) >= 80.0f) return one_if(!(off_way < 0.0f));
  const float way_of_ball = k.ball_way;
  if ((k.to == 7 || k.to == 12) && plays_step_2() && !m.follows_ball) return one_if(!(turn_between(p.facing, way_of_ball) < 0.0f));
  const bool low_part = t.touch_part <= 3;
  bool keeps_foot = false;
  if (m.from == m.to && m.from != 0 && angle(way_of_ball, w.way) <= 30.0f) keeps_foot = true;
  else if (k.goes_on && plays_with_sole(animation.dribbles.all()[static_cast<size_t>(m.row)].clip)) keeps_foot = wide >= 150.0f;

  const auto by_rules = [&]() -> std::optional<Foot> {
    if (w.by_skill) {
      if (const float v = std::fabs(off_way); !m.by_skill && v >= 30.0f && v <= 135.0f) return one_if(!(off_way <= 0.0f));
      return {};
    }
    if (k.goes_on && k.to != 0 && angle(way_of_ball, w.way) <= 20.0f) {
      if (s.around.match.touch_player != s.around.player) return {};
      return one_if(keeps_foot ? !low_part : low_part);
    }
    if (keeps_foot && k.goes_on) return one_if(!low_part);
    if (m.to == 0 && w.kind >= 3 && std::fabs(off_way) >= 45.0f) return one_if(!(off_way < 0.0f));
    const Vec3 past = part_along(p.position - k.ball_14, way_of_ball);   // from where the ball will be to the place on its way beside him
    const float metres = std::sqrt(past.z * past.z + past.x * past.x);
    if (metres > 0.2f) {
      if (one_of(m.to, {4, 5, 9, 10}) && std::fabs(off_way) <= 60.0f) return one_if(!(k.off_stance < 0.0f));
      if (std::fabs(off_way) < 30.0f || metres >= 1.0f) return one_if(!(turn_between(p.facing, direction(p.position, k.ball_14)) >= 0.0f));
      return one_if(!(off_way < 0.0f));
    }
    Vec3 ahead;
    go(ahead, math::wrapped_degrees(way_of_ball), 1.0f);
    if (past.x * ahead.x + past.z * ahead.z < 0.0f) {
      if (k.to != 0) return one_if(k.to < 8);
      return m.to != 0 ? one_if(!(off_way < 0.0f)) : Foot::one;
    }
    return {};
  };
  if (const std::optional<Foot> found = by_rules()) return *found;
  return m.to == 7 || m.to == 12 ? of_clip() : Foot::any;
}

// By how much his speed may be bent for this row, km/h.
TableRules::Bend TableRules::bend_for(const DribbleClip& row, const Search& k) const {
  const bool action = in_action(), step_2 = plays_step_2();
  const float few = k.goes_on ? 3.0f : 2.0f, own_kmh = k.kmh, distance = t.ball_distance;
  Bend b{.faster = few, .backwards = k.owns ? 6.0f : few, .slower = 4.0f, .sideways = k.owns ? 5.0f : few, .sideways_slower = 4.0f, .play_speed = k.play_speed};
  float backwards_base = b.backwards;
  if (row.clip == 4085) {
    b.slower = 5.0f;
    if (k.play_speed <= 1.2f) b.play_speed = std::min(1.2f, k.play_speed + 0.1f);
  }
  if (row.keeps_facing) {
    if (own_kmh > 15.2f && row.from != row.to && s.around.match.touch_kind == kLetHimRun) b.faster = 0.0f;
    if (k.from == 0 && k.to != 0) b.faster = b.faster + 2.5f;
  }
  if (own_kmh >= 17.6f) b.faster = 0.0f;
  else if (own_kmh < 7.5f && row.from == 0 && !starts(row.pace)) b.faster = b.faster * 0.5f;
  const float off_stance = std::fabs(k.off_stance);
  if (action && m.to != 0 && k.to == 0 && own_kmh < 16.0f && w.kind >= 3) {
    const float share = off_stance > 20.0f ? off_stance < 120.0f ? (off_stance - 120.0f) / -100.0f : 0.0f : 1.0f;
    b.faster = b.faster + share * 3.0f;
  }
  if (w.by_skill && k.crosses) b.faster = b.faster + 9.0f;
  if (k.owns && (std::fabs(animation.info.ends.at(row.clip).way_turn) > 67.5f || along(row.from) != along(row.to) || off_stance > 35.0f))
    b.sideways = b.sideways + (1.0f - k.slow * 0.7f) * 5.0f;
  b.faster = b.faster + k.body_ahead;
  if (k.ball_kmh <= 0.0f && distance <= 0.4f) backwards_base = backwards_base + 2.5f, b.backwards = backwards_base;
  if ((!step_2 || !m.waits) && !backwards(k.from) && backwards(k.to) && own_kmh < 16.0f) {
    b.faster = std::max(off_stance > 60.0f ? 5.0f : 8.5f, b.faster);
    b.backwards = backwards_base + 1.5f;
  }
  if (k.feints && row.strain != 0) {
    if (row.strain == 2) b.faster = b.faster + 3.0f;
    else if (own_kmh >= (b.slower + 2.5f) + 0.5f) b.slower = b.slower + 2.5f;
  }

  if (w.kind == 0) {
    b.sideways = b.sideways + 2.5f, b.sideways_slower = 5.5f, b.slower = b.slower + 1.5f;
  } else {
    const float before = b.faster;
    if (!along(k.from) && row.to == 0) b.sideways = b.sideways + 1.5f;
    const auto another_way = [&] {
      if (row.pace == DribbleClip::starts) {
        if (!k.owns || own_kmh >= 6.5f) return;
        if (apart(p.facing, math::direction_degrees(last_step())) > 60.0f) {
          if (!w.slides) return;
          b.faster = b.faster + 2.5f;
        }
      } else if (row.pace != DribbleClip::starts_sprint) {
        if (k.from == 0 && w.slides && row.to != 0) b.sideways = b.sideways + 5.0f;
        if (k.owns && !(own_kmh >= 7.7f) && !(k.body_ahead > 3.0f)) b.faster = b.faster + (3.0f - k.body_ahead) * k.unhurried;
        return;
      }
      if (!k.owns || !(own_kmh < 6.5f)) return;
      const bool out_of_a_stop = action && !step_2 && k.goes_on && stops(m.pace) && apart(p.facing, math::wrapped_degrees(t.ball_to_him + 180.0f)) <= 60.0f;
      if (w.kind != 4) b.faster = b.faster + k.unhurried * 2.5f;   // the original asks for less than 13.2 km/h, too, which holds here
      else b.faster = out_of_a_stop ? 10.0f : 7.5f;
    };
    if (k.new_way) another_way();
    if (row.to != 0 && k.from != 0) {
      if (own_kmh <= 14.4f && !step_2 && std::fabs(before - b.faster) < 0.001f) b.faster = b.faster + 3.0f;
      b.slower = b.slower + 3.0f;
    }
  }
  if (!k.goes_on && action) {
    if (m.by_skill) b.slower = b.slower + 5.0f;
    else if (m.to == 0 && k.to != 0) b.slower = b.slower + 2.5f;
  }
  if (k.turns_back) {
    if (row.pace == DribbleClip::starts && own_kmh < 6.5f && k.from != 0) b.faster = k.from == 6 || k.from == 11 ? 12.5f : 11.0f;
    b.sideways = 15.0f;
    if (backwards(row.to)) b.slower = 15.0f;
  }
  if (k.goes_on && k.feints) b.backwards = 0.0f;
  if (row.strain == 1) {
    b.faster = std::min(b.faster, 3.0f), b.backwards = 0.0f;
  } else if (row.strain == 2) {
    const float far = distance > 0.6f ? distance < 1.25f ? (distance - 0.6f) / 0.65f : 1.0f : 0.0f;
    b.faster = b.faster + ((0.5f - b.faster) * (far * 100.0f)) / 100.0f;
  } else if (row.strain == 0 && k.feints) {
    b.slower = 0.0f;
  }
  if (w.kind == 0 && own_kmh >= 18.4f) b.faster = 0.0f;
  return b;
}

// How many match frames the clip may lose at its start before its touch at most, counted from 18.
int32_t TableRules::later_for(const DribbleClip& row, float turn, const Search& k) const {
  const float off_stance = std::fabs(k.off_stance), wide = std::fabs(turn);
  int32_t late = 8;
  if (w.kind == 0 || (k.from == 0 && row.to != 0 && !(wide < 120.0f))) {
    late = 0;
  } else if (angle(k.ball_way, w.way) > 50.0f || wide < 60.0f) {
    const float before = stance_angle(k.from), after = stance_angle(k.to), change = apart(before, after);
    if (std::fabs(after) >= 160.0f) {
      late = 0;
    } else if (!(change < 80.0f)) {
      if (!(wide > 5.0f) && !in_action()) late = 0;
      else if (!k.goes_on) late = 4;
      else late = static_cast<int32_t>((1.0f - (change > 80.0f ? change < 160.0f ? (change - 80.0f) / 80.0f : 1.0f : 0.0f) * 0.7f) * 8.0f);
    }
    if (row.keeps_facing) {
      if (row.from == 0 && row.to != 0) late = 0;
      else if (!w.slides) late /= w.faces ? 4 : 2;
    }
    if (std::fabs(column_angle(k.sector)) >= 135.0f && late > 0) late = clip_frames(static_cast<int32_t>((k.control * k.control) * 4.0f));
    if (row.to != 0) {
      if (starts(row.pace) && late >= 2) late -= 2;
    } else if (late >= 4 && off_stance >= 40.0f) {
      late -= 4;
    }
  }
  if (row.keeps_facing && !k.new_way && k.from == 0) late = 0;
  if (k.to != 0 && !w.slides) late /= 2;
  late = static_cast<int32_t>(static_cast<float>(late) * k.fresh);
  if (std::fabs(row.added_turn) >= 5.0f) late = std::min(late, frames(4.0f));
  return late;
}

// Tries the row with its touch at several times. True: it is taken.
bool TableRules::try_row(int32_t index, bool mirrored_list, Search& k) {
  const DribbleClip& row = animation.dribbles.all()[static_cast<size_t>(index)];
  const bool mirrored = row.mirrored != mirrored_list;
  const float turn = turn_angle(row.clip, mirrored);
  const size_t touches = animation.info.touches.of(row.clip).size();
  const auto touch_of_60 = [&](int32_t touch) { return anim::match_frames(animation.info.touches.at(row.clip, static_cast<size_t>(touch)).frame, 1.0f, 60.0f); };

  Bend b = bend_for(row, k);
  const int32_t longest = static_cast<int32_t>(static_cast<float>(18 - later_for(row, turn, k)) * 60.0f / rate());
  // The original turns the frames that are left into frames of 1/60 second anew for every row it looks at; kept.
  k.left = static_cast<int32_t>(static_cast<float>(k.left) * 60.0f / rate());
  const float facing = facing_for(row, mirrored_list, turn, k.way);
  const int32_t meets = touch_of_60(row.touch);
  int32_t start = (row.touch != 0 ? touch_of_60(row.touch - 1) + 1 : 0) + (w.begins ? 1 : 0);
  int32_t times = 1;
  if (k.left < 0) {
    times = k.feints ? 8 : k.to == 0 ? 3 : 1;
  } else if ((start = meets - k.left + 1) < 0) {
    return false;
  }

  const float sideways = std::min(b.sideways, 12.0f), off_goal = turn_between(p.facing, w.facing);
  const bool other_step_way = apart(math::wrapped_degrees(k.ball_way), k.step_way) <= 50.0f;
  for (int32_t tries = 1;; ++tries) {
    int32_t length = meets - start + 1;
    if (!k.feints && (k.new_way || !row.keeps_facing || row.from != row.to) && length > longest) length = longest, start = meets - longest + 1;
    const int32_t starts_at = static_cast<int32_t>(rate() * static_cast<float>(start) / 60.0f + 0.5f);
    const int32_t n = static_cast<int32_t>(rate() * (static_cast<float>(length) / b.play_speed) / 60.0f + 0.5f);
    const Vec3 ball = ball_in(n + 1);
    const bool follows = touches == 1 && !k.just_touched && !(std::fabs(row.added_turn) > 15.0f);

    float faster = b.faster, left = sideways, right = sideways;
    if (std::fabs(k.off_step) >= 120.0f && other_step_way) faster = std::min(b.faster, 4.0f);
    if (k.turning == -1) {
      left = std::min(sideways, 4.0f);
    } else if (k.turning == 1) {
      right = std::min(sideways, 4.0f);
    } else if (const float off = std::fabs(k.off_line); off > 0.00000011920929f) {
      const float least = k.turns_back ? 4.5f : 4.0f;
      if (sideways >= least) (k.off_line < 0.0f ? left : right) = (((1.0f - off) * 100.0f) * (sideways - least)) / 100.0f + least;
    }
    if (!k.new_way && !backwards(row.to)) faster = std::min(faster, row.from == row.to || s.around.match.touch_kind == kLetHimRun ? 2.0f : 5.0f);
    // It adds up over the tries, as in the original.
    if (angle(k.ball_way, w.way) >= 135.0f && angle(k.ball_way, k.step_way) <= 40.0f) b.slower = b.slower + 1.5f;
    if (!k.owns && w.slides && k.kmh <= 6.0f) {
      faster = faster + 2.5f;
      if (starts(row.pace)) left = left + 2.0f, right = right + 2.0f;
    }
    if (row.keeps_facing && backwards(row.to) && row.from == 0 && k.kmh < 13.5f) faster = std::min(faster, 1.0f);

    int32_t reason = 0;
    const bool hopeless = k.failures > 0 && w.slides && k.reason == 4 && std::fabs(off_goal) >= 30.0f && std::fabs(off_goal) <= 150.0f && std::fabs(turn) >= 120.0f &&
                          angle(k.ball_way, w.way) >= 120.0f && (off_goal >= 0.0f) != (turn > 0.0f);
    if (ball.y >= kBallOnGround) {
      reason = 8;
    } else if (!hopeless) {
      BallReach reach{.clip = row.clip, .mirrored = mirrored, .touch = row.touch, .ball = ball, .turn = turn_between(p.facing, facing), .frames = n,
                      .faster = faster, .backwards = b.backwards, .slower = b.slower, .to_left = left, .to_right = right, .sideways_slower = b.sideways_slower,
                      .along_way = k.along, .play_speed = b.play_speed};
      if (follows) {
        std::array<float, 6> own = animation.info.touches.at(row.clip, 0).margins;
        for (float& v : own) v = std::fabs(v) * 0.01f;
        if (mirrored) std::swap(own[0], own[1]);
        if (k.from != k.to) reach.margins = BallReach::Margins{.behind = own[5], .left = own[1], .right = own[0]};
        else reach.slack = {.left = own[1], .right = own[0], .behind = own[5]};
      }
      const ReachResult r = reach_ball(reach, {p.position, math::wrapped_degrees(p.facing), last_step() - t.glide_extra.value_or(Vec3{}), body(), rate()}, animation);
      if (r.reaches) {
        take(index, mirrored_list, k);
        m.clip = row.clip, m.touch = row.touch, m.mirrored = mirrored, m.play_speed = b.play_speed;
        m.start_frame = starts_at, m.frames = n - (w.begins ? 1 : 0), m.frames_to_touch = n;
        m.turn = reach.turn, m.facing = math::wrapped_degrees(p.facing), m.ball = w.begins ? ball : ball_in(n), m.place = r.place;
        m.foot_follows = follows;
        return true;
      }
      reason = r.reason;
    }
    // The reason that tells more is kept.
    if (k.failures == 0) {
      k.reason = reason;
    } else if (const int32_t kept = side_of_miss(turn + facing, k.reason); kept != k.telling) {
      const int32_t now = side_of_miss(turn + facing, reason);
      if (now == k.telling || (kept == 7 - k.telling && now != 7 - k.telling)) k.reason = reason;
    }
    start = k.feints ? starts_at + 2 : starts_at - 2;   // match frames taken for frames of 1/60 second, as in the original
    if (k.feints ? start + 8 >= meets : start < 0) break;
    if (tries >= times) break;
  }
  if (k.reason != 6) ++k.failures;
  if (k.failures < 8 && row.keeps_facing) k.missed_facing = true;
  return false;
}

// Keeps what the row is. The plan of its clip is up to the caller.
void TableRules::take(int32_t index, bool mirrored_list, const Search& k) {
  const DribbleClip& row = animation.dribbles.all()[static_cast<size_t>(index)];
  const float before = m.last_way;
  m.last_way = w.way;
  if (in_action() && row.from == row.to && row.keeps_facing && std::fabs(turn_angle(row.clip, false)) <= 0.00000011920929f && before >= 0.0f && angle(before, w.way) <= 15.0f)
    m.last_way = before;
  m.row = index, m.wish = w;
  m.turns_itself = !row.keeps_facing && (std::fabs(turn_angle(row.clip, false)) > 5.0f || row.from != row.to);
  m.asked_from = k.from, m.asked_to = k.to, m.ball_kmh = row.ball_kmh;
  m.other_foot = row.other_foot != mirrored_list, m.reaches_far = reaches_far(row.clip);
  m.may_leave_early = leaves_early(k.from, k.to);
  m.way_was_cut = k.way_cut;
  const bool turned_over = (row.from != row.to || row.from != 0) && k.from >= 8;
  m.from = turned_over ? mirrored_stance(row.from) : row.from, m.to = turned_over ? mirrored_stance(row.to) : row.to;
  m.pace = row.pace, m.keeps_facing = row.keeps_facing;
}

// The way he can go: a sharp turn at speed gets smaller. Returns whether he is so fast that he has to look along it.
bool TableRules::cut_way(const Stances& n, Search& k) {
  bool very_fast = false;
  const float way_before = turn_between(p.facing, w.way);
  if (in_action() ? m.step != TableStep::following && m.to == 0 : w.slides) {
    const float wide = std::fabs(way_before), from = w.faces ? 14.75f : 12.0f;
    if (wide >= 60.0f && (w.faces ? 150.0f : 120.0f) > wide && k.kmh > from) {
      const float share = k.kmh >= 19.0f ? 1.0f : (k.kmh - from) / (19.0f - from);
      if (share > 0.0f) {
        very_fast = k.kmh >= 19.2f;
        const float less = wide - (wide - (w.slides ? 55.0f : 70.0f)) * share;
        if (wide > less) w.way = math::wrapped_degrees(p.facing + signed_as(way_before, less)), k.way_cut = true;
      }
    }
  }
  if (in_action()) {
    // Going backwards he turns by ten degrees at a time.
    if (m.step != TableStep::following && backwards(m.to) && backwards(n.to))
      if (const float turn = turn_between(t.asked_way, w.way); std::fabs(turn) >= 10.0f) w.way = math::wrapped_degrees(signed_as(turn, 10.0f) + t.asked_way);
  } else if (!k.owns && !(apart(p.facing, k.ball_way) < 90.0f)) {
    // Half around to the side of what he looks at.
    const float off_way = turn_between(p.facing, w.way), off_look = turn_between(p.facing, w.facing);
    if (std::fabs(off_way) >= 150.0f && (off_way >= 0.0f) != (off_look >= 0.0f)) w.way = math::wrapped_degrees(p.facing + signed_as(off_look, 1.0f) * 179.0f);
  }
  return very_fast;
}

// How the stances and the rest are asked for, and what counts for every row.
TableRules::Search TableRules::begin_search(bool goes_on, int32_t left) {
  Search k{.goes_on = goes_on, .owns = has_ball(), .left = left};
  k.kmh = kmh(), k.ball_way = ball_way(), k.step_way = math::direction_degrees(last_step());
  Stances n = stances();
  if (w.kind != 0 && !n.aside) {
    const bool very_fast = cut_way(n, k);
    n = stances();
    if (very_fast) n.to = 0;
  }
  k.from = n.from, k.to = n.to, k.aside = n.aside;
  float side = turn_between(p.facing, w.kind == 0 ? w.facing : w.way);
  if (w.kind != 0 && w.kind != 4 && in_action() && k.to != 0 && (m.to == 7 || m.to == 12) && m.last_way >= 0.0f && angle(m.last_way, w.way) <= 15.0f)
    k.from = k.to = m.to, side = stance_angle(m.to);
  k.sector = sector_for(n.aside ? (k.to == 5 ? -90.0f : 90.0f) : side);
  if (std::fabs(turn_between(w.facing, p.facing)) >= 135.0f && k.from == 0 && (k.to == 5 || k.to == 10) &&
      apart(w.facing, std::fmod(w.way - stance_angle(k.to), 360.0f)) <= 90.0f)
    k.sector = turn_between(p.facing, w.way) >= 0.0f ? 13 : 4;

  k.off_step = turn_between(p.facing, k.step_way), k.off_way = turn_between(p.facing, w.way);
  k.off_stance = turn_between(math::wrapped_degrees(p.facing + stance_angle(k.from)), w.way);
  const MoveMatch& match = s.around.match;
  k.just_touched = match.touch_player == s.around.player && static_cast<float>(match.frame - match.touch_frame) < rate() * 0.2f + 0.5f;
  k.ball_14 = ball_in(frames(14.0f));
  return k;
}

void TableRules::judge_rows(Search& k) const {
  const bool action = in_action();
  const float own_kmh = k.kmh;
  k.play_speed = play_speed(s.abilities.acceleration, w.kind > 1 ? w.kind - 2 : 0);
  k.control = ability_share(static_cast<float>(s.abilities.tight_possession));
  k.turns_back = k.to == 7 || k.to == 12;
  k.telling = one_of(m.asked_to, {6, 7, 11, 12}) ? 4 : 3;
  k.clip_ends = clip_over() && !(in_other(4) && std::fabs(turn_angle(p.clip, false)) <= 5.0f);
  k.slow = own_kmh > 4.0f ? own_kmh < 8.0f ? (own_kmh - 8.0f) * -0.25f : 0.0f : 1.0f;
  k.unhurried = own_kmh > 8.8f ? own_kmh < 15.4f ? (own_kmh - 15.4f) / -6.5999994f : 0.0f : 1.0f;
  if (k.from == 7 || k.from == 12) k.along = false;
  else if (k.from == 0 && !k.owns) k.along = apart(k.step_way, p.facing) < 40.0f;
  else if (k.from == 0) k.along = !(in_other(4) || in_other(7) ? gait_stands(t.gait) : action && stops(m.pace) && !(own_kmh > 3.5f));

  // How far his foot, or his head, is ahead of the trunk on the ball's way.
  const Vec3& reached = k.goes_on ? t.foot : t.head;
  const Vec3 off = part_along({reached.x - t.trunk.x, 0.0f, reached.z - t.trunk.z}, k.ball_way);
  if (const float metres = std::sqrt(off.z * off.z + off.x * off.x); metres > 0.15f) {
    const float side = std::fabs(column_angle(k.sector)), share = side > 60.0f ? side < 80.0f ? (side - 60.0f) / 20.0f : 1.0f : 0.0f;
    const float most = w.slides ? 1.2f : share > 0.0f ? share * 2.4f + 0.6f : 0.0f;
    if (most > 0.0f) {
      const float more = metres - 0.15f;
      k.body_ahead = more > 0.0f ? more < 0.1f ? most * (more / 0.1f) : most : 0.0f;
    }
  }
  k.crosses = one_of(k.from, {4, 5, 9, 10}) || (action && m.keeps_facing && angle(k.ball_way, k.step_way) < 20.0f);
  k.new_way = angle(t.asked_way, w.way) >= 30.0f;
  const Vec3 step = ball_in(1) - ball_in(0);
  k.ball_kmh = kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate());
  k.feints = m.feints || w.feints;
  k.fresh = ways_of_late_share(t.ways_of_late);

  // To which side he may be moved less.
  if (std::fabs(turn_angle(p.clip, false)) < 30.0f) {
    if (k.along && apart(k.ball_way, k.step_way) >= 15.0f) {
      const Vec3 now = ball_in(1), past = part_along({p.position.x - now.x, 0.0f, p.position.z - now.z}, w.way);
      const float metres = std::sqrt(past.z * past.z + past.x * past.x);
      k.off_line = metres > 0.18f ? metres < 0.24f ? (metres - 0.18f) / 0.059999987f : 1.0f : 0.0f;
      if (turn_between(k.step_way, w.way) < 0.0f) k.off_line = k.off_line * -1.0f;
    }
  } else if (played() > turn_from(p.clip) && played() < turn_to(p.clip)) {
    if (apart(p.facing, t.asked_way) >= 5.0f) k.turning = turn_between(t.way_before, t.asked_way) >= 0.0f ? 1 : -1;
  } else if (!action || m.to == 0) {
    const float to_ball = turn_between(k.step_way, math::wrapped_degrees(t.ball_to_him + 180.0f));
    if (std::fabs(to_ball) >= (std::fabs(turn_between(p.facing, k.step_way)) < 12.5f ? 10.0f : 5.0f) || p.clip == 641)
      k.turning = (backwards(k.to) ? turn_between(k.step_way, w.way) : to_ball) < 0.0f ? -1 : 1;
  }
  k.near = near_ball(std::fabs(turn_between(math::wrapped_degrees(k.ball_way), w.way)));
  k.near = (w.slides || std::fabs(stance_angle(k.to)) < 120.0f) && !backwards(k.to) && k.near;
}

// Between the two lists: whether he tries the second one, or lets the ball run and goes along with it.
TableRules::Second TableRules::second_list(const Search& k) const {
  const bool action = in_action(), step_2 = plays_step_2();
  const float distance = t.ball_distance, wide = std::fabs(stance_angle(k.to));
  const auto over_by_misses = [&] {
    return (k.goes_on && (k.failures > 1 || distance >= 0.5f) && k.failures > 0) || (!k.clip_ends && k.failures >= 2) ? Second::no : Second::yes;
  };
  if (!k.owns) return Second::no;
  if (k.near) return Second::yes;
  if (k.aside && distance < 0.5f) return over_by_misses();
  if (!(wide < 67.5f)) {
    if ((action && !step_2 && !k.goes_on && m.to != 0) || (k.failures <= 1 && k.missed_facing)) return Second::no;
    if (level(p.position, k.ball_14) <= 0.6f) {
      bool goes_along = true;
      if (along(k.from) && std::fabs(k.off_stance) <= 15.0f && wide >= 150.0f) {
        goes_along = false;
      } else if (action) {
        goes_along = !backwards(m.to) && (wide > 90.0f || apart(w.facing, k.ball_way) < 120.0f) && apart(p.facing, w.facing) < 100.0f;
        if (goes_along && step_2 && m.waits) return Second::no;
      } else {
        goes_along = k.kmh >= 11.0f;
      }
      if ((!action || step_2) && goes_along && s.around.match.touch_kind == kLetHimRun && k.kmh >= k.ball_kmh && k.ball_kmh <= 16.0f) return Second::goes_along;
    }
    if ((k.failures > 1 || distance >= 0.5f) && (k.failures > 0 || (!action && k.kmh <= 5.0f))) return Second::no;
  }
  if (first.count > 0 && w.slides && !(k.reason >= 6 && k.reason <= 8)) return Second::no;
  return over_by_misses();
}

TableRules::Found TableRules::look(bool goes_on, int32_t left) {
  if (ball_in(1).y >= kReachableHeight) return {};
  w.from = left > 0 && starts(m.pace) ? TableWish::Look::along : TableWish::Look::judged;
  w.to = w.faces ? TableWish::Look::across : TableWish::Look::along;
  if (m.feints) w.way = math::wrapped_degrees(m.trick_way);
  return search(goes_on, left);
}

TableRules::Found TableRules::search(bool goes_on, int32_t left) {
  Found found;
  if (left == 0 || left == 1) return found;
  Search k = begin_search(goes_on, left);
  const float after = turn_between(w.facing, w.way);
  const Foot foot = foot_for(k);
  if (find_rows(k.from, k.to, k.sector, after, foot, left) == 0) {
    if (w.kind != 0) return found;
    w.facing = math::wrapped_degrees(p.facing), k.sector = 9;
    if (find_rows(k.from, k.to, 9, after, foot, left) <= 0) {
      if (find_rows(0, k.to, 9, after, foot, left) <= 0) return found;
      k.from = 0;
    }
  }
  found.rows = true;
  judge_rows(k);
  k.way = column_angle(k.sector) + p.facing;
  for (const RowList* list : {&first, &second}) {
    if (list == &second) {
      const Second then = second_list(k);
      if (then == Second::goes_along) {
        m.goes_along = true;
        if (!in_action()) {
          const bool looks_ahead = apart(k.step_way, p.facing) <= 45.0f;
          m.to = looks_ahead ? 0 : 1;
          if (looks_ahead) m.wish.slides = true;
        }
        found.found = true;
      }
      if (then != Second::yes) break;
      k.way = column_angle(sector_for(turn_between(p.facing, w.way))) + p.facing;
    }
    for (int32_t i = 0; i < list->count && !found.found; ++i) {
      const int32_t index = list->rows[static_cast<size_t>(i)];
      const DribbleClip& row = animation.dribbles.all()[static_cast<size_t>(index)];
      if (k.left >= 0 && row.to == 0 && angle(t.asked_way, w.way) <= 30.0f && m.wish.kind > w.kind) continue;
      found.found = try_row(index, list->mirrored, k);
      if (found.found) found.ends_ahead = row.number / 1000 % 100 == 0;
      else if (k.failures >= 8) break;
    }
    if (found.found) break;
  }
  found.reason = k.reason;
  return found;
}

}  // namespace pes::match
