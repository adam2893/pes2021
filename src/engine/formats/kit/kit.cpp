#include "formats/kit/kit.h"

#include <cstring>
#include <stdexcept>

namespace pes::kit {
namespace {

// A small number from 0 to `most` stands for a place between `low` and `high`.
float place(uint32_t n, uint32_t most, float low, float high, float outside = 0) { return n > most ? outside : low + float(n) * (high - low) / float(most); }

SleeveKind kind_of(uint32_t model) { return model / 1000 < 4 ? SleeveKind(model / 1000) : SleeveKind::short_one; }

}  // namespace

std::optional<Kit> parse(std::span<const uint8_t> record) {
  if (record.size() != 120) return std::nullopt;
  const auto word = [&](size_t at) { uint32_t w; std::memcpy(&w, &record[at], 4); return w; };
  const auto text = [&](size_t at) { const char* s = reinterpret_cast<const char*>(&record[at]); return std::string(s, strnlen(s, 16)); };
  const auto bits = [](uint32_t w, int first, int count) { return w >> first & ((1u << count) - 1); };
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

  const bool left = bits(leg, 31, 1);
  const uint32_t across = bits(leg, 21, 5);
  k.leg = {place(bits(leg, 26, 5), 28, 0.6f, 1.8f, 0.01f), left ? place(across, 29, 0.04f, 0.23f) : place(across, 29, 0.96f, 0.77f), 1 - place(bits(leg, 16, 5), 29, 0.1f, 0.24f, 1)};
  k.back = {place(bits(numbers, 5, 5), 28, 0, 1, 0.01f), 0.5f, place(bits(numbers, 0, 5), 29, 1.2f, 0)};
  k.spacing = place(bits(numbers, 10, 4), 14, 0, 1);
  k.chest = {place(bits(numbers, 24, 5), 28, 0.6f, 1.8f, 0.01f), place(bits(numbers, 19, 5), 29, 0.4f, 0.607f), 1 - place(bits(numbers, 14, 5), 29, 0.22f, 0.46f, 1)};
  k.two_digits = bits(name, 2, 1);
  const uint32_t stretch = bits(word(36), 8, 2);
  k.name = {1 - place(bits(name, 3, 6), 39, 0.95f, 0.58f, 1), place(bits(name, 9, 5), 20, 0.9f, 2.4f, 0.01f), place(stretch ? stretch : 3, 3, 0.5f, 1), int(bits(name, 14, 3))};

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
