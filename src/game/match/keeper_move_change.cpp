// A goalkeeper goes over to another clip: whether his feet allow it, from which moment on, how fast it fades in and how long it is kept.
#include <cmath>

#include "match/keeper_move_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr float kLeastTurn = 10.0f;   // degrees of a clip that count as a turn
bool is_side_run(int32_t clip) { return one_of(clip, {1845, 1855, 3719, 3750}); }   // or a run ahead to one side
float level_length(const Vec3& v) { return std::sqrt(v.z * v.z + v.x * v.x); }
}  // namespace

// 0x14070F990
bool KeeperRules::fits(float& fade) {
  const float kmh_now = last_kmh();
  next_blend_out = blend_out_of(next), next_turn = turn_of(next, mirrored);
  next_turn_ends = std::fabs(next_turn) < kLeastTurn ? 0 : turn_to(next);
  at_once = order.kind == 5 || (stands && kmh < 5.0f) || (gait == 4 && std::fabs(clip_turn) < 60.0f) ||
            (kmh_now >= 11.0f && (rate() * last_step().x + std::fabs(p.position.x) > s.match.pitch.goal.line || distance < 0.6f)) || just_fell();
  const bool stopping = stops(next);
  if (blend_out > played) {
    const float way = math::direction_degrees(math::turned(whole_way(s.animation, next, mirrored, body()), p.facing)), drift = level_length(k.drift);
    const float most = next == linked || drift < 0.2f ? 180.0f : drift < 0.3f ? 40.0f : 30.0f;
    if (std::fabs(turn_between(way, math::direction_degrees(k.drift))) > most && !stopping && !turns_back(next)) return false;
    if (!at_once && steps_slowly(p.clip) && (own(s.left_foot - p.position).x < 0.0f || own(s.right_foot - p.position).x > 0.0f)) return false;   // his feet are crossed
  } else {
    at_once = true;
  }

  const auto straight = [&](const KeeperRow& row, size_t d) { return row[d] == next; };
  const bool both_sides = !steps_slowly(next) &&
                          (std::any_of(rows.going.begin(), rows.going.end(), [&](const KeeperRow& row) { return straight(row, 0); }) || straight(rows.into_run, 0) ||
                           straight(rows.into_sprint, 0) || std::any_of(rows.braking.begin(), rows.braking.end(), [&](const KeeperRow& row) { return straight(row, 0); }) ||
                           std::any_of(rows.turning_back.begin(), rows.turning_back.end(), [&](const KeeperRow& row) { return straight(row, 4); }));
  if (!find_start(both_sides) && !one_of(next, {3989, 3990})) return false;
  if (runs_off(next)) from = steps_slowly(k.clip) || k.clip == 1780 ? 0.2f : 0.1f;
  fade = fade_to_next(kmh_now);
  if (at_once) return true;
  if (next == k.clip_before && std::fabs(from - k.seconds_before) < 0.1f && k.last_frame - k.changed <= second() / 6) return false;
  if (k.clip == kNone && ((turn_ends > played && cancel <= 0) || (cancel >= 0 && played < cancel))) return false;
  const Vec3 way = math::turned(whole_way(s.animation, p.clip, p.mirrored, body()), p.facing);
  return !(level_length(way) > 0.1f && std::fabs(clip_turn) < kLeastTurn && std::fabs(turn_between(way_now, math::direction_degrees(way))) > 45.0f && kmh_now > 5.0f &&
           distance > 0.2f);
}

