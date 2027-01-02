#include "screens/long_lists.h"

#include <algorithm>
#include <utility>

#include "screens/emblems.h"
#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/window/page";
constexpr size_t kRows = 16, kNews = 3;                              // on one page
constexpr float kNarrow = 1422, kWide = 1710, kRowEmblem = 38, kNewsEmblem = 120;

ui::Library& with(ui::Library& lib, const std::string& package) {
  lib.open("common/menu/general/" + package + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t number) { return std::string(lib.text(number).value_or("")); }

}  // namespace

void mark_own(ui::Scene& s, const std::string& part, bool own) {
  s.part(part).visible = own;
  s.part(part).picture = "cmnIconUserHilight-0";
}

LongList::LongList(ui::Library& lib, const std::string& package, size_t total, Places places, size_t first, Fill fill)
    : total_(total), rows_((total + places.columns - 1) / places.columns), first_(first), places_(std::move(places)), fill_(std::move(fill)),
      scene_(with(lib, package), package) {
  ui::choice_plates(scene_, kPage, int(places_.rows * places_.columns), int(places_.columns), places_.name, 0, places_.columns == 1 ? "plate" : "plate_0");
  show();
}

void LongList::show() {
  for (size_t i = 0; i < places_.rows * places_.columns; ++i) {
    const std::string c = kPage + "/" + places_.name + std::to_string(i);
    const size_t entry = first_ * places_.columns + i;
    scene_.part(c).visible = entry < total_;
    if (entry < total_) fill_(scene_, c, entry);
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_, places_.rows, first_);
}

bool LongList::move(ui::Step step) {
  const size_t last = rows_ > places_.rows ? rows_ - places_.rows : 0;
  size_t to = first_;
  switch (step.direction) {
    case ui::Direction::down: to = std::min(first_ + 1, last); break;
    case ui::Direction::right: to = std::min(first_ + places_.rows, last); break;
    case ui::Direction::up: to = first_ - std::min<size_t>(first_, 1); break;
    case ui::Direction::left: to = first_ - std::min(first_, places_.rows); break;
  }
  if (to == first_) return false;
  first_ = to;
  show();
  return true;
}

TeamRankingView::TeamRankingView(ui::Library& lib, std::string title, std::string column, std::vector<Row> rows, size_t first)
    : LongList(lib, "rankingTeamAll", rows.size(), {kRows}, first, [&lib, rows](ui::Scene& s, const std::string& c, size_t i) {
        const Row& r = rows[i];
        s.part(c + "/ranking").text = r.place;
        s.part(c + "/emblem").file = team_emblem(lib, r.team, kRowEmblem, Ground::light);
        s.part(c + "/teamName").text = r.name;
        s.part(c + "/groupName").text = r.group;
        mark_own(s, c + "/iconUserHighlight", r.own);
      }) {
  ui::headline(scene(), "main/window/headline", std::move(title), kNarrow);
  scene().part(kPage + "/listHeader/title_team").text = text(lib, 0x260002);
  scene().part(kPage + "/listHeader/title_group").text = std::move(column);
}

size_t TeamRankingView::first_for(size_t row, size_t rows) {   // 0x140B10C70: the ninth place, where the list has enough before and after it
  return std::min(row < 8 ? 0 : row - 8, rows > kRows ? rows - kRows : 0);
}

FixtureListView::FixtureListView(ui::Library& lib, std::vector<Row> rows)
    : LongList(lib, "scheduleList", rows.size(), {kRows}, 0, [&lib, rows](ui::Scene& s, const std::string& c, size_t i) {
        const Row& r = rows[i];
        s.part(c + "/date_value").text = r.date;
        s.part(c + "/compeName").label = r.emblem ? "compeEmblem_on" : "compeEmblem_off";
        if (r.emblem) s.part(c + "/compeName/emblemCompe").file = competition_emblem(lib, r.emblem, kRowEmblem, Ground::light);
        s.part(c + "/compeName/competition_value").text = r.competition;
        s.part(c + "/teamName").label = r.name.empty() ? "team_undecided" : "team_decided";
        s.part(c + "/teamName/emblem").visible = !r.name.empty();
        if (r.name.empty()) return;
        s.part(c + "/teamName/emblem").file = team_emblem(lib, r.team, kRowEmblem, Ground::light);
        s.part(c + "/teamName/team_value").text = r.name;
      }) {
  ui::headline(scene(), "main/window/headline", text(lib, 1638810), kNarrow);
}

