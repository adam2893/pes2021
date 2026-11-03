// Unit cases for select_season, plus a replay of the 2026-11-03 Master League capture when
// PES_DATA (the game's Data folder) is set. The replay reads the season tables from the exe next to it.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "competition/season_select.h"
#include "formats/pesdb/pesdb.h"
#include "vfs/vfs.h"

using namespace pes::competition;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static uint32_t u32(const std::string& b, size_t o) {
  return uint8_t(b[o]) | uint8_t(b[o + 1]) << 8 | uint8_t(b[o + 2]) << 16 | uint32_t(uint8_t(b[o + 3])) << 24;
}

// Reads n bytes at virtual address va of a PE file (section table walk). Empty on failure.
static std::string pe_read(const std::string& pe, uint64_t va, size_t n) {
  if (pe.size() < 0x40) return {};
  const uint32_t nt = u32(pe, 0x3c);
  if (nt + 0x108 > pe.size()) return {};
  const uint64_t base = u32(pe, nt + 0x30) | uint64_t(u32(pe, nt + 0x34)) << 32;
  const unsigned nsec = uint8_t(pe[nt + 6]) | uint8_t(pe[nt + 7]) << 8;
  const size_t sec = nt + 0x18 + (uint8_t(pe[nt + 0x14]) | uint8_t(pe[nt + 0x15]) << 8);
  for (unsigned i = 0; i < nsec && sec + i * 40 + 40 <= pe.size(); ++i) {
    const size_t s = sec + i * 40;
    const uint64_t rva = u32(pe, s + 12), rsize = u32(pe, s + 16), raw = u32(pe, s + 20);
    if (va >= base + rva && va + n <= base + rva + rsize && raw + (va - base - rva) + n <= pe.size())
      return pe.substr(raw + (va - base - rva), n);
  }
  return {};
}

static void unit() {
  CHECK(ml_keeps_regulation(2, 1) && ml_keeps_regulation(17, 48) && ml_keeps_regulation(60, 54));
  CHECK(!ml_keeps_regulation(47, 49) && !ml_keeps_regulation(99, 53) && !ml_keeps_regulation(60, 0));
  CHECK(!ml_keeps_regulation(149, 5) && !ml_keeps_regulation(158, 5) && !ml_keeps_regulation(177, 5));
  CHECK(ml_keeps_regulation(148, 5) && ml_keeps_regulation(159, 5) && ml_keeps_regulation(172, 5));
  {  // Loader bump: key 13 stored with year 2019 fires on day 216 of 2020 only after the bump.
    std::vector<SeasonEvent> ev13 = {{13, 216, 2019, 216, 2019}};
    const IncludeEntry inc13[] = {{40, 13}};
    const uint16_t have13[] = {40};
    CHECK(select_season(ev13, inc13, have13, 216, 2020, false).empty());
    apply_loader_year_bump(ev13, 2020);
    CHECK((select_season(ev13, inc13, have13, 216, 2020, false).include == std::vector<uint16_t>{40}));
    std::vector<SeasonEvent> ev19 = {{13, 216, 2019, 216, 2019}};
    apply_loader_year_bump(ev19, 2022);
    CHECK(ev19[0].year == 2019 && ev19[0].year2 == 2019);
  }
  const SeasonEvent ev[] = {{0, 181, -1, 181, -1}, {3, 181, -1, -1, -1}, {5, 332, -1, 181, -1},
                            {9, 216, -1, 216, -1}, {12, 181, 2019, -1, -1}};
  const IncludeEntry inc[] = {{2, 0}, {17, 3}, {99, 0}, {18, 5}, {19, 9}, {20, 12}};
  const uint16_t have[] = {2, 17, 18, 19, 20};
  auto s = select_season(ev, inc, have, 181, 2020, false);
  CHECK((s.events == std::vector<int32_t>{0, 3}));
  CHECK((s.events2 == std::vector<int32_t>{0, 5}));
  CHECK((s.include == std::vector<uint16_t>{2, 17}));   // 99 dropped: not in the save
  CHECK((s.include2 == std::vector<uint16_t>{2, 18}));
  CHECK((select_season(ev, inc, have, 181, 2023, false).events == std::vector<int32_t>{0, 3, 12}));  // 2023 & 3 == 2019 & 3
  CHECK((select_season(ev, inc, have, 181, 2020, true).events == std::vector<int32_t>{0, 3, 12}));
  CHECK(select_season(ev, inc, have, 181, 2019, false).empty());  // year gate
  CHECK(select_season(ev, inc, have, 100, 2020, false).empty());
}

