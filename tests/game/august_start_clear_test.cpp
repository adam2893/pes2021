// ML_DayDriver's August-start flag clear (0x14130677C-0x1413067E6, session 129): EditData +0x1795D25 stays 1 while the date is before the
// season start +0x178946C and is 0 from the first step that reaches it. Dumps: 1 on the 1 July 2020 creation day only, 0 in every
// August-career dump from 1 August 2020. The world is the probe 52 creation dump (Arsenal, 1 July 2020). Needs PES_DATA and PES_PRIVATE
// (skips with 77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/ml_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  std::ifstream f(std::string(priv) + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty() || !tab.complete()) { std::printf("probe 52 dump or exe tables missing: skipped\n"); return 77; }
  pes::ml::World w = pes::platform::load_ml_world(e);
  const uint32_t start = pes::ml::make_date(2020, 8, 1);
  if (!w.august_start || w.season_start != start) { std::printf("FAIL: creation dump: flag %d, season start not 2020-08-01\n", int(w.august_start)); return 1; }
  pes::competition::Xorshift128 rng;
  const pes::ml::MlOptions opt;
  for (int k = 0; k < 80 && pes::ml::date_before(w.date, start); ++k) {
    if (!w.august_start) { std::printf("FAIL: flag cleared before the season start (%08x)\n", unsigned(w.date)); return 1; }
    pes::ml::run_day(w, tab, rng, nullptr, opt);
  }
  if (pes::ml::date_before(w.date, start)) { std::printf("FAIL: 80 steps did not reach the season start\n"); return 1; }
  if (w.august_start) { std::printf("FAIL: flag still set on reaching the season start (%08x)\n", unsigned(w.date)); return 1; }
  std::printf("flag cleared on reaching %04u-%02u-%02u\n", w.date & 0xFFFF, w.date >> 16 & 0xFF, w.date >> 24);
  return 0;
}
