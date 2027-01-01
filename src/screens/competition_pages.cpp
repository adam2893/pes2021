#include "screens/competition_pages.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/window/page";
constexpr size_t kRows = 16;   // of a table on one page
constexpr float kWidth = 1710, kMatchEmblem = 75, kRowEmblem = 38, kHeaderEmblem = 88, kAsianEmblem = 108;   // the windows, and the emblems on them
constexpr uint32_t kAsianChampions = 8, kEuropeanNations = 33;

ui::Library& with(ui::Library& lib, const std::string& package, const std::string& folder = "general") {
  lib.open("common/menu/" + folder + "/" + package + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

std::string choice(size_t i) { return kPage + "/choice_" + std::to_string(i); }

// The original's table of the backgrounds that belong to a competition (0x1434C0FF0); all others have the usual one.
std::shared_ptr<const ui::Scene> background(ui::Library& lib, uint32_t competition) {
  const auto own = [](ui::Scene s) { return std::make_shared<const ui::Scene>(std::move(s)); };
  switch (competition) {
    case 2: case 4: return own(ui::moving_background(lib, 1));
    case 3: return own(ui::moving_background(lib, 2));
    case 5: return own(ui::moving_background(lib, 3));
    case kAsianChampions: return own(ui::picture_background(lib, "systemBgAclMenu"));
    case kEuropeanNations: return own(ui::picture_background(lib, "systemBgEuroMenu"));
    case 100: case 101: case 102: return own(ui::picture_background(lib, "systemBgIccMenu"));
    default: return nullptr;
  }
}

}  // namespace

ui::PageHead competition_head(ui::Library& lib, uint32_t competition, std::string name) {
  ui::Scene s(lib, "cmnHeader");
  for (const char* p : {"main", "main/info"}) s.part(p).label = "headerSwitch_emblemCompe";
  s.part("main/info/emblemCompe").file = competition_emblem(lib, competition, kHeaderEmblem);
  s.part("main/info/text").text = std::move(name);
  return {std::move(s), background(lib, competition), competition == kEuropeanNations};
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
    const std::string info = c + "/matchInfo";
    const std::string end = m.penalties ? "ex_pk" : m.extra_time ? "ex" : "normal";
    scene_.part(info).label = !m.goals ? "result_none" : !m.two_legs ? "result_" + end : m.legs.size() < 2 ? "result_ha_1st" : "result_ha_" + end + (m.ahead >= 0 && !m.penalties ? "_ag" : "");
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
    for (size_t leg = 0; leg < m.legs.size(); ++leg) {
      const std::string points = info + (leg ? "/point_2nd/point_2nd" : "/point_1st/point_1st");
      scene_.part(points + "_h_str").text = m.legs[leg][0];
      scene_.part(points + "_a_str").text = m.legs[leg][1];
    }
    if (m.ahead < 0) continue;
    scene_.part(info + "/awayGoalBar").label = m.ahead == 0 ? "ag_line_left" : "ag_line_right";
    scene_.part(info + "/awayGoalBar/point_total_center_ag_str_fix").text = std::string(lib.text(0x1A00A8).value_or(""));
  }
}

RankingView::RankingView(ui::Library& lib, std::vector<Row> rows, size_t first)
    : LongList(lib, "rankingTeam", rows.size(), {kRows}, first, [&lib, rows](ui::Scene& s, const std::string& c, size_t i) {
        static const std::array<const char*, 7> numbers{"num_Points", "num_Wins", "num_Draw", "num_Losses", "num_Goals", "num_GoalsConceded", "num_GoalsDifference"};
        const Row& r = rows[i];
        s.part(c + "/ranking").text = r.place;
        s.part(c + "/emblem").file = team_emblem(lib, r.team, kRowEmblem, Ground::light);
        s.part(c + "/teamName").text = r.name;
        for (size_t k = 0; k < numbers.size(); ++k) s.part(c + "/" + numbers[k]).text = r.numbers[k];
        // The other form of the page, with an arrow for each club's way up or down, is not known from any capture of the career.
        s.part(c).label = "upDownDisp_off";
        for (const char* hidden : {"/iconRankArrow", "/iconRankPromotion"}) s.part(c + hidden).visible = false;
        mark_own(s, c + "/iconUserHighlight", r.own);
      }) {
  ui::headline(scene(), "main/window/headline", std::string(lib.text(0x1A0005).value_or("")), kWidth);
  scene().part(kPage + "/listHeader").label = "upDownDisp_off";
  for (const auto& [title, number] : {std::pair{"titleTeamName", 0x200027u}, {"title_Points", 0x1FD0014u}, {"title_Wins", 0x1A0027u}, {"title_Draw", 0x1A0028u}, {"title_Losses", 0x1A0029u},
                                      {"title_Goals", 0x1A002Au}, {"title_GoalsConceded", 0x1A002Bu}, {"title_GoalsDifference", 0x1A0049u}})
    scene().part(kPage + "/listHeader/" + title).text = std::string(lib.text(number).value_or(""));
}

