// The original's page of an offer's conditions (layout negotiationChange): the rows to set at the left with the button that sends the offer, and beside
// them what is offered to his club, to him, or to both.
// Evidence: FINDINGS 2026-12-30 (the offer conditions).
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

struct OfferLine {
  enum class Kind : uint8_t { heading, choice, bar, box };
  Kind kind = Kind::heading;
  std::string name, word;       // word: of a choice
  int at = 0, last = 1;         // a bar: 0 to `last`; a box: 1 = ticked
  bool enabled = true;
};

struct OfferPanel {
  struct Line { std::string name, value; };
  std::string title, sum_name, sum;
  std::vector<Line> details;    // up to 5
  std::string comment;          // the sports director's
};

struct OfferContent {
  std::vector<OfferLine> lines;        // up to 13; the first is a heading or a row to set
  std::vector<OfferPanel> panels;      // one, or his club's and his
  bool can_send = true;
};

class OfferView {
 public:
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  OfferView(ui::Library& lib, uint32_t now);

  void content(OfferContent c, uint32_t now);
  bool move(ui::Step step, uint32_t now);      // up and down; whether the focus went to another place
  std::optional<size_t> line() const;          // the focused line; nothing: the button
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  OfferContent c_;
  size_t focus_ = 0;                           // a line or, behind the last, the button
  ui::Scene scene_;
};

}  // namespace pes::screens
