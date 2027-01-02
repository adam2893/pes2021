#include "career_pages.h"

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <utility>

#include "award_pages.h"
#include "calendar_page.h"
#include "career_match_page.h"
#include "career_screens.h"
#include "club_pages.h"
#include "competition_page.h"
#include "database_pages.h"
#include "deadline_page.h"
#include "game_plan_pages.h"
#include "mail_page.h"
#include "ml/award_view.h"
#include "ml/career_texts.h"
#include "ml/career_view.h"
#include "ml/deadline_day.h"
#include "ml/explained.h"
#include "ml/general_settings.h"
#include "ml/going_on.h"
#include "ml/money_view.h"
#include "match_menu_page.h"
#include "ml/match_weather.h"
#include "ml/national_squads.h"
#include "ml/played_match.h"
#include "ml/scenes.h"
#include "ml/season_run.h"
#include "full_time_page.h"
#include "help_page.h"
#include "letter_page.h"
#include "manager_pages.h"
#include "money_pages.h"
#include "nation_pages.h"
#include "negotiation_pages.h"
#include "round_pages.h"
#include "season_pages.h"
#include "save_pages.h"
#include "schedule_page.h"
#include "settings_page.h"
#include "squad_page.h"
#include "team_info_pages.h"
#include "training_pages.h"

namespace pes::platform {
namespace {

using menu::CareerEntry;
constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;   // 1 January 9999
// Texts of the game.
constexpr uint32_t kReturn = 0x6C0029, kNo = 0x6C0007, kYes = 0x6C0006, kConfirm = 0x6C0023, kSkipMatch = 0x1900FC, kLeaveQuestion = 0x12B0082, kAcceptOffers = 0xE301F7;
constexpr uint32_t kImportNeedsServer = 0x104004F, kOk = 0x6C0019;
constexpr uint32_t kSavesItself = 17694839, kSavesNotItself = 17694840, kDisable = 1900777, kEnable = 1900735, kSaveToEnable = 16187522;
constexpr uint32_t kEndDay = 0x1110122, kTransfersLeft = 0x11602A1, kRenewalsLeft = 0x11602A2;

// Nothing but the background, for a window without a page of its own.
class EmptyPage : public Page {
 public:
  void act(const MenuInput&, uint32_t) override {}
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
  Behind behind() const override { return Behind::moving; }
};

// Before the menu comes back after a stop: nothing but the folder, while a career that does so by itself is saved. The original's times, as filmed on
// 1 January 2027 (FINDINGS "a career is saved"); ours is written at once.
class SavesItselfPage : public EmptyPage {
 public:
  SavesItselfPage(Pages& pages, std::function<void(uint32_t)> then) : pages_(pages), then_(std::move(then)) {}
  void act(const MenuInput&, uint32_t now) override {
    if (now < comes_ + kStays) return;
    const auto then = then_;   // closing ends this page
    pages_.close(now);
    then(now);
  }
  void arrives(uint32_t at) override {
    comes_ = at;
    pages_.writes(at, at + kWrites);
  }

 private:
  static constexpr uint32_t kStays = 17, kWrites = 41;
  Pages& pages_;
  std::function<void(uint32_t)> then_;
  uint32_t comes_ = 0;
};

class CareerPage : public Page {
 public:
  CareerPage(Pages& pages, CareerSession& session, SettingsMenu settings, uint32_t now) : pages_(pages), s_(session), settings_(std::move(settings)), contents_(session) {
    // Another language begins the program's menus anew, and the career would be gone with what is not saved.
    settings_.speak = [&pages](const std::string&) { pages.notice("the language is changed from the main menu, not from a career"); };
    build(now);
  }

