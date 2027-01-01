#include "match/body_lift.h"

#include <algorithm>

namespace pes::match {

BodyLift BodyLift::begin(const LiftOrder& order) {
  BodyLift lift{.height = order.height, .from = order.from, .until = order.until, .top = order.top, .curved = order.curved, .frame = 1};
  if (order.top > order.from) lift.up = order.height / static_cast<float>(order.top - order.from);
  if (order.until > order.top) lift.down = order.height / static_cast<float>(order.until - order.top + 1);
  return lift;
}

float BodyLift::next(float height_now) {
  const int32_t now = frame++;
  if (now == 0 || now >= until) {
    *this = {};
    return 0;
  }
  if (now < from) return height_now;
  if (!curved) return now < top ? height_now + up : height_now - down;
  const float share = now < top ? 1.0f - static_cast<float>(now - from) / static_cast<float>(std::max(1, top - from)) : static_cast<float>(now - top) / static_cast<float>(std::max(1, until - top));
  return (1.0f - share * share) * height;
}

}  // namespace pes::match
