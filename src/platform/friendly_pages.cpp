#include "friendly_pages.h"

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "career_screens.h"
#include "full_time_page.h"
#include "loading_page.h"
#include "match/stand_in.h"
#include "match_menu_page.h"
#include "menu/side_choice.h"
#include "ml/career_view.h"
#include "ml/match_exchange.h"
#include "ml/random_selection.h"
#include "ml/save_slots.h"
#include "ml/stored_team.h"
#include "option_pages.h"
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "profile.h"
#include "random_selection_pages.h"
#include "save_pages.h"
#include "side_choice_page.h"
#include "team/condition.h"
#include "ui/shared_parts.h"
#include "wheel_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using menu::SideChoice;
using screens::TeamPairView;

// texts of the game
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kNo = 0x6C0007, kYes = 0x6C0006, kSides[] = {6946829, 6946830}, kRandom = 131252, 
                   kLiveUpdate = 7078246, kLiveUpdateOnly = 60948601, kAskLiveUpdate = 34537659, kNoService = 34078725, kNoLiveUpdate = 16318531, kLeaveMenu = 13238447, kLeaveDrawn = 13172791, kBaseTeams = 13172767, kSelectBase = 65594, kOk = 7077913;
constexpr uint32_t kLoadTeam[] = {16515144, 16515145}, kTooFewPlayers = 33488968, kUnknownTeam = 64880904, kStrangers = 36045477;
constexpr int kEuropeanNations = 33;                  // the competition of its match (0x1412EAA00) and its picture
constexpr uint16_t kUsualBall = 22;                   // "MOMENTO", when nothing is remembered: the first with the condition 26 of BallCondition.bin

// What the pages have settled so far. They share it.
struct Friendly {
  Friendly(Pages& p, CareerSession& s, LocalMatch m, bool& a)
      : pages(p), session(s), contents(s), match(std::move(m)), asked(a), sides(match.settings.user.values.preset), memory(read_profile(s.files).matches),
        grounds(friendly_grounds(s.vfs, match.european())), balls(friendly_balls(s.vfs, match.european())), strips(team_strips(s.vfs)) {}

  Pages& pages;
  CareerSession& session;
  CareerScreens contents;
  LocalMatch match;
  bool& asked;
  SideChoice sides;
  menu::MatchMemory memory;
  std::vector<menu::Ground> grounds;
  std::vector<menu::Ball> balls;
  std::map<uint32_t, std::vector<menu::Strip>> strips;   // by the team's number in the files
  std::array<uint32_t, 2> teams{};                   // home, away
  const size_t own_teams = session.career.world.teams.size(), own_players = session.career.world.players.size();   // of the game; what follows them is drawn or from a file
  size_t choice_depth = 0;                           // the pages up to the one the teams are chosen on
  RandomCategories categories;                       // of a Random Selection Match

  const ml::World& world() const { return session.career.world; }
  menu::SystemSettings& settings() const { return match.settings.user.values; }
  uint32_t below(uint32_t n) { return std::uniform_int_distribution<uint32_t>(0, n - 1)(session.lots); }
  void only_own() {
    ml::World& w = session.career.world;
    w.teams.erase(w.teams.begin() + ptrdiff_t(own_teams), w.teams.end());
    w.players.erase(w.players.begin() + ptrdiff_t(own_players), w.players.end());
    w.dev.resize(own_players);
  }
  size_t main_side() const { return sides.pad(0).place == SideChoice::Place::away; }
  void remember() const {
    Profile p = read_profile(session.files);
    p.matches = memory;
    write_profile(session.files, p);
  }
  uint16_t home_ground() const { return uint16_t(view::team_view(world(), teams[0]).stadium); }
};
using Shared = std::shared_ptr<Friendly>;

// ---- the menu before the match

class FriendlyMatchPage : public MatchMenuPage {
 public:
  FriendlyMatchPage(Shared f, uint32_t now) : MatchMenuPage(f->pages, f->session, f->contents, f->match.settings, match(*f), now), f_(std::move(f)) {}

