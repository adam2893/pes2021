#include "ui/shared_parts.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <string_view>

#include "ui/text.h"

namespace pes::ui {

// The texts hold codes for buttons, which the program turns into letters of the picture font: "j", "k", "l", "o" and "t" with a letter, by tables
// of the original (the pictures are those of an Xbox controller, for the settings a new user has). Other texts hold the pictures' letters themselves.
std::string pad_text(std::string_view s) {
  static constexpr std::string_view kJ[] = {"\xEE\x80\x89", "\xEE\x80\x88", "\xEE\x80\x82", "\xEE\x80\x80", "\xEE\x80\x81", "\xEE\x80\x83",    // view, menu, Y, B, A, X
                                            "\xEE\x80\x86", "\xEE\x80\x84", "\xEE\x80\x87", "\xEE\x80\x85",                       // LB, RB, LT, RT
                                            "\xEE\x80\x8F", "\xEE\x80\x8E", "\xEE\x80\x8B", "\xEE\x80\x8A", "\xEE\x82\x92"};       // the sticks pressed, the left and the right stick, the one that moves a player
  static constexpr std::string_view kK[] = {"\xEE\x80\x81", "\xEE\x80\x80", "\xEE\x80\x86", "\xEE\x80\x84", "\xEE\x80\x87", "\xEE\x80\x85", "\xEE\x80\x83", "\xEE\x80\x82", "\xEE\x80\x89"};   // confirm, return, LB, RB, LT, RT, X, Y, view
  static constexpr std::string_view kL[] = {"\xEE\x80\x80", "\xEE\x80\x81", "\xEE\x80\x83", "\xEE\x80\x82", "\xEE\x80\x80", "\xEE\x80\x81", "\xEE\x80\x83", "\xEE\x80\x82",   // what a button does in a match
                                            "\xEE\x80\x86", "\xEE\x80\x84", "\xEE\x80\x85", "\xEE\x80\x87", "\xEE\x80\x87", "\xEE\x80\x81"};
  static constexpr std::string_view kO[] = {"\xEE\x82\x92", "\xEE\x80\x8B", "\xEE\x81\x8B", "\xEE\x81\x8F", "\xEE\x81\x91", "\xEE\x81\x8D", "\xEE\x81\x92",        // the stick that moves a player, and its directions
                                            "\xEE\x81\x8C", "\xEE\x81\x90", "\xEE\x81\x8E", "\xEE\x82\x87", "\xEE\x82\x85", "\xEE\x82\x86", "\xEE\x82\x88"};
  static constexpr std::string_view kT[] = {"\xEE\x82\x87", "\xEE\x82\x85", "\xEE\x82\x88", "\xEE\x82\x86"};                   // the cross: up, down, right, left
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    const bool layout = i + 1 < s.size() && std::string_view("ics").find(s[i + 1]) != std::string_view::npos;   // layout_text reads these: indent, colour and its end
    if (s[i] != '\x11' || layout) { out += s[i]; continue; }
    std::span<const std::string_view> table;
    if (i + 2 < s.size()) switch (s[i + 1]) {
      case 'j': table = kJ; break;
      case 'k': table = kK; break;
      case 'l': table = kL; break;
      case 'o': table = kO; break;
      case 't': table = kT; break;
      default: break;
    }
    const size_t which = table.empty() ? 0 : size_t(uint8_t(s[i + 2]) - 'a');
    if (which >= table.size()) throw std::runtime_error("no picture known for this button code");
    out += table[which];
    i += 2;
  }
  return out;
}

namespace {

const afp::Clip& movement_clip(Library& lib, Movement m, bool dialog) {
  static constexpr const char* kNames[] = {"frameIn", "frameOut", "returnIn", "returnOut"};
  lib.open("common/menu/system/cmnPartsComposite.bin");
  if (const Layout* l = lib.layout(dialog ? "cmnFrameAnimeDialog" : "cmnFrameAnime"))
    for (const auto& [_, o] : afp::display_list(l->timeline.root_clip, 0))
      if (l->timeline.name_at(o.state.name_off) == kNames[size_t(m)])
        if (const auto c = l->timeline.clips.find(o.state.char_id); c != l->timeline.clips.end() && c->second.frame_count) return c->second;
  throw std::runtime_error(std::string("the pages' movement is missing: ") + kNames[size_t(m)]);
}

}  // namespace

uint32_t movement_length(Library& lib, Movement m, bool dialog) { return movement_clip(lib, m, dialog).frame_count; }

Place movement_place(Library& lib, Movement m, uint32_t age, bool dialog) {
  const auto at = afp::display_list(movement_clip(lib, m, dialog), age);
  if (at.empty()) return {};
  const afp::Command& c = at.begin()->second.state;
  return {float(c.x), float(c.y), float(c.mul[3]) / 255, float(c.sx)};
}

