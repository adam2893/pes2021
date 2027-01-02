#include "offer_page.h"

#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/career.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/offer_sheet.h"
#include "deadline_page.h"
#include "negotiation_screens.h"
#include "player_screens.h"
#include "screens/offer_view.h"
#include "squad_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using ml::OfferItem;
using ml::OfferRow;
using ml::OfferSheet;
using Mode = OfferSheet::Mode;
using Line = screens::OfferLine;

// Texts of the game.
constexpr uint32_t kNo = 0x6C0007, kYes = 0x6C0006, kOk = 0x6C0019, kConfirm = 0x6C0023, kReturn = 0x6C0029, kUndo = 2621630;
constexpr uint32_t kTeam = 7077976, kPlayer = 1901357, kWithClub = 1901349, kWithPlayer = 1901359, kNoClub = 1901155;
constexpr uint32_t kFee = 1900798, kResale = 1901312, kTraded = 1901159, kOneYear = 1901266, kHalfYear = 1901267, kOption = 1901158, kOptionFee = 1901308,
                   kOptionSalary = 1901309, kYears = 1900719, kNumberOfYears = 1900846, kRelease = 1901294, kAppearance = 1901152, kGoal = 1901153, kWin = 1901197, kCleanSheet = 1901310;
constexpr uint32_t kEnds = 1704607, kPercent = 1901162, kOn = 7077898, kOff = 7077899;
constexpr uint32_t kEnter = 17957596, kPlaces = 1900827, kNumber = 1901188, kShort = 17891518, kUnderWay = 17957718, kWaiting = 2031683, kWaitingAgain = 17629327;

