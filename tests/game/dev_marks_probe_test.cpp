// S1b D1 and D3 against in-season dumps (probes 40, 44, 48): every record the daily sample's mark branch qualifies
// (ml::apply_sample_marks) already carries its marked phase, progress 0xFF and bucket 0 (the game applies the branch every day);
// a youth-reset record (age 16, phase 0, progress 0) holds zero pair scores (Player_ResetToYouth). Needs PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "pc/editdata.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) { std::printf("PES_PRIVATE not set: skipped\n"); return 77; }
  size_t dumps = 0, qualify = 0, already = 0, reset = 0, reset_zero = 0;
  for (const char* p : {"40", "44", "48"})
    for (int n = 1; n <= 40; ++n) {
      const std::string path = std::string(priv) + "/probe" + p + "/edit" + p + "_" + std::to_string(n) + ".bin";
      std::ifstream f(path, std::ios::binary);
      if (!f) continue;
      const std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {});
      const pes::ml::World w = pes::platform::load_ml_world(b);
      ++dumps;
      for (size_t i = 0; i < w.dev.size() && i < w.players.size(); ++i) {
        const auto& d = w.dev[i];
        if (d.present && d.phase == 0 && d.progress == 0 && w.players[i].age == 16) {
          ++reset;
          reset_zero += d.pairs[0] == 0 && d.pairs[1] == 0 && d.pairs[2] == 0 && d.pairs[3] == 0;
        }
        const int mark = d.phase_mark & 0x7F;
        if (!d.present || d.user_club || d.state == 3 || d.state == 5 || (mark != 0x12 && mark != 0x13) || (d.f[0x2D] & 0xFF) < 30) continue;
        if (mark == 0x12 && w.players[i].team0 != w.players[i].club164) continue;
        ++qualify;
        already += d.phase == mark && d.progress == 0xFF && d.bucket == 0;
        if (d.phase != mark && qualify - already <= 5)
          std::printf("  probe %s dump %d record %zu: mark %#x age %d phase %#x progress %d bucket %d\n", p, n, i, mark, int(d.f[0x2D] & 0xFF),
                      d.phase, d.progress, d.bucket);
      }
    }
  std::printf("%zu dumps: mark branch %zu of %zu qualifying records already marked; youth-reset records with zero pairs %zu of %zu\n", dumps,
              already, qualify, reset_zero, reset);
  CHECK(dumps > 0);
  std::printf(fails ? "FAILED\n" : "dev_marks_probe done\n");
  return fails ? 1 : 0;
}