  void act(const MenuInput& in, uint32_t now) override {
    view_->run_news(now);
    if (in.step && view_->move(*in.step, now)) return;
    if (in.flick && !menu_->entry() && menu_->panel() == menu::CareerMenu::Panel::news && view_->turn_news(in.flick < 0, now)) return;
    if (in.y && !menu_->entry()) { open_mailbox(pages_, s_, contents_, now); return; }
    if (in.help && view_->explains()) { open_help(pages_, menu::kMasterLeagueHelp, now); return; }
    if (in.back && !view_->back(now)) { leave(now); return; }
    if (!in.confirm) return;
    const auto taken = view_->confirm(now);
    if (!taken) return;
    take(*taken, now);
    if (menu_->entry() && !pages_.seen(*this)) view_->back(now);   // who comes back from a page finds the list closed, as in the original
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    return view_->draw(now, nullptr, covered);
  }
  std::vector<ui::ButtonHint> hints() const override { return view_->hints(); }
  std::pair<std::vector<ui::ButtonHint>, float> footer(uint32_t now) const override { return view_->footer(now); }
  uint32_t ends_itself(uint32_t now) const override { return view_->list_closed(now) ? view_->kListGone : 0; }
  Behind behind() const override { return Behind::moving; }

  // Shows the scenes of this stop one by one. A plain question in the place of the original's film and conversation (placeholder PH-7).
  void scenes(uint32_t now) {
    const int id = ml::career_scene(s_.career, s_.tables);
    if (id < 0) {
      build(now);
      if (std::exchange(arrived_, false) && s_.save_itself()) pages_.open(std::make_shared<SavesItselfPage>(pages_, [this](uint32_t then) { explain(then); }));
      else explain(now);
      return;
    }
    const ml::World& w = s_.career.world;
    const auto lines = ml::scene_lines(w, s_.tables, id, w.scenes[size_t(id)]);
    const auto said = [&](std::initializer_list<int> which) {
      std::string out;
      for (const int n : which)
        for (const auto& l : lines)
          if (l.line == n)
            if (const std::string t = s_.names.line(w, l.text, s_.manager); !t.empty()) out += (out.empty() ? "" : "\n") + t;
      return out;
    };
    screens::Question q;
    q.text = said({14, 15, 0});
    const bool asks = ml::scene_asks(s_.tables.scenes, id);
    std::vector<std::string> replies, more_replies;
    if (asks) for (int a = 0; a < 3; ++a) { q.answers.push_back({said({2 + 2 * a})}); replies.push_back(said({3 + 2 * a})); }
    else q.answers.push_back({pages_.text(kConfirm)});
    screens::Question more;
    if (ml::scene_asks_again(id)) {
      more.text = said({1});
      for (int a = 0; a < 3; ++a) { more.answers.push_back({said({8 + 2 * a})}); more_replies.push_back(said({9 + 2 * a})); }
    }
    const auto close = [this](std::optional<int> answer, std::optional<int> second) {
      ml::close_scene(s_.career.world, s_.tables, answer, s_.career.rng, second);
      s_.unsaved = true;
    };
    const auto reply = [this](const std::string& words, uint32_t then, auto next) {
      if (words.empty()) next(then);
      else pages_.ask({"", words, {{pages_.text(kConfirm)}}}, [next](size_t, uint32_t after) { next(after); }, 0, then);
    };
    pages_.ask(std::move(q), [=, this](size_t answer, uint32_t then) {
      if (!asks) { close({}, {}); return scenes(then); }
      if (more.answers.empty()) { close(int(answer), {}); return reply(replies[answer], then, [this](uint32_t after) { scenes(after); }); }
      reply(replies[answer], then, [=, this](uint32_t after) {
        pages_.ask(more, [=, this](size_t second, uint32_t last) {
          close(int(answer), int(second));
          reply(more_replies[second], last, [this](uint32_t end) { scenes(end); });
        }, std::nullopt, after);
      });
    }, asks ? std::nullopt : std::optional<size_t>(0), now);
  }

  // What the career's menu has to explain, one letter after the other.
  void explain(uint32_t now) {
    if (const auto what = ml::menu_explanation(s_.career.world)) explain_once(pages_, s_, *what, now, [this](uint32_t then) { explain(then); });
  }

 private:
  void build(uint32_t now) {
    menu_.emplace(contents_.day(), [this](uint8_t entry) { return available(entry); }, [this](uint8_t entry) { return is_new(entry); });
    view_.emplace(pages_.lib(), *menu_, contents_.menu(), now);
  }

  // 0x140F10980.
  bool is_new(uint8_t entry) const {
    const ml::view::Unseen u = ml::view::unseen(s_.career.world);
    switch (entry) {
      case CareerEntry::next: return u.first_day;
      case CareerEntry::messages: return u.messages;
      case CareerEntry::negotiations: case CareerEntry::club_team: return u.negotiations();
      case CareerEntry::management_career: return u.titles || u.favourites || u.offers;
      default: return false;
    }
  }

