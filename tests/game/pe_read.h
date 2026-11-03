// Test helper: read n bytes at virtual address va of a PE file on disk, seeking only to the headers and the
// requested range (the pinned exe is 437 MB). Returns an empty string on any failure.
#pragma once
#include <cstdint>
#include <fstream>
#include <string>

inline uint32_t pe_u32(const std::string& b, size_t o) {
  return uint8_t(b[o]) | uint8_t(b[o + 1]) << 8 | uint8_t(b[o + 2]) << 16 | uint32_t(uint8_t(b[o + 3])) << 24;
}

inline std::string pe_read(const std::string& path, uint64_t va, size_t n) {
  std::ifstream f(path, std::ios::binary);
  std::string h(0x1000, '\0');
  if (!f.read(h.data(), h.size())) return {};
  const uint32_t nt = pe_u32(h, 0x3c);
  if (nt + 0x108 > h.size()) return {};
  const uint64_t base = pe_u32(h, nt + 0x30) | uint64_t(pe_u32(h, nt + 0x34)) << 32;
  const unsigned nsec = uint8_t(h[nt + 6]) | uint8_t(h[nt + 7]) << 8;
  const size_t sec = nt + 0x18 + (uint8_t(h[nt + 0x14]) | uint8_t(h[nt + 0x15]) << 8);
  for (unsigned i = 0; i < nsec && sec + i * 40 + 40 <= h.size(); ++i) {
    const size_t s = sec + i * 40;
    const uint64_t rva = pe_u32(h, s + 12), rsize = pe_u32(h, s + 16), raw = pe_u32(h, s + 20);
    if (va >= base + rva && va + n <= base + rva + rsize) {
      std::string out(n, '\0');
      f.clear();
      f.seekg(std::streamoff(raw + (va - base - rva)));
      return f.read(out.data(), std::streamsize(n)) ? out : std::string();
    }
  }
  return {};
}