 private:
  static Match match(const Friendly& f) {
    const ml::World& w = f.world();
    Match m{.teams = f.teams, .own = f.main_side(), .place = menu::MatchPlace(f.grounds, f.home_ground(), f.memory), .rules = menu::MatchRules(f.balls, kUsualBall, f.memory),
            .question = f.match.random() ? kLeaveDrawn : kLeaveMenu};
    std::array<std::optional<int>, 2> league;
    for (size_t k = 0; k < 2; ++k) {
      if (const auto strips = f.strips.find(view::team_id(f.teams[k])); strips != f.strips.end()) m.strips[k] = strips->second;
      for (size_t i = 0; i < SideChoice::kPads; ++i)
        if (const auto& p = f.sides.pad(i); p.connected && p.coach && size_t(p.place == SideChoice::Place::away) == k) m.coached[k] = true;
      for (const view::ClubGroup& g : view::match_groups(w, f.session.tables))
        if (g.league && std::count(g.clubs.begin(), g.clubs.end(), view::team_view(w, f.teams[k]).team)) league[k] = g.regulation;
    }
    // As seen: the league's badge between two clubs of the same one. What chooses it is not read.
    if (f.match.european()) m.competition = kEuropeanNations;
    else if (!f.match.random() && league[0] && league[0] == league[1]) m.competition = f.session.names.competition_picture(*league[0]);
    return m;
  }

  void leaves(uint32_t now) override {   // to the choice of the teams
    const Shared keep = f_;
    keep->pages.close_to(keep->choice_depth, now);
  }
  void play(uint32_t now) override { start(false, now); }
  void start(bool again, uint32_t now) {
    const menu::RuleSettings rules = match_.rules->settings();
    const menu::PlaceSettings place = match_.place.settings();
    const menu::KickOff kick_off = menu::settle(place, match_.rules->ball_id(), f_->grounds, f_->balls, f_->home_ground(), [f = f_](uint32_t n) { return f->below(n); });
    f_->memory.played(rules, place, match_.rules->ball_id());
    f_->remember();

    match::Setup setup = ml::friendly_setup(f_->world(), session_.tables.development, f_->teams[0], f_->teams[1], uint64_t(session_.lots()) << 32 | session_.lots());
    setup.rules = {.extra_time = rules.extra_time, .penalties = rules.penalties};
    settle_into(setup, kick_off);
    setup.length = rules.minutes;
    setup.level = rules.level;
    setup.substitutions = rules.substitutions;
    for (size_t k = 0; k < 2; ++k) conditions(setup.sides[k], rules.condition[k]);
    const size_t depth = pages_.depth();
    open_loading(pages_, session_, again, [this, depth, setup = std::make_shared<const match::Setup>(std::move(setup))](uint32_t then) {
      pages_.close_to(depth, then);
      full_time(setup, then);
    }, now);
  }
  void full_time(std::shared_ptr<const match::Setup> setup, uint32_t now) {
    const size_t depth = pages_.depth();
    const match::Report report = match::stand_in_match(*setup, session_.tables.development.rating);
    open_full_time(pages_, session_, {.setup = std::move(setup), .report = report, .clubs = {contents_.club(f_->teams[0]), contents_.club(f_->teams[1])}},
                   {.rematch = [this, depth](uint32_t then) { pages_.close_to(depth, then); start(true, then); },
                    .teams = [this](uint32_t then) { leave(then); },
                    .leave = f_->match.leave,
                    .plan = [this](uint32_t then) { open_plan(then); }, .teams_text = f_->match.random() ? kSelectBase : 0}, now);
  }
  // 5, "Random": every player has one drawn for him, as is read; how is not (UI-M10). Here it is the draw of a career's match days.
  void conditions(match::SetupSide& side, uint8_t chosen) {
    std::vector<team::ConditionInput> squad;
    for (const match::SetupPlayer& p : side.squad) squad.push_back({p.fitness, ml::view::player_view(f_->world(), f_->session.tables.development, p.player).field(ml::view::Field::Conditioning)});
    competition::Xorshift128 chance;
    for (uint32_t& word : chance.s) word = uint32_t(f_->session.lots()) | 1;
    const std::vector<int> drawn = team::update_team_condition(squad, chance);
    for (size_t i = 0; i < side.squad.size(); ++i) side.squad[i].form = chosen < 5 ? chosen : drawn[i];
  }

