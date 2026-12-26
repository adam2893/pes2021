#include "match/kick_clips.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "match/ball_motion.h"
#include "match/body_height.h"
#include "match/kick_clip_rules.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kHeights = anim::KickRows::kHeights;

float against(float degrees) { return math::wrapped_degrees(degrees * -1.0f); }
float wrapped_sum(float a, float b) { return math::wrapped_degrees(a + b); }
Vec3 turned_by(const Vec3& v, float degrees) { return math::turned(v, math::wrapped_degrees(degrees)); }
float clamped(float v, float most) { return v > most ? most : std::fmax(-most, v); }
float side_of(bool left) { return left ? -1.0f : 1.0f; }

int32_t technique(int32_t type) { return kick_type(type).technique; }
int32_t contact_group(int32_t type) { return kick_type(type).contact_group; }
bool header(int32_t type) { return technique(type) <= 1; }
// What the movements of these groups have in common is not established; the numbers are the original's (0x140726660, 0x1407240F0, 0x1407241A0).
bool straight_header(int32_t type) { return one_of(type, {7, 8, 9, 12, 13, 24, 27}); }
bool only_on_pitch(int32_t type) { return one_of(type, {5, 6, 9, 72, 29, 30, 35, 37, 40, 41, 54, 62, 71, 138, 140, 143, 146}); }
// Actions during which a ball that is leaving the pitch is not kicked back at once (0x140A6E050).
bool plays_ball(int32_t action) {
  return in(action, 4, 14) || one_of(action, {25, 27, 28, 54}) || in(action, 31, 33) || in(action, 35, 39) || in(action, 41, 43) || in(action, 50, 51) || in(action, 56, 61) || in(action, 63, 66) ||
         in(action, 68, 69);
}
// The direction of a column of the clip table, seen by a player who kicks with the right foot. 0x140833C00
float column_angle(int32_t column, bool left) {
  float angle = 0;
  switch (column) {
    case 0: angle = -180.0f; break;
    case 2: angle = -135.0f; break;
    case 4: angle = -90.0f; break;
    case 6: angle = -45.0f; break;
    case 7: angle = -22.5f; break;
    case 11: angle = 45.0f; break;
    case 13: angle = 90.0f; break;
    case 15: angle = 135.0f; break;
    case 17: angle = 180.0f; break;
    default: break;
  }
  return left ? angle * -1.0f : angle;
}
// Metres a player's head gains by a jump, less his own height. 0x140A6DFD0
float jump_reach(float height_cm, uint8_t jump, bool in_run) {
  const float a = ramp_up(static_cast<float>(jump), 40.0f, 99.0f) * 100.0f * 0.435f / 100.0f, low = a + 1.935f, high = a + 2.335f;
  float v = ((high - low) * (ramp_up(height_cm, 150.0f, 210.0f) * 100.0f)) / 100.0f + low;
  if (!in_run) v = v - kBallRadius;
  return v - height_cm / 100.0f;
}
}  // namespace

int32_t rank_of_reason(int32_t reason) {
  constexpr std::array<int32_t, 18> kRank = {18, 16, 11, 13, 17, 14, 15, 2, 7, 3, 10, 9, 8, 12, 6, 4, 5, 1};
  return reason >= 0 && reason < 18 ? kRank[static_cast<size_t>(reason)] : 0;
}
int32_t better_reason(int32_t present, int32_t other) { return rank_of_reason(other) > rank_of_reason(present) ? other : present; }

KickRules::KickRules(const KickSituation& situation, const PlayerMovement& motion, const KickView& seen, MatchRandom& numbers)
    : k(situation), p(motion), view(seen), s(seen.around), animation(seen.around.animation), random(numbers), last_step(motion.position - motion.position_before),
      own_step(last_step - seen.glide_extra.value_or(Vec3{})), in_kick(is_open_play_kick(seen.around.action)) {}

// 0x14071E6F0 with 0x1406ABBB0: the row of the clip table, -1 without one.
int32_t KickRules::row_of(int32_t action, int32_t type, int32_t height, bool in_run, float look_turn, bool left) const {
  const float look = side_of(left) * look_turn;
  int32_t row = -1;
  if (height < 0) return row;
  if (type == 119) {
    row = look < -112.5f ? 2194 : look < -67.5f ? 2193 : look < 22.5f ? 2189 : look < 67.5f ? 2190 : look < 112.5f ? 2191 : 2192;
    if (in_run) row += 6;
  } else if (type == 120) {
    if (look < -112.5f) row = in_run ? 2204 : 2202;
    else if (look > 112.5f) row = in_run ? 2203 : 2201;
  } else {
    row = animation.kick_rows.at(type, height, in_run);
  }
  if (row < 0) return row;

  struct Swap { int32_t from, to; };
  const auto swap = [&](auto list) {
    for (const Swap& w : list)
      if (row == w.from) return row = w.to, void();
  };
  const bool odd = (s.match.frame & 1) != 0;
  if (odd) swap(std::initializer_list<Swap>{{1863, 1864}, {1870, 1886}, {1871, 1888}, {1874, 1890}});
  if (kmh(math::turned(last_step, against(p.facing)).z) >= 19.0f)
    swap(std::initializer_list<Swap>{{1898, 1900}, {1910, 1913}, {1956, 1960}, {1975, 1978}, {2138, 2139}, {2147, 2149}, {1983, 1987}, {1992, 1996}, {2000, 2004}, {2008, 2012}, {1963, 1968},
                                     {2141, 2142}, {2144, 2145}, {2153, 2154}});
  if (s.match.restart == 1) swap(std::initializer_list<Swap>{{1974, 1979}, {1980, 1988}, {2013, 1988}, {2017, 2023}, {2048, 2023}});
  switch (row) {
    case 1956: return action == kShot && !odd ? 2166 : row;
    case 1958: return 1959;
    case 2057: {
      const Vec3 v = s.ball.step(1, rate()) - last_step;
      if (v.z * v.z + v.x * v.x > square(per_frame(30.0f, rate()))) return 2164;
      return !(s.kmh < 22.0f) ? 2167 : odd ? row : 2165;
    }
    case 2147: return action == kGroundPass ? 2148 : row;
    case 2149: return action == kShot ? 2150 : row;
    case 2158: return view.abilities.has(Skill::OutsideCurler) ? 2159 : row;
    default: return row;
  }
}