ScorersView::ScorersView(ui::Library& lib, bool assists, std::vector<Row> rows)
    : LongList(lib, "rankingPlayerGoals", rows.size(), {kRows}, 0, [&lib, rows](ui::Scene& s, const std::string& c, size_t i) {
        const Row& r = rows[i];
        s.part(c + "/ranking").text = r.place;
        position_icon(s, c + "/iconPosition", r.position);
        s.part(c + "/playerName").text = r.name;
        s.part(c + "/emblem").file = team_emblem(lib, r.team, kRowEmblem, Ground::light);
        s.part(c + "/teamName").text = r.team_name;
        s.part(c + "/value").text = r.value;
        mark_own(s, c + "/iconUserHighlight", r.own);
      }) {
  ui::headline(scene(), "main/window/headline", text(lib, assists ? 0x1A00D7 : 0x1A00D6), kWide);
  scene().part(kPage + "/listHeader/titlePlayerName").text = text(lib, 0x200026);
  scene().part(kPage + "/listHeader/titleTeamName").text = text(lib, 0x200027);
  scene().part(kPage + "/listHeader/titleGoals").text = text(lib, assists ? 0x1C00AC : 0x1C00AB);
}

EntryPlayersView::EntryPlayersView(ui::Library& lib, std::string team, std::vector<Player> players)
    : LongList((lib.open(lib.language() + "/menu/parts/cmnIconPositionGmPlanPitch.bin"), lib), "entryMemberList", players.size(), {5, 3, "plates_"}, 0,
               [&lib, players](ui::Scene& s, const std::string& c, size_t i) {
        const Player& p = players[i];
        position_icon(s, c + "/IconPositionGmPlanPitch", p.position);
        s.part(c + "/IconPositionGmPlanPitch/overall").text = p.rating;
        s.part(c + "/playerImage").file = player_picture(lib, p.id);
        s.part(c + "/playerName").text = p.name;
        s.part(c + "/teamName").text = p.club;
      }) {
  ui::headline(scene(), "main/window/headline", text(lib, 0x1A02A1), kWide);
  scene().part(kPage + "/compeName").text = std::move(team);
}

TransferNewsView::TransferNewsView(ui::Library& lib, bool by_price, std::vector<Row> rows)
    : LongList(lib, "informationTransferMarket", rows.size(), {kNews}, 0, [&lib, rows](ui::Scene& s, const std::string& c, size_t i) {
        const Row& r = rows[i];
        s.part(c + "/listHeader/emblem_0").file = flag_picture(r.country, kRowEmblem);
        position_icon(s, c + "/listHeader/iconPosition", r.position);
        s.part(c + "/listHeader/playerNameText").text = r.name;
        // Loan, full transfer, contract (0x140B1A7F0): the arrow's colour and its word.
        const auto [label, word] = r.kind == Kind::loan ? std::pair{"transfer_rental", 0x1D0015u} : r.kind == Kind::contract ? std::pair{"transfer_contract", 0x1D0110u} : std::pair{"transfer_full", 0x28100B2u};
        s.part(c + "/transferArrow").label = label;
        s.part(c + "/transferArrow/transferTypeText").text = text(lib, word);
        s.part(c + "/emblem").label = r.from ? "emblem_default" : "emblem_blank";
        if (r.from) s.part(c + "/emblem/emblem_1").file = team_emblem(lib, *r.from, kNewsEmblem, Ground::light);
        s.part(c + "/emblem_2").file = team_emblem(lib, r.to, kNewsEmblem, Ground::light);
        s.part(c + "/item_overAllText").text = text(lib, 0x1901FD);
        s.part(c + "/item_ageText").text = text(lib, 0x1901FA);
        s.part(c + "/item_transferFeeText").text = text(lib, 0x1D00FE);
        s.part(c + "/value_overAllText").text = r.rating;
        s.part(c + "/value_ageText").text = r.age;
        s.part(c + "/value_transferFeeText").text = r.fee;
      }) {
  ui::headline(scene(), "main/window/headline", text(lib, by_price ? 0x1F006A : 0x1F0069), kNarrow);
}

}  // namespace pes::screens
