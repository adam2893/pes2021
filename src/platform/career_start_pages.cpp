#include "career_start_pages.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "career_screens.h"
#include "ml/career.h"
#include "ml/competition_view.h"
#include "ml/mailbox.h"
#include "pc/career_files.h"
#include "screens/competition_lists.h"
#include "screens/emblems.h"
#include "screens/lineup_type_view.h"
#include "screens/manager_list_view.h"
#include "screens/manager_settings_view.h"
#include "settings_page.h"
#include "text_page.h"
#include "wheel_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using Attire = ml::World::Preferences::Attire;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kNo = 0x6C0007, kYes = 0x6C0006;
constexpr uint32_t kYearly = 17629341, kSelectLeague = 17629243, kDetails = 18219605, kManagerName = 1901116, kToTopMenu = 19595394;
constexpr std::array<uint32_t, 3> kAttire{3342474, 3342556, 3342475};   // by Attire: suit, shirt, sportswear

std::vector<ui::ButtonHint> both_hints(const Pages& pages) { return {{ui::kConfirmButton, pages.text(kConfirm)}, {ui::kReturnButton, pages.text(kReturn)}}; }

// What the pages have settled so far. They share it; going back a page keeps it.
struct Start {
  Start(Pages& p, CareerSession& s, std::function<void(uint32_t)> b) : pages(p), session(s), contents(s), begun(std::move(b)), depth(p.depth()) {}
  Pages& pages;
  CareerSession& session;
  CareerScreens contents;
  std::function<void(uint32_t)> begun;
  size_t depth;                 // of the pages below these
  uint32_t club = 0;
  std::string name;
  CareerSettings career;
  ml::GeneralSettings general;

  void begin(uint32_t now) {
    career.use(general);
    session.begin(club, career, name, uint32_t(session.lots()));
    // The original goes on to the career's first stop before its menu comes for the first time.
    const ml::World& w = session.career.world;
    if (ml::first_stop_is_later(w)) ml::career_next(session.career, session.tables, w.season_start);
    begun(now);
  }
};
using Shared = std::shared_ptr<Start>;

void tell(Pages& pages, uint32_t text, uint32_t now) { pages.ask({"", pages.text(text), {{pages.text(kOk)}}}, [](size_t, uint32_t) {}, std::nullopt, now); }

