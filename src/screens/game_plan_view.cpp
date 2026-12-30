#include "screens/game_plan_view.h"

#include "screens/emblems.h"
#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/fade/singleLocatorMain", kWindow = kPage + "/window", kHead = kWindow + "/headline";
const std::string kPitchLeft = kWindow + "/locatorUpperPlateGameFieldLeft", kPitchMiddle = kWindow + "/locatorUpperPlateGameFieldCenter";
const std::string kRight = kWindow + "/locatorUpperPlateMemberList", kBottom = kWindow + "/locatorBottomPlate";
constexpr size_t kTiles = 5;

ui::Library& opened(ui::Library& lib) {
  for (const char* p : {"general/gamePlan", "general/gamePlanAnime"}) lib.open("common/menu/" + std::string(p) + ".bin");
  for (const char* p : {"/menu/system/cmnIcon.bin", "/menu/parts/cmnIconPositionGmPlan.bin", "/menu/parts/cmnIconPositionGmPlanPitch.bin"}) lib.open(lib.language() + p);
  return lib;
}

}  // namespace

GamePlanView::GamePlanView(ui::Library& lib, const Club& club, const std::string& title, uint32_t now) : born_(now), scene_(opened(lib), "gmPlanBase") {
  scene_.part("main/blind").visible = false;
  scene_.part("main/fade/homeLocatorMain").visible = scene_.part("main/fade/awayLocatorMain").visible = false;
  scene_.part(kPage).movie = "gmPlanMain";
  const auto boxes = scene_.boxes(0);
  pitch_ = boxes.at(kPitchLeft), field_ = boxes.at(kPitchLeft + "_area"), keeper_ = boxes.at(kPitchLeft + "_areaGK");
  const ui::Box emblem = boxes.at(kHead + "/emblem");
  scene_.part(kHead + "/emblem").file = team_emblem(lib, club.team, emblem.x1 - emblem.x0);
  scene_.part(kHead + "/teamHeadlineText").text = club.name;
  scene_.part(kHead + "/teamHeadlineTextManager").text = club.manager;
  scene_.part(kWindow + "/titleHeadline").label = "offLr";
  scene_.part(kWindow + "/titleHeadline/titleHeadlineText").text = title;
  scene_.part(kWindow + "/titleHeadlineB").visible = false;
}

std::pair<float, float> GamePlanView::point(size_t slot, std::array<uint8_t, 2> place) const {   // 0x1408ED270
  if (slot == 0) return {keeper_.x0 - pitch_.x0, keeper_.y0 - pitch_.y0};
  const float x = (float(place[1]) - 5) / 94, y = 1 - (float(place[0]) - 4) / 43;
  return {field_.x0 - pitch_.x0 + x * (field_.x1 - field_.x0), field_.y0 - pitch_.y0 + y * (field_.y1 - field_.y0)};
}

void GamePlanView::show_man(const std::string& at, size_t i, const Man& m, bool on_pitch) {
  const std::string n = "_" + std::to_string(i), name = at + "/gmPlanPartsName" + n, condition = at + "/gmPlanPartsCondition" + n, position = at + "/gmPlanPartsPosition" + n;
  scene_.part(at).visible = !m.name.empty();
  if (m.name.empty()) return;
  scene_.part(at + "/gmPlanPartsPenalty" + n).visible = scene_.part(at + "/gmPlanPartsLevel" + n).visible = false;
  ui::Part& words = scene_.part(name + (on_pitch ? "/pitchPlayerName" : "/subPlayerName"));
  words.text = m.name;
  words.squeeze_up_to = 45;                            // 0x140915D10
  words.scroll_since = born_ + 540, words.scroll_every = 801;   // 0x140916E90
  if (on_pitch) scene_.part(name + "/player/playerImage").file = m.picture;
  scene_.part(condition).visible = icons_ == Icons::condition;
  scene_.part(position).visible = icons_ == Icons::position;
  if (icons_ == Icons::condition) return;
  const std::string number = std::to_string(m.rating);
  if (on_pitch) {
    scene_.part(position).label = m.ability ? "setPlay" : "pitchFigure";
    scene_.part(position + "/cmnIconPositionGmPlan/overall").text = scene_.part(position + "/gmPlanPartsIconAbilityNumber/abilityNumber").text = number;
    if (m.ability) scene_.part(position + "/gmPlanPartsIconAbilityNumber").label = "abilityNumberBg_" + std::to_string(*m.ability);
  } else {
    scene_.part(position + "/overall").text = number;
  }
  position_icon(scene_, position + "/cmnIconPositionGmPlan", m.position);
}