// 0x14071E570: the clip, or the one that this player has instead.
int32_t KickRules::clip_of(int32_t row, int32_t column, bool left) const {
  using List = anim::PersonalClips::List;
  const int32_t common = animation.choices.at(row, column).clip;
  // Five players' own lofted kick, by their numbers as in the original.
  if (!left && s.action == kAirPass && one_of(common, {2365, 2366, 2376}) && one_of(static_cast<int32_t>(view.number), {815, 118718, 123447, 134448, 134563})) return 2367;
  int32_t clip = common;
  if (animation.info.ends.at(common).has_derivations) {
    clip = animation.personal.of_player(List::lofted, common, view.number);
    if (clip == common) {
      const int32_t from = common == 2365 ? 2380 : common;  // the lofted kick has the styles of the free kick
      clip = animation.personal.of_style(List::set_kick, from, view.free_kick_style);
      if (clip == 2380) clip = 2365;
    }
  }
  return clip == 2654 ? 2683 : clip == 2750 ? 2780 : clip;
}

int32_t KickRules::touch_frame(int32_t clip) const { return anim::match_frames(animation.info.touches.at(clip).frame, 1.0f, rate()); }

// 0x140724620
bool KickRules::touch_in_jump(int32_t clip) const {
  const auto jumps = animation.info.jumps.of(clip);
  if (jumps.empty()) return false;
  const int32_t touch = touch_frame(clip);
  return anim::match_frames(jumps[0].from, 1.0f, rate()) < touch && touch < anim::match_frames(jumps[0].to, 1.0f, rate());
}

// The highest one the type has a movement for; 12 without any. 0x140833B60
int32_t KickRules::last_height(int32_t type) const {
  for (int32_t height = kHeights - 1; height >= 0; --height)
    if (row_of(s.action, type, height, k.in_run, 0.0f, false) >= 0) return height;
  return kHeights;
}

// How many of its first frames a clip may be entered late. 0x1408336C0
int32_t KickRules::may_skip(int32_t type, int32_t column, int32_t height) const {
  if (s.match.phase != 1) return 0;
  if (header(type)) {
    if (technique(type) == 1) return 0;
    return height > 6 && !of_reach(type) ? frames(5.0f) : frames(10.0f);
  }
  switch (type) {
    case 85: case 116: case 117: return frames(2.0f);
    case 112: return 0;
    case 121: return static_cast<int32_t>(rate() / 60.0f + 0.5f);
    case 33:
      if (k.in_run && height == 0 && column == 13) return 0;
      break;
    case 138: case 140: case 143: case 146: return frames(10.0f);
    default: break;
  }
  const bool comes = !touched_last() || in_kick;  // the ball is not at his feet
  const int32_t group = contact_group(type);
  float v = 0;
  if (group == 0) v = 8.0f;
  else if (group == 1) v = one_of(type, {139, 144}) && comes ? 8.0f : 6.0f;
  else if (group == 2) v = type == 97 ? (comes ? 10.0f : 9.0f) : comes ? 2.0f : 0.0f;
  if (!k.ball_moves && k.cross && !in_kick && v >= 2.0f) v = 2.0f;
  if (one_of(technique(type), {2, 3, 4, 9, 10, 12})) {
    if (column == 13) v = v * 0.8f;
    else if (column == 15 || column == 17) v = v * 0.5f;
  }
  if (group <= 1) {
    if (height == 2) v = v * 0.5f;
    else if (height >= 4) v = v * 0.2f;
  }
  if (special_header(type) || of_reach(type) || of_stretch(type)) v = v * 0.6f;
  if (technique(type) == 7) v = v * 0.5f;
  return static_cast<int32_t>(rate() * static_cast<float>(static_cast<int32_t>(v + 0.45f)) / 60.0f + 0.5f);
}

// Whether a ball at this height can be met with a clip made for another one. 0x1407187C0, 0x14071C910
bool KickRules::height_fits(int32_t clip, int32_t type, int32_t height, float ball) const {
  const anim::Touch touch = animation.info.touches.at(clip);
  const float made_for = static_cast<float>(touch.ball.y) * 0.01f * body(), tall = std::fmax(1.0f, body());
  const bool higher = ball > made_for, reaches = touch.reach_to > 0;
  float more = 0;
  if (touch_in_jump(clip)) {
    if (!higher) {
      if (height > 7) more = tall * 0.21737187f;
    } else if (height == 9) {
      more = (jump_reach(s.height, view.jump, k.in_run) - 0.335f) + (1.0f - body()) * 0.44368595f;
    } else if (one_of(type, {42, 46, 57, 58, 60, 61}) && height >= 2) {
      more = (tall * 0.21737187f) * 0.25f;
    } else if (header(type) && height == 7) {
      more = tall * (in(type, 10, 13) || in(type, 121, 134) ? 0.054342967f : kBallRadius);
    } else {
      more = tall * 0.21737187f;
    }
  }
  float most = tall * (reaches ? 0.27171484f : kBallRadius);
  if (higher) {
    if (reaches && height >= 4) most = most * 0.4f;
    if (!reaches && header(type) && height == 9) most = most * 0.5f;
  } else if (!reaches && type == 17) {
    most = most * 1.5f;
  }
  return most + more > std::fabs(made_for - ball);
}

// Which height of the type's movements to take for a ball in this part of the body's height; it may also move the column. 12: none. 0x140838CA0
int32_t KickRules::height_for(int32_t type, int32_t part, int32_t& column, bool left, const Vec3& ball, int32_t n, float turn) const {
  const bool heads = header(type);
  bool mixed = false;  // a header into another direction than the ball's: the diagonal columns count
  if (heads) {
    const float way = math::turn(k.ball_way_side, turn);
    mixed = !straight_header(type) || (k.ball_way_side > 0.0f ? way < 0.0f : way > 0.0f);
  }
  const int32_t asked = column;
  int32_t best = kHeights, best_column = asked;
  float least = 100.0f;
  for (int32_t height = part - 2; height <= part + 2; ++height) {
    if (height > 9 || (!heads && height % 2 == 1 && height != 1)) continue;
    const int32_t row = row_of(k.action, type, height, k.in_run, k.look_turn, left);
    int32_t c = asked;
    if (mixed) {
      if ((c == 9 || c == 13) && has_clip(row, 11) && turn > 22.5f && turn < 67.5f) c = 11;
      else if ((c == 9 || c == 4) && has_clip(row, 6) && turn < -22.5f && turn > -67.5f) c = 6;
    } else if ((c == 9 || c == 6) && has_clip(row, 7) && side_of(left) * turn > -25.0f && side_of(left) * turn < -15.0f) {
      c = 7;
    }
    if (!has_clip(row, c)) continue;
    const int32_t clip = clip_of(row, c, left), late = touch_frame(clip) - n;
    if (late < 0 || may_skip(type, c, part) < late) continue;
    if (!height_fits(clip, type, height, ball.y)) continue;
    float off = ball.y - ball_from_body(animation, clip, left, 0, body()).y;
    if (off < 0.0f) off = 0.054342967f - off;
    if (off < least) least = off, best = height, best_column = c;
  }
  column = best_column;
  return best;
}

