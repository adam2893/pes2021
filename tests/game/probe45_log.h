// Reader for private-reference/probe45/run45.log (the VM capture of season 2): DAY lines with the generator state, and
// the Competition_Regulation_SetEntrants (SE) / Competition_Season_DrawByRegulation (DR) lists. Test helper only.
#pragma once
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

struct P45Event {
  std::string kind;                  // "SE" or "DR"
  int reg = 0;
  std::vector<uint32_t> list;
  uint32_t date = 0;                 // date word of the latest DAY line (y | m << 16 | d << 24)
  int day = 0;                       // its day of year
  uint32_t state[4] = {0, 0, 0, 0};  // generator state at the start of that day
  std::vector<int> pe_r;             // the player-event draw results (PE lines) logged since that DAY line
};

inline std::vector<P45Event> read_probe45_log(const std::string& path) {
  std::vector<P45Event> out;
  std::ifstream f(path);
  std::string line;
  uint32_t date = 0, st[4] = {0, 0, 0, 0};
  int day = 0;
  std::vector<int> pe;
  while (std::getline(f, line)) {
    int r;
    if (line.rfind("PE ", 0) == 0 && std::sscanf(line.c_str(), "PE p %*s t %*d r %d", &r) == 1) { pe.push_back(r); continue; }
    unsigned a, b, c, d;
    int dd;
    char word[32];
    if (std::sscanf(line.c_str(), "DAY day=%d date=%31s", &dd, word) == 2) {
      day = dd;
      date = uint32_t(std::stoul(word, nullptr, 16));
      pe.clear();
      std::getline(f, line);
      if (std::sscanf(line.c_str(), "S %x %x %x %x", &a, &b, &c, &d) == 4) { st[0] = a; st[1] = b; st[2] = c; st[3] = d; }
      continue;
    }
    char kind[4];
    int reg, n;
    if (std::sscanf(line.c_str(), "%2s reg %d n %d", kind, &reg, &n) == 3 && (std::string(kind) == "SE" || std::string(kind) == "DR")) {
      P45Event e;
      e.kind = kind;
      e.reg = reg;
      e.date = date;
      e.day = day;
      e.pe_r = pe;
      for (int i = 0; i < 4; ++i) e.state[i] = st[i];
      while (int(e.list.size()) < n && std::getline(f, line)) {
        const size_t tick = line.find('`');
        if (tick == std::string::npos) break;
        std::istringstream ss(line.substr(tick + 10));
        std::string w;
        while (ss >> w && int(e.list.size()) < n) e.list.push_back(uint32_t(std::stoul(w, nullptr, 16)));
      }
      out.push_back(std::move(e));
    }
  }
  return out;
}
