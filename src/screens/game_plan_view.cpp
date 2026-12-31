#include "screens/game_plan_view.h"

#include <algorithm>
#include <iterator>

#include "screens/emblems.h"
#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/fade/singleLocatorMain", kWindow = kPage + "/window", kHead = kWindow + "/headline";
const std::string kPitchLeft = kWindow + "/locatorUpperPlateGameFieldLeft", kPitchMiddle = kWindow + "/locatorUpperPlateGameFieldCenter";
const std::string kRight = kWindow + "/locatorUpperPlateMemberList", kBottom = kWindow + "/locatorBottomPlate";
constexpr size_t kTiles = 5;
constexpr int kDark = 0;                               // a colour of the texts' palette
constexpr std::pair<float, float> kPitchHand{33.5f, -1}, kBenchHand{471, 17};   // the hand beside a man of the pitch and of the list, measured

ui::Library& opened(ui::Library& lib) {
  for (const char* p : {"general/gamePlan", "general/gamePlanAnime", "parts/cmnParamChangeArrow", "parts/cmnParamArrow", "parts/playerGraph"}) lib.open("common/menu/" + std::string(p) + ".bin");
  for (const char* p : {"/menu/system/cmnIcon.bin", "/menu/parts/cmnIconPositionGmPlan.bin", "/menu/parts/cmnIconPositionGmPlanPitch.bin"}) lib.open(lib.language() + p);
  return lib;
}

}  // namespace

