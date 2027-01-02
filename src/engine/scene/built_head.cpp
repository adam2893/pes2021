#include "scene/built_head.h"

#include <array>

namespace pes::scene {
namespace {

// The names in the program's tables, 0x143518020 to 0x143518190; the first of each is empty and means that there is none.
constexpr std::array kKinds{"", "nr", "sg", "mh", "af", "dd", "cr", "sp"}, kWaves{"", "st1", "st2", "wa1", "wa2", "wa3", "cl1", "cl2"};
constexpr std::array kLengths{"", "sh", "vs", "st", "md", "lg"};
constexpr std::array kFalls{"", "up", "dw", "bk"}, kLines{"", "O", "V", "M"}, kWidths{"", "NW", "NM", "WD"};
constexpr std::array kAmounts{"", "00", "91", "73", "55", "37", "19"}, kScalps{"", "pt10", "pt05", "pt01", "pt91", "pt92", "pt93"};
constexpr std::array kStrands{"", "sb0", "sb1", "sb2", "sb3"};
constexpr uint32_t kShaved = 1, kVeryShort = 2, kMedium = 4, kLong = 5, kOwnShape = 7;

template <size_t N>
std::string name(const std::array<const char*, N>& table, uint32_t n) { return n < N ? table[n] : ""; }

// The pieces with "_" between them; empty when one is missing.
template <class... Pieces>
std::string joined(const std::string& first, const Pieces&... more) {
  if (first.empty() || (more.empty() || ...)) return {};
  return (first + ... + ("_" + more));
}

}  // namespace

Hair hair_of(std::span<const uint32_t, 14> row) {
  const Hair usual{"vs_nr_up_00_NM", "S_st1_O_NM_pt10", "st1_sb3", "st1"};  // 0x141AD9B20
  const uint32_t kind = row[11] & 15, length = row[12] & 7;
  uint32_t scalp = row[11] >> 4 & 15, wave = row[12] >> 3 & 7, strands = row[13] >> 22 & 7;
  if (kind == kOwnShape) {
    const uint32_t number = row[13] >> 4 & 255;
    if (number == 0) return usual;
    const std::string digits = std::to_string(number), own = name(kKinds, kind) + "_ty" + std::string(3 - digits.size(), '0') + digits;
    return {own, "S_" + own, own, own};
  }
  if (length == kShaved || length == kVeryShort) strands = 4;
  else if (strands >= 1 && strands <= 3) scalp = 1;
  const bool own_strands = kind >= 4 && kind <= 6, one_amount = kind >= 3 && kind <= 6;
  if (own_strands && length != kShaved) wave = kind == 6 ? 7 : 6;
  const std::string width = name(kWidths, row[13] >> 28 & 3), curls = name(kWaves, wave), line = name(kLines, row[13] >> 25 & 7), cut = name(kScalps, scalp);
  Hair out{.wave = curls};
  if (length == kShaved) {
    out.model = joined(name(kLengths, length), width);
    out.scalp = joined("S", name(kLengths, length), curls, line, width, cut);
    return out.model.empty() || out.scalp.empty() ? usual : out;
  }
  const std::string shape = joined(name(kLengths, length), name(kKinds, kind), name(kFalls, row[13] >> 16 & 7));
  out.model = one_amount ? joined(shape, width) : joined(shape, name(kAmounts, row[13] >> 19 & 7), width);
  out.scalp = joined("S", curls, line, width, cut);
  out.strands = joined(own_strands ? name(kKinds, kind) : curls, name(kStrands, strands));
  if (out.model.empty() || out.scalp.empty() || out.strands.empty()) return usual;
  if ((length == kMedium || length == kLong) && row[12] >> 8 & 1) out.model += "_acc";  // with a band
  return out;
}

}  // namespace pes::scene
