#include "ml/news.h"

#include <algorithm>
#include <utility>

#include "competition/club_ranking.h"
#include "ml/calendar.h"
#include "ml/career_view.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/scenes.h"
#include "ml/season_build.h"
#include "scout/club_plan.h"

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

namespace {

// The men of a team with a coach who can speak, the best first. over: a match they must have played 70 minutes of. all: also who cannot play.
std::vector<uint32_t> speakers(const NewsPass& n, uint32_t team, const Match* over, bool all = false) {
  constexpr int kLongEnough = 70;
  const World& w = n.w;
  const auto tm = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle == team; });
  if (tm == w.teams.end() || tm->coach == kNoCoach) return {};
  // shortcut: the original also leaves out who was sent off or has two yellow cards; a result's entries hold no cards yet (the match engine brings them).
  const auto can_speak = [&](uint32_t p) {
    if (!over) return all || w.players[p].days_out == 0;
    for (const auto& side : over->result) for (const auto& e : side) if (e.ref == record_ref(w, p)) return e.played && e.minutes >= kLongEnough;
    return false;
  };
  std::vector<std::pair<int, uint32_t>> men;
  for (const uint32_t p : tm->roster) if (p < w.players.size() && can_speak(p)) men.emplace_back(rating_of(w, p, n.t.development), p);
  std::stable_sort(men.begin(), men.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<uint32_t> out;
  for (const auto& m : men) out.push_back(m.second);
  return out;
}

}  // namespace

std::optional<uint32_t> NewsPass::speaker(uint32_t team, uint32_t best, const Match* over, std::optional<uint32_t> not_he) {
  std::vector<uint32_t> men = speakers(*this, team, over);
  men.resize(std::min(men.size(), size_t(best)));
  std::erase_if(men, [&](uint32_t p) { return p == not_he; });
  if (men.empty()) return std::nullopt;
  return men[rng.below(uint32_t(men.size()))];
}

std::optional<uint32_t> NewsPass::speaker_at(uint32_t team, uint32_t place) {
  const std::vector<uint32_t> men = speakers(*this, team, nullptr);
  return men.size() >= place ? std::optional(men[place - 1]) : speaker(team, place);
}

std::optional<uint32_t> NewsPass::best_man(uint32_t team, std::optional<uint32_t> not_he) const {
  for (const uint32_t p : speakers(*this, team, nullptr, true)) if (p != not_he) return p;
  return std::nullopt;
}

std::optional<NewsPass::Men> NewsPass::two_men(uint32_t team, const Match* over, bool anybody) {
  constexpr size_t kBest = 3;
  const std::vector<uint32_t> men = speakers(*this, team, over);
  const std::vector<uint32_t> all = speakers(*this, team, nullptr, true);
  const std::vector<uint32_t>& who = men.empty() && anybody ? all : men;
  if (who.empty()) return std::nullopt;
  const uint32_t speaks = who[rng.below(uint32_t(std::min(who.size(), kBest)))];
  for (const auto* list : {&men, &all}) for (const uint32_t p : *list) if (p != speaks) return Men{speaks, p};
  return std::nullopt;
}

std::vector<Note> notes_of(const World& w, std::initializer_list<uint32_t> ids) {
  std::vector<Note> out;
  for (const uint32_t id : ids)
    for (const World::Message& m : w.messages) if (m.id == id) if (const auto p = view::player_of(m.a); p && *p < w.players.size()) out.push_back({&m, *p});
  return out;
}

std::optional<HisMatch> his_last_match(const World& w) {
  const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.record == w.job.last_match && (x.played || x.recorded); });
  if (w.job.last_match == 0xFFFF || m == w.matches.end()) return std::nullopt;
  const auto his = [&](uint32_t team) { return team == w.manager_club || team == w.national_job; };
  if (!his(m->home) && !his(m->away)) return std::nullopt;
  const int side = his(m->home) ? 0 : 1;
  return HisMatch{*m, side, side == 0 ? m->home : m->away, side == 0 ? m->away : m->home};
}

CompetitionClass competition_class(const World& w, int reg) {
  using enum CompetitionClass;
  constexpr int kPromotion = 4, kWorldSelection = 103;
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return other;
  const int kind = r->kind;
  if (r->w230 == 1) {
    if (kind == 27 || (kind >= 33 && kind <= 36)) return nations_cup;
    if (kind >= 28 && kind <= 32) return nations_qualifiers;
    return kind == 45 ? nations_friendly : other_nations;
  }
  if (r->w230 != 0) return kind == kWorldSelection ? world_selection : other;
  const int period = period_of(*r);
  if (period >= 7 && period <= 10) return CompetitionClass(int(opening) + period - 7);
  if (period >= 12 && period <= 14) return CompetitionClass(int(before_split) + period - 12);
  if (r->division() == 2) return second_division;
  if (period == 1) return league;
  if (is_cup(w, reg)) return cup;
  if (is_super_cup(w, reg)) return super_cup;
  if (period == kPromotion) return promotion;
  for (const int k : {1, 2, 3, 5, 6, 8, 44, 92}) if (kind == k) return continental_cup;
  if (kind == 4 || kind == 7) return continental_super_cup;
  if (kind >= 100 && kind <= 102) return champions_cup;
  return kind == kWorldSelection ? world_selection : other;
}

