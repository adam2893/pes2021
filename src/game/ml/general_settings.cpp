#include "ml/general_settings.h"

#include <algorithm>
#include <array>
#include <stdexcept>

namespace pes::ml {

const char* settings_fault(const GeneralSettings& s) {
  const auto level = [](int v) { return v >= 0 && v <= 4; };
  if (!level(s.transfers) || !level(s.negotiation) || !level(s.budget)) return "transfers, negotiation and budget have the levels 0 to 4";
  if (s.stops != 0 && s.stops != 1 && s.stops != 5 && s.stops != 31) return "the game stops at progress, every day, every 5 days or never";
  if (s.preferences.currency > World::Preferences::Currency::real) return "unknown currency";
  if (s.preferences.match_level > World::Preferences::kHighestLevel) return "unknown match level";
  const auto& times = World::Preferences::kMatchMinutes;
  if (std::find(times.begin(), times.end(), s.preferences.match_minutes) == times.end()) return "no such match time";
  if (s.preferences.attire > World::Preferences::Attire::sportswear) return "unknown attire";
  return nullptr;
}

GeneralSettings general_settings(const World& w) {
  return {int(w.agents.difficulty), int(w.renewal_setting), int(w.finance.level), w.contract_gate, w.transfer_stops, w.preferences};
}

void change_settings(World& w, const GeneralSettings& s) {
  if (const char* fault = settings_fault(s)) throw std::invalid_argument(fault);
  w.agents.difficulty = uint8_t(s.transfers);
  w.renewal_setting = uint8_t(s.negotiation);
  w.finance.level = s.budget;
  w.transfer_stops = s.stops;
  const auto currency = w.preferences.currency;
  w.preferences = s.preferences;
  w.preferences.currency = currency;
}

void set_auto_save(World& w, bool on) { w.auto_save = on; }
bool saves_itself(const World& w) { return w.auto_save && stops_for_manager(w, w.date); }

int64_t shown_money(const World& w, int64_t hundreds) {
  constexpr std::array<int64_t, 5> kRates{12500, 100, 110, 90, 430};
  constexpr int64_t kMost = 999'999'900'000;
  return std::min(hundreds * kRates.at(size_t(w.preferences.currency)), kMost);
}

int32_t shown_salary(const World& w, int32_t salary) {
  return w.preferences.weekly_salaries ? std::clamp(int32_t(float(salary) / 52.0f), -99'999'999, 99'999'999) : salary;
}

uint32_t salary_text(const World& w) { return w.preferences.weekly_salaries ? 3342483 : 3342504; }

}  // namespace pes::ml
