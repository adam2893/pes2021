#include "manager_pages.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ml/date.h"
#include "ml/manager_view.h"
#include "ml/player_card.h"
#include "offers_pages.h"
#include "player_screens.h"
#include "screens/management_view.h"
#include "screens/tiles_view.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::FavouritePlayerView;
using screens::SeasonView;
using screens::TilesView;
using screens::TitlesView;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kNo = 0x6C0007, kYes = 0x6C0006, kDelete = 2621494;
constexpr uint32_t kTwoYears = 1638769, kOneYear = 1704577, kMoreTitles = 1704608, kSeasonsHere = 4915266, kRunOfWins = 4915267, kDay = 1639027, kMonths = 7078125;
constexpr uint32_t kNoFavourites = 17694885, kForget = 17694874, kTitleOfPhase = 1638552;

std::string season_text(const CareerSession& s, const view::SeasonYears& y) {
  return y.two ? s.names.text(kTwoYears, {std::to_string(y.first), std::to_string(y.first + 1)}) : s.names.text(kOneYear, {std::to_string(y.first)});
}

class TitlesPage : public Page {
 public:
  TitlesPage(Pages& pages, CareerSession& s, uint32_t now) : pages_(pages), s_(s), view_(pages.lib(), rows(s), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    else if (in.back) ml::titles_seen(s_.career.world), pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static std::vector<TitlesView::Row> rows(const CareerSession& s) {
    std::vector<TitlesView::Row> out;
    for (const view::Glory& g : view::past_glories(s.career.world, s.tables.competitions)) {
      TitlesView::Row r{{s.names.competition(g.named_after), s.names.competition_picture(g.competition)}, std::to_string(g.seasons.size()), {}, ""};
      for (const auto& y : g.seasons) r.seasons.push_back(season_text(s, y));
      r.fresh = g.fresh;
      if (r.seasons.size() > TitlesView::kSeasons) r.more = s.names.text(kMoreTitles, {std::to_string(r.seasons.size() - TitlesView::kSeasons)});
      out.push_back(std::move(r));
    }
    return out;
  }

  Pages& pages_;
  CareerSession& s_;
  TitlesView view_;
};

class SeasonsPage : public Page {
 public:
  SeasonsPage(Pages& pages, const CareerSession& s, const CareerScreens& contents)
      : pages_(pages), s_(s), contents_(contents), count_(s.career.world.history.seasons.size()), at_(count_ - 1), view_(pages.lib()) {
    if (count_) show();   // before the first day of play there is no season yet: the page as its layout has it (0x140B72E40)
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step);
    else if (in.turn && count_ > 1) at_ = (at_ + (in.turn > 0 ? 1 : count_ - 1)) % count_, show();
    else if (in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  void show() {
    const ml::World& w = s_.career.world;
    const view::SeasonRecord r = view::season_record(w, s_.tables, at_);
    SeasonView::Season out{season_text(s_, r.years), contents_.club(r.club), s_.names.text(kSeasonsHere, {std::to_string(r.in_a_row)}), view::team_id(r.club), {}, {}};
    for (const auto& c : r.results)
      out.results.push_back({{s_.names.competition(c.named_after), s_.names.competition_picture(c.competition)},
                             c.wins > 1 ? s_.names.text(kRunOfWins, {std::to_string(c.wins)}) : c.place ? s_.names.text(c.place) : "-"});
    const std::string league = r.league >= 0 ? s_.names.whole_competition(r.league) : "";
    for (const auto& p : r.squad)
      out.players.push_back({s_.names.listed_player(w, p.player), int(view::player_card(w, s_.tables, p.player).player.position),
                             !p.text ? "" : p.of_league ? s_.names.text(p.text, {league}) : s_.names.text(p.text)});
    view_.season(std::move(out), at_, count_);
  }

  Pages& pages_;
  const CareerSession& s_;
  const CareerScreens& contents_;
  size_t count_, at_;       // the latest season first
  SeasonView view_;
};

class FavouritePage : public Page {
 public:
  FavouritePage(Pages& pages, CareerSession& s, const CareerScreens& contents) : pages_(pages), s_(s), contents_(contents), players_(view::favourite_players(s.career.world)), view_(pages.lib()) {
    ml::favourites_seen(s.career.world);
    show();
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step);
    else if (in.turn && players_.size() > 1) at_ = (at_ + (in.turn > 0 ? 1 : players_.size() - 1)) % players_.size(), show();
    else if (in.x) pages_.own_sound(kPopUp), forget(now);
    else if (in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  const menu::HelpTopic* help() const override { return &menu::page_help::kFavouritePlayers; }
  std::optional<int> comes_with() const override { return kFavouritesCome; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}, {ui::kXButton, pages_.text(kDelete)}}; }
  Behind behind() const override { return Behind::own; }