  // The original's conditions (0x140F0F9C0): `employed` he has a club that has not dismissed him.
  bool available(uint8_t entry) const {
    const ml::World& w = s_.career.world;
    const bool employed = w.manager_club != ml::view::kNoTeam && !w.job.dismissed, nation = employed && w.national_job != ml::view::kNoTeam;
    const auto any = [this](std::initializer_list<uint8_t> entries) { return std::any_of(entries.begin(), entries.end(), [this](uint8_t e) { return available(e); }); };
    switch (entry) {
      case CareerEntry::negotiations: case CareerEntry::game_plan: case CareerEntry::club_plan: case CareerEntry::training: case CareerEntry::skill_training: case CareerEntry::youth_training:
      case CareerEntry::squad_list: case CareerEntry::schedule: case CareerEntry::player_status: case CareerEntry::team_roles: case CareerEntry::club_performance: case CareerEntry::auto_save:
      case CareerEntry::account: case CareerEntry::budget_settings: return employed;
      case CareerEntry::shirt_numbers: {
        const ml::view::CalendarView c = ml::view::calendar_view(w);
        return employed && (c.transfer_window || c.window_ends);
      }
      case CareerEntry::messages: return !w.mailbox.empty();
      case CareerEntry::transfer_news: return true;
      case CareerEntry::nation_plan: case CareerEntry::nation_shirts: return nation;
      case CareerEntry::nation_selection: return nation && ml::may_choose_national_squad(w);
      case CareerEntry::nation_schedule: return nation && !ml::view::national_schedule(w, s_.tables.competitions).empty();
      case CareerEntry::national_teams: return any({CareerEntry::nation_plan, CareerEntry::nation_selection, CareerEntry::nation_shirts, CareerEntry::nation_schedule});
      case CareerEntry::club_team: return any({CareerEntry::club_plan, CareerEntry::negotiations, CareerEntry::training, CareerEntry::skill_training, CareerEntry::youth_training, CareerEntry::shirt_numbers});
      case CareerEntry::budget_report: return w.user_team() && ml::view::budget_report_available(w);
      case CareerEntry::individual_titles: return ml::view::any_award_shown(w);
      default: return true;
    }
  }

