// What becomes of his men (process::InfoNewsGrowth, built by 0x1412BCEF0, run by 0x1412BCF70). Told: 132 to 153 (a man has a new role in the team), 127, 128,
// 170 and 171 (a younger man speaks of a team-mate with one), 168 (a skill learned in training). Not told: 119 and 120 (a sudden growth, ten and seven
// matches before its end) and 169 (a position learned), which wait for what a match played in the match engine does to his men.
#include <algorithm>
#include <array>
#include <iterator>

#include "ml/career_texts.h"
#include "ml/messages.h"
#include "ml/news.h"
#include "ml/player_card.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

// 0x1412BA8A0: of the men with a new role the one whose role stands highest in the table, the last of equals.
void new_role(NewsPass& n) {
  constexpr std::array<int, 23> kStory{0, 149, 150, 146, 143, 147, 148, 144, 145, 140, 141, 139, 142, 138, 136, 137, 134, 135, 133, 132, 151, 152, 153};
  const World& w = n.w;
  std::optional<uint32_t> man;
  for (const Note& x : notes_of(w, {msg::kRoleChanged}))
    if (w.dev[x.player].bucket <= 1 && w.dev[x.player].phase >= (man ? w.dev[*man].phase : 0)) man = x.player;
  if (!man || w.players[*man].team0 != w.manager_club) return;
  const int role = w.dev[*man].phase;
  if (role <= 0 || role >= int(kStory.size())) return;
  const TextValue name = name_of(w, *man), coach{Kind::Coach, 0};
  std::vector<TextValue> body{name};
  if (role == 2) body = {coach, name, coach, name};
  else if (role == 18) body.push_back({Kind::Team, w.manager_club});
  else if (role == 19) body.push_back(name);
  NewsItem& i = n.tell(kStory[size_t(role)], 0, {{Kind::Text, view::team_role_text(role)}}, std::move(body));
  i.player = *man;
  i.team = w.manager_club;
}

// 0x1412BBD90, 0x1412BA0C0, 0x1412BC710 and 0x1412BB4D0, one story each: a healthy man with one of these roles, and a healthy one of 25 or less without who plays
// in the same part of the field.
void effect(NewsPass& n, int story, std::initializer_list<int> roles) {
  const World& w = n.w;
  constexpr int kYoung = 25;
  const auto part = [&](uint32_t p) { const int at = w.dev[p].f[0]; return at == 0 ? 3 : at <= 3 ? 0 : at <= 8 ? 1 : 2; };   // 0x141509930
  std::vector<uint32_t> models, others, near;
  for (const uint32_t p : w.user_team()->roster) {
    if (p >= w.players.size() || w.players[p].days_out != 0) continue;
    if (std::find(roles.begin(), roles.end(), w.dev[p].phase) != roles.end()) models.push_back(p);
    else if (w.players[p].age <= kYoung) others.push_back(p);
  }
  if (models.empty() || others.empty()) return;
  const uint32_t model = models[n.rng.below(uint32_t(models.size()))];
  std::copy_if(others.begin(), others.end(), std::back_inserter(near), [&](uint32_t p) { return part(p) == part(model); });
  if (near.empty()) return;
  const uint32_t speaks = near[n.rng.below(uint32_t(near.size()))];
  const auto variant = n.draw_variant(story);
  if (!variant) return;
  NewsItem& i = n.tell(story, *variant, {{Kind::Text, view::team_role_text(w.dev[model].phase)}}, {name_of(w, model), name_of(w, speaks)}, 1);
  i.player = model;
  i.other_player = speaks;
  i.team = w.manager_club;
}

// 0x1412B92F0. The field numbers of the sixteen skills that have a story, in its variants' order.
void skills(NewsPass& n) {
  constexpr std::array<int, 16> kSkills{73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 84, 85, 87, 91, 93, 94};
  const World& w = n.w;
  for (const Note& x : notes_of(w, {msg::kSkillLearned})) {
    const auto at = std::find(kSkills.begin(), kSkills.end(), int(x.m->w28));
    if (at == kSkills.end() || w.players[x.player].team0 == pes::competition::kInvalidTeamHandle) continue;
    NewsItem& i = n.tell(168, int(at - kSkills.begin()), {{Kind::Text, player_field_text(*at)}}, {name_of(w, x.player)});
    i.player = x.player;
    i.team = w.players[x.player].team0;
  }
}

}  // namespace

void news_growth(NewsPass& n) {
  skills(n);
  new_role(n);
  effect(n, 127, {8, 9, 11});
  effect(n, 128, {6, 7, 12});
  effect(n, 170, {3, 4, 10});
  effect(n, 171, {13, 14, 15, 16, 17});
}

}  // namespace pes::ml::detail
