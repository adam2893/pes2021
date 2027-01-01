// Which command of a match each of the eight buttons of a controller gives: two sets of the original and one the user makes. No drawing, no files.
// Evidence: FINDINGS 2027-01-01 (command configuration).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace pes::menu {

// The places of a set, in the original's order. The names are those of its own pictures.
enum class PadButton : uint8_t { x, a, b, y, left_trigger, right_trigger, left_shoulder, right_shoulder, kCount };
inline constexpr size_t kPadButtons = size_t(PadButton::kCount);

// The commands by number. With the ball: through ball, shot, lofted pass, low pass, manual controls, cursor change, special controls, dash. Without it:
// goalkeeper, pressure by the team mates, sliding tackle, pressure, cursor change, special controls, dash, nothing.
struct PadCommands {
  std::array<uint8_t, kPadButtons> attack{1, 3, 2, 0, 4, 6, 5, 7}, defence{1, 3, 2, 0, 7, 5, 4, 6};
  bool operator==(const PadCommands&) const = default;
  bool valid() const;   // each command once in both

  // Two buttons exchange their commands. Where one of them is a command of the triggers and shoulder buttons, the other half of the set goes with it.
  void exchange(bool defending, PadButton one, PadButton other);
  bool shared(PadButton b) const { return attack[size_t(b)] >= 5 && attack[size_t(b)] < 8; }   // the same command with and without the ball: it is named once
};
enum class PadSet : uint8_t { standard, alternate, custom, kCount };
const PadCommands& pad_set(PadSet set, const PadCommands& custom);

uint32_t pad_command_text(bool defending, uint8_t command);   // number of the text
uint32_t pad_button_text(PadButton b);                        // of the button's picture
std::span<const PadButton, kPadButtons> pad_list_order();     // in the list where the user makes a set
std::span<const PadButton, kPadButtons> pad_picture_order();  // round the picture of the controller

}  // namespace pes::menu
