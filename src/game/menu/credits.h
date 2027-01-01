// The blocks of "Credits" in the original's order. The words are the game's own, in a text file for these alone; here are only their numbers.
// Evidence: FINDINGS 2027-01-01 (credits), the table made by 0x140B291C0.
#pragma once
#include <cstdint>

namespace pes::menu {

struct CreditBlock {
  int16_t text;          // place in the group of texts below, or one of the two logos
  uint8_t blank_after;   // empty lines under it
};
inline constexpr uint32_t kCreditTexts = 1000u << 16;
inline constexpr int16_t kStudioLogo = -1, kProductionLogo = -2;
inline constexpr CreditBlock kCredits[] = {
    {0, 1}, {1, 1}, {2, 1}, {80, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}, {92, 1}, {7, 1}, {8, 1}, {9, 1}, {10, 1}, {11, 1}, {102, 1}, {12, 1}, {13, 1},
    {14, 1}, {15, 2}, {17, 1}, {18, 1}, {98, 1}, {19, 1}, {78, 1}, {20, 1}, {21, 1}, {22, 1}, {23, 1}, {24, 0}, {26, 0}, {27, 2}, {28, 1}, {30, 2},
    {103, 1}, {kStudioLogo, 0}, {83, 1}, {101, 1}, {32, 0}, {96, 1}, {33, 0}, {76, 1}, {34, 1}, {35, 1}, {104, 1}, {36, 2}, {105, 2}, {60, 1},
    {61, 1}, {62, 2}, {84, 1}, {85, 1}, {87, 1}, {88, 1}, {65, 1}, {106, 1}, {107, 1}, {95, 1}, {108, 1}, {94, 2}, {59, 4}, {69, 1}, {70, 1}, {71, 1},
    {72, 25}, {73, 0}, {kProductionLogo, 0}, {74, 0}, {75, 0},
};

// How they roll, in pixels of the original's stage at each of its sixty pictures a second (0x140B28950, 0x140B2ADE0, 0x140B2B540).
inline constexpr int kCreditStep = 3, kCreditHurry = 8;          // more while the button to confirm is held
inline constexpr int kCreditLogo = 384;                          // the height a logo takes
inline constexpr int kCreditEnd = 220;                           // below the middle: where the last block stops
inline constexpr uint32_t kCreditStays = 240, kCreditWaits = 192;   // pictures: after that, before the page goes; before the first step

}  // namespace pes::menu
