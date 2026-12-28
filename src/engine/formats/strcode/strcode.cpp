#include "formats/strcode/strcode.h"

#include <bit>
#include <string>
#include <utility>

namespace pes {
namespace {

constexpr uint64_t k0 = 0xc3a5c85c97cb3127, k1 = 0xb492b66fbe98f273, k2 = 0x9ae16a3b2f90404f, k3 = 0xc949d7c7509e6557;

uint64_t load(const std::string& s, size_t at, int bytes) {
  uint64_t v = 0;
  for (int i = 0; i < bytes; ++i) v |= static_cast<uint64_t>(static_cast<uint8_t>(s[at + i])) << (8 * i);
  return v;
}
uint64_t u64(const std::string& s, size_t at) { return load(s, at, 8); }
uint64_t shift_mix(uint64_t v) { return v ^ (v >> 47); }
uint64_t hash_16(uint64_t u, uint64_t v) {
  constexpr uint64_t mul = 0x9ddfea08eb382d69;
  const uint64_t a = shift_mix((u ^ v) * mul);
  return shift_mix((v ^ a) * mul) * mul;
}

uint64_t up_to_16(const std::string& s) {
  const size_t n = s.size();
  if (n > 8) {
    const uint64_t a = u64(s, 0), b = u64(s, n - 8);
    return hash_16(a, std::rotr(b + n, static_cast<int>(n))) ^ b;
  }
  if (n >= 4) return hash_16(n + (load(s, 0, 4) << 3), load(s, n - 4, 4));
  if (n == 0) return k2;
  const uint32_t a = static_cast<uint8_t>(s[0]), b = static_cast<uint8_t>(s[n >> 1]), c = static_cast<uint8_t>(s[n - 1]);
  return shift_mix((a + (b << 8)) * k2 ^ static_cast<uint32_t>(n + (c << 2)) * k3) * k2;
}
uint64_t up_to_32(const std::string& s) {
  const size_t n = s.size();
  const uint64_t a = u64(s, 0) * k1, b = u64(s, 8), c = u64(s, n - 8) * k2, d = u64(s, n - 16) * k0;
  return hash_16(std::rotr(a - b, 43) + std::rotr(c, 30) + d, a + std::rotr(b ^ k3, 20) - c + n);
}
uint64_t up_to_64(const std::string& s) {
  const size_t n = s.size();
  const auto half = [&](uint64_t a, uint64_t z, size_t at) {
    uint64_t b = std::rotr(a + z, 52), c = std::rotr(a, 37);
    a += u64(s, at), c += std::rotr(a, 7), a += u64(s, at + 8);
    return std::pair{a + z, b + std::rotr(a, 31) + c};
  };
  const auto [vf, vs] = half(u64(s, 0) + (n + u64(s, n - 16)) * k0, u64(s, 24), 8);
  const auto [wf, ws] = half(u64(s, 16) + u64(s, n - 32), u64(s, n - 8), n - 24);
  return shift_mix(shift_mix((vf + ws) * k2 + (wf + vs) * k0) * k0 + vs) * k2;
}

using Pair = std::pair<uint64_t, uint64_t>;
Pair weak_32(const std::string& s, size_t at, uint64_t a, uint64_t b) {
  const uint64_t w = u64(s, at), z = u64(s, at + 24);
  a += w;
  b = std::rotr(b + a + z, 21);
  const uint64_t c = a;
  a += u64(s, at + 8), a += u64(s, at + 16), b += std::rotr(a, 44);
  return {a + z, b + c};
}

uint64_t city_64(const std::string& s) {
  const size_t n = s.size();
  if (n <= 16) return up_to_16(s);
  if (n <= 32) return up_to_32(s);
  if (n <= 64) return up_to_64(s);
  uint64_t x = u64(s, n - 40), y = u64(s, n - 16) + u64(s, n - 56), z = hash_16(u64(s, n - 48) + n, u64(s, n - 24));
  Pair v = weak_32(s, n - 64, n, z), w = weak_32(s, n - 32, y + k1, x);
  x = x * k1 + u64(s, 0);
  for (size_t at = 0, end = (n - 1) & ~size_t{63}; at < end; at += 64) {
    x = std::rotr(x + y + v.first + u64(s, at + 8), 37) * k1;
    y = std::rotr(y + v.second + u64(s, at + 48), 42) * k1;
    x ^= w.second, y += v.first + u64(s, at + 40);
    z = std::rotr(z + w.first, 33) * k1;
    v = weak_32(s, at, v.second * k1, x + w.first);
    w = weak_32(s, at + 32, z + w.second, y + u64(s, at + 16));
    std::swap(z, x);
  }
  return hash_16(hash_16(v.first, w.first) + shift_mix(y) * k1 + z, hash_16(v.second, w.second) + x);
}

}  // namespace

uint32_t strcode32(std::string_view name) {
  const uint64_t seed = name.empty() ? 0 : (static_cast<uint64_t>(static_cast<uint8_t>(name[0])) << 16) + name.size();
  std::string with_end(name);
  with_end.push_back('\0');  // the game hashes the closing zero too
  return static_cast<uint32_t>(hash_16(city_64(with_end) - k2, seed));
}

}  // namespace pes
