#include "screens/team_wheel_view.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "screens/emblems.h"
#include "screens/player_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/window/page", kLeague = "main/window/page_league";
const std::string kChoice = "/window/page/choice", kLarge = kChoice + "/listItems_2/listItem_large/listItem", kPower = kChoice + "/teamPower/loaderSwf/main";   // in the wheel's place
constexpr float kWidth = 702, kSmallEmblem = 53, kLargeEmblem = 258, kFlag = 42;
constexpr ui::Colour kPlain{14, 14, 14, 255};           // the name on a large card that is not operated
constexpr int kAbove = 4, kPlaces = 9;                  // of the small cards; the fifth place is the large one's
constexpr float kGaugeRoom = 320.04f;                   // a full bar is this much longer than its two ends
constexpr uint32_t kSquadList = 3932234, kOthers = 36765717;
constexpr float kCupEmblem = 120, kDivisionEmblem = 32;
constexpr const char* kCountries[] = {"nationalEurope", "nationalAfrica", "nationalNorthAmerica", "nationalLatinAmerica", "nationalAsia"};
constexpr const char* kClubs[] = {"clublEurope", "clubAfrica", "", "clubLatinAmerica", "clubAsia"};   // the first is misspelt in the game's files

std::string small(const std::string& wheel, int place) { return wheel + kChoice + (place < kAbove ? "/listItems_0" : "/listItems_1") + "/listItem_" + std::to_string(place); }

std::string group_picture(const char* name, float width) { return std::string("common/render/symbol/other/emblemOther-") + name + (width > 256.5f ? "_ll.png" : "_l.png"); }

