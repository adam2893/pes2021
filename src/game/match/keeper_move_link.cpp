// The search for a clip that joins the way and the gait a goalkeeper has to those he is to have. 0x140708FA0
#include "match/keeper_move_rules.h"

#include <cmath>

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

struct Speeds { float least, most; };   // km/h
// A few clips also serve for other gaits than their own. -1: none
struct Gaits { int32_t from = -1, to = -1; };

bool used_loosely(int32_t clip, int32_t style) {
  if ((clip >= 1792 && clip <= 1796) || one_of(clip, {1829, 1858, 1859, 1862, 1863, 3696})) return true;
  return style != 4 && one_of(clip, {77, 1856, 2866, 2891, 2893, 3009, 3023, 3054, 3103, 3106, 3165, 3171, 3180, 3181, 3183, 3185, 3197, 3201});
}

Gaits other_gaits(int32_t clip, int32_t now, int32_t want, int32_t bend) {
  const int32_t steps_or_run = want == 1 || want == 3 ? want : -1;
  switch (clip) {
    case 3152: case 1796: case 3020: case 3073: case 3704: return {-1, 3};
    case 1801: case 1812: case 1824: case 1835: case 1847: return bend < 3 ? Gaits{} : Gaits{1, 2};
    case 2893: case 3023: case 3029: case 3685: return now == 1 ? Gaits{1, 3} : Gaits{-1, steps_or_run};
    case 2902: case 2903: case 3021: case 3072: case 3125: return {-1, 1};
    case 3012: return {now == 1 || now == 3 ? now : -1, 1};
    case 3022: case 3074: return {2, steps_or_run};
    case 3028: case 3154: return {now == 1 ? 1 : 3, 3};
    case 3165: return {1, steps_or_run};
    case 3171: return now == 1 ? Gaits{1, 3} : Gaits{now == 3 ? steps_or_run : -1, steps_or_run};
    case 3763: case 3822: return {3, 3};
    case 3765: case 3798: case 3875: return {-1, 2};
    case 3768: case 3824: return {3, -1};
    case 3799: case 3817: case 3874: return {2, 1};
    case 3800: case 3815: case 3818: return {2, 2};
    default: return {};
  }
}

// The same direction for the clip played for the other side.
float swapped(float way) {
  Vec3 v;
  go(v, math::wrapped_degrees(way), 1.0f);
  v.x = v.x * -1.0f;
  return math::direction_degrees(v);
}

bool within(float v, const Speeds& speeds) { return v >= speeds.least && v <= speeds.most; }

}  // namespace

