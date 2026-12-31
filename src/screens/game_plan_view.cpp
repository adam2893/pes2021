#include "screens/game_plan_view.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "screens/emblems.h"
#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/fade/singleLocatorMain", kWindow = kPage + "/window", kHead = kWindow + "/headline";
const std::string kPitchLeft = kWindow + "/locatorUpperPlateGameFieldLeft", kPitchMiddle = kWindow + "/locatorUpperPlateGameFieldCenter";
const std::string kRight = kWindow + "/locatorUpperPlateMemberList", kBottom = kWindow + "/locatorBottomPlate";
const std::string kFormationName = kWindow + "/locatorUpperPlate";
constexpr float kHeadHeight = 182;                         // of the club's head and the title
constexpr std::pair<float, float> kPitchHand{33.5f, -1}, kBenchHand{471, 17};   // the hand beside a man of the pitch and of the list, measured

constexpr float kLinePitch = 42;                            // of the texts that go over several lines
std::vector<std::string> wrapped(ui::Library& lib, const std::string& text, const ui::Box& room) {
  ui::TextStyle style;
  style.wrap = true;
  return ui::wrapped_lines(text, room.x1 - room.x0, style, [&](int n) { return lib.font(n); });
}
size_t count_lines(ui::Library& lib, const std::string& text, const ui::Box& room) { return wrapped(lib, text, room).size(); }

ui::Library& opened(ui::Library& lib) {
  for (const char* p : {"general/gamePlan", "general/gamePlanAnime", "parts/cmnParamChangeArrow", "parts/cmnIconNew", "parts/cmnIconNewLarge", "parts/cmnParamArrow", "parts/playerGraph"}) lib.open("common/menu/" + std::string(p) + ".bin");
  for (const char* p : {"/menu/system/cmnIcon.bin", "/menu/parts/cmnIconPositionGmPlan.bin", "/menu/parts/cmnIconPositionGmPlanPitch.bin"}) lib.open(lib.language() + p);
  return lib;
}

// The frame with the page at its place. The layout has three places; every page is made for the one that stands alone.
ui::Scene framed(ui::Library& lib, Board board) {
  ui::Scene s(opened(lib), "gmPlanBase");
  if (board != Board::alone) {
    const auto boxes = s.boxes(0);
    s.part(kPage).move = {boxes.at(board == Board::left ? "main/fade/homeLocatorMain" : "main/fade/awayLocatorMain").x0 - boxes.at(kPage).x0, 0};
  }
  s.part("main/blind").visible = false;
  s.part("main/fade/homeLocatorMain").visible = s.part("main/fade/awayLocatorMain").visible = false;
  return s;
}

// Lines in the middle of the whole lines that their place has; four fifths of a line count as one (0x140E28580).
float above_lines(const ui::Box& room, size_t lines, float pitch) { return std::round(std::max(0.0f, std::floor((room.y1 - room.y0) / pitch + 0.2f) - float(lines)) * pitch / 2); }

// Where what lies over the page stands.
ui::Place below_head(ui::Library& lib, Board board) {
  const ui::Box page = framed(lib, board).boxes(20).at(kPage);
  return {page.x0, page.y0 + kHeadHeight, 1};
}

}  // namespace

GamePlanView::GamePlanView(ui::Library& lib, const Club& club, const std::string& title, uint32_t now, Board board) : board_(board), lib_(lib), born_(now), scene_(framed(lib, board)) {
  scene_.part(kPage).movie = "gmPlanMain";
  const auto boxes = scene_.boxes(20);                    // the page has come in from the right by then
  pitch_ = boxes.at(kPitchLeft), field_ = boxes.at(kPitchLeft + "_area"), keeper_ = boxes.at(kPitchLeft + "_areaGK"), window_ = boxes.at(kWindow), upper_ = boxes.at(kWindow + "/locatorUpperPlate");
  middle_x_ = boxes.at(kPitchMiddle).x0 - pitch_.x0;
  moving_ = {boxes.at(kPitchLeft + "Anime").x0 - pitch_.x0, boxes.at(kPitchLeft + "Anime").y0 - pitch_.y0};
  const ui::Box emblem = boxes.at(kHead + "/emblem");
  scene_.part(kHead + "/emblem").file = team_emblem(lib, club.team, emblem.x1 - emblem.x0);
  scene_.part(kHead + "/teamHeadlineText").text = club.name;
  scene_.part(kHead + "/teamHeadlineTextManager").text = club.manager;
  scene_.part(kWindow + "/titleHeadline").label = "offLr";
  scene_.part(kWindow + "/titleHeadline/titleHeadlineText").text = title;
  scene_.part(kWindow + "/titleHeadlineB").visible = false;
}

