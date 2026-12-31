#include "match/contact_record.h"

namespace pes::match {
namespace {

constexpr float kInTrunk = 0.23f;  // metres: a trunk is this much wider than the body in it; added once for each side that is no trunk
constexpr float kDeep = 0.46f, kBarely = 0.01f, kBarelyPlain = 0.1f, kNever = 1000.0f;

int32_t shin_of(int32_t part) { return part == 3 ? 2 : part == 6 ? 5 : part; }

}  // namespace

void ContactRecord::keep(const BodyTouch& touch, float depth) {
  met_.other = touch.other, met_.depth = depth, met_.place = touch.with.place, met_.away = touch.with.away;
  by_slide_ = touch.other_slides;
}

void ContactRecord::on_trunk(const BodyTouch& touch) {
  const bool limb = touch.other_part != kTrunkPart;
  const float depth = touch.with.depth + (limb ? kInTrunk : 0.0f);
  if (touch.with.depth >= (limb ? kInTrunk : kDeep)) trunk_touched_ = true;
  if (!(depth > met_.depth) || (limb && !(touch.with.depth >= kInTrunk))) return;
  keep(touch, depth);
  met_.part = kTrunkPart, met_.other_part = touch.other_part;
}

void ContactRecord::on_leg(const BodyTouch& touch) {
  const bool trunk = touch.other_part == kTrunkPart;
  float least = least_;
  if (met_.other != kNoPlayer && by_slide_) {
    if (!touch.other_reaches && met_.depth > kDeep) least = kNever;
  } else if (touch.other_reaches) {
    least = kDeep;
  } else if (trunk_touched_) {
    least = kNever;
  }
  const float room = (trunk ? kInTrunk : 0.0f) + (touch.other_reaches || reaches_ ? 0.0f : touch.both_plain ? kBarelyPlain : kBarely);
  if (!(touch.with.depth > room)) return;
  met_.legs |= 1 | (touch.own_part == 2 ? 2 : touch.own_part == 5 ? 4 : 0);
  const float depth = touch.with.depth + kInTrunk + (trunk ? 0.0f : kInTrunk);
  if (!(depth > least)) return;
  keep(touch, depth);
  met_.part = shin_of(touch.own_part), met_.other_part = shin_of(touch.other_part);
  least_ = touch.with.depth;  // as the original has it: without what was added
}

}  // namespace pes::match
