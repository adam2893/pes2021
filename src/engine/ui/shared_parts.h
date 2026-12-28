// The parts of a screen that the original's program arranges itself, the same way on every menu.
#pragma once
#include <string>
#include <vector>

#include "ui/scene.h"

namespace pes::ui {

// Which button a hint at the foot of the screen shows, and what it does.
struct ButtonHint { uint32_t button_text; std::string label; };

// Fills cmnFooter (or another movie with footer/button_n/{padIcon,text}): each hint starts where the one before ends;
// the picture takes its width + 6, the label its width + 12. At most seven, and none that would leave the part "size".
// Throws std::runtime_error for a button text whose picture is not known (only confirm and return are: FINDINGS).
void footer_hints(Scene& footer, Library& lib, const std::vector<ButtonHint>& hints);

// Neighbouring choices of a page have two slightly different plates, like a chess board.
void choice_plates(Scene& s, const std::string& page, int count, int columns);

// The focus on a choice: its plate glows and its texts turn green.
void focus_choice(Scene& s, const std::string& choice, const std::vector<std::string>& texts, uint32_t since = 0);

}  // namespace pes::ui
