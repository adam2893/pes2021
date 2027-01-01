#include "ml/news.h"

#include <algorithm>
#include <utility>

#include "ml/ml_day_internal.h"

namespace pes::ml {
namespace detail {
namespace {

constexpr int kLateScenes = 32;   // the scenes from this one on have a place of their own in the report (0x1427DF320)
constexpr int kSeasonOver = 18, kMatchComing = 1, kMatchOver = 2, kInterview = 28;   // categories

int category(const NewsTables& t, const NewsItem& n) {
  for (const auto& r : t.stories[size_t(n.story)]) if (r.variant == 0) return r.category;
  return 0;
}

}  // namespace

const NewsTables::Row* NewsPass::row(int story, int variant) const {
  for (const auto& r : t.news.stories[size_t(story)]) if (r.variant == variant) return &r;
  return nullptr;
}

std::optional<int> NewsPass::draw_variant(int story) {
  constexpr int kOnlyBecomeALegend = 1;
  std::vector<int> open;
  for (const auto& r : t.news.stories[size_t(story)]) if (r.mode != kOnlyBecomeALegend) open.push_back(r.variant);
  if (open.empty()) return std::nullopt;
  return open[rng.below(uint32_t(open.size()))];
}

NewsItem& NewsPass::tell(int story, int variant, std::vector<TextValue> title, std::vector<TextValue> body, size_t about) {
  NewsItem n;
  n.story = story;
  n.variant = variant;
  if (const auto* r = row(story, variant)) {
    n.title = {r->title, std::move(title)};
    n.body = {r->body, std::move(body)};
    n.quote = {r->quote, {}};
    if (const int c = r->picture[about]; c >= 0 && c < NewsTables::kNoPicture) n.picture = t.news.pictures[size_t(c)];
  }
  return found.emplace_back(std::move(n));
}

int NewsPass::place_in_squad(const Team& team, uint32_t player) const {
  const int own = rating_of(w, player, t.development);
  int place = 1;
  bool before = true;   // of two equal ones the first in the squad
  for (const uint32_t p : team.roster) {
    if (p == player) { before = false; continue; }
    if (p >= w.players.size()) continue;
    const int r = rating_of(w, p, t.development);
    if (r > own || (r == own && before)) ++place;
  }
  return place;
}

std::optional<uint32_t> NewsPass::speaker(uint32_t team, uint32_t best) {
  const auto tm = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle == team; });
  if (tm == w.teams.end() || tm->coach == kNoCoach) return std::nullopt;
  std::vector<std::pair<int, uint32_t>> men;
  for (const uint32_t p : tm->roster)
    if (p < w.players.size() && w.players[p].days_out == 0) men.emplace_back(rating_of(w, p, t.development), p);
  if (men.empty()) return std::nullopt;
  std::stable_sort(men.begin(), men.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  return men[rng.below(std::min(best, uint32_t(men.size())))].second;
}

std::vector<NewsItem> select_news(const NewsTables& t, std::vector<NewsItem> found, const std::vector<int>& told, pes::competition::Xorshift128& rng) {
  enum Group { kCompetitions, kLate, kScenes, kOthers, kGroups };
  std::array<std::vector<std::pair<int, NewsItem>>, kGroups> groups;
  for (NewsItem& n : found) {
    // shortcut: a picture of the match needs the match played in 3D; such stories come with the match engine (docs/s1b-obligations.md, UI-P11).
    if (n.picture == NewsPicture::kNone || n.picture == NewsPicture::kMatch || n.title.text == 0) continue;
    const bool again = std::find(told.begin(), told.end(), n.story) != told.end();
    int priority = 0;
    for (const auto& r : t.stories[size_t(n.story)]) if (r.variant == 0) priority = again ? r.priority_again : r.priority;
    const Group g = n.picture == NewsPicture::kCompetition ? kCompetitions : n.picture > NewsPicture::kLastScene ? kOthers : n.picture >= kLateScenes ? kLate : kScenes;
    groups[g].emplace_back(priority, std::move(n));
  }
  for (auto& g : groups) {
    pes::competition::shuffle_msvc(g, rng);   // which of two equal ones comes first is chance
    std::stable_sort(g.begin(), g.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  }
  std::vector<NewsItem> out;
  const auto take = [&](Group g, size_t most) { for (size_t i = 0; i < std::min(most, groups[g].size()) && out.size() < kNewsItems; ++i) out.push_back(groups[g][i].second); };
  take(kCompetitions, 2);
  take(kLate, 1);
  take(kScenes, 1);
  take(kOthers, kNewsItems);
  bool match = false;
  for (size_t i = 0; i < groups[kScenes].size() && out.size() < kNewsItems; ++i) {
    const int c = category(t, groups[kScenes][i].second);
    if (c == kMatchComing || c == kMatchOver || c == kSeasonOver) {
      if (std::exchange(match, true)) continue;
    }
    if (c != kInterview && i != 0) out.push_back(groups[kScenes][i].second);
  }
  return out;
}

}  // namespace detail

void write_news(World& w, const MlTables& t, uint32_t last_stop) {
  w.news.clear();
  if (!t.news.complete() || w.user_team() == nullptr) return;
  pes::competition::Xorshift128 rng{{w.date, 362436069, 521288629, 88675123}};
  detail::NewsPass n{w, t, rng, last_stop, {}};
  detail::news_before_match(n);
  detail::news_general(n);
  detail::news_transfers(n);
  w.news = detail::select_news(t.news, std::move(n.found), w.news_told, rng);
  for (const NewsItem& i : w.news)
    if (std::find(w.news_told.begin(), w.news_told.end(), i.story) == w.news_told.end()) w.news_told.push_back(i.story);
}

}  // namespace pes::ml
