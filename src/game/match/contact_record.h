// What a player keeps of all that touches him in a frame: the deepest thing on his trunk, then what his legs meet.
// Source: PES2021.exe 1.01.00, 0x1408C31C0 (trunk; its push is in body_push.h) and 0x1408C3D10 with 0x1408C3FA0 (legs).
// fidelity: exact for the choice (contact_check.py record). Not included: two chests or shoulders that touch (end of 0x1408C31C0).
#pragma once

#include "match/body_push.h"
#include "match/contact_memory.h"

namespace pes::match {

inline constexpr int32_t kTrunkPart = 7;

struct BodyTouch {
  int32_t other = kNoPlayer;
  int32_t own_part = kTrunkPart, other_part = kTrunkPart;  // of legs: 2 left shin, 3 left foot, 5 right shin, 6 right foot
  Overlap with;
  bool other_reaches = false, other_slides = false;  // Collider::reaches; he slides in
  bool both_plain = false;                           // neither of the two has the finer body
};

class ContactRecord {
 public:
  explicit ContactRecord(bool reaches) : reaches_(reaches) {}
  void on_trunk(const BodyTouch& touch);  // all of these before the legs, in any order
  void on_leg(const BodyTouch& touch);    // the last one nearly always stays, however deep
  const ContactMemory& met() const { return met_; }  // `other` is kNoPlayer if nothing counts

 private:
  void keep(const BodyTouch& touch, float depth);

  ContactMemory met_;
  bool reaches_, trunk_touched_ = false, by_slide_ = false;
  float least_ = 0.46f;
};

}  // namespace pes::match
