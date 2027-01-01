// The original's question over a screen (layout cmnDialog): a title or none, a text, and answers side by side or one below the other.
// It arranges itself by the rule in the layout's own script. The veil over the screen below is part of it.
// A text of more than eight lines is moved up and down by a line. Not there yet: how it comes in and goes out.
// Evidence: FINDINGS 2026-12-29 (the question over a screen).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

struct Question {
  struct Answer { std::string text; bool available = true; };
  std::string title, text;       // "" = none. With a title, or with more than two answers, the answers stand one below the other
  std::vector<Answer> answers;   // at most 13
  size_t focus = 0;              // the answer that has it at first; has to be available
};

class DialogView {
 public:
  // Times are pictures at 60 a second. The shared packages (cmn...) must be open. Throws std::runtime_error if one of them is missing.
  DialogView(ui::Library& lib, Question question, uint32_t now);

  bool move(ui::Step step, uint32_t now);   // whether the focus went to another answer, or the text moved
  size_t focus() const { return q_.focus; }
  std::vector<ui::ButtonHint> hints() const {   // a message with one answer names no way back
    std::vector<ui::ButtonHint> all = ui::dialog_hints(lib_);
    if (q_.answers.size() == 1) all.pop_back();
    return all;
  }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;   // covered: the veil is another's, over this one

 private:
  std::string answer(size_t i) const;       // the layout's name of its place
  void show_focus(uint32_t now);
  void show_lines();

  ui::Library& lib_;
  Question q_;
  bool side_by_side_;
  std::vector<std::string> lines_;
  size_t first_ = 0;                        // of the lines, the one at the top
  ui::Scene scene_;
};

}  // namespace pes::screens
