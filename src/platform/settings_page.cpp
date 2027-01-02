#include "settings_page.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "choices_page.h"

namespace pes::platform {
namespace {

using ml::GeneralSettings;
using Preferences = ml::World::Preferences;

constexpr uint32_t kTitle = 1638491, kButtonHelp = 17629368;   // texts of the game
// The rows that only the modes League and Cup have (0x140AACCB0).
constexpr uint32_t kModeButtonHelp = 34078895, kPeople = 131131, kPeopleHelp = 14745664, kInjuries = 131095, kInjuriesHelp = 17629331, kFatigue = 131161, kFatigueHelp = 13238396, kOn = 7077898, kOff = 7077899;

// The rows of the page (0x140B47580), what each is called and what the box over them says about it.
enum Row : size_t { transfers, negotiation, budget, first_window, salaries, level, minutes, currency, stops, kRows };
constexpr std::array<uint32_t, kRows> kNames{3342476, 1901136, 3342477, 3342478, 3342482, 131286, 131082, 1638868, 1704567};
constexpr std::array<uint32_t, kRows> kHelp{14876697, 14876696, 14876695, 14876694, 14876693, 13238444, 17629270, 17629321, 17629363};
constexpr uint32_t kTransfers = 3342487, kNegotiation = 3342492, kBudget = 3342497, kEnabled = 3342502, kDisabled = 3342503, kWeekly = 3342544, kAnnual = 3342545, kLevel = 131346;
constexpr int kListedLevels = 6;                                                       // "Legend" (131459) only where it has been unlocked: not in this program
constexpr std::array<uint32_t, 14> kMinutes{131083, 131438, 131439, 131440, 131441, 131084, 131442, 131443, 131444, 131445, 131085, 131086, 131087, 131088};   // 0x140AACB40
static_assert(kMinutes.size() == Preferences::kMatchMinutes.size());
constexpr std::array<uint32_t, 5> kCurrencies{1638874, 1638876, 1638875, 1638877, 1638995};
struct Stop { uint32_t days, text; };
constexpr std::array<Stop, 4> kStops{{{0, 1704568}, {31, 1704569}, {1, 1704570}, {5, 1704571}}};

template <typename List, typename Same>
size_t place_in(const List& list, Same same) { return size_t(std::find_if(list.begin(), list.end(), same) - list.begin()) % list.size(); }
size_t place_of(int minutes) { return place_in(Preferences::kMatchMinutes, [&](int m) { return m == minutes; }); }
size_t place_of(uint32_t days) { return place_in(kStops, [&](const Stop& s) { return s.days == days; }); }

uint32_t value_text(const GeneralSettings& s, size_t row) {
  const Preferences& p = s.preferences;
  switch (Row(row)) {
    case transfers: return kTransfers + uint32_t(s.transfers);
    case negotiation: return kNegotiation + uint32_t(s.negotiation);
    case budget: return kBudget + uint32_t(s.budget);
    case first_window: return s.first_window ? kEnabled : kDisabled;
    case salaries: return p.weekly_salaries ? kWeekly : kAnnual;
    case level: return p.match_level < kListedLevels ? kLevel + uint32_t(p.match_level) : 131459;
    case minutes: return kMinutes[place_of(int(p.match_minutes))];
    case currency: return kCurrencies[size_t(p.currency)];
    case stops: return kStops[place_of(s.stops)].text;
    case kRows: break;
  }
  return 0;
}

// A value on with left and right; the last one is followed by the first.
void turn(GeneralSettings& s, size_t row, int by) {
  Preferences& p = s.preferences;
  const auto round = [by](size_t at, size_t of) { return (at + size_t(by > 0 ? 1 : of - 1)) % of; };
  switch (Row(row)) {
    case transfers: s.transfers = int(round(size_t(s.transfers), 5)); break;
    case negotiation: s.negotiation = int(round(size_t(s.negotiation), 5)); break;
    case budget: s.budget = int(round(size_t(s.budget), 5)); break;
    case first_window: s.first_window = !s.first_window; break;
    case salaries: p.weekly_salaries = !p.weekly_salaries; break;
    case level: p.match_level = decltype(p.match_level)(round(size_t(p.match_level), size_t(kListedLevels))); break;
    case minutes: p.match_minutes = decltype(p.match_minutes)(Preferences::kMatchMinutes[round(place_of(int(p.match_minutes)), Preferences::kMatchMinutes.size())]); break;
    case currency: p.currency = Preferences::Currency(round(size_t(p.currency), kCurrencies.size())); break;
    case stops: s.stops = kStops[round(place_of(s.stops), kStops.size())].days; break;
    case kRows: break;
  }
}

// A row that turns a value of `settings`, and `changed` is told; `settings` lives as long as the page.
ChoiceRow choice(const Pages& pages, std::shared_ptr<GeneralSettings> settings, Row row, std::function<void()> changed) {
  return {.name = kNames[row], .help = [row] { return kHelp[row]; }, .value = [&pages, settings, row] { return pages.text(value_text(*settings, row)); },
          .turn = [settings, row, changed = std::move(changed)](int by) { turn(*settings, row, by); changed(); }, .opens = nullptr, .locked = nullptr};
}

}  // namespace

void open_general_settings(Pages& pages, const GeneralSettings& settings, SettingsPageUse use, uint32_t now) {
  const auto held = std::make_shared<GeneralSettings>(settings);
  ChoicePage page{.title = kTitle, .rows = {}, .button_help = kButtonHelp, .next = use.begins};
  for (size_t i = 0; i < kRows; ++i) {
    page.rows.push_back(choice(pages, held, Row(i), [held, changed = use.changed] { changed(*held); }));
    if (!use.begins && (i == first_window || i == currency)) page.rows.back().locked = [] { return true; };
  }
  open_choices(pages, std::move(page), now);
}

void open_mode_settings(Pages& pages, ModeSettings settings, ModeSettingsUse use, uint32_t now) {
  const auto held = std::make_shared<ModeSettings>(std::move(settings));
  const auto general = std::shared_ptr<GeneralSettings>(held, &held->general);
  const auto changed = [held, changed = use.changed] { changed(*held); };
  const auto fixed = [running = !use.begins] { return running; };   // once it has begun
  const auto on_off = [&](uint32_t name, uint32_t help, bool ModeSettings::* which) {
    return ChoiceRow{.name = name, .help = [help] { return help; }, .value = [&pages, held, which] { return pages.text((*held).*which ? kOn : kOff); },
                     .turn = [held, which, changed](int) { (*held).*which = !((*held).*which); changed(); }, .opens = nullptr, .locked = fixed};
  };
  ChoicePage page{.title = kTitle, .rows = {}, .button_help = kModeButtonHelp, .next = use.begins};
  page.rows.push_back({.name = kPeople, .help = [] { return kPeopleHelp; }, .value = [held] { return std::to_string(held->people); },
                       .turn = [held, changed](int by) { held->people = (held->people - 1 + (by > 0 ? 1 : held->most_people - 1)) % held->most_people + 1; changed(); }, .opens = nullptr, .locked = fixed});
  page.rows.push_back(choice(pages, general, level, changed));
  page.rows.push_back(choice(pages, general, minutes, changed));
  page.rows.push_back(on_off(kInjuries, kInjuriesHelp, &ModeSettings::injuries));
  if (held->league) page.rows.push_back(on_off(kFatigue, kFatigueHelp, &ModeSettings::fatigue));
  open_choices(pages, std::move(page), now);
}

}  // namespace pes::platform
