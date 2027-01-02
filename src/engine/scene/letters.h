// The letters a name on a shirt is printed with: where each stands on a kit's sheet, and what stands in for one the kit does not have (docs/formats/kit.md).
#pragma once
#include <cstdint>
#include <map>
#include <span>
#include <string_view>
#include <vector>

namespace pes::scene {

struct Letter {
  uint32_t code;          // its bytes in UTF-8 as one number
  bool second;            // on the sheet with accents, 1024 x 512; else on the one of 1024 x 256
  uint16_t x, y, wide;    // in points of that sheet
  static constexpr uint16_t high = 124;
};

class Letters {
 public:
  // `plain`: info_name_font.bin, for each letter its plain form (a and Á: A). `allowed`: UniNameFontPermissions.bin, which accents a team's sheets have.
  Letters(std::span<const uint8_t> plain, std::span<const uint8_t> allowed);
  // The letters of a name as team `team` prints it. `accents`: the kit has the second sheet. What cannot be printed is left out.
  std::vector<const Letter*> of(std::string_view name, uint32_t team, bool accents) const;

 private:
  std::map<uint32_t, uint32_t> plain_;  // up to four letters in one number, the first in the highest byte
  std::map<uint32_t, std::vector<uint32_t>> allowed_;
};

}  // namespace pes::scene
