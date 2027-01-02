// Who plays for which side: the page before a match with its eight controllers, home, middle and away. No drawing, no input device.
// Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

#include "menu/system_settings.h"

namespace pes::menu {

class SideChoice {
 public:
  enum class Place : uint8_t { home, middle, away };   // in the middle: does not play
  static constexpr size_t kPads = 8;                   // the first is the main one, which opened the page and always plays
  struct Pad {
    bool connected = false;
    Place place = Place::middle;
    bool coach = false;                                // does not control the players but the game plan
    uint8_t user = 0;                                  // the personal preset
  };
  explicit SideChoice(uint8_t user);
  SideChoice(uint8_t user, Place manager);             // of a career: the main one stays on his team's side

  const Pad& pad(size_t i) const { return pads_[i]; }
  void connect(size_t i, bool is);                     // a new one waits in the middle
  Place beside(size_t i, int by) const;                // where it would go to the left (-1) or right (1); its own place at an end
  bool move(size_t i, int by);
  bool coach(size_t i);                                // on and off
  void user(size_t i, int by);                         // the next or the one before; round

 private:
  bool coached(Place side) const;
  bool stays_ = false;
  std::array<Pad, kPads> pads_{};
};

}  // namespace pes::menu