void GamePlanView::pitch(const Pitch& p) {
  const std::string &at = p.middle ? kPitchMiddle : kPitchLeft, figure = at + "/parts";
  scene_.part(at).movie = "gmPlanPitchFigure";
  scene_.part(at).label = "multiFormationIcon_off";
  scene_.part(figure + "/gmPlanTeamSpirit").visible = scene_.part(figure + "/gmPlanTeamSpiritValue").visible = false;
  for (int i = 0; i < 3; ++i) scene_.part(figure + "/gmPlanSquareCursor_" + std::to_string(i)).visible = false;
  scene_.part(figure + "/gmPlanPitchFormation/formation").text = p.formation;
  for (size_t i = 0; i < p.men.size(); ++i) {
    const std::string man = figure + "/player_" + std::to_string(i);
    const auto [x, y] = point(i, p.places[i]);
    scene_.part(man).spot = {x, y, {}, 0};
    show_man(man, i, p.men[i], true);
    if (p.captain == i) scene_.part(figure + "/gmPlanPartsCaptain").spot = {x, y, {}, 0};
  }
  scene_.part(figure + "/gmPlanPartsCaptain").visible = p.captain.has_value();
}

void GamePlanView::bench(const std::vector<Man>& men) {
  scene_.part(kRight).movie = "gmPlanSubMember";
  scene_.part(kRight + "/separator").visible = false;
  scene_.part(kRight + "/text_0").visible = scene_.part(kRight + "/text_1").visible = false;
  for (size_t i = 0; i < kBench; ++i) show_man(kRight + "/player_" + std::to_string(i), i, i < men.size() ? men[i] : Man{}, false);
}

void GamePlanView::tiles(size_t focus, const std::string& words, uint32_t now) {
  static constexpr const char* kPictures[kTiles] = {"gmPlanIcon_0_0", "gmPlanIcon_1", "gmPlanIcon_2", "gmPlanIcon_3", "gmPlanIcon_4"};
  const std::string page = kBottom + "/main/window/page";
  bottom("gmPlanMainChoiceIconMenu");
  scene_.part(page).label = "setNumChoices_5";
  for (size_t i = 0; i < kTiles; ++i) {
    const std::string tile = page + "/iconBtn_" + std::to_string(i);
    scene_.part(tile + "/icon").label = kPictures[i];
    scene_.part(tile + "/multiFormationIcon").label = "tacticsPlan_off";
    scene_.part(tile + "/cmnIconNewMiddle").visible = false;
    ui::look(scene_, tile, i == focus, now);
  }
  scene_.part(page + "/text").text = words;
}

void GamePlanView::bottom(const char* movie) {
  ui::Part& place = scene_.part(kBottom);
  scene_.part(kWindow).label = std::string(movie) == "gmPlanMainChoiceSelectorSlider" ? "plate_mainSmall" : "plate_mainFull";
  if (place.movie == movie) return;
  place.movie = movie;
  if (place.movie != "gmPlanMainChoiceSelectorSlider") return;
  const std::string page = kBottom + "/window/page";
  const auto boxes = scene_.boxes(0);
  for (size_t i = 0; i < kRows; ++i) {
    const std::string row = page + "/choice_" + std::to_string(i);
    const ui::Box room = boxes.at(row + "/selector");
    ui::selector_room(scene_, row + "/selector", room.x1 - room.x0);
    ui::slider_room(scene_, row + "/slider", room.x1 - room.x0);
    ui::jump_room(scene_, row + "/selectorJump", room.x1 - room.x0);
    scene_.part(row + "/cmnIconNew").visible = scene_.part(row + "/textExtra").visible = false;
  }
}

