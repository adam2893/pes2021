#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include "competition/fixtures.h"
#include "pe_read.h"
using namespace pes::competition;
int main(int, char** argv) {
  const std::string exe = argv[2];
  auto b = pe_read(exe, 0x14298ed80, 38 * 12);
  std::vector<RoundDate> base; for (int i = 0; i < 38; ++i) base.push_back({int32_t(pe_u32(b, i*12)), int32_t(pe_u32(b, i*12+4)), int32_t(pe_u32(b, i*12+8))});
  auto list = [&](uint64_t a, int n) { auto s = pe_read(exe, a, n*4); std::vector<int32_t> v; for (int i = 0; i < n; ++i) v.push_back(int32_t(pe_u32(s, i*4))); return v; };
  auto d14 = list(0x14298ef78, 12), d16 = list(0x14298ef58, 8), d18 = list(0x14298ef48, 4);
  std::map<unsigned, unsigned> teams = {{17,20},{18,20},{19,20},{20,20},{21,18},{22,18},{50,20},{116,16},{118,18}};
  std::ifstream f(argv[1]);
  for (std::string l; std::getline(f, l);) {
    unsigned id, n; if (sscanf(l.c_str(), "DT id=%u n=%u:", &id, &n) != 2 || !teams.count(id)) continue;
    auto want = big_league_calendar(base, teams[id], d14, d16, d18);
    std::istringstream in(l.substr(l.find(':') + 1)); int ok = want.size() == n; size_t k = 0;
    for (int d, r, fl; ; ++k) { char c1, c2; if (!(in >> d >> c1 >> r >> c2 >> fl)) break; if (k >= want.size() || want[k].day != d || want[k].round != r || want[k].flags != fl) ok = 0; }
    std::printf("id %u (%u teams): game %u entries, port %zu -> %s\n", id, teams[id], n, want.size(), ok && k == n ? "MATCH" : "DIFF");
  }
}
