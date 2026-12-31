#include "screens/offers_view.h"

#include <algorithm>
#include <utility>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr uint32_t kCategory = 3145747, kManagerOffers = 1901190, kOfferList = 42008726;
constexpr float kLeftWidth = 558, kRightWidth = 1134, kPageWidth = 1422, kRowEmblem = 75, kLargeEmblem = 113;
constexpr size_t kTeams = 10, kOffers = 4;   // places of the layouts
const std::string kKinds = "main/window/windowLeft/p_category", kTeamPage = "main/window/windowRight/p_team", kPage = "main/window/page";

ui::Library& with(ui::Library& lib, const char* package) {
  lib.open("common/menu/general/" + std::string(package) + ".bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

}  // namespace

OfferKindsView::OfferKindsView(ui::Library& lib, std::array<Kind, 2> kinds, size_t focus, uint32_t now)
    : lib_(with(lib, "offerList")), kinds_(std::move(kinds)), focus_(focus), scene_(lib, "offerList") {
  ui::headline(scene_, "main/window/windowLeft/headline_left", text(lib, kCategory), kLeftWidth);
  ui::headline(scene_, "main/window/windowRight/headline_right", text(lib, kManagerOffers), kRightWidth);
  ui::choice_plates(scene_, kKinds, 2, 1, "c_category_");
  show(now);
}

bool OfferKindsView::move(ui::Step step, uint32_t now) {
  const size_t to = step.direction == ui::Direction::up ? 0 : step.direction == ui::Direction::down ? 1 : focus_;
  if (to == focus_) return false;
  focus_ = to;
  show(now);
  return true;
}

void OfferKindsView::show(uint32_t now) {
  for (size_t i = 0; i < kinds_.size(); ++i) {
    const std::string c = kKinds + "/c_category_" + std::to_string(i);
    ui::look(scene_, c + "/plate", i == focus_, now);
    scene_.part(c + "/item").text_colour = ui::look_colour(i == focus_);
  }
  const Kind& k = kinds_[focus_];
  const size_t there = std::min(k.teams.size(), kTeams);
  scene_.part(kTeamPage).label = "numTeams_" + std::to_string(there);
  scene_.part(kTeamPage + "/noOffered/noOffered").text = k.teams.empty() ? k.none : "";
  for (size_t i = 0; i < kTeams; ++i) {
    const std::string c = kTeamPage + "/c_team_" + std::to_string(i);
    scene_.part(c).visible = i < there;
    if (i >= there) continue;
    scene_.part(c + "/emblem").file = team_emblem(lib_, k.teams[i].emblem, kRowEmblem, Ground::dark);
    scene_.part(c + "/teamName").text = k.teams[i].name;
    scene_.part(c + "/contractStatus").text = k.teams[i].status;
  }
}

OffersView::OffersView(ui::Library& lib, bool request, std::vector<Offer> offers, uint32_t now)
    : lib_(with(lib, "offerAccept")), request_(request), offers_(std::move(offers)), scene_(lib, "offerAccept") {
  ui::headline(scene_, "main/window/headline", text(lib, kOfferList), kPageWidth);
  show(now);
}

void OffersView::offers(std::vector<Offer> offers, uint32_t now) {
  offers_ = std::move(offers);
  at_.focus = std::min(at_.focus, rows() ? rows() - 1 : 0);
  at_.show(kOffers);
  show(now);
}

bool OffersView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows(), kOffers)) return false;
  show(now);
  return true;
}

void OffersView::show(uint32_t now) {
  ui::choice_plates(scene_, kPage, int(kOffers), 1, "choice_", at_.first);
  for (size_t i = 0; i < kOffers; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i), in = c + "/offerList_ML";
    const size_t row = at_.first + i;
    const bool here = row == at_.focus, request = request_ && row == 0;
    scene_.part(c).visible = row < rows();
    if (row >= rows()) continue;
    scene_.part(c).label = request ? "offerList_request" : "offerList_ML";
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/request").text_colour = ui::look_colour(here);
    for (const char* words : {"/teamNameText_ML", "/item_belongText_ML", "/value_belongText_ML", "/item_statusText_ML", "/value_statusText_ML"}) scene_.part(in + words).text_colour = ui::look_colour(here);
    ui::look(scene_, in + "/plateHeadline/plate_slice_/plate_slice_1", here, now);
    if (request) continue;
    const Offer& o = offers_[row - request_];
    scene_.part(in + "/teamNameText_ML").text = o.team;
    scene_.part(in + "/emblem_ML").file = team_emblem(lib_, o.emblem, kLargeEmblem, Ground::light);
    scene_.part(in + "/item_belongText_ML").text = o.item;
    scene_.part(in + "/value_belongText_ML").text = o.value;
    scene_.part(in + "/value_statusText_ML").text = o.status;
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows(), kOffers, at_.first);
}

}  // namespace pes::screens
