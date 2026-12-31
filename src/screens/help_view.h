// The original's help window (layout selectHelp): the topics of a chapter, and the text of a topic. Evidence: FINDINGS 2026-12-31 (the help window).
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "menu/help_topics.h"
#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class HelpView {
 public:
  HelpView(ui::Library& lib, const menu::HelpChapter& chapter, uint32_t now);
  HelpView(ui::Library& lib, const menu::HelpTopic& topic, uint32_t now);   // only this text, which belongs to a page

  bool move(ui::Step step, uint32_t now);   // another row; a text goes by a line. Whether anything moved
  void take(uint32_t now);                  // opens the topic in focus; nothing in a text
  void turn(int by, uint32_t now);          // in a text of a chapter: the topic before (-1) or after (1), in a ring
  bool back(uint32_t now);                  // from a text to its chapter; false: there is none, the window closes
  std::vector<ui::ButtonHint> hints() const;
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;

 private:
  HelpView(ui::Library& lib, menu::HelpChapter chapter, bool single, uint32_t now);
  void show(uint32_t now);
  void show_list(uint32_t now);
  void show_text();

  ui::Library& lib_;
  ui::Scene scene_;
  menu::HelpChapter chapter_;
  const bool single_;             // it has one topic only, and no list
  bool reads_;                    // a text is open
  ui::ListFocus at_;              // the topic
  size_t line_ = 0, lines_ = 0;   // of the text: the uppermost one shown, all of them
};

}  // namespace pes::screens
