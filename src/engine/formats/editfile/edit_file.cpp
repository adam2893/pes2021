#include "formats/editfile/edit_file.h"

#include <algorithm>
#include <cstring>

namespace pes::editfile {
namespace {

uint32_t u32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint32_t u16(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8; }
uint32_t left(uint32_t x, int n) { return x << n | x >> (32 - n); }

// MT19937 started from an array of words; std::mt19937 has no such start.
class Twister {
 public:
  explicit Twister(const std::array<uint32_t, 16>& key) {
    s_[0] = 19650218u;
    for (uint32_t i = 1; i < kN; ++i) s_[i] = 1812433253u * (s_[i - 1] ^ s_[i - 1] >> 30) + i;
    size_t i = 1;
    const auto step = [&] { if (++i >= kN) { s_[0] = s_[kN - 1]; i = 1; } };
    for (uint32_t k = 0; k < kN; ++k) { s_[i] = (s_[i] ^ (s_[i - 1] ^ s_[i - 1] >> 30) * 1664525u) + key[k % 16] + k % 16; step(); }
    for (uint32_t k = 1; k < kN; ++k) { s_[i] = (s_[i] ^ (s_[i - 1] ^ s_[i - 1] >> 30) * 1566083941u) - uint32_t(i); step(); }
    s_[0] = 0x80000000u;
  }
  uint32_t next() {
    if (at_ == kN) {
      for (size_t k = 0; k < kN; ++k) {
        const uint32_t y = (s_[k] & 0x80000000u) | (s_[(k + 1) % kN] & 0x7FFFFFFFu);
        s_[k] = s_[(k + 397) % kN] ^ y >> 1 ^ (y & 1 ? 0x9908B0DFu : 0u);
      }
      at_ = 0;
    }
    uint32_t y = s_[at_++];
    y ^= y >> 11; y ^= y << 7 & 0x9D2C5680u; y ^= y << 15 & 0xEFC60000u;
    return y ^ y >> 18;
  }

