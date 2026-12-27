// S1d package D: internationals_back_message (ML_UserClub_DailyUpdate 0x141330140) on captured days between two stops: the dump holds the state right after the
// daily update, so the rule for the dump's own date must give the record of that date, or none. All 508 dumps of the project agree (32 with a record,
// private-reference/s1d/back_dbg.cpp); this test keeps one of each kind of day. Skips (77) without PES_DATA / PES_PRIVATE.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  struct Case { const char* dump; uint32_t id; };
  constexpr Case kCases[] = {
      {"probe103/edit103_h2.bin", 0x29}, {"probe103/edit103_h4.bin", 0x29}, {"probe114/out/edit114_20230407.bin", 0x29}, {"probe114/out/edit114_20230613.bin", 0x29},
      {"probe43/edit43_33.bin", 0x29}, {"probe45/edit45_1.bin", 0x29}, {"probe66c/out/edit66c_3.bin", 0x29}, {"probe40/edit40_5.bin", 0x2A}, {"probe40/edit40_6.bin", 0x2A},
      {"probe40/edit40_7.bin", 0x2A}, {"probe42/edit42_12.bin", 0x2A}, {"probe48/edit48_10.bin", 0x2C}, {"probe48/edit48_11.bin", 0x2C}, {"probe71/out/edit71_185.bin", 0x2C},
      {"probe103/edit103_h1.bin", 0}, {"probe103/edit103_h8.bin", 0}, {"probe106/out/edit106_d0.bin", 0}, {"probe107/out/edit107_d0.bin", 0}, {"probe112/out/edit112_3.bin", 0},
      {"probe114/out/edit114_20230307.bin", 0}, {"probe114/out/edit114_20230502.bin", 0}, {"probe36/edit36.bin", 0}, {"probe37/edit37a.bin", 0},
      {"probe115/out/c2/edit115_t4n4w1s5_20200831.bin", 0}};
  int failures = 0, posts = 0, none = 0;
  for (const Case& c : kCases) {
    std::ifstream f(std::string(priv) + "/" + c.dump, std::ios::binary);
    const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
    if (e.empty()) { std::printf("FAIL: %s missing\n", c.dump); ++failures; continue; }
    pes::ml::World w = pes::platform::load_ml_world(e);
    std::optional<pes::ml::World::Message> game, port;
    for (auto& m : w.messages) {
      if (m.id >= 0x29 && m.id <= 0x2C && m.date == w.date) game = m;
      pes::ml::message_clear(m);
    }
    pes::ml::internationals_back_message(w, w.date, pes::ml::detail::international_duty_days(w, t.competitions, w.date).has_value());
    for (const auto& m : w.messages) if (m.id != 0xFF) port = m;
    if (game != port || (game ? game->id : 0) != c.id) { std::printf("FAIL: %s game %x port %x\n", c.dump, game ? game->id : 0, port ? port->id : 0); ++failures; }
    ++(port ? posts : none);
  }
  std::printf("internationals_back_probe: %d records and %d days without one, %d failures\n", posts, none, failures);
  return failures == 0 && posts == 14 && none == 10 ? 0 : 1;
}