class OfferPage : public Page {
 public:
  // `offer`: of a first offer; else the slot of the talks.
  OfferPage(Pages& pages, CareerSession& session, const CareerScreens& contents, OfferSheet sheet, std::optional<ml::UserCommand> offer, size_t list, size_t slot, ActionCalls calls, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), sheet_(std::move(sheet)), offer_(std::move(offer)), list_(list), slot_(slot), calls_(std::move(calls)),
        budgets_(budgets(pages.lib(), session, contents)), view_(pages.lib(), now) { show(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    const std::optional<OfferItem> item = focused();
    if (in.step) {
      const bool left = in.step->direction == ui::Direction::left;
      if (!left && in.step->direction != ui::Direction::right) { view_.move(*in.step, now); return; }
      const OfferRow* row = item ? sheet_.row(*item) : nullptr;
      if (!row || row->kind == OfferRow::Kind::box) return;
      pages_.own_sound(kValue);
      int at = row->at + (left ? -1 : 1);
      if (row->kind == OfferRow::Kind::choice) at = (at + row->last + 1) % (row->last + 1);   // the lengths go round, the bars do not
      if (ml::set_row(sheet_, *item, at)) show(now);
      return;
    }
    if (in.x && item && changed(*item)) { ml::undo_row(sheet_, *item); show(now); return; }
    if (!in.confirm) return;
    if (!item) { if (can_send()) ask(now); return; }
    if (*item == OfferItem::exchange) { open_exchange_list(pages_, s_, contents_, [this](uint32_t player, uint32_t then) { ml::set_exchange(sheet_, player); show(then); }, now); return; }
    const OfferRow& row = *sheet_.row(*item);
    if (row.kind == OfferRow::Kind::box && ml::set_row(sheet_, *item, !row.at)) show(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = budgets_.draw(now), page = view_.draw(now, nullptr, covered);
    out.insert(out.end(), std::make_move_iterator(page.begin()), std::make_move_iterator(page.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out;
    const auto item = focused();
    if (item ? sheet_.row(*item)->kind == OfferRow::Kind::box : can_send()) out.push_back({ui::kConfirmButton, pages_.text(kConfirm)});
    out.push_back({ui::kReturnButton, pages_.text(kReturn)});
    if (item && changed(*item)) out.push_back({ui::kXButton, pages_.text(kUndo)});
    return out;
  }

 private:
  const ml::World& world() const { return s_.career.world; }
  std::string text(uint32_t number, const std::vector<std::string>& values = {}) const { return s_.names.text(number, values); }
  std::string sum(int64_t hundreds) const { return amount(s_, hundreds); }
  std::optional<OfferItem> focused() const { return view_.line() ? items_[*view_.line()] : std::nullopt; }
  bool changed(OfferItem item) const { return item == OfferItem::exchange ? sheet_.exchange != sheet_.opening_exchange : sheet_.row(item)->at != sheet_.row(item)->opening; }
  bool can_send() const { return !sheet_.later || sheet_.changed(); }   // 0x140BA4360

  std::string name_of(OfferItem item) const {
    switch (item) {
      case OfferItem::fee: case OfferItem::sale_fee: return text(kFee);
      case OfferItem::resale: return text(kResale);
      case OfferItem::exchange: return text(kTraded);
      case OfferItem::loan_length: return text(ml::date_before(sheet_.draft.club->loan_date, sheet_.loan_end_changed) ? kOneYear : kHalfYear);
      case OfferItem::buyout: return text(kOption);
      case OfferItem::buyout_fee: return text(kOptionFee);
      case OfferItem::buyout_wage: return text(kOptionSalary, {salary_word(s_)});
      case OfferItem::wage: return salary_word(s_);
      case OfferItem::years: return text(kYears);
      case OfferItem::release_fee: return text(kRelease);
      case OfferItem::appearance: return text(kAppearance);
      case OfferItem::goal: return text(kGoal);
      case OfferItem::win: return text(kWin);
      case OfferItem::clean_sheet: return text(kCleanSheet);
    }
    return "";
  }

  void show(uint32_t now) {
    screens::OfferContent c;
    items_.clear();
    const auto heading = [&](uint32_t number) { c.lines.push_back({Line::Kind::heading, text(number)}); items_.push_back(std::nullopt); };
    if (sheet_.draft.club && !sheet_.loan()) heading(kTeam);
    for (const OfferRow& r : sheet_.rows) {
      if (r.item == OfferItem::wage) heading(kPlayer);
      const Line::Kind kind = r.kind == OfferRow::Kind::bar ? Line::Kind::bar : r.kind == OfferRow::Kind::box ? Line::Kind::box : Line::Kind::choice;
      c.lines.push_back({kind, name_of(r.item), r.item == OfferItem::years ? text(kNumberOfYears, {std::to_string(r.at + 1)}) : "", r.at, r.last, r.enabled});
      items_.push_back(r.item);
    }
    const ml::OfferTerms terms = ml::offer_terms(world(), s_.tables, sheet_);
    const auto add = [&](screens::OfferPanel panel, bool own) {
      std::vector<std::string> issues;
      panel.comment = written(s_, ml::offer_comments(world(), s_.tables, sheet_, own, s_.career.rng, issues), ml::kOfferComments);
      c.panels.push_back(std::move(panel));
    };
    if (sheet_.draft.club) add(club_panel(terms), false);
    if (sheet_.draft.player) add(player_panel(terms), true);
    c.can_send = can_send();
    view_.content(std::move(c), now);
  }
  screens::OfferPanel club_panel(const ml::OfferTerms& terms) const {
    const ml::Contract& club = *sheet_.draft.club;
    const uint32_t other = sheet_.mode == Mode::sell ? club.buyer : uint32_t(club.subject);
    screens::OfferPanel p{other == view::kNoTeam ? text(kNoClub) : text(kWithClub, {contents_.club(other)}), text(kFee), sum(ml::offer_cash(world(), s_.tables, sheet_)), {}, ""};
    if (sheet_.loan()) {
      p.details.push_back({text(kEnds), contents_.date(view::day_of(terms.loan_end.value_or(club.loan_date)))});
      if (terms.buyout) {
        const bool on = *terms.buyout;
        p.details.push_back({text(kOption), text(on ? kOn : kOff)});
        p.details.push_back({text(kOptionFee), on ? sum(*terms.buyout_value) : text(kOff)});
        p.details.push_back({text(kOptionSalary, {salary_word(s_)}), on ? salary_amount(s_, *terms.buyout_wage) : text(kOff)});
      }
      return p;
    }
    if (terms.resale) p.details.push_back({text(kResale), *terms.resale > 0 ? text(kPercent, {std::to_string(*terms.resale)}) : text(kOff)});
    if (terms.exchange) p.details.push_back({text(kTraded), *terms.exchange != ml::kNoExchange ? s_.names.listed_player(world(), *terms.exchange) : text(kOff)});
    return p;
  }
  screens::OfferPanel player_panel(const ml::OfferTerms& terms) const {
    screens::OfferPanel p{text(kWithPlayer, {s_.names.listed_player(world(), sheet_.player)}), salary_word(s_), salary_amount(s_, *terms.wage), {}, ""};
    const auto amount = [&](int32_t value) { return value > 0 ? sum(value) : text(kOff); };
    p.details.push_back({text(kEnds), contents_.date(view::day_of(*terms.end))});
    p.details.push_back({text(kRelease), amount(*terms.offer_value)});
    for (const auto& [item, which] : {std::pair{OfferItem::appearance, 0}, {OfferItem::goal, 2}, {OfferItem::win, 1}, {OfferItem::clean_sheet, 3}})
      if (sheet_.row(item)) p.details.push_back({name_of(item), amount((*terms.options)[size_t(which)])});
    return p;
  }

  int command() const { return offer_ ? offer_->id : list_ == 2 ? ml::kCmdRenewalReOffer : ml::kCmdReOffer; }

  void ask(uint32_t now) {   // 0x140BA2200
    std::string question;
    if (world().deadline_hours) question = with_proceed(s_, "", command()).substr(1);
    else if (sheet_.mode == Mode::buy && !sheet_.later && world().deals.lists[0].size() < ml::kMostPurchases)
      question = with_proceed(s_, start_question(s_, ml::offer_over_budget(world(), s_.tables, sheet_)), command());
    if (question.empty()) { send(now); return; }
    pages_.ask({"", std::move(question), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) { if (answer == 1) send(then); }, 0, now);
  }

  void send(uint32_t now) {   // 0x140B9F110, 0x140B9DA20
    const ml::OfferTerms terms = ml::offer_terms(world(), s_.tables, sheet_);
    std::vector<std::string> issues;
    bool done = false;
    if (offer_) {
      ml::UserCommand c = *offer_;
      static_cast<ml::OfferTerms&>(c) = terms;
      const ml::ValidatedCommand v = ml::run_validated_command(s_.career.world, s_.tables, c, nullptr, &s_.career.rng);
      if (v.kind != ml::ValidatedCommand::Kind::Validated) { tell_refusal(pages_, s_, c.id, v.player, v.precheck, now); return; }
      done = v.report.result == ml::CommandResult::Done;
      issues = v.report.issues;
    } else {
      ml::ReOffer o;
      static_cast<ml::OfferTerms&>(o) = terms;
      o.list = int(list_);
      o.slot = slot_;
      if (tell_refusal(pages_, s_, command(), sheet_.player, ml::reoffer_precheck(world(), s_.tables, o), now)) return;
      const ml::OfferReport r = ml::run_user_reoffer(s_.career.world, s_.tables, o, nullptr, &s_.career.rng);
      done = r.result == ml::OfferReport::Result::Done;
      issues = r.issues;
    }
    if (!done) { pages_.notice(issues.empty() ? "this is not possible now" : issues.back()); return; }
    s_.unsaved = true;
    if (!sheet_.later) pages_.own_sound(kTalksBegin);   // 0x140B9F110
    const std::string message = sheet_.later ? text(kWaitingAgain) : (sheet_.mode == Mode::renew ? text(kUnderWay) + "\n" : "") + text(kWaiting);
    // The page is gone when its message has been read: nothing of it is used from there on.
    pages_.ask({"", message, {{pages_.text(kOk)}}}, [&pages = pages_, &s = s_, calls = calls_, id = command()](size_t, uint32_t then) {
      pages.close(then);
      calls.changed(then);
      command_ran(pages, s, id, calls, then);
    }, 0, now);
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  OfferSheet sheet_;
  std::optional<ml::UserCommand> offer_;
  size_t list_, slot_;
  ActionCalls calls_;
  std::vector<std::optional<OfferItem>> items_;   // by line; a heading has none
  ui::Scene budgets_;
  screens::OfferView view_;
};

}  // namespace

bool tell_refusal(Pages& pages, const CareerSession& s, int command, uint32_t player, const ml::PrecheckResult& check, uint32_t now) {
  if (check.kind == ml::PrecheckResult::Kind::Allowed) return false;
  std::string text;
  for (const ml::TextLine& l : ml::precheck_message(s.career.world, command, player, check)) text += (text.empty() ? "" : "\n") + s.names.line(s.career.world, l, s.manager);
  if (text.empty()) pages.notice(check.reason.empty() ? "the game does not allow this now" : check.reason);
  else pages.ask({"", std::move(text), {{pages.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
  return true;
}

void command_ran(Pages& pages, CareerSession& s, int command, const ActionCalls& calls, uint32_t now) {
  const auto hours = ml::career_command_ran(s.career, s.tables, command);
  if (!hours) return;
  open_hours_left(pages, s, *hours, *hours ? [](uint32_t) {} : calls.day_over, now);
}

std::string start_question(const CareerSession& s, bool over_budget) {
  const ml::World& w = s.career.world;
  std::string q = s.names.text(kEnter);
  if (!w.deadline_hours) q += "\n" + s.names.text(kPlaces) + " " + s.names.text(kNumber, {std::to_string(ml::kMostPurchases - w.deals.lists[0].size())});
  if (over_budget) q += "\n" + s.names.text(kShort);
  return q;
}

void open_offer(Pages& pages, CareerSession& s, const CareerScreens& contents, const ml::UserCommand& offer, ActionCalls calls, uint32_t now) {
  std::string why;
  std::optional<OfferSheet> sheet = ml::open_offer(s.career.world, s.tables, offer, why);
  if (!sheet) { pages.notice(why); return; }
  pages.open(std::make_shared<OfferPage>(pages, s, contents, std::move(*sheet), offer, 0, 0, std::move(calls), now));
}

void open_next_offer(Pages& pages, CareerSession& s, const CareerScreens& contents, size_t list, size_t slot, ActionCalls calls, uint32_t now) {
  std::string why;
  std::optional<OfferSheet> sheet = ml::open_reoffer(s.career.world, s.tables, list, slot, why);
  if (!sheet) { pages.notice(why); return; }
  pages.open(std::make_shared<OfferPage>(pages, s, contents, std::move(*sheet), std::nullopt, list, slot, std::move(calls), now));
}

}  // namespace pes::platform
