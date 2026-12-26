// The five-season gap audit (audit_core.cpp; formerly all of ml_audit_test.cpp). Two entry points:
//  - audit_main: the environment-driven audit of the ml_audit_test executable (PES_DATA, PES_PRIVATE and the PES_AUDIT_* variables, see
//    audit_core.cpp); it loads the start dump and calls run_audit. Its output is unchanged by the split (C2 baseline byte-identical).
//  - run_audit: the same run from a world already in memory, e.g. one a career constructor built (constructor stage K0). It needs no dump;
//    PES_AUDIT_STATE / PES_AUDIT_METRICS and the other output variables still apply. Each call starts from a fresh run state
//    (audit_core.cpp AuditRunState), so it may be called more than once per process.
// Exit codes as the audit's: 0 ran, 3 the run stopped, 4 a structural invariant broke, 2 a competition family failed (strict mode only).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "ml/ml_day.h"

struct AuditRun {
  std::string label;  // printed as the start ("AUDIT start <label>") and written as run.start_dump
  int seasons = 5;    // season switches to run; the run ends on 1 October after the last
  bool idle = false;  // true: the user club stays the user's (nobody drives it); false: it is flagged as a CPU club
  bool events = false;  // integrated policy (with idle): the daily player-event roll on World::player_events (MlOptions::player_event_step)
  // Fresh-career audit FC (docs/integrated-audit-criteria-2026-12-12.md section 3): the generator to start from (the constructor's, after the
  // creation BuildSeason); unset = the audit's fixed seed.
  std::optional<std::array<uint32_t, 4>> rng_state;
  // FC1 save / resume leg: after every step on which a checkpoint fired, the World and both generators are replaced by a save_session round
  // trip (a round trip that changes the state hash fails the run, exit 5).
  bool resume = false;
  bool resume_every = false;  // PES_AUDIT_RESUME=all: a round trip after every step (covers the calendar refill days), not only at checkpoints
  // IA2 (docs/ia2-scripted-user-criteria-2026-12-14.md): the scripted user scenario (audit_script.h), run as steps of one day each with the
  // script applied between them; empty = the single run_until call of every other policy. Implies the player-event offers.
  std::string script;
  // How a fresh career was created, for the run written down as typed commands (PES_AUDIT_COMMANDS).
  struct Fresh { uint32_t club, seed, coach; int level; };
  std::optional<Fresh> fresh;
};

int audit_main();
int run_audit(pes::ml::World world, const pes::ml::MlTables& tab, const AuditRun& run);
