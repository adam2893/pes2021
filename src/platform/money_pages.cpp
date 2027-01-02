#include "money_pages.h"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ml/money_view.h"
#include "player_screens.h"
#include "screens/money_view.h"
#include "screens/settings_view.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::BreakdownView;
using screens::BudgetReportView;
using screens::SettingsView;
using view::AccountEntry;
using view::Budget;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kInBrackets = 7078122;
constexpr uint32_t kAccount = 1639050, kAccountHelp = 17694886;
struct EntryTexts { uint32_t name, help; };
constexpr std::array<EntryTexts, view::kAccountEntries> kEntries{{{1901262, 17694887}, {1900831, 17694888}, {1900832, 17694889}, {1901265, 17694890}, {1900838, 17694891}, {1901263, 17694892},
                                                                    {1900798, 17694893}, {0, 17694894}}};
constexpr size_t kExplained = 3;   // the first ones have only an explanation
constexpr uint32_t kSettings = 1901328, kSettingsHelp = 1901337, kReceiveAs = 1901335, kPayWith = 1901336;
constexpr std::array<uint32_t, view::kBudgetChoices> kChoices{1901329, 1901330, 1901331, 3342530, 1901334, 5046283, 1901333};
constexpr std::array<uint32_t, 2> kBudgets{1639046, 1639047};   // by Budget
constexpr uint32_t kJanuary = 1638812, kMonthOfYear = 1901092, kEarnings = 1901339, kTransferBalance = 1901346, kBalanceOf = 1901347;
constexpr uint32_t kOwnerBonus = 17891769, kPrize = 1901341, kMatchBonus = 1901342, kFirstMonth = 17891758, kGateRaised = 18154335;

bool salaries(size_t entry) { return !kEntries[entry].name; }
std::string entry_name(const CareerSession& s, size_t entry) { return salaries(entry) ? salary_word(s) : s.names.text(kEntries[entry].name); }

class AccountPage : public Page {
 public:
  AccountPage(Pages& pages, const CareerSession& session, uint32_t now)
      : pages_(pages), s_(session), view_(pages.lib(), {pages.text(kAccount), pages.text(kAccountHelp), "", 3}, rows(session), now) {}

  void act(const MenuInput& in, uint32_t now) override;
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static std::vector<SettingsView::Row> rows(const CareerSession& s) {
    std::vector<SettingsView::Row> out;
    for (size_t i = 0; i < kEntries.size(); ++i) {
      const int64_t sum = view::account_sum(s.career.world, AccountEntry(i));
      out.push_back({entry_name(s, i), salaries(i) ? signed_salary(s, int32_t(sum)) : signed_amount(s, sum)});
    }
    return out;
  }

  Pages& pages_;
  const CareerSession& s_;
  SettingsView view_;
};

