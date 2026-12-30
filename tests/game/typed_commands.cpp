#include "typed_commands.h"

#include <cinttypes>
#include <cstdio>
#include <stdexcept>
#include <tuple>

#include "ml/deadline_day.h"
#include "ml/world_save.h"

using namespace pes::ml;

TypedCommands::TypedCommands(const std::string& file, uint32_t club, uint32_t seed, uint32_t seed2, uint32_t manager, int budget_level) : out_(file) {
  if (!out_) throw std::runtime_error("cannot write " + file);
  out_ << "new " << club << " seed=" << seed << " seed2=" << seed2 << " manager=" << manager << " budget=" << budget_level << '\n';
}

void TypedCommands::type(const World& w, const std::string& command) {
  if (w.date != stop_ && stop_ != 0) {
    out_ << (accepts_ ? "next accept=yes\n" : "next\n");
    accepts_ = false;
  }
  stop_ = w.date;
  out_ << command << '\n';
}

void TypedCommands::posts(const ManagerOffers& before, const World& w) {
  const ManagerOffers& now = w.manager_offers;
  for (const auto& [was, is, what] : {std::tuple{before.chosen_club, now.chosen_club, "club"}, std::tuple{before.chosen_nation, now.chosen_nation, "nation"}})
    if (was != is) type(w, is == 0xFFFFFFFFu ? std::string("drop ") + what : "take " + std::to_string(is >> 14));
}

void TypedCommands::check(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt) {
  World arrived = w;
  begin_deadline_day(arrived);  // the program counts the hours of that day; an unattended career does not
  char b[32];
  std::snprintf(b, sizeof b, "check %016" PRIx64, session_fingerprint(arrived, rng, alt));
  type(w, b);
}
