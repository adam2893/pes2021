#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "competition/fixtures.h"
#include "pe_read.h"
using namespace pes::competition;
int main(int, char** argv) {
  std::vector<uint32_t> teams;
  { std::ifstream g(argv[2]); for (std::string l; std::getline(g, l);) if (l.rfind("RTT id=17 ", 0) == 0) { std::istringstream in(l.substr(l.find("flag=") + 7)); for (std::string h; in >> h;) teams.push_back(std::stoul(h, nullptr, 16)); } }
  auto b = pe_read(argv[3], 0x14298ed80, 38 * 12); std::vector<RoundDate> base;
  for (int i = 0; i < 38; ++i) base.push_back({int32_t(pe_u32(b, i*12)), int32_t(pe_u32(b, i*12+4)), int32_t(pe_u32(b, i*12+8))});
  const auto ms = league_matches(league_round_table(20, 2, false), teams);
  std::ifstream f(argv[1]); int k = 0, bad = 0;
  for (std::string l; std::getline(f, l);) {
    unsigned day, id, rec0, w4, a, bb;
    if (sscanf(l.c_str(), "PM day=%u id=%u rec0=%u w4=%x a=%x b=%x", &day, &id, &rec0, &w4, &a, &bb) != 6) continue;
    const auto& m = ms[k];
    bool ok = id == unsigned(k) && rec0 == id && (w4 & 0xffff) == 17 && ((w4 >> 16) & 0xfff) == m.round && ((w4 >> 28) & 3) == 2 && a == m.slot14 && bb == m.slot18 && int(day) == match_day(base, m.round);
    if (!ok && bad++ < 6) std::printf("diff k=%d: game day %u r %u a %x b %x | port r %u a %x b %x day %d\n", k, day, (w4>>16)&0xfff, a, bb, m.round, m.slot14, m.slot18, match_day(base, m.round));
    ++k;
  }
  std::printf("%d matches, %d differ (port has %zu)\n", k, bad, ms.size());
}
