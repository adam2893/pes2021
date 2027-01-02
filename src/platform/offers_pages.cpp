#include "offers_pages.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "game_plan_pages.h"
#include "ml/date.h"
#include "ml/manager_offers.h"
#include "ml/manager_view.h"
#include "screens/offers_view.h"
#include "squad_page.h"
#include "wheel_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::OfferKindsView;
using screens::OffersView;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kNo = 0x6C0007, kYes = 0x6C0006;
constexpr uint32_t kNoOffers = 1901201, kHowClubsAreAsked = 17891521, kLeague = 1638907, kArea = 2490431, kPromotion = 1703997, kRelegation = 1703998;
constexpr uint32_t kAccept = 73728097, kDecline = 1704485, kGamePlan = 1048613, kSquadList = 3932234, kTransferRequest = 1901208;
constexpr uint32_t kAccepted = 17957722, kStays = 17957723, kDeclined = 41353748, kUntil = 17957808, kUntilToday = 17957807, kMonths = 1638812;
constexpr uint32_t kChooseClub = 18219648, kChooseAnother = 18219649, kReallyAsk = 41353838;

// One kind of offers: the original's line for each, and what he does about it.
class OffersPage : public Page {
 public:
  OffersPage(Pages& pages, CareerSession& session, const CareerScreens& contents, bool national, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), national_(national), lines_(lines()), view_(pages.lib(), !national, rows(), now) {
    ml::offers_seen(session.career.world, national);
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    else if (in.back) pages_.close(now);
    else if (in.confirm && !national_ && !view_.focus()) request(now);
    else if (in.confirm) menu(lines_[view_.focus() - !national_], now);
  }
  void again(uint32_t now) override {
    lines_ = lines();
    view_.offers(rows(), now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  const menu::HelpTopic* help() const override { return national_ ? &menu::page_help::kNationalOffer : &menu::page_help::kClubOffer; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  std::vector<view::OfferLine> lines() const { return view::offer_lines(s_.career.world, s_.tables.competitions, national_); }
  std::vector<OffersView::Offer> rows() const {
    std::vector<OffersView::Offer> out;
    for (const view::OfferLine& l : lines_) {
      std::string value = national_ ? (l.area ? pages_.text(l.area) : "") : l.league >= 0 ? s_.names.whole_competition(l.league) : "";
      if (l.outlook != view::Outlook::none) value += " (" + pages_.text(l.outlook == view::Outlook::promoted ? kPromotion : kRelegation) + ")";
      out.push_back({view::team_id(l.team), contents_.club(l.team), pages_.text(national_ ? kArea : kLeague), std::move(value), pages_.text(l.status)});
    }
    return out;
  }

  void menu(const view::OfferLine& l, uint32_t now) {   // 0x140B93E10
    std::vector<uint32_t> rows{kGamePlan};
    if (!l.asked) rows = {l.chosen ? kDecline : kAccept, kGamePlan, kSquadList};
    screens::Question q{contents_.club(l.team), "", {}};
    for (const uint32_t r : rows) q.answers.push_back({pages_.text(r)});
    pages_.ask(std::move(q), [this, l, rows](size_t row, uint32_t then) {
      if (row == rows.size()) return;   // "return"
      if (rows[row] == kAccept || rows[row] == kDecline) answer(l, then);
      else look(rows[row], l.team, then);
    }, rows.size(), now);
  }
  void answer(const view::OfferLine& l, uint32_t now) {   // 0x140B95310, 0x140B96010
    if (l.chosen) ml::drop_choice(s_.career.world, national_);
    else ml::choose_offer(s_.career.world, l.team);
    s_.unsaved = true;
    std::string text = l.chosen ? pages_.text(kDeclined) : s_.names.text(l.own ? kStays : kAccepted, {contents_.club(l.team)});
    text += "\n" + (national_ ? pages_.text(kUntilToday) : s_.names.text(kUntil, {pages_.text(kMonths + uint32_t(ml::date_month(l.until)) - 1), std::to_string(ml::date_day(l.until))}));
    pages_.ask({"", std::move(text), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
  }
  void look(uint32_t what, uint32_t team, uint32_t now) {
    if (what == kGamePlan ? !open_team_plan(pages_, s_, contents_, team, now) : !open_team_list(pages_, s_, contents_, team, now)) pages_.missing(pages_.text(what));
  }

  void request(uint32_t now) {   // 0x140ADE830; which clubs are dimmed: 0x140C96810
    const auto depth = pages_.depth();
    static constexpr size_t kNone = 3;   // "return"
    const auto taken = [this, depth](uint32_t club, uint32_t at) {
      pages_.ask({contents_.club(club), "", {{pages_.text(kTransferRequest)}, {pages_.text(kGamePlan)}, {pages_.text(kSquadList)}}}, [this, depth, club](size_t row, uint32_t then) {
        if (row == kNone) return;
        if (row) { look(row == 1 ? kGamePlan : kSquadList, club, then); return; }
        pages_.ask({"", pages_.text(kReallyAsk), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this, depth, club](size_t yes, uint32_t last) {
          if (!yes) return;
          if (ml::request_club(s_.career.world, club)) s_.unsaved = true;   // the club he has asked already: nothing changes
          pages_.close_to(depth, last);
        }, 0, then);
      }, kNone, at);
    };
    const auto unavailable = [&w = s_.career.world](uint32_t club) {
      const auto& offers = w.manager_offers.clubs;
      return club == view::manager_view(w).club || std::any_of(offers.begin(), offers.end(), [&](const ml::PostOffer& o) { return o.team == club; });
    };
    const bool asked = s_.career.world.manager_offers.request.has_value();
    open_club_wheel(pages_, s_, contents_, {.leagues_only = true, .unavailable = unavailable, .taken = taken}, now);
    pages_.ask({"", pages_.text(asked ? kChooseAnother : kChooseClub), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  const bool national_;
  std::vector<view::OfferLine> lines_;
  OffersView view_;
};

class KindsPage : public Page {
 public:
  KindsPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) : pages_(pages), s_(session), contents_(contents) { again(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_->move(*in.step, now);
    else if (in.back) pages_.close(now);
    else if (in.confirm && opens()) pages_.open(std::make_shared<OffersPage>(pages_, s_, contents_, national(), now));
  }
  void again(uint32_t now) override {
    std::array<OfferKindsView::Kind, 2> kinds{{{{}, pages_.text(kNoOffers) + "\n" + pages_.text(kHowClubsAreAsked)}, {{}, pages_.text(kNoOffers)}}};
    for (const bool nations : {false, true})
      for (const view::OfferLine& l : view::offer_lines(s_.career.world, s_.tables.competitions, nations))
        kinds[nations].teams.push_back({view::team_id(l.team), contents_.club(l.team), pages_.text(l.status)});
    nations_ = !kinds[1].teams.empty();
    const size_t focus = view_ ? view_->focus() : 0;
    view_.emplace(pages_.lib(), std::move(kinds), focus, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kReturnButton, pages_.text(kReturn)}};
    if (opens()) out.insert(out.begin(), {ui::kConfirmButton, pages_.text(kConfirm)});
    return out;
  }

 private:
  bool national() const { return view_->focus() == 1; }
  bool opens() const { return !national() || nations_; }   // the clubs' list has the line for his own request

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  bool nations_ = false;
  std::optional<OfferKindsView> view_;
};

}  // namespace

void open_offers(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) { pages.open(std::make_shared<KindsPage>(pages, session, contents, now)); }

}  // namespace pes::platform
