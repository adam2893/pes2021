#include "match/save_clips.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "match/body_height.h"

namespace pes::match {
namespace {

constexpr bool among(int32_t v, std::initializer_list<int32_t> list) { return std::ranges::find(list, v) != list.end(); }

// Clips that are not for a late block.
bool not_for_late_block(const SaveClip& row, int32_t height) {
  if (among(row.clip, {1608, 1609, 1627, 1628, 1645, 1647, 1664, 1666, 1487, 1497, 1503, 1568}) || row.reach >= 5) return true;
  if (among(row.clip, {1643, 1549}) && height >= 1) return true;
  return row.clip == 1552 && height <= 1;
}

bool left_out(const SaveClip& row, const SaveQuery& q) {
  if (has(q.flags, SaveFlag::late_block) && not_for_late_block(row, q.wanted.height)) return true;
  if (row.clip == 1645 && q.wanted.height <= 1) return true;
  if (q.late_block && row.reach >= 5) return true;
  return has(q.flags, SaveFlag::turns_first) && (row.reach >= 5 || among(row.clip, {1568, 1428, 1429}));
}

// Groups for which the class of the place does not count.
constexpr bool any_class(int32_t group) { return (group >= 1 && group <= 6) || (group >= 43 && group <= 45) || group == 47 || group == 48; }
constexpr bool any_height(int32_t group) { return (group >= 1 && group <= 6) || group == 47 || group == 48; }
// Groups for which it counts on which side of him the ball is.
constexpr bool sided(int32_t group) { return among(group, {24, 29, 42, 43, 44, 47, 50, 51}); }

struct Margins { float near_z = 0, far_z = 0; };
Margins margins(const SaveQuery& q, int32_t reach) {
  const float by_reach = reach == 2 ? 0.1f : reach >= 3 && reach <= 5 ? 0.2f : 0.0f;
  switch (q.group) {
    case 8: return {0.2f, 0};
    case 9: return {by_reach, 0.4f};
    case 13: return {0.1f, has(q.flags, SaveFlag::turns_first) ? 0.2f : 0.1f};
    case 24: return {by_reach, 0.3f};
    case 34: return {0.1f, 0};
    case 35: return {0.5f, 0};
    case 39: return {0.1f, 0.1f};
    case 50: return {0.3f, 0};
    default: return {};
  }
}

// Movements whose end is not the one of their row in the table of saves. 0x14344F640, 0x1425EF4F0
struct End { int32_t clip, how; };
constexpr End kEnds[] = {{1715, 2}, {2012, 5}, {2013, 5}, {2014, 5}, {2016, 5}, {2018, 5}, {2022, 5}, {2015, 5}, {2017, 2}, {2019, 5}, {2020, 5}, {2023, 3}, {2021, 5}, {2043, 5}, {2038, 5},
                         {1949, 2}, {1350, 3}, {1310, 7}, {2050, 5}, {2051, 5}, {2052, 5}, {2053, 5}, {2054, 5}, {2055, 5}, {3245, 5}, {3246, 5}, {3243, 5}, {3244, 5}, {3216, 5}, {3220, 5},
                         {358, 5}, {3223, 5}, {1823, 5}};

}  // namespace

const SaveClip* save_clip(int32_t clip) {
  const auto rows = save_clips();
  const auto row = std::ranges::find(rows, clip, &SaveClip::clip);
  return row == rows.end() ? nullptr : &*row;
}

int32_t save_ends(int32_t clip) {
  const auto other = std::ranges::find(kEnds, clip, &End::clip);
  if (other != std::end(kEnds)) return other->how;
  const SaveClip* const row = save_clip(clip);
  return row != nullptr ? row->ends : 8;
}

bool is_down_clip(int32_t clip) {
  static constexpr std::array<int16_t, 18> kOthers{2987, 2993, 1738, 2013, 390, 391, 392, 393, 394, 395, 396, 397, 399, 3729, 3896, 3988, 3996, 3997};
  if (clip >= 1966 && clip <= 2011) return clip != 1981;
  return std::ranges::find(kOthers, clip) != kOthers.end();
}

SavePick pick_save(const SaveQuery& q) {
  SavePick pick;
  Vec3 at{q.place.x / q.body, q.place.y / q.body, q.place.z / q.body};
  if (has(q.flags, SaveFlag::late_block) && at.z < 0.0f) at.z = 0.0f;
  if (!sided(q.group)) at.x = std::fabs(at.x);
  const float step = kBodyHeights[2] - kBodyHeights[1];
  const auto whole_rate = static_cast<int32_t>(q.rate);
  bool any_reach = any_height(q.group);  // stays set from the first clip on that is for the arms' reach
  float best = -1.0f, chosen_height = 0.0f;
  int32_t nearest_reach = 0;
  for (const SaveClip& row : save_clips()) {
    if (row.group != q.group || left_out(row, q)) continue;
    bool fits = q.wanted.height == 11 ? !pick.clip || pick.clip->height != 11 || row.height == 11 : std::abs(q.wanted.height - row.height) <= 3;
    if (q.wanted.height != 11 && among(row.clip, {1563, 1569}) && q.wanted.height < row.height) fits = false;
    if (std::abs(q.wanted.reach - row.reach) >= 2) fits = false;
    if (!any_class(q.group) && !fits) continue;

    const anim::Point ball = q.info.touches.at(row.clip).ball;
    const Vec3 hands{static_cast<float>(ball.x) * 0.01f, static_cast<float>(ball.y) * 0.01f, static_cast<float>(ball.z) * 0.01f};
    const Vec3 off = at - hands;
    const float distance = std::sqrt(off.y * off.y + off.x * off.x + off.z * off.z);
    bool reaches_up = (q.group >= 1 && q.group <= 6) || (q.group >= 47 && q.group <= 49);
    if (q.group == 24) {
      if (!has(q.flags, SaveFlag::slow_ball) && among(row.clip, {1627, 1628})) continue;
      if (q.frames <= whole_rate / 3 && among(row.clip, {3954, 3955, 3956, 3878, 3670, 4354})) continue;
    }
    if (q.group == 34 && has(q.flags, SaveFlag::faces_own_goal) && among(row.clip, {1510, 1512, 1513})) continue;
    if (row.clip == 1633 || (among(row.clip, {1658, 1632, 3878}) && at.y > hands.y)) reaches_up = true;
    const bool below_arms = q.wanted.height < 10 || row.height < 10;
    const float limit = (below_arms || row.clip == 1375) && !reaches_up ? step * 1.15f : step + step;

    const auto closer = [&] {
      if (best >= 0.0f && best <= distance) return false;
      const float aside = std::fabs(at.x);
      return !(row.far_x <= aside && !has(q.flags, SaveFlag::late_block) && q.wanted.depth == 1 && row.reach < 4 && !any_reach);
    };
    if (closer()) {
      bool only_room = false;  // it may be taken for its room, but not as the nearest one
      switch (row.clip) {
        case 1332: case 1333: case 1334: if (q.wanted.reach >= 4) continue; break;
        case 1390: case 1636: case 1638: if (0.0f > q.ball_ahead) continue; break;
        case 1392: if (q.ball_ahead > 0.0f) continue; break;
        case 1428: case 1429:
          only_room = at.z >= -0.2f;
          if (std::fabs(at.x) > row.far_x || q.frames >= static_cast<int32_t>(q.rate * 0.5f + 0.5f)) continue;
          break;
        case 1645: if (off.y <= 0.1f) continue; break;
        case 1648: if (off.y >= 0.15f) continue; break;
        default: break;
      }
      if ((q.group == 2 || q.group == 5) && q.wanted.height >= (q.wanted.depth > 1 ? 8 : 7)) only_room = true;
      if (!below_arms) any_reach = true;
      else if (!any_reach && std::fabs(off.y) > limit) only_room = true;
      const bool short_of_it = (has(q.flags, SaveFlag::late_block) && at.x < 0.37f && nearest_reach == 0 && row.reach > 0 && off.x < 0.0f) || static_cast<double>(off.x) < -0.3;
      if (!(best > 0.0f && short_of_it && distance + 0.15f > best) && !only_room) {
        pick.nearest = row.clip, pick.off = off, best = distance, nearest_reach = row.reach;
      }
    }

    const Margins m = margins(q, row.reach);
    if (at.x <= row.near_x || (q.group == 13 ? 0.06f : 0.0f) + row.far_x <= at.x) continue;
    if (at.z <= row.near_z - m.near_z || m.far_z + row.far_z <= at.z) continue;
    const float off_height = std::fabs(hands.y - at.y);
    if (off_height > limit) continue;
    if (pick.clip && (pick.clip->reach < row.reach || !(std::fabs(chosen_height - at.y) > off_height))) continue;
    pick.clip = row, chosen_height = hands.y;
    pick.nearest = row.clip, pick.off = off, best = distance;
  }
  return pick;
}

}  // namespace pes::match
