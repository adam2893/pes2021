#pragma once
// Research input (not production): the CPU agents' four search layers from a probe log. The game keeps them on the agent's heap object
// and in the save, not in EditData, so a World loaded from an EditData dump cannot know them; probes 69-72 log them as a LAYERS block
// (one "LAYER k obj=.. d0=.. cursor=c kind=set batch=b n=N" line per layer, followed by N "L k hhhhhhhh" club-handle lines).

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include "ml/ml_day.h"

namespace pes::pc {

// Fills layers from the first complete LAYERS block of the log and sets layers_built. False (layers untouched only if no LAYER line was
// read) when the file has no complete block or a layer's club count differs from its n.
inline bool load_probe_layers(const std::string& path, pes::ml::World::AgentState& agents) {
  std::ifstream lf(path);
  std::string l;
  int seen = 0;
  unsigned want[4] = {};
  while (std::getline(lf, l) && seen < 5) {
    if (!l.empty() && l.back() == '\r') l.pop_back();  // cdb logs end lines with CR LF
    unsigned a = 0, cur = 0, set = 0, n = 0;
    char h[9] = {};
    if (std::sscanf(l.c_str(), "LAYER %u obj=%*s d0=%*s cursor=%u kind=%u batch=%*u n=%u", &a, &cur, &set, &n) == 4 && a < 4) {
      auto& L = agents.layers[a];
      L = {};
      L.layer = int(a); L.cursor = cur; L.set = int(set);
      want[a] = n;
      seen = int(a) + 1;
    } else if (seen && std::sscanf(l.c_str(), "L %u %8s", &a, h) == 2 && a < 4 && l.size() == 12) {
      agents.layers[a].clubs.push_back(uint32_t(std::strtoul(h, nullptr, 16)));
    } else if (seen == 4 && l.rfind("L ", 0) != 0) {
      break;
    }
  }
  if (seen != 4) return false;
  for (unsigned k = 0; k < 4; ++k) if (agents.layers[k].clubs.size() != want[k]) return false;
  agents.layers_built = true;
  return true;
}

}  // namespace pes::pc
