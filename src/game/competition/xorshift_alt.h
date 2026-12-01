// The game's second random generator (read 2026-12-01, FINDINGS "B7a id 39"): a process-level object the game creates at boot
// (Random_GlobalAlt_Create 0x140E83E50 from a subsystem init) and seeds from a tick count (Random_XorshiftAlt_SeedFromClock 0x140E83F10).
// It is not in the save. Users: OwnerWatchCpFinal (owner objective 39) through Random_GlobalAlt_Below (0x140EA19F0), and match code.
// The host owns one instance and chooses the seed (fixed in audits and tests, clock-based in play: the caller's decision, not game code's).
#pragma once

#include <array>
#include <cstdint>

namespace pes::competition {

struct XorshiftAlt {
  std::array<uint32_t, 4> s{};

  // Random_XorshiftAlt_SeedFromClock: a four-channel LCG object (0x140A923F0: channels 0x2F3D0..0x2F3D3, ranges 100, 5000, 32768, 32768)
  // gets `seed` in channel 2 (0x140A928A0); the four state words are four channel-2 draws (0x140A92470): x = x * 0xD2DD4D1D + 0x4513
  // (31 bits), value = (uint)(float(x) * 2^-31 * 32768.0f), at most 32767.
  static XorshiftAlt from_seed(uint32_t seed) {
    XorshiftAlt r;
    uint32_t x = seed;
    for (uint32_t& w : r.s) {
      x = (x * 0xD2DD4D1Du + 0x4513u) & 0x7FFFFFFFu;
      const float f = float(x) * 4.656612873077393e-10f * 32768.0f;
      const uint64_t v = uint64_t(f);
      w = v < 32768 ? uint32_t(v) : 32767u;
    }
    return r;
  }

  // Random_XorshiftAlt_Below (0x140E83EC0): 0 for n == 0 (no step); else t = x ^ x << 11, shift the words, w' = (((w >> 11) ^ t) >> 8) ^ w ^ t
  // (not the main generator's xorshift128 rule), returns w' % n.
  uint32_t below(uint32_t n) {
    if (n == 0) return 0;
    const uint32_t t = s[0] << 11 ^ s[0];
    s[0] = s[1];
    s[1] = s[2];
    const uint32_t w = s[3];
    s[2] = w;
    s[3] = ((w >> 11 ^ t) >> 8) ^ w ^ t;
    return s[3] % n;
  }
};

// Random_GlobalAlt_Below (0x140EA19F0): 0 when the object does not exist, else its below(n).
inline uint32_t global_alt_below(XorshiftAlt* alt, uint32_t n) { return alt ? alt->below(n) : 0; }

}  // namespace pes::competition
