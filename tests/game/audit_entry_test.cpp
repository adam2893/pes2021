// The audit's in-memory entry point (audit_core.h run_audit, constructor stage K0): a world already in memory runs one season through the
// production driver with the audit's checks. Until a constructor exists, the world comes from the probe 52 creation-boundary dump (Arsenal,
// 1 July 2020, before the game's automatic July); the entry point itself takes only the World and the exe tables. Needs PES_DATA and
// PES_PRIVATE (skips with 77 otherwise). The run is made twice in this process: the second call must write the same metrics and state
// hashes as the first (run_audit keeps no state across calls).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "audit_core.h"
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
  const pes::ml::World w = pes::platform::load_ml_world(e);
  e.clear();  // from here on only the in-memory world is used
  auto slurp = [](const std::string& p) { std::ifstream f(p); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
  std::string metrics[2], state[2];
  for (int k = 0; k < 2; ++k) {
    const std::string m = "audit_entry_metrics_" + std::to_string(k) + ".tsv", st = "audit_entry_state_" + std::to_string(k) + ".tsv";
    setenv("PES_AUDIT_METRICS", m.c_str(), 1);
    setenv("PES_AUDIT_STATE", st.c_str(), 1);
    const int rc = run_audit(w, tab, AuditRun{"in-memory world (probe 52 run 1, 1 July 2020)", 1, false});
    std::printf("run_audit call %d returned %d\n", k + 1, rc);
    if (rc != 0) return 1;
    metrics[k] = slurp(m);
    state[k] = slurp(st);
  }
  if (metrics[0].empty() || state[0].empty()) { std::printf("FAIL: no metrics or state written\n"); return 1; }
  if (metrics[0] != metrics[1] || state[0] != state[1]) { std::printf("FAIL: the second run_audit call differs from the first\n"); return 1; }
  std::printf("second call equal: metrics %zu bytes, state %zu bytes\n", metrics[0].size(), state[0].size());
  return 0;
}