// Kicks that the way of the ball makes unlikely: across his body, with the wrong foot. 0x140821E00
bool KickRules::direction_allowed(int32_t type, int32_t column, bool left, const Vec3& ball, int32_t total, int32_t& reason) const {
  const int32_t made = technique(type), group = contact_group(type);
  const float from = std::fabs(k.ball_way_side), at = std::fabs(k.to_ball_side);
  const auto refuse = [&] { return reason = better_reason(reason, 3), false; };
  if (k.ball_moves && from < 135.0f && at > 25.0f && k.ball_way_side * k.turn > 0.0f && k.ball_kmh_relative_at_touch > (group == 2 ? 35.0f : 45.0f) && !header(type) && made != 8) {
    const float x = math::turn(k.ball_way, k.direction);
    if (std::fabs(k.turn) > 20.0f && k.turn * x > 0.0f && std::fabs(x) > 10.0f) return false;
  }
  if (header(type)) return true;
  const bool early_column = column == 2 || column == 4 || column == 6;
  if (made != 5 && !in(made, 7, 11) && group == 2 && ball.y < 0.1630289f && early_column) {
    if (k.right_footed == left) return false;
    if (!k.ball_moves && column == 6 && std::fabs(k.turn) >= 40.0f) return false;
  }
  if (!k.ball_moves || k.ball_kmh < 15.0f) return true;
  if (from < 135.0f && at > 45.0f && k.ball_kmh_relative > 35.0f && made != 8) {
    if (from < 60.0f && at > 120.0f) {
      const MoveNeighbour& self = s.players[static_cast<size_t>(s.player)];
      const float later = static_cast<float>(total + 1);
      const Vec3 now = ball_at(0), then{later * self.step.x + self.position.x, 0.0f, later * self.step.z + self.position.z};
      if (std::fabs(math::turn(direction(now, ball), direction(now, then))) < 10.0f && k.turn * k.ball_way_side > 0.0f) return refuse();
    }
    const bool same = (k.to_ball_side > 0.0f && left) || (k.to_ball_side < 0.0f && !left);
    const bool other = (k.to_ball_side > 0.0f && !left) || (k.to_ball_side < 0.0f && left);
    if (column == 2 || column == 4 || in(column, 6, 9)) {
      if (!(made == 3 && early_column) && other && from < 60.0f && at > 120.0f && type != 76) return refuse();
    } else if (column != 11 && same) {
      const float turn = std::fabs(k.turn);
      if (turn > 110.0f || (turn > from && group == 2)) return refuse();
    }
  }
  if (made == 3 && early_column) {
    if (k.ball_way_side > 60.0f && k.ball_way_side < 120.0f && left) return refuse();
    if (k.ball_way_side > -120.0f && k.ball_way_side < -60.0f && !left) return refuse();
  }
  return !(column == 17 && ((k.turn > 0.0f && left) || (k.turn < 0.0f && !left)));
}

// Movements that need a ball of a certain kind. 0x140823AE0
bool KickRules::clip_allowed(int32_t type, int32_t clip, int32_t height, bool mirrored, const Vec3& ball, const Vec3& ball_step, float turn) const {
  const bool heads = header(type);
  const float from = std::fabs(k.ball_way_side), rise = kmh(ball_step.y);
  if (!heads && height >= 2 && k.opponent_to_ball > 4.0f && from < 10.0f && rise < -5.0f) {
    const Vec3 v = math::turned(scaled(s.ball.step(1, rate()) - last_step, kmh(1.0f)), against(p.facing));
    if (std::fabs(v.x) < 3.0f && std::fabs(v.z) < 3.0f) return false;
  }
  if (ball_step.y > 0.0f && heads && (height >= 9 || of_reach(type) || of_stretch(type) || one_of(clip, {2122, 2123, 2153, 2154}))) return false;
  if (static_cast<uint32_t>(s.match.frame - s.match.touch_frame) < static_cast<uint32_t>(rate()) && contact_group(type) == 0 && touch_in_jump(clip) && k.opponent_to_ball > 2.0f) return false;
  if ((heads && of_reach(type)) || clip == 2148) {
    float side = seen_by(p, ball, 0.0f, rate()).x;
    if (mirrored) side = side * -1.0f;
    if (ball_from_start(animation, clip, false, 0, body()).x * 0.5f > side) return false;
  }
  if (only_on_pitch(type) && (std::fabs(ball.x) > s.match.pitch.goal.line + kBallRadius || std::fabs(ball.z) > s.match.pitch.half_width + kBallRadius)) return false;
  switch (clip) {
    case 2078: return view.abilities.has(Skill::Heading);
    case 2393: return !(k.kmh < 22.0f) && !(k.opponent_distance > 2.0f);
    case 2428: case 2436: case 2645: case 2646: case 2741: case 2742: return !(rise > -10.0f);
    case 2508: return !(from < 150.0f);
    case 2595: return !(std::fabs(k.own_step.z) < 8.0f);  // the original compares metres per frame with 8 km/h: never allowed
    case 2753: return k.action != kShot;
    case 3819: return from > 170.0f || k.ball_way_side * k.turn > 0.0f;
    case 4252: return !(side_of(mirrored) * turn < -10.0f);
    default: return true;
  }
}

// How much of the rest of the turn a clip can be turned by beyond its own column. 0x1408333F0
float KickRules::turns_by(int32_t type, int32_t clip, float turn, int32_t column, bool left) const {
  if (type > kKickTypes) return 0;
  const float off = math::turn(column_angle(column, left), turn);
  const int32_t made = technique(type);
  const bool heads = header(type);
  float by;
  if (made == 9 || made == 10 || (heads && special_header(type)) || straight_header(type)) by = clamped(off, 10.0f);
  else if (heads && std::fabs(turn) > 135.0f && column != 17) by = clamped(off, 60.0f);
  else if (heads) by = clamped(off, 45.0f);
  else if (type == 112) by = 0;
  else by = clamped(off, clip == 2750 ? 5.0f : 22.5f);
  if (!heads && straight(column)) by = by * 0.5f;
  if (one_of(clip, {2474, 2477, 2617}) && column == 15) return left ? -20.0f : 20.0f;
  if (clip == 2484 && column == 2) return left ? 40.0f : -40.0f;
  if (clip == 2575) by = math::turn(left ? 90.0f : -90.0f, turn);
  if (column == 17 && (in(made, 2, 4) || made == 12) && type != 73) by = by + (left ? -1.0f : 1.0f) * 22.5f;
  return by;
}