  void take(const menu::CareerMenu::Taken& t, uint32_t now) {
    depth_ = pages_.depth();
    if (t.panel) {
      const auto league = ml::view::manager_view(s_.career.world).league;
      if (t.panel != menu::CareerMenu::Panel::ranking || !league || !open_table(pages_, s_, contents_, *league)) pages_.missing("this page");
      return;
    }
    switch (t.entry) {
      case CareerEntry::next: case CareerEntry::next_season:
        ask_first(ml::GoingOn::day, [this](uint32_t then) { if (s_.career.world.deadline_hours) end_deadline_day(then); else go_on(then); }, now);
        return;
      case CareerEntry::skip_hour:
        ask_first(ml::GoingOn::hour, [this](uint32_t then) { if (s_.career.world.deadline_hours > 1) hour_passes(then); else end_deadline_day(then); }, now);
        return;
      case CareerEntry::skip_match:
        if (ml::was_explained(s_.career.world, ml::Explained::skip_match)) { skip_match(now); return; }
        ml::set_explained(s_.career.world, ml::Explained::skip_match);
        s_.unsaved = true;
        pages_.ask({"", pages_.text(ml::explanation_text(ml::Explained::skip_match)), {{pages_.text(kReturn)}, {pages_.text(kSkipMatch)}}}, [this](size_t answer, uint32_t then) { if (answer == 1) skip_match(then); }, 0, now);
        return;
      case CareerEntry::to_next_match: case CareerEntry::coach_match:
        ask_first(ml::GoingOn::match, [this, coach = t.entry == CareerEntry::coach_match](uint32_t then) { before_match(coach, then); }, now);
        return;
      case CareerEntry::participants: open_participants(pages_, sides(), settings_.user, now); return;
      case CareerEntry::messages: open_mailbox(pages_, s_, contents_, now); return;
      case CareerEntry::negotiations: open_negotiations(pages_, s_, contents_, [this, here = pages_.depth()](uint32_t then) { pages_.close_to(here, then); go_on(then); }, now); return;
      case CareerEntry::schedule: open_schedule(pages_, s_, contents_); return;
      case CareerEntry::game_plan: case CareerEntry::club_plan: open_game_plan(pages_, s_, contents_, s_.career.world.manager_club, now); return;
      case CareerEntry::nation_plan: open_game_plan(pages_, s_, contents_, s_.career.world.national_job, now); return;
      case CareerEntry::squad_list: open_squad_list(pages_, s_, contents_, now); return;
      case CareerEntry::training: open_training_list(pages_, s_, contents_, false, now); explain_page(ml::Explained::training, now); return;
      case CareerEntry::youth_training: open_training_list(pages_, s_, contents_, true, now); return;
      case CareerEntry::skill_training: open_skill_training(pages_, s_, contents_, now); explain_page(ml::Explained::skill_training, now); return;
      case CareerEntry::player_status: open_player_status(pages_, s_, contents_); explain_page(ml::Explained::player_status, now); return;
      case CareerEntry::team_roles: open_team_roles(pages_, s_, now); explain_page(ml::Explained::team_roles, now); return;
      case CareerEntry::club_performance: open_club_performance(pages_, s_, contents_, now); return;
      case CareerEntry::shirt_numbers: open_shirt_numbers(pages_, s_, contents_, s_.career.world.manager_club, now); return;
      case CareerEntry::nation_shirts: open_shirt_numbers(pages_, s_, contents_, s_.career.world.national_job, now); return;
      case CareerEntry::account: open_account(pages_, s_, now); return;
      case CareerEntry::budget_report: open_budget_report(pages_, s_); return;
      case CareerEntry::budget_settings: open_budget_settings(pages_, s_, now); return;
      case CareerEntry::management_career: open_management(pages_, s_, contents_, now); return;
      case CareerEntry::favourite_players: open_favourites_list(pages_, s_, contents_, now); explain_page(ml::Explained::favourites, now); return;
      case CareerEntry::competition_info: open_competitions(pages_, s_, contents_, now); return;
      case CareerEntry::team_information: open_team_information(pages_, s_, contents_, now); return;
      case CareerEntry::club_ranking: open_club_ranking(pages_, s_, contents_); return;
      case CareerEntry::nation_ranking: open_nation_ranking(pages_, s_, contents_); return;
      case CareerEntry::individual_titles: open_award_list(pages_, s_, contents_, now); return;
      case CareerEntry::transfer_news: open_transfer_news(pages_, s_); return;
      case CareerEntry::general_settings:
        open_general_settings(pages_, ml::general_settings(s_.career.world), {[this](const ml::GeneralSettings& changed) {
          ml::change_settings(s_.career.world, changed);
          s_.unsaved = true;
        }, nullptr}, now);
        return;
      case CareerEntry::import_player:   // what the original says without its server
        pages_.open(std::make_shared<EmptyPage>());
        pages_.ask({"", pages_.text(kImportNeedsServer), {{pages_.text(kOk)}}}, [this](size_t, uint32_t then) { pages_.close_to(depth_, then); }, std::nullopt, now);
        return;
      case CareerEntry::save: open_save_page(pages_, s_, now); return;
      case CareerEntry::auto_save: ask_auto_save(now); return;
      case CareerEntry::save_team: open_team_save_page(pages_, s_, now); return;
      case CareerEntry::national_teams: open_national_teams(pages_, [this](uint8_t e) { return available(e); }, [this](uint8_t e) { return is_new(e); }, [this](uint8_t e, uint32_t then) { take({.entry = e}, then); }, now); return;
      case CareerEntry::club_team: open_club_team(pages_, [this](uint8_t e) { return available(e); }, [this](uint8_t e) { return is_new(e); }, [this](uint8_t e, uint32_t then) { take({.entry = e}, then); }, now); return;
      case CareerEntry::nation_players: open_nation_list(pages_, s_, contents_, now); return;
      case CareerEntry::nation_selection: open_nation_selection(pages_, s_, contents_, now); return;
      case CareerEntry::nation_schedule: open_national_schedule(pages_, s_, contents_); return;
      default: break;
    }
    for (const auto& tab : menu_->tabs())
      for (const auto& e : tab.entries) if (e.id == t.entry) { pages_.missing(pages_.text(e.text)); return; }
  }

