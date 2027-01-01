#include "match/save_hands.h"

#include <algorithm>
#include <cmath>

#include "match/player_move_rules.h"

namespace pes::match {
namespace {

using math::turned;

constexpr size_t kLeft = 0, kRight = 1;
constexpr float kApartMost = 0.27171484f, kFromPlace = 0.43474373f;
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
Vec3 no_longer_than(const Vec3& v, float most) {
  const float far = math::length(v);
  return far > most ? scaled(scaled(v, 1.0f / far), most) : v;
}

// Movements in which both hands go to the ball, besides those of a whole kind.
bool both_hands(int32_t clip) {
  return one_of(clip, {1610, 1611, 1612, 1613, 1644, 1646, 1647, 1648, 1649, 1663, 1665, 1667, 1674, 1675, 1629, 1544, 1546, 1547, 1548, 1551, 1553, 1555,
                       1556, 1560, 1561, 1455, 1456, 1457, 1467, 1468, 1470, 1473, 1475, 1487, 1490, 1530, 1531, 1532, 1533, 1534, 1535, 1526, 1338, 1345});
}
// Movements in which each hand goes to the ball by itself.
bool hands_alone(int32_t clip) {
  return one_of(clip, {1394, 1395, 1396, 1397, 1398, 1388, 1390, 1391, 1392, 1340, 1344, 1345, 1347, 1636, 1637, 1638, 1639, 2034, 2036});
}

// The way from his other hand to the one at the ball, over the pitch.
Vec3 hands_apart(const SaveClip& row, const HandsSituation& s) {
  Vec3 v{static_cast<float>(row.hands_apart[0]) / 80.0f, static_cast<float>(row.hands_apart[1]) / 80.0f, static_cast<float>(row.hands_apart[2]) / 80.0f};
  if (row.clip == 1548) v.z *= 0.5f;
  v = no_longer_than(v, kApartMost);
  if (s.mirrored) v.x = -v.x;
  if (one_of(row.clip, {1604, 1665}) && s.save.ball_kmh < 60.0f) v.z += 0.15f;
  if (row.clip == 1644) v.z += 0.05f;
  if (one_of(row.clip, {1644, 1646, 1648})) v.y -= 0.05f;
  if (row.clip == 1648) v.x *= 1.1f;
  return turned(v, s.facing);
}

// Where the ball meets them.
Vec3 goal_of(SaveHands& h, const HandsSituation& s, bool with_hand) {
  const RecoilSituation& save = s.save;
  Vec3 goal = s.meets;
  goal.y += h.misjudged;
  if (with_hand) {
    if (save.late_block && s.palm_above > 0.1f) goal.y -= s.palm_above * 0.2f * save.size;
    if (math::length(s.holds) > 0) goal = goal - no_longer_than(s.holds, 0.1f);
    else goal = goal + turned({0.0f, 0.0f, save.late_block && s.until <= s.since ? save.size * -0.05f : 0.0f}, s.facing);
  }
  if (save.kind != SaveKind::blocks) return goal;
  // He has no time to choose: to the point of its way next to where he meant to have it.
  int32_t next = 0;
  float nearest = 1.0f;
  for (int32_t n = 0; n < static_cast<int32_t>(save.rate) / 4; ++n) {
    const Vec3& at = s.ball.point(n).position;
    const float far = level(at, s.meets);
    if (n == 0 || nearest > far) nearest = far, goal = at, next = n;
  }
  if (h.change > 0) h.change = std::clamp((h.most - h.share) / static_cast<float>(std::max(next, 2)), 0.05f, 0.25f);
  return goal;
}

// How far he follows it from where the movement brings his hands.
Vec3 follow(const SaveHands& h, const HandsSituation& s, const Vec3& goal) {
  if (s.aimed_anew) return goal;
  const RecoilSituation& save = s.save;
  Vec3 way = goal - s.hands_then;
  if (save.wanted.reach <= 1) {
    way = turned(way, -s.facing);
    way.z = std::clamp(way.z, -0.2f, 0.5f);
    way = turned(way, s.facing);
  }
  float most = save.wanted.depth >= 2 ? 0.4f : 0.3f;
  if ((save.kind == SaveKind::blocks && s.step == 3) || level(s.place, goal) > level(s.place, s.hands_then)) most = 0.6f;
  most *= save.size * (h.share <= 0 ? 0.0f : h.share < h.most ? h.share / h.most : 1.0f);
  way = no_longer_than(way, most);
  way.y = std::clamp(way.y, -0.25f, 0.25f);
  return s.hands_then + way;
}

// How far a hand comes from where it was in the last frame.
Vec3 drawn(const Vec3& hand, const Vec3& goal, float gap, const HandsSituation& s) {
  Vec3 way = goal - hand;
  const float far = math::length(way), most = far * 0.1f + gap;
  if (far > most) {
    way.x = way.x / far * most, way.z = way.z / far * most;
    if (std::fabs(way.y) > most + most) way.y = way.y >= 0 ? most + most : -(most + most);
    if (s.save.late_block) {
      way = turned(way, -s.facing);
      way.z = std::min(way.z, 0.1f);
      way = turned(way, s.facing);
    }
  }
  return hand + way;
}

}  // namespace

float misjudged_height(SaveKind kind, bool late_block, int32_t no_spin_kind, int32_t reach, int32_t over, bool found, float rate, MatchRandom& random) {
  float by = 0;
  if (no_spin_kind == 2) {
    if (!late_block && kind != SaveKind::deflects) return 0;
    by = static_cast<float>(-random.below(late_block ? 10 : 5)) * 0.01f;
  } else if (late_block) {
    by = static_cast<float>(random.below(21)) * 0.01f - 0.1f;
  }
  if (!late_block) return by;
  const int32_t second = static_cast<int32_t>(rate);
  if (over <= second / 30) by *= 0.3f;
  else if (over <= second / 20 || found) by *= 0.6f;
  else if (over <= second / 10) by *= 0.9f;
  return reach <= 1 ? by * 0.1f : by;
}

void begin_hands(SaveHands& h, const HandsSituation& s) {
  const RecoilSituation& save = s.save;
  if (h.begun || !(within(save.part, 12, 14) || within(save.part, 16, 18))) return;
  const float planned = static_cast<float>(s.planned) / save.rate, late = planned - static_cast<float>(s.until) / save.rate;
  float left = planned - static_cast<float>(s.since) / save.rate;
  if (save.late_block && late > 0) left -= std::min(late, left * 0.2f);
  if ((save.kind == SaveKind::scoops_out || (save.kind == SaveKind::deflects && save.manner == 5)) && left > 0.15f) return;
  if ((save.kind == SaveKind::catches && left > 0.12f) || (save.clip == 1546 && left > 0.14f)) return;
  if (!(left > 0.08f && left < 0.17f)) return;
  if (save.late_block) h.most = save.wanted.reach >= 4 ? 0.7f : 0.8f;
  else h.most = save.kind == SaveKind::blocks ? 0.5f : save.kind == SaveKind::deflects ? 0.8f : 1.0f;
  h.begun = true, h.share = 0, h.change = h.most / (left / (1.0f / save.rate));
}

void begin_crouch(SaveCrouch& c, const SaveClass& wanted, int32_t clip, int32_t frames) {
  if (c.change > 0) return;
  c.change = 1.0f / static_cast<float>(std::max(frames, 2));
  c.to = wanted.height >= 10 && wanted.reach <= 2 ? -0.15f : -0.1f;
  if ((wanted.height <= 6 && wanted.reach <= 1) || wanted.height <= 2 || (wanted.depth == 2 && clip != 1375)) c.to = 0;
}

void go_on(SaveCrouch& c) {
  c.share += c.change;
  if (c.share > 1.0f) c.share = 1.0f, c.change = -c.change, c.to = 0;
  if (c.share < 0.0f) c.share = c.change = 0;
  c.height = c.change > 0 ? c.share * c.to + (1.0f - c.share) * c.height : c.share * c.height + (1.0f - c.share) * c.to;
}

HandsOrder lead_hands(SaveHands& h, const HandsSituation& s) {
  const RecoilSituation& save = s.save;
  const bool catches = save.kind == SaveKind::catches, reacts = save.kind == SaveKind::blocks;
  HandsOrder order{.targets = s.hands};
  if (catches && s.step == 3) {
    h.share = h.change = 0;
    if (save.wanted.reach <= 1 && save.wanted.depth == 1) order.fade = 0.15f;
  }
  h.share += h.change;
  const bool over = s.touched || (save.late_block && s.until < s.since);
  if ((h.share >= h.most || over) && (s.step > 2 || over || reacts)) {
    h.change = catches ? (save.clip == 1390 ? -0.2f : -0.51f) : reacts ? -0.3f : -0.15f;
    if (over || save.late_block) h.change = std::min(h.change, -0.3f);
    if (over) h.share += std::max(h.change, h.share * -0.5f);
    h.most = 0;
  }
  h.share = std::clamp(h.share, 0.0f, 1.0f);

  // Which hands go to the ball, and how far in a frame.
  const bool with_left = within(save.part, 12, 14), with_right = within(save.part, 16, 18), with_hand = with_left || with_right;
  const bool all = (catches && !one_of(save.clip, {1390, 1391, 1392})) || (save.kind == SaveKind::snaps_under && !one_of(save.clip, {1689, 1678, 1606}));
  const bool both = all || both_hands(save.clip);
  const float gap = all ? (catches ? 0.3f : 0.2f) : save.wanted.reach == 0 ? 0.2f : 0.18f;

  Vec3 goal = follow(h, s, goal_of(h, s, with_hand));
  if (save.clip == 1610) {
    Vec3 seen = turned(goal - s.place, -s.facing);
    seen.z = std::max(seen.z, 0.3f);
    goal = s.place + turned(seen, s.facing);
  }
  if (save.wanted.reach >= 4 && h.share > 0 && h.share < 0.9f) {
    const Vec3 back{s.place.x - goal.x, 0.0f, s.place.z - goal.z};
    goal = goal + scaled(math::unit(back), (0.9f - h.share) * kFromPlace);
  }
  std::array<float, 2> more{};
  const bool other_too = both && !h.as_in_clip;
  if (with_left || other_too) order.targets[kLeft] = drawn(s.hands[kLeft], goal, gap, s);
  if (with_right || other_too) order.targets[kRight] = drawn(s.hands[kRight], goal, gap, s);
  if (with_hand && !both) more[with_left ? kRight : kLeft] = -h.share;

  const bool soon = s.touch > 0 && save.to_touch <= 0.25f;
  if (((soon && math::length(order.targets[kLeft] - order.targets[kRight]) < 0.25f) || h.as_in_clip) && s.arms_way != SaveRecoil::Arms::draw_in && !hands_alone(save.clip)) {
    h.as_in_clip = true;
    const SaveClip* const row = save_clip(save.clip);
    const Vec3 apart = row != nullptr ? hands_apart(*row, s) : Vec3{};
    if (row != nullptr && with_hand && (math::length(apart) <= save.size * 0.8f || catches)) {
      Vec3& other = order.targets[with_left ? kRight : kLeft];
      other = order.targets[with_left ? kLeft : kRight] - apart;
      if (level(other, s.chest) > save.size * 0.85f || h.at_chest) {
        h.at_chest = true;
        const float chest = with_left ? 0.3f : 0.2f;   // not the same for both sides (kept as it is)
        other.x = other.x * (1.0f - chest) + s.chest.x * chest, other.z = other.z * (1.0f - chest) + s.chest.z * chest;
      }
    }
  }
  if (with_hand && h.share < 1.0f) {
    const size_t leading = with_left ? kLeft : kRight;
    if (save.size * 0.06f > math::length(s.hands[leading] - order.targets[leading])) more = {-0.3f, -0.3f};
  }
  order.leads = {h.share > 0, h.share > 0};
  for (size_t i = 0; i < 2; ++i) order.weights[i] = std::clamp(h.share + more[i], 0.0f, 1.0f);
  return order;
}

}  // namespace pes::match
