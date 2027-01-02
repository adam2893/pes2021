#include "squad_page.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <utility>

#include "ml/career_view.h"
#include "ml/player_actions.h"
#include "ml/career_texts.h"
#include "ml/manager_history.h"
#include "ml/national_squads.h"
#include "ml/negotiation_view.h"
#include "ml/player_card.h"
#include "ml/training_view.h"
#include "ml/user_offer.h"
#include "negotiation_actions.h"
#include "negotiation_screens.h"
#include "player_screens.h"
#include "screens/competition_pages.h"
#include "sort_page.h"
#include "training_pages.h"

namespace pes::platform {
namespace {

namespace view = ml::view;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kSort = 0x280066, kRoleEffect = 0x1A0266, kOk = 0x6C0019, kNobodyLeft = 34537615;
using view::PlayerListKind;

struct Tick { bool on = false, unavailable = false; };

// What a list of players is there for. `players` makes it again after something has been done about one of them.
struct Use {
  std::function<std::vector<view::PlayerCard>()> players;
  PlayerListKind kind = PlayerListKind::squad;
  std::function<void(uint32_t player, uint32_t now)> taken;   // the choice of a player in place of the menu; the page closes first
  bool exchange = false;                                      // the choice for an offer: nobody (kNoExchange) in the first row, refusals, and the budgets above
  std::function<void(uint32_t now)> day_over;                 // see ActionCalls
  // A list of the club's own business, without the seven lists of values: its title, the word beside a player (none: names only), and what opens in place of the
  // menu; `then` is called after that has changed something.
  uint32_t title = 0;
  std::function<uint32_t(uint32_t player)> value;
  std::function<void(uint32_t player, std::function<void(uint32_t now)> then, uint32_t now)> opens;
  uint32_t head = view::kNoTeam;                              // the team whose head stands over it
  std::function<Tick(uint32_t player)> tick;                  // with boxes for a tick
  const menu::HelpTopic* help = nullptr;                      // what the page explains by itself
  bool closed = false;                                        // another team's: nothing can be done with a player
  bool all_shown = false;                                     // the rows fill the page: no count, nobody to compare with
  std::optional<uint32_t> against;                            // everybody is compared with this one
  bool single = false;                                        // one player by himself: there is nothing to sort or compare either
};

class PlayersPage : public Page {
 public:
  PlayersPage(Pages& pages, CareerSession& session, const CareerScreens& contents, Use use, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), use_(std::move(use)), listed_(use_.players()), players_(listed_), list_(pages.lib(), use_.title ? std::vector{pages.text(use_.title)} : squad_list_titles(session, national()), layout(), now) {
    if (use_.head != view::kNoTeam) head_.emplace(screens::team_header(pages.lib(), view::team_id(use_.head), contents.club(use_.head)));
    if (use_.exchange || use_.kind == PlayerListKind::found || use_.kind == PlayerListKind::listed) budgets_.emplace(budgets(pages.lib(), session, contents));
    compare();
    rows(0, now);
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (list_.move(*in.step, now)) panel(); return; }
    if (in.trigger) { list_.turn(in.trigger); return; }
    if (in.turn) { page_ = (page_ + (in.turn > 0 ? 1 : kPlayerPages - 1)) % kPlayerPages; panel(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.x) { if (!use_.single) sort(now); return; }
    if ((use_.closed || use_.single) && in.confirm) return;
    if (use_.taken && in.confirm) { take(now); return; }
    if (!here()) return;
    if (in.y && page_ == kRolePage) pages_.missing(pages_.text(kRoleEffect));
    if (in.confirm && use_.opens) use_.opens(here()->player.player, [this](uint32_t then) { fresh(then); }, now);
    else if (in.confirm)
      open_list_menu(pages_, s_, contents_, use_.kind, here()->player.player,
                     {[this](uint32_t then) { fresh(then); }, use_.day_over, [this](bool on) {
                        s_.compared = on ? std::optional(here()->player.player) : std::nullopt;
                        compare();
                        panel();
                      }}, now);
  }
  ui::DrawList head(uint32_t now) const override { return head_ ? head_->draw(now) : ui::DrawList{}; }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out;
    const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
    if (budgets_) add(budgets_->draw(now));
    if (left_ == Left::told) return out;
    add(list_.draw(now, nullptr, covered));
    if (panel_) add(panel_->draw(now));
    return out;
  }
  const menu::HelpTopic* help() const override { return use_.help; }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}, {ui::kXButton, pages_.text(kSort)}};
    if (use_.single) out.pop_back();
    if (use_.closed || use_.single) out.erase(out.begin());
    if (here() && page_ == kRolePage) out.push_back({ui::kYButton, pages_.text(kRoleEffect)});
    return out;
  }
  void again(uint32_t now) override {   // the last player has gone from the list: it says so and closes
    if (left_ != Left::none) return;
    left_ = Left::told;
    pages_.ask({"", pages_.text(kNobodyLeft), {{pages_.text(kOk)}}}, [this](size_t, uint32_t then) { pages_.close(then); }, 0, now);
  }
  Behind behind() const override { return head_ ? Behind::moving : Behind::named; }

 private:
  bool national() const { return use_.kind == PlayerListKind::nation; }
  screens::PlayerListView::Layout layout() const {
    using Layout = screens::PlayerListView::Layout;
    return use_.value ? Layout::training : use_.against ? Layout::comparing : use_.taken || use_.single || use_.all_shown ? Layout::plain : Layout::comparing;
  }
  screens::PlayerListView::Row row(const view::PlayerCard& p) const {
    screens::PlayerListView::Row r = squad_row(s_, contents_, p, national());
    if (use_.title) r.values = {{screens::PlayerListView::Value::Kind::middle, use_.value ? pages_.text(use_.value(p.player.player)) : "", {}}};
    if (use_.tick) {
      const Tick t = use_.tick(p.player.player);
      r.ticked = t.on, r.unavailable = t.unavailable;
    }
    return r;
  }
  // The player with the focus; null on the row for nobody.
  const view::PlayerCard* here() const {
    const size_t row = list_.focus(), nobody = use_.exchange ? 1 : 0;
    return row < nobody || row - nobody >= players_.size() ? nullptr : &players_[row - nobody];
  }
  void take(uint32_t now) {   // 0x140C7AFD0, kind 11
    const uint32_t player = here() ? here()->player.player : ml::kNoExchange;
    if (use_.exchange && here())
      if (const ml::ExchangeRefusal no = ml::exchange_refusal(s_.career.world, player); no.why) {
        std::string text;
        for (const uint32_t t : no.texts) text += (text.empty() ? "" : "\n") + pages_.text(t);
        if (text.empty()) pages_.notice(no.why);
        else pages_.ask({"", std::move(text), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
        return;
      }
    const auto taken = std::move(use_.taken);   // the page is gone after the next line
    pages_.close(now);
    taken(player, now);
  }

  // Something was done about the focused player: the focus stays on him or, if he has left the list, on the one in his place.
  void fresh(uint32_t now) {
    const uint32_t player = here()->player.player;
    const size_t place = list_.focus();
    if (budgets_) budgets_.emplace(budgets(pages_.lib(), s_, contents_));
    std::vector<view::PlayerCard> list = use_.players();
    if (list.empty()) { left_ = Left::none; return; }
    players_ = listed_ = std::move(list);
    if (sorted_) sort_players(s_, players_, sorting_);
    compare();
    const auto at = std::find_if(players_.begin(), players_.end(), [&](const view::PlayerCard& p) { return p.player.player == player; });
    rows(at != players_.end() ? size_t(at - players_.begin()) : place, now);
  }
  void rows(size_t focus, uint32_t now) {
    std::vector<screens::PlayerListView::Row> rows;
    if (use_.exchange) rows.emplace_back().nobody = true;
    for (const auto& p : players_) rows.push_back(row(p));
    list_.rows(std::move(rows), now, focus);
    panel();
  }
  void panel() {
    if (!here()) { panel_.reset(); return; }
    PlayerPanel p = player_page(s_, contents_, *here(), page_, other_ ? &*other_ : nullptr);
    // The original's frame stays empty: the career does not keep these values yet (register UI-P16).
    if (std::holds_alternative<screens::PlayerPageMissing>(p.page)) pages_.missing(p.title);
    panel_.emplace(screens::player_panel(pages_.lib(), p.page, std::move(p.title), page_ + 1, kPlayerPages, list_.panel()));
  }

  void sort(uint32_t now) {
    open_sorting(pages_, sorting_, [this](Sorting chosen, uint32_t then) {
      sorting_ = chosen;
      sorted_ = true;
      players_ = listed_;
      sort_players(s_, players_, chosen);
      rows(0, then);
    }, now);
  }
  void compare() {   // with the player the session remembers
    if (layout() != screens::PlayerListView::Layout::comparing) return;
    const auto whom = use_.against ? use_.against : s_.compared;
    other_ = whom ? std::optional(view::player_card(s_.career.world, s_.tables, *whom)) : std::nullopt;
    list_.compare(other_ ? std::optional(squad_row(s_, contents_, *other_, national())) : std::nullopt);
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  Use use_;
  std::vector<view::PlayerCard> listed_, players_;  // in the list's own order, and as it is sorted
  std::optional<view::PlayerCard> other_;           // the one the others are compared with
  Sorting sorting_;
  bool sorted_ = false;
  enum class Left : uint8_t { some, none, told } left_ = Left::some;
  size_t page_ = 0;                                 // of the panel
  std::optional<ui::Scene> head_, budgets_;         // the club's over its own players, the budgets where somebody can be signed
  screens::PlayerListView list_;
  std::optional<ui::Scene> panel_;
};

std::vector<view::PlayerCard> cards_of(const CareerSession& s, const std::vector<uint32_t>& players) {
  std::vector<view::PlayerCard> out;
  for (const uint32_t p : players) out.push_back(view::player_card(s.career.world, s.tables, p));
  return out;
}

std::function<std::vector<view::PlayerCard>()> own_players(const CareerSession& session, uint32_t club) {
  return [&session, club] { return view::squad_cards(session.career.world, session.tables, club); };
}

}  // namespace

void open_squad_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  const uint32_t club = view::manager_view(session.career.world).club;
  if (club == view::kNoTeam) return;
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, Use{.players = own_players(session, club), .head = club}, now));
}

