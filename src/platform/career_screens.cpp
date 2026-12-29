#include "career_screens.h"

#include <algorithm>

#include "ml/career_view.h"

namespace pes::platform {
namespace {

namespace view = pes::ml::view;
using view::kNoTeam;

// Numbers in the game's text files.
constexpr uint32_t kDate = 7078092, kTime = 7078117, kHashtag = 3342528;

std::string grouped(uint64_t n) {   // 385,479
  std::string s = std::to_string(n);
  for (size_t i = s.size(); i > 3; i -= 3) s.insert(i - 3, ",");
  return s;
}

uint32_t number_of(uint32_t team) { return team == kNoTeam ? 0 : view::team_id(team); }

}  // namespace

CareerScreens::CareerScreens(const CareerSession& session) : s_(session) {
  // Records of 16 bytes: the team, a 4, its two colours, the same two again (FINDINGS 2026-12-29, the career's main menu).
  const std::vector<uint8_t> b = s_.vfs.read("common/etc/TeamColor.bin");
  for (size_t i = 0; i + 16 <= b.size(); i += 16) colours_[uint32_t(b[i] | b[i + 1] << 8)] = {b[i + 4], b[i + 5], b[i + 6]};
}

std::string CareerScreens::date(view::Day d) const { return d ? s_.names.text(kDate, {std::to_string(d.year), std::to_string(d.month), std::to_string(d.day)}) : ""; }

std::string CareerScreens::club(uint32_t team) const { return s_.names.team(team); }

pes::menu::CareerDay CareerScreens::day() const {
  const view::CalendarView c = view::calendar_view(world());
  const view::ManagerView m = view::manager_view(world());
  pes::menu::CareerDay d;
  if (c.match) d.kind = pes::menu::CareerDay::Kind::match_day;
  d.transfer_deadline = c.deadline_hours > 0;
  d.nation_only = m.club == kNoTeam && m.nation != kNoTeam;
  return d;
}

pes::screens::CareerMenuContent CareerScreens::menu() const {
  const pes::ml::World& w = world();
  const view::ManagerView m = view::manager_view(w);
  const uint32_t own = m.club != kNoTeam ? m.club : m.nation;
  pes::screens::CareerMenuContent c;
  c.team = number_of(own);
  c.national = m.club == kNoTeam && m.nation != kNoTeam;
  if (const auto colour = colours_.find(c.team); colour != colours_.end()) c.colour = colour->second;
  if (own != kNoTeam) {
    c.hashtag = s_.names.text(kHashtag, {club(own)});
    c.followers = grouped(view::finance_view(w).followers);
  }
  // The diary, the news and their pictures: the career does not write those texts yet (register S1D-8, UI-P11), so nothing is made up here.

  if (m.league) {
    const auto rows = view::table_view(w, *m.league).rows;
    const auto at = std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return r.team == own; });
    for (size_t i = pes::screens::ranking_window(rows.size(), size_t(at - rows.begin())); i < rows.size() && c.ranking.size() < pes::screens::kRankingRows; ++i)
      c.ranking.push_back({rows[i].place ? std::to_string(rows[i].place) : "-", number_of(rows[i].team), club(rows[i].team), std::to_string(rows[i].points)});
  }

  // Four matches, the first of them on the last match day up to today (0x14157B300).
  std::vector<view::MatchView> all = view::manager_matches(w, true);
  const std::vector<view::MatchView> ahead = view::manager_matches(w, false);
  const size_t next = all.size();
  all.insert(all.end(), ahead.begin(), ahead.end());
  const view::Day today = view::day_of(w.date);
  size_t first = 0;
  for (size_t i = 0; i < all.size(); ++i) if (all[i].day <= today) first = i;
  first = std::min(first, all.size() - std::min<size_t>(all.size(), 4));
  for (size_t i = first; i < all.size() && c.matches.size() < 4; ++i) {
    const view::MatchView& x = all[i];
    auto& out = c.matches.emplace_back();
    out.competition = s_.names.competition_picture(x.competition);
    out.home = number_of(x.home);
    out.away = number_of(x.away);
    if (x.hour >= 0) out.time = s_.names.text(kTime, {std::to_string(x.hour), std::to_string(std::max(x.minute, 0))});
    const int ground = x.stadium ? x.stadium : x.home != kNoTeam ? view::team_view(w, x.home).stadium : 0;
    if (ground > 0) out.stadium = s_.names.stadium(ground);
    out.date = date(x.day);
    out.next = i == next;
    if (!x.goals) continue;
    auto& score = out.score.emplace();
    score.home = std::to_string(x.goals->home + x.goals->et_home);
    score.away = std::to_string(x.goals->away + x.goals->et_away);
    if (x.goals->pen_home != x.goals->pen_away) score.penalties = {std::to_string(x.goals->pen_home), std::to_string(x.goals->pen_away)};
  }
  return c;
}

std::vector<pes::screens::ResultsView::Match> CareerScreens::results(const view::RoundView& round) const {
  const view::ManagerView m = view::manager_view(world());
  const auto own = [&](uint32_t team) { return team != kNoTeam && (team == m.club || team == m.nation); };
  std::vector<pes::screens::ResultsView::Match> out;
  for (const view::MatchView& x : round.matches) {
    auto& row = out.emplace_back(pes::screens::ResultsView::Match{number_of(x.home), number_of(x.away), club(x.home), club(x.away), {}, false, {}, {own(x.home), own(x.away)}});
    if (!x.goals) continue;
    const auto& g = *x.goals;
    row.goals = {std::to_string(g.home + g.et_home), std::to_string(g.away + g.et_away)};
    if (g.pen_home != g.pen_away) row.penalties = {std::to_string(g.pen_home), std::to_string(g.pen_away)};
    row.extra_time = row.penalties || g.et_home || g.et_away;   // nothing else ends extra time without a goal
  }
  return out;
}

std::vector<pes::screens::RankingView::Row> CareerScreens::ranking(const view::TableView& table) const {
  const view::ManagerView m = view::manager_view(world());
  std::vector<pes::screens::RankingView::Row> out;
  for (const auto& r : table.rows) {
    const auto n = [](int x) { return std::to_string(x); };
    out.push_back({r.place ? n(r.place) : "-", number_of(r.team), club(r.team), {n(r.points), n(r.wins), n(r.draws), n(r.losses), n(r.goals_for), n(r.goals_against), n(r.goals_for - r.goals_against)},
                   r.team == m.club || r.team == m.nation});
  }
  return out;
}

}  // namespace pes::platform
