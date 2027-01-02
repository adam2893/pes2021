#include "competition_start_pages.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "career_screens.h"
#include "choices_page.h"
#include "ml/competition_mode.h"
#include "ml/played_match.h"
#include "ml/date.h"
#include "ml/competition_day.h"
#include "ml/general_settings.h"
#include "ml/player_search.h"
#include "ml/rules_view.h"
#include "pc/construct_competition.h"
#include "pc/construct_world.h"
#include "screens/competition_lists.h"
#include "screens/draw_view.h"
#include "screens/emblems.h"
#include "screens/option_views.h"
#include "screens/rules_view.h"
#include "settings_page.h"
#include "ui/shared_parts.h"
#include "wheel_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using Mode = ml::World::Mode;
using screens::CompetitionListView;
using screens::DrawView;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kNo = 0x6C0007, kYes = 0x6C0006, kRandom = 131252, kReplace = 1638878, kUpdate = 1638937, kCancel = 2097223,
                   kOn = 7077898, kOff = 7077899;
constexpr uint32_t kChooseLeague = 17629243, kChooseCup = 17629353, kChooseTeam = 17629236, kDrawIsFree = 17629354, kGroupsAreFree = 18153724, kDiscard = 7078020, kPlayer = 1704593, kEditPreset = 4522016, kTeamForEach = 14745668;
constexpr uint32_t kOwnLeague = 14745675, kOwnCup = 18219302;   // what the lists tell of the KONAMI League and the KONAMI Cup
constexpr std::array<uint32_t, 7> kTypes{327694, 327695, 327696, 327697, 327698, 327738, 327749};   // "Type 1" to "Type 7"
constexpr uint8_t kMostPeople = 32;

// How many teams a KONAMI League and a KONAMI Cup may have (the tables of 0x140ABB720).
const std::vector<uint8_t>& sizes(const Mode& m) {
  static const std::vector<uint8_t> kLeague{3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 20}, kGroups{8, 12, 16, 20, 24, 28, 32},
      kKnockout{2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 24, 28, 32};
  return m.kind == Mode::Kind::league ? kLeague : m.format == Mode::Format::groups ? kGroups : kKnockout;
}

void tell(Pages& pages, uint32_t text, uint32_t now) { pages.ask({"", pages.text(text), {{pages.text(kOk)}}}, [](size_t, uint32_t) {}, std::nullopt, now); }

// What the pages have settled so far. They share it; going back a page keeps it.
struct Start {
  Start(Pages& p, CareerSession& s, const UserSettings& u, std::function<void(uint32_t)> b) : pages(p), session(s), user(u), contents(s), begun(std::move(b)) {}
  Pages& pages;
  CareerSession& session;
  UserSettings user;
  CareerScreens contents;
  std::function<void(uint32_t)> begun;
  ml::World before;              // as the files have it, without a competition
  Mode mode;
  ModeSettings settings;
  int league = -1;               // the chosen one's regulation
  size_t teams = 0;              // that take part in the chosen cup of the files

  ml::World& world() const { return session.career.world; }
  bool own_rules() const { return ml::own_rules(mode); }
  bool groups() const { return !ml::groups_of(world(), ml::entrants_regulation(mode)).empty(); }
  ui::PageHead head() const {
    const int regulation = ml::entrants_regulation(mode);
    return screens::competition_head(pages.lib(), session.names.competition_picture(regulation), session.names.whole_competition(regulation));
  }
  std::vector<int> choice() const { return ml::choice_keys(load_regulations(session.vfs, session.exe), session.tables.competitions.kickoff, mode); }
  void in_its_design() const {   // from the choice of the cup on
    const ui::PageHead h = head();
    pages.stand_before(h.backdrop, h.european);
  }
  void back_to_files() { world() = before; }   // the wheels show every team

