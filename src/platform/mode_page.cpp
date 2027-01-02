#include "mode_page.h"

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "career_match_page.h"
#include "career_screens.h"
#include "club_pages.h"
#include "competition_page.h"
#include "database_pages.h"
#include "full_time_page.h"
#include "game_plan_pages.h"
#include "knockout_pages.h"
#include "menu/career_menu.h"
#include "ml/calendar.h"
#include "ml/career_texts.h"
#include "ml/career_view.h"
#include "ml/general_settings.h"
#include "ml/competition_day.h"
#include "ml/competition_mode.h"
#include "ml/competition_view.h"
#include "ml/knockout_view.h"
#include "ml/money_view.h"
#include "ml/played_match.h"
#include "round_pages.h"
#include "save_pages.h"
#include "settings_page.h"
#include "schedule_page.h"
#include "screens/competition_pages.h"
#include "screens/mode_menu_view.h"
#include "season_pages.h"
#include "squad_page.h"
#include "team_info_pages.h"

namespace pes::platform {
namespace {

using menu::CareerEntry;
using Mode = ml::World::Mode;
constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;   // 1 January 9999
// Texts of the game.
constexpr uint32_t kReturn = 0x6C0029, kConfirm = 0x6C0023, kNo = 0x6C0007, kYes = 0x6C0006, kLeaveQuestion = 0x12B0082, kTwoParts = 0x4E0116, kAgainst = 0x3A20036, kSeasonComplete = 0x1900F7;
constexpr uint32_t kWrites = 41;   // pictures the folder stays
constexpr uint16_t kSeasonEnds = 25;   // an event of the calendar

class ModePage : public Page {
 public:
  ModePage(Pages& pages, CareerSession& session, SettingsMenu settings, uint32_t now) : pages_(pages), s_(session), settings_(std::move(settings)), contents_(session) {
    settings_.speak = [&pages](const std::string&) { pages.notice("the language is changed from the main menu, not from a game in progress"); };
    build(now);
    today_ = next_competition().value_or(competition());
    const ui::PageHead design = screens::competition_head(pages.lib(), s_.names.competition_picture(competition()), "");   // of the cup, before all its pages
    pages.stand_before(design.backdrop, design.european);
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) return;
    if (in.back && !view_->back(now)) {
      pages_.ask({"", pages_.text(kLeaveQuestion), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) { if (answer == 1) pages_.stand_before(nullptr), pages_.close(then); }, 0, now);
      return;
    }
    if (!in.confirm) return;
    if (const auto taken = view_->confirm(now)) take(taken->entry, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  std::shared_ptr<const ui::Scene> backdrop() const override { return view_->backdrop(); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }
  std::optional<int> comes_with() const override { return kModeOpens; }   // 0x140CD1EA0
  void stands() { pages_.play(s_.music_of(today_)); }                     // 0x140C8D630: asked by the menu when nothing comes before it any more

 private:
  const ml::World& world() const { return s_.career.world; }
  bool cup() const { return world().mode.kind == Mode::Kind::cup; }
  bool season_ends() const { return !cup() && ml::calendar_has_event(world(), kSeasonEnds, world().date); }

  void build(uint32_t now) {
    const menu::ModeDay day{.cup = cup(), .own_rules = ml::own_rules(world().mode), .several = world().mode.people.size() > 1, .match = ml::match_of_today(world()) != nullptr, .season_end = season_ends()};
    menu_.emplace(menu::mode_tabs(day), [this](uint8_t entry) { return available(entry); }, [](uint8_t) { return false; });
    view_.emplace(pages_.lib(), *menu_, content(), now);
  }

  bool available(uint8_t entry) const {
    switch (entry) {
      case CareerEntry::to_next_match: case CareerEntry::participants: return ml::match_of_today(world()) != nullptr;
      default: return true;
    }
  }

  // 0x140ADCC40, 0x140ADD4D0.
  screens::ModeMenuContent content() const {
    const ml::World& w = world();
    const auto& names = s_.names;
    const bool one = w.mode.people.size() == 1;
    screens::ModeMenuContent c;
    if (!season_ends()) c.competition = names.competition_picture(competition());
    c.date = cup() ? "" : contents_.date(ml::view::day_of(w.date));
    if (const ml::Match* m = ml::match_of_today(w)) {
      const std::string round = names.line(w, ml::round_text(w, *m), s_.manager), name = names.competition(m->reg);
      c.title = round.empty() ? name : names.text(kTwoParts, {name, round});
      c.name = contents_.club(m->home) + " " + pages_.text(kAgainst) + " " + contents_.club(m->away);
      c.teams = {ml::view::team_id(m->home), ml::view::team_id(m->away)};
      c.match = true;
      return c;
    }
    if (season_ends()) c.title = pages_.text(kSeasonComplete);
    else if (cup()) c.title = reached();
    else if (const auto events = ml::calendar_day_events(w, w.date); !events.empty()) c.title = names.line(w, ml::view::event_line(events.front()), s_.manager);
    if (one) c.name = contents_.club(w.manager_club), c.teams[0] = ml::view::team_id(w.manager_club);   // of several people the original names nobody
    return c;
  }
  // How far he came in the cup that is over; of several people, what its winner won.
  std::string reached() const {
    const ml::World& w = world();
    const int code = w.mode.competition;
    uint32_t who = w.manager_club;
    if (w.mode.people.size() > 1)
      for (const ml::Team& t : w.teams) if (ml::competition_place_by_code(w, code, t.handle) == 0) who = t.handle;
    const uint32_t text = ml::view::place_text(w, s_.tables, code, ml::competition_place_by_code(w, code, who));
    return text ? pages_.text(text) : "";
  }
  int competition() const { return ml::view::game_competition(world()); }
  // The one that gives the music (0x1412F1CC0). In a league it may be a cup that the club plays in.
  std::optional<int> next_competition() const {
    const auto ahead = cup() ? std::vector<ml::view::MatchView>{} : ml::view::manager_matches(world(), false);
    return ahead.empty() ? std::nullopt : std::optional(int(ahead.front().competition));
  }

  void take(uint8_t entry, uint32_t now) {
    switch (entry) {
      case CareerEntry::to_next_match:
        open_career_match(pages_, s_, contents_, settings_, sides(), [this](const menu::KickOff& at, uint32_t then) { go_on(then, at); }, now);
        return;
      case CareerEntry::participants: open_participants(pages_, sides(), settings_.user, now); return;
      case CareerEntry::next: case CareerEntry::next_season: go_on(now); return;
      case CareerEntry::game_plan: open_game_plan(pages_, s_, contents_, world().manager_club, now); return;
      case CareerEntry::schedule: open_schedule(pages_, s_, contents_); return;
      case CareerEntry::squad_list: open_squad_list(pages_, s_, contents_, now); return;
      case CareerEntry::entered_competitions: open_own_competitions(pages_, s_, contents_, now); return;
      case CareerEntry::player_results: open_player_records(pages_, s_, contents_, world().manager_club); return;
      case CareerEntry::competition_info:
        if (cup() || ml::own_rules(world().mode)) open_competition(pages_, s_, contents_, ml::view::own_competitions(world()).front(), now);
        else open_competitions(pages_, s_, contents_, now);
        return;
      case CareerEntry::team_information: open_team_information(pages_, s_, contents_, now); return;
      case CareerEntry::club_ranking: open_club_ranking(pages_, s_, contents_); return;
      case CareerEntry::save: open_save_page(pages_, s_, now); return;
      case CareerEntry::auto_save: open_auto_save(pages_, s_, now); return;
      case CareerEntry::general_settings: settings_page(now); return;
      default: break;
    }
    for (const auto& tab : menu_->tabs())
      for (const auto& e : tab.entries) if (e.id == entry) { pages_.missing(pages_.text(e.text)); return; }
  }

  void settings_page(uint32_t now) {
    const Mode& m = world().mode;
    open_mode_settings(pages_, {.people = m.people.size(), .most_people = m.people.size(), .league = !cup(), .injuries = m.injuries, .fatigue = m.fatigue, .general = ml::general_settings(world())},
                       {.changed = [this](const ModeSettings& changed) { ml::change_settings(s_.career.world, changed.general), s_.unsaved = true; }, .begins = nullptr}, now);
    if (cup()) pages_.play(s_.music_of(today_));   // 0x140AACCB0: not in a league
  }

  menu::SideChoice& sides() {
    const ml::Match& m = *ml::match_of_today(world());
    if (const match::MatchId id{m.record, m.date}; !sides_ || sides_->first != id) {
      // shortcut: two people whose teams meet share the one controller that is read, on the side of the home team (register UI-L2).
      const Mode& mode = world().mode;
      const auto person = [&](uint32_t team) { return size_t(std::find(mode.people.begin(), mode.people.end(), team) - mode.people.begin()); };
      const bool at_home = person(m.home) < mode.people.size();
      const size_t who = person(at_home ? m.home : m.away);
      sides_.emplace(id, menu::SideChoice(who < mode.presets.size() ? mode.presets[who] : settings_.user.values.preset, at_home ? menu::SideChoice::Place::home : menu::SideChoice::Place::away));
    }
    return sides_->second;
  }

  void go_on(uint32_t now, std::optional<menu::KickOff> kick_off = std::nullopt) {
    music.reset();   // what the pages in between ask for goes on until the menu stands again
    const auto stands = [this](uint32_t) { this->stands(); };
    std::optional<ml::view::SeasonTurn> turn;
    std::optional<ml::view::TableView> last;   // of several people's league (0x1412FC6B0)
    const int league = competition();
    if (season_ends()) {
      turn = ml::view::season_turn(world(), s_.tables.competitions, world().manager_club);
      if (world().mode.people.size() > 1) last = ml::view::table_view(world(), league);
    }
    const ml::Match* const first = ml::match_of_today(world());
    const int reg = first ? first->reg : 0;
    const uint32_t day = world().date;
    WentOn went = platform::go_on(s_, contents_, kick_off, [this](const ml::RunObserver& observe) { return ml::competition_next(s_.career, s_.tables, kFar, observe); });
    today_ = !cup() && went.drawn ? int(went.drawn->competition) : next_competition().value_or(today_);
    const auto draw = [this, stands, drawn = cup() && world().date != day ? ml::view::drawn_today(world()) : went.drawn](uint32_t then) {
      if (drawn) open_draw(pages_, s_, contents_, *drawn, stands);
      else stands(then);
    };
    s_.unsaved = true;
    if (s_.save_itself()) pages_.writes(now, now + kWrites);
    build(now);
    if (turn) {
      const auto on = [this, turn, stands](uint32_t then) { open_season_turn(pages_, s_, contents_, *turn, stands, then); };
      if (last && !last->rows.empty()) open_last_table(pages_, s_, contents_, *last, league, on);
      else on(now);
      return;
    }
    const auto its_round = [this, draw, stands, round = went.round, goes_on = world().date == day && ml::person_plays_on(world(), reg, day)](uint32_t then) {
      if (goes_on) { stands(then); return; }   // results and table come after the last person's match of the day
      if (!round || !round->over) { draw(then); return; }
      const bool table = !round->table.rows.empty() || !round->groups.groups.empty();
      open_round(pages_, s_, contents_, *round, [this, draw, table, competition = round->competition](uint32_t after) { if (table) draw(after); else tree(competition, draw, after); }, then);
    };
    if (!went.played.setup) { its_round(now); return; }
    const size_t here = pages_.depth();
    open_full_time(pages_, s_, std::move(went.played), {.leave = [this, here, its_round](uint32_t then) { pages_.close_to(here, then); its_round(then); }}, now);
  }
  // After a knockout match, how the cup stands now; a cup that is not shown as a tree yet has no such page.
  void tree(int competition, const std::function<void(uint32_t)>& done, uint32_t now) {
    const ml::view::ListedCompetition c{competition, false};
    if (!open_knockout(pages_, s_, contents_, c, contents_.competitions({c}).front(), done)) done(now);
  }

  Pages& pages_;
  CareerSession& s_;
  SettingsMenu settings_;
  CareerScreens contents_;
  int today_ = 0;                                                      // next_competition(), kept while there is none
  std::optional<std::pair<match::MatchId, menu::SideChoice>> sides_;   // of the match of that day
  std::optional<menu::CareerMenu> menu_;
  std::optional<screens::ModeMenuView> view_;
};

}  // namespace

void open_competition_mode(Pages& pages, CareerSession& session, SettingsMenu settings, uint32_t now) {
  const auto page = std::make_shared<ModePage>(pages, session, std::move(settings), now);
  pages.open(page);
  page->stands();
}

}  // namespace pes::platform
