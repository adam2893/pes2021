#include "match/flick_order.h"

#include <cmath>

#include "match/pitch_math.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kDribbles = 4, kAcross = 5, kTraps = 7;
constexpr int32_t kWithBall = 3;   // MoveOrder::kind
}  // namespace

bool flick_order_ends(FlickOrder& order, const FlickMoment& now) {
  constexpr float kLost = 4.0f;    // square metres
  constexpr float kLasts = 0.6f;   // seconds, against another order
  if (now.kicks || now.tricks) return true;
  bool ends = false;
  if (order.since <= now.touched && now.touch_kind >= 9 && now.touch_kind <= 14) ends = now.touch_kind == 11 || now.touch_kind == 12 || now.squared_from_touch > kLost;
  if (!now.side_has_ball) return true;
  if (now.action == kTraps) return ends || (now.action_begins && !now.looks_for_trap);
  if (now.leaves_it) ends = true;
  if (now.kind == kWithBall) {
    if (now.asked != kAcross && now.goes) {
      if (now.frame - static_cast<int32_t>(now.rate * static_cast<float>(now.clip_frame) / 60.0f + 0.5f) > order.since) {   // given before the present clip
        if (now.touch_kind == kTraps && now.own_touch) return ends;
        if (now.asked == kDribbles) return true;
      }
      if (now.frame - order.since >= static_cast<int32_t>(now.rate * kLasts + 0.5f)) return true;
    }
  } else if (now.kind == 9 || now.kind == 10) {
    return true;
  }
  if (!now.by_table || now.table_since < order.since) return ends;
  if (now.table_holds) return true;
  if (!now.table_keeps_row) return ends || (now.across && now.clip_touch > 0);
  order.more_ways = true;
  return ends || (now.kind == kWithBall && now.asked != kAcross && now.goes);
}

void turn_flick(FlickOrder& order, float way, bool goes, bool traps) {
  constexpr float kOpposite = 150.0f, kSame = 30.0f;
  if (!order.slides) return;
  if (traps) order.slides = false;
  if (!goes) return;
  if (std::fabs(math::turn(order.way, way)) < kOpposite) order.way = way;
  else if (order.other_way >= 0.0f && std::fabs(math::turn(way, order.other_way)) < kSame) order.way = way;
  else order.other_way = way;
}

}  // namespace pes::match