// Whether he runs on evenly until the touch. 0x1408381E0
bool KickRules::keeps_pace(int32_t type, int32_t column, int32_t height, int32_t clip, int32_t n) const {
  const int32_t made = technique(type);
  if (header(type)) {
    if (height >= 9) return false;
    if (straight_header(type)) return column == 9;
    if (of_reach(type)) return false;
  }
  if (type == 110) return false;
  if ((type == 30 || type == 72) && !k.ball_moves) return true;
  if (one_of(clip, {2114, 2122, 2474, 2625, 2629, 2637, 2638, 2644})) return false;
  if (made != 8 && made != 7 && k.kmh > 16.0f && std::fabs(k.turn) > 100.0f && !one_of(clip, {2426, 2428, 2434, 2436})) return false;
  if (n > frames(25.0f) && made > 1) return false;
  if ((type == 67 || type == 68) && n > frames(20.0f)) return false;
  if (touch_in_jump(clip)) return true;
  return !(std::fabs(k.own_step.x) > per_frame(8.0f, rate()) && in(contact_group(type), 1, 2));
}

void KickRules::come_near(KickFit& found) const {
  const float turn = k.action == kShot ? math::turn(p.facing, direction(ball_at(0), k.aim)) : k.turn;
  const bool left = turn < 0.0f;
  const auto row_for = [&](int32_t type) { return row_of(k.action, type, 0, true, 0.0f, left); };
  int32_t type = 121, row = row_for(type), zone = kick_zone(std::fabs(turn), type, k.ball_way_side);
  if (k.action != kShot && zone == 17) zone = 15;
  else if (straight(zone)) type = 127, row = row_for(type);
  if (!has_clip(row, zone)) return;
  const int32_t clip = clip_of(row, zone, left);
  if (!(level_squared(math::turned(ball_from_start(animation, clip, left, 0, body()), p.facing) + p.position, k.ball) < 4.0f)) return;

  found.nearly = type, found.type = kNoKick, found.reason = kNearlyFits;
  found.skipped = 0, found.second_touch = false, found.column = zone, found.mirrored = left, found.frames = frames(20.0f);
  found.in_run = k.in_run, found.nothing_nearly = false, found.steady = true, found.aim = k.aim;
  const Vec3 need = place_for_ball(animation, clip, left, 0, start(), p.facing, ball_at(found.frames + 1));
  const Vec3 end = place_by_clip({.clip = clip, .mirrored = left, .frames = found.frames}, start(), animation);
  Vec3 off = need - end;
  const float metres = std::sqrt(off.x * off.x + off.z * off.z), most = per_frame(3.0f, rate()) * static_cast<float>(found.frames);
  if (metres != 0.0f && metres >= most) off = scaled(off, most / metres);
  found.place = off + end;
  const float body_angle = animation.info.touches.at(clip).body_angle;
  found.facing = wrapped_sum(p.facing, left ? -body_angle : body_angle);
}

// Whether the receiver runs beyond the opponents' last line. 0x1408386D0
bool KickRules::runs_offside(int32_t receiver) const {
  if (receiver < 0 || receiver > 21) return false;
  const MoveNeighbour& mate = s.players[static_cast<size_t>(receiver)];
  const float line = s.last_line * s.attack_side, later = static_cast<float>(frames(20.0f));
  return line > mate.position.x * s.attack_side && (later * mate.step.x + mate.position.x) * s.attack_side > line;
}

// One frame at which the ball might be touched, with the movement found for it.
struct KickRules::Meeting {
  int32_t type = 0;
  int32_t late = 0;      // frame of the match until the touch when no first frame is left out
  int32_t frames = 0;    // until the touch, from the beginning of the kick
  int32_t total = 0;     // the same with the way to the ball
  Vec3 ball;
  float squared = 0;     // from him now to that ball
  int32_t part = 0;      // the ball's height
  bool too_high = false; // only good enough to miss it by little
  int32_t clip = 0, height = 0, column = 0, skipped = 0;
  bool mirrored = false, steady = false;
  Vec3 aim;
};

struct KickRules::Search {
  int32_t type;
  KickFoot feet;
  KickFit& found;
  bool chases = false;
  int32_t reason = 17;
  std::array<float, 2> curve{};   // degrees the kick starts beside its aim because it bends, for each foot
  int32_t latest = 0, earliest = 100;
  int32_t run_up_clip = 4389, run_up_frames = 0, run_up = 0;
  float facing = 0;               // at the end of the way to the ball
  bool ends = false;              // later frames cannot help
  bool again = false;
};