bool KeeperRules::find_link(bool closed) {
  const float to_own = own(target_way), now_own = own(way_now), kmh_now = last_kmh();
  const auto timed = [&] { return one_of(order.kind, {77, 5}) || (order.kind == 62 && faces_off > 60.0f); };
  const int32_t want = used_first == 0 ? (gait != 0 ? 1 : 0) : used_first == 1 ? 2 : used_first == 2 ? (timed() && rate() > s.frames_left && distance < 3.0f ? 2 : 3) : 4;
  const Speeds wanted = want <= 1 ? Speeds{0.0f, 8.0f} : want == 2 ? Speeds{5.0f, 13.5f} : want == 3 ? Speeds{order.kind == 62 ? 12.0f : 11.0f, 22.0f} : Speeds{16.0f, 56.0f};
  int32_t now = 3;
  Speeds had = {11.0f, 22.0f};
  if (kmh_now < 2.5f || (stands && kmh_now < 5.0f)) now = 0, had = {2.5f, 5.0f};
  else if (kmh_now < 8.0f) now = 1, had = {5.0f, 8.0f};
  else if (kmh_now < 13.5f) now = 2, had = {5.0f, 13.5f};
  else if (kmh_now >= 22.0f || sprints) now = 4, had = {16.0f, 56.0f};
  const int32_t round = std::abs(octant(to_own) - octant(now_own)), bend = std::min(round, 8 - round), facing_octant = octant(faces_own);
  const float twist = math::turn(0.0f, faces_own - own(p.body_facing));

  struct Best { const KeeperLink* link = nullptr; float off = 360.0f; bool mirrored = false, back = false; } exact_best, other_best;
  for (const KeeperLink& link : keeper_links()) {
    const int32_t clip = link.clip;
    if (one_of(clip, {1823, 2901, 3202}) || (share > 0.0f && link.to == 0)) continue;
    if (link.kind == 2 || link.kind == 4 || (link.kind == 3 && v.in_play) || (link.kind == 5 && (one_of(style, {0, 1, 4}) || order.kind == 77))) continue;
    const bool loose = used_loosely(clip, style);
    const Gaits other = other_gaits(clip, now, want, bend);

    // The gaits.
    bool exact = true;
    if (link.to != want && other.to != want) {
      if ((link.to == 3 && want <= 2) || (link.to == 0 && want != 0 && faces_off < 135.0f) || !within(link.kmh_to, wanted) || (may_sprint && link.to <= 3)) continue;
      exact = loose;
    }
    if (link.from != now && other.from != now) {
      if (!within(link.kmh_from, had)) continue;
      if ((link.from == 3 && now == 2) || (link.from == 2 && now == 3)) exact = false;
      else if ((link.from < 2 || now != 1) && std::abs(link.from - now) < 2 && (link.from < 4 || now >= 4)) exact = exact && loose;
      else continue;
    }
    if (k.ahead_only && link.turn <= 50.0f) continue;
    if (link.turn > 1.0f) {
      if ((link.from == 0 && link.to == 0) || (now == 0 && link.to == 0 && v.in_play) || (want >= 3 && wanted.least > link.kmh_to && !one_of(clip, {3074, 3765, 3768}))) continue;
    } else if (!one_of(clip, {44, 52, 77, 1829, 1981, 2906, 3023, 3029, 3073, 3154, 3165, 3171, 3202, 3696, 4194, 4195, 4196, 4198}) || !one_of(facing_octant, {0, 1, 7})) {
      continue;
    }

    // The time until he faces the new way.
    const float turn = turn_of(clip, false);
    const int32_t frames = turn == 0.0f ? 0 : turn_to(clip);
    if (one_of(order.kind, {77, 5}) && static_cast<float>(turn_to(clip) + second() / 3) >= s.frames_left) continue;
    if (closed && frames > 2 * second() / 3) continue;
    if (v.ball_distance < 20.0f && !loose && frames > second() / 2) continue;
    if (order.kind == 5) {
      const int32_t passes = frames_to_pass(s.ball, target);
      if (!(frames < passes + second() / 4 && (std::fabs(turn) > 50.0f || passes >= second()))) continue;
    }
    if (order.kind == 77 && static_cast<float>(frames) >= s.frames_left - static_cast<float>(second()) * 0.35f) continue;

    for (const bool side : {false, true}) {
      const auto seen = [&](float way) { return side ? swapped(way) : way; };
      const float faces_to = seen(link.turn), way_from = seen(link.way_from), way_to = seen(link.way_to);
      const float off = std::fabs(turn_between(faces_to, faces_own));
      if (off > 90.0f) continue;
      if (off > 30.0f || (style == 4 && off > 20.0f)) {
        const float to = turn_between(0.0f, faces_to);
        if (faces_off > 160.0f) {
          if (!same_side(to, twist)) continue;
        } else if (std::fabs(to) != 0.0f && std::fabs(to) != 180.0f && !same_side(faces_side, to)) {
          continue;
        }
        if (std::fabs(to) > faces_off && !(loose && off <= 30.0f)) continue;
      }
      const float from_off = std::fabs(turn_between(way_from, now_own)), to_off = std::fabs(turn_between(way_to, to_own));
      float most_from = 25.0f, most_to = 30.0f;
      if (std::fabs(turn_between(now_own, to_own)) < 10.0f || loose) most_from = 35.0f, most_to = 40.0f;
      if (from_off < 10.0f) most_to = 40.0f;
      else if (to_off < 10.0f) most_from = 35.0f;
      if ((from_off > most_from && link.from > 0) || (to_off > most_to && link.to > 0)) continue;

      const float own_turn = turn_of(clip, side), own_size = std::fabs(own_turn);
      if (own_size == 0.0f && to_off > (loose ? 20.0f : 15.0f) && link.to > 0) continue;
      if ((faces_to == 180.0f || (order.kind == 77 && own_size >= 270.0f)) && !same_side(own_turn, turn_between(p.body_facing, faces))) continue;
      if (faces_off < 30.0f && own_size >= 30.0f && own_size <= 45.0f && own_size > faces_off + 10.0f) continue;

      const Vec3 shift = {side ? link.x * -1.0f : link.x, 0.0f, link.z};
      const float metres = std::sqrt(shift.z * shift.z + shift.x * shift.x);
      if (!loose && metres + 0.5f > distance) continue;
      if (metres - 0.2f > distance && distance < 2.0f && (link.to != 0 || faces_off <= 135.0f)) continue;
      if ((link.to >= 3 || order.kind == 5 || style == 4) &&
          std::fabs(turn_between(math::direction_degrees(shift), to_own)) > (loose ? 40.0f : distance < 5.0f ? 10.0f : 33.0f)) {
        continue;
      }
      const float on = link.to >= 3 ? body() + body() : link.to >= 2 ? body() : 1.0f;   // metres of the run after it
      if (beyond_line(math::turned(plus(shift, on, math::unit(shift)), p.facing).x + p.position.x)) continue;

      Best& best = exact ? exact_best : other_best;
      if (const float score = off + (!upright && link.kind == 1 ? -5.0f : 0.0f); best.off > score) {
        best = {&link, off, side, std::fabs(turn_between(link.way_from, link.way_to)) > 135.0f};
      }
    }
  }

  const Best& best = exact_best.link ? exact_best : other_best;
  if (!best.link) return false;
  next = linked = best.link->clip, mirrored = best.mirrored, linked_faces = best.link->faces_from;
  if (best.back) reverses = true;
  return true;
}

}  // namespace pes::match
