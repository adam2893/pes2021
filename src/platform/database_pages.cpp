#include "database_pages.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "list_page.h"
#include "ml/player_card.h"
#include "ml/ranking_view.h"
#include "ml/transfer_news.h"
#include "player_screens.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::TeamRankingView;
using screens::TransferNewsView;
// Texts of the game.
constexpr uint32_t kClubRanking = 1638533, kNationRanking = 42008733, kLeague = 1638907, kArea = 2490431, kOwnTeam = 1704121, kByPrice = 2031719, kByDate = 2031718;

std::vector<TeamRankingView::Row> rows(const CareerSession& s, const CareerScreens& contents, const std::vector<view::RankedTeam>& list) {
  std::vector<TeamRankingView::Row> out;
  for (const auto& r : list)
    out.push_back({std::to_string(r.place), view::team_id(r.team), contents.club(r.team), r.league >= 0 ? s.names.competition(r.league) : r.group ? s.names.text(r.group) : "", r.own});
  return out;
}

ShownList clubs(Pages& pages, const std::vector<TeamRankingView::Row>& rows, size_t first) {
  ShownList out{TeamRankingView(pages.lib(), pages.text(kClubRanking), pages.text(kLeague), rows, first)};
  const auto own = std::find_if(rows.begin(), rows.end(), [](const auto& r) { return r.own; });
  if (own == rows.end()) return out;
  out.x_text = kOwnTeam;
  out.on_x = [&pages, rows, to = TeamRankingView::first_for(size_t(own - rows.begin()), rows.size())] { return clubs(pages, rows, to); };
  return out;
}

ShownList news(Pages& pages, const CareerSession& s, bool by_price) {
  const ml::World& w = s.career.world;
  std::vector<TransferNewsView::Row> rows;
  for (const auto& n : ml::transfer_news(w, by_price ? ml::NewsOrder::dearest_first : ml::NewsOrder::newest_first)) {
    const view::PlayerCard p = view::player_card(w, s.tables, n.player);
    const ml::NewsKind kind = ml::kind_of(n);
    TransferNewsView::Row& r = rows.emplace_back();
    r.country = uint32_t(p.country);
    r.position = int(p.player.position);
    r.name = s.names.listed_player(w, n.player);
    if (n.from != 0xFFFFFFFFu && kind != ml::NewsKind::contract) r.from = view::team_id(n.from);
    r.to = n.to == 0xFFFFFFFFu ? 0 : view::team_id(n.to);
    r.kind = kind == ml::NewsKind::loan ? TransferNewsView::Kind::loan : kind == ml::NewsKind::contract ? TransferNewsView::Kind::contract : TransferNewsView::Kind::transfer;
    r.rating = std::to_string(p.player.rating);
    r.age = std::to_string(p.player.age);
    r.fee = n.fee ? amount(s, n.fee) : "-";
  }
  return {TransferNewsView(pages.lib(), by_price, std::move(rows)), by_price ? kByDate : kByPrice, [&pages, &s, by_price] { return news(pages, s, !by_price); }};
}

}  // namespace

void open_club_ranking(Pages& pages, const CareerSession& session, const CareerScreens& contents) {
  open_list(pages, clubs(pages, rows(session, contents, view::club_ranking(session.career.world)), 0));
}

void open_nation_ranking(Pages& pages, const CareerSession& session, const CareerScreens& contents) {
  open_list(pages, {TeamRankingView(pages.lib(), pages.text(kNationRanking), pages.text(kArea), rows(session, contents, view::nation_ranking(session.career.world)))});
}

void open_transfer_news(Pages& pages, const CareerSession& session) { open_list(pages, news(pages, session, false)); }

}  // namespace pes::platform