class BreakdownPage : public Page {
 public:
  BreakdownPage(Pages& pages, const CareerSession& s, AccountEntry e, uint32_t now) : pages_(pages), view_(pages.lib(), content(s, e), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    else if (in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static BreakdownView::Content content(const CareerSession& s, AccountEntry e) {
    const ml::World& w = s.career.world;
    const auto& texts = kEntries[size_t(e)];
    const std::string salary = salary_word(s);
    int64_t sum = 0;
    BreakdownView::Content out{entry_name(s, size_t(e)), s.names.text(texts.help, {salary, salary}), "", {}};
    for (const view::AccountLine& l : view::account_lines(w, s.tables, e)) {
      std::string name = l.player ? s.names.listed_player(w, *l.player) : l.competition ? s.names.competition(*l.competition) : "";
      if (l.remark) name += " " + (l.player ? s.names.text(kInBrackets, {s.names.text(l.remark)}) : s.names.text(l.remark));
      const int64_t shown = salaries(size_t(e)) ? ml::shown_salary(w, int32_t(l.amount)) : l.amount;   // the sum is that of the lines as they stand here
      sum += shown;
      out.rows.push_back({std::move(name), signed_amount(s, shown)});
    }
    out.total = signed_amount(s, sum);
    return out;
  }

  Pages& pages_;
  BreakdownView view_;
};

void AccountPage::act(const MenuInput& in, uint32_t now) {
  if (in.step) { view_.move(*in.step, now); return; }
  if (in.back) { pages_.close(now); return; }
  if (!in.confirm) return;
  const size_t at = view_.focus();
  if (at < kExplained) pages_.ask({"", pages_.text(kEntries[at].help), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
  else pages_.open(std::make_shared<BreakdownPage>(pages_, s_, AccountEntry(at), now));
}

class BudgetReportPage : public Page {
 public:
  BudgetReportPage(Pages& pages, const CareerSession& s) : pages_(pages), view_(content(pages.lib(), s, view::budget_report(s.career.world))) {}

  void act(const MenuInput& in, uint32_t now) override { if (in.back) pages_.close(now); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static std::string news(const CareerSession& s, const ml::World::Finance::Notice& n) {
    using Kind = ml::World::Finance::Notice::Kind;
    switch (n.kind) {
      case Kind::none: break;
      case Kind::owner_bonus: return s.names.text(kOwnerBonus);
      case Kind::prize: return s.names.text(kPrize, {s.names.competition(n.value)});
      case Kind::match_bonus: return s.names.text(kMatchBonus, {s.names.competition(n.value)});
      case Kind::first_month: return s.names.text(kFirstMonth);
      case Kind::gate_raised: return s.names.text(kGateRaised, {std::to_string(n.value)});
    }
    return "";
  }
  static BudgetReportView content(ui::Library& lib, const CareerSession& s, const view::BudgetReport& r) {
    const auto text = [&](uint32_t n, const std::vector<std::string>& values = {}) { return s.names.text(n, values); };
    std::string help = news(s, r.notice);
    if (!help.empty()) help += "\n";
    help += text(kEarnings, {text(kMonthOfYear, {std::to_string(r.year), text(kJanuary + uint32_t(r.month) - 1)})});
    std::array<BudgetReportView::Budget, 2> shown;
    for (size_t b = 0; b < shown.size(); ++b) {
      const auto& side = r.budgets[b];
      auto& out = shown[b];
      const bool salaries = Budget(b) == Budget::salaries;
      const auto of = [&](int64_t v) { return salaries ? ml::shown_salary(s.career.world, int32_t(v)) : v; };
      int64_t difference = 0;   // of the lines as they stand here
      for (const auto& l : side.lines) difference += of(l.amount), out.rows.push_back({text(l.text), signed_amount(s, of(l.amount))});
      out = {text(kBudgets[b]), amount(s, of(side.value)), difference ? text(kInBrackets, {signed_amount(s, difference)}) : "",
             salaries ? text(kBalanceOf, {salary_word(s)}) : text(kTransferBalance), std::move(out.rows)};
    }
    return BudgetReportView(lib, help, shown);
  }

  Pages& pages_;
  BudgetReportView view_;
};

class BudgetSettingsPage : public Page {
 public:
  BudgetSettingsPage(Pages& pages, CareerSession& session, uint32_t now)
      : pages_(pages), s_(session), chosen_(view::budget_choices(session.career.world)), view_(pages.lib(), {pages.text(kSettings), pages.text(kSettingsHelp), "", 6}, rows(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) {
      if (view_.move(*in.step, now)) return;
      if (in.step->direction != ui::Direction::left && in.step->direction != ui::Direction::right) return;
      pages_.own_sound(kValue);
      Budget& b = chosen_[view_.focus()];
      b = b == Budget::transfers ? Budget::salaries : Budget::transfers;
      view_.rows(rows(), now);
    } else if (in.back) {
      ml::World& w = s_.career.world;
      if (chosen_ != view::budget_choices(w)) { view::set_budget_choices(w, chosen_); s_.unsaved = true; }
      pages_.close(now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  std::vector<SettingsView::Row> rows() const {
    std::vector<SettingsView::Row> out;
    for (size_t i = 0; i < kChoices.size(); ++i)
      out.push_back({pages_.text(kChoices[i]), s_.names.text(i + 1 == kChoices.size() ? kPayWith : kReceiveAs, {pages_.text(kBudgets[size_t(chosen_[i])])}), SettingsView::Row::Kind::choice});
    return out;
  }

  Pages& pages_;
  CareerSession& s_;
  std::array<Budget, view::kBudgetChoices> chosen_;
  SettingsView view_;
};

}  // namespace

void open_account(Pages& pages, const CareerSession& session, uint32_t now) { pages.open(std::make_shared<AccountPage>(pages, session, now)); }
void open_budget_report(Pages& pages, const CareerSession& session) { pages.open(std::make_shared<BudgetReportPage>(pages, session)); }
void open_budget_settings(Pages& pages, CareerSession& session, uint32_t now) { pages.open(std::make_shared<BudgetSettingsPage>(pages, session, now)); }

}  // namespace pes::platform