  void chosen(int competition) {   // everything after it begins anew, as in the original
    mode = {.kind = mode.kind, .competition = competition, .people = {}};
    if (own_rules()) {
      const bool is_league = mode.kind == Mode::Kind::league;
      mode.teams = is_league ? 20 : 32;
      mode.cards = is_league ? 4 : 1;
    }
    settings = {.league = mode.kind == Mode::Kind::league};
  }
  void build(std::vector<uint32_t> teams, std::vector<uint8_t> presets = {}) {
    mode.people = std::move(teams);
    mode.presets = std::move(presets);
    mode.injuries = settings.injuries;
    mode.fatigue = settings.fatigue;
    world() = world_of_competition(session.vfs, session.exe, before, mode);
    ml::change_settings(world(), settings.general);
  }
  void draw(bool by_lot) { draw_teams(session.vfs, session.exe, before, world(), session.tables, session.career.rng, by_lot); }
  void begin(uint32_t now) {
    const auto issues = begin_competition(session.vfs, session.exe, before, world(), session.tables, session.career.rng);
    if (!issues.empty()) throw std::runtime_error("the game cannot be begun: " + issues.front());
    if (!ml::match_of_today(world())) ml::competition_next(session.career, session.tables, ml::make_date(9999, 1, 1));   // the menu stands on the first match day
    session.opened();
    session.unsaved = true;
    begun(now);
  }
};
using Shared = std::shared_ptr<Start>;

// ---- the places of the teams

class DrawPage : public HeadedPage {
 public:
  DrawPage(Shared s, uint32_t now) : HeadedPage(s->groups() ? std::optional(s->head()) : std::nullopt), s_(std::move(s)) { show(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_->move(*in.step, now); return; }
    if (picked_) {
      if (in.back) picked_.reset(), view_->pick(picked_, now);
      else if (in.confirm && !view_->on_button()) exchange(*picked_, view_->focus(), now);
      return;
    }
    if (in.back) {
      s_->pages.ask({"", s_->pages.text(kDiscard), {{s_->pages.text(kNo)}, {s_->pages.text(kYes)}}}, [s = s_](size_t answer, uint32_t then) {
        if (answer != 1) return;
        s->back_to_files();
        s->pages.close(then);
      }, 0, now);
    } else if (in.x) {
      s_->pages.own_sound(s_->groups() ? kGroupsDrawn : kDrawn);
      s_->draw(true);
      show(now);
    } else if (view_->on_button()) {
      if (in.confirm) s_->begin(now);
    } else if (in.confirm) {
      view_->pick(picked_ = view_->focus(), now);
    } else if (in.y) {
      another(view_->focus(), now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = view_->draw(now, nullptr, covered);
    if (!picked_ || !s_->groups()) return out;
    const uint32_t team = ml::entrants_of(s_->world()).at(*picked_);
    const ui::DrawList bar = ui::team_bar(s_->pages.lib(), screens::team_emblem(s_->pages.lib(), view::team_id(team), ui::kTeamBarEmblem), s_->contents.club(team)).draw(now);
    out.insert(out.end(), bar.begin(), bar.end());
    return out;
  }
  Behind behind() const override { return s_->mode.kind == Mode::Kind::cup ? Behind::moving : Behind::named; }
  std::vector<ui::ButtonHint> hints() const override {
    const auto text = [this](uint32_t n) { return s_->pages.text(n); };
    if (picked_ && view_->on_button()) return {{ui::kConfirmButton, text(kConfirm)}, {ui::kReturnButton, text(kReturn)}};
    if (picked_) return {{ui::kConfirmButton, text(s_->groups() ? kReplace : kConfirm)}, {ui::kReturnButton, text(kCancel)}};
    std::vector<ui::ButtonHint> out{{ui::kConfirmButton, text(view_->on_button() ? kConfirm : kReplace)}, {ui::kReturnButton, text(kReturn)}, {ui::kXButton, text(kRandom)}};
    if (!view_->on_button()) out.push_back({ui::kYButton, text(kUpdate)});
    return out;
  }

 private:
  void show(uint32_t now) {
    const std::optional<size_t> at = view_ ? std::optional(view_->focus()) : std::nullopt;
    std::vector<DrawView::Team> teams;
    for (const uint32_t t : ml::entrants_of(s_->world())) teams.push_back({view::team_id(t), s_->contents.club(t), is_person(t)});
    ui::Library& lib = s_->pages.lib();
    if (s_->groups()) view_.emplace(DrawView::groups(lib, in_groups(teams), now));
    else view_.emplace(s_->mode.kind == Mode::Kind::cup ? DrawView::tree(lib, teams, s_->world().reg_words.at(ml::entrants_regulation(s_->mode)).third_place_match(), now) : DrawView::table(lib, teams, now));
    if (at) view_->focus(*at, now);
  }
  std::vector<DrawView::Group> in_groups(const std::vector<DrawView::Team>& teams) const {
    std::vector<DrawView::Group> out;
    for (const int g : ml::groups_of(s_->world(), ml::entrants_regulation(s_->mode))) {
      const auto from = teams.begin() + std::ptrdiff_t(out.size() * ml::kGroupSize);
      out.push_back({s_->session.names.line(s_->world(), {0, {{ml::TextValue::Kind::Group, uint64_t(g)}}}, s_->session.manager), {from, from + ml::kGroupSize}});
    }
    return out;
  }
  bool is_person(uint32_t team) const { return std::count(s_->mode.people.begin(), s_->mode.people.end(), team) != 0; }

  void exchange(size_t a, size_t b, uint32_t now) {
    auto teams = ml::entrants_of(s_->world());
    std::swap(teams.at(a), teams.at(b));
    ml::set_entrants(s_->world(), teams);
    picked_.reset();
    show(now);
  }
  // Another team in this place. One that takes part already cannot be taken.
  void another(size_t place, uint32_t now) {
    auto teams = ml::entrants_of(s_->world());
    open_club_wheel(s_->pages, s_->session, s_->contents, {.match = true, .only = s_->choice(), .unavailable = [teams](uint32_t t) { return std::count(teams.begin(), teams.end(), t) != 0; },
      .taken = [this, place, teams, depth = s_->pages.depth()](uint32_t team, uint32_t then) mutable {
        const uint32_t before = std::exchange(teams.at(place), team);
        std::replace(s_->mode.people.begin(), s_->mode.people.end(), before, team);
        ml::set_people(s_->world(), s_->mode.people);
        ml::set_entrants(s_->world(), teams);
        s_->pages.close_to(depth, then);
        show(then);
      }}, now);
  }

  Shared s_;
  std::optional<DrawView> view_;
  std::optional<size_t> picked_;
};

// ---- the rules of one's own

// "Select Type" of what cards lead to. It opens on the first type, whichever holds.
class CardTypePage : public HeadedPage {
 public:
  CardTypePage(Shared s, uint32_t now) : HeadedPage(s->head()), s_(std::move(s)), view_(s_->pages.lib(), topics(s_->pages), now, screens::RulesView::kTypes) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    if (in.confirm) s_->mode.cards = uint8_t(view_.focus() + 1);
    if (in.back || in.confirm) s_->pages.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, s_->pages.text(kConfirm)}, {ui::kReturnButton, s_->pages.text(kReturn)}}; }

 private:
  static std::vector<screens::RulesView::Topic> topics(const Pages& pages) {
    std::vector<screens::RulesView::Topic> out;
    for (size_t i = 0; i < kTypes.size(); ++i) {
      const view::RuleTopic rule = view::card_rules_of_type(i + 1);
      out.push_back({.title = pages.text(kTypes[i]), .text = "", .yellow = pages.text(rule.yellow), .red = pages.text(rule.red), .cards = true});
    }
    return out;
  }

  Shared s_;
  screens::RulesView view_;
};