// 0x1408325B0: how much his steps may hide, km/h.
BallReach KickRules::reach_for(const Meeting& m, float turn_limit) const {
  const int32_t made = technique(m.type), group = contact_group(m.type);
  const bool heads = header(m.type), run = k.in_run;
  const float x = kmh(k.own_step.x), z = kmh(k.own_step.z), n = static_cast<float>(m.frames);
  BallReach r{.clip = m.clip, .mirrored = m.mirrored, .ball = m.ball, .turn = turn_limit, .frames = m.total};
  float faster = run ? 2.0f : ramp_down(z, 3.0f, 8.0f) * 3.0f + 3.0f, backwards = run ? 3.0f : 4.0f, slower = run ? 7.0f : 10.0f, sideways = 10.0f;
  float right = ramp_down(x, 6.0f, 12.0f) * 7.0f + 3.0f, left = ramp_up(x, -12.0f, -6.0f) * 7.0f + 3.0f;
  if (touch_in_jump(m.clip)) slower = slower + 3.0f, sideways = 13.0f;

  // The clip's own way, and what the turn moves the ball.
  const anim::Touch touch = animation.info.touches.at(m.clip);
  const float share = n / static_cast<float>(touch_frame(m.clip));
  Vec3 way = scaled(clip_way(animation, m.clip, m.mirrored, 0, body()), share);
  const Vec3 ball = ball_from_body(animation, m.clip, m.mirrored, 0, body()), after = turned_by(ball, turn_limit);
  float side = (ball.x - after.x) + way.x;
  if (std::fabs(way.x) > std::fabs(side)) side = way.x;
  const float ahead = (ball.z - after.z) + way.z, own = math::turned(own_step, against(p.facing)).z;
  const float vx = (side - n * 0.0f) / n * kmh(1.0f), vz = (ahead - own * n) / n * kmh(1.0f);
  backwards = std::fmax(backwards, 1.0f - vz), faster = std::fmax(faster, vz + 1.0f), slower = std::fmax(slower, std::fabs(vz) + 1.0f);
  right = std::fmax(right, vx + 3.0f), left = std::fmax(left, 3.0f - vx), sideways = std::fmax(sideways, std::fabs(vx) + 1.0f);

  if (s.action == 5 && (made == 8 || made == 9)) {
    for (float* v : {&sideways, &faster, &backwards, &slower, &right, &left}) *v += 5.0f;
  } else if (heads && of_reach(m.type)) {
    right += 1.5f, left += 1.5f, faster += 1.0f;
  } else if (m.type == 144) {
    if (m.mirrored) right += 1.5f, left *= 0.5f;
    else left += 1.5f, right *= 0.5f;
  } else if (m.clip == 2328 || m.clip == 2338) {
    slower = std::fmax(slower, 13.0f), right += 0.5f, left += 0.5f;
  } else if (m.type == 100) {
    const float slow = ramp_down(k.kmh, 15.0f, 25.0f);
    faster = std::fmax(faster, (slow + slow) + 2.0f);
  }
  if (in_kick && technique(view.now.kicker.motion.type) == 9 && made == 3) faster = std::fmax(faster, 6.5f);
  if ((m.type == 42 || m.type == 46) && m.height == 4) faster = std::fmin(faster, 3.0f);
  if (heads && !run && std::fabs(k.ball_way_side) > 135.0f && k.ball_kmh_relative > 10.0f) faster = std::fmin(faster, 3.0f);
  if (made == 1 || (m.height <= 1 && made == 9 ? group != 2 : made == 7) || m.type == 72) slower = std::fmin(slower, 2.0f);
  if (m.type == 67 && m.column != 15 && m.column != 17) {
    backwards -= 2.0f;
    (m.mirrored ? right : left) -= 2.0f;
  }
  if (m.column == 17 && (in(made, 2, 4) || made == 12)) right += 2.0f, left += 2.0f;
  if (special_header(m.type) && k.opponent_to_ball > 2.5f && s.match.ball_owner != s.player) (k.ball_way_side < 0.0f ? right : left) *= 0.2f;

  faster = std::fmin(faster, run ? 6.0f : 7.0f), backwards = std::fmin(backwards, run ? 6.0f : 7.0f), slower = std::fmin(slower, run ? 9.5f : 13.0f);
  right = std::fmin(right, 12.0f), left = std::fmin(left, 12.0f), sideways = std::fmin(sideways, run ? 10.0f : 12.0f);
  if (!run && m.height <= 1 && k.kmh <= 8.0f && m.squared < 0.42249995f) backwards = 9.0f;
  if (run && m.type != 72 && !special_header(m.type)) slower = 11.0f;
  if (m.clip == 2704) faster = std::fmin(faster, 4.0f);
  if ((m.type == 72 || m.type == 30) && !k.ball_moves) slower = std::fmin(slower, 0.5f), backwards = std::fmin(backwards, 0.5f);
  if (m.type == 110) {
    faster = 5.0f;
  } else if (const int32_t most = frames(m.type == 67 || m.type == 68 ? 24.0f : 20.0f); m.frames > most) {
    const float less = static_cast<float>(most) / n;
    faster *= less, backwards *= less, right *= less, left *= less;
  }
  right = std::fmax(right, 2.0f), left = std::fmax(left, 2.0f);
  float part = n / static_cast<float>(m.total);
  part = part > 1.0f ? 1.0f : std::fmax(run ? 0.6f : 0.75f, part);
  faster *= part, backwards *= part, right *= part, left *= part;
  if (z >= 24.0f) faster = 0;
  right = std::fmax(right - std::fmax(x, 0.0f), 4.0f), left = std::fmax(left - std::fmax(-x, 0.0f), 4.0f);
  if (s.match.phase == 3 && s.match.restart == 1) faster = backwards = slower = right = left = sideways = 100.0f;

  r.faster = faster, r.backwards = backwards, r.slower = slower, r.to_left = left, r.to_right = right, r.sideways_slower = sideways;
  r.steady_kmh = std::fmin(k.kmh, m.height >= 9 ? 22.0f : m.total > m.frames ? 18.0f : 24.0f);
  r.clip_share = m.steady ? 0.0f : 0.5f;
  if (made == 8 && m.height == 0 && animation.info.touches.of(m.clip).size() == 1) (m.mirrored ? r.slack.right : r.slack.left) = 0.3f;
  return r;
}

// Whether the ball gets away from him: one frame after the touch he is further from where he should be than at the touch. At his own pace not when he
// would reach the ball there too. 0x1406EC940, 0x1406EC710
bool KickRules::escapes(const Meeting& m, const BallReach& reach) const {
  if (m.frames <= 0) return false;
  const ReachStart from = start();
  const auto place = [&](const Vec3& ball) { return place_for_ball(animation, m.clip, m.mirrored, 0, from, p.facing, ball); };
  Vec3 end, at;
  if (m.steady) {
    end = place_at_speed(from, k.kmh, m.frames), at = place(ball_at(m.frames + 1));
  } else {
    end = place_by_clip({.clip = m.clip, .mirrored = m.mirrored, .frames = m.frames, .play_speed = reach.play_speed, .fade = reach.fade}, from, animation), at = place(m.ball);
  }
  const Vec3 then = place(ball_at(m.frames + 2));
  if (square(then.z - (end.z + last_step.z)) + square(then.x - (end.x + last_step.x)) <= square(at.z - end.z) + square(at.x - end.x)) return false;
  if (!m.steady) return true;
  BallReach later = reach;
  later.ball = ball_at(m.frames + 2) - last_step;
  return !reach_ball(later, from, animation).reaches;
}

// Whether this movement misses the ball by less than any before. 0x140830D50
bool KickRules::least_miss(const Meeting& m, const KickFit& found, bool reaches, bool chases, bool escaping, const Vec3& place, float& squared) const {
  if (m.clip == 2393 || found.nothing_nearly) return false;
  const bool heads = header(m.type);
  const Vec3 ball = ball_at(m.frames + 1), foot = math::turned(ball_from_body(animation, m.clip, m.mirrored, 0, body()), p.facing) + place;
  if (level_squared(ball, foot) > level_squared(p.position, ball) || !chases) return false;
  const MoveNeighbour* rival = opponent();
  if ((!reaches || m.too_high) && escaping) {
    const Vec3 a = p.position - ball, b = foot - ball;
    if (!heads && !((b.y * a.y + b.x * a.x) + b.z * a.z > 0.0f)) return false;
  } else if (!heads || !rival || rival->kicks_in != m.frames) {
    return false;
  }

  squared = level_squared(foot, ball);
  if (std::fabs(foot.y - ball.y) > (heads && technique(m.type) != 1 ? 1.0f : 0.5f)) return false;
  const PitchMeasures& pitch = s.match.pitch;
  const bool in_area = std::fabs(ball.x) > pitch.penalty_area_x && pitch.penalty_area_half_width > std::fabs(ball.z);
  if (squared > (k.wish != KickWish::clearance && k.action == kShot && in_area ? (heads ? 6.25f : 4.0f) : 1.0f)) return false;
  if (k.others_touch_in < frames(20.0f) && m.type == 131) return false;
  if (heads && m.height <= 6) return false;
  if (m.type == 67 && std::fabs(math::turn(k.ball_way, direction(p.position, ball))) > 90.0f) return false;
  if (k.wish == KickWish::clearance && !(rival && rival->action == kShot)) {
    const Vec3 own_goal{static_cast<float>(k.attacks) * -1.0f * pitch.goal.line, 0.0f, 0.0f};
    if (std::fabs(math::turn(direction(ball, p.position), direction(ball, own_goal))) < 90.0f) return false;
  }
  if (k.in_run && (heads || special_header(m.type)) && std::fabs(k.ball_way_side) < 135.0f &&
      (technique(m.type) == 1 ? 0.0f : -0.5f) > math::turned(ball - foot, against(p.facing)).z)
    return false;
  return found.nearest_squared > squared;
}

