// The port's side of spec_ml_settings.py: "<kind> <setting> <date hex> <value>" per case ("?" = the port reports it cannot answer).
// usage: settings_port <edit.bin> <PES2021.exe>. Build, after build-opt's libraries:
//   clang++ -std=c++20 -O2 -ffp-contract=off -Isrc -Isrc/game -Isrc/engine -Isrc/platform src/tools/oracle/settings_port.cpp \
//     src/platform/pc/editdata.cpp src/platform/pc/exe_tables.cpp build-opt/libpes_game.a build-opt/libpes_engine.a -lz -o <out>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/user_dev_pass.h"
#include "ml/user_renewal.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  std::ifstream f(argv[1], std::ios::binary);
  const std::vector<uint8_t> b{std::istreambuf_iterator<char>(f), {}};
  World w = pes::platform::load_ml_world(b);
  const MlTables t = pes::platform::read_ml_tables(argv[2]);
  const int64_t today = day_number(w.date);
  for (int64_t n = today; n < today + 365; ++n) {
    w.date = date_from_day_number(n);
    std::printf("turn 0 %x %d\n", w.date, int(window_month_turn(w, t.competitions)));
  }
  w.date = date_from_day_number(today);
  for (uint32_t stops : {0u, 1u, 5u, 31u}) {
    w.transfer_stops = stops;
    for (int64_t n = today; n < today + 365; ++n) {
      const uint32_t d = date_from_day_number(n);
      const int s = event_day_status(w, d, w.duty_from, w.august_start);
      std::printf("status %u %x %d\n", stops, d, s != 2 && season_event_day(t.competitions, d) ? 1 : s);
    }
  }
  for (int fw = 0; fw < 2; ++fw) {
    w.contract_gate = fw != 0;
    for (int64_t n = day_number(w.season_start) - 40; n < day_number(w.season_start) + 400; n += 1) {
      const uint32_t d = date_from_day_number(n);
      const auto open = first_window_open(w, d);
      if (open) std::printf("gate %d %x %d\n", fw, d, int(w.scene_active && *open));
      else std::printf("gate %d %x ?\n", fw, d);
    }
  }
}
