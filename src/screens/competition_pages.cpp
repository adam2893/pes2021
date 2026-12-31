#include "screens/competition_pages.h"

#include <algorithm>
#include <utility>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/window/page";
constexpr size_t kRows = 16;   // of a table on one page
constexpr float kWidth = 1710, kMatchEmblem = 75, kRowEmblem = 38, kHeaderEmblem = 88;   // the windows, and the emblems on them

ui::Library& with(ui::Library& lib, const std::string& package) {
  lib.open("common/menu/general/" + package + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

std::string choice(size_t i) { return kPage + "/choice_" + std::to_string(i); }

void mark_own(ui::Scene& s, const std::string& part, bool own) {
  s.part(part).visible = own;
  s.part(part).picture = "cmnIconUserHilight-0";
}

}  // namespace

ui::Scene competition_header(ui::Library& lib, uint32_t competition, std::string name) {
  ui::Scene s(lib, "cmnHeader");
  for (const char* p : {"main", "main/info"}) s.part(p).label = "headerSwitch_emblemCompe";
  s.part("main/info/emblemCompe").file = competition_emblem(lib, competition, kHeaderEmblem);
  s.part("main/info/text").text = std::move(name);
  return s;
}

ui::Scene team_header(ui::Library& lib, uint32_t team, std::string name) {
  ui::Scene s(lib, "cmnHeader");
  for (const char* p : {"main", "main/info"}) s.part(p).label = "headerSwitch_emblemTeam";
  s.part("main/info/emblem").file = team_emblem(lib, team, kHeaderEmblem);
  s.part("main/info/text").text = std::move(name);
  return s;
}

ResultsView::ResultsView(ui::Library& lib, std::string title, const std::vector<Match>& matches, std::optional<Turned> turned) : scene_(with(lib, "matchList"), "matchList") {
  const size_t n = std::min(matches.size(), kMost);
  ui::headline(scene_, "main/window/headline", std::move(title), kWidth, true);
  if (turned) ui::page_switch(scene_, "main/window/headline", kWidth, turned->page, turned->pages);
  scene_.part(kPage).label = "matches_" + std::to_string(std::max<size_t>(n, 1));
  ui::choice_plates(scene_, kPage, int(kMost), 1);
  for (size_t i = 0; i < kMost; ++i) {
    const std::string c = choice(i);
    scene_.part(c).visible = i < n;
    if (i >= n) continue;
    const Match& m = matches[i];
    scene_.part(c + "/emblem_home").file = team_emblem(lib, m.home, kMatchEmblem, Ground::light);
    scene_.part(c + "/emblem_away").file = team_emblem(lib, m.away, kMatchEmblem, Ground::light);
    scene_.part(c + "/teamName_home").text = m.home_name;
    scene_.part(c + "/teamName_away").text = m.away_name;
    mark_own(scene_, c + "/iconUserHighlight_home", m.own[0]);
    mark_own(scene_, c + "/iconUserHighlight_away", m.own[1]);
    // The layout has more forms, for the legs of a tie; which of them the career uses is not known (UI-P12).
    const std::string info = c + "/matchInfo";
    scene_.part(info).label = !m.goals ? "result_none" : m.penalties ? "result_ex_pk" : m.extra_time ? "result_ex" : "result_normal";
    scene_.part(info + "/point_hyphen_str_fix").text = "-";
    if (!m.goals) continue;
    if (m.extra_time || m.penalties) scene_.part(info + "/point_1_center_ex_str_fix").text = std::string(lib.text(0x1A00A7).value_or(""));
    if (m.penalties) {
      scene_.part(info + "/point_2/point_2_center_pk_str_fix").text = std::string(lib.text(0x430000).value_or(""));
      scene_.part(info + "/point_2/point_2_h_str").text = (*m.penalties)[0];
      scene_.part(info + "/point_2/point_2_a_str").text = (*m.penalties)[1];
    }
    scene_.part(c + "/matchInfo/point_total/point_total_center_str_fix").text = "-";
    scene_.part(c + "/matchInfo/point_total/point_total_h_str").text = (*m.goals)[0];
    scene_.part(c + "/matchInfo/point_total/point_total_a_str").text = (*m.goals)[1];
  }
}

RankingView::RankingView(ui::Library& lib, std::vector<Row> rows, size_t first)
    : lib_(with(lib, "rankingTeam")), rows_(std::move(rows)), first_(first), scene_(lib, "rankingTeam") {
  // The other form of the page, with an arrow for each club's way up or down, is not known from any capture of the career.
  ui::headline(scene_, "main/window/headline", std::string(lib.text(0x1A0005).value_or("")), kWidth);
  scene_.part(kPage + "/listHeader").label = "upDownDisp_off";
  for (const auto& [title, number] : {std::pair{"titleTeamName", 0x200027u}, {"title_Points", 0x1FD0014u}, {"title_Wins", 0x1A0027u}, {"title_Draw", 0x1A0028u}, {"title_Losses", 0x1A0029u},
                                      {"title_Goals", 0x1A002Au}, {"title_GoalsConceded", 0x1A002Bu}, {"title_GoalsDifference", 0x1A0049u}})
    scene_.part(kPage + "/listHeader/" + title).text = std::string(lib.text(number).value_or(""));
  for (size_t i = 0; i < kRows; ++i) scene_.part(choice(i)).label = "upDownDisp_off";
  ui::choice_plates(scene_, kPage, int(kRows), 1);
  show();
}

void RankingView::show() {
  static const std::array<const char*, 7> numbers{"num_Points", "num_Wins", "num_Draw", "num_Losses", "num_Goals", "num_GoalsConceded", "num_GoalsDifference"};
  for (size_t i = 0; i < kRows; ++i) {
    const std::string c = choice(i);
    const bool there = first_ + i < rows_.size();
    scene_.part(c).visible = there;
    if (!there) continue;
    const Row& r = rows_[first_ + i];
    scene_.part(c + "/ranking").text = r.place;
    scene_.part(c + "/emblem").file = team_emblem(lib_, r.team, kRowEmblem, Ground::light);
    scene_.part(c + "/teamName").text = r.name;
    for (size_t k = 0; k < numbers.size(); ++k) scene_.part(c + "/" + numbers[k]).text = r.numbers[k];
    for (const char* hidden : {"/iconRankArrow", "/iconRankPromotion"}) scene_.part(c + hidden).visible = false;
    mark_own(scene_, c + "/iconUserHighlight", r.own);
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_.size(), kRows, first_);
}

bool RankingView::move(ui::Step step) {
  if (step.direction == ui::Direction::down && first_ + kRows < rows_.size()) ++first_;
  else if (step.direction == ui::Direction::up && first_ > 0) --first_;
  else return false;
  show();
  return true;
}

}  // namespace pes::screens