void move_page(Library& lib, Part& page, Movement m, uint32_t age) {
  const Place at = movement_place(lib, m, age);
  page.move = {at.x, at.y};
  page.alpha = at.strength;
}

DrawList put(DrawList what, const Place& at) {
  for (Draw& d : what) {
    if (at.scale != 1) for (Vertex& v : d.vertices) v.x = 960 + (v.x - 960) * at.scale, v.y = 540 + (v.y - 540) * at.scale;
    for (Vertex& v : d.vertices) v.x += at.x, v.y += at.y;
    d.mul[3] = whole_step(double(d.mul[3]) * at.strength);
  }
  return what;
}

void footer_hints(Scene& s, Library& lib, const std::vector<ButtonHint>& hints) {
  const auto boxes = s.boxes(0);
  const auto size = boxes.find("footer/size");
  const float room = size == boxes.end() ? 0 : size->second.x1 - size->second.x0;
  const auto width = [&](const std::string& t) {
    return layout_text(t, 0, 0, 0, {}, [&](int n) { return lib.font(n); }).line_width.front();
  };
  float at = 0;
  for (size_t i = 0; i < hints.size() && i < 7; ++i) {
    const auto picture_of = [&](uint32_t button) {
      const auto code = lib.text(button);
      if (!code) throw std::runtime_error("no text for the button hint");
      return pad_text(*code);
    };
    const std::string picture = picture_of(hints[i].button_text) + (hints[i].second_button ? " " + picture_of(hints[i].second_button) : "");
    const float first = width(picture) + 6, second = width(hints[i].label) + 12;
    if (at + first + second > room) break;
    const std::string b = "footer/button_" + std::to_string(i);
    s.part(b + "/padIcon").text = picture;
    s.part(b + "/padIcon").move = {at, 0};
    s.part(b + "/text").text = hints[i].label;
    s.part(b + "/text").move = {at + first, 0};
    at += first + second;
  }
}

std::vector<ButtonHint> dialog_hints(Library& lib) {
  const auto text = [&](uint32_t n) { return std::string(lib.text(n).value_or("")); };
  return {{kConfirmButton, text(0x6C0023)}, {kReturnButton, text(0x6C0029)}};
}

DrawList footer(Library& lib, const std::vector<ButtonHint>& hints, SceneReport* report) {
  constexpr uint32_t kAtRest = 1000;   // a frame at which every movement in has ended
  Scene s(lib, "cmnFooter");
  footer_hints(s, lib, hints);
  return s.draw(kAtRest, report);
}

Scene moving_background(Library& lib, int set) {
  const std::string number = std::to_string(set);
  for (const std::string& p : {std::string(), "_" + number + "_tex"}) lib.open("common/menu/system/systemBgAnime" + p + ".bin");
  Scene s(lib, "systemBgAnime");
  s.pictures("wave_0_", "wave_" + number + "_");
  s.part("main").label = "bg_wait";
  s.part("main/areafillBg").label = "systemBg_" + number;
  return s;
}

Scene picture_background(Library& lib, const std::string& name) {
  lib.open("common/menu/system/systemBgTexture.bin");
  lib.open("common/menu/system/systemBg_tex/" + name + ".bin");
  Scene s(lib, "systemBgTexture");
  s.part("").label = "bg_wait";
  s.part("bg").picture = name;
  return s;
}

Scene header(Library& lib) { return Scene(lib, "cmnHeader"); }   // shown by itself, without a club's badge

Scene information_bar(Library& lib, const std::string& date, const std::vector<BarItem>& items) {
  constexpr size_t kPlaces = 3;
  constexpr float kPlate = 438, kRightEdge = 1839, kDateEdge = -351;   // of the layout: a plate with its gap, its right edge, that of the date's own place
  if (items.size() > kPlaces) throw std::invalid_argument("information bar: at most three amounts");
  Scene s(lib, "cmnInformationParts");
  const std::string group = "group/groupSideChange/";
  for (const char* p : {"d_teamName", "d_playerName", "d_timer", "d_timerCompe", "d_conectionAlert"}) s.part(group + p).visible = false;
  for (size_t i = 0; i < kPlaces; ++i) {   // the layout counts from the right
    const std::string d = group + "d_itemValue_" + std::to_string(i);
    s.part(d).visible = i < items.size();
    if (i >= items.size()) continue;
    const BarItem& item = items[items.size() - 1 - i];
    s.part(d + "/mc_itemValue").label = "plate_half";
    s.part(d + "/mc_itemValue/icon").visible = false;
    s.part(d + "/mc_itemValue/item").text = item.label;
    s.part(d + "/mc_itemValue/value").text = item.value;
  }
  s.part(group + "d_date").visible = !date.empty();
  s.part(group + "d_date/date").text = date;
  s.part(group + "d_date").move.first = kRightEdge - kPlate * float(items.size()) - kDateEdge;
  return s;
}