  // Who plays today: the manager by himself, until "Participant Settings" says something else.
  menu::SideChoice& sides() {
    const ml::Match& m = *ml::match_of_today(s_.career.world);
    if (const match::MatchId id{m.record, m.date}; !sides_ || sides_->first != id) {
      const ml::Team* away = s_.career.world.team_of(m.away);
      sides_.emplace(id, menu::SideChoice(settings_.user.values.preset, away && away->user ? menu::SideChoice::Place::away : menu::SideChoice::Place::home));
    }
    return sides_->second;
  }

  void before_match(bool coach, uint32_t now) {
    menu::SideChoice who = sides();
    if (coach && !who.pad(0).coach) who.coach(0);
    open_career_match(pages_, s_, contents_, settings_, who, [this](const menu::KickOff& at, uint32_t then) { go_on(then, at); }, now);
  }

  void skip_match(uint32_t now) { ask_first(ml::GoingOn::match, [this](uint32_t then) { go_on(then); }, now); }

  // What the original asks before time goes on, one question after the other; `then` once nothing is left to ask.
  void ask_first(ml::GoingOn how, std::function<void(uint32_t)> then, uint32_t now) {
    using Kind = ml::GoingOnQuestion::Kind;
    const auto q = ml::before_going_on(s_.career.world, s_.tables, how);
    if (!q) { then(now); return; }
    const std::string text = s_.names.line(s_.career.world, q->text, s_.manager);
    switch (q->kind) {
      case Kind::sales:
        pages_.ask({"", text, {{pages_.text(kReturn)}, {pages_.text(kAcceptOffers)}}}, [this, how, then](size_t answer, uint32_t after) {
          if (answer != 1) return;
          ml::accept_forced_sales(s_.career.world, s_.tables, s_.career.rng);
          s_.unsaved = true;
          ask_first(how, then, after);
        }, 0, now);
        return;
      case Kind::choose_club: pages_.ask({"", text, {{pages_.text(kConfirm)}}}, [](size_t, uint32_t) {}, 0, now); return;
      case Kind::confirm: pages_.ask({"", text, {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t after) { if (answer == 1) go_on(after); }, 0, now); return;
    }
  }

  // The staff's words at the first visit of the page just opened; none when it did not open.
  void explain_page(ml::Explained what, uint32_t now) { if (pages_.depth() > depth_) explain_once(pages_, s_, what, now); }

  void end_deadline_day(uint32_t now) {
    const auto left = ml::view::unanswered_talks(s_.career.world);
    const uint32_t text = left == ml::view::Unanswered::transfers ? kTransfersLeft : left == ml::view::Unanswered::renewals ? kRenewalsLeft : kEndDay;
    pages_.ask({"", pages_.text(text), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) { if (answer == 1) go_on(then); }, 0, now);
  }

  void hour_passes(uint32_t now) {
    const auto left = ml::career_command_ran(s_.career, s_.tables, ml::kCmdHourPasses);
    s_.unsaved = true;
    build(now);
    open_hours_left(pages_, s_, left.value_or(0), [](uint32_t) {}, now);
  }

  // kick_off: from the menu before his match, which is then shown; without it the match is skipped.
  void go_on(uint32_t now, std::optional<menu::KickOff> kick_off = std::nullopt) {
    // The round of his match is looked at as the day's step ends: the same call may go on into the next season, where its matches are gone.
    const auto match = ml::view::calendar_view(s_.career.world).match;
    std::optional<ml::view::RoundView> round;
    std::optional<ml::view::SeasonTurn> turn;
    int eleven = -1;
    if (contents_.day().kind == menu::CareerDay::Kind::season_end && s_.career.world.manager_club != ml::view::kNoTeam)
      turn = ml::view::season_turn(s_.career.world, s_.tables.competitions, s_.career.world.manager_club);
    const uint32_t from = s_.career.world.date;
    PlayedMatch played;
    const auto usual = s_.career.play_match;
    const auto after = std::shared_ptr<void>(nullptr, [&](void*) { s_.career.play_match = usual; });
    if (kick_off) {
      const ml::Match& m = *ml::match_of_today(s_.career.world);
      played.clubs = {contents_.club(m.home), contents_.club(m.away)};
      ml::keep_own_ground(s_.career.world, m, {uint8_t(kick_off->grass), uint8_t(kick_off->pitch)});
      s_.career.play_match = [&](match::Setup x) {
        if (played.setup) return usual(x);   // a second match of the day has no menu
        settle_into(x, *kick_off);
        played.setup = std::make_shared<const match::Setup>(std::move(x));
        return played.report = usual(*played.setup);
      };
    }
    const ml::RunReport r = ml::career_next(s_.career, s_.tables, kFar, [&](const ml::RunEvent& e, const ml::World& w, const auto&) {
      if (e.stage != ml::RunStage::AfterDay) return;
      if (match && !round) round = ml::view::round_view(w, match->match);
      if (e.step_from == from && eleven < 0) eleven = ml::view::season_eleven_due(w, w.manager_club, from);
    });
    if (r.steps) s_.unsaved = true;
    const auto end_season = [this, r, from, turn](uint32_t then) {
      if (!turn) { arrive(r, from, then); return; }
      build(then);
      open_season_turn(pages_, s_, contents_, *turn, [this, r, from](uint32_t after) { arrive(r, from, after); }, then);
    };
    const auto next = [this, eleven, end_season](uint32_t then) {
      if (eleven < 0) { end_season(then); return; }
      build(then);
      announce_season_eleven(pages_, s_, contents_, eleven, end_season);
    };
    const auto its_round = [this, round, next](uint32_t then) {
      if (!round || !round->over) { next(then); return; }
      build(then);
      open_round(pages_, s_, contents_, *round, next, then);
    };
    if (!played.setup) { its_round(now); return; }
    const size_t here = pages_.depth();
    open_full_time(pages_, s_, std::move(played), {.leave = [this, here, its_round](uint32_t then) { pages_.close_to(here, then); its_round(then); }}, now);
  }

  // Common/AutoSave: to switch it on is to save the career, in the place it goes on using.
  void ask_auto_save(uint32_t now) {
    pages_.open(std::make_shared<EmptyPage>());
    const auto back = [this](uint32_t then) { pages_.close_to(depth_, then); };
    if (s_.career.world.auto_save) {
      pages_.ask({"", pages_.text(kSavesItself), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this, back](size_t answer, uint32_t then) {
        if (answer == 1) ml::set_auto_save(s_.career.world, false), s_.unsaved = true;
        back(then);
      }, 0, now);
      return;
    }
    pages_.ask({"", pages_.text(kSavesNotItself), {{pages_.text(kDisable)}, {pages_.text(kEnable)}}}, [this, back](size_t answer, uint32_t then) {
      if (answer != 1) { back(then); return; }
      pages_.ask({"", pages_.text(kSaveToEnable), {{pages_.text(kOk)}}}, [this, back](size_t, uint32_t after) {
        back(after);
        open_save_page(pages_, s_, after, true);
      }, 0, then);
    }, 0, now);
  }

  // `from`: the day of the stop before. A stop on the same day comes without the calendar, and so does the season's first day (0x1412F3230).
  void arrive(const ml::RunReport& r, uint32_t from, uint32_t now) {
    const ml::World& w = s_.career.world;
    arrived_ = true;
    if (w.date == from) { scenes(now); return; }
    build(now);
    if (w.date == w.season_start) { scenes(now); return; }
    open_calendar(pages_, contents_.calendar(from, w.date), [this](uint32_t then) { scenes(then); }, now);
  }

  void leave(uint32_t now) {
    pages_.ask({"", pages_.text(kLeaveQuestion), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) { if (answer == 1) pages_.close(then); }, 0, now);
  }

  Pages& pages_;
  CareerSession& s_;
  SettingsMenu settings_;
  CareerScreens contents_;
  size_t depth_ = 0;   // of this page, when an entry was taken
  std::optional<std::pair<match::MatchId, menu::SideChoice>> sides_;   // of the match of that day
  bool arrived_ = false;   // at a stop whose scenes are not all shown yet
  std::optional<menu::CareerMenu> menu_;
  std::optional<screens::CareerMenuView> view_;
};

}  // namespace

void open_career(Pages& pages, CareerSession& session, SettingsMenu settings, uint32_t now) {
  const auto page = std::make_shared<CareerPage>(pages, session, std::move(settings), now);
  pages.open(page);
  page->scenes(now);
}

}  // namespace pes::platform
