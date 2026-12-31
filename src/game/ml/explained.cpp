#include "ml/explained.h"

#include <algorithm>
#include <array>

#include "ml/messages.h"

namespace pes::ml {

uint32_t explanation_text(Explained what) {
  constexpr std::array<uint32_t, 11> kTexts{14745690, 14745689, 14876710, 14745680, 14745688, 14745687, 14745684, 14745691, 17694882, 14745706, 17891763};
  return kTexts[size_t(what)];
}

bool was_explained(const World& w, Explained what) { return w.explained >> uint32_t(what) & 1; }
void set_explained(World& w, Explained what) { w.explained |= 1u << uint32_t(what); }

std::optional<Explained> menu_explanation(const World& w) {
  if (w.job.dismissed && !was_explained(w, Explained::no_club)) return Explained::no_club;
  if (!was_explained(w, Explained::welcome)) return Explained::welcome;
  // A player who came by a transfer or a loan, not from the youth team.
  const bool signed_one = std::any_of(w.messages.begin(), w.messages.end(), [](const World::Message& m) { return m.id == msg::kPlayerJoined && m.w28 <= 1 && m.w2a != 3; });
  if (signed_one && !was_explained(w, Explained::signing)) return Explained::signing;
  return std::nullopt;
}

}  // namespace pes::ml