Scene team_bar(Library& lib, const std::string& emblem, const std::string& name) {
  constexpr float kRightEdge = 1842;   // captured
  Scene s = information_bar(lib, "", {});
  const std::string team = "group/groupSideChange/d_teamName";
  s.part(team).visible = true;
  s.part(team + "/emblem").file = emblem;
  s.part(team + "/item").text = name;
  s.part(team).move.first = kRightEdge - s.boxes(0).at(team + "/rect").x1;
  return s;
}

constexpr float kHeadWidth = 1421.92f, kTitle = 1374.21f;   // the layout's own headline and its title

void headline(Scene& s, const std::string& part, std::string title, float width, bool centred) {
  constexpr float kWidth = kHeadWidth, kBeside = 48.58f;   // beside the title: 24 on each side, and the window is 0.58 less than its plate
  s.part(part + "/plate").widen = width / kWidth;
  Part& t = s.part(part + "/title");
  t.text = std::move(title);
  t.widen = (width - kBeside) / kTitle;
  if (centred) t.align = 1;
}

void page_buttons(Scene& s, const std::string& lr, size_t page, size_t pages, bool triggers) {
  s.part(lr).movie = "cmnLRSwitch";
  const auto& letters = triggers ? kTriggerLetters : kShoulderLetters;
  s.part(lr + "/main/LR_left").text = letters[0];
  s.part(lr + "/main/LR_right").text = letters[1];
  s.part(lr + "/main/page_current").text = std::to_string(page);
  s.part(lr + "/main/slash").text = "/";
  s.part(lr + "/main/page_all").text = std::to_string(pages);
}

void page_switch(Scene& s, const std::string& part, float width, size_t page, size_t pages, bool triggers) {
  const std::string lr = part + "/lr";
  // With a switch the title is 186 narrower (cmnHeadline.refresh, its lrMargin and lrWidth; measured, "Skills/Playing Styles"); one in the middle keeps as much free on its other side.
  constexpr float kRoom = 186;
  Part& title = s.part(part + "/title");
  const bool centred = title.align == 1;
  title.widen -= (centred ? 2 : 1) * kRoom / kTitle;
  if (centred) title.move.first = kRoom;
  s.part(lr).move.first = width - std::round(kHeadWidth);
  page_buttons(s, lr, page, pages, triggers);
}

void choice_plates(Scene& s, const std::string& page, int count, int columns, const std::string& choice, size_t first, const std::string& plate) {
  for (int i = 0; i < count; ++i)
    for (int k = 0; k < 9; ++k)
      s.part(page + "/" + choice + std::to_string(i) + "/" + plate + "/plate_slice_/plate_slice_" + std::to_string(k)).label =
          (first + size_t(i / columns + i % columns)) % 2 ? "color_1" : "color_0";
}

void focus_choice(Scene& s, const std::string& choice, const std::vector<std::string>& texts, uint32_t since) {
  for (const std::string& p : {choice, choice + "/plate"}) {
    s.part(p).label = "cursorOver";
    s.part(p).since = since;
  }
  for (const auto& t : texts) s.part(choice + "/" + t).text_colour = kFocusedText;
}

namespace {
void arrows_of(Scene& s, const std::string& part, float width) {
  constexpr float kWidth = 400;
  s.part(part + "/main/arrow_1").move.first = width - kWidth;
  s.part(part + "/main/arrow_1/arrow_1/flip").label = "flip_right";
  s.part(part + "/main/arrow_0/arrow_0/flip").label = "flip_left";
}
}  // namespace

void selector_room(Scene& s, const std::string& part, float width) {
  constexpr float kText = 328, kArrow = 36;
  width = std::floor(width);   // PesUtils.getIntegerPixcels, as for the slider's bar
  arrows_of(s, part, width);
  s.part(part + "/main/text").widen = (width - 2 * kArrow) / kText;
}

void slider_room(Scene& s, const std::string& part, float width, bool number) {
  width = std::floor(width);   // as the selector's
  arrows_of(s, part, width);
  for (const char* other : {"slider_mc", "abilityNumber"}) s.part(part + "/main/" + other).visible = false;
  Part& text = s.part(part + "/main/text");
  text.visible = number;
  if (!number) return;
  constexpr float kArrow = 36, kNumber = 48;
  const auto boxes = s.boxes(0);
  const Box &whole = boxes.at(part), &room = boxes.at(part + "/main/text");
  text.widen = kNumber / (room.x1 - room.x0);
  text.move.first = whole.x0 + width - kArrow - kNumber - room.x0;
}