ui::Library& with(ui::Library& lib) {
  for (const char* p : {"general/teamSelectSingle", "general/teamSelectMatch", "parts/cmnTeamSelect", "parts/cmnIconListSaveEdit"}) lib.open(std::string("common/menu/") + p + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

}  // namespace

void TeamWheel::fill(ui::Scene& scene, std::string place, std::string title, std::string above, std::vector<Card> cards, size_t focus, uint32_t now) {
  place_ = std::move(place);
  cards_ = std::move(cards);
  focus_ = std::min(focus, cards_.empty() ? 0 : cards_.size() - 1);
  const std::string head = place_ + "/window/headline";
  scene.part(place_).movie = "cmnTeamSelect";
  ui::headline(scene, head + "/headline", std::move(title), kWidth);
  scene.part(head + "/headline/title").align = 1;
  scene.part(head + "/leagueName").text = std::move(above);
  scene.part(place_ + kChoice).label = scene.part(place_ + kLarge).label = "state_select";
  scene.part(place_ + kChoice).since = scene.part(place_ + kLarge).since = now;
  scene.part(place_ + kChoice + "/teamPower/loaderSwf").movie = "cmnTeamSelectTeamPower";
  scene.part(place_ + kPower).label = "teamPower_active";
  scene.part(place_ + kPower + "/info").label = "switch_gauge";
  active(scene, true, now);
  show(scene);
}

void TeamWheel::active(ui::Scene& scene, bool is, uint32_t now) {
  ui::look(scene, place_ + kLarge + "/plate_1", is, now);
  scene.part(place_ + kLarge + "/teamName").dye = is ? std::nullopt : std::optional(kPlain);
}

void TeamWheel::ready(ui::Scene& scene, bool is, uint32_t now) {
  for (const std::string& part : {kChoice, kLarge}) {
    ui::Part& p = scene.part(place_ + part);
    p.label = is ? "state_select_to_ready" : "state_ready_to_select";
    p.since = now;
  }
}

TeamPairView::TeamPairView(ui::Library& lib) : scene_(with(lib), "teamSelectMatch") {}

void TeamPairView::fill(Side side, std::string title, std::string above, std::vector<TeamWheel::Card> cards, size_t focus, uint32_t now) {
  wheels_[side].fill(scene_, side == home ? "main/main/teamSelect_home" : "main/main/teamSelect_away", std::move(title), std::move(above), std::move(cards), focus, now);
}

TeamWheelView::TeamWheelView(ui::Library& lib, std::string title, std::string above, std::vector<Card> cards, size_t focus, uint32_t now)
    : lib_(with(lib)), scene_(lib, "teamSelectSingle") {
  scene_.part("fullHDChecker").visible = false;
  wheel_.fill(scene_, "main/teamSelect/teamSelect_home", std::move(title), std::move(above), std::move(cards), focus, now);
  players({});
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

bool TeamWheel::move(ui::Scene& scene, ui::Step step) {
  size_t to = focus_;
  if (step.direction == ui::Direction::up && to) --to;
  if (step.direction == ui::Direction::down && to + 1 < cards_.size()) ++to;
  if (to == focus_) return false;
  focus_ = to;
  show(scene);
  return true;
}

void TeamWheel::emblem(ui::Scene& scene, const std::string& at, const Card* card, float width) {
  using Kind = Card::Kind;
  const auto show = [&](const char* part, bool on, auto file) {
    ui::Part& p = scene.part(at + "/emblem/" + part);
    p.visible = card && on;
    p.flat = width == kSmallEmblem;
    if (p.visible) p.file = file(card->number);
  };
  const auto is = [&](Kind kind) { return card && card->kind == kind; };
  scene.part(at + "/emblem").label = card ? "emblem_on" : "emblem_off";
  show("emblem", is(Kind::team) || is(Kind::country), [&](uint32_t n) { return is(Kind::team) ? team_emblem(scene.library(), n, width, Ground::light) : flag_picture(n, width); });
  show("emblemCompe", is(Kind::competition), [&](uint32_t n) { return competition_emblem(scene.library(), n, width, Ground::light); });
  show("emblemEtc", is(Kind::countries) || is(Kind::clubs) || is(Kind::classics) || is(Kind::stored), [&](uint32_t n) {
    return is(Kind::stored) ? std::string() : group_picture(is(Kind::classics) ? "classic" : (is(Kind::clubs) ? kClubs : kCountries)[std::min<size_t>(n, 4)], width);
  });
  scene.part(at + "/emblem/emblemEtc").picture = is(Kind::stored) ? width == kSmallEmblem ? "cmnIconListSaveEdit_1" : "cmnIconListSaveEdit_0" : "";
  const bool flag = card && card->country;
  scene.part(at + "/emblem_country").label = flag ? "emblemCountry_on" : "emblemCountry_off";
  if (flag) scene.part(at + "/emblem_country/emblemCountry").file = flag_picture(uint32_t(*card->country), kFlag);
  scene.part(at + "/iconRatingUpdate").visible = false;
}

void TeamWheel::show(ui::Scene& scene) {
  const std::string choice = place_ + kChoice, large = place_ + kLarge, power = place_ + kPower;
  for (int place = 0; place < kPlaces; ++place) {
    if (place == kAbove) continue;
    const ptrdiff_t i = ptrdiff_t(focus_) + place - kAbove;
    const Card* card = i >= 0 && size_t(i) < cards_.size() ? &cards_[size_t(i)] : nullptr;
    const std::string at = small(place_, place) + "/listItem";
    scene.part(small(place_, place)).visible = card != nullptr;
    if (!card) continue;
    scene.part(small(place_, place)).label = card->unavailable ? "selectable_off" : "selectable_on";
    scene.part(at).label = "choice_default";
    scene.part(at + "/plate/plate_color").label = (place - kAbove) % 2 ? "_color_1" : "_color_0";
    scene.part(at + "/teamName_small/teamName").text = card->name;
    emblem(scene, at, card, kSmallEmblem);
  }
  const Card* card = cards_.empty() ? nullptr : &cards_[focus_];
  scene.part(choice + "/listItems_2/listItem_large").label = card && card->unavailable ? "selectable_off" : "selectable_on";
  scene.part(large + "/teamName/teamName").text = card ? card->name : "";
  emblem(scene, large, card, kLargeEmblem);
  const Strength* s = card && card->strength ? &*card->strength : nullptr;
  scene.part(choice + "/teamPower").visible = s != nullptr;
  if (!s) return;
  static constexpr const char* kValues[] = {"FW_value", "MF_value", "DF_value"};
  for (size_t i = 0; i < s->lines.size(); ++i) {
    scene.part(power + "/info/gauge/" + kValues[i]).text = std::to_string(s->lines[i]);
    const std::string gauge = power + "/info/gauge/gaugeTL_" + std::to_string(i);
    const float full = float(s->lines[i]) / 100;
    scene.part(gauge).visible = full > 0;
    scene.part(gauge + "/gaugeTL_1").widen = full;
    scene.part(gauge + "/gaugeTL_2").move.first = -kGaugeRoom * (1 - full);
  }
  scene.part(power + "/info/star").frame = 1 + uint32_t(s->stars * 2);   // one frame for every half star
}

}  // namespace pes::screens