 private:
  static constexpr uint32_t kN = 624;
  std::array<uint32_t, kN> s_;
  size_t at_ = kN;
};

std::vector<uint8_t> decrypt(const Key& key, std::span<const uint8_t> in) {
  std::array<uint32_t, 16> words;
  for (size_t i = 0; i < words.size(); ++i) words[i] = u32(key.data() + 4 * i);
  Twister lots(words);
  std::array<uint32_t, 4> c;
  for (uint32_t& x : c) x = lots.next();
  std::vector<uint8_t> out(in.begin(), in.end());
  for (size_t i = 0; i < out.size(); i += 4) {
    const uint32_t fresh = lots.next(), mask = fresh ^ c[0] ^ c[1] ^ c[2] ^ c[3];
    for (size_t j = 0; j < 4 && i + j < out.size(); ++j) out[i + j] ^= uint8_t(mask >> 8 * j);
    c = {left(c[1], 17), left(c[2], 11), left(c[3], 7), left(fresh, 19)};
  }
  return out;
}

Key block_key(const Key& file_key, uint8_t block) {
  Key k = file_key;
  for (size_t i = 0; i < k.size(); i += 8) k[i] ^= block;
  return k;
}

constexpr size_t kSeedAt = 256, kSeededHead = 320, kHead = 208;

constexpr Field kPlayerFields[] = {
    {0, 32, 0, 0xFFFFFFFFu}, {255, 1, 0, 1u}, {287, 1, 0, 1u}, {351, 1, 0, 1u}, {374, 1, 0, 1u}, {375, 1, 0, 1u}, {376, 1, 0, 1u}, {377, 1, 0, 1u},
    {378, 1, 0, 1u}, {379, 1, 0, 1u}, {380, 1, 0, 1u}, {32, 32, 0, 0xFFFFFFFFu}, {64, 16, 0, 65535u}, {263, 6, 15, 50u}, {269, 5, 0, 31u},
    {381, 1, 0, 1u}, {80, 8, 100, 250u}, {88, 8, 30, 150u}, {112, 7, 40, 99u}, {119, 7, 40, 99u}, {320, 7, 40, 99u}, {128, 7, 40, 99u},
    {135, 7, 40, 99u}, {142, 7, 40, 99u}, {149, 7, 40, 99u}, {302, 7, 40, 99u}, {160, 7, 40, 99u}, {167, 7, 40, 99u}, {174, 7, 40, 99u},
    {181, 7, 40, 99u}, {365, 7, 40, 99u}, {192, 7, 40, 99u}, {199, 7, 40, 99u}, {206, 7, 40, 99u}, {213, 7, 40, 99u}, {288, 7, 40, 99u},
    {224, 7, 40, 99u}, {231, 7, 40, 99u}, {238, 7, 40, 99u}, {245, 7, 40, 99u}, {295, 7, 40, 99u}, {358, 7, 40, 99u}, {256, 7, 40, 99u},
    {126, 2, 0, 3u}, {318, 2, 0, 3u}, {252, 3, 0, 7u}, {327, 2, 0, 2u}, {284, 3, 0, 7u}, {329, 2, 0, 3u}, {382, 1, 0, 1u}, {331, 2, 0, 2u},
    {333, 2, 0, 2u}, {335, 2, 0, 2u}, {337, 2, 0, 2u}, {339, 2, 0, 2u}, {341, 2, 0, 2u}, {343, 2, 0, 2u}, {345, 2, 0, 2u}, {347, 2, 0, 2u},
    {349, 2, 0, 2u}, {372, 2, 0, 2u}, {352, 2, 0, 2u}, {354, 2, 0, 2u}, {356, 2, 0, 2u}, {274, 5, 0, 31u}, {383, 1, 0, 1u}, {384, 1, 0, 1u},
    {385, 1, 0, 1u}, {386, 1, 0, 1u}, {387, 1, 0, 1u}, {388, 1, 0, 1u}, {389, 1, 0, 1u}, {390, 1, 0, 1u}, {391, 1, 0, 1u}, {392, 1, 0, 1u},
    {393, 1, 0, 1u}, {394, 1, 0, 1u}, {395, 1, 0, 1u}, {396, 1, 0, 1u}, {397, 1, 0, 1u}, {398, 1, 0, 1u}, {399, 1, 0, 1u}, {400, 1, 0, 1u},
    {401, 1, 0, 1u}, {402, 1, 0, 1u}, {403, 1, 0, 1u}, {404, 1, 0, 1u}, {405, 1, 0, 1u}, {406, 1, 0, 1u}, {407, 1, 0, 1u}, {408, 1, 0, 1u},
    {409, 1, 0, 1u}, {410, 1, 0, 1u}, {411, 1, 0, 1u}, {412, 1, 0, 1u}, {413, 1, 0, 1u}, {414, 1, 0, 1u}, {415, 1, 0, 1u}, {416, 1, 0, 1u},
    {417, 1, 0, 1u}, {418, 1, 0, 1u}, {419, 1, 0, 1u}, {420, 1, 0, 1u}, {421, 1, 0, 1u}, {422, 1, 0, 1u}, {423, 1, 0, 1u}, {424, 1, 0, 1u},
    {425, 1, 0, 1u}, {426, 1, 0, 1u}, {427, 1, 0, 1u}, {428, 1, 0, 1u}, {429, 1, 0, 1u}, {430, 1, 0, 1u}, {309, 3, 0, 7u}, {156, 4, 0, 15u},
    {312, 3, 0, 7u}, {188, 4, 0, 15u}, {220, 4, 0, 15u}, {279, 5, 0, 31u}, {315, 3, 0, 7u}, {96, 8, 0, 255u}, {104, 8, 0, 255u},
};
constexpr Field kTeamFields[] = {
    {0, 32, 0, 0xFFFFFFFFu}, {190, 1, 0, 1u}, {191, 1, 0, 1u}, {222, 1, 0, 1u}, {223, 1, 0, 1u}, {262, 1, 0, 1u}, {263, 1, 0, 1u}, {264, 1, 0, 1u},
    {265, 1, 0, 1u}, {266, 1, 0, 1u}, {267, 1, 0, 1u}, {268, 1, 0, 1u}, {269, 1, 0, 1u}, {270, 1, 0, 1u}, {64, 16, 0, 65535u}, {271, 1, 0, 1u},
    {80, 16, 0, 65535u}, {156, 4, 0, 14u}, {252, 4, 0, 1u}, {224, 4, 0, 3u}, {228, 4, 0, 8u}, {232, 4, 0, 8u}, {236, 4, 0, 8u}, {144, 6, 0, 63u},
    {150, 6, 0, 63u}, {256, 6, 0, 63u}, {160, 6, 0, 63u}, {166, 6, 0, 63u}, {172, 6, 0, 63u}, {96, 16, 0, 65535u}, {112, 16, 0, 65535u},
    {178, 6, 0, 63u}, {184, 6, 0, 63u}, {240, 6, 0, 63u}, {246, 6, 0, 63u}, {192, 6, 0, 63u}, {198, 6, 0, 63u}, {32, 32, 0, 0xFFFFFFFFu},
    {204, 6, 0, 63u}, {210, 6, 0, 63u}, {216, 6, 0, 63u}, {128, 16, 0, 65535u},
};
constexpr Field kManagerFields[] = {
    {0, 32, 0, 0xFFFFFFFFu}, {64, 1, 0, 1u}, {65, 1, 0, 1u}, {66, 1, 0, 1u}, {67, 1, 0, 1u}, {68, 1, 0, 1u}, {69, 1, 0, 1u}, {70, 1, 0, 1u},
    {71, 1, 0, 1u}, {32, 16, 0, 65535u}, {48, 16, 0, 65535u},
};
constexpr Field kCompetitionFields[] = {
    {192, 16, 0, 65535u}, {261, 1, 0, 1u}, {262, 1, 0, 1u}, {263, 1, 0, 1u}, {0, 32, 0, 0xFFFFFFFFu}, {32, 32, 0, 0xFFFFFFFFu},
    {64, 32, 0, 0xFFFFFFFFu}, {96, 32, 0, 0xFFFFFFFFu}, {128, 32, 0, 0xFFFFFFFFu}, {160, 32, 0, 0xFFFFFFFFu}, {208, 16, 0, 65535u}, {252, 4, 0, 15u},
    {240, 6, 0, 63u}, {246, 6, 0, 63u}, {256, 5, 0, 31u}, {264, 1, 0, 1u}, {265, 1, 0, 1u}, {224, 16, 0, 65535u},
};
constexpr Field kStadiumFields[] = {
    {0, 16, 0, 65535u}, {16, 1, 0, 1u},
};

constexpr int8_t kRecordField[] = {
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 45, 0, 42, 46, 47, 14, 18, 17, 19, 21, 22, 20, 23, 26, 27, 33, 37, 36, 38, 34, 35, 39, 15, 24,
    25, 16, 28, 29, 30, 31, 44, 32, 40, 41, 48, 49, 43, 50, 13, 10, 11, 12, 6, 7, 8, 9, 5, 3, 4, 2, 1, -1, 60, 61, 62, 63, 64, 65, 66, 67, 104, 68,
    69, 70, 105, 71, 72, 99, 73, 74, 98, 106, 75, 100, 101, 76, 77, 78, 79, 107, 80, 81, 82, 83, 95, 84, 85, 102, 86, 87, 96, 97, 88, 89, 90, 103, 91,
    92, 93, 94, 51, 52, 53, 54, 57, 55, 56, 58, -1,
};
static_assert(std::size(kRecordField) == std::size(kPlayerFields));
constexpr uint8_t kStyles[] = {0, 1, 2, 3, 13, 14, 4, 18, 19, 5, 6, 7, 9, 20, 8, 11, 21, 12, 15, 10, 16, 17};

struct Text { uint16_t at, size; };
constexpr Text kPlayerTexts[] = {{0x36, 61}, {0x73, 61}, {0xB0, 61}}, kTeamTexts[] = {{0x68, 70}, {0xAE, 4}}, kManagerTexts[] = {{0x09, 46}},
               kCompetitionTexts[] = {{0x22, 115}, {0x95, 115}, {0x108, 115}, {0x17B, 115}, {0x1EE, 115}, {0x261, 115}}, kStadiumTexts[] = {{0x04, 181}};

struct Layout {
  size_t start, size, places, count_at;
  std::span<const Field> fields;
  std::span<const Text> texts;
};
// The lists follow one another, each with a fixed number of places; the counts stand in the head of 44 bytes.
constexpr std::array<Layout, kLists> kLayout = {{
    {0x00002C, 312, 30000, 0x10, kPlayerFields, kPlayerTexts},
    {0x8ED2AC, 588, 750, 0x14, kTeamFields, kTeamTexts},
    {0x958D54, 88, 1300, 0x16, kManagerFields, kManagerTexts},
    {0x974C34, 760, 65, 0x18, kCompetitionFields, kCompetitionTexts},
    {0x980D2C, 188, 65, 0x1A, kStadiumFields, kStadiumTexts},
    {0x983CE8, 132, 2500, 0x1C, {}, {}},
    {0x9D45F8, 284, 750, 0x20, {}, {}},
    {0xA09830, 628, 750, 0x24, {}, {}},
}};
constexpr size_t kLeaguesAt = 0xA08600, kLeaguePlaces = 32, kOtherLists = 3, kOtherPlaces = 100;
constexpr uint32_t kNoTeam = 0x3FFFF;
constexpr uint8_t kLeagues[] = {9, 66, 12, 68, 10, 69, 13, 11, 67, 14, 111, 114, 117, 119, 137, 128, 21, 90, 22, 23, 122, 125, 139, 39, 40, 41, 8};
constexpr size_t kWrapper = 80, kData = kLayout.back().start + kLayout.back().size * kLayout.back().places;
constexpr uint32_t kVersion = 14;
constexpr const Layout& layout(List l) { return kLayout[size_t(l)]; }
static_assert(kLeaguesAt == layout(List::squads).start + 284 * 750);
static_assert(layout(List::plans).start == kLeaguesAt + 4 * (std::size(kLeagues) * kLeaguePlaces + kOtherLists * kOtherPlaces));

std::string text_at(std::span<const uint8_t> b, size_t at, size_t size) {
  const auto part = b.subspan(at, size);
  return {part.begin(), std::find(part.begin(), part.end(), uint8_t{0})};
}
}  // namespace

Container open(std::span<const uint8_t> file, const Key& key) {
  if (file.size() < kSeededHead + kHead) throw Error("not a save of the game: too short");
  Key head_key;
  for (size_t i = 0; i < head_key.size(); ++i) head_key[i] = file[kSeedAt + i] ^ key[i ^ 7];  // the key's bytes turned round in groups of eight
  std::vector<uint8_t> seeded = decrypt(head_key, file.first(kSeededHead));
  std::copy_n(file.begin() + kSeedAt, kSeededHead - kSeedAt, seeded.begin() + kSeedAt);
  Key file_key{};
  for (size_t i = 0; i < seeded.size(); ++i) file_key[i % file_key.size()] ^= seeded[i];

  const std::vector<uint8_t> head = decrypt(block_key(file_key, kHead), file.subspan(kSeededHead, kHead));
  Container c;
  const std::array<size_t, 4> sizes = {u32(&head[72]), u32(&head[68]), u32(&head[64]), size_t{u32(&head[76])} * 2};
  if (kSeededHead + kHead + sizes[0] + sizes[1] + sizes[2] + sizes[3] != file.size()) throw Error("not a save of the game, or another key");
  size_t at = kSeededHead + kHead;
  uint8_t number = 0;
  for (auto* block : {&c.description, &c.picture, &c.contents, &c.serial}) {
    *block = decrypt(block_key(file_key, number), file.subspan(at, sizes[number]));
    at += sizes[number++];
  }
  c.kind = text_at(head, 144, 32);
  c.game = text_at(head, 176, 32);
  return c;
}

int player_record_field(size_t field) { return field < std::size(kRecordField) ? kRecordField[field] : -1; }
uint32_t player_style(uint32_t code) { return code < std::size(kStyles) ? kStyles[code] : 0; }

std::span<const Field> fields(List list) { return layout(list).fields; }

std::optional<uint32_t> Record::value(size_t field) const {
  const auto all = fields(list_);
  if (field >= all.size()) throw Error("edit file: no such field");
  const Field& f = all[field];
  uint64_t v = 0;
  for (size_t i = 0; i < 5 && f.bit / 8u + i < bytes_.size(); ++i) v |= uint64_t{bytes_[f.bit / 8u + i]} << 8 * i;
  const uint32_t n = uint32_t(v >> f.bit % 8 & ((uint64_t{1} << f.width) - 1));
  return n < f.least || n > f.most ? std::nullopt : std::optional(n);
}

std::string Record::text(size_t which) const {
  const auto all = layout(list_).texts;
  if (which >= all.size()) throw Error("edit file: no such text");
  return text_at(bytes_, all[which].at, all[which].size);
}

EditFile EditFile::read(std::vector<uint8_t> contents) {
  if (contents.size() != kWrapper + kData || u32(&contents[4]) != kWrapper || u32(&contents[8]) != kData) throw Error("edit file: size does not fit");
  if (u32(contents.data()) != kVersion) throw Error("edit file: version " + std::to_string(u32(contents.data())) + " is not known");
  contents.erase(contents.begin(), contents.begin() + kWrapper);
  EditFile e;
  e.contents_ = std::move(contents);
  for (size_t i = 0; i < kLists; ++i)
    if (e.count(List(i)) > kLayout[i].places) throw Error("edit file: a list is longer than its places");
  return e;
}

size_t EditFile::count(List list) const { return u16(&contents_[layout(list).count_at]); }

Record EditFile::record(List list, size_t i) const {
  if (i >= count(list)) throw Error("edit file: no such record");
  const Layout& l = layout(list);
  return {list, std::span(contents_).subspan(l.start + i * l.size, l.size)};
}

Squad EditFile::squad(size_t i) const {
  const auto b = record(List::squads, i).bytes();
  Squad s;
  s.team = u32(b.data());
  for (size_t k = 0; k < Squad::kPlaces; ++k) {
    s.players[k] = u32(&b[4 + 4 * k]);
    s.shirts[k] = uint16_t(u16(&b[164 + 2 * k]));
    s.marks[k] = b[244 + k];
  }
  return s;
}

Plan EditFile::plan(size_t i) const {
  const auto b = record(List::plans, i).bytes();
  Plan p;
  p.team = u32(b.data());
  for (size_t k = 0; k < p.tactics.size(); ++k) p.tactics[k] = b.subspan(4 + 160 * k, 160);
  std::copy_n(b.begin() + 484, p.order.size(), p.order.begin());
  std::copy_n(b.begin() + 524, p.takers.size(), p.takers.begin());
  p.captain = b[533];
  return p;
}

std::vector<League> EditFile::leagues() const {
  std::vector<League> all;
  size_t at = kLeaguesAt;
  const auto add = [&](int competition, size_t places) {
    League l{competition, {}};
    for (size_t i = 0; i < places; ++i, at += 4)
      if (const uint32_t t = u32(&contents_[at]); t != kNoTeam) l.teams.push_back(t);
    all.push_back(std::move(l));
  };
  for (const uint8_t n : kLeagues) add(n, kLeaguePlaces);
  for (size_t i = 0; i < kOtherLists; ++i) add(0, kOtherPlaces);
  return all;
}

}  // namespace pes::editfile