void jump_room(Scene& s, const std::string& part, float width) {
  constexpr float kWide = 400, kWord = 328;
  width = std::floor(width);
  s.part(part).movie = "cmnSelectorJump";
  s.part(part + "/main/jump/jump").movie = "cmnJump";
  s.part(part + "/main/text").widen = (width - (kWide - kWord)) / kWord;
  s.part(part + "/main/jump").move.first = width - kWide;
}

void typed_room(Scene& s, const std::string& part, float width) {
  constexpr float kWide = 400, kWord = 328;
  width = std::floor(width);
  s.part(part).movie = "cmnTextInput";
  for (const char* piece : {"/main/word/mask_start", "/main/word/textWord"}) s.part(part + piece).widen = (width - (kWide - kWord)) / kWord;
  s.part(part + "/main/word/iconTextInput").move.first = width - kWide;
  s.part(part + "/main/sentence").visible = false;
}

void look(Scene& s, const std::string& part, bool here, uint32_t now) {
  Part& p = s.part(part);
  const std::string label = here ? "cursorOver" : "cursorOut";
  if (p.label != label) p.label = label, p.since = now;
}

void look_arrows(Scene& s, const std::string& selector, bool here, uint32_t now) {
  for (const std::string arrow : {"arrow_0", "arrow_1"}) {
    s.part(selector + "/main/" + arrow).visible = here;
    for (const std::string& part : {selector + "/main/" + arrow, selector + "/main/" + arrow + "/" + arrow + "/flip/state/arrow"}) look(s, part, here, now);
  }
}

void look_jump(Scene& s, const std::string& jump, bool here, uint32_t now) {
  look(s, jump + "/main/jump", here, now);
  look(s, jump + "/main/jump/jump/flip/state/arrow", here, now);
}

void choice_plate(Scene& s, const std::string& choice, bool here, uint32_t now) {
  const char* label = here ? "cursorOver" : "cursorOut";
  if (Part& plate = s.part(choice + "/plate"); plate.label != label) plate.label = label, plate.since = now;
}

void scroll_bar(Scene& s, const std::string& part, size_t total, size_t visible, size_t first) {
  s.part(part).visible = total > visible;
  if (total <= visible) return;
  s.part(part).movie = "cmnScrollV";
  s.part(part).label = "scrollBar_show";
  const std::string bar_part = part + "/scroll/scroll_bar/scroll_bar", grip_part = part + "/scroll/scroll_pinch/scroll_pinch";
  for (const std::string& p : {bar_part, grip_part}) s.part(p + "_1").stretch = 1;   // measured as the layout draws them
  const auto boxes = s.boxes(0);
  const Box& place = boxes.at(part);
  const float bar = place.y1 - place.y0;
  // Both are three pieces: an end above, a middle that is stretched, an end below. Units of the layout, the middle's own height is 88.
  constexpr float kMiddle = 88, kBarEnds = 12, kGripEnds = 18, kGripLeast = kMiddle + kGripEnds;
  const auto stretch = [&](const std::string& what, float middle, float down) {
    const Box& drawn = boxes.at(what + "_1");
    s.part(what + "_1").stretch = middle / (drawn.y1 - drawn.y0);
    for (const char* piece : {"_0", "_1"}) s.part(what + piece).move.second = down;
    s.part(what + "_2").move.second = down + middle - kMiddle;
  };
  const float grip = std::max(kGripLeast, bar * float(visible) / float(total));
  stretch(bar_part, bar - kBarEnds, 0);
  stretch(grip_part, grip - kGripEnds, (bar - grip) * float(first) / float(total - visible));
}

DrawList draw_covered(Scene page, uint32_t now, SceneReport* report) {
  page.restart("cursorOver", now);
  return page.draw(now, report);
}

Place veil_place(Library& lib, bool comes, uint32_t age) {
  lib.open("common/menu/system/cmnPartsComposite.bin");
  const Layout* l = lib.layout("cmnBlind");
  if (!l) throw std::runtime_error("the layout of the dark sheet is missing");
  const char* label = comes ? "frameInProceed" : "frameOutProceed";
  for (const auto& at : l->timeline.root_clip.labels)
    if (at.name == label) return {0, 0, float(afp::display_list(l->timeline.root_clip, at.frame + std::min(age, kVeilFade)).begin()->second.state.mul[3]) / 255};
  throw std::runtime_error(std::string("the dark sheet's movement is missing: ") + label);
}

Draw veil(uint8_t strength) {
  Draw d;
  d.node = "veil";
  const auto at = [&](float x, float y) { return Vertex{x, y, 0, 0, {0, 0, 0, strength}}; };
  const Vertex a = at(-10, -10), b = at(1930, -10), c = at(-10, 1090), e = at(1930, 1090);
  d.vertices = {a, b, c, c, b, e};
  return d;
}

}  // namespace pes::ui
