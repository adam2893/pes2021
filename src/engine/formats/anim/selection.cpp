#include "formats/anim/selection.h"

#include <algorithm>
#include <bit>

#include "formats/anim/bytes.h"

namespace pes::anim {
namespace {

size_t records(std::span<const uint8_t> file, size_t size) {
  if (file.size() % size != 0) throw Error("selection table: size is no multiple of the record's");
  return file.size() / size;
}
float real(std::span<const uint8_t> file, size_t at) { return std::bit_cast<float>(u32(file, at)); }

}  // namespace

ClipChoices::ClipChoices(std::span<const uint8_t> file) {
  const size_t cells = records(file, 4 * kColumns) * kColumns;
  for (size_t i = 0; i < cells; ++i) {
    const uint32_t word = u32(file, 4 * i);
    cells_.push_back({static_cast<int>(word & 0x1FFF) - 1, (word & 0x2000) != 0});
  }
}

Choice ClipChoices::at(int row, int column) const {
  if (row == 1989 && column == 2) return {2484, false};  // the game replaces this cell in its code (0x1406ABB30)
  if (row < 0 || column < 0 || column >= kColumns) return {};
  const size_t cell = static_cast<size_t>(row) * kColumns + static_cast<size_t>(column);
  return cell < cells_.size() ? cells_[cell] : Choice{};
}

KickRows::KickRows(std::span<const uint8_t> standing, std::span<const uint8_t> running) {
  struct Field {
    uint8_t word, bit, width;
  };
  constexpr size_t kSize = 20;
  constexpr Field kStanding[kHeights] = {{2, 12, 12}, {2, 0, 12}, {3, 12, 12}, {3, 0, 12}, {0, 12, 12}, {0, 0, 12}, {4, 12, 12}, {4, 0, 12}, {1, 12, 12}, {1, 0, 12}, {1, 25, 1}, {1, 24, 1}};
  constexpr Field kRunning[kHeights] = {{1, 0, 12}, {0, 12, 12}, {2, 0, 12}, {1, 12, 12}, {0, 0, 12}, {3, 0, 11}, {2, 12, 12}, {4, 0, 11}, {1, 24, 1}, {3, 11, 11}, {1, 26, 1}, {1, 25, 1}};
  if (records(standing, kSize) != kTypes || records(running, kSize) != kTypes) throw Error("kick tables: not one record for each type");
  for (size_t type = 0; type < kTypes; ++type)
    for (size_t height = 0; height < kHeights; ++height)
      for (const auto& [file, f] : {std::pair(standing, kStanding[height]), std::pair(running, kRunning[height])})
        rows_.push_back(static_cast<int16_t>(static_cast<int>(u32(file, kSize * type + 4 * size_t{f.word}) >> f.bit & ((1u << f.width) - 1)) - 1));
}

int KickRows::at(int type, int height, bool in_run) const {
  if (type < 1 || type >= kTypes || height < 0 || height >= kHeights || rows_.empty()) return -1;
  return rows_[2 * static_cast<size_t>(type * kHeights + height) + (in_run ? 1 : 0)];
}

PersonalClips::PersonalClips(std::span<const uint8_t> file) {
  constexpr size_t kSize = 8;
  constexpr std::array<size_t, kLists> kLengths = {8, 35, 23, 15, 16, 9};
  const size_t count = records(file, kSize);
  size_t next = 0;
  for (size_t list = 0; list < kLists; ++list) {
    for (size_t n = 0; n < kLengths[list] && next < count; ++n, ++next) {
      const uint32_t w0 = u32(file, kSize * next), w1 = u32(file, kSize * next + 4), player = w0 & 0x1FFFF;
      if (w0 == 0 && w1 == 0) continue;
      lists_[list].push_back({player == 0 ? 0 : player - 1, static_cast<int>(w1 & 0x7FF) + 970, static_cast<int>(w0 >> 17 & 0xFFF) + 935, player == 0 ? static_cast<int>(w1 >> 11 & 0x1F) - 1 : -1});
    }
  }
}

template <typename Match>
int PersonalClips::find(List list, int clip, Match&& match) const {
  for (const Record& r : lists_[static_cast<size_t>(list)])
    if (r.clip == clip && r.own != clip && match(r)) return r.own;
  return clip;
}
int PersonalClips::of_player(List list, int clip, uint32_t player) const {
  return find(list, clip, [&](const Record& r) { return r.style < 0 && r.player == player; });
}
int PersonalClips::of_style(List list, int clip, int style) const {
  return find(list, clip, [&](const Record& r) { return r.style >= 0 && r.style == style; });
}

PersonalTricks::PersonalTricks(std::span<const uint8_t> file) {
  constexpr size_t kSize = 4;
  const size_t count = records(file, kSize);
  for (size_t n = 0; n < count; ++n) {
    const uint32_t w = u32(file, kSize * n);
    all_.push_back({(w + 865) & 0xFFFF, static_cast<int>(w >> 16 & 0x1F)});
  }
}
bool PersonalTricks::has(uint32_t player, int kind) const {
  return std::any_of(all_.begin(), all_.end(), [&](const Record& r) { return r.player == player && r.kind == kind; });
}

DribbleClips::DribbleClips(std::span<const uint8_t> file) : groups_(static_cast<size_t>(kSide * kSide * 2 * kLast)) {
  constexpr size_t kSize = 28;
  const size_t count = records(file, kSize);
  Range open;
  int last_open = 0;
  Range* group_open = nullptr;
  for (size_t i = 0; i < count; ++i) {
    const auto r = file.subspan(kSize * i, kSize);
    const uint32_t w1 = u32(r, 4), w2 = u32(r, 8);
    DribbleClip c;
    c.number = static_cast<int>(u32(r, 0) & 0xFFFFF);
    c.clip = static_cast<int>((u32(r, 0) >> 20) + 525);
    c.added_turn = static_cast<float>(static_cast<int>(w1 & 0x7FFF) - 9050) / 100.0f;
    c.ball_ahead = real(r, 12), c.ball_kmh = real(r, 16), c.word_5 = real(r, 20), c.word_6 = real(r, 24);
    c.pace = static_cast<DribbleClip::Pace>(w1 >> 15 & 15), c.use = static_cast<DribbleClip::Use>(w2 & 3);
    c.to = w1 >> 19 & 15, c.from = w1 >> 23 & 15, c.touch = w1 >> 27 & 3, c.strain = w1 >> 29 & 3;
    c.mirrored = (w2 & 4) != 0, c.bit_8_4 = (w2 & 16) != 0, c.bit_8_5 = (w2 & 32) != 0, c.keeps_facing = (w2 & 64) != 0;
    const int last = c.number % 100, d = c.number / 100 % 10, b = c.number / 1000 % 100, a = c.number / 100000;
    c.other_foot = d != 0;
    records_.push_back(c);
    if (a >= kSide || b >= kSide || last >= kLast) throw Error("dribble table: number out of range");
    // A group ends where the last two digits change. The game closes the last group before it counts the last record, so that one is never found.
    if (group_open == nullptr || last != last_open || i + 1 == count) {
      if (group_open != nullptr) *group_open = open;
      open = {static_cast<uint32_t>(i), 0};
      last_open = last;
      group_open = &groups_[static_cast<size_t>(last + kLast * ((d != 0 ? 1 : 0) + 2 * (b + kSide * a)))];
    }
    ++open.count;
  }
}

std::span<const DribbleClip> DribbleClips::group(int a, int b, bool d, int last) const {
  if (a < 0 || a >= kSide || b < 0 || b >= kSide || last < 0 || last >= kLast) return {};
  const Range r = groups_.empty() ? Range{} : groups_[static_cast<size_t>(last + kLast * ((d ? 1 : 0) + 2 * (b + kSide * a)))];
  return std::span(records_).subspan(r.first, r.count);
}

std::vector<std::vector<BlendPart>> read_blends(std::span<const uint8_t> file) {
  std::vector<std::vector<BlendPart>> sets(95);
  for (size_t i = 0, n = records(file, 8); i < n; ++i) {
    const uint32_t word = u32(file, 8 * i);
    const size_t set = word >> 12 & 0x7F;
    if (set >= sets.size()) sets.resize(set + 1);
    sets[set].push_back({static_cast<int>(word & 0xFFF) + 1312, real(file, 8 * i + 4), (word >> 19 & 1) != 0});
  }
  return sets;
}

}  // namespace pes::anim
