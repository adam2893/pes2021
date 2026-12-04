#include "ml/messages.h"

#include <algorithm>

namespace pes::ml {

void message_clear(World::Message& m) {
  m = World::Message{};
  m.id = 0xFF;
  m.a = m.b = m.c = 0xFFFF;  // SquadRef_Invalid: index 0xFFFF, id 0
  m.team = 0xFFFFFFFFu;
  m.w20 = 0xFFFF;
  m.w24 = 0xFFFFFFFFu;
  m.w2c = kDateInvalid;
  m.w30 = 0xFFFF;
  m.date = kDateInvalid;
}

void messages_keep_only(World& w, std::span<const uint32_t> keep) {
  for (World::Message& m : w.messages)
    if (std::find(keep.begin(), keep.end(), m.id) == keep.end()) message_clear(m);
}

}  // namespace pes::ml