 private:
  void forget(uint32_t now) {   // 0x140B8F9A0
    pages_.ask({"", s_.names.text(kForget, {s_.names.listed_player(s_.career.world, players_[at_])}), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) {
      if (answer != 1) return;
      ml::forget_favourite(s_.career.world, players_[at_]);
      s_.unsaved = true;
      players_ = view::favourite_players(s_.career.world);
      if (players_.empty()) { pages_.close(then); return; }
      at_ = std::min(at_, players_.size() - 1);
      show();
    }, 0, now);
  }
  std::string words(const view::DiaryLine& l) const {
    using Names = view::DiaryLine::Names;
    const auto text = [&](const std::vector<std::string>& values = {}) { return s_.names.text(l.text, values); };
    const std::string number = std::to_string(l.number);
    switch (l.names) {
      case Names::nothing: break;
      case Names::club: return text({contents_.club(l.club)});
      case Names::role: return text({s_.names.text(view::team_role_text(l.number))});
      case Names::competition: {
        const std::string name = s_.names.competition(l.competition);
        if (l.text == kTitleOfPhase) return name + " " + text({"1"});
        return l.rank ? text({name, std::to_string(l.rank), number}) : text({name});
      }
    }
    return text();
  }
  void show() {
    const ml::World& w = s_.career.world;
    FavouritePlayerView::Player p{s_.names.listed_player(w, players_[at_]), w.players[players_[at_]].shirt, {}};
    for (const view::DiaryLine& l : view::diary_lines(w, s_.tables, players_[at_])) {
      const std::string when = l.season ? season_text(s_, *l.season)
                                        : s_.names.text(kDay, {std::to_string(ml::date_year(l.date)), s_.names.text(kMonths + uint32_t(ml::date_month(l.date)) - 1), std::to_string(ml::date_day(l.date))});
      p.lines.push_back({when, words(l)});
    }
    view_.player(std::move(p), at_, players_.size());
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  std::vector<uint32_t> players_;
  size_t at_ = 0;
  FavouritePlayerView view_;
};

class ManagementPage : public Page {
 public:
  ManagementPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents),
        tiles_(pages.lib(), TilesView::management, {{4915263, 17694872, "icon_titleCollection"}, {4915277, 17694871, "icon_favoritePlayers"}, {4915264, 17694873, "icon_result"}, {kOffers, 18219688, "icon_offer"}}, 0, now) { again(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { tiles_.move(*in.step, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    const ml::World& w = s_.career.world;
    switch (tiles_.focus()) {
      case 0: pages_.open(std::make_shared<TitlesPage>(pages_, s_, now)); return;
      case 1:
        if (view::favourite_players(w).empty()) pages_.ask({"", pages_.text(kNoFavourites), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
        else pages_.open(std::make_shared<FavouritePage>(pages_, s_, contents_));
        return;
      case 2:
        pages_.open(std::make_shared<SeasonsPage>(pages_, s_, contents_));
        return;
      default: open_offers(pages_, s_, contents_, now);
    }
  }
  void again(uint32_t) override {
    const view::Unseen u = view::unseen(s_.career.world);
    tiles_.mark(0, u.titles);
    tiles_.mark(1, u.favourites);
    tiles_.mark(3, u.offers);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return tiles_.draw(now); }
  const menu::HelpTopic* help() const override { return &menu::page_help::kManagementCareer; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static constexpr uint32_t kOffers = 1901190;

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  TilesView tiles_;
};

}  // namespace

void open_management(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  pages.open(std::make_shared<ManagementPage>(pages, session, contents, now));
  pages.play(kSongsOfMenus);   // 0x140B6AF20
}

}  // namespace pes::platform