// The moment of the clip at which its feet stand where his are. 0x1407110B0
bool KeeperRules::find_start(bool both_sides) {
  const KeeperLink* link = keeper_link(next);
  if (!link) return false;
  const Vec3 left = own(s.left_foot - p.position), right = own(s.right_foot - p.position);
  float most = latest;
  if (next_turn != 0.0f) {
    const float turns_from = static_cast<float>(info().turns.at(next).from) / 30.0f;
    most = turns_from <= 0.0f ? 0.01f : static_cast<float>(2 * next_blend_out / 10) / rate() > turns_from ? turns_from : 0.2f;
  } else if (std::fabs(math::turn(link->way_from, link->way_to)) > 22.5f) {
    most = 0.2f;
  }
  float left_counts = left.y > 0.3f ? 0.5f : 1.0f, right_counts = right.y > 0.3f ? 0.5f : 1.0f;
  if (const float side = whole_way(s.animation, next, mirrored, body()).x; std::fabs(side) > 0.3f) (side <= 0.0f ? right_counts : left_counts) = 0.5f;

  Vec3 left_off = {1.0f, 0.0f, 1.0f}, right_off = {1.0f, 0.0f, 1.0f};
  const KeeperFeet& feet = keeper_feet(*link);
  float at_second = 0.0f;
  bool other_way = mirrored;
  for (const bool swapped : both_sides ? std::initializer_list<bool>{false, true} : std::initializer_list<bool>{false}) {
    for (int32_t n = 0; n < 10; ++n) {
      if (most > 0.0f && static_cast<float>(n) > most * 10.0f) break;
      const auto at = [&](size_t foot) {
        return Vec3{static_cast<float>(feet[foot][static_cast<size_t>(n)]) / 1000.0f, static_cast<float>(feet[foot + 1][static_cast<size_t>(n)]) / 1000.0f,
                    static_cast<float>(feet[foot + 2][static_cast<size_t>(n)]) / 1000.0f};
      };
      Vec3 right_at = at(0), left_at = at(3);
      if (mirrored != swapped) {
        std::swap(right_at, left_at);
        right_at.x = right_at.x * -1.0f, left_at.x = left_at.x * -1.0f;
      }
      const Vec3 l = scaled(left - left_at, left_counts), r = scaled(right - right_at, right_counts);
      if (!(math::length(l) + math::length(r) < math::length(left_off) + math::length(right_off))) continue;
      left_off = l, right_off = r;
      at_second = static_cast<float>(n * next_blend_out / 10) / rate(), other_way = mirrored != swapped;
    }
  }

  const bool strict = !at_once && blend_out > played;
  if (strict && ((std::fabs(left_off.x) > 0.36f && std::fabs(right_off.x) > 0.5f) || (std::fabs(left_off.x) > 0.5f && std::fabs(right_off.x) > 0.36f))) return false;
  const float left_way = level_length(left_off), right_way = level_length(right_off);
  Vec3 moves;   // the foot that has further to go, if both are on the ground
  const Vec3& lower = right_off.y > left_off.y ? left_off : right_off;
  if (left_off.y < 0.15f && right_off.y < 0.15f) moves = right_way <= left_way ? left_off : right_off;
  else if (lower.y < 0.15f && lower.z > 0.0f) moves = lower;
  if (strict) {
    const Vec3& closer = math::length(left_off) <= math::length(right_off) ? left_off : right_off;
    if (closer.y < 0.15f && (std::fabs(closer.x) > 0.3f || std::fabs(closer.z) > 0.5f)) return false;
    if (math::length(moves) > (gait <= 0 ? 0.8f : gait < 4 ? 0.7f : 0.9f)) return false;
    if (gait > 0) {
      if (std::fabs(moves.x) > 0.6f) return false;
      if (turn_ends <= 0 && moves.z > 0.3f && std::fabs(math::turn(0.0f, way_own)) < 135.0f) return false;
    }
  }
  near = level_length(moves) < 0.25f;
  apart = (left_way > 0.3f && right_way > 0.2f) || (left_way > 0.2f && right_way > 0.3f);
  from = at_second, mirrored = other_way;
  return true;
}