GroupView::GroupView(ui::Library& lib, std::string title, const std::vector<RankingView::Row>& rows, size_t page, size_t pages)
    : scene_(with(lib, "rankingGroupLeaguePes"), "rankingGroupLeaguePes") {
  static const std::array<const char*, 7> numbers{"ptsText", "winText", "drawText", "loseText", "goalsText", "goalsAgainstText", "goalDifferenceText"};
  if (rows.size() < kLeast || rows.size() > kMost) throw std::invalid_argument("group table: two to ten teams");
  ui::headline(scene_, "main/window/headline", std::move(title), kWidth);
  if (pages > 1) ui::page_switch(scene_, "main/window/headline", kWidth, page, pages);
  const std::string size = "numTeam_" + std::to_string(rows.size());
  scene_.part(kPage).label = size;
  scene_.part(kPage + "/listHeader/title_userName").text = std::string(lib.text(0x260002).value_or(""));
  ui::choice_plates(scene_, kPage, int(rows.size()), 1);
  for (size_t i = 0; i < rows.size(); ++i) {
    const RankingView::Row& r = rows[i];
    const std::string c = choice(i);
    scene_.part(c).label = size;
    scene_.part(c + "/ranking").text = r.place;
    scene_.part(c + "/emblem").file = team_emblem(lib, r.team, kRowEmblem, Ground::light);
    scene_.part(c + "/teamNameText").text = r.name;
    for (size_t k = 0; k < numbers.size(); ++k) scene_.part(c + "/" + numbers[k]).text = r.numbers[k];
    mark_own(scene_, c + "/iconUserHighlight", r.own);
  }
}

bool GroupView::asian(uint32_t competition, size_t teams) { return competition == kAsianChampions && teams == 4; }

GroupView GroupView::asian(ui::Library& lib, std::string title, const std::vector<RankingView::Row>& rows, size_t page, size_t pages) {
  static const std::array<const char*, 7> numbers{"p", "win", "draw", "lose", "gs", "gc", "point"};
  const std::string plate = "main/mainPlate", window = plate + "/window/page";
  lib.open("common/menu/licence/licenceTextureAcl.bin");
  ui::Scene s(with(lib, "rankingGroupLeagueAcl", "licence"), "rankingGroupLeagueAcl");
  for (const char* p : {"/headline/headline_textCenter", "/headline/headline_teamLeft", "/headline/headline_teamRight"}) s.part(plate + p).visible = false;
  s.part(plate + "/subhead/subhead").text = std::move(title);
  s.part(plate + "/subhead").label = pages > 1 ? "lr_on" : "lr_off";
  s.part(plate + "/subhead/LR/text_L1").text = "\xEE\x83\x98";
  s.part(plate + "/subhead/LR/text_R1").text = "\xEE\x83\x99";
  s.part(plate + "/subhead/LR/pageDisp").text = std::to_string(page) + "/" + std::to_string(pages);
  for (size_t i = 0; i < rows.size(); ++i) {
    const std::string c = window + "/choice_" + std::to_string(i);
    s.part(c + "/emblem").file = team_emblem(lib, rows[i].team, kAsianEmblem);
    s.part(c + "/teamName").text = rows[i].name;
    for (size_t k = 0; k < numbers.size(); ++k) s.part(c + "/" + numbers[k]).text = rows[i].numbers[k];
  }
  return GroupView(std::move(s));
}

}  // namespace pes::screens
