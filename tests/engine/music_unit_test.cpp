// The order of the songs: every song of a round once, never the one that was heard last; and damaged sound files are refused, not read past their end.
#include <algorithm>
#include <cstdio>
#include <numeric>
#include <set>

#include "audio/music.h"
#include "formats/acb/acb.h"
#include "formats/hca/hca.h"

static int faults = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++faults; } } while (0)

template <typename E, typename F> bool refused(F f) { try { f(); } catch (const E&) { return true; } return false; }

int main() {
  using namespace pes;
  std::mt19937 lots(3);
  CHECK(audio::song_order(0, std::nullopt, lots).empty());
  CHECK(audio::song_order(1, 0, lots) == std::vector<size_t>{0});
  size_t skipped = 0;
  for (size_t n = 2; n < 40; ++n) {
    for (size_t round = 0; round < 20; ++round) {
      const size_t last = round % n;
      auto order = audio::song_order(n, last, lots);
      CHECK(order.size() == n && order.front() != last);
      // As in the original the place to look from is never 0: the first song only follows when the search comes round from the last one.
      if (order.front() == 0) { CHECK(last == n - 1); ++skipped; }
      std::sort(order.begin(), order.end());
      std::vector<size_t> all(n);
      std::iota(all.begin(), all.end(), 0);
      CHECK(order == all);
    }
  }
  CHECK(skipped > 0);
  std::mt19937 a(9), b(9);
  CHECK(audio::song_order(12, 3, a) == audio::song_order(12, 3, b));

  CHECK(acb::cutoff_hz(0) > 23.9f && acb::cutoff_hz(0) < 24.1f && acb::cutoff_hz(1) > 23990 && acb::cutoff_hz(1) < 24010);
  CHECK(refused<acb::Error>([] { acb::parse_bank({}); }));
  CHECK(refused<acb::Error>([] { acb::parse_bank(std::vector<uint8_t>(64, 0x40)); }));
  CHECK(refused<acb::Error>([] { acb::parse_project({'@', 'U', 'T', 'F', 0, 0, 0, 9}); }));
  const std::vector<uint8_t> list{'A', 'F', 'S', '2', 1, 4, 2, 0, 200, 0, 0, 0, 32, 0, 0, 0};   // 200 waves, and no room for them
  CHECK(refused<acb::Error>([&] { acb::parse_wave_list(list.data(), list.size(), list.size()); }));
  for (const size_t n : {0u, 4u, 95u, 400u}) CHECK(refused<hca::Error>([&] { hca::Wave(std::make_shared<const std::vector<uint8_t>>(n, uint8_t(0x55))); }));
  std::printf(faults ? "music unit: %d faults\n" : "music unit: ok\n", faults);
  return faults ? 1 : 0;
}