// Seconds of the crossfade.
float KeeperRules::fade_to_next(float kmh_now) {
  float fade = 0.2f;
  bool hard = false;
  const float trunk = own(p.body_facing);
  const KeeperLink* link = keeper_link(next);
  if (link) {
    if (kmh_now - 2.0f >= std::fabs(link->kmh_from) && kmh_now > 11.0f) fade = link->to != 0 ? 0.12f : 0.15f;
    if (std::fabs(link->kmh_from) >= kmh_now + 5.0f && kmh_now < 11.0f) fade = 0.12f;
    Vec3 front = heading(link->faces_from, 1.0f);
    if (mirrored) front.x = front.x * -1.0f;
    hard = angle(math::direction_degrees(front), trunk) > 60.0f;
  }
  if (turn_ends == 0 && next_turn_ends == 0 && p.mirrored != mirrored) hard = true;
  if (way_off > 45.0f) fade = 0.18f;
  if (just_fell()) fade = 0.12f, at_once = true;
  if (steps_slowly(next) && in(rows.going[1], p.clip)) {
    fade = 0.1f;
  } else if (stops(next) || steps_slowly(next) || slows(next)) {
    fade = 0.2f;
  } else {
    if (!hard && near) fade = std::min(fade, 0.12f);
    else if (hard || apart) fade = std::max(fade, 0.15f);
  }

  if (one_of(next, {2891, 3054, 3072, 3103}) || turns_back(next)) fade = 0.3f;
  else if (slows(next)) fade = 0.15f;
  else if (next == 3749) fade = 0.2f;
  if (keeper_sprints(next)) fade = keeper_sprints(p.clip) ? (near ? 0.12f : 0.15f) : near ? 0.08f : 0.12f;
  if (way_off > 60.0f && sprints_off(next)) fade = 0.25f;
  if (kmh_now > 15.0f && next == 1828) fade = 0.1f;
  if (next == 3079) fade = 0.15f;
  if (one_of(p.clip, {3079, 3173})) fade = std::max(fade, 0.15f);
  if (is_side_run(k.clip) && !is_side_run(next)) fade = std::max(fade, 0.15f);
  if (!is_side_run(k.clip) && is_side_run(next)) fade = std::max(fade, 0.2f);
  if (one_of(k.clip, {1836, 3713}) && !one_of(next, {1845, 3719})) fade = std::max(fade, 0.15f);
  if (one_of(k.clip, {1060, 1860, 3658})) fade = std::max(fade, 0.15f);
  if (turns_back(next) || turns_back(k.clip) || next == k.clip) fade = 0.3f;
  if (next == linked) {
    const float off = angle(linked_faces, trunk);
    fade = std::max(fade, off > 60.0f ? 0.25f : off > 30.0f ? 0.2f : fade);
  } else if (stepping == next && link && angle(link->faces_from, trunk) > 60.0f) {
    fade = std::max(fade, 0.25f);
  }
  return fade;
}

// 0x14070E610
void KeeperRules::start(float fade) {
  if (next == 1888) fade = 0.3f;
  if (one_of(next, {3989, 3990})) fade = 0.2f;
  if (p.clip == 1888) fade = 0.1f;
  const bool plays = std::any_of(v.clips.begin(), v.clips.end(), [&](const KeeperView::Playing& playing) { return playing.clip == next && playing.mirrored == mirrored; });
  if (plays && kmh > 5.0f) fade = 0.1f;
  result.clip = ClipStart{.clip = next, .mirrored = mirrored, .fade = fade, .speed = 1.0f, .from = from};
  p.clip = next, p.mirrored = mirrored;
  k.turns = false, k.linked = next == linked, k.way = target_way;
  k.clip_before = std::exchange(k.clip, static_cast<int16_t>(next)), k.seconds_before = std::exchange(k.seconds, from);
  k.direction_before = std::exchange(k.direction, int16_t{-1}), k.gait_before = std::exchange(k.gait, int16_t{-1});
  k.link_kind = -1;
  name_step();
  k.changed = k.last_frame;
  k.turn_goal = next_turn + p.facing;
  k.hold = hold_of_next();
  turn_with_clip(fade);
  result.ends_glide = result.ends_spin = true;
  k.phase = KeeperMovement::kPlays;
}

// The direction and the gait that the clip stands for.
void KeeperRules::name_step() {
  const auto name = [&](int32_t d, int32_t g) { k.direction = static_cast<int16_t>(d), k.gait = static_cast<int16_t>(g); };
  for (int32_t d = 0; d < 8; ++d) {
    if (mirrored ? d >= 1 && d <= 3 : d > 4) continue;
    const auto at = static_cast<size_t>(d);
    for (int32_t g = 0; g < 4; ++g) {
      const auto row = static_cast<size_t>(g);
      if (rows.braking[row][at] == next) name(d, 1);
      if (rows.stopping[row][at] == next) name(d, 0);
      if (rows.going[row][at] == next) name(one_of(next, {1845, 3719}) ? (mirrored ? 6 : 2) : d, g);
    }
    if (k.direction < 0) {
      if (rows.into_run[at] == next) name(d, 2);
      if (rows.into_sprint[at] == next) name(d, 3);
    }
  }
  for (int32_t d = 0; d < 8; ++d) {
    if (mirrored ? d > 4 : d >= 1 && d <= 3) continue;
    for (int32_t speed = 0; speed < 3; ++speed) {
      if (rows.turning_back[static_cast<size_t>(speed)][static_cast<size_t>(d)] == next) name(d, speed);
    }
  }
  if (const KeeperLink* link = keeper_link(next)) {
    if (k.gait < 0 && link->to <= 4) k.gait = static_cast<int16_t>(std::max(link->to - 1, 0));
    k.link_kind = link->kind;
  }
  if (k.gait > 3) k.gait = 0;
}