void open_settings(Shared s, uint32_t now);

void open_own_rules(Shared s, uint32_t now) {   // 0x140ABB720
  constexpr uint32_t kTitle = 45875701, kTeams = 45940856, kTeamsHelp = 18219381, kCards = 1638915, kCardsHelp = 14745667;
  constexpr int kHelpLines = 8;
  Pages& pages = s->pages;
  const auto turned = [](auto& value, int by, int of) { value = decltype(+value)((int(value) + (by > 0 ? 1 : of - 1)) % of); };
  ChoicePage page{.title = kTitle, .help_lines = kHelpLines, .rows = {}, .button_help = s->mode.kind == Mode::Kind::league ? 17629361u : 17629359u, .next = [s](uint32_t then) { open_settings(s, then); }};
  page.rows.push_back({.name = kTeams, .help = [] { return kTeamsHelp; }, .value = [s] { return std::to_string(s->mode.teams); }, .turn = [s](int by) {
    const auto& all = sizes(s->mode);
    const size_t at = size_t(std::find(all.begin(), all.end(), s->mode.teams) - all.begin());
    s->mode.teams = all[(at + (by > 0 ? 1 : all.size() - 1)) % all.size()];
    if (s->mode.teams == 2) s->mode.third_place = false;
  }, .opens = nullptr, .locked = nullptr});
  const ChoiceRow cards{.name = kCards, .help = [] { return kCardsHelp; }, .value = [s, &pages] { return pages.text(kTypes.at(size_t(s->mode.cards - 1))); }, .turn = nullptr,
                        .opens = [s](uint32_t then) { s->pages.open(std::make_shared<CardTypePage>(s, then)); }, .locked = nullptr};
  if (s->mode.kind == Mode::Kind::league) {
    constexpr uint32_t kOrder = 1638989;
    constexpr int kOrders = 3;
    page.rows.push_back({.name = kOrder, .help = [s] { return view::standings_order_text(s->mode.standings); }, .value = [s, &pages] { return pages.text(kTypes.at(size_t(s->mode.standings - 1))); },
                         .turn = [s](int by) { s->mode.standings = uint8_t((s->mode.standings - 1 + (by > 0 ? 1 : kOrders - 1)) % kOrders + 1); }, .opens = nullptr, .locked = nullptr});
    page.rows.push_back(cards);
  } else {
    constexpr uint32_t kLegs = 6946825, kFormat = 1638994, kGroups = 131128, kKnockout = 60948520, kThird = 1638433, kThirdHelp = 18219387;
    constexpr std::array<uint32_t, 3> kLegsHelp{17629288, 18219384, 17629287};
    page.rows.push_back({.name = kLegs, .help = [s, kLegsHelp] { return kLegsHelp.at(s->mode.two_legs); }, .value = [s, &pages] { return pages.text(kTypes.at(s->mode.two_legs)); },
                         .turn = [s, turned](int by) { turned(s->mode.two_legs, by, 3); }, .opens = nullptr, .locked = nullptr});
    page.rows.push_back({.name = kFormat, .help = [s] { return s->mode.format == Mode::Format::groups ? 18219385u : 18219386u; },
                         .value = [s, &pages] { return pages.text(s->mode.format == Mode::Format::groups ? kGroups : kKnockout); }, .turn = [s](int) {
      s->mode.format = s->mode.format == Mode::Format::groups ? Mode::Format::knockout : Mode::Format::groups;
      // A number that groups cannot be made of gives way to the next one that can. The original's rule for it has not been seen (docs/s1b-obligations.md).
      const auto& all = sizes(s->mode);
      s->mode.teams = *std::find_if(all.begin(), all.end(), [&](uint8_t n) { return n >= s->mode.teams; });
    }, .opens = nullptr, .locked = nullptr});
    page.rows.push_back(cards);
    page.rows.push_back({.name = kThird, .help = [] { return kThirdHelp; }, .value = [s, &pages] { return pages.text(s->mode.third_place ? kOn : kOff); },
                         .turn = [s](int) { s->mode.third_place = !s->mode.third_place; }, .opens = nullptr, .locked = [s] { return s->mode.teams == 2; }});
  }
  open_choices(pages, std::move(page), now);
}

