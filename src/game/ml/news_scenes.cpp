// What the story scenes of the season lead to (process::InfoNewsScenario, built by 0x1412C0E40, run by 0x1412C0EC0). Told: 248 to 251 (his first press
// conference, by the football he spoke up for), 254 and 340 (his first match after he has asked for hard work), 255, 261 and 262 (the man of the summer
// tournament), 292 to 294 (the first rounds of the league), 304 (a young man before a cup match).
// Not told: 252, 253, 338 and 339 (the same first match for the two other kinds of football: they need its cards, shots, passes and possession), 306 and 307
// (their scenes need a man's marks of a match), 308 to 313, 334 and 335 (derbies: who speaks for his club is not read). Nothing in the original tells 305, 309, 314,
// 336 and 337.
#include <algorithm>

#include "ml/calendar.h"
#include "ml/messages.h"
#include "ml/news.h"
#include "ml/scenes.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

struct Scenes {
  NewsPass& n;
  const World& w;
  TextValue us, coach{Kind::Coach, 0};

  bool told_of(int scene) const {
    return std::any_of(w.messages.begin(), w.messages.end(), [&](const World::Message& m) { return m.id == msg::kSceneNews && m.w28 == scene; });
  }
  NewsItem* tell(int story, std::vector<TextValue> title, std::vector<TextValue> body) {
    const auto variant = n.draw_variant(story);
    if (!variant) return nullptr;
    NewsItem& i = n.tell(story, *variant, std::move(title), std::move(body));
    i.team = w.manager_club;
    return &i;
  }
  TextValue competition(const SceneRecord& r) const { return {Kind::Competition, r.reg}; }
  std::optional<uint32_t> man(const SceneRecord& r) const {
    const uint32_t p = uint32_t(r.player & 0xFFFF);
    return r.player >> 32 != 0 && p < w.players.size() ? std::optional(p) : std::nullopt;
  }
};

// 0x1412BD790.
void press_conference(Scenes& s, std::optional<int> style) {
  const auto scene = shown_scene(s.w, s.n.t.scenes, 0);
  if (!scene || !style || !s.told_of(*scene)) return;
  constexpr int kGreatClub = 6;   // the ranking's byte
  const int story = *style == 1 ? 250 : *style == 2 ? 251 : scout::ranking_byte(s.w, s.w.manager_club) > kGreatClub ? 249 : 248;
  s.tell(story, {s.coach}, {s.us, s.coach});
}

// 0x1412BEB70: the first match of his post, before the winter's transfer window opens.
void first_match(Scenes& s, std::optional<int> style) {
  constexpr int kWinterOpens = 6, kHardWork = 2;
  const World& w = s.w;
  const auto last = his_last_match(w);
  const auto& posts = w.job.clubs;
  const auto post = std::find_if(posts.rbegin(), posts.rend(), [](const World::Job::Post& p) { return p.team != 0xFFFFFFFFu; });
  if (style != kHardWork || s.n.simulated || !last || last->own != w.manager_club || last->m.date != s.n.last_stop || post == posts.rend() || post->played != 1) return;
  std::vector<std::string> issues;
  if (scout::DayCalendar(w, false, issues).passed(kWinterOpens, w.date)) return;
  const int goals[] = {last->m.home_goals, last->m.away_goals}, more = goals[last->side] - goals[1 - last->side];
  if (more <= -2) s.tell(254, {s.coach}, {s.coach});
  else if (more >= 2) s.tell(340, {}, {s.us, s.coach});
}

// 0x1412BFC80 at the stop after the first scene about him, 0x1412C01E0 on the day of the second.
void tournament(Scenes& s) {
  constexpr int kFirst = 4, kSecond = 5;
  const World& w = s.w;
  const auto of_man = [&](int story, const SceneRecord& r, bool club) {
    const auto p = s.man(r);
    if (!p) return;
    const TextValue name = name_of(w, *p);
    std::vector<TextValue> body{s.competition(r), name};
    if (club) body.push_back(s.us);
    if (NewsItem* i = s.tell(story, {name}, std::move(body))) {
      i->player = *p;
      if (club) i->quote.values = {name};
    }
  };
  if (const auto id = shown_scene(w, s.n.t.scenes, kFirst)) {
    const SceneRecord& r = w.scenes[size_t(*id)];
    const auto last = his_last_match(w);
    if (r.date == s.n.last_stop && last)
      for (const auto& side : last->m.result)
        for (const Match::ResultEntry& e : side)
          if (e.ref == r.player && e.goals != 0) return of_man(255, r, true);
  }
  if (const auto id = shown_scene(w, s.n.t.scenes, kSecond); id && w.scenes[size_t(*id)].date == w.date && (*id == 37 || *id == 38))
    of_man(*id == 37 ? 261 : 262, w.scenes[size_t(*id)], false);
}

// 0x1412BF6A0 and 0x1412C0710, the scene whose message comes first.
void rounds(Scenes& s) {
  for (const World::Message& m : s.w.messages) {
    if (m.id != msg::kSceneNews || m.w28 >= s.w.scenes.size()) continue;
    const SceneRecord& r = s.w.scenes[m.w28];
    const TextValue other{Kind::Team, r.teams[1]};
    switch (m.w28) {
      case 52: s.tell(292, {s.us, other}, {s.competition(r), s.us, other}); return;
      case 53: s.tell(293, {s.us}, {s.us, s.coach}); return;
      case 57: s.tell(294, {s.us}, {s.us, s.coach}); return;
      default: break;
    }
  }
}
void young_man(Scenes& s) {
  constexpr int kBeforeTheCup = 58;
  if (!s.told_of(kBeforeTheCup)) return;
  const SceneRecord& r = s.w.scenes[kBeforeTheCup];
  if (const auto p = s.man(r))
    if (NewsItem* i = s.tell(304, {s.us}, {s.competition(r), s.us, name_of(s.w, *p)})) i->player = *p;
}

}  // namespace

void news_scenes(NewsPass& n) {
  const World& w = n.w;
  if (w.scenes.size() != kSceneCount || !n.t.scenes.complete()) return;
  Scenes s{n, w, {Kind::Team, w.manager_club}};
  const auto style = promised_style(w, n.t.scenes);
  press_conference(s, style);
  first_match(s, style);
  tournament(s);
  rounds(s);
  young_man(s);
}

}  // namespace pes::ml::detail
