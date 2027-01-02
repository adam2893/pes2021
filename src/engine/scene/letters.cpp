#include "scene/letters.h"

#include <algorithm>
#include <cstring>

namespace pes::scene {
namespace {

// From the original's program (0x142A96CE0), in its order.
constexpr Letter kLetters[] = {
    {0x41, false, 8, 2, 72}, {0x42, false, 94, 2, 60}, {0x43, false, 168, 2, 64}, {0x44, false, 248, 2, 64}, {0x45, false, 324, 2, 60},
    {0x46, false, 388, 2, 60}, {0x47, false, 456, 2, 64}, {0x48, false, 532, 2, 64}, {0x49, false, 600, 2, 40}, {0x4a, false, 648, 2, 52},
    {0x4b, false, 710, 2, 64}, {0x4c, false, 784, 2, 56}, {0x4d, false, 850, 2, 84}, {0x4e, false, 940, 2, 72}, {0x4f, false, 8, 130, 72},
    {0x50, false, 94, 130, 60}, {0x51, false, 168, 130, 72}, {0x52, false, 256, 130, 64}, {0x53, false, 334, 130, 60}, {0x54, false, 408, 130, 64},
    {0x55, false, 484, 130, 64}, {0x56, false, 560, 130, 72}, {0x57, false, 640, 130, 96}, {0x58, false, 744, 130, 64}, {0x59, false, 824, 130, 64},
    {0x5a, false, 904, 130, 64}, {0x20, false, 1012, 130, 12}, {0x5f, false, 0, 0, 4}, {0x2e, false, 980, 130, 28}, {0x27, true, 8, 2, 36},
    {0x2d, true, 52, 2, 48}, {0xc380, true, 108, 2, 72}, {0xc381, true, 188, 2, 72}, {0xc382, true, 268, 2, 72}, {0xc383, true, 348, 2, 72},
    {0xc384, true, 428, 2, 72}, {0xc385, true, 508, 2, 72}, {0xc482, true, 588, 2, 72}, {0xc386, true, 668, 2, 104}, {0xc387, true, 780, 2, 64},
    {0xc486, true, 852, 2, 64}, {0xc48c, true, 924, 2, 64}, {0xc390, true, 8, 130, 72}, {0xc490, true, 88, 130, 72}, {0xc388, true, 168, 130, 64},
    {0xc389, true, 240, 130, 64}, {0xc38a, true, 312, 130, 64}, {0xc38b, true, 384, 130, 64}, {0xc498, true, 456, 130, 64}, {0xc68f, true, 528, 130, 64},
    {0xc49e, true, 600, 130, 64}, {0xc38c, true, 672, 130, 48}, {0xc38d, true, 728, 130, 48}, {0xc38e, true, 784, 130, 48}, {0xc38f, true, 840, 130, 48},
    {0xc4b0, true, 896, 130, 40}, {0xc581, true, 944, 130, 64}, {0xc391, true, 8, 258, 72}, {0xc392, true, 88, 258, 72}, {0xc393, true, 168, 258, 72},
    {0xc394, true, 248, 258, 72}, {0xc395, true, 328, 258, 72}, {0xc396, true, 408, 258, 72}, {0xc398, true, 488, 258, 80}, {0xc598, true, 576, 258, 64},
    {0xc59e, true, 648, 258, 58}, {0xc5a0, true, 714, 258, 58}, {0xc39f, true, 780, 258, 60}, {0xc5a2, true, 848, 258, 64}, {0xc39e, true, 920, 258, 64},
    {0xc399, true, 8, 386, 66}, {0xc39a, true, 82, 386, 66}, {0xc39b, true, 156, 386, 66}, {0xc39c, true, 230, 386, 66}, {0xc39d, true, 304, 386, 64},
    {0xc5bb, true, 376, 386, 64}, {0xc5bd, true, 448, 386, 64}, {0xc484, true, 520, 386, 72}};

const Letter* letter(uint32_t code) {
  for (const Letter& l : kLetters) if (l.code == code) return &l;
  return nullptr;
}

std::vector<uint32_t> codes_of(std::string_view text) {
  std::vector<uint32_t> out;
  for (size_t i = 0; i < text.size();) {
    const auto byte = [&](size_t k) { return uint32_t(uint8_t(text[k])); };
    const size_t length = byte(i) < 0x80 ? 1 : byte(i) >= 0xe0 ? 3 : 2;
    uint32_t code = 0;
    for (size_t k = 0; k < length && i + k < text.size(); ++k) code = code << 8 | byte(i + k);
    out.push_back(code);
    i += length;
  }
  return out;
}

uint32_t word(std::span<const uint8_t> bytes, size_t at) { uint32_t w; std::memcpy(&w, &bytes[at], 4); return w; }

}  // namespace

Letters::Letters(std::span<const uint8_t> plain, std::span<const uint8_t> allowed) {
  for (size_t at = 0; at + 12 <= plain.size(); at += 12) plain_[word(plain, at)] = word(plain, at + 8);  // between them: the large letter
  // A key, how many letters, the letters. The key has the team from bit 14 on; below, always 265 in the game's file.
  for (size_t at = 0; at + 8 <= allowed.size();) {
    const uint32_t key = word(allowed, at), count = word(allowed, at + 4);
    at += 8;
    if (count > (allowed.size() - at) / 4) break;
    auto& letters = allowed_[key >> 14];
    for (uint32_t k = 0; k < count; ++k, at += 4) letters.push_back(word(allowed, at));
  }
}

std::vector<const Letter*> Letters::of(std::string_view name, uint32_t team, bool accents) const {
  const auto mine = allowed_.find(team);
  std::vector<const Letter*> out;
  for (const uint32_t code : codes_of(name)) {
    const bool kept = accents && mine != allowed_.end() && std::ranges::find(mine->second, code) != mine->second.end();
    const auto plain = plain_.find(code);
    const uint32_t codes = kept ? code : plain != plain_.end() ? plain->second : 0;
    if (kept) { if (const Letter* l = letter(codes)) out.push_back(l); continue; }
    for (int shift = 24; shift >= 0; shift -= 8)
      if (const uint32_t one = codes >> shift & 255) if (const Letter* l = letter(one)) out.push_back(l);
  }
  return out;
}

}  // namespace pes::scene
