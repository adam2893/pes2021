// A page of settings whose rows are words that left and right change, a text about the row with the focus over them and, where something begins with it, a
// button under them: the general settings of the modes and the rules of a competition.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "menu_pages.h"

namespace pes::platform {

struct ChoiceRow {
  uint32_t name = 0;                           // a text of the game
  std::function<uint32_t()> help;              // another one
  std::function<std::string()> value;
  std::function<void(int by)> turn;            // on by one or back by one
  std::function<void(uint32_t now)> opens;     // instead of turning: the button for "confirm" opens a page
  std::function<bool()> locked;                // missing: never
};
struct ChoicePage {
  uint32_t title = 0;
  int help_lines = 5;                          // the height of the box over the rows
  std::vector<ChoiceRow> rows;
  uint32_t button_help = 0;
  std::function<void(uint32_t now)> next;      // what the button "OK" does; the focus is on it first. Missing: there is no button
};
void open_choices(Pages& pages, ChoicePage page, uint32_t now);

}  // namespace pes::platform
