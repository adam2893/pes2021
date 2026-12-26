// Saved in one process, carried on in another, at every stop of an audited career (guide 18, S2 package A acceptance 1).
//
// Writer (PES_AUDIT_SAVES=<folder>): the uninterrupted run saves its state before each step into a slot of real files (ml/save_slots.h over
// platform/file_storage.h) and notes a fingerprint of the state each step ended in. It changes nothing in the run.
// Checker (PES_AUDIT_SAVES_CHECK=<folder>, the same career's settings, another process): loads each file, runs the one step that follows and
// compares the fingerprints. It goes from the last stop to the first, so that anything the program kept outside the World and the generators
// would come from a later day of the career and show. A checked file is removed.
#pragma once
#include <string>

#include "ml/ml_day.h"
#include "competition/xorshift_alt.h"
#include "file_storage.h"

class SaveTrail {
 public:
  explicit SaveTrail(const std::string& folder);
  void before_step(const pes::ml::World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt);
  void after_step(const pes::ml::World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt);

 private:
  pes::platform::FileStorage files_;
  std::string ends_;  // the fingerprints' file, a line per step
  int stop_ = 0;
};

// `until` and `opt` as the writer's run had them (opt.alt_random is replaced). Prints the counts; returns the number of differing stops, or -1
// when there is nothing to check.
int check_save_trail(const std::string& folder, const pes::ml::MlTables& tab, uint32_t until, pes::ml::MlOptions opt);
