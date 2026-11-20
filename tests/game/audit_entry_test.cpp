// The audit's in-memory entry point (audit_core.h run_audit, constructor stage K0): a world already in memory runs one season through the
// production driver with the audit's checks. Until a constructor exists, the world comes from the probe 52 creation-boundary dump (Arsenal,
// 1 July 2020, before the game's automatic July); the entry point itself takes only the World and the exe tables. Needs PES_DATA and
// PES_PRIVATE (skips with 77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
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
  tab.derbies = pes::platform::read_derbies(data);
  std::ifstream f(std::string(priv) + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty() || !tab.complete()) { std::printf("probe 52 dump or exe tables missing: skipped\n"); return 77; }
  pes::ml::World w = pes::platform::load_ml_world(e);
  e.clear();  // from here on only the in-memory world is used
  const int rc = run_audit(std::move(w), tab, AuditRun{"in-memory world (probe 52 run 1, 1 July 2020)", 1, false});
  std::printf("run_audit returned %d\n", rc);
  return rc == 0 ? 0 : 1;
}
