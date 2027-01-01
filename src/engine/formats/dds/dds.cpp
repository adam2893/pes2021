#include "formats/dds/dds.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "formats/afp/afp.h"

namespace pes::dds {
namespace {

struct Mode { int subsets, partition_bits, rotation_bits, selector_bits, colour_bits, alpha_bits, endpoint_p, shared_p, index_bits, index_bits2; };
constexpr std::array<Mode, 8> kModes{{{3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0}, {2, 6, 0, 0, 7, 0, 1, 0, 2, 0},
                                      {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2}, {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0}}};

// Which part of the block a pixel belongs to: one bit for each pixel with two parts, two bits with three.
constexpr std::array<uint16_t, 64> kTwo{
    0xCCCC, 0x8888, 0xEEEE, 0xECC8, 0xC880, 0xFEEC, 0xFEC8, 0xEC80, 0xC800, 0xFFEC, 0xFE80, 0xE800, 0xFFE8, 0xFF00, 0xFFF0, 0xF000, 0xF710, 0x008E, 0x7100, 0x08CE, 0x008C, 0x7310,
    0x3100, 0x8CCE, 0x088C, 0x3110, 0x6666, 0x366C, 0x17E8, 0x0FF0, 0x718E, 0x399C, 0xAAAA, 0xF0F0, 0x5A5A, 0x33CC, 0x3C3C, 0x55AA, 0x9696, 0xA55A, 0x73CE, 0x13C8, 0x324C, 0x3BDC,
    0x6996, 0xC33C, 0x9966, 0x0660, 0x0272, 0x04E4, 0x4E40, 0x2720, 0xC936, 0x936C, 0x39C6, 0x639C, 0x9336, 0x9CC6, 0x817E, 0xE718, 0xCCF0, 0x0FCC, 0x7744, 0xEE22};
constexpr std::array<uint32_t, 64> kThree{
    0xAA685050, 0x6A5A5040, 0x5A5A4200, 0x5450A0A8, 0xA5A50000, 0xA0A05050, 0x5555A0A0, 0x5A5A5050, 0xAA550000, 0xAA555500, 0xAAAA5500, 0x90909090, 0x94949494, 0xA4A4A4A4, 0xA9A59450,
    0x2A0A4250, 0xA5945040, 0x0A425054, 0xA5A5A500, 0x55A0A0A0, 0xA8A85454, 0x6A6A4040, 0xA4A45000, 0x1A1A0500, 0x0050A4A4, 0xAAA59090, 0x14696914, 0x69691400, 0xA08585A0, 0xAA821414,
    0x50A4A450, 0x6A5A0200, 0xA9A58000, 0x5090A0A8, 0xA8A09050, 0x24242424, 0x00AA5500, 0x24924924, 0x24499224, 0x50A50A50, 0x500AA550, 0xAAAA4444, 0x66660000, 0xA5A0A5A0, 0x50A050A0,
    0x69286928, 0x44AAAA44, 0x66666600, 0xAA444444, 0x54A854A8, 0x95809580, 0x96969600, 0xA85454A8, 0x80959580, 0xAA141414, 0x96960000, 0xAAAA1414, 0xA05050A0, 0xA0A5A5A0, 0x96000000,
    0x40804080, 0xA9A8A9A8, 0xAAAAAA44, 0x2A4A5254};
// The pixel of each further part whose index has one bit less.
constexpr std::array<uint8_t, 64> kAnchorTwo{15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2,
                                             15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6, 6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15};
constexpr std::array<uint8_t, 64> kAnchorThreeA{3, 3, 15, 15, 8, 3, 15, 15, 8, 8, 6, 6, 6, 5, 3, 3, 3, 3, 8, 15, 3, 3, 6, 10, 5, 8, 8, 6, 8, 5, 15, 15,
                                                8, 15, 3, 5, 6, 10, 8, 15, 15, 3, 15, 5, 15, 15, 15, 15, 3, 15, 5, 5, 5, 8, 5, 10, 5, 10, 8, 13, 15, 12, 3, 3};
constexpr std::array<uint8_t, 64> kAnchorThreeB{15, 8, 8, 3, 15, 15, 3, 8, 15, 15, 15, 15, 15, 15, 15, 8, 15, 8, 15, 3, 15, 8, 15, 8, 3, 15, 6, 10, 15, 15, 10, 8,
                                                15, 3, 15, 10, 10, 8, 9, 10, 6, 15, 8, 15, 3, 6, 6, 8, 15, 3, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3, 15, 15, 8};

int weight(int bits, int index) {
  static constexpr int kW2[4]{0, 21, 43, 64}, kW3[8]{0, 9, 18, 27, 37, 46, 55, 64}, kW4[16]{0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
  return bits == 2 ? kW2[index] : bits == 3 ? kW3[index] : kW4[index];
}

class Bits {
 public:
  explicit Bits(const uint8_t* p) : p_(p) {}
  int take(int n) {
    int v = 0;
    for (int i = 0; i < n; ++i, ++at_) v |= (p_[at_ >> 3] >> (at_ & 7) & 1) << i;
    return v;
  }

 private:
  const uint8_t* p_;
  int at_ = 0;
};

uint32_t word(std::span<const uint8_t> d, size_t at) { return uint32_t(d[at]) | uint32_t(d[at + 1]) << 8 | uint32_t(d[at + 2]) << 16 | uint32_t(d[at + 3]) << 24; }

}  // namespace

void decode_bc7(const uint8_t block[16], uint8_t rgba[64]) {
  Bits in(block);
  int number = 0;
  while (number < 8 && !in.take(1)) ++number;
  if (number == 8) { std::memset(rgba, 0, 64); return; }
  const Mode& m = kModes[size_t(number)];
  const size_t partition = size_t(in.take(m.partition_bits));
  const int rotation = in.take(m.rotation_bits), selector = in.take(m.selector_bits);

  int ends[3][2][4];
  for (int c = 0; c < 4; ++c)
    for (int s = 0; s < m.subsets; ++s)
      for (int e = 0; e < 2; ++e) ends[s][e][c] = c < 3 ? in.take(m.colour_bits) : m.alpha_bits ? in.take(m.alpha_bits) : 255;
  const bool lowest = m.endpoint_p || m.shared_p;
  if (lowest)
    for (int s = 0; s < m.subsets; ++s) {
      const int first = in.take(1), second = m.endpoint_p ? in.take(1) : first;
      for (int c = 0; c < (m.alpha_bits ? 4 : 3); ++c) ends[s][0][c] = ends[s][0][c] << 1 | first, ends[s][1][c] = ends[s][1][c] << 1 | second;
    }
  for (int c = 0; c < (m.alpha_bits ? 4 : 3); ++c) {
    const int bits = (c < 3 ? m.colour_bits : m.alpha_bits) + (lowest ? 1 : 0);
    for (int s = 0; s < m.subsets; ++s) for (const int e : {0, 1}) { int& v = ends[s][e][c]; v <<= 8 - bits; v |= v >> bits; }
  }

  const auto part_of = [&](int i) { return m.subsets == 1 ? 0 : m.subsets == 2 ? kTwo[partition] >> i & 1 : int(kThree[partition] >> 2 * i & 3); };
  const auto anchor = [&](int i) { return i == 0 || (m.subsets == 2 && i == kAnchorTwo[partition]) || (m.subsets == 3 && (i == kAnchorThreeA[partition] || i == kAnchorThreeB[partition])); };
  int first[16], second[16];
  for (int i = 0; i < 16; ++i) first[i] = in.take(m.index_bits - (anchor(i) ? 1 : 0));
  for (int i = 0; i < 16; ++i) second[i] = m.index_bits2 ? in.take(m.index_bits2 - (i == 0 ? 1 : 0)) : first[i];
  const int second_bits = m.index_bits2 ? m.index_bits2 : m.index_bits;
  for (int i = 0; i < 16; ++i) {
    const auto& e = ends[part_of(i)];
    const int colour = selector ? weight(second_bits, second[i]) : weight(m.index_bits, first[i]);
    const int alpha = selector ? weight(m.index_bits, first[i]) : weight(second_bits, second[i]);
    uint8_t* out = rgba + 4 * i;
    for (int c = 0; c < 4; ++c) { const int w = c < 3 ? colour : alpha; out[c] = uint8_t((e[0][c] * (64 - w) + e[1][c] * w + 32) >> 6); }
    if (rotation) std::swap(out[3], out[rotation - 1]);
  }
}

namespace {

std::vector<uint8_t> of_bc7(std::span<const uint8_t> d, uint32_t width, uint32_t height) {
  std::vector<uint8_t> rgba(size_t(width) * height * 4);
  const size_t across = (width + 3) / 4, down = (height + 3) / 4;
  for (size_t by = 0; by < down; ++by)
    for (size_t bx = 0; bx < across; ++bx) {
      uint8_t pixels[64];
      decode_bc7(&d[16 * (by * across + bx)], pixels);
      const size_t w = std::min<size_t>(4, width - 4 * bx);
      for (size_t y = 0; y < std::min<size_t>(4, height - 4 * by); ++y) std::memcpy(&rgba[4 * ((4 * by + y) * width + 4 * bx)], pixels + 16 * y, 4 * w);
    }
  return rgba;
}

// The layouts' decoder takes the bytes of every 16-bit word exchanged, as the layout packages have them. Of BC1 it knows no transparent pixels, because the
// layouts have none; a graphics card shows the fourth colour of a block with three colours as nothing at all.
std::vector<uint8_t> of_bc(std::span<const uint8_t> d, uint32_t width, uint32_t height, bool bc3) {
  std::vector<uint8_t> exchanged(d.begin(), d.end());
  afp::exchange_bytes(exchanged);
  if (bc3) return afp::bc3_to_rgba(exchanged.data(), exchanged.size(), width, height);
  std::vector<uint8_t> rgba = afp::bc1_to_rgba(exchanged.data(), exchanged.size(), width, height);
  for (uint32_t y = 0; y < height; ++y)
    for (uint32_t x = 0; x < width; ++x) {
      const size_t at = 8 * (size_t(y / 4) * ((width + 3) / 4) + x / 4);
      const uint32_t ends = word(d, at);
      if ((ends & 0xFFFF) <= ends >> 16 && (word(d, at + 4) >> 2 * (4 * (y % 4) + x % 4) & 3) == 3) std::memset(&rgba[4 * (size_t(y) * width + x)], 0, 4);
    }
  return rgba;
}

// Four bytes for each pixel, in the order the masks of red, green, blue and alpha say; without alpha the picture is opaque.
std::vector<uint8_t> of_plain(std::span<const uint8_t> d, uint32_t width, uint32_t height, const uint32_t (&masks)[4]) {
  std::vector<uint8_t> rgba(size_t(width) * height * 4, 255);
  for (int c = 0; c < 4; ++c) {
    if (c == 3 && masks[c] == 0) continue;
    const int shift = std::countr_zero(masks[c]);
    if (shift % 8 != 0 || shift > 24 || masks[c] != 0xFFu << shift) throw std::runtime_error("DDS picture with an unknown order of its colours");
    for (size_t i = 0; i < rgba.size(); i += 4) rgba[i + size_t(c)] = d[i + size_t(shift / 8)];
  }
  return rgba;
}

}  // namespace

Picture parse(std::span<const uint8_t> d) {
  constexpr size_t kPlainHeader = 128, kLongHeader = 148;   // the long one has a part that names the form by number
  constexpr uint32_t kMagic = 0x20534444, kExtended = 0x30315844, kDxt1 = 0x31545844, kDxt5 = 0x35545844, kLargest = 16384, kHasCode = 4, kHasColours = 0x40;
  enum class Form { bc1, bc3, bc7, plain };
  if (d.size() < kPlainHeader || word(d, 0) != kMagic) throw std::runtime_error("not a DDS file");
  const uint32_t code = word(d, 84), flags = word(d, 80);
  const bool extended = (flags & kHasCode) && code == kExtended;
  if (extended && d.size() < kLongHeader) throw std::runtime_error("DDS picture is cut short");
  const uint32_t number = extended ? word(d, 128) : 0;   // DXGI_FORMAT
  const Form form = number == 98 || number == 99 ? Form::bc7 : number == 77 || number == 78 || (flags & kHasCode && code == kDxt5) ? Form::bc3
                    : number == 71 || number == 72 || (flags & kHasCode && code == kDxt1) ? Form::bc1
                    : !(flags & kHasCode) && flags & kHasColours && word(d, 88) == 32 ? Form::plain
                    : throw std::runtime_error("DDS picture of a kind that is not read: BC1, BC3, BC7 and 32 bits a pixel are");
  const uint32_t height = word(d, 12), width = word(d, 16);
  if (!width || !height || width > kLargest || height > kLargest) throw std::runtime_error("DDS picture of an impossible size");
  const size_t size = form == Form::plain ? size_t(width) * height * 4 : size_t((width + 3) / 4) * ((height + 3) / 4) * (form == Form::bc1 ? 8 : 16);
  const auto body = d.subspan(extended ? kLongHeader : kPlainHeader);
  if (body.size() < size) throw std::runtime_error("DDS picture is cut short");
  Picture p{int(width), int(height), {}};
  switch (form) {
    case Form::bc1: p.rgba = of_bc(body.first(size), width, height, false); break;
    case Form::bc3: p.rgba = of_bc(body.first(size), width, height, true); break;
    case Form::bc7: p.rgba = of_bc7(body, width, height); break;
    case Form::plain: p.rgba = of_plain(body, width, height, {word(d, 92), word(d, 96), word(d, 100), flags & 1 ? word(d, 104) : 0}); break;
  }
  return p;
}

}  // namespace pes::dds
