// Golden test: load pesdb tables through the VFS and compare counts and the SHA-256 of a canonical
// text dump with the Python oracle (src/tools/oracles/pesdb_oracle.py). Skips with 77 if PES_DATA is unset.
// Usage: pesdb_golden_test <golden_dir>   (golden_dir/tables.txt lines: table \t count \t sha256)
// Set PESDB_DUMP_DIR to also write the dumps (derived data: a folder in private-reference/).
#include <sys/resource.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

#include "formats/pesdb/pesdb.h"
#include "sha256.h"
#include "vfs/vfs.h"

using namespace pes::pesdb;

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("pesdb_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  if (argc < 2) { std::printf("usage: pesdb_golden_test <golden_dir>\n"); return 2; }
  std::map<std::string, std::pair<std::string, std::string>> want;  // table -> count, sha
  std::ifstream g(std::string(argv[1]) + "/tables.txt");
  for (std::string l; std::getline(g, l);) {
    std::stringstream ss(l);
    std::string t, n, h;
    std::getline(ss, t, '\t'); std::getline(ss, n, '\t'); std::getline(ss, h, '\t');
    want[t] = {n, h};
  }
  if (want.size() != 6) { std::printf("tables.txt: expected 6 tables\n"); return 1; }

  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  auto file = [&](const char* t) { return vfs.read(std::string("common/etc/pesdb/") + t + ".bin"); };
  int failures = 0;
  auto report = [&](const char* t, size_t count, const std::string& dump) {
    const std::string sha = sha256_hex(reinterpret_cast<const uint8_t*>(dump.data()), dump.size());
    const bool ok = want[t].first == std::to_string(count) && want[t].second == sha;
    std::printf("%-17s %6zu rows  %s  [%s]\n", t, count, vfs.source(std::string("common/etc/pesdb/") + t + ".bin").c_str(), ok ? "match" : "MISMATCH");
    if (!ok) ++failures;
    if (const char* d = std::getenv("PESDB_DUMP_DIR")) std::ofstream(std::string(d) + "/" + t + ".txt", std::ios::binary) << dump;
  };
  try {
    std::string s;
    auto b = file("Player");
    auto players = parse_players(b.data(), b.size());
    for (const auto& p : players) {
      s += std::to_string(p.id) + '\t' + std::to_string(p.nationality) + '\t' + std::to_string(p.age) + '\t' +
           std::to_string(p.height_cm) + '\t' + std::to_string(p.weight_kg) + '\t' + std::to_string(p.registered_position) + '\t' +
           std::to_string(p.playing_style);
      for (const auto& n : p.names) s += '\t' + n;
      s += '\n';
    }
    report("Player", players.size(), s);
    s.clear(); b = file("Team");
    auto teams = parse_teams(b.data(), b.size());
    for (const auto& t : teams) s += std::to_string(t.id) + '\t' + std::to_string(t.coach) + '\t' + t.name + '\n';
    report("Team", teams.size(), s);
    s.clear(); b = file("Competition");
    auto comps = parse_competitions(b.data(), b.size());
    for (const auto& c : comps)
      s += std::to_string(c.id) + '\t' + std::to_string(c.area) + '\t' + std::to_string(c.parent) + '\t' + std::to_string(c.flags) + '\t' + c.code + '\n';
    report("Competition", comps.size(), s);
    s.clear(); b = file("CompetitionEntry");
    auto entries = parse_entries(b.data(), b.size());
    for (const auto& e : entries)
      s += std::to_string(e.team_id) + '\t' + std::to_string(e.row_id) + '\t' + std::to_string(e.comp_id) + '\t' + std::to_string(e.slot) + '\n';
    report("CompetitionEntry", entries.size(), s);
    s.clear(); b = file("CompetitionKind");
    auto kinds = parse_kinds(b.data(), b.size());
    for (const auto& k : kinds) s += std::to_string(k.id) + '\t' + k.code + '\n';
    report("CompetitionKind", kinds.size(), s);
    s.clear(); b = file("CompetitionRegulation");
    auto regs = parse_regulations(b.data(), b.size());
    for (const auto& g : regs)
      s += std::to_string(g.id) + '\t' + std::to_string(g.comp_id) + '\t' + std::to_string(g.parent) + '\t' + std::to_string(g.group) + '\t' +
           std::to_string(g.teams) + '\t' + std::to_string(g.seeded) + '\t' + g.code + '\t' + g.name_en + '\n';
    report("CompetitionRegulation", regs.size(), s);
  } catch (const std::exception& ex) {
    std::printf("error: %s\n", ex.what());
    return 1;
  }
  rusage ru{};
  getrusage(RUSAGE_SELF, &ru);
#ifdef __APPLE__
  const double mb = ru.ru_maxrss / 1048576.0;  // bytes on macOS
#else
  const double mb = ru.ru_maxrss / 1024.0;     // KiB elsewhere
#endif
  std::printf("pesdb golden: %d failed, peak RSS %.1f MB (mount + load all five tables)\n", failures, mb);
  return failures ? 1 : 0;
}
