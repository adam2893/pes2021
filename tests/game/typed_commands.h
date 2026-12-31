// A career run by a test, written down as the commands a person would type into the program (src/platform/career_cli.h), with the career's fingerprint
// at every stop. Typed in, they must give the same career: the program's `check` fails otherwise.
#pragma once
#include <cstdint>
#include <fstream>
#include <string>

#include "ml/ml_day.h"

class TypedCommands {
 public:
  // The start of the career: seed for the constructor, seed2 for the game's second generator.
  TypedCommands(const std::string& file, uint32_t club, uint32_t seed, uint32_t seed2, uint32_t manager, int budget_level);
  // A command at the stop w.date; the first one of a stop is preceded by "next".
  void type(const pes::ml::World& w, const std::string& command);
  // The day ended by itself after the last command (no hours left on the deadline day): no "next" for it.
  void day_ended(const pes::ml::World& w) { stop_ = w.date; }
  // He took the sales nobody can refuse before going on (ml/going_on.h): the coming "next" says so.
  void accepts_sales() { accepts_ = true; }
  // What he chose among the posts offered, from the state before and after.
  void posts(const pes::ml::ManagerOffers& before, const pes::ml::World& w);
  // The last line of a stop.
  void check(const pes::ml::World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt);

 private:
  std::ofstream out_;
  uint32_t stop_ = 0;
  bool accepts_ = false;
};