void open_nation_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  const uint32_t nation = session.career.world.national_job;
  if (!session.career.world.team_of(nation)) return;
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, Use{.players = own_players(session, nation), .kind = PlayerListKind::nation, .head = nation}, now));
}

void open_nation_selection(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  constexpr uint32_t kWhom = 17957720;
  const uint32_t nation = session.career.world.national_job;
  if (!ml::may_choose_national_squad(session.career.world)) return;
  Use squad{.players = own_players(session, nation), .kind = PlayerListKind::nation, .head = nation, .all_shown = true};
  squad.opens = [&pages, &session, &contents](uint32_t leaves, std::function<void(uint32_t)> then, uint32_t at) {
    const auto others = [&session] { return cards_of(session, ml::national_candidates(session.career.world)); };
    Use candidates{.players = others, .kind = PlayerListKind::nation, .against = leaves};
    candidates.taken = [&session, leaves, then](uint32_t comes, uint32_t after) {
      if (!ml::change_national_player(session.career.world, session.tables.development.rating, leaves, comes)) return;
      session.unsaved = true;
      then(after);
    };
    if (!candidates.players().empty()) pages.open(std::make_shared<PlayersPage>(pages, session, contents, std::move(candidates), at));
  };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, std::move(squad), now));
  pages.ask({"", pages.text(kWhom), {{pages.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
}

bool open_team_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now) {
  Use use{.players = own_players(session, team), .head = team, .closed = true};
  if (use.players().empty()) return false;
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, std::move(use), now));
  return true;
}

