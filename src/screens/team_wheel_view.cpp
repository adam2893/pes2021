#include "screens/team_wheel_view.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "screens/emblems.h"
#include "screens/player_parts.h"

namespace pes::screens {
namespace {

const std::string kHome = "main/teamSelect/teamSelect_home", kWheel = kHome + "/window", kChoice = kWheel + "/page/choice", kPage = "main/window/page", kLeague = "main/window/page_league";
const std::string kLarge = kChoice + "/listItems_2/listItem_large/listItem", kPower = kChoice + "/teamPower/loaderSwf/main";
constexpr float kWidth = 702, kSmallEmblem = 53, kLargeEmblem = 258, kFlag = 42;
constexpr int kAbove = 4, kPlaces = 9;                  // of the small cards; the fifth place is the large one's
constexpr float kGaugeRoom = 320.04f;                   // a full bar is this much longer than its two ends
constexpr uint32_t kSquadList = 3932234, kOthers = 36765717;
constexpr float kCupEmblem = 120, kDivisionEmblem = 32;
constexpr const char* kCountries[] = {"nationalEurope", "nationalAfrica", "nationalNorthAmerica", "nationalLatinAmerica", "nationalAsia"};
constexpr const char* kClubs[] = {"clublEurope", "clubAfrica", "", "clubLatinAmerica", "clubAsia"};   // the first is misspelt in the game's files

std::string small(int place) { return kChoice + (place < kAbove ? "/listItems_0" : "/listItems_1") + "/listItem_" + std::to_string(place); }

std::string group_picture(const char* name, float width) { return std::string("common/render/symbol/other/emblemOther-") + name + (width > 256.5f ? "_ll.png" : "_l.png"); }
std::string flag_picture(uint32_t country, float width) {
  char name[16];
  std::snprintf(name, sizeof name, "flag_%03u", unsigned(country));
  return std::string("common/render/symbol/flag/") + name + (width <= 100 ? ".png" : width <= 256.5f ? "_l.png" : "_ll.png");
}

ui::Library& with(ui::Library& lib) {
  for (const char* p : {"general/teamSelectSingle", "parts/cmnTeamSelect"}) lib.open(std::string("common/menu/") + p + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

}  // namespace

TeamWheelView::TeamWheelView(ui::Library& lib, std::string title, std::string above, std::vector<Card> cards, size_t focus, uint32_t now)
    : lib_(with(lib)), cards_(std::move(cards)), focus_(std::min(focus, cards_.empty() ? 0 : cards_.size() - 1)), scene_(lib, "teamSelectSingle") {
  scene_.part("fullHDChecker").visible = false;
  scene_.part(kHome).movie = "cmnTeamSelect";
  ui::headline(scene_, kWheel + "/headline/headline", std::move(title), kWidth);
  scene_.part(kWheel + "/headline/headline/title").align = 1;
  scene_.part(kWheel + "/headline/leagueName").text = std::move(above);
  scene_.part(kChoice).label = scene_.part(kLarge).label = "state_select";
  scene_.part(kChoice).since = scene_.part(kLarge).since = now;
  scene_.part(kChoice + "/teamPower/loaderSwf").movie = "cmnTeamSelectTeamPower";
  scene_.part(kPower).label = "teamPower_active";
  scene_.part(kPower + "/info").label = "switch_gauge";
  scene_.part(kLarge + "/plate_1").label = "cursorOver";
  scene_.part(kLarge + "/plate_1").since = now;
  players({});
  show();
}

void TeamWheelView::players(const std::vector<Player>& best) {
  scene_.part("main/window").label = "switch_playerList";
  headline(kSquadList);
  scene_.part(kPage).label = best.size() > kPlayers ? "number_over" : "number_default";
  std::string over;
  if (best.size() > kPlayers) {
    over = lib_.text(kOthers).value_or("");
    if (const size_t at = over.find("%d"); at != over.npos) over.replace(at, 2, std::to_string(best.size() - kPlayers));
  }
  scene_.part(kPage + "/numOver").text = over;
  for (size_t i = 0; i < kPlayers; ++i) {
    const std::string c = kPage + "/c_player_" + std::to_string(i);
    scene_.part(c).visible = i < best.size();
    if (i >= best.size()) continue;
    position_icon(scene_, c + "/position", best[i].position);
    scene_.part(c + "/playerName").text = best[i].name;
  }
}

void TeamWheelView::league(const LeagueInfo& info) {
  scene_.part("main/window").label = "switch_leagueInfo";
  headline(kLeagueInfoTitle);
  for (size_t i = 0; i < kLeagueInfoCups; ++i) {
    ui::Part& cup = scene_.part(kLeague + "/compes/emblemCompe_" + std::to_string(i));
    cup.visible = i < info.cups.size();
    if (cup.visible) cup.file = competition_emblem(lib_, info.cups[i], kCupEmblem, Ground::dark);
  }
  scene_.part(kLeague + "/item_replacement/replacement").text = std::string(lib_.text(info.divisions ? kPromotionOn : kPromotionOff).value_or(""));
  static constexpr const char* kDivisions[] = {"leagueUpper", "leagueLower"};
  for (size_t i = 0; i < 2; ++i) {
    const std::string at = kLeague + "/item_" + kDivisions[i] + "/" + kDivisions[i];
    ui::Part& emblem = scene_.part(at + "_emblem");
    emblem.visible = scene_.part(at + "_name").visible = info.divisions.has_value();
    if (!info.divisions) continue;
    emblem.file = competition_emblem(lib_, (*info.divisions)[i].competition, kDivisionEmblem, Ground::dark);
    scene_.part(at + "_name").text = (*info.divisions)[i].name;
  }
}

void TeamWheelView::help(std::string text) {
  scene_.part("main/window").label = "switch_helpBox";
  headline(kLeagueInfoTitle);
  scene_.part("main/window/helpBox/text_help").text = std::move(text);
}

void TeamWheelView::nothing() { scene_.part("main/window").visible = false; }

void TeamWheelView::headline(uint32_t text) { scene_.part("main/window/headline/text_title").text = std::string(lib_.text(text).value_or("")); }

bool TeamWheelView::move(ui::Step step, uint32_t) {
  size_t to = focus_;
  if (step.direction == ui::Direction::up && to) --to;
  if (step.direction == ui::Direction::down && to + 1 < cards_.size()) ++to;
  if (to == focus_) return false;
  focus_ = to;
  show();
  return true;
}

void TeamWheelView::emblem(const std::string& at, const Card* card, float width) {
  using Kind = Card::Kind;
  const auto show = [&](const char* part, bool on, auto file) {
    ui::Part& p = scene_.part(at + "/emblem/" + part);
    p.visible = card && on;
    p.flat = width == kSmallEmblem;
    if (p.visible) p.file = file(card->number);
  };
  const auto is = [&](Kind kind) { return card && card->kind == kind; };
  scene_.part(at + "/emblem").label = card ? "emblem_on" : "emblem_off";
  show("emblem", is(Kind::team) || is(Kind::country), [&](uint32_t n) { return is(Kind::team) ? team_emblem(lib_, n, width, Ground::light) : flag_picture(n, width); });
  show("emblemCompe", is(Kind::competition), [&](uint32_t n) { return competition_emblem(lib_, n, width, Ground::light); });
  show("emblemEtc", is(Kind::countries) || is(Kind::clubs), [&](uint32_t n) { return group_picture((is(Kind::clubs) ? kClubs : kCountries)[std::min<size_t>(n, 4)], width); });
  const bool flag = card && card->country;
  scene_.part(at + "/emblem_country").label = flag ? "emblemCountry_on" : "emblemCountry_off";
  if (flag) scene_.part(at + "/emblem_country/emblemCountry").file = flag_picture(uint32_t(*card->country), kFlag);
  scene_.part(at + "/iconRatingUpdate").visible = false;
}

void TeamWheelView::show() {
  for (int place = 0; place < kPlaces; ++place) {
    if (place == kAbove) continue;
    const ptrdiff_t i = ptrdiff_t(focus_) + place - kAbove;
    const Card* card = i >= 0 && size_t(i) < cards_.size() ? &cards_[size_t(i)] : nullptr;
    const std::string at = small(place) + "/listItem";
    scene_.part(small(place)).visible = card != nullptr;
    if (!card) continue;
    scene_.part(small(place)).label = card->unavailable ? "selectable_off" : "selectable_on";
    scene_.part(at).label = "choice_default";
    scene_.part(at + "/plate/plate_color").label = (place - kAbove) % 2 ? "_color_1" : "_color_0";
    scene_.part(at + "/teamName_small/teamName").text = card->name;
    emblem(at, card, kSmallEmblem);
  }
  const Card* card = cards_.empty() ? nullptr : &cards_[focus_];
  scene_.part(kChoice + "/listItems_2/listItem_large").label = card && card->unavailable ? "selectable_off" : "selectable_on";
  scene_.part(kLarge + "/teamName/teamName").text = card ? card->name : "";
  emblem(kLarge, card, kLargeEmblem);
  const Strength* s = card && card->strength ? &*card->strength : nullptr;
  scene_.part(kChoice + "/teamPower").visible = s != nullptr;
  if (!s) return;
  static constexpr const char* kValues[] = {"FW_value", "MF_value", "DF_value"};
  for (size_t i = 0; i < s->lines.size(); ++i) {
    scene_.part(kPower + "/info/gauge/" + kValues[i]).text = std::to_string(s->lines[i]);
    const std::string gauge = kPower + "/info/gauge/gaugeTL_" + std::to_string(i);
    const float full = float(s->lines[i]) / 100;
    scene_.part(gauge).visible = full > 0;
    scene_.part(gauge + "/gaugeTL_1").widen = full;
    scene_.part(gauge + "/gaugeTL_2").move.first = -kGaugeRoom * (1 - full);
  }
  scene_.part(kPower + "/info/star").frame = 1 + uint32_t(s->stars * 2);   // one frame for every half star
}

}  // namespace pes::screens