// Match frames for which he keeps the clip.
int32_t KeeperRules::hold_of_next() {
  int32_t keeps = 0;   // -1 to 3: a share of a second; 4: to where it may be left; 5: to the second such frame; 6: a turn on the spot or a stop
  for (size_t d = 0; d < 8; ++d) {
    if (rows.into_run[d] == next) keeps = 3;
    if (rows.into_sprint[d] == next) keeps = 4;
    if (rows.going[3][d] == next) keeps = 3;
    if (rows.going[2][d] == next) keeps = 2;
    if (rows.going[1][d] == next) keeps = 1;
    if (rows.going[0][d] == next) keeps = gait >= 3 ? 1 : 3;
    if (rows.stopping[3][d] == next || rows.stopping[2][d] == next || rows.stopping[1][d] == next || rows.braking[3][d] == next || rows.braking[2][d] == next) keeps = 4;
    for (const KeeperRow& row : rows.turning_back) {
      if (row[d] == next) keeps = 6;
    }
  }
  if (stops(next)) keeps = 6;
  if (idles(next) && k.gait_before >= 1) keeps = 2;
  if (next == linked && (way_off >= 90.0f || faces_off >= 90.0f)) keeps = 5;
  if (k.gait_before >= 3 && k.gait < 3 && to_back(k.direction_before)) keeps = 4;
  if (next == 3201) keeps = 2;
  if (k.clip_before != kNone && turns_back(k.clip_before) && idles(next)) keeps = -1;
  if (steps_slowly(next) || one_of(next, {2881, 77, 1060, 1860, 3029, 3073, 3658})) keeps = 4;
  if (keeps < 4) return second() / (keeps == 3 ? 5 : keeps == 2 ? 6 : keeps == 1 ? 10 : keeps == 0 ? 7 : 20);

  const auto cancels = info().cancels.of(next);
  const int32_t first = cancels.empty() ? 0 : frame_of(info().cancels.at(next, 0).frame), other = cancels.size() < 2 ? first : frame_of(info().cancels.at(next, 1).frame);
  int32_t hold = next_blend_out - 1;
  if (keeps == 5 && other > first) hold = other;
  else if (first <= 0) {
    if (next_turn_ends > 0 && std::fabs(next_turn) > kLeastTurn) hold = next_turn_ends;
    else hold = keeps == 6 ? 3 * next_blend_out / 5 : keeps == 5 ? next_blend_out / 2 : second() / 4;
  } else if (slows(next)) {
    hold = 3 * first / 5;
  } else if (const bool stopping = stops(next); stopping && column == 3) {
    hold = 4 * first / 5;
  } else {
    hold = next == 1839 || (stopping && std::fabs(p.position.x) >= s.match.pitch.goal.line - 2.0f) ? 3 * first / 5 : first;
  }
  if (hold >= first && first > 0) hold = std::max(static_cast<int32_t>(static_cast<float>(hold) - rate() * from), second() / 10);
  return hold;
}

void KeeperRules::turn_with_clip(float fade) {
  const float size = std::fabs(next_turn);
  k.fits_until = size <= 22.5f && k.turned ? static_cast<int32_t>(rate() * fade * 0.5f) : 0;
  k.turned = size > 22.5f;
  if (size > 0.0f) k.turns = true, k.hold = std::max(k.hold, next_turn_ends);
  if (next == 1864) k.turns = true;
  if (next == 1780) {
    const float to = turned_towards(p.facing, faces, 45.0f);
    if (same_side(turn_between(p.facing, to), next_turn)) result.spin = BodyOrder::Spin{to, next_turn_ends, false, false};
  } else if (size > 22.5f) {
    // The clip turns him by less when it is entered late; the rest is made up for on top of it.
    const auto turn = info().turns.at(next);
    const float a = static_cast<float>(turn.from) / 30.0f, b = static_cast<float>(turn.to) / 30.0f;
    const float share_gone = from <= b ? (std::min(from + fade, b) - std::max(a, from)) / (b - a) : -1.0f;
    const float rest = next_turn - (1.0f - share_gone * 0.5f) * next_turn, goal = rest + p.facing;
    const float to = turned_towards(goal, faces, std::fabs(rest));
    result.spin = BodyOrder::Spin{turn_between(goal, to) + p.facing, std::max(2, next_turn_ends), false, true};
  }
}

}  // namespace pes::match
