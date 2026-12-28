// What a coach's record holds beside the line-up: three tactics blocks of 160 bytes and the six set-piece takers (EditData +0xC4CA0C, 600 bytes each:
// blocks at +0x40, +0xE0 and +0x180, takers at +0x248). The bytes are kept as they are; those without an accessor here have not been read.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace pes::team {

inline constexpr uint8_t kNoTaker = 0xFF;
inline constexpr size_t kTakers = 6;

struct TacticBlock {
  static constexpr size_t kSize = 160, kFormations = 3, kFlags = 7, kSliders = 5, kOptions = 4;
  std::array<uint8_t, kSize> bytes{};

  // Three formations of 11 slots: raw position code and place on the pitch. Which is the one with the ball, without it and at the kick-off is not settled.
  uint8_t position(size_t formation, size_t slot) const { return bytes[formation * 0x21 + slot]; }
  std::array<uint8_t, 11> positions(size_t formation = 0) const {
    std::array<uint8_t, 11> out;
    std::copy_n(bytes.begin() + long(formation * 0x21), out.size(), out.begin());
    return out;
  }
  std::array<uint8_t, 2> place(size_t formation, size_t slot) const {
    const size_t at = formation * 0x21 + 0xB + 2 * slot;
    return {bytes[at], bytes[at + 1]};
  }
  void set_slot(size_t formation, size_t slot, uint8_t code, uint8_t x, uint8_t y) {
    const size_t at = formation * 0x21;
    bytes[at + slot] = code;
    bytes[at + 0xB + 2 * slot] = x;
    bytes[at + 0xC + 2 * slot] = y;
  }
  uint8_t& flag(size_t i) { return bytes[0x63 + i]; }  // 0 or 1; meanings unread
  uint8_t flag(size_t i) const { return bytes[0x63 + i]; }
  // An option is a number, a byte and three bytes that the game never sets (it leaves what the memory held). Codes seen: 0 to 7, 9, 11 to 13, 16.
  uint8_t& option(size_t i) { return bytes[0x6C + 8 * i]; }
  uint8_t option(size_t i) const { return bytes[0x6C + 8 * i]; }
  uint8_t& slider(size_t i) { return bytes[0x8C + i]; }  // 1 to 10, sliders 1 and 4: 1 to 3
  uint8_t slider(size_t i) const { return bytes[0x8C + i]; }

  TacticBlock without_unset() const {  // the bytes of the options that the game never sets as 0: for comparisons
    TacticBlock b = *this;
    for (size_t i = 0; i < kOptions; ++i) std::fill_n(b.bytes.begin() + long(0x6C + 8 * i + 5), 3, uint8_t{0});
    return b;
  }
  bool operator==(const TacticBlock&) const = default;
};

using TacticBlocks = std::array<TacticBlock, 3>;  // two from the files, the third a copy of the first

struct Tactics {
  TacticBlocks blocks{};
  std::array<uint8_t, kTakers> takers{kNoTaker, kNoTaker, kNoTaker, kNoTaker, kNoTaker, kNoTaker};  // roster index per role

  std::array<uint8_t, 11> positions() const { return blocks[0].positions(); }
  void set_positions(const std::array<uint8_t, 11>& p) { std::copy(p.begin(), p.end(), blocks[0].bytes.begin()); }
  bool operator==(const Tactics&) const = default;
};

// The block every record starts with (TacticBlock_SetDefaults 0x1414C6410, tables 0x1429798B0 and 0x1434FDE88).
TacticBlock first_block();

// Whether the team loader gives a block an option (0x1414F6AE0): some need certain positions in the second or third formation.
bool option_allowed(const TacticBlock& block, uint8_t code);

}  // namespace pes::team