void GamePlanView::rows(const std::vector<Row>& rows, const ui::ListFocus& at, uint32_t now) {
  bottom("gmPlanMainChoiceSelectorSlider");
  const std::string page = kBottom + "/window/page";
  for (size_t i = 0; i < kRows; ++i) {
    const std::string c = page + "/choice_" + std::to_string(i);
    const size_t n = at.first + i;
    scene_.part(c).visible = n < rows.size();
    if (n >= rows.size()) continue;
    const Row& r = rows[n];
    const bool here = n == at.focus;
    using Kind = Row::Kind;
    scene_.part(c).label = r.sign ? "tactics" : r.kind == Kind::plain ? "normal" : r.kind == Kind::bar ? "slider" : "selector";
    scene_.part(c).alpha = r.enabled ? std::nullopt : std::optional(ui::kUnavailable);
    ui::look(scene_, c + "/plate", here, now);
    for (int k = 0; k < 9; ++k) scene_.part(c + "/plate/plate_slice_/plate_slice_" + std::to_string(k)).label = n % 2 ? "color_1" : "color_0";
    scene_.part(c + "/text").text = r.name;
    if (r.sign) scene_.part(c + "/tacticsIcon").label = std::array{"tacticsIcon_offence1", "tacticsIcon_offence2", "tacticsIcon_defence1", "tacticsIcon_defence2"}.at(size_t(*r.sign));
    scene_.part(c + "/selector").visible = r.kind == Kind::choice;
    scene_.part(c + "/slider").visible = r.kind == Kind::bar;
    scene_.part(c + "/selectorJump").visible = r.kind == Kind::opens;
    scene_.part(c + "/selector/main/text").text = scene_.part(c + "/selectorJump/main/text").text = r.value;
    for (const char* words : {"/text", "/selector/main/text", "/selectorJump/main/text"}) scene_.part(c + words).text_colour = ui::look_colour(here);
    ui::look_arrows(scene_, c + "/selector", here, now);
    ui::look_arrows(scene_, c + "/slider", here, now);
    ui::look_jump(scene_, c + "/selectorJump", here, now);
    if (r.kind == Kind::bar) scene_.part(c + "/slider").bar = ui::Part::Bar{.value = double(r.at), .most = double(r.most), .stepped = true};
  }
  ui::scroll_bar(scene_, page + "/scroll", rows.size(), kRows, at.first);
}

void GamePlanView::instructions(const std::array<std::string, 7>& words) {
  static constexpr const char* kValues[] = {"attackingType", "buildUp", "attackingArea", "positioning", "defensiveType", "containmentArea", "pressuring"};
  scene_.part(kRight).movie = "gmPlanSubConcept";
  for (size_t i = 0; i < words.size(); ++i) scene_.part(kRight + "/" + kValues[i] + "_value").text = words[i];
}

void GamePlanView::moving_picture(const std::string& movie, const std::string& title, const std::string& words, uint32_t now) {
  ui::Part& picture = scene_.part(kPitchLeft + "Anime");
  if (picture.movie != movie) picture.movie = movie, picture.since = now;
  scene_.part(kRight).movie = "gmPlanSubAnimeHelp";
  scene_.part(kRight + "/main").label = "animeHelp_on";
  scene_.part(kRight + "/main/listHeader/tacticsName").text = title;
  scene_.part(kRight + "/main/listHeader/animeHelp").text = words;
}

}  // namespace pes::screens
