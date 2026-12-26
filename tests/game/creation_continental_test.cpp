// K9: the continental entrant lists of a 1 January creation (ml/creation_continental.h) against probes 62e, 62g, 62i, 62j, 62k, 62l (six January
// Master League careers): the StoreEntrants log (se62X.json: every stored list as written, after the game's draws) and the generator
// state before each list's draws (run62X.log: D / N lines, state before each call). Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "ml/creation_continental.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

struct Store { int reg = 0; bool mode = false; std::vector<uint32_t> list; };
// se62X.json: [{"reg": n, "mode": m, "caller": "...", "list": [..]}, ...] in store order.
std::vector<Store> read_stores(const std::string& p) {
  const auto raw = slurp(p);
  const std::string s(raw.begin(), raw.end());
  std::vector<Store> out;
  for (size_t pos = 0; (pos = s.find("\"reg\":", pos)) != std::string::npos;) {
    Store st;
    st.reg = std::atoi(s.c_str() + pos + 6);
    const size_t m = s.find("\"mode\":", pos), l = s.find("\"list\": [", pos), e = s.find(']', l);
    st.mode = std::atoi(s.c_str() + m + 7) != 0;
    std::istringstream in(s.substr(l + 9, e - l - 9));
    std::string tok;
    while (std::getline(in, tok, ',')) st.list.push_back(uint32_t(std::stoul(tok)));
    out.push_back(std::move(st));
    pos = e;
  }
  return out;
}

// The run of Random calls directly before the "SE <reg> " line: the generator state before the first, and the number of calls.
struct Draws { bool found = false; std::array<uint32_t, 4> before{}; size_t calls = 0; };
Draws draws_before(const std::vector<std::string>& lines, int reg) {
  Draws d;
  const std::string tag = "SE " + std::to_string(reg) + " ";
  for (size_t i = 0; i < lines.size(); ++i) {
    if (lines[i].compare(0, tag.size(), tag) != 0) continue;
    size_t j = i;
    while (j > 0 && (lines[j - 1].compare(0, 2, "N ") == 0 || lines[j - 1].compare(0, 2, "D ") == 0)) --j;
    d.calls = i - j;
    if (!d.calls) return d;
    std::istringstream in(lines[j]);
    std::string t, tid, a, bound;
    in >> t >> tid;
    if (t == "D") in >> bound;
    in >> a;
    for (auto& v : d.before) { std::string x; in >> x; v = uint32_t(std::stoul(x, nullptr, 16)); }
    d.found = true;
    return d;
  }
  return d;
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  t.competitions.derbies = platform::read_derbies(data);

  for (const char p : {'e', 'g', 'i', 'j', 'k', 'l'}) {
    const std::string dir = std::string(priv) + "/probe62" + p + "/";
    const auto bs = slurp(dir + "out/edit62" + p + "_bs.bin");
    const auto stores = read_stores(dir + "se62" + p + ".json");
    if (bs.empty() || stores.empty()) { std::printf("probe 62%c missing: skipped\n", p); return 77; }
    std::vector<std::string> lines;
    {
      std::ifstream f(dir + "out/run62" + p + ".log");
      for (std::string l; std::getline(f, l);) lines.push_back(l);
    }
    std::map<int, Store> want;
    for (const Store& s : stores) want[s.reg] = s;
    const ml::World w = platform::load_ml_world(bs);
    auto same = [&](const char* what, int reg, const std::vector<uint32_t>& got, bool mode, const char* ctx) {
      const bool ok = want.count(reg) && want[reg].list == got && want[reg].mode == mode;
      std::printf("  62%c %s reg %d: %s (%zu built, %zu logged)\n", p, ctx, reg, ok ? "equal" : "DIFFERENT", got.size(), want.count(reg) ? want[reg].list.size() : 0);
      (void)what;
      CHECK(ok);
    };

    // Libertadores: reg 9 (not drawn) and reg 8 (dealt), seeded from the state before the reg 8 deal's first draw.
    {
      const Draws d = draws_before(lines, 8);
      CHECK(d.found);
      competition::Xorshift128 rng;
      rng.s = d.before;
      std::vector<uint32_t> trace;
      rng.trace = &trace;
      const auto got = ml::creation_libertadores(w, t, rng);
      CHECK(got.size() == 2);
      if (got.size() == 2) {
        same("lib", 9, got[0].list, got[0].mode, "list");
        same("lib", 8, got[1].list, got[1].mode, "list");
        for (const auto& [id, l] : got[1].children) same("lib", id, l, true, "child");
        CHECK(got[1].children.size() == 4);
      }
      CHECK(trace.size() == d.calls);
      std::printf("  62%c reg 8 deal: %zu draws built, %zu logged\n", p, trace.size(), d.calls);
    }
    // AFC: reg 15 (dealt in halves), seeded from the state before its deal's first draw.
    {
      const Draws d = draws_before(lines, 15);
      CHECK(d.found);
      competition::Xorshift128 rng;
      rng.s = d.before;
      std::vector<uint32_t> trace;
      rng.trace = &trace;
      const auto got = ml::creation_afc(w, t, rng);
      same("afc", 15, got.list, got.mode, "list");
      for (const auto& [id, l] : got.children) same("afc", id, l, true, "child");
      CHECK(got.children.size() == 8);
      CHECK(trace.size() == d.calls);
      std::printf("  62%c reg 15 deal: %zu draws built, %zu logged\n", p, trace.size(), d.calls);
    }
  }
  std::printf(fails ? "FAILED\n" : "creation_continental ok\n");
  return fails ? 1 : 0;
}