GamePlanView::GamePlanView(ui::Library& lib, const Club& club, const std::string& title, uint32_t now) : lib_(lib), born_(now), scene_(opened(lib), "gmPlanBase") {
  scene_.part("main/blind").visible = false;
  scene_.part("main/fade/homeLocatorMain").visible = scene_.part("main/fade/awayLocatorMain").visible = false;
  scene_.part(kPage).movie = "gmPlanMain";
  const auto boxes = scene_.boxes(0);
  pitch_ = boxes.at(kPitchLeft), field_ = boxes.at(kPitchLeft + "_area"), keeper_ = boxes.at(kPitchLeft + "_areaGK"), window_ = boxes.at(kWindow);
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
  middle_ = p.middle, places_ = p.places;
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
  place.alpha = 1;                                       // the layout's own is see-through: it only marks the place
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

void GamePlanView::judged(const Judged& left, const std::optional<Judged>& right) {   // 0x140910490
  bottom("gmPlanPlayerDetailFrame");
  const std::string group = kBottom + "/main/window/playerInfoGroup";
  scene_.part(kBottom + "/main/window/plate").visible = false;
  // As the captures show it: 3 lower than in the layout and with dark words.
  scene_.part(group).move = {0, 3};
  for (const char* letters : {"SHT", "PAS", "PHY", "DEF", "SPD", "DRI"}) scene_.part(group + "/playerGraph/main/text_" + letters).text_colour = kDark;
  for (int i = 0; i < 2; ++i) {
    const std::string at = group + "/playerInfo_" + std::to_string(i), info = at + "/playerInfoParam", set = info + "/playerInfoParamSet", face = at + "/playerInfoFace";
    const Judged* m = i == 0 ? &left : right ? &*right : nullptr;
    scene_.part(at).visible = m != nullptr;
    if (!m) continue;
    scene_.part(info).label = "scene_usual";
    scene_.part(info + "/playerName").text = m->name;
    scene_.part(info + "/iconAbsence").visible = scene_.part(info + "/suspension").visible = false;
    position_icon(scene_, set + "/iconPosition_0", m->position);
    for (const std::string& words : {info + "/playerName", set + "/overall_0", set + "/overall_1"}) scene_.part(words).text_colour = kDark;
    scene_.part(set + "/overall_0").text = std::to_string(m->rating);
    scene_.part(set + "/iconPosition_1").visible = scene_.part(set + "/cmnParamArrow").visible = m->new_position.has_value();
    if (m->new_position) {
      position_icon(scene_, set + "/iconPosition_1", *m->new_position);
      scene_.part(set + "/cmnParamArrow/main").label = m->new_rating > m->rating ? "paramArrow_up" : m->new_rating < m->rating ? "paramArrow_down" : "paramArrow_keep";
    }
    scene_.part(set + "/overall_1").text = m->new_position ? std::to_string(m->new_rating) : "-";
    scene_.part(face + "/player/player").file = m->picture;
    scene_.part(face).label = "staminaGauge_on";
    scene_.part(set + "/cmnParamChangeArrow").dye = ui::Colour{0, 0, 0, 255};
    scene_.part(face + "/gauge/gauge_bar").tint = ui::Colour{0, 255, 191, 255};
    scene_.part(face + "/gauge/gauge_bar").widen = float(m->stamina);
  }
  player_graph(scene_, group + "/playerGraph/main", left.graph, right ? std::optional(right->graph) : std::nullopt);
}

void GamePlanView::choosing(const Choosing& c, uint32_t now) {
  const std::string at = middle_ ? kPitchMiddle : kPitchLeft, men = at + "/window/mainPlayer", list = at + "/window/page_1", hand = kPitchLeft + "Anime";
  if (!choosing_) {
    choosing_.emplace(lib_, "gmPlanBase");
    choosing_->part("main/blind").visible = false;
    choosing_->part("main/fade/homeLocatorMain").visible = choosing_->part("main/fade/awayLocatorMain").visible = false;
    choosing_->part(kPage).movie = "gmPlanMain";
    for (const char* own : {"/plateHeadline", "/headline", "/plateListHeader", "/titleHeadline", "/titleHeadlineB", "/plate"}) choosing_->part(kWindow + own).visible = false;
    choosing_->part(at).movie = "gmPlanMainChoiceSubstitution";
    choosing_->part(at + "/window/shadowLine").visible = false;
  }
  ui::Scene& s = *choosing_;
  if (middle_) s.part(list).visible = false;
  static constexpr const char* kFrames[] = {"none", "selected", "changeable"};
  const auto framed = [&](const std::string& cursor, Frame f) {
    ui::Part& p = s.part(cursor + "/main");
    if (p.label != "_animeLoop") p.label = "_animeLoop", p.since = now;
    for (const char* half : {"/main/cursor_0", "/main/cursor_1"}) s.part(cursor + half).label = kFrames[size_t(f)];
  };
  for (size_t i = 0; i < places_.size(); ++i) {
    const std::string choice = men + "/choice_" + std::to_string(i);
    const auto [x, y] = point(i, places_[i]);
    s.part(choice).spot = {x, y, {}, 0};
    framed(choice + "/gmPlanSquareCursor", c.pitch[i]);
  }
  for (size_t i = 0; i < kBench; ++i) framed(list + "/choice_" + std::to_string(i) + "/gmPlanSquareCursorMini", c.bench[i]);
  ui::scroll_bar(s, list + "/scroll", c.men, kBench, c.first);
  // 0x1408ED060: a place is as wide as the part for the field players is for the places it holds; what touches the edge of the pitch goes on to its end.
  s.part(men).label = c.keeper ? "maskGK_on" : "maskGK_off";
  const float across = (field_.x1 - field_.x0) / 94, along = (field_.y1 - field_.y0) / 43, left = field_.x0 - pitch_.x0 - 5.5f * across, top = field_.y0 - pitch_.y0 - 0.5f * along;
  for (size_t i = 0; i < 13; ++i) {
    ui::Part& panel = s.part(men + "/areaPanel_" + std::to_string(i));
    panel.visible = i < c.dark.size();
    if (!panel.visible) continue;
    const Zone& z = c.dark[i];
    const float x0 = z.across0 == 0 ? 0 : left + float(z.across0) * across, x1 = z.across1 == 104 ? pitch_.x1 - pitch_.x0 : left + float(z.across1 + 1) * across;
    const float y0 = z.depth1 == 47 ? 0 : top + float(47 - z.depth1) * along, y1 = z.depth0 == 0 ? pitch_.y1 - pitch_.y0 : top + float(48 - z.depth0) * along;
    panel.label = "playLevel_1";
    panel.spot = {x0, y0, {}, 0};
    panel.widen = (x1 - x0) / (pitch_.x1 - pitch_.x0), panel.stretch = (y1 - y0) / (pitch_.y1 - pitch_.y0);   // the layout has it as large as the pitch
  }
  ui::Part& pointer = s.part(hand);
  pointer.visible = c.hand.has_value();
  if (!c.hand) return;
  static constexpr const char* kHands[] = {"memberChange_NG", "memberChange_OK", "gmPlanPointer_0", "gmPlanPointer_1", "gmPlanPointer_2"};
  pointer.movie = "gmPlanPointer";
  const auto [px, py] = c.on_bench ? std::pair(kBenchHand.first, kBenchHand.second + 42 * float(c.at)) : point(c.at, places_[c.at]);
  pointer.spot = {pitch_.x0 - window_.x0 + px + (c.on_bench ? 0 : kPitchHand.first), pitch_.y0 - window_.y0 + py + (c.on_bench ? 0 : kPitchHand.second), {}, 0};
  s.part(hand + "/main/pointer").label = kHands[size_t(*c.hand)];
  s.part(hand + "/main").label = c.hint.empty() ? "padDescription_off" : "padDescription_on";
  s.part(hand + "/main/hold/decide_action").text = c.hint;
}

std::vector<ui::Box> GamePlanView::choices(size_t rows) const {   // sizes: the layout's own of gmPlanMainChoiceSubstitution
  std::vector<ui::Box> all;
  for (size_t i = 0; i < places_.size(); ++i) {
    const auto [x, y] = point(i, places_[i]);
    all.push_back({x - 37.5f, y - 43.5f, x + 37.5f, y + 43.5f});
  }
  for (size_t i = 0; i < rows; ++i) all.push_back({504, 8 + 42 * float(i), 580, 48 + 42 * float(i)});
  return all;
}

ui::DrawList GamePlanView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out = scene_.draw(now, report);
  if (!choosing_) return out;
  ui::DrawList below, above;
  for (ui::Draw& d : choosing_->draw(now, report)) (d.node.find("/areaPanel_") != std::string::npos || d.mask != ui::Mask::none ? below : above).push_back(std::move(d));
  const auto men = std::find_if(out.begin(), out.end(), [](const ui::Draw& d) { return d.node.find("/parts/") != std::string::npos; });
  out.insert(men, std::make_move_iterator(below.begin()), std::make_move_iterator(below.end()));
  out.insert(out.end(), std::make_move_iterator(above.begin()), std::make_move_iterator(above.end()));
  return out;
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