// ---- the general settings and the team

// The teams of the people are settled: the game is made, and where the rules are one's own the teams take their places.
void people_chosen(Shared s, std::vector<uint32_t> teams, std::vector<uint8_t> presets, uint32_t now) {
  s->build(std::move(teams), std::move(presets));
  if (s->mode.kind == Mode::Kind::league && !s->own_rules()) { s->begin(now); return; }
  s->draw(false);
  s->pages.open(std::make_shared<DrawPage>(s, now));
  if (s->mode.kind == Mode::Kind::cup) tell(s->pages, s->groups() ? kGroupsAreFree : kDrawIsFree, now);
}

void open_team_wheel(Shared s, std::function<bool(uint32_t)> unavailable, std::function<void(uint32_t, uint32_t)> taken, uint32_t now) {
  s->back_to_files();
  open_club_wheel(s->pages, s->session, s->contents, {.match = true, .league = s->league, .only = s->league < 0 ? std::optional(s->choice()) : std::nullopt, .unavailable = std::move(unavailable), .taken = std::move(taken)}, now);
}

void open_team(Shared s, uint32_t now) {
  open_team_wheel(s, nullptr, [s](uint32_t team, uint32_t then) { people_chosen(s, {team}, {}, then); }, now);
  tell(s->pages, kChooseTeam, now);
}

// ---- several people: each has a team and a personal preset

struct Person { uint32_t team = 0; uint8_t preset = 0; };   // team 0: not chosen yet
using People = std::vector<Person>;

