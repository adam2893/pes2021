#include "menu/main_menu.h"

#include <algorithm>
#include <iterator>

namespace pes::menu {
namespace {

using K = MainChoice::Kind;
using F = MainChoice::From;

constexpr MainChoice kChoices[] = {
    {0, -1, 19661425, 13107594, K::submenu, 0, "", F::automatic_save},
    {1, 0, 60948763, 0, K::mode, 8, "exhibition", F::automatic_save},
    {47, 0, 19661451, 0, K::mode, 8, "exhibition", F::automatic_save},
    {2, 0, 60948764, 0, K::mode, 12, "offline_coop", F::automatic_save},
    {3, 0, 60948765, 0, K::mode, 11, "randomselection", F::automatic_save},
    {4, 0, 60948766, 0, K::mode, 10, "versus", F::automatic_save},
    {5, 0, 60948767, 0, K::submenu, 0, "", F::automatic_save},
    {6, 5, 3473687, 0, K::mode_from, 18, "auto_resume", F::automatic_save},
    {7, 5, 3473576, 0, K::mode_from, 18, "offnew", F::beginning},
    {8, 5, 7143428, 0, K::mode_from, 18, "offload", F::save},
    {9, 0, 60948768, 0, K::submenu, 0, "", F::automatic_save},
    {10, 9, 3473687, 0, K::mode_from, 9, "auto_resume", F::automatic_save},
    {11, 9, 3473576, 0, K::mode_from, 9, "offnew", F::beginning},
    {12, 9, 7143428, 0, K::mode_from, 9, "offload", F::save},
    {20, 0, 60948769, 0, K::mode, 26, "freelobby", F::automatic_save},
    {21, 0, 60948770, 0, K::mode, 27, "multilobby", F::automatic_save},
    {13, 0, 60948771, 0, K::submenu, 0, "", F::automatic_save},
    {14, 13, 60948772, 0, K::mode, 51, "tutorial", F::automatic_save},
    {15, 13, 60948773, 0, K::mode, 52, "freeTraining", F::automatic_save},
    {16, -1, 60948789, 13107595, K::submenu, 0, "", F::automatic_save},
    {17, 16, 60948774, 0, K::mode, 25, "quick", F::automatic_save},
    {18, 16, 60948775, 0, K::mode, 24, "rankmatch", F::automatic_save},
    {19, 16, 60948776, 0, K::mode, 28, "online_coop", F::automatic_save},
    {22, 16, 60948777, 0, K::mode, 59, "compeonline", F::automatic_save},
    {23, 16, 60948778, 0, K::mode, 54, "compeonline", F::automatic_save},
    {24, -1, 60948648, 13107508, K::submenu, 0, "", F::automatic_save},
    {25, 24, 19661414, 0, K::mode, 46, "info", F::automatic_save},
    {26, 24, 60948780, 0, K::mode, 45, "info", F::automatic_save},
    {27, 24, 19661435, 0, K::mode, 48, "liveinfo", F::automatic_save},
    {28, 24, 60948649, 0, K::mode, 53, "replaygallery", F::automatic_save},
    {29, 24, 32964970, 0, K::mode, 7, "eulalist", F::automatic_save},
    {30, -1, 60948762, 13107350, K::submenu, 0, "", F::automatic_save},
    {31, 30, 60948647, 0, K::mode, 13, "edit", F::automatic_save},
    {32, 30, 60948782, 0, K::mode, 14, "liveUpdate", F::automatic_save},
    {33, 30, 60948650, 0, K::mode, 49, "onlinesettings", F::automatic_save},
    {34, 30, 60948651, 0, K::mode, 53, "systemsettings", F::automatic_save},
    {35, 30, 60948653, 0, K::mode, 53, "option", F::automatic_save},
    {36, 30, 19661390, 0, K::quit, 0, "Exit", F::automatic_save},
    {37, -1, 60948636, 13107566, K::submenu, 0, "", F::automatic_save},
    {38, 37, 3473688, 0, K::mode, 30, "myclub", F::automatic_save},
    {39, -1, 60948637, 13107521, K::submenu, 0, "", F::automatic_save},
    {40, 39, 3473687, 0, K::mode_from, 19, "auto_resume", F::automatic_save},
    {41, 39, 3473576, 0, K::mode_from, 19, "offnew", F::beginning},
    {42, 39, 7143428, 0, K::mode_from, 19, "offload", F::save},
    {43, -1, 60948485, 13107522, K::submenu, 0, "", F::automatic_save},
    {44, 43, 3473687, 0, K::mode_from, 20, "auto_resume", F::automatic_save},
    {45, 43, 3473576, 0, K::mode_from, 20, "offnew", F::beginning},
    {46, 43, 7143428, 0, K::mode_from, 20, "offload", F::save},
};

}  // namespace

std::span<const MainChoice> main_choices() { return kChoices; }

bool needs_server(const MainChoice& c) {
  static constexpr int8_t kOnline[] = {17, 18, 19, 20, 21, 22, 23, 25, 26, 27, 32, 33, 38};
  return std::find(std::begin(kOnline), std::end(kOnline), c.id) != std::end(kOnline);
}

bool can_be_taken(const MainChoice& c, bool automatic_save) {
  constexpr int8_t kLegal = 29;
  return c.id != kLegal && (automatic_save || c.kind != MainChoice::Kind::mode_from || c.from != MainChoice::From::automatic_save);
}

MainMenu::MainMenu(Available available) : available_(std::move(available)) {}

std::vector<const MainChoice*> MainMenu::page() const {
  std::vector<const MainChoice*> out;
  for (const MainChoice& c : kChoices) if (c.parent == pages_.back()) out.push_back(&c);
  return out;
}

const MainChoice* MainMenu::submenu() const {
  for (const MainChoice& c : kChoices) if (c.id == pages_.back()) return &c;
  return nullptr;
}

void MainMenu::set_focus(size_t place) {
  const auto now = page();
  if (place < now.size() && available_(*now[place])) focus_.back() = place;
}

const MainChoice* MainMenu::confirm() {
  const auto now = page();
  if (focus() >= now.size() || !available_(*now[focus()])) return nullptr;
  const MainChoice& c = *now[focus()];
  if (c.kind != K::submenu) return &c;
  pages_.push_back(c.id);
  const auto inside = page();
  size_t first = 0;   // the first that can be taken
  while (first < inside.size() && !available_(*inside[first])) ++first;
  focus_.push_back(first);
  return nullptr;
}

bool MainMenu::back() {
  if (!in_submenu()) return false;
  pages_.pop_back();
  focus_.pop_back();
  return true;
}

}  // namespace pes::menu
