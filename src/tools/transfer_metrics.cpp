// Transfer metrics of the game's own EditData dumps (Track C, guide 10). Aggregates only: nothing printed names a player or a club.
// For each interval (two dumps of one lineage) it classifies every record's change of club and prints counts and distributions; the
// numbers are the targets the CPU transfer model is calibrated to (docs/transfer-model-metrics.md).
//   transfer_metrics label:dumpA:dumpB ...      one interval each, paths relative to PES_PRIVATE
//   transfer_metrics daily:label:d1:d2:d3 ...   consecutive pairs of a daily series, one row of counts per day
// Also prints the squad-size, free-pool and position-group profile of dumpA and dumpB of every interval. The same code runs on the
// model's world (test transfer_behaviour_test), so the two are measured identically.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/transfer_metrics.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
static std::vector<std::string> split(const std::string& s, char c) {
  std::vector<std::string> v;
  size_t a = 0;
  for (size_t i = 0; i <= s.size(); ++i)
    if (i == s.size() || s[i] == c) { v.push_back(s.substr(a, i - a)); a = i + 1; }
  return v;
}

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.development.rating.complete()) { std::printf("rating tables incomplete\n"); return 1; }
  auto load = [&](const std::string& rel) {
    const auto raw = slurp(std::string(priv) + "/" + rel);
    if (raw.empty()) { std::fprintf(stderr, "missing %s\n", rel.c_str()); std::exit(1); }
    return pes::platform::load_ml_world(raw);
  };
  std::printf("window\tmetric\tvalue\n");
  for (int a = 1; a < argc; ++a) {
    auto parts = split(argv[a], ':');
    const bool daily = parts[0] == "daily";
    if (daily) parts.erase(parts.begin());
    if (parts.size() < 3) continue;
    if (!daily && parts.size() > 3) parts = {parts[0], parts[1], parts.back()};
    const std::string label = parts[0];
    World prev = load(parts[1]);
    transfer_metrics::print(label + ".start", transfer_metrics::profile(prev, tab.development));
    transfer_metrics::print(label + ".start.pd", transfer_metrics::pool_detail(prev, tab));
    for (size_t k = 2; k < parts.size(); ++k) {
      World cur = load(parts[k]);
      const bool last = k + 1 == parts.size();
      if (daily) transfer_metrics::print(label + ".d" + std::to_string(k - 1), transfer_metrics::moves(prev, cur, tab.development), true);
      if (last) {
        if (!daily) transfer_metrics::print(label, transfer_metrics::moves(prev, cur, tab.development));
        transfer_metrics::print(label + ".end", transfer_metrics::profile(cur, tab.development));
        transfer_metrics::print(label + ".end.pd", transfer_metrics::pool_detail(cur, tab));
      }
      prev = std::move(cur);
    }
  }
  return 0;
}
