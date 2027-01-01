// A page of the original with nothing but a long list (screens/long_lists.h): it is moved through and left; some change to another list with the X button.
#pragma once
#include <cstdint>
#include <functional>
#include <optional>

#include "menu_pages.h"
#include "screens/long_lists.h"

namespace pes::platform {

struct ShownList {
  screens::LongList list;
  uint32_t x_text = 0;                    // what the X button does, a text of the game; without `on_x` it does nothing
  std::function<ShownList()> on_x = {};
};
// head: of the page, instead of the game's own.
void open_list(Pages& pages, ShownList list, std::optional<ui::PageHead> head = {});

}  // namespace pes::platform
