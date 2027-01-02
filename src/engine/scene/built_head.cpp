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

// Red, green and blue from the lowest byte up, as the table at 0x1435175AC has them: what is laid over, the hair's own colour, and what it is multiplied with.
struct Dye { uint32_t screen, colour, multiply; };
constexpr std::array<Dye, 8> kDyes{{{0x585860, 0x040c10, 0x60686c}, {0x3e4a58, 0x0c1420, 0x54606c}, {0x2f4b6d, 0x080c10, 0x547084}, {0x244480, 0x101408, 0x489094},
                                    {0x465c7d, 0x101717, 0x869ba5}, {0x30445c, 0x3c5458, 0xa8acb8}, {0x001930, 0x608090, 0xe6ebec}, {0x446474, 0x000000, 0xe0ecf8}}};

fmdl::Float4 shares(uint32_t rgb) { return {float(rgb & 255) / 255, float(rgb >> 8 & 255) / 255, float(rgb >> 16 & 255) / 255, 0}; }
fmdl::Float4 never_black(fmdl::Float4 c) {  // the darkest the original takes is 4 of 255
  for (size_t i = 0; i < 3; ++i) c[i] = c[i] * (251.0f / 255) + 4.0f / 255;
  return c;
}

}  // namespace

HairColours hair_colours(AppearanceRow row) {
  constexpr std::array<uint32_t, 8> kBands{0xffffff, 0x282828, 0x2521aa, 0xff4e00, 0x00d4ff, 0x315f2a, 0x8b46d3, 0xd2bb5d};  // 0x1435181D8
  const auto six = [&](int at) { return (row[10] >> at & 63) * 4; };
  HairColours out{shares(six(14) | six(20) << 8 | six(26) << 16), {}, {}, never_black(shares(kBands[row[12] >> 9 & 7]))};
  if (const uint32_t dye = row[13] >> 12 & 15; dye >= 1 && dye <= kDyes.size()) {
    const Dye& d = kDyes[dye - 1];
    out.colour = shares(d.colour), out.screen = shares(d.screen), out.multiply = shares(d.multiply);
  }
  out.colour = never_black(out.colour);
  return out;
}

int eye_colour(AppearanceRow row) { const uint32_t c = row[13] & 15; return c <= 10 ? int(c) : 0; }

Hair hair_of(AppearanceRow row) {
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
