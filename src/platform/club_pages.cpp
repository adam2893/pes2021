#include "club_pages.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "competition_page.h"
#include "ml/career_view.h"
#include "ml/club_view.h"
#include "ml/shirt_numbers.h"
#include "ml/player_card.h"
#include "player_screens.h"
#include "screens/club_pages_view.h"
#include "screens/competition_pages.h"
#include "screens/emblems.h"
#include "squad_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kCancel = 7077928, kPlayerInfo = 1704102;
constexpr uint32_t kOverall = 1638970, kTwoYears = 1638891, kNoRating = 32964794;
constexpr uint32_t kAboutRoles = 1835238, kRolesExplained = 14745688, kPersonalityExplained = 17039426, kPersonality = 1835236, kImpact = 1835250, kBoth = 7078164,
                   kDetails = 32964795, kNone = 393259, kNobodyHas = 1704552, kInBrackets = 1639034, kLevel = 1638931, kOthers = 36765717;
constexpr uint32_t kStrengths[4] = {1704247, 131096, 1835228, 60948606};   // 0x142985C00
constexpr uint32_t kNationalTeam = 1704187, kReleased = 1704619, kRetires = 39976961, kBorrowed = 18154053, kJoined = 1704044, kLent = 4915270;

class ShirtNumbersPage : public Page {
 public:
  ShirtNumbersPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), team_(team), head_(screens::team_header(pages.lib(), view::team_id(team), contents.club(team))), view_(pages.lib(), holders(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (in.turn) { view_.turn(in.turn, now); return; }
    if (in.back) {
      if (view_.picked()) view_.pick(0, now);
      else pages_.close(now);
      return;
    }
    if (in.x) {
      if (const auto p = players_.find(view_.number()); p != players_.end()) open_number_player(pages_, s_, contents_, team_, p->second, now);
      return;
    }
    if (!in.confirm || !view_.can_confirm()) return;
    if (!view_.picked()) { view_.pick(view_.number(), now); return; }
    exchange(view_.picked(), view_.number(), now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  ui::DrawList head(uint32_t now) const override { return head_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out;
    if (view_.can_confirm()) out.push_back({ui::kConfirmButton, pages_.text(kConfirm)});
    out.push_back({ui::kReturnButton, pages_.text(view_.picked() ? kCancel : kReturn)});
    if (players_.contains(view_.number())) out.push_back({ui::kXButton, pages_.text(kPlayerInfo)});
    return out;
  }
  Behind behind() const override { return Behind::moving; }

 private:
  std::map<uint16_t, screens::ShirtNumbersView::Holder> holders() {
    const ml::World& w = s_.career.world;
    std::map<uint16_t, screens::ShirtNumbersView::Holder> out;
    players_.clear();
    for (const view::PlayerView& p : view::squad_view(w, s_.tables.development, team_)) {
      const uint16_t number = w.team_of(team_)->national ? w.players[p.player].nation_shirt : w.players[p.player].shirt;
      players_[number] = p.player;
      out[number] = {int(p.position), s_.names.listed_player(w, p.player)};
    }
    return out;
  }
  // What the two places hold changes sides, at once (0x140B7F4E0).
  void exchange(uint16_t from, uint16_t to, uint32_t now) {
    const auto a = players_.find(from), b = players_.find(to);
    if (a != players_.end() || b != players_.end()) {
      if (a != players_.end()) ml::change_shirt(s_.career.world, *s_.career.world.team_of(team_), a->second, to);
      else ml::change_shirt(s_.career.world, *s_.career.world.team_of(team_), b->second, from);
      s_.unsaved = true;
    }
    view_.pick(0, now);
    view_.holders(holders(), now);
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  uint32_t team_;
  std::map<uint16_t, uint32_t> players_;   // who has a number
  ui::Scene head_;
  screens::ShirtNumbersView view_;
};

class PlayerStatusPage : public Page {
 public:
  PlayerStatusPage(Pages& pages, CareerSession& session, const CareerScreens& contents) : pages_(pages), s_(session), contents_(contents) { show(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    if (in.turn) { page_ = (page_ + (in.turn > 0 ? 1 : View::kPages - 1)) % View::kPages; show(); return; }
    if (in.step && in.step->direction == ui::Direction::up) view_->roll(-1);
    if (in.step && in.step->direction == ui::Direction::down) view_->roll(1);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  const menu::HelpTopic* help() const override { return &menu::page_help::kPlayerStatus; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  using View = screens::PlayerStatusView;

  void show() {
    const ml::World& w = s_.career.world;
    const auto kind = View::Kind(page_);
    std::vector<View::Row> rows;
    const auto row = [&](uint32_t player, std::string words, View::Arrow arrow = View::Arrow::none) {
      const view::PlayerView p = view::player_view(w, s_.tables.development, player);
      rows.push_back({screens::player_picture(pages_.lib(), p.id), s_.names.listed_player(w, player), int(p.position), p.rating, std::move(words), arrow});
    };
    if (kind == View::Kind::called_up) {
      for (const auto& c : view::called_up(w)) row(c.player, s_.names.text(kNationalTeam, {contents_.club(c.nation)}));
    } else if (kind == View::Kind::absent) {
      for (const uint32_t p : view::absent_players(w)) row(p, out_for(s_, w.players[p].days_out));
    } else {
      using enum view::Movement::Kind;
      for (const auto& m : view::movements(w, s_.tables)) {
        const auto arrow = m.kind == none ? View::Arrow::none : m.kind == borrowed || m.kind == joined ? View::Arrow::in : View::Arrow::out;
        const uint32_t words = m.kind == released ? kReleased : m.kind == retires ? kRetires : m.kind == borrowed ? kBorrowed : m.kind == joined ? kJoined : kLent;
        const std::string club = m.kind == borrowed || m.kind == lent ? contents_.club(m.team) : "";
        row(m.player, m.kind == none ? "" : s_.names.text(words, {club}), arrow);
      }
    }
    view_.emplace(pages_.lib(), kind, std::move(rows));
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  size_t page_ = 0;
  std::optional<View> view_;
};

class PlayerResultsPage : public Page {
 public:
  PlayerResultsPage(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t team)
      : pages_(pages), head_(screens::team_header(pages.lib(), view::team_id(team), contents.club(team))),
        view_(pages.lib(), contents_of(session, team), team == view::manager_view(session.career.world).club) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    if (in.turn) { view_.turn(in.turn); return; }
    if (in.step && in.step->direction == ui::Direction::up) view_.roll(-1);
    if (in.step && in.step->direction == ui::Direction::down) view_.roll(1);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  ui::DrawList head(uint32_t now) const override { return head_.draw(now); }
  const menu::HelpTopic* help() const override { return &menu::page_help::kPlayerRecords; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  using View = screens::PlayerResultsView;

  static std::vector<View::Page> contents_of(const CareerSession& s, uint32_t team) {
    const ml::World& w = s.career.world;
    const int year = int(ml::date_year(w.date)) - (int(ml::date_month(w.date)) < w.season_month ? 1 : 0);
    std::vector<View::Page> out;
    for (const view::PlayerResults& r : view::player_results(w, s.tables, team)) {
      View::Page page{r.competition ? s.names.text(kTwoYears, {std::to_string(year), std::to_string(year + 1)}) + "  " +
                                          (r.competition->whole ? s.names.whole_competition(r.competition->competition) : s.names.competition(r.competition->competition))
                                    : s.names.text(kOverall), {}};
      for (const auto& row : r.rows) {
        char rating[16];
        std::snprintf(rating, sizeof rating, "%.1f", double(float(row.ratings) / float(std::max(row.rated, 1)) / 10.0f));
        page.rows.push_back({int(view::player_view(w, s.tables.development, row.player).position), s.names.listed_player(w, row.player),
                             {std::to_string(row.matches), std::to_string(row.goals), std::to_string(row.assists), row.rated ? rating : s.names.text(kNoRating),
                              std::to_string(row.yellow), std::to_string(row.red)}});
      }
      out.push_back(std::move(page));
    }
    return out;
  }

  Pages& pages_;
  ui::Scene head_;
  View view_;
};

class ClubPerformancePage : public Page {
 public:
  ClubPerformancePage(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), view_(pages.lib(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    if (view_.entry() == screens::ClubPerformanceView::Entry::competitions) open_own_competitions(pages_, s_, contents_, now);
    else open_player_records(pages_, s_, contents_, view::manager_view(s_.career.world).club);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  Pages& pages_;
  const CareerSession& s_;
  const CareerScreens& contents_;
  screens::ClubPerformanceView view_;
};

// "Team Role": the first row explains roles and personality, each other one is a role.
class TeamRolesPage : public Page {
 public:
  TeamRolesPage(Pages& pages, const CareerSession& session, uint32_t now) : pages_(pages), s_(session), view_(pages.lib(), rows(session), now) { show(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (view_.move(*in.step, now)) show(); return; }
    if (in.turn) { view_.turn(); return; }
    if (in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  using View = screens::TeamRolesView;

  static std::vector<View::Row> rows(const CareerSession& s) {
    std::vector<View::Row> out{{s.names.text(kAboutRoles), 0}};
    for (const int role : view::kRoleOrder) out.push_back({s.names.text(view::team_role_text(role)), view::team_role(s.career.world, s.tables, role).stars});
    return out;
  }

  void show() {
    const ml::World& w = s_.career.world;
    View::Content c;
    if (view_.focus() == 0) {
      c.title = pages_.text(kAboutRoles);
      c.explained = {pages_.text(kRolesExplained), pages_.text(kPersonalityExplained)};
      c.second_heading = s_.names.text(kBoth, {pages_.text(kPersonality), pages_.text(kImpact)});
      view_.content(c);
      return;
    }
    const int phase = view::kRoleOrder[view_.focus() - 1];
    const view::TeamRole r = view::team_role(w, s_.tables, phase);
    c.title = pages_.text(view::team_role_text(phase));
    c.second_heading = pages_.text(kDetails);
    c.nobody = s_.names.text(kNobodyHas, {c.title});
    for (size_t i = 0; i < 4; ++i) {
      c.personality[i] = {pages_.text(view::personality_text(int(i), false)), pages_.text(view::personality_text(int(i), true)), r.personality[i][0], r.personality[i][1]};
      c.effects[i] = {pages_.text(kStrengths[i]), r.strengths[i]};
    }
    const auto position = [&](uint32_t p) { return int(view::player_view(w, s_.tables.development, p).position); };
    for (const auto& h : r.holders) {
      const std::string name = s_.names.listed_player(w, h.player);
      c.holders.push_back({position(h.player), h.level ? s_.names.text(kInBrackets, {name, s_.names.text(kLevel, {std::to_string(h.level)})}) : name});
    }
    for (const uint32_t p : r.candidates) c.candidates.push_back({position(p), s_.names.listed_player(w, p)});
    const auto more = [&](size_t all, size_t places) { return all > places ? s_.names.text(kOthers, {std::to_string(all - places)}) : std::string(); };
    c.more_holders = more(c.holders.size(), View::kHolders);
    c.more_candidates = more(c.candidates.size(), View::kCandidates);
    const view::RoleEffects does = view::role_effects(phase);
    const auto texts = [&](const std::vector<view::RoleEffect>& from) {
      std::vector<std::string> out;
      for (const auto& e : from) out.push_back(s_.names.text(e.text, {e.strength ? pages_.text(e.strength) : ""}));
      if (out.empty()) out.push_back(pages_.text(kNone));
      return out;
    };
    c.basic = texts(does.basic);
    c.special = texts(does.special);
    view_.content(c);
  }

  Pages& pages_;
  const CareerSession& s_;
  View view_;
};

}  // namespace

void open_team_roles(Pages& pages, const CareerSession& session, uint32_t now) {
  if (session.career.world.user_team()) pages.open(std::make_shared<TeamRolesPage>(pages, session, now));
}

void open_club_performance(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now) {
  if (session.career.world.user_team()) pages.open(std::make_shared<ClubPerformancePage>(pages, session, contents, now));
}

void open_player_status(Pages& pages, CareerSession& session, const CareerScreens& contents) {
  if (session.career.world.user_team()) pages.open(std::make_shared<PlayerStatusPage>(pages, session, contents));
}

ui::Scene club_head(Pages& pages, const CareerSession& session, const CareerScreens& contents) {
  const uint32_t team = view::manager_view(session.career.world).club;
  return screens::team_header(pages.lib(), view::team_id(team), contents.club(team));
}

void open_player_records(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t team) {
  pages.open(std::make_shared<PlayerResultsPage>(pages, session, contents, team));
}

void open_shirt_numbers(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now) {
  if (session.career.world.team_of(team)) pages.open(std::make_shared<ShirtNumbersPage>(pages, session, contents, team, now));
}

}  // namespace pes::platform