// The way to the ball that comes before the kick: its clip and where he faces at its end.
void KickRules::find_way_to_ball(Search& f, const Meeting& m, bool left) const {
  const bool plain_pass = k.action == kGroundPass && !with_backspin(static_cast<int>(k.wish));
  if (f.run_up_frames < static_cast<int32_t>(rate()) / 2) {
    const float from = side_of(left) * k.ball_way_side;
    const bool meets = k.ball_kmh > 30.0f && from > 0.0f && from < 90.0f;
    int32_t row;
    if (plain_pass) row = !k.in_run ? 2262 : (meets ? 2265 : 2263) + (k.kmh >= 20.0f ? 1 : 0);
    else row = !k.in_run ? 2258 : meets ? 2261 : 2260;
    f.run_up_clip = clip_of(row, 9, left);
    if (m.squared < 1.0f && k.kmh < 8.0f && !k.ball_moves) f.run_up_clip = 4193;
    else if (m.squared < 9.0f && !plain_pass) f.run_up_clip = clip_of(2259, 9, left);
  }
  float turns = f.run_up_clip < 0 ? 0.0f : animation.clips.at(static_cast<size_t>(f.run_up_clip)).turn_at(static_cast<float>(f.run_up_frames) / rate() * anim::kFramesPerSecond);
  if (left) turns = turns * -1.0f;
  f.facing = wrapped_sum(p.facing, turns);
}

// 0x140839270, 0x140839530: the same type with the movements of the other pace.
bool KickRules::with_other_pace(const Search& f) const {
  const float pace = kmh_from(1.0f, rate()) * (math::table_sine(p.facing, 1.0f) * last_step.x + math::table_sine(p.facing + 90.0f, 1.0f) * last_step.z);
  const int32_t made = technique(f.type);
  if (k.in_run) {
    if (f.reason == 4 || f.reason == 10) return false;
    float most = k.action == kAirPass ? 16.0f : 13.5f;
    if ((f.type == 42 || f.type == 46) && body_part(k.ball.y, body()) >= 2) most = 16.0f;
    else if (f.type == 65 || f.type == 66) most = 19.0f;
    else if (one_of(f.type, {67, 68, 132, 133})) most = 28.0f;
    if (most <= pace) return false;
  } else {
    float least = 10.0f;
    if (header(f.type) || in(made, 5, 7) || made == 10 || (made == 8 && (k.wish != KickWish::turned_pass || std::fabs(k.look_turn) <= 120.0f))) least = 0;
    if (std::fabs(math::turn(p.body_facing, p.facing)) < 30.0f && (made == 3 || made == 9) && touched_last() &&
        static_cast<uint32_t>(s.match.frame - s.match.touch_frame) < static_cast<uint32_t>(rate()))
      least = 5.0f;
    if (pace <= least) return false;
  }
  KickSituation other = k;
  other.in_run = !k.in_run;
  return KickRules(other, p, view, random).fit(f.type, f.feet, f.found, f.chases, false);
}

KickRules::Search KickRules::begin(int32_t type, KickFoot feet, KickFit& found, bool may_chase) const {
  Search f{.type = type, .feet = feet, .found = found, .facing = p.facing};
  f.chases = may_chase && k.ball_kmh_relative > k.kmh && k.ball_kmh_relative > 25.0f && angle(k.to_ball, k.ball_way) > 60.0f &&
             (s.action != 7 || s.clip_frames >= view.touch_frame || view.touch_is_past);

  // A kick that bends starts beside its aim.
  const int32_t group = contact_group(type);
  if (in(group, 1, 2)) {
    const int8_t zone = kick_zone(std::fmax(std::fabs(k.turn) - 10.0f, 0.0f), type, k.ball_way_side);
    Kicker kicker = view.now.kicker;
    kicker.motion = {static_cast<int16_t>(type), 0, zone, static_cast<int8_t>(k.in_run)};
    kicker.action = k.action, kicker.clip_request = static_cast<uint8_t>(k.wish), kicker.facing_at_kick = k.direction, kicker.run_direction = p.facing;
    const PitchMeasures& m = s.match.pitch;
    const Pitch pitch{m.goal.line, m.half_width, m.penalty_area_x, m.penalty_area_half_width, m.goal_area_x, m.goal_area_half_width};
    const auto touches = static_cast<uint8_t>(animation.info.touches.of(kicker.clip).size());
    const KickSpinSetting setting{.speed = {s.ball, view.world, k.aim, k.power, view.now.special_action, view.now.opponent_strength}, .pitch = pitch, .attacks = k.attacks, .goal_distance = view.goal_distance,
                                  .asked_bend = k.bend, .cross = k.cross, .clip_touches = touches, .bend = static_cast<Bend>(view.bend), .limb = view.now.limb, .now = &view.now};
    for (const bool left : {false, true}) {
      kicker.with_left = left;
      f.curve[left] = kick_spin(kicker, setting, random).spin.y * (group == 2 ? 1.5f : 1.0f);
    }
  }
  if (type == 43 || type == 58 || type == 59) {
    const float d = math::turn(k.direction, wrapped_sum(k.ball_way, 180.0f)), size = std::fabs(d);
    const float share = size <= 45.0f || size >= 135.0f ? 0.0f : size < 65.0f ? (size - 45.0f) / 20.0f : size <= 115.0f ? 1.0f : (size - 135.0f) / -20.0f;
    for (float& c : f.curve) c = c + share * 20.0f * (d < 0.0f ? -1.0f : 1.0f);
  }

  // The frames at which the type's movements touch the ball.
  for (int32_t height = 0; height < kHeights; ++height) {
    const int32_t row = row_of(k.action, type, height, k.in_run, 0.0f, false);
    if (row < 0) continue;
    for (int32_t column = 0; column < anim::ClipChoices::kColumns; ++column) {
      if (!has_clip(row, column)) continue;
      const int32_t clip = clip_of(row, column, false);
      if (animation.info.touches.of(clip).empty()) continue;
      const int32_t touch = touch_frame(clip);
      f.latest = std::max(f.latest, touch), f.earliest = std::min(f.earliest, touch - may_skip(type, column, height));
    }
  }

  // The way to the ball first.
  if (k.runs_up && !header(type)) {
    if (in_kick && view.runs_up) {
      f.run_up_clip = p.clip, f.run_up_frames = touch_frame(p.clip) - frames(20.0f), f.run_up = f.run_up_frames - s.clip_frames - 1;
    } else {
      f.run_up_clip = 3977, f.run_up_frames = frames(20.0f);
      if ((k.action != kGroundPass || with_backspin(static_cast<int>(k.wish))) && !k.ball_moves && k.kmh < 8.0f && k.action != kShot && level_squared(ball_at(frames(40.0f) + 1), p.position) < 1.0f && k.opponent_to_ball > 6.0f)
        f.run_up_clip = 1899, f.run_up_frames = frames(40.0f);
      f.run_up = f.run_up_frames;
    }
  }
  return f;
}