void GamePlanView::title(const std::string& words) { scene_.part(kWindow + "/titleHeadline/titleHeadlineText").text = words; }

std::pair<float, float> GamePlanView::point(size_t slot, Place place) const {   // 0x1408ED270
  if (slot == 0) return {keeper_.x0 - pitch_.x0, keeper_.y0 - pitch_.y0};
  const float x = (place[1] - 5) / 94, y = 1 - (place[0] - 4) / 43;
  return {field_.x0 - pitch_.x0 + x * (field_.x1 - field_.x0), field_.y0 - pitch_.y0 + y * (field_.y1 - field_.y0)};
}

GamePlanView::Place GamePlanView::moved(Place from, float right, float down) const {
  return {std::clamp(from[0] - down * 43 / (field_.y1 - field_.y0), 4.0f, 47.0f), std::clamp(from[1] + right * 94 / (field_.x1 - field_.x0), 5.0f, 99.0f)};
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
  if (icons_ == Icons::condition) {
    ui::Part& icon = scene_.part(condition + "/iconCondition");
    if (on_pitch) icon.movie = "gmPlanPartsIconCondition", icon.label = "condition_" + std::to_string(m.condition);
    else icon.picture = "cmnIconCondition-" + std::to_string(m.condition);
    ui::Part& bar = scene_.part(condition + "/gauge_bar");
    bar.tint = ui::Colour{0, 255, 191, 255};
    bar.widen = float(m.stamina);
    if (!on_pitch) scene_.part(condition + "/iconAbsence").visible = scene_.part(condition + "/cmnIconRatingUpdate").visible = false;
    return;
  }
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
  scene_.part(at).label = p.fluid && p.fluid->stacked ? "multiFormationIcon_" + std::to_string(p.fluid->shown) : "multiFormationIcon_off";
  ui::Part& name = scene_.part(kFormationName);
  name.movie = p.fluid ? "gmPlanMainTacticsName" : "";
  name.move = {pitch_.x0 - upper_.x0 + (p.middle ? middle_x_ : 0), pitch_.y0 - upper_.y0};
  name.alpha = 1;
  if (p.fluid) {
    scene_.part(kFormationName + "/tactics").label = p.fluid->turns ? "changableFormation_on" : "changableFormation_off";
    scene_.part(kFormationName + "/tactics/tacticsNameText").text = p.fluid->name;
    scene_.part(kFormationName + "/tactics/indicator").label = p.fluid->turns ? "pageIcon_" + std::to_string(p.fluid->shown) : "pageIcon_none";
  }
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

void GamePlanView::tiles(size_t focus, const std::string& words, uint32_t now, std::optional<size_t> preset, bool look, Guide guide, bool fresh) {
  std::vector<std::string> pictures{"gmPlanIcon_0_" + std::to_string(preset ? *preset + 1 : 0), "gmPlanIcon_1", "gmPlanIcon_2", "gmPlanIcon_3", "gmPlanIcon_4"};
  if (look) pictures.resize(3), pictures[1] = "gmPlanIcon_8";
  tile_row(pictures, focus, words, now, preset.has_value(), guide);
  scene_.part(kBottom + "/main/window/page/iconBtn_0/cmnIconNewMiddle").visible = fresh;
}
void GamePlanView::simple_tiles(size_t focus, const std::string& words, uint32_t now) { tile_row({"gmPlanIcon_1", "gmPlanIcon_5", "gmPlanIcon_7"}, focus, words, now, false); }

void GamePlanView::tile_row(const std::vector<std::string>& pictures, size_t focus, const std::string& words, uint32_t now, bool presets, Guide guide) {
  const std::string page = kBottom + "/main/window/page";
  bottom("gmPlanMainChoiceIconMenu");
  scene_.part(page).label = "setNumChoices_" + std::to_string(pictures.size());
  for (size_t i = 0; i < pictures.size(); ++i) {
    const std::string tile = page + "/iconBtn_" + std::to_string(i);
    scene_.part(tile + "/icon").label = pictures[i];
    const bool turns = i == 0 && presets && focus == 0 && guide != Guide::past;
    scene_.part(tile).alpha = guide == Guide::none || i == focus ? std::nullopt : std::optional(ui::kUnavailable);
    scene_.part(tile + "/multiFormationIcon").label = turns ? "tacticsPlan_on" : "tacticsPlan_off";
    if (turns) for (const char* arrow : {"/multiFormationIcon/arrowUp", "/multiFormationIcon/arrowDown"}) ui::look(scene_, tile + arrow + "/flip/state/arrow", guide != Guide::rests, now);
    scene_.part(tile + "/multiFormationIcon/arrowDown/flip").label = "flip_down";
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
    scene_.part(row + "/textExtra").visible = false;
  }
}

namespace {

// The frame of one or two men: in the group below the pitch or at the head of the pages about them, each with its layout's own colours.
void two_men(ui::Scene& s, const std::string& group, const GamePlanView::Judged& left, const GamePlanView::Judged* right) {   // 0x140910490
  for (const char* letters : {"SHT", "PAS", "PHY", "DEF", "SPD", "DRI"}) s.part(group + "/playerGraph/main/text_" + letters).alpha = 0.6f;
  for (int i = 0; i < 2; ++i) {
    const std::string at = group + "/playerInfo_" + std::to_string(i), info = at + "/playerInfoParam", set = info + "/playerInfoParamSet", face = at + "/playerInfoFace";
    const GamePlanView::Judged* m = i == 0 ? &left : right;
    s.part(at).visible = m != nullptr;
    if (!m) continue;
    s.part(info).label = "scene_usual";
    s.part(info + "/playerName").text = m->name;
    s.part(info + "/iconAbsence").visible = s.part(info + "/suspension").visible = false;
    position_icon(s, set + "/iconPosition_0", m->position);
    s.part(set + "/overall_0").text = std::to_string(m->rating);
    s.part(set + "/iconPosition_1").visible = s.part(set + "/cmnParamArrow").visible = m->new_position.has_value();
    if (m->new_position) {
      position_icon(s, set + "/iconPosition_1", *m->new_position);
      s.part(set + "/cmnParamArrow/iconStatus").label = m->new_rating > m->rating ? "paramArrow_up" : m->new_rating < m->rating ? "paramArrow_down" : "paramArrow_keep";
    }
    s.part(set + "/overall_1").text = m->new_position ? std::to_string(m->new_rating) : "-";
    s.part(face + "/player/player").file = m->picture;
    s.part(face).label = "staminaGauge_on";
    s.part(face + "/gauge/gauge_bar").tint = ui::Colour{0, 255, 191, 255};
    s.part(face + "/gauge/gauge_bar").widen = float(m->stamina);
  }
  player_graph(s, group + "/playerGraph/main", left.graph, right ? std::optional(right->graph) : std::nullopt);
}

}  // namespace

void GamePlanView::judged(const Judged& left, const std::optional<Judged>& right) {
  bottom("gmPlanPlayerInfo");
  two_men(scene_, kBottom + "/main/window/playerInfoGroup", left, right ? &*right : nullptr);
}

void GamePlanView::question(const std::string& text, const std::array<std::string, 2>& answers, size_t focus, uint32_t now) {
  bottom("gmPlanConfirmationButton");
  const std::string page = kBottom + "/window/page";
  scene_.part(page).label = "numBtns_2";
  scene_.part(page + "/text").text = text;
  scene_.part(page + "/btnsOne").visible = false;
  for (size_t i = 0; i < 2; ++i) {
    const std::string side = i == 0 ? "L" : "R", button = page + "/btnsTwo/two" + side;
    ui::Part& words = scene_.part(button + "/twoText" + side);
    words.text = answers[i];
    words.text_colour = ui::look_colour(i == focus);
    ui::look(scene_, button + "/plate", i == focus, now);
  }
}

std::string GamePlanView::upper_page(const char* movie) {
  scene_.part(kPitchLeft).visible = scene_.part(kRight).visible = scene_.part(kBottom).visible = false;
  const std::string at = kWindow + "/locatorUpperPlate";
  scene_.part(at).movie = movie;
  scene_.part(at).alpha = 1;
  return at;
}

void GamePlanView::help_list(const std::vector<std::string>& lines, size_t focus, uint32_t now) {
  const std::string at = upper_page("gmPlanHelp"), list = at + "/main/p_helpSelect";
  scene_.part(kWindow).label = "plate_help";
  scene_.part(at + "/main").label = "switch_helpSelect";
  for (size_t i = 0; i < kHelpLines; ++i) {
    const std::string row = list + "/c_helpSelectList_" + std::to_string(i);
    scene_.part(row).visible = i < lines.size();
    if (i >= lines.size()) continue;
    scene_.part(row + "/itemSelectText").text = lines[i];
    scene_.part(row + "/itemSelectText").text_colour = ui::look_colour(i == focus);
    ui::look(scene_, row + "/plate", i == focus, now);
    for (int k = 0; k < 9; ++k) scene_.part(row + "/plate/plate_slice_/plate_slice_" + std::to_string(k)).label = i % 2 ? "color_1" : "color_0";
  }
}

size_t GamePlanView::help_text(const std::string& text, size_t first) {
  const std::string at = upper_page("gmPlanHelp"), page = at + "/main/p_helpExplanation", body = page + "/explanation_maskBox/helpExplanationText";
  scene_.part(kWindow).label = "plate_help";
  scene_.part(at + "/main").label = "switch_helpExplanation";
  const std::string words = ui::pad_text(text);
  scene_.part(body).text = words;
  const size_t lines = count_lines(lib_, words, scene_.boxes(0).at(body));
  scene_.part(body).move.second = -kLinePitch * float(first);
  ui::scroll_bar(scene_, page + "/scroll", lines, kHelpLines, first);
  return lines;
}

void GamePlanView::stored(const std::array<Stored, 3>& places, const std::string& empty, bool saving, size_t focus, uint32_t now) {
  lib_.open("common/menu/parts/cmnIconListSave.bin");
  scene_.part(kWindow + "/plate").visible = false;
  const std::string page = upper_page("gmPlanSaveData") + "/main/window/page";
  scene_.part(kWindow).label = "plate_mainFull";
  for (size_t i = 0; i < places.size(); ++i) {
    const std::string row = page + "/saveData_" + std::to_string(i);
    const Stored& p = places[i];
    scene_.part(row).label = p.used ? "scene_dataExisting" : saving ? "scene_dataNew" : "scene_dataNone";
    scene_.part(row + "/iconNew").visible = !p.used && saving;
    scene_.part(row + "/iconNone").visible = !p.used && !saving;
    scene_.part(row + "/iconCorruption").visible = false;
    scene_.part(row + "/texts").visible = p.used;
    if (p.used) scene_.part(row + "/texts/plate").dye = i == focus ? std::optional(ui::palette(ui::kFocusedText)) : std::nullopt;
    scene_.part(row + "/iconNew/textDataNew").text = scene_.part(row + "/iconNone/textDataNone").text = empty;
    scene_.part(row + "/texts/text_0").text = p.name;
    for (size_t k = 0; k < 3; ++k) {                         // 0x1408F33C0: names at the left (1 to 3), formations at the right (4 to 6)
      const std::optional<size_t> preset = p.presets.size() == 3 ? std::optional(k) : p.presets.size() == 1 && k == 1 ? std::optional<size_t>(0) : std::nullopt;
      for (size_t side = 0; side < 2; ++side) {
        ui::Part& words = scene_.part(row + "/texts/text_" + std::to_string(1 + k + 3 * side));
        words.visible = preset.has_value();
        if (preset) words.text = p.presets[*preset][side];
        words.text_colour = ui::look_colour(i == focus);
      }
    }
    for (const char* words : {"/iconNew/textDataNew", "/iconNone/textDataNone", "/texts/text_0"}) scene_.part(row + words).text_colour = ui::look_colour(i == focus);
    ui::look(scene_, row + "/plate", i == focus, now);
  }
}

void GamePlanView::choosing(const Choosing& c, uint32_t now) {
  const std::string at = middle_ ? kPitchMiddle : kPitchLeft, men = at + "/window/mainPlayer", list = at + "/window/page_1", hand = kPitchLeft + "Anime";
  if (!choosing_) {
    choosing_.emplace(framed(lib_, board_));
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
  pointer.spot = {pitch_.x0 - window_.x0 + (middle_ ? middle_x_ : 0) + px + (c.on_bench ? 0 : kPitchHand.first), pitch_.y0 - window_.y0 + py + (c.on_bench ? 0 : kPitchHand.second), {}, 0};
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
    scene_.part(c + "/cmnIconNew").visible = r.fresh;
    if (r.sign) scene_.part(c + "/tacticsIcon").label = std::array{"tacticsIcon_offence1", "tacticsIcon_offence2", "tacticsIcon_defence1", "tacticsIcon_defence2"}.at(size_t(*r.sign));
    scene_.part(c + "/selector").visible = r.kind == Kind::choice;
    scene_.part(c + "/slider").visible = r.kind == Kind::bar;
    scene_.part(c + "/selectorJump").visible = r.kind == Kind::opens;
    scene_.part(c + "/selector/main/text").text = scene_.part(c + "/selectorJump/main/text").text = r.value;
    for (const char* words : {"/text", "/selector/main/text", "/selectorJump/main/text"}) scene_.part(c + words).text_colour = ui::look_colour(here);
    for (const char* value : {"/selector", "/slider"}) {
      ui::look_arrows(scene_, c + value, here && !r.fixed, now);
      scene_.part(c + value).alpha = r.fixed ? std::optional(ui::kUnavailable) : std::nullopt;
    }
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
  ui::Part& pitch = scene_.part(kPitchLeft);              // the bare pitch below the figures, at their place
  pitch.visible = true, pitch.movie = "concept00gameField", pitch.move = moving_;
  scene_.part(kRight).movie = "gmPlanSubAnimeHelp";
  scene_.part(kRight + "/main").label = "animeHelp_on";
  scene_.part(kRight + "/main/listHeader/tacticsName").text = title;
  scene_.part(kRight + "/main/listHeader/animeHelp").text = words;
}

ui::Scene plan_details(ui::Library& lib, const PlanDetails& d, Board board) {
  for (const char* p : {"playerFavorFootSmall", "playerStrength", "playerPositionArea", "cmnParamNum"}) lib.open("common/menu/parts/" + std::string(p) + ".bin");
  ui::Scene s = framed(lib, board);
  s.part(kPage).movie = "gmPlanMain";
  s.part(kWindow).label = "plate_playerDetail";
  s.part(kHead).visible = s.part(kWindow + "/titleHeadline").visible = false;
  s.part(kWindow + "/titleHeadlineB").label = "onLr";
  s.part(kWindow + "/titleHeadlineB/titleHeadlineTextB").text = d.title;
  const auto boxes = s.boxes(0);
  ui::page_buttons(s, kWindow + "/titleHeadlineB/titleHeadlineLrSwitchB", d.page + 1, PlanDetails::kPages);
  const std::string who = kWindow + "/locatorUpperPlate", page = kWindow + "/locatorBottomPlate";
  const ui::Box high = boxes.at(who), low = boxes.at(page);
  s.part(who).movie = "gmPlanPlayerDetailFrame";
  s.part(who + "/main/window/plate").height = high.y1 - high.y0;   // as the captures show it: the frame of the team sheet, as high as the page
  s.part(who).alpha = s.part(page).alpha = 1;
  s.part(page).move = {0, high.y0 - low.y0};                       // both begin at the same place
  two_men(s, who + "/main/window/playerInfoGroup", d.left.judged, d.right ? &d.right->judged : nullptr);
  const std::array<const PlanDetails::Man*, 2> men{&d.left, d.right ? &*d.right : nullptr};
  if (d.page == 0) {
    s.part(page).movie = "gmPlanPlayerDetail";
    s.part(page + "/main/window").label = "mode_ml";
    for (size_t i = 0; i < 2; ++i) {
      const std::string info = page + "/main/window/playerInfo_" + std::to_string(i), value = info + "/value_common";
      const PlanDetails::Facts* f = men[i] ? &men[i]->facts : nullptr;
      s.part(info).label = "mode_ml";
      s.part(info + "/value_ml/teamRole_value").text = f ? f->role : "-";
      s.part(value + "/age_value").text = f ? f->age : "-";
      s.part(value + "/height_value").text = f ? f->height : "-";
      s.part(value + "/weight_value").text = f ? f->weight : "-";
      s.part(value + "/playStyle").text = f ? f->style : "";
      if (f && !f->style_active) s.part(value + "/playStyle").alpha = ui::kUnavailable;
      s.part(value + "/favorFoot").visible = s.part(value + "/playerPositionArea").visible = f != nullptr;
      if (f) player_foot(s, value + "/favorFoot/main", f->foot), player_pitch(s, value + "/playerPositionArea/main", f->pitch);
      for (size_t k = 0; k < 3; ++k) s.part(page + "/main/window/item_common/playerStrength_item_" + std::to_string(k)).text = d.inspires[k], s.part(value + "/playerStrength_" + std::to_string(k) + "/main").label = "numStars_" + std::to_string(f ? f->inspires[k] : 0);
    }
    return s;
  }
  const std::string list = page + "/main/window/page";
  if (d.page < 3) {
    s.part(page).movie = "gmPlanPlayerAbility";
    for (size_t i = 0; i < 17; ++i) {
      const std::string row = list + "/c_list_" + std::to_string(i), at = row + "/choiceContents";
      s.part(row).visible = i < d.names.size();
      if (i >= d.names.size()) continue;
      s.part(at).label = "value_abilityNumber";
      s.part(at + "/itemName").text = d.names[i];
      for (size_t k = 0; k < 2; ++k) {
        s.part(at + "/abilityNumber_" + std::to_string(k)).visible = men[k] != nullptr;
        if (men[k]) ability_number(s, at + "/abilityNumber_" + std::to_string(k), men[k]->abilities.at(i).value, men[k]->abilities[i].good);
      }
      for (const char* p : {"/loaderSwf", "/changeNumber", "/parenthesesLeft", "/parenthesesRight"}) s.part(at + p).visible = d.right.has_value();
      if (!d.right) continue;
      const int more = std::stoi(d.right->abilities.at(i).value) - std::stoi(d.left.abilities.at(i).value);
      s.part(at + "/loaderSwf").movie = "cmnParamArrowSmall";
      s.part(at + "/loaderSwf/iconStatus").label = more > 0 ? "paramArrow_up" : more < 0 ? "paramArrow_down" : "paramArrow_keep";
      s.part(at + "/changeNumber").text = std::to_string(std::abs(more));
    }
    return s;
  }
  s.part(page).movie = "gmPlanPlayerDetailPlayingStyle";
  for (size_t k = 0; k < 2; ++k) {
    const std::string column = page + "/main/window/page_" + std::to_string(k);
    const auto fill = [&](const char* name, size_t count, const std::vector<std::string>* words) {
      for (size_t i = 0; i < count; ++i) s.part(column + name + std::to_string(i)).text = !words ? "" : i < words->size() ? (*words)[i] : "-";
    };
    fill("/skill_", 10, men[k] ? &men[k]->skills : nullptr);
    fill("/playStyleCom_", 5, men[k] ? &men[k]->styles : nullptr);
  }
  return s;
}

PositionMenuView::PositionMenuView(ui::Library& lib, const ui::Box& over, const std::string& name, std::vector<Row> rows, size_t focus, uint32_t now)
    : rows_(std::move(rows)), focus_(focus), scene_(opened(lib), "gmPlanRole") {
  const std::string page = "main/window/page";
  scene_.part("main").move = {over.x0, over.y0};
  scene_.part(page + "/playerName").text = name;
  scene_.part(page + "/playerName").text_colour = ui::kDialogTitle;
  for (size_t i = 0; i < 2; ++i) {
    const std::string row = page + "/choice_" + std::to_string(i);
    scene_.part(row).visible = i < rows_.size();
    if (i >= rows_.size()) continue;
    position_icon(scene_, row + "/positionIcon", rows_[i].position);
    scene_.part(row + "/text").text = rows_[i].name;
    scene_.part(row + "/overall").text = std::to_string(rows_[i].rating);
  }
  show(now);
}

void PositionMenuView::show(uint32_t now) {
  for (size_t i = 0; i < rows_.size(); ++i) {
    const std::string row = "main/window/page/choice_" + std::to_string(i);
    ui::look(scene_, row + "/plate", i == focus_, now);
    scene_.part(row + "/text").text_colour = scene_.part(row + "/overall").text_colour = ui::look_colour(i == focus_);
  }
}

bool PositionMenuView::move(ui::Step step, uint32_t now) {
  if (rows_.size() < 2 || (step.direction != ui::Direction::up && step.direction != ui::Direction::down)) return false;
  focus_ = 1 - focus_;
  show(now);
  return true;
}

PlanMessageView::PlanMessageView(ui::Library& lib, const std::string& text, std::vector<std::string> answers, uint32_t now, Board board)
    : answers_(std::move(answers)), scene_(opened(lib), "gmPlanCompleteDialog") {   // 0x1408F3DA0, 0x1408F4050
  at_ = below_head(lib, board);
  const std::string window = "main/window", words = window + "/popupMain/popupText";
  const auto lines = wrapped(lib, ui::pad_text(text), scene_.boxes(0).at(words));
  scene_.part(window).label = scene_.part(window + "/popupMain").label = "numTextLines_" + std::to_string(std::min<size_t>(lines.size() + 1, 10));   // one more than it has (0x1434A19E0)
  std::string& all = scene_.part(words).text.emplace();
  for (const std::string& line : lines) all += (all.empty() ? "" : "\n") + line;
  scene_.part(words).move.second = above_lines(scene_.boxes(0).at(words), lines.size(), 45);   // the pitch where a layout asks for no other
  const std::string buttons = window + "/popupMain/btnParts";
  scene_.part(buttons).label = answers_.size() == 1 ? "oneBtn" : "twoBtn";
  scene_.part(buttons + "/one").visible = answers_.size() == 1;
  scene_.part(buttons + "/twoL").visible = scene_.part(buttons + "/twoR").visible = answers_.size() > 1;
  show(now);
}

void PlanMessageView::show(uint32_t now) {
  const std::string buttons = "main/window/popupMain/btnParts/";
  for (size_t i = 0; i < answers_.size(); ++i) {
    const std::string at = answers_.size() == 1 ? "one" : i == 0 ? "twoL" : "twoR";
    ui::Part& words = scene_.part(buttons + (answers_.size() == 1 ? "one/oneText" : i == 0 ? "twoL/twoTextL" : "twoR/twoTextR"));
    words.text = answers_[i];
    words.text_colour = ui::look_colour(i == focus_);
    ui::look(scene_, buttons + at + (answers_.size() == 1 ? "/oneBtn" : "/plate"), i == focus_, now);
  }
}

bool PlanMessageView::move(ui::Step step, uint32_t now) {
  if (answers_.size() < 2 || (step.direction != ui::Direction::left && step.direction != ui::Direction::right)) return false;
  focus_ = 1 - focus_;
  show(now);
  return true;
}

PlanTutorialView::PlanTutorialView(ui::Library& lib, Board board) : lib_(lib), scene_(opened(lib), "gmPlanTutorial") {
  at_ = below_head(lib, board);
  scene_.part("main").label = board == Board::alone ? "switch_center" : board == Board::left ? "switch_home" : "switch_away";
}

void PlanTutorialView::show(const std::string& words, std::optional<Bright> bright) {   // 0x14090EB60
  static constexpr const char* kLabels[] = {"tutorial_bottom", "tutorial_pitch_bottom", "tutorial_none", "tutorial_pitchAnime_bottom"};
  if (bright) scene_.part("main/tutorial").label = kLabels[size_t(*bright)];
  const std::string at = "main/tutorial/tutorial", text = ui::pad_text(words);
  scene_.part(at).text = text;
  const ui::Box room = scene_.boxes(0).at(at);
  scene_.part(at).move.second = above_lines(room, count_lines(lib_, text, room), kLinePitch);
}

}  // namespace pes::screens
