// A page of the original with nothing but a few names to choose from (screens/submenu_view.h).
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "menu_pages.h"

namespace pes::platform {

struct SubmenuLook {
  std::optional<size_t> ticked = {};
  std::function<std::optional<size_t>()> marked = {};   // asked again when a page over it has been closed
  const char* mark = "newIcon_on";                      // the layout's name for the dot: blue, or "newIcon_campaign" in orange
  bool returns = true;                                  // the button for "return" closes it
  std::vector<bool> closed = {};                        // the rows that cannot be taken
};
void open_submenu(Pages& pages, uint32_t title, std::vector<std::string> rows, size_t focus, std::function<void(size_t row, uint32_t now)> taken, SubmenuLook look, uint32_t now);

}  // namespace pes::platform
