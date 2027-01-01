#include "menu/pad_commands.h"

#include <utility>

namespace pes::menu {
namespace {

using B = PadButton;
constexpr PadCommands kStandard, kAlternate{{2, 3, 1, 0, 4, 7, 5, 6}, {2, 3, 1, 0, 7, 6, 4, 5}};   // 0x14297A818, 0x14297A830
constexpr uint32_t kAttack[]{327705, 327704, 2359442, 2359443, 327739, 327688, 327710, 327689};    // 0x142673F08
constexpr uint32_t kDefence[]{327709, 327708, 327706, 3670036, 327688, 327710, 327689, 7078052};   // 0x142673F30
constexpr uint32_t kPictures[]{6750215, 6750216, 6750214, 6750213, 6750219, 6750220, 6750217, 6750218};
constexpr std::array<B, kPadButtons> kList{B::right_trigger, B::y, B::right_shoulder, B::x, B::left_trigger, B::b, B::left_shoulder, B::a};      // 0x142673B80
constexpr std::array<B, kPadButtons> kRound{B::right_trigger, B::right_shoulder, B::left_trigger, B::left_shoulder, B::x, B::y, B::b, B::a};   // 0x142674270

}  // namespace

bool PadCommands::valid() const {
  for (const auto& half : {attack, defence}) {
    unsigned seen = 0;
    for (const uint8_t c : half) seen |= c < kPadButtons ? 1u << c : 0u;
    if (seen != (1u << kPadButtons) - 1) return false;
  }
  return true;
}

// 0x140AC25D0: the last four commands of either half take the other half with them.
void PadCommands::exchange(bool defending, PadButton one, PadButton other) {
  auto &taken = defending ? defence : attack, &along = defending ? attack : defence;
  uint8_t &a = taken[size_t(one)], &b = taken[size_t(other)];
  std::swap(a, b);
  if (a >= 4 || b >= 4) std::swap(along[size_t(one)], along[size_t(other)]);
}

const PadCommands& pad_set(PadSet set, const PadCommands& custom) { return set == PadSet::custom ? custom : set == PadSet::alternate ? kAlternate : kStandard; }
uint32_t pad_command_text(bool defending, uint8_t command) { return (defending ? kDefence : kAttack)[command]; }
uint32_t pad_button_text(PadButton b) { return kPictures[size_t(b)]; }
std::span<const PadButton, kPadButtons> pad_list_order() { return kList; }
std::span<const PadButton, kPadButtons> pad_picture_order() { return kRound; }

}  // namespace pes::menu