void open_number_player(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t player, uint32_t now) {
  const auto one = [&session, player] { return std::vector{view::player_card(session.career.world, session.tables, player)}; };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, Use{.players = one, .title = 2097165, .head = team, .single = true}, now));
}

void open_exchange_list(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t, uint32_t)> taken, uint32_t now) {
  const uint32_t club = view::manager_view(session.career.world).club;
  if (club == view::kNoTeam) return;
  const auto own = [&session, club] {
    std::vector<view::PlayerCard> all = view::squad_cards(session.career.world, session.tables, club);
    std::erase_if(all, [&](const view::PlayerCard& p) { return ml::on_loan(session.career.world.players[p.player.player]); });   // 0x141520CB0, kind 11
    return all;
  };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, Use{.players = own, .taken = std::move(taken), .exchange = true, .head = club}, now));
}

void open_training_list(Pages& pages, CareerSession& session, const CareerScreens& contents, bool youth, uint32_t now) {
  const uint32_t club = view::manager_view(session.career.world).club;
  if (club == view::kNoTeam) return;
  constexpr uint32_t kTitle = 1441797;
  Use use{.players = own_players(session, club), .title = kTitle, .head = youth ? view::kNoTeam : club, .help = &menu::page_help::kTraining};
  if (youth) use.players = [&session] { return cards_of(session, view::youth_players(session.career.world)); };
  if (use.players().empty()) return;
  use.value = [&session](uint32_t player) {
    const auto training = view::training_of(session.career.world, player);
    return training ? ml::training_kind_text(training->kind) : 0;
  };
  use.opens = [&pages, &session, &contents, youth](uint32_t player, std::function<void(uint32_t)> then, uint32_t at) { open_training(pages, session, contents, player, youth, std::move(then), at); };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, std::move(use), now));
}

