// "General Settings" of a career: the nine rows the original's page has, at the beginning and later (0x140B47580 builds it, 0x140B471E0 stores it), and what
// two of them do to every amount that is shown (0x141565F50, 0x141568470). Static, confirmed by the page's own values of 31 December 2026.
#pragma once
#include <cstdint>

#include "ml/ml_day.h"

namespace pes::ml {

struct GeneralSettings {
  int transfers = 2, negotiation = 2, budget = 2;   // 0 to 4
  bool first_window = true;                         // fixed when the career has begun, as the currency is
  uint32_t stops = 0;                               // World::transfer_stops: 0, 31, 1 or 5
  World::Preferences preferences;
  bool operator==(const GeneralSettings&) const = default;
};
// Why these cannot be set; null when they can.
const char* settings_fault(const GeneralSettings& s);
GeneralSettings general_settings(const World& w);
// In a career that runs: everything but the first window and the currency, which stay. Throws std::invalid_argument on a fault.
void change_settings(World& w, const GeneralSettings& s);

// "Auto-save": whether the career saves itself now that its main menu is about to appear (0x14130B6A0): on the days the game stops for him.
void set_auto_save(World& w, bool on);
bool saves_itself(const World& w);

// An amount of the game (units of 100) in the career's currency.
int64_t shown_money(const World& w, int64_t hundreds);
// A yearly salary as it is shown: the same, or a week's.
int32_t shown_salary(const World& w, int32_t salary);
uint32_t salary_text(const World& w);   // "Annual salary", "Weekly salary" (0x1415684D0)

}  // namespace pes::ml