class PersonPresetPage : public Page {
 public:
  PersonPresetPage(Shared s, std::vector<bool> taken, std::function<void(uint8_t, uint32_t)> chosen, uint32_t now)
      : s_(std::move(s)), taken_(std::move(taken)), chosen_(std::move(chosen)),
        view_(s_->pages.lib(), names(), size_t(std::find(taken_.begin(), taken_.end(), false) - taken_.begin()), now) { view_.taken(taken_, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step, now);
    if (in.back) s_->pages.close(now);
    else if (in.x) s_->pages.own_sound(kPresetOpens), edits_ = true, open_preset(s_->pages, s_->user.values, view_.focus(), now);
    else if (in.confirm && !taken_[view_.focus()]) chosen_(uint8_t(view_.focus()), now);
  }
  void again(uint32_t now) override {
    if (!std::exchange(edits_, false)) return;
    s_->user.write();
    view_.names(names(), view_.focus(), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    return {{ui::kConfirmButton, s_->pages.text(kConfirm)}, {ui::kReturnButton, s_->pages.text(kReturn)}, {ui::kXButton, s_->pages.text(kEditPreset)}};
  }

 private:
  std::vector<std::string> names() const {
    std::vector<std::string> out;
    for (size_t i = 0; i < menu::kPresets; ++i) out.push_back(preset_name(s_->pages, s_->user.values, i));
    return out;
  }

  Shared s_;
  std::vector<bool> taken_;
  std::function<void(uint8_t, uint32_t)> chosen_;
  screens::PresetListView view_;
  bool edits_ = false;   // the page of a preset lies over this one
};

class PeoplePage : public Page {
 public:
  PeoplePage(Shared s, uint32_t now) : s_(std::move(s)), people_(s_->settings.people) { show(0, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (!view_->on_button()) left_ = view_->focus(); move(*in.step, now); return; }
    if (in.back) { s_->pages.close(now); return; }
    if (!in.confirm) return;
    if (!view_->on_button()) { choose(view_->focus(), now); return; }
    if (first_without() < people_.size()) { tell(s_->pages, kTeamForEach, now); return; }
    std::vector<uint32_t> teams;
    std::vector<uint8_t> presets;
    for (const Person& p : people_) teams.push_back(p.team), presets.push_back(p.preset);
    people_chosen(s_, std::move(teams), std::move(presets), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_->draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, s_->pages.text(kConfirm)}, {ui::kReturnButton, s_->pages.text(kReturn)}}; }

 private:
  size_t first_without() const { return size_t(std::find_if(people_.begin(), people_.end(), [](const Person& p) { return p.team == 0; }) - people_.begin()); }
  void move(ui::Step step, uint32_t now) {
    const bool from_button = view_->on_button();
    view_->move(step, now);
    if (from_button && step.direction == ui::Direction::up && !view_->on_button()) view_->focus(left_, now);   // back to the card it came from
  }
  void show(size_t focus, uint32_t now) {
    std::vector<DrawView::Team> cards;
    for (size_t i = 0; i < people_.size(); ++i) {
      std::string name = s_->pages.text(kPlayer);
      if (const size_t at = name.find("%d"); at != std::string::npos) name.replace(at, 2, std::to_string(i + 1));
      if (const uint32_t t = people_[i].team) cards.push_back({view::team_id(t), s_->contents.club(t), false});
      else cards.push_back({0, std::move(name), false});
    }
    view_.emplace(DrawView::people(s_->pages.lib(), cards, now));
    view_->focus(focus, now);
  }
  void choose(size_t person, uint32_t now) {
    std::vector<bool> taken(menu::kPresets);
    std::vector<uint32_t> others;
    for (size_t i = 0; i < people_.size(); ++i) if (i != person && people_[i].team) taken[people_[i].preset] = true, others.push_back(people_[i].team);
    s_->pages.open(std::make_shared<PersonPresetPage>(s_, std::move(taken), [this, person, others, depth = s_->pages.depth()](uint8_t preset, uint32_t then) {
      open_team_wheel(s_, [others](uint32_t t) { return std::count(others.begin(), others.end(), t) != 0; }, [this, person, preset, depth](uint32_t team, uint32_t at) {
        people_[person] = {team, preset};
        s_->pages.close_to(depth, at);
        show(first_without(), at);   // the next one without a team, then the button
      }, then);
    }, now));
  }

  Shared s_;
  People people_;
  std::optional<DrawView> view_;
  size_t left_ = 0;
};