void open_favourites_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  const uint32_t club = view::manager_view(session.career.world).club;
  if (club == view::kNoTeam) return;
  constexpr uint32_t kDelete = 17694874, kProceed = 7077914, kNo = 0x6C0007, kYes = 0x6C0006;
  Use use{.players = own_players(session, club), .head = club};
  use.tick = [&w = session.career.world](uint32_t player) {
    const bool on = ml::favourite_ticked(w, player);
    return Tick{on, !on && ml::favourites_ticked(w) >= ml::kMostFavourites};
  };
  use.opens = [&pages, &session](uint32_t player, std::function<void(uint32_t)> then, uint32_t at) {   // 0x140AC7170
    ml::World& w = session.career.world;
    if (!ml::favourite_registered(w, player)) {
      if (ml::tick_favourite(w, player)) session.unsaved = true, then(at);
      return;
    }
    const std::string text = session.names.text(kDelete, {session.names.listed_player(w, player)}) + "\n" + pages.text(kProceed);
    pages.ask({"", text, {{pages.text(kNo)}, {pages.text(kYes)}}}, [&session, player, then](size_t answer, uint32_t after) {
      if (answer != 1) return;
      ml::forget_favourite(session.career.world, player);
      session.unsaved = true;
      then(after);
    }, 0, at);
  };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, std::move(use), now));
}

void open_skill_players(Pages& pages, CareerSession& session, const CareerScreens& contents, std::vector<uint32_t> players, std::function<void(uint32_t, uint32_t)> taken, uint32_t now) {
  constexpr uint32_t kTitle = 1835025;
  const auto cards = [&session, players = std::move(players)] { return cards_of(session, players); };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, Use{.players = cards, .taken = std::move(taken), .title = kTitle, .head = view::manager_view(session.career.world).club}, now));
}

void open_found_players(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<std::vector<uint32_t>()> found, bool by_scout, std::function<void(uint32_t)> day_over, uint32_t now) {
  const auto cards = [&session, found = std::move(found)] { return cards_of(session, found()); };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, Use{.players = cards, .kind = PlayerListKind::found, .day_over = std::move(day_over), .help = by_scout ? &menu::page_help::kPlayersToWatch : nullptr}, now));
}

void open_listed_players(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t)> day_over, uint32_t now) {
  const auto listed = [&session] { return cards_of(session, view::listed_players(session.career.world)); };
  pages.open(std::make_shared<PlayersPage>(pages, session, contents, Use{.players = listed, .kind = PlayerListKind::listed, .day_over = std::move(day_over)}, now));
}

}  // namespace pes::platform