KickRules::Next KickRules::with_foot(Search& f, Meeting& m, bool left) const {
  // Which way he then faces and kicks.
  m.aim = k.aim;
  const PitchMeasures& pitch = s.match.pitch;
  if (const auto attacks = static_cast<float>(k.attacks); k.action == kShot && !k.as_aimed && m.ball.x * attacks > pitch.goal.line - 1.3f && pitch.goal.half_width > std::fabs(m.ball.z)) {
    const float past = math::turn(direction(m.ball, k.aim), math::wrapped_degrees(attacks * 90.0f));
    if (std::fabs(past) > 45.0f) m.aim = turned_by(k.aim - m.ball, (past < 0.0f ? -1.0f : 1.0f) * (std::fabs(past) - 45.0f)) + m.ball;
  }
  const float way = wrapped_sum(direction(m.ball, m.aim), f.curve[left]);
  float turn = math::turn(f.facing, way);
  const auto zone = [&] { return static_cast<int32_t>(kick_zone(side_of(left) * turn, f.type, side_of(left) * k.ball_way_side)); };
  m.column = zone();
  if (f.run_up_frames <= 0) {
    f.facing = p.facing;
  } else if (in_kick && view.runs_up) {
    f.facing = k.run_up_facing;
  } else {
    find_way_to_ball(f, m, left);
    turn = math::turn(f.facing, way);
    m.column = zone();
    const float to_ball = math::turn(f.facing, direction(plus(p.position, static_cast<float>(f.run_up), last_step), ball_at(f.run_up + 1)));
    f.facing = math::wrapped_degrees(f.facing + clamped(to_ball, 22.5f));
  }
  if (m.column == 18) return Next::side;

  m.height = height_for(f.type, m.part, m.column, left, m.ball, m.frames, turn);
  if (m.too_high && f.chases && m.height >= kHeights) m.height = last_height(f.type);
  if (m.height >= kHeights) {
    if (m.part == 11 && rank_of_reason(f.reason) < 7) f.reason = 8;
    if (m.part != 11 && rank_of_reason(f.reason) < 2) f.reason = 7;
    return Next::side;
  }
  if (k.head_low && header(f.type) && m.height == 9) return Next::side;
  if (!direction_allowed(f.type, m.column, left, m.ball, m.total, f.reason)) return Next::side;
  const int32_t row = row_of(k.action, f.type, m.height, k.in_run, k.look_turn, left);
  if (!has_clip(row, m.column)) {
    if (rank_of_reason(f.reason) < 2) f.reason = 7;
    f.found.reason = better_reason(f.found.reason, f.reason);
    return Next::side;
  }
  m.clip = clip_of(row, m.column, left);
  m.mirrored = animation.choices.at(row, m.column).mirrored != left;

  // How late he may begin.
  m.skipped = touch_frame(m.clip) - m.frames;
  if (s.action == 7 && s.clip_frames >= view.touch_frame && m.skipped >= s.clip_frames - view.touch_frame) return Next::frame;
  int32_t allowed = may_skip(f.type, m.column, m.height);
  const float body_angle = animation.info.touches.at(m.clip).body_angle;
  if (const float turns = std::fabs(body_angle); !k.runs_up && turns > 30.0f) {
    const int32_t from = anim::match_frames(animation.info.turns.at(m.clip).from, 1.0f, rate());
    allowed = std::min(allowed, from - static_cast<int32_t>(-30.0f / (turns / static_cast<float>(m.frames))));
  }
  if (m.skipped < 0 || allowed < m.skipped) return Next::side;
  if (k.exact_frame && std::abs(m.skipped - allowed) > 1) return Next::frame;
  if (k.opponent_close && m.skipped <= allowed - frames(3.0f) && !of_reach(f.type) && !special_header(f.type) && !of_stretch(f.type) && technique(f.type) != 8) f.again = true;

  const float limit = turns_by(f.type, m.clip, turn, m.column, left);
  if (!clip_allowed(f.type, m.clip, m.height, m.mirrored, m.ball, s.ball.step(m.total + 1, rate()), turn)) return Next::side;
  m.steady = keeps_pace(f.type, m.column, m.height, m.clip, m.late);
  BallReach reach = reach_for(m, limit);
  if (reach.frames == 0) return Next::side;
  const ReachStart from = start();
  if (k.runs_up && f.run_up > 0) {
    // On the way to the ball the clip of the kick has not begun: half of its way, half of an even run.
    const Vec3 steady = place_at_speed(from, *reach.steady_kmh, reach.frames + 1);
    BallReach::Places& places = reach.places.emplace();
    if (m.steady) {
      places.end = steady;
    } else {
      BallReach clip = reach;
      clip.turn = limit + math::turn(p.facing, f.facing);
      const float pace = per_frame(*reach.steady_kmh, rate()), half = static_cast<float>(f.run_up) * 0.5f;
      places.end = plus(scaled(plus(place_by_clip(clip, from, animation), half, plus(last_step, pace, math::unit(last_step))), 0.5f), 0.5f, steady);
    }
    places.need = place_for_ball(animation, m.clip, m.mirrored, 0, from, wrapped_sum(f.facing, limit), m.ball);
  }
  const ReachResult r = reach_ball(reach, from, animation);
  f.reason = r.reason;

  bool escaping = false;
  if (f.chases && m.skipped == allowed) {
    escaping = escapes(m, reach);
    if (!f.found.keeps_up) f.found.keeps_up = !escaping;
  } else if (!f.found.keeps_up) {
    f.found.keeps_up = !escapes(m, reach);
  }
  const bool turns_away = std::fabs(k.to_ball_side) < 90.0f && std::fabs(k.ball_way_side) > 90.0f;
  if ((f.reason == 5 || f.reason == 11) && turns_away && k.ball_kmh_relative >= k.kmh && k.ball_kmh_relative >= 30.0f) f.ends = true;
  if ((f.reason == 6 || f.reason == 12) && turns_away) f.ends = true;
  if (f.reason == 4 && std::fabs(k.ball_way_side) > 157.5f && !m.too_high) f.found.nothing_nearly = true, f.found.nearly = kNoKick;

  const auto take = [&] {
    KickFit& c = f.found;
    c.column = m.column, c.height = m.height, c.in_run = k.in_run, c.frames = m.frames, c.skipped = m.skipped, c.steady = m.steady, c.mirrored = m.mirrored, c.second_touch = false;
    c.place = r.place, c.aim = m.aim, c.facing = wrapped_sum(wrapped_sum(f.facing, m.mirrored ? -body_angle : body_angle), limit);
  };
  if (float squared = 0; f.found.type == kNoKick && least_miss(m, f.found, r.reaches, f.chases && m.clip != 2113, escaping, r.place, squared))
    f.found.nearest_squared = squared, f.found.nearly = f.type, take();
  if (!r.reaches) return Next::side;
  if (m.too_high) return f.reason = 8, Next::side;
  if (f.found.nearly != kNoKick && header(f.found.nearly) && header(f.type)) {
    const MoveNeighbour* rival = opponent();
    if (rival && rival->kicks_in && *rival->kicks_in < m.frames) return Next::side;
  }
  take();
  f.found.type = f.type, f.found.reason = 0;
  f.found.run_up_clip = f.run_up_clip, f.found.run_up_frames = f.run_up_frames, f.found.run_up_facing = f.facing, f.found.again = f.again;
  return Next::found;
}

