#include "menu/career_menu.h"

#include <algorithm>
#include <span>
#include <stdexcept>

namespace pes::menu {
namespace {

constexpr CareerEntry kEntries[] = {
    {2, 1638982},  {3, 1901167},   {4, 1704491},  {5, 4915276},  {7, 1704493},   {8, 1704456},   {9, 1638515},   {10, 1639070}, {11, 1704457},
    {16, 1639051}, {12, 7078028},  {13, 1638652}, {14, 1638441}, {18, 1048613},  {6, 1900577},   {19, 60948489}, {20, 1704263}, {21, 3342469},
    {23, 2097165}, {25, 7078056},  {26, 42008603}, {69, 1048613}, {70, 2097165}, {39, 1638810},  {40, 1704572},  {41, 1704496}, {74, 1704492},
    {42, 1704583}, {38, 3932234},  {76, 1704242}, {46, 1639050}, {47, 1901328},  {49, 1901338},  {50, 4915275},  {59, 3342472}, {57, 4915277},
    {60, 4915221}, {61, 1703954},  {30, 1703936}, {90, 39321602}, {88, 1638533}, {89, 42008733}, {64, 7143429},  {65, 196610},  {66, 1704339},
    {106, 17039435}, {67, 131213},
};

struct Group { uint8_t title; std::vector<uint8_t> club, nation; };   // the tab, and its entries, on a day his club plays or none, and on one his national team plays (0x140CD3490)
const Group kGroups[] = {
    {2, {9, 11, 10, 16, 12, 13, 14}, {9, 11, 10, 12, 13}},
    {3, {18, 6, 19, 20, 21, 23, 25}, {69, 70, 26}},
    {4, {39, 38, 40, 41, 42}, {39, 38, 74, 76}},
    {5, {59, 50, 46, 49, 47, 57}, {59, 50, 46, 49, 47, 57}},
    {7, {60, 61, 30, 90, 88, 89}, {60, 61, 30, 90, 88, 89}},
    {8, {64, 65, 66, 106, 67}, {64, 65, 66, 106, 67}},
};

CareerEntry entry_of(uint8_t id) {
  const auto* e = std::ranges::find(kEntries, id, &CareerEntry::id);
  if (e == std::end(kEntries)) throw std::logic_error("career menu: no such entry");
  return *e;
}

bool shown(uint8_t id, const CareerDay& day) {
  using Kind = CareerDay::Kind;
  switch (id) {
    case 9: case 10: case 11: case 13: return day.kind == Kind::match_day;
    case 12: return day.kind == Kind::ordinary;
    case 14: return day.kind == Kind::season_end;
    case 16: return day.kind == Kind::ordinary && day.transfer_deadline;
    default: return true;
  }
}

}  // namespace

std::vector<CareerTab> career_tabs(const CareerDay& day) {
  std::vector<CareerTab> out;
  for (const Group& g : kGroups) {
    CareerTab& t = out.emplace_back(CareerTab{entry_of(g.title), {}});
    for (const uint8_t id : day.nation_plays ? g.nation : g.club) if (shown(id, day)) t.entries.push_back(entry_of(id));
  }
  return out;
}

std::vector<CareerTab> mode_tabs(const ModeDay& day) {
  const auto tab = [](CareerEntry title, std::initializer_list<uint8_t> ids) {
    CareerTab t{title, {}};
    for (const uint8_t id : ids) t.entries.push_back(id == 76 ? CareerEntry{76, 33357976} : entry_of(id));   // "Player Results" has another text here
    return t;
  };
  const CareerTab plan = tab(entry_of(18), {}), system = tab(entry_of(8), {64, 65, 67});
  if (day.cup) return {tab(entry_of(2), {9, 10}), plan, tab({7, 7078109}, {60, 61}), system};
  const bool end = day.season_end, ranking = !day.own_rules && !day.several;
  const CareerTab time = end ? tab(entry_of(14), {}) : day.match || day.own_rules ? tab(entry_of(2), {9, 10}) : tab(entry_of(2), {12});
  return {time, plan, tab(entry_of(4), {39, 38, 74, 76}), ranking ? tab(entry_of(7), {60, 61, 88}) : tab(entry_of(7), {60, 61}), system};
}

CareerMenu::CareerMenu(std::vector<CareerTab> tabs, Of available, Of is_new) : tabs_(std::move(tabs)), available_(std::move(available)), is_new_(std::move(is_new)) {
  while (tab_ + 1 < tabs_.size() && !this->available(tabs_[tab_])) ++tab_;
}

bool CareerMenu::available(const CareerTab& t) const { return t.entries.empty() ? available_(t.title.id) : std::ranges::any_of(t.entries, [&](const CareerEntry& e) { return available_(e.id); }); }
bool CareerMenu::is_new(const CareerTab& t) const { return t.entries.empty() ? is_new_(t.title.id) : std::ranges::any_of(t.entries, [&](const CareerEntry& e) { return is_new_(e.id); }); }

void CareerMenu::focus_tab(size_t tab) {
  if (entry_ || tab >= tabs_.size() || !available(tabs_[tab])) return;
  tab_ = tab;
  panel_.reset();
}

void CareerMenu::focus_panel(Panel panel) { if (!entry_) panel_ = panel; }

void CareerMenu::focus_entry(size_t entry) {
  const auto& all = tabs_[tab_].entries;
  if (entry_ && entry < all.size() && available(all[entry])) entry_ = entry;
}

std::optional<CareerMenu::Taken> CareerMenu::confirm() {
  if (panel_) return Taken{panel_, 0};
  const auto& all = tabs_[tab_].entries;
  if (entry_) return Taken{std::nullopt, all[*entry_].id};
  if (all.empty()) return Taken{std::nullopt, tabs_[tab_].title.id};
  const auto first = std::ranges::find_if(all, [&](const CareerEntry& e) { return available(e); });
  if (first != all.end()) entry_ = size_t(first - all.begin());
  return std::nullopt;
}

bool CareerMenu::back() {
  if (!entry_) return false;
  entry_.reset();
  return true;
}

}  // namespace pes::menu