std::vector<int> results_of(const World& w, int reg, uint32_t team) {
  std::vector<const Match*> over;
  for (const Match& m : w.matches)
    if ((reg == -1 || m.reg == reg) && (m.home == team || m.away == team) && (m.played || m.recorded) && (!has_date(w.season_start) || !date_before(m.date, w.season_start)) && !date_before(w.date, m.date)) over.push_back(&m);
  std::stable_sort(over.begin(), over.end(), [](const Match* a, const Match* b) { return date_before(b->date, a->date); });
  std::vector<int> out;
  for (const Match* m : over) out.push_back(match_record_outcome(*m, m->home == team ? 0 : 1));
  return out;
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

namespace {

// 0x141589700: how many of the world's first leagues are weaker than this one, by the clubs' average rating; 0 when it is not one of them.
int league_standing(const World& w, const MlTables& t, int league) {
  constexpr uint32_t kFirstLeagues = 0x842;   // the kinds 1, 6 and 11
  std::vector<std::pair<int, uint8_t>> leagues;
  for (const auto& [id, row] : w.regs) {
    const World::RegWords* r = reg_of(w, id);
    if (!r || r->period() >= 12 || !(kFirstLeagues >> r->period() & 1)) continue;
    int sum = 0;
    const auto clubs = w.reg_teams.find(id);
    if (clubs != w.reg_teams.end())
      for (size_t i = 0; i < clubs->second.size() && i < r->live_teams(); ++i)
        if (const Team* x = w.team_of(clubs->second[i])) sum += team_rating_value(w, t.development, *x);
    leagues.push_back({id, uint8_t(r->live_teams() ? sum / int(r->live_teams()) : 0)});
  }
  pes::competition::msvc_sort(leagues, [](const auto& a, const auto& b) { return a.second < b.second; });
  const auto i = std::find_if(leagues.begin(), leagues.end(), [&](const auto& x) { return x.first == league; });
  return i == leagues.end() ? 0 : int(i - leagues.begin());
}

}  // namespace

int32_t story_followers(const World& w, const MlTables& t, int worth, pes::competition::Xorshift128& rng) {
  const int rank = pes::scout::ranking_byte(w, w.manager_club);
  const float chance = float(rng.below(10) + 90) * 0.01f + float(w.followers.point_factor) * 0.01f;
  const int league = league_standing(w, t, first_league_regulation(w, w.manager_club));
  const float gained = float(league + (worth <= 0 ? rank : 10 - rank)) * float(worth) * chance;
  return int32_t(gained >= 0.0f ? gained + 0.5f : gained - 0.5f);
}

// What the report's stories about his club bring it (0x141275C80, its end, and 0x1421847A0). A story that would cost followers costs none, as in the original.
void add_story_followers(World& w, const MlTables& t, pes::competition::Xorshift128& rng) {
  std::vector<int32_t> gained;
  for (const NewsItem& i : w.news) {
    if (i.team != w.manager_club && i.other_team != w.manager_club) continue;
    const auto& rows = t.news.stories[size_t(i.story)];
    const auto r = std::find_if(rows.begin(), rows.end(), [&](const NewsTables::Row& x) { return x.variant == i.variant; });
    gained.push_back(story_followers(w, t, r == rows.end() ? 0 : r->followers, rng));
  }
  for (const int32_t g : gained) followers_add(w, followers_damped(w, g), 0xFFFF, 0xFFFFFFFFu);
}

}  // namespace detail

void write_news(World& w, const MlTables& t, uint32_t last_stop, bool simulated) {
  w.news.clear();
  if (!t.news.complete() || w.user_team() == nullptr) return;
  pes::competition::Xorshift128 rng{{w.date, 362436069, 521288629, 88675123}};
  if (calendar_has_event(w, 3, w.date) || calendar_has_event(w, 6, w.date)) w.news_moves.clear();   // a transfer window opens
  detail::NewsPass n{w, t, rng, last_stop, {}, simulated};
  if (!w.job.dismissed) {
    detail::news_after_match(n);
    detail::news_preseason(n);
    detail::news_preview(n);
    detail::news_before_match(n);
    detail::news_competitions(n);
    detail::news_titles(n);
    detail::news_growth(n);
    detail::news_scenes(n);
    detail::news_general(n);
  }
  detail::news_transfers(n);
  detail::news_market(n);
  for (const NewsItem& i : n.found)
    if (i.story == detail::kTopMove && w.news_moves.size() < detail::kMostTopMoves) w.news_moves.push_back(i.player);
  w.news = detail::select_news(t.news, std::move(n.found), w.news_told, rng);
  for (const NewsItem& i : w.news)
    if (std::find(w.news_told.begin(), w.news_told.end(), i.story) == w.news_told.end()) w.news_told.push_back(i.story);
  detail::add_story_followers(w, t, rng);
  // These have been read now (0x1412EE300, its end).
  constexpr std::array<uint32_t, 7> kRead{msg::kTransferListed, msg::kPurchaseAccepted, msg::kSaleAccepted, msg::kRenewalAccepted, msg::kTalksEndedByUser, msg::kSkillLearned, 0x35};
  messages_drop(w, kRead);
}

}  // namespace pes::ml
