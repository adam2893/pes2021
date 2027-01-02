#include "formats/kit/kit.h"

#include <cstring>
#include <stdexcept>

namespace pes::kit {
namespace {

// A small number from 0 to `most` stands for a place between `low` and `high`.
float place(uint32_t n, uint32_t most, float low, float high, float outside = 0) { return n > most ? outside : low + float(n) * (high - low) / float(most); }

SleeveKind kind_of(uint32_t model) { return model / 1000 < 4 ? SleeveKind(model / 1000) : SleeveKind::short_one; }

uint32_t word_at(std::span<const uint8_t> record, size_t at) { uint32_t w; std::memcpy(&w, &record[at], 4); return w; }
uint32_t bits(uint32_t w, int first, int count) { return w >> first & ((1u << count) - 1); }

// The places where name and numbers stand, from their small numbers (docs/formats/kit.md).
Number back_at(uint32_t y, uint32_t size) { return {place(size, 28, 0, 1, 0.01f), 0.5f, place(y, 29, 1.2f, 0)}; }
Number chest_at(uint32_t x, uint32_t y, uint32_t size) { return {place(size, 28, 0.6f, 1.8f, 0.01f), place(x, 29, 0.4f, 0.607f), 1 - place(y, 29, 0.22f, 0.46f, 1)}; }
Number leg_at(bool left, uint32_t x, uint32_t y, uint32_t size) {
  return {place(size, 28, 0.6f, 1.8f, 0.01f), left ? place(x, 29, 0.04f, 0.23f) : place(x, 29, 0.96f, 0.77f), 1 - place(y, 29, 0.1f, 0.24f, 1)};
}
Name name_at(uint32_t y, uint32_t size, uint32_t stretch, uint32_t shape) {
  return {1 - place(y, 39, 0.95f, 0.58f, 1), place(size, 20, 0.9f, 2.4f, 0.01f), place(stretch, 3, 0.5f, 1), int(shape)};
}
float gap(uint32_t n) { return place(n, 14, 0, 1); }

// The first half of 0x141EA3190. What it leaves alone keeps what it has from the start: short sleeves and shorts of model 1, a loose shirt.
Kit painted(std::span<const uint8_t> record) {
  const auto word = [&](size_t at) { return word_at(record, at); };
  // Six bits of a colour: in the word at `at` from bit `first` on.
  struct Six { size_t at; int first; };
  const auto six = [&](Six s) { return uint8_t(4 * bits(word(s.at), s.first, 6)); };
  const auto colour = [&](Six red, Six green, Six blue) { return Colour{six(red), six(green), six(blue)}; };
  const auto digits = [](uint32_t n, size_t most) { const std::string d = std::to_string(n); return std::string(most - d.size(), '0') + d; };
  Kit k;
  Paint p;
  const auto area = [&](const char* kind, const Colour& whole, std::initializer_list<std::pair<uint32_t, Colour>> patterns) {
    p.cloth.push_back({std::string(kind) + "_base", whole});
    for (const auto& [n, c] : patterns) if (n) p.cloth.push_back({kind + ("_" + digits(n, 3)), c});
  };
  area("sh", colour({12, 20}, {12, 26}, {16, 20}),
       {{record[4], colour({44, 12}, {48, 18}, {52, 24})}, {record[5], colour({44, 18}, {52, 0}, {56, 0})}, {record[6], colour({48, 0}, {52, 6}, {56, 6})},
        {record[7], colour({48, 6}, {52, 12}, {56, 12})}, {record[8], colour({48, 12}, {52, 18}, {56, 18})}});
  area("pa", colour({16, 26}, {20, 20}, {20, 26}),
       {{record[0], colour({56, 24}, {60, 18}, {64, 12})}, {record[1], colour({60, 0}, {60, 24}, {64, 18})}, {record[2], colour({60, 6}, {64, 0}, {64, 24})},
        {record[3], colour({60, 12}, {64, 6}, {68, 0})}});
  area("so", colour({24, 20}, {24, 26}, {28, 20}),
       {{record[9], colour({68, 6}, {68, 24}, {72, 12})}, {record[10], colour({68, 12}, {72, 0}, {72, 18})}, {record[11], colour({68, 18}, {72, 6}, {72, 24})}});
  area("ca", colour({28, 26}, {32, 0}, {32, 6}),
       {{bits(word(28), 10, 5), colour({76, 0}, {76, 12}, {76, 24})}, {bits(word(28), 15, 5), colour({76, 6}, {76, 18}, {80, 0})}});
  p.name = {"font/name" + digits(bits(word(40), 28, 4), 2), colour({40, 18}, {44, 0}, {44, 6})};
  p.back = {"font/nb" + digits(bits(word(36), 24, 4), 2) + "a", colour({32, 12}, {32, 18}, {36, 0})};
  p.chest = {"font/nb" + digits(bits(word(36), 28, 4), 2) + "b", colour({36, 6}, {36, 12}, {36, 18})};
  p.leg = {"font/nb" + digits(bits(word(40), 24, 4), 2) + "b", colour({40, 0}, {40, 6}, {40, 12})};
  k.name = name_at(bits(word(92), 6, 6), bits(word(28), 5, 5), 3, bits(word(32), 28, 3));
  k.back = back_at(bits(word(24), 0, 5), bits(word(24), 5, 5));
  k.spacing = gap(bits(word(32), 24, 4));
  k.chest = chest_at(bits(word(20), 5, 5), bits(word(20), 0, 5), bits(word(24), 10, 5));
  k.leg = leg_at(bits(word(32), 31, 1), bits(word(20), 15, 5), bits(word(20), 10, 5), bits(word(24), 15, 5));
  k.short_collar = k.long_collar = int(901 + bits(word(48), 24, 4));
  k.paint = std::move(p);
  return k;
}

}  // namespace

std::optional<Kit> parse(std::span<const uint8_t> record) {
  if (record.size() == 96) return painted(record);
  if (record.size() != 120) return std::nullopt;
  const auto word = [&](size_t at) { return word_at(record, at); };
  const auto text = [&](size_t at) { const char* s = reinterpret_cast<const char*>(&record[at]); return std::string(s, strnlen(s, 16)); };
  Kit k;
  const uint32_t models = word(0), leg = word(20), numbers = word(24), name = word(28);
  uint32_t short_sleeve = bits(models, 0, 12), long_sleeve = bits(models, 12, 12);
  if (const uint32_t only = bits(numbers, 29, 2); only == 1) short_sleeve = long_sleeve;
  else if (only == 2) long_sleeve = short_sleeve;
  k.short_sleeve = {kind_of(short_sleeve), int(short_sleeve % 1000)};
  k.long_sleeve = {kind_of(long_sleeve), int(long_sleeve % 1000)};
  k.shorts = record[3];
  k.short_collar = record[20], k.long_collar = record[21];
  k.tight = bits(numbers, 31, 1);
  k.pattern = int(bits(word(36), 5, 3));

  k.leg = leg_at(bits(leg, 31, 1), bits(leg, 21, 5), bits(leg, 16, 5), bits(leg, 26, 5));
  k.back = back_at(bits(numbers, 0, 5), bits(numbers, 5, 5));
  k.spacing = gap(bits(numbers, 10, 4));
  k.chest = chest_at(bits(numbers, 19, 5), bits(numbers, 14, 5), bits(numbers, 24, 5));
  k.two_digits = bits(name, 2, 1);
  const uint32_t stretch = bits(word(36), 8, 2);
  k.name = name_at(bits(name, 3, 6), bits(name, 9, 5), stretch ? stretch : 3, bits(name, 14, 3));

  k.colours = text(40), k.back_file = text(56), k.chest_file = text(72), k.leg_file = text(88), k.name_file = text(104);
  return k;
}

Records::Records(std::vector<uint8_t> bytes) : bytes_(std::move(bytes)) {
  // A count and the place of the list; each row of the list: where the record begins, its length, where its name stands.
  const auto word = [&](size_t at) {
    if (at + 4 > bytes_.size()) throw std::runtime_error("the file of the kits is damaged");
    uint32_t w;
    std::memcpy(&w, &bytes_[at], 4);
    return size_t(w);
  };
  const size_t count = word(0), list = word(4);
  for (size_t i = 0; i < count; ++i) {
    const size_t from = word(list + 12 * i), length = word(list + 12 * i + 4), name = word(list + 12 * i + 8);
    if (from > bytes_.size() || length > bytes_.size() - from || name >= bytes_.size()) throw std::runtime_error("the file of the kits is damaged");
    const char* s = reinterpret_cast<const char*>(&bytes_[name]);
    by_name_[std::string(s, strnlen(s, bytes_.size() - name))] = std::span(bytes_).subspan(from, length);
  }
}

std::span<const uint8_t> Records::find(std::string_view name) const {
  const auto at = by_name_.find(name);
  return at == by_name_.end() ? std::span<const uint8_t>{} : at->second;
}

}  // namespace pes::kit
