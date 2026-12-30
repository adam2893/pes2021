#include "screens/offer_view.h"

#include <algorithm>
#include <array>
#include <utility>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kLeft = "main/window/windowLeft", kList = kLeft + "/p_list", kButton = kLeft + "/groupBtn/p_btn/c_btn", kRight = "main/window/windowRight";
constexpr size_t kLines = 13, kDetails = 5;

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/negotiationChange.bin");
  return lib;
}

}  // namespace

OfferView::OfferView(ui::Library& lib, uint32_t now) : lib_(lib), scene_(opened(lib), "negotiationChange") {
  scene_.part("main/window/cmnHeaderTeamColor").visible = false;   // the head of the page: a scene of its own (team_header)
  scene_.part(kLeft + "/headline_left/headline_left").text = std::string(lib.text(1900591).value_or(""));
  const auto boxes = scene_.boxes(0);
  for (size_t i = 0; i < kLines; ++i) {
    const std::string c = kList + "/c_list_" + std::to_string(i), selector = c + "/condition_textSelector", slider = c + "/condition_slider";
    if (const auto at = boxes.find(selector); at != boxes.end()) ui::selector_room(scene_, selector, at->second.x1 - at->second.x0);
    if (const auto at = boxes.find(slider); at != boxes.end()) ui::slider_room(scene_, slider, at->second.x1 - at->second.x0);
  }
  show(now);
}

ui::DrawList OfferView::draw(uint32_t now, ui::SceneReport* report, bool covered) const {
  return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report);
}

void OfferView::content(OfferContent c, uint32_t now) {
  const bool first = c_.lines.empty();
  c_ = std::move(c);
  if (first)
    while (focus_ < c_.lines.size() && c_.lines[focus_].kind == OfferLine::Kind::heading) ++focus_;
  show(now);
}

std::optional<size_t> OfferView::line() const { return focus_ < c_.lines.size() ? std::optional(focus_) : std::nullopt; }

bool OfferView::move(ui::Step step, uint32_t now) {
  if (step.direction != ui::Direction::up && step.direction != ui::Direction::down) return false;
  const size_t places = c_.lines.size() + 1, before = focus_;
  const bool down = step.direction == ui::Direction::down;
  const auto rests = [&](size_t i) { return i == c_.lines.size() || c_.lines[i].kind != OfferLine::Kind::heading; };
  size_t to = focus_;
  do {
    if (!step.fresh && (down ? to + 1 == places : to == 0)) return false;
    to = (to + (down ? 1 : places - 1)) % places;
  } while (!rests(to));
  focus_ = to;
  show(now);
  return focus_ != before;
}

void OfferView::show(uint32_t now) {
  static constexpr std::array<const char*, 4> kKinds{"listHeader", "textSelect", "slider", "checkbox"};
  using Kind = OfferLine::Kind;
  const auto look = [&](const std::string& part, bool here) {
    ui::Part& p = scene_.part(part);
    const std::string label = here ? "cursorOver" : "cursorOut";
    if (p.label != label) p.label = label, p.since = now;
  };
  const auto colour = [](bool here) { return here ? std::optional(ui::kFocusedText) : std::nullopt; };
  scene_.part(kLeft).label = "numLists_" + std::to_string(std::clamp<size_t>(c_.lines.size(), 1, kLines));
  for (size_t i = 0; i < kLines; ++i) {
    const std::string c = kList + "/c_list_" + std::to_string(i), selector = c + "/condition_textSelector", slider = c + "/condition_slider";
    scene_.part(c).visible = i < c_.lines.size();
    if (i >= c_.lines.size()) continue;
    const OfferLine& l = c_.lines[i];
    const bool here = i == focus_;
    scene_.part(c).label = kKinds[size_t(l.kind)];
    scene_.part(c + (l.kind == Kind::heading ? "/listHeader_text" : "/condition_item")).text = l.name;
    if (l.kind == Kind::heading) continue;
    look(c + "/plate", here);
    scene_.part(c + "/plate/plate_slice_/plate_slice_4").label = i % 2 ? "color_1" : "color_0";
    scene_.part(c + "/condition_item").text_colour = scene_.part(selector + "/main/text").text_colour = colour(here);
    scene_.part(c).alpha = l.enabled ? std::nullopt : std::optional(ui::kUnavailable);
    for (const std::string& of : {selector, slider})
      for (const std::string arrow : {"arrow_0", "arrow_1"}) {
        scene_.part(of + "/main/" + arrow).visible = here;
        for (const char* inner : {"", "/flip/state/arrow"}) look(of + "/main/" + arrow + (*inner ? "/" + arrow + inner : inner), here);
      }
    scene_.part(selector + "/main/text").text = l.kind == Kind::choice ? l.word : "";
    if (l.kind == Kind::bar) scene_.part(slider).bar = ui::Part::Bar{double(l.at), double(l.last)};
    if (l.kind == Kind::box) scene_.part(c + "/condition_checkbox").picture = l.at ? "cmnCheckbox-1" : "cmnCheckbox-0";
  }
  look(kButton + "/plate", focus_ == c_.lines.size());
  scene_.part(kButton).alpha = c_.can_send ? std::nullopt : std::optional(ui::kUnavailable);
  scene_.part(kButton + "/text").text_colour = colour(focus_ == c_.lines.size());

  const bool both = c_.panels.size() > 1;
  scene_.part(kRight).label = both ? "acquisition" : "contractRenewal";
  for (size_t i = 0; i < c_.panels.size() && i < 2; ++i) {
    const std::string which = both ? "S_" + std::to_string(i) : "L_0", at = kRight + "/pGroup_contract" + which + "/p_contract" + which + "/";
    const OfferPanel& p = c_.panels[i];
    const auto write = [&](const std::string& part, std::string words) { scene_.part(at + part).text = std::move(words); };
    write("title", p.title);
    write("fee_title", p.sum_name);
    write("fee_value", p.sum);
    write("detail_title", std::string(lib_.text(1901352).value_or("")));
    write("comment_title", std::string(lib_.text(1901260).value_or("")));
    write("comment_text", p.comment);
    for (size_t k = 0; k < kDetails; ++k) {
      const std::string d = "d_detail_" + std::to_string(k) + "/";
      write(d + "detail_item", k < p.details.size() ? p.details[k].name : " ");
      write(d + "detail_value", k < p.details.size() ? p.details[k].value : " ");
    }
  }
}

}  // namespace pes::screens