// "Manager Settings": his name, his country and what he wears.
class ManagerSettingsPage : public Page {
 public:
  ManagerSettingsPage(Shared s, uint32_t now) : s_(std::move(s)), view_(s_->pages.lib(), values(), View::button, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    Pages& pages = s_->pages;
    if (in.back) { pages.close(now); return; }
    if (in.step) {
      if (view_.move(*in.step, now) || view_.focus() != View::attire) return;
      const int by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
      pages.own_sound(kValue);
      Attire& worn = s_->general.preferences.attire;
      worn = Attire((int(worn) + by + int(kAttire.size())) % int(kAttire.size()));
      again(now);
      return;
    }
    if (!in.confirm) return;
    switch (view_.focus()) {
      case View::name:
        open_text(pages, pages.text(kManagerName), s_->name, [this](std::string text, uint32_t then) {
          if (text.find_first_not_of(' ') != text.npos) s_->name = std::move(text);
          again(then);
        }, now);
        break;
      case View::country:
        open_country_wheel(pages, s_->session, {.players = false, .taken = [this, depth = pages.depth()](int country, uint32_t then) {
          s_->career.nationality = uint16_t(country);
          s_->pages.close_to(depth, then);
        }}, now);
        break;
      case View::button:
        open_general_settings(pages, s_->general, {[s = s_](const ml::GeneralSettings& changed) { s->general = changed; }, [s = s_](uint32_t then) { s->begin(then); }}, now);
        break;
      case View::attire: case View::rows: break;
    }
  }
  void again(uint32_t now) override {
    told_ = true;
    view_.values(values(), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return told_ ? view_.draw(now, nullptr, covered) : ui::DrawList{}; }
  std::vector<ui::ButtonHint> hints() const override {
    if (view_.focus() == View::attire) return {{ui::kReturnButton, s_->pages.text(kReturn)}};
    return both_hints(s_->pages);
  }

 private:
  using View = screens::ManagerSettingsView;
  View::Values values() const { return {s_->name, s_->session.names.country(s_->career.nationality), s_->pages.text(kAttire[size_t(s_->general.preferences.attire)])}; }

  Shared s_;
  View view_;
  bool told_ = false;   // that his details are to be entered; the window about that stands alone
};

// "Choose Your Appearance": the managers of the game's files, the higher class first (0x140B4AB40).
class AppearancePage : public Page {
 public:
  AppearancePage(Shared s, uint32_t now) : s_(std::move(s)), managers_(listed(s_->session)), view_(s_->pages.lib(), rows(), 0, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    if (in.back) {   // no way back to the club
      s_->pages.ask({"", s_->pages.text(kToTopMenu), {{s_->pages.text(kNo)}, {s_->pages.text(kYes)}}}, [s = s_](size_t answer, uint32_t then) { if (answer == 1) s->pages.close_to(s->depth, then); }, 0, now);
      return;
    }
    if (!in.confirm || managers_.empty()) return;
    const ml::CoachFile& m = managers_[view_.focus()];
    s_->career.coach = m.id;   // his own name and country, every time
    s_->career.nationality = uint16_t(m.country);
    s_->name = s_->session.names.listed_player_by_id(m.id);
    s_->general.preferences.attire = Attire::suit;
    s_->pages.open(std::make_shared<ManagerSettingsPage>(s_, now));
    tell(s_->pages, kDetails, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return both_hints(s_->pages); }

 private:
  static std::vector<ml::CoachFile> listed(const CareerSession& s) {
    std::vector<ml::CoachFile> out = career_coach_pool(s.vfs).records;
    std::sort(out.begin(), out.end(), [](const ml::CoachFile& a, const ml::CoachFile& b) { return a.cls != b.cls ? a.cls > b.cls : a.id < b.id; });
    return out;
  }
  std::vector<screens::ManagerListView::Row> rows() const {
    std::vector<screens::ManagerListView::Row> out;
    for (const ml::CoachFile& m : managers_) out.push_back({s_->session.names.listed_player_by_id(m.id), screens::manager_picture(m.id)});
    return out;
  }

  Shared s_;
  std::vector<ml::CoachFile> managers_;
  screens::ManagerListView view_;
};

// "League": for a club that plays in none of the game's (0x140B3BA40).
class LeaguePage : public Page {
 public:
  LeaguePage(Shared s, std::vector<int> leagues, uint32_t now) : s_(std::move(s)), leagues_(std::move(leagues)), view_(s_->pages.lib(), names(), now) { beside(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) beside();
    if (in.back) { s_->pages.close(now); return; }
    if (!in.confirm) return;
    s_->career.user_league = leagues_[view_.focus()];
    s_->pages.open(std::make_shared<AppearancePage>(s_, now));
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return both_hints(s_->pages); }

 private:
  void beside() { view_.league(league_info(s_->session, leagues_[view_.focus()])); }
  std::vector<screens::CompetitionName> names() const {
    std::vector<screens::CompetitionName> out;
    for (const int r : leagues_) out.push_back({s_->session.names.whole_competition(r), s_->session.names.competition_picture(r)});
    return out;
  }

  Shared s_;
  std::vector<int> leagues_;
  screens::CompetitionListView view_;
};

class LineupTypePage : public Page {
 public:
  LineupTypePage(Shared s, uint32_t now) : s_(std::move(s)), view_(s_->pages.lib(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    if (in.back) { s_->pages.close(now); return; }
    if (!in.confirm) return;
    s_->career.club_team_lineup = view_.focus() == screens::LineupTypeView::clubs;
    open_club_wheel(s_->pages, s_->session, s_->contents, {.new_career = true, .taken = [s = s_](uint32_t club, uint32_t then) {
      s->club = view::team_id(club);
      s->career.user_league = -1;
      std::vector<int> leagues = view::leagues_to_join(s->session.career.world, club);
      if (leagues.empty()) { s->pages.open(std::make_shared<AppearancePage>(s, then)); return; }
      s->pages.open(std::make_shared<LeaguePage>(s, std::move(leagues), then));
      tell(s->pages, kSelectLeague, then);
    }}, now);
    tell(s_->pages, kYearly, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return both_hints(s_->pages); }

 private:
  Shared s_;
  screens::LineupTypeView view_;
};

}  // namespace

void open_career_start(Pages& pages, CareerSession& session, std::function<void(uint32_t)> begun, uint32_t now) {
  session.open = session.unsaved = false;
  session.career.world = world_before_career(session.vfs, session.exe);
  pages.open(std::make_shared<LineupTypePage>(std::make_shared<Start>(pages, session, std::move(begun)), now));
}

}  // namespace pes::platform