  Shared f_;
};

// ---- the teams

// What lies below a question that has no page of its own: the background alone.
class NothingPage : public Page {
 public:
  void act(const MenuInput&, uint32_t) override {}
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
  Behind behind() const override { return Behind::moving; }
};

class TeamChoicePage : public Page {
 public:
  TeamChoicePage(Shared f, uint32_t now) : f_(std::move(f)), groups_(team_groups(f_->pages, f_->session, ClubWheel{.nations = true, .match = true, .classics = plain(), .stored = plain()})), view_(f_->pages.lib()) {
    for (const auto side : {TeamPairView::home, TeamPairView::away}) {
      columns_[side].seen.resize(groups_.groups.size());
      stand_at(side, f_->memory.teams[side]);
      if (f_->match.european()) teams(side, europe(), now);
      else leagues(side, now);
    }
    view_.active(at_, now);
  }

  void act(const MenuInput& in, uint32_t now) override {
    Column& c = columns_[at_];
    if (in.step) {
      view_.move(at_, *in.step);
      if (c.group) c.seen[*c.group] = view_.wheel(at_).focus();
      return;
    }
    if (in.back) {
      if (c.group && !f_->match.european()) { c.group.reset(); leagues(at_, now); }
      else if (at_ == TeamPairView::home) { f_->pages.close(now); return; }
      else { at_ = TeamPairView::home; view_.ready(at_, false, now); }
      view_.active(at_, now);
    } else if (in.stick_pressed) {
      f_->pages.missing(f_->pages.text(kLiveUpdate));
    } else if (in.y) {
      random(now);
    } else if (in.confirm && !c.group) {
      c.place = view_.wheel(at_).focus();
      c.stored = groups_.groups[c.place].clubs.empty();
      if (c.stored) { taken(now); return; }
      teams(at_, c.place, now);
      view_.active(at_, now);
    } else if (in.confirm) {
      c.team = view_.wheel(at_).focus();
      c.stored = false;
      taken(now);
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  Behind behind() const override { return Behind::moving; }
  std::vector<ui::ButtonHint> hints() const override {
    const auto text = [this](uint32_t n) { return f_->pages.text(n); };
    return {{ui::kConfirmButton, text(kConfirm)}, {ui::kReturnButton, text(kReturn)}, {ui::kYButton, text(kRandom)}, {ui::kRightStickPressed, text(f_->match.random() ? kLiveUpdateOnly : kLiveUpdate)}};
  }

 private:
  // The group whose teams stand there; where the focus was among the groups, and within each; `stored`: the team comes from a file.
  struct Column { std::optional<size_t> group; size_t place = 0, team = 0; std::vector<size_t> seen; bool stored = false; };

  bool plain() const { return !f_->match.random() && !f_->match.european(); }
  // The team of the side that is operated is chosen; after the away one's it goes on. A file's team leaves what was remembered of its side.
  void taken(uint32_t now) {
    if (at_ == TeamPairView::home) {
      view_.ready(at_, true, now);
      at_ = TeamPairView::away;
      view_.active(at_, now);
      return;
    }
    f_->only_own();
    for (size_t k = 0; k < 2; ++k) {   // both: two drawn squads may have stood there
      if (columns_[k].stored) continue;
      f_->teams[k] = groups_.groups[*columns_[k].group].clubs[columns_[k].team];
      f_->memory.teams[k] = view::team_id(f_->teams[k]);
    }
    f_->remember();
    f_->choice_depth = f_->pages.depth();
    if (f_->match.random()) draw_squads(now);
    else load_stored(0, now);
  }
  // The teams from files one after the other, then the menu before the match.
  void load_stored(size_t side, uint32_t now) {
    while (side < 2 && !columns_[side].stored) ++side;
    if (side == 2) { f_->pages.open(std::make_shared<FriendlyMatchPage>(f_, now)); return; }
    say(kLoadTeam[side], [this, side](uint32_t then) {
      open_team_load_page(f_->pages, f_->session, [this, side](int slot, uint32_t at) { bring(side, slot, at); }, then);
    }, now);
  }
  void bring(size_t side, int slot, uint32_t now) {
    ml::TeamFiles files(f_->session.files);
    const ml::BroughtTeam b = ml::bring_team(f_->session.career.world, ml::load_slot(files, slot).world);
    if (b.refused != ml::BroughtTeam::Refused::no) { say(b.refused == ml::BroughtTeam::Refused::too_few ? kTooFewPlayers : kUnknownTeam, [](uint32_t) {}, now); return; }
    f_->teams[side] = b.team;
    if (b.strangers) say(kStrangers, [this, side](uint32_t then) { load_stored(side + 1, then); }, now);
    else load_stored(side + 1, now);
  }
  void say(uint32_t text, std::function<void(uint32_t)> then, uint32_t now) {   // over the background alone
    f_->pages.open(std::make_shared<NothingPage>());
    f_->pages.ask({"", f_->pages.text(text), {{f_->pages.text(kOk)}}}, [f = f_, then = std::move(then)](size_t, uint32_t at) {
      f->pages.close_to(f->choice_depth, at);
      then(at);
    }, {}, now);
  }

  size_t europe() const { return groups_.groups.size() - view::kWorldParts; }   // the first of the parts of the world; without classic teams, as the European match has it
  void leagues(TeamPairView::Side side, uint32_t now) { view_.fill(side, f_->pages.text(kSides[side]), "", groups_.cards, columns_[side].place, now); }
  void stand_at(TeamPairView::Side side, uint32_t id) {   // at the first group that has this team; else at the first one
    for (size_t g = f_->match.european() ? europe() : 0; id && g < groups_.groups.size(); ++g) {
      const auto& clubs = groups_.groups[g].clubs;
      const auto it = std::find_if(clubs.begin(), clubs.end(), [&](uint32_t t) { return view::team_id(t) == id; });
      if (it == clubs.end()) continue;
      columns_[side].place = g;
      columns_[side].seen[g] = size_t(it - clubs.begin());
      return;
    }
  }
  void teams(TeamPairView::Side side, size_t group, uint32_t now) {
    std::vector<screens::TeamWheel::Card> cards;
    for (const uint32_t team : groups_.groups[group].clubs) {
      cards.push_back(team_card(f_->session, f_->contents, team));
      if (f_->match.random()) cards.back().strength.reset();
    }
    view_.fill(side, f_->pages.text(kSides[side]), groups_.cards[group].name, std::move(cards), columns_[side].seen[group], now);
    columns_[side].group = group;
    columns_[side].place = group;
  }
  // The two drawn squads play as teams of their own at the end of the list, with the number and so the name, the emblem and the strips of the base teams.
  void draw_squads(uint32_t now) {
    const std::array<uint32_t, 2> bases = f_->teams;
    const auto ready = [f = f_, bases](const std::array<ml::Squad, 2>& squads, uint32_t then) {
      ml::World& w = f->session.career.world;
      for (size_t k = 0; k < 2; ++k) {
        ml::Team drawn = ml::with_squad(w, f->session.tables.development, *w.team_of(bases[k]), squads[k]);
        drawn.handle = f->teams[k] = view::team_id(bases[k]) << 14 | uint32_t(w.teams.size());
        w.teams.push_back(std::move(drawn));
      }
      f->pages.open(std::make_shared<FriendlyMatchPage>(f, then));
    };
    const ml::Chance chance{[f = f_](uint32_t n) { return f->below(n); }, [f = f_] { return float(f->session.lots() >> 8) / float(1u << 24); }};
    open_random_selection(f_->pages, {f_->session, f_->contents, bases, f_->main_side(), chance, ready, [f = f_](uint32_t then) { f->pages.close_to(f->choice_depth, then); }}, f_->categories, now);
  }
  // 0x140C94860: a group, then a team of it that is not the one with the focus, each time all equally likely.
  void random(uint32_t now) {
    const Column& c = columns_[at_];
    const std::optional<uint32_t> now_on = c.group ? std::optional(groups_.groups[*c.group].clubs[view_.wheel(at_).focus()]) : std::nullopt;
    const size_t group = f_->match.european() ? europe() : f_->below(uint32_t(groups_.groups.size() - plain()));   // not a file's
    std::vector<size_t> others;
    const auto& clubs = groups_.groups[group].clubs;
    for (size_t i = 0; i < clubs.size(); ++i)
      if (clubs[i] != now_on) others.push_back(i);
    if (!others.empty()) columns_[at_].seen[group] = others[f_->below(uint32_t(others.size()))], teams(at_, group, now);
    view_.active(at_, now);
  }

  Shared f_;
  TeamGroups groups_;
  TeamPairView view_;
  std::array<Column, 2> columns_;
  TeamPairView::Side at_ = TeamPairView::home;      // that is operated: first home, whatever side the user has
};

// ---- the sides

constexpr size_t kBack = 2;                          // no answer of the question, but the way back

class FriendlySidesPage : public SideChoicePage {
 public:
  FriendlySidesPage(Shared f, uint32_t now) : SideChoicePage(f->pages, f->sides, f->match.settings.user, now), f_(std::move(f)) {}

 private:
  void returned(uint32_t) override {   // from the teams, everything is chosen anew
    if (!std::exchange(goes_on_, false)) f_->sides = SideChoice(f_->settings().preset);
  }
  void back(uint32_t now) override { f_->pages.stand_before(nullptr), f_->pages.close(now); }
  void next(uint32_t now) override {
    Pages& pages = f_->pages;
    const auto teams = [f = f_](uint32_t then) {
      f->pages.open(std::make_shared<TeamChoicePage>(f, then));
      if (f->match.random()) f->pages.ask({"", f->pages.text(kBaseTeams), {{f->pages.text(kOk)}}}, [](size_t, uint32_t) {}, {}, then);
    };
    if (std::exchange(f_->asked, true)) { teams(now); return; }
    const size_t depth = pages.depth();
    pages.open(std::make_shared<NothingPage>());
    pages.ask({"", ui::pad_text(pages.text(kAskLiveUpdate)), {{pages.text(kNo)}, {pages.text(kYes)}}}, [this, teams, depth](size_t answer, uint32_t then) {
      goes_on_ = answer != kBack;
      const auto on = [this, teams, depth](size_t, uint32_t at) { f_->pages.close_to(depth, at); teams(at); };
      if (answer == kBack) f_->pages.close_to(depth, then);
      else if (!answer) on(0, then);
      else tell(kNoService, [this, on](size_t, uint32_t at) { tell(kNoLiveUpdate, on, at); }, then);   // it needs the game's server; so says the original without one
    }, kBack, now);
  }

  void tell(uint32_t text, std::function<void(size_t, uint32_t)> then, uint32_t now) {
    f_->pages.ask({"", ui::pad_text(f_->pages.text(text)), {{f_->pages.text(kOk)}}}, std::move(then), {}, now);
  }

  Shared f_;
  bool goes_on_ = false;              // the one after the question follows at once
};

}  // namespace

void open_local_match(Pages& pages, CareerSession& session, LocalMatch match, bool& asked, uint32_t now) {
  session.open = session.unsaved = false;
  session.career.world = world_of_matches(session.vfs, session.exe);
  if (match.european()) pages.stand_before(std::make_shared<const ui::Scene>(ui::picture_background(pages.lib(), "systemBgEuroMenu")), true);
  match.leave = [&pages, leave = std::move(match.leave)](uint32_t then) { pages.stand_before(nullptr); leave(then); };
  pages.open(std::make_shared<FriendlySidesPage>(std::make_shared<Friendly>(pages, session, std::move(match), asked), now));
}

}  // namespace pes::platform
