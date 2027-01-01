// From the start of the program to the main menu: the title, and at the first start the questions of the original about the language, the controls and the
// brightness, each over the footballer of the title. Afterwards the original looks for its servers; here it always answers as without a connection.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "menu_pages.h"
#include "option_pages.h"
#include "pc/languages.h"
#include "screens/theme_background.h"

namespace pes::platform {

struct Start {
  UserSettings user;
  std::vector<TextLanguage> languages;
  std::function<void(const std::string& folder)> speak;   // another language has been chosen: the pages are made again and go on with begin_questions
  std::function<void(uint32_t now)> done;                 // opens the main menu; the pages of the start are closed by then
};
// Opens the title. `background`: in the pictures of the game's own theme.
void open_title(Pages& pages, Start s, const screens::Background& background, uint32_t now);
// The first start from the question after the language on, when the pages had to be made again for it.
void open_questions(Pages& pages, Start s, const screens::Background& background, uint32_t now);

// What every choice that needs the original's servers leads to: the sign of a test, then the message that they cannot be reached. Nothing is sent.
void open_unreachable(Pages& pages, std::function<void(uint32_t now)> back, uint32_t now);

}  // namespace pes::platform