void open_settings(Shared s, uint32_t now) {
  const auto clubs = [&] { const ml::World& w = s->before; size_t n = 0; for (const view::ClubGroup& g : view::match_groups(w, s->session.tables)) if (g.regulation == s->league) n = g.clubs.size(); return n; };
  s->settings.most_people = std::min<size_t>(kMostPeople, s->own_rules() ? s->mode.teams : s->league < 0 ? s->teams : std::max<size_t>(clubs(), 1));
  s->settings.people = std::min(s->settings.people, s->settings.most_people);
  open_mode_settings(s->pages, s->settings, {.changed = [s](const ModeSettings& changed) { s->settings = changed; }, .begins = [s](uint32_t then) {
    if (s->settings.people == 1) { open_team(s, then); return; }
    s->pages.open(std::make_shared<PeoplePage>(s, then));
    tell(s->pages, kTeamForEach, then);
  }}, now);
  if (s->mode.kind == Mode::Kind::cup) s->pages.play(s->session.music_of(ml::entrants_regulation(s->mode)));   // 0x140AACCB0: not for a league
}

// ---- the competition

class CompetitionChoicePage : public Page {
 public:
  CompetitionChoicePage(Shared s, uint32_t now) : s_(std::move(s)), rows_(rows(*s_)), view_(s_->pages.lib(), names(), now) {
    view_.heads(league() ? CompetitionListView::kLeagues : CompetitionListView::kCups);
    beside();
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) beside();
    if (in.turn) view_.turn(in.turn);
    if (in.back) { s_->pages.close(now); return; }
    if (!in.confirm) return;
    const Row& row = rows_[view_.focus()];
    s_->chosen(row.competition);
    s_->league = league() && !s_->own_rules() ? row.regulation : -1;
    s_->teams = size_t(row.cup.teams);
    if (!league()) s_->in_its_design();
    if (s_->own_rules()) open_own_rules(s_, now);
    else open_settings(s_, now);
  }
  void again(uint32_t) override { s_->pages.stand_before(nullptr); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, s_->pages.text(kConfirm)}, {ui::kReturnButton, s_->pages.text(kReturn)}}; }

 private:
  struct Row { int competition = 0, regulation = 0; std::vector<uint32_t> clubs; CompetitionListView::Cup cup; };
  bool league() const { return s_->mode.kind == Mode::Kind::league; }

  static std::vector<Row> rows(const Start& s) {
    std::vector<Row> out;
    if (s.mode.kind == Mode::Kind::league) {
      for (view::ClubGroup& g : view::match_groups(s.before, s.session.tables))
        if (g.league) out.push_back({.competition = int(s.session.names.competition_picture(g.regulation)), .regulation = g.regulation, .clubs = std::move(g.clubs), .cup = {}});
      out.push_back({.competition = ml::kKonamiLeague, .regulation = ml::kKonamiLeagueTable, .clubs = {}, .cup = {}});
      return out;
    }
    const auto load = load_regulations(s.session.vfs, s.session.exe);
    for (const auto& [competition, regulation] : ml::kCups) {
      const ml::CupRules r = ml::cup_rules(load, competition);
      out.push_back({.competition = competition, .regulation = regulation, .clubs = {}, .cup = {.teams = r.teams, .groups = r.groups, .two_legs = r.two_legs, .final_two_legs = r.final_two_legs, .third_place = r.third_place}});
    }
    return out;
  }
  std::vector<screens::CompetitionName> names() const {
    std::vector<screens::CompetitionName> out;
    for (const Row& r : rows_) out.push_back({s_->session.names.whole_competition(r.regulation), s_->session.names.competition_picture(r.regulation)});
    return out;
  }
  void beside() {
    const Row& row = rows_[view_.focus()];
    if (row.competition == ml::kKonamiLeague && league()) view_.told(s_->pages.text(kOwnLeague));
    else if (row.competition == ml::kKonamiCup) view_.told(s_->pages.text(kOwnCup));
    else if (league()) view_.teams(s_->contents.teams(row.clubs));
    else view_.cup(row.cup);
  }

  Shared s_;
  std::vector<Row> rows_;
  CompetitionListView view_;
};

}  // namespace

void open_competition_start(Pages& pages, CareerSession& session, const UserSettings& user, Mode::Kind kind, std::function<void(uint32_t)> begun, uint32_t now) {
  session.open = session.unsaved = false;
  session.career.world = world_of_matches(session.vfs, session.exe);
  const auto s = std::make_shared<Start>(pages, session, user, std::move(begun));
  s->before = session.career.world;
  s->mode.kind = kind;
  pages.open(std::make_shared<CompetitionChoicePage>(s, now));
  pages.play(kSongsOfMenus);   // 0x140B1C990: also when one comes back from a cup's settings
  tell(pages, kind == Mode::Kind::league ? kChooseLeague : kChooseCup, now);
}

}  // namespace pes::platform
