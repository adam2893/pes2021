#include "match/save_recoil.h"

#include <algorithm>
#include <cmath>

#include "match/player_move_rules.h"

namespace pes::match {
namespace {

using Arms = SaveRecoil::Arms;
using Side = SaveRecoil::Side;
using Leans = SaveRecoil::Leans;

constexpr int32_t kLeftHand = 14, kRightHand = 18;
constexpr float kLow = 0.25f;         // metres: head or belly this near the ground
constexpr float kSoon = 6.0f;         // frames before the touch
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
bool hand(int32_t part) { return part == kLeftHand || part == kRightHand; }

}  // namespace

void move_trunk(SaveRecoil& r, const RecoilSituation& s, MatchRandom& random) {
  if (r.trunk_change < 0) return;   // it is on its way back
  if (r.trunk_change > 0 && (s.to_post < (s.wanted.reach >= 3 ? 0.8f : 0.4f) || s.behind_line || s.belly.y < kLow || s.head.y < kLow)) {
    r.trunk_change = -0.2f;
    return;
  }
  const auto leans = [&](float change, Leans how = Leans::far) { r.trunk_change = change, r.leans = how; };
  if (s.passes_him && r.trunk_change < 0.1f) {
    const bool turns = random.below(3) != 0 && s.clip != 1558 && !within(s.clip, 1565, 1567);
    leans(0.1f, s.clip == 1685 ? Leans::less : turns ? Leans::turning : Leans::far);
  }
  if (s.since_touch < 2) {
    if ((s.late_block || s.kind == SaveKind::blocks) && (within(s.touched, 7, 11) || s.touched == 15)) leans(0.2f);
    if (s.kind == SaveKind::deflects && hand(s.part) && s.touched == s.part) leans(0.1f);
  }
  const bool soon = s.to_touch > 0 && s.to_touch < 1.0f / s.rate * kSoon;
  if (one_of(s.clip, {1356, 1357, 1364, 1365, 1402, 1410, 1411}) && r.trunk_change <= 0 && (s.higher > 0.05f || s.ball_height > 2 * s.size) && soon) leans(0.2f);
  if (!s.late_block || r.trunk_change > 0 || s.clip == 1458) return;
  if (s.clip != 1526 && s.clip != 1611 && !(s.wanted.reach <= 1 && s.wanted.depth <= 1 && within(s.wanted.height, 4, 8))) return;
  if (s.meets.z < (s.clip == 1526 ? 0.6f : s.clip == 1611 ? 0.3f : 0.0f) && soon) leans(std::clamp(1.0f / (s.rate * s.to_touch), 0.1f, 0.2f), s.wanted.reach != 0 ? Leans::less : Leans::far);
}

void move_arms(SaveRecoil& r, const RecoilSituation& s, MatchRandom& random) {
  const bool with_hands = s.kind == SaveKind::deflects || s.kind == SaveKind::scoops_out;
  if (r.side < Side::left && r.arms_way != Arms::give_way && with_hands) {
    float left = s.planned - 2.0f / s.rate;
    if (r.side == Side::undecided) {
      r.side = Side::none;
      const int32_t chance = random.below(100) % 3;
      if ((chance == 1 && s.kind == SaveKind::deflects) || s.kind == SaveKind::scoops_out || s.manner == 5 || s.wanted.reach == 0) r.arms_way = Arms::give_way;
      else if (chance == 0 && s.clip != 1468 && s.clip != 1487 && !s.late_block) r.arms_way = Arms::draw_in, left = std::min(0.15f, left * 0.7f);
    }
    if (left >= 0.1f && left <= 0.11f && r.arms_way != Arms::give_way && s.wanted.reach != 0) r.arms_way = Arms::stretch;
    const SaveClip* const row = save_clip(s.clip);
    if (row != nullptr && row->group == 24 && s.ball_goes_along) r.arms_way = Arms::stretch;
    if ((r.arms_way == Arms::draw_in || r.arms_way == Arms::stretch) && hand(s.part)) {
      r.side = s.part == kLeftHand ? Side::left : Side::right;
      r.arms_most = 1.0f, r.arms_change = 2.0f / (s.rate * left) + 0.01f;
    }
  }
  if (r.arms_way == Arms::stretch && r.arms_change <= 0 && r.arms == 0) r.arms_way = Arms::give_way;

  if (s.since_touch != 0 || !hand(s.part) || !within(s.touched, s.part - 1, s.part) || !(with_hands || s.clip == 1569) || one_of(s.clip, {1476, 1495, 1502, 1509})) return;
  if (s.wanted.reach == 0 && (s.wanted.height < 8 || s.wanted.depth >= 2)) return;
  const float hard = std::clamp(s.ball_kmh - 20.0f, 0.0f, 50.0f) * 0.02f;
  r.arms_change = std::clamp(hard * 0.5f, 0.2f, 0.5f), r.arms_most = hard;
  const bool left_hand = s.part == kLeftHand;
  if (s.off_palm.z < 0 && (left_hand ? s.off_palm.x : -s.off_palm.x) > -0.10868593f) r.arms_change = 0.8f, r.arms_most = 1.0f;   // it is past the hand, or would go past inside
  r.side = left_hand ? Side::left : Side::right, r.arms_way = Arms::give_way;
}

void trunk_comes_back(SaveRecoil& r, const RecoilSituation& s, int32_t left, bool ends) {
  const float least = r.trunk_change >= 0.2f ? 0.14f : 0.07f;
  if (r.trunk_change > 0 && (s.to_post < 0.3f || s.head.y < kLow || s.belly.y < kLow)) r.trunk_change = -r.trunk_change;
  float back = r.trunk;
  if (left > 0) back = back / static_cast<float>(left) * 2.0f;
  if (s.head.y < 0.7f && s.belly.y < 0.4f) back += back;
  if (back >= least || ends) r.trunk_change = -back;
}

void next_bends(SaveRecoil& r, int32_t clip, bool mirrored, anim::Bends& bends) {
  r.trunk = std::clamp(r.trunk + r.trunk_change, 0.0f, 1.0f);
  if (r.trunk > 0) {
    if (clip != 1357) bends.hips_back = r.trunk * 5.0f;
    const float share = r.trunk >= 1.0f ? 1.0f : std::max(0.0f, (r.trunk - 0.1f) / 0.9f);
    bends.belly_back = bends.chest_back = share * (r.leans == Leans::far ? 15.0f : 10.0f);
    if (r.leans == Leans::turning) bends.turned = share * (mirrored ? -8.0f : 8.0f);
  } else {
    bends = {.arms = bends.arms};
  }
  r.arms = std::clamp(r.arms + r.arms_change, 0.0f, 1.0f);
  if (r.arms <= 0) {
    r.arms_change = 0;
    if (r.arms_way != Arms::nothing) r.arms_way = Arms::give_way;
    bends.arms = {};
    return;
  }
  if (r.arms >= r.arms_most) r.arms_change = r.arms_way == Arms::draw_in || r.arms_way == Arms::stretch ? -r.arms_change : -0.1f;
  anim::Bends::Arm &at_ball = bends.arms[r.side == Side::left ? 0 : 1], &other = bends.arms[r.side == Side::left ? 1 : 0];
  switch (r.arms_way) {
    case Arms::draw_in: at_ball.ahead = r.arms * 20.0f, at_ball.closed = r.arms * 45.0f, at_ball.hand.up = r.arms * -60.0f; break;
    case Arms::stretch: at_ball.ahead = r.arms * -20.0f, at_ball.closed = r.arms * -10.0f, at_ball.hand.up = r.arms * 30.0f; break;
    default:
      at_ball.ahead = r.arms * -20.0f * (clip == 1473 ? 2.0f : clip == 1500 || clip == 1501 ? 1.5f : 1.0f), at_ball.closed = r.arms * -20.0f;
      at_ball.hand.up = r.arms * 45.0f * (clip == 1473 ? 1.8f : clip == 1501 ? 1.5f : 1.0f);
      return;
  }
  at_ball.up = 10.0f;
  other.ahead = at_ball.ahead * 0.5f, other.up = 5.0f, other.closed = at_ball.closed * 0.5f, other.hand.up = at_ball.hand.up * 0.5f;
}

}  // namespace pes::match
