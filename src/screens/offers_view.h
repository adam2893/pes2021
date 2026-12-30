// "Manager Offers": the two kinds of teams with those that want the manager (offerList), and the offers of one kind one below the other (offerAccept), for
// clubs under the line for his own request. What the lines say comes from outside. Evidence: FINDINGS 2026-12-31 (Manager Offers).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class OfferKindsView {
 public:
  struct Team { uint32_t emblem = 0; std::string name, status; };
  struct Kind { std::vector<Team> teams; std::string none; };   // none: said when there are none
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open. Clubs, then nations.
  OfferKindsView(ui::Library& lib, std::array<Kind, 2> kinds, size_t focus, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  std::array<Kind, 2> kinds_;
  size_t focus_;
  ui::Scene scene_;
};

class OffersView {
 public:
  struct Offer { uint32_t emblem = 0; std::string team, item, value, status; };   // item, value: its league or its part of the world
  // request: with the line for the manager's own request before the offers.
  OffersView(ui::Library& lib, bool request, std::vector<Offer> offers, uint32_t now);

  void offers(std::vector<Offer> offers, uint32_t now);   // others in their place; the focus stays
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return at_.focus; }              // the line for the request counts
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  size_t rows() const { return offers_.size() + request_; }
  void show(uint32_t now);

  ui::Library& lib_;
  bool request_;
  std::vector<Offer> offers_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
