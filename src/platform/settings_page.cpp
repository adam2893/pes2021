#include "settings_page.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "screens/settings_view.h"

namespace pes::platform {
namespace {

using ml::GeneralSettings;
using Preferences = ml::World::Preferences;
using screens::SettingsView;

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kTitle = 1638491, kButtonHelp = 17629368;   // texts of the game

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

class GeneralSettingsPage : public Page {
 public:
  GeneralSettingsPage(Pages& pages, const GeneralSettings& settings, SettingsPageUse use, uint32_t now)
      : pages_(pages), settings_(settings), use_(std::move(use)),
        view_(pages.lib(), {pages.text(kTitle), "", use_.begins ? pages.text(kOk) : "", 5}, rows(), now) {
    if (use_.begins) view_.focus(kRows, now);
    help();
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    const size_t row = view_.focus();
    if (in.step) {
      if (view_.move(*in.step, now)) { help(); return; }
      const int by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
      if (!by || row == kRows || locked(row)) return;
      turn(settings_, row, by);
      use_.changed(settings_);
      view_.rows(rows(), now);
    } else if (in.confirm && row == kRows) {
      use_.begins(now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kReturnButton, pages_.text(kReturn)}};
    if (view_.focus() == kRows) out.insert(out.begin(), {ui::kConfirmButton, pages_.text(kConfirm)});
    return out;
  }

 private:
  bool locked(size_t row) const { return !use_.begins && (row == first_window || row == currency); }
  void help() { view_.help(pages_.text(view_.focus() == kRows ? kButtonHelp : kHelp[view_.focus()])); }
  std::vector<SettingsView::Row> rows() const {
    std::vector<SettingsView::Row> out;
    for (size_t i = 0; i < kRows; ++i) out.push_back({pages_.text(kNames[i]), pages_.text(value_text(settings_, i)), SettingsView::Row::Kind::choice, locked(i)});
    return out;
  }

  Pages& pages_;
  GeneralSettings settings_;
  SettingsPageUse use_;
  SettingsView view_;
};

}  // namespace

void open_general_settings(Pages& pages, const GeneralSettings& settings, SettingsPageUse use, uint32_t now) {
  pages.open(std::make_shared<GeneralSettingsPage>(pages, settings, std::move(use), now));
}

}  // namespace pes::platform