KickRules::Next KickRules::at_frame(Search& f, int32_t late) const {
  Meeting m{.type = f.type, .late = late};
  m.frames = static_cast<int32_t>(static_cast<float>(late) + 0.5f), m.total = m.frames + f.run_up;
  if (m.total < 0) return Next::frame;
  if (f.ends) return Next::stop;
  if (f.found.again && m.frames >= f.found.frames) return Next::give_up;
  m.ball = ball_at(f.run_up + 1 + m.frames);
  m.squared = level_squared(m.ball, p.position);
  const int32_t made = technique(f.type);
  const bool heads = header(f.type);
  if (m.squared > square(per_frame(30.0f, rate()) * static_cast<float>(m.total) + (f.chases ? 3.5f : 2.0f)) && !(s.match.phase == 3 && s.match.restart == 1) && !(made == 8 && late == f.latest)) return Next::frame;

  // A ball that he plays already is still on the pitch at its touch, but no longer now.
  const PitchMeasures& pitch = s.match.pitch;
  const auto outside = [&](const Vec3& at) { return std::fabs(at.x + kBallRadius) > pitch.goal.line || std::fabs(at.z + kBallRadius) > pitch.half_width; };
  const auto inside = [&](const Vec3& at) { return std::fabs(at.x + kBallRadius) < pitch.goal.line && std::fabs(at.z + kBallRadius) < pitch.half_width; };
  const int32_t left_to_touch = view.touch_frame - s.clip_frames;
  if (plays_ball(s.action) && outside(m.ball) && left_to_touch > 0 && inside(ball_at(left_to_touch + 1))) return Next::frame;

  m.part = body_part(m.ball.y, body());
  if (m.part >= 11) {
    m.part = 11;
    if (f.chases && (heads || made == 5 || made == 6)) {
      m.too_high = true;
    } else if (m.ball.y - s.height / 100.0f > 1.5f) {
      if (rank_of_reason(f.reason) < 7) f.reason = 8;
      return Next::frame;
    }
  } else if ((f.type == 121 || f.type == 127) && f.chases && in(m.part, 1, 3)) {
    m.too_high = true;
  }

  // While he kicks already, another movement has to touch the ball no later than the present one, or not much.
  if (in_kick && !view.runs_up && left_to_touch > 0) {
    const Kicker& now = view.now.kicker;
    if (now.clip_request == 8 && m.frames > left_to_touch) return Next::stop;
    if (in(now.clip_request, 3, 4) && runs_offside(k.receiver) && m.frames > left_to_touch) return Next::stop;
    if (now.clip_request == 7 || k.wish != KickWish::low_cross) {
      const int32_t group = contact_group(now.motion.type);
      if (m.frames > left_to_touch + frames(group == 0 || (group == 1 && contact_group(f.type) == 2) ? 8.0f : 5.0f)) return Next::stop;
    }
  }
  if (made == 1 && m.part <= 2 && !view.abilities.has(Skill::FightingSpirit)) return Next::frame;

  for (int32_t side = 0; side < 2; ++side) {
    bool left = false;
    switch (f.feet) {
      case KickFoot::right_first: left = side == 1; break;
      case KickFoot::left_first: left = side == 0; break;
      case KickFoot::right: case KickFoot::left:
        if (side == 1) return Next::frame;
        left = f.feet == KickFoot::left;
        break;
      case KickFoot::neither: return Next::give_up;
    }
    Meeting with = m;
    if (const Next next = with_foot(f, with, left); next != Next::side) return next;
  }
  return Next::frame;
}

bool KickRules::fit(int32_t type, KickFoot feet, KickFit& found, bool may_chase, bool other_pace) const {
  const bool heads = header(type);
  if (k.past && !heads) {
    if (rank_of_reason(found.reason) < 5) found.reason = 16;
    return false;
  }
  Search f = begin(type, feet, found, may_chase);
  if (k.runs_up && only_on_pitch(type)) return false;
  if (k.head_low && contact_group(type) == 2 && !special_header(type) && !of_stretch(type)) return false;
  if (f.latest == 0 || f.earliest == 100) return false;
  if (k.runs_up && k.ball_moves && (heads || contact_group(type) == 0)) return false;
  if (f.run_up_frames < 0 || f.run_up < 0) return false;

  for (int32_t late = f.earliest; late <= f.latest; ++late) {
    f.again = false;
    const Next next = at_frame(f, late);
    if (next == Next::found) return !found.again;
    if (next == Next::give_up) return false;
    if (next == Next::stop) break;
  }
  if (other_pace && with_other_pace(f)) return true;
  found.reason = better_reason(found.reason, f.reason);
  return false;
}

bool fit_kick(int32_t type, KickFoot feet, const KickSituation& situation, KickFit& found, bool may_chase, bool other_pace, const PlayerMovement& motion, const KickView& view, MatchRandom& random) {
  return KickRules(situation, motion, view, random).fit(type, feet, found, may_chase, other_pace);
}

}  // namespace pes::match