static void replay(const char* data) {
  std::ifstream fe(std::string(data) + "/../PES2021.exe", std::ios::binary);
  const std::string pe((std::istreambuf_iterator<char>(fe)), {});
  // Table addresses in the pinned exe (58964c5a...45ad9), FINDINGS 2026-11-03.
  const std::string evt = pe_read(pe, 0x14298ca30, 15 * 20), tab = pe_read(pe, 0x14298cb60, 246 * 20);
  CHECK(evt.size() == 15 * 20 && tab.size() == 246 * 20);
  if (fails) return;
  std::vector<SeasonEvent> events;
  for (size_t i = 0; i < 15; ++i)
    events.push_back({int32_t(u32(evt, i * 20)), int32_t(u32(evt, i * 20 + 4)), int32_t(u32(evt, i * 20 + 8)),
                      int32_t(u32(evt, i * 20 + 12)), int32_t(u32(evt, i * 20 + 16))});
  apply_loader_year_bump(events, 2020);  // as the game's loader does for a 2020 date
  {  // The real key-13 row (day 216, stored year 2019) fires in 2020 only because of the bump.
    const auto e216 = select_season(events, {}, {}, 216, 2020, false).events;
    CHECK(std::find(e216.begin(), e216.end(), 13) != e216.end());
  }
  std::vector<IncludeEntry> entries;
  for (size_t i = 0; i < 246; ++i) entries.push_back({uint16_t(u32(tab, i * 20) & 0xffff), int32_t(u32(tab, i * 20 + 16))});

  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  const auto b = vfs.read("common/etc/pesdb/CompetitionRegulation.bin");
  std::vector<uint16_t> have;
  std::vector<uint16_t> ml_kept;  // ML creation filter applied to the file, in file order
  for (const auto& g : pes::pesdb::parse_regulations(b.data(), b.size())) {
    have.push_back(g.id);
    if (ml_keeps_regulation(g.id, g.ml_class)) ml_kept.push_back(g.id);
  }

  // Captured BuildSeason include vector (P3I lines, 182 bytes of u16) and, in the second capture, the whole live
  // regulation table at creation (P2R lines, 199 rows).
  auto load = [](const char* name, std::string& bytes, std::vector<uint16_t>& live) {
    std::ifstream fc(std::string(SOURCE_DIR) + "/tests/behaviour/competition/" + name);
    for (std::string l; std::getline(fc, l);)
      if (l.rfind("P3I ", 0) == 0) {
        std::istringstream in(l.substr(4));
        for (std::string w; in >> w;) { const uint32_t v = std::stoul(w, nullptr, 16); bytes.append(reinterpret_cast<const char*>(&v), 4); }
      } else if (l.rfind("P2R ", 0) == 0) {
        live.push_back(uint16_t(std::stoul(l.substr(l.find("id=") + 3, 4), nullptr, 16)));
      }
  };
  std::string bytes, bytes2;
  std::vector<uint16_t> unused, live;
  load("p234_2026-11-03.txt", bytes, unused);
  load("p234_2026-11-03b.txt", bytes2, live);
  CHECK(bytes.size() >= 182 && bytes2.size() >= 182 && live.size() == 199);
  if (fails) return;
  std::vector<uint16_t> captured, captured2;
  for (size_t i = 0; i < 182; i += 2) captured.push_back(uint8_t(bytes[i]) | uint8_t(bytes[i + 1]) << 8);
  for (size_t i = 0; i < 182; i += 2) captured2.push_back(uint8_t(bytes2[i]) | uint8_t(bytes2[i + 1]) << 8);
  CHECK(captured == captured2);  // two new Master Leagues, same include list

  // Day 181 = season start; year 2020 (any year > 2019 with these events). Events 0 and 3 fire.
  CHECK((select_season(events, entries, have, 181, 2020, false).events == std::vector<int32_t>{0, 3}));
  // The update pack's file (download/dt80, 214 rows) is the boot table. At ML creation exactly 15 rows are gone:
  // the KONAMI Cup and its 8 replicas, KONAMI League, and the old Denmark/Belgium groups (FINDINGS 2026-11-03).
  CHECK(have.size() == 214);
  {
    std::vector<uint16_t> gone;
    for (uint16_t id : have) if (std::find(live.begin(), live.end(), id) == live.end()) gone.push_back(id);
    std::sort(gone.begin(), gone.end());
    CHECK((gone == std::vector<uint16_t>{47, 48, 99, 149, 150, 157, 158, 1071, 2095, 3119, 4143, 5167, 6191, 7215, 8239}));
    CHECK(have.size() - gone.size() == live.size());  // nothing live that the file lacks
    std::sort(ml_kept.begin(), ml_kept.end());
    CHECK(ml_kept == live);  // the ported filter gives exactly the live table (live is in id order)
  }
  // Filtered on the live table, the selection is exactly the captured list, in order.
  const auto sel = select_season(events, entries, live, 181, 2020, false).include;
  CHECK(sel == captured);
  for (uint16_t id : {99, 157, 158, 149, 150}) CHECK(std::find(live.begin(), live.end(), id) == live.end());
  std::printf("replay: %zu captured ids, %zu selected from the live table\n", captured.size(), sel.size());
}

int main() {
  unit();
  if (const char* d = std::getenv("PES_DATA"); d && *d) replay(d);
  else std::printf("replay skipped (PES_DATA not set)\n");
  std::printf(fails ? "%d failure(s)\n" : "all passed\n", fails);
  return fails != 0;
}
