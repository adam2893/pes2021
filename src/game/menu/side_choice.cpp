#include "menu/side_choice.h"

#include <algorithm>

namespace pes::menu {

SideChoice::SideChoice(uint8_t user) {
  for (Pad& p : pads_) p.user = user;
  pads_[0].connected = true;
  pads_[0].place = Place::home;
}

SideChoice::SideChoice(uint8_t user, Place manager) : SideChoice(user) {
  pads_[0].place = manager;
  stays_ = true;
}

void SideChoice::connect(size_t i, bool is) {
  if (i == 0 || pads_[i].connected == is) return;
  pads_[i] = {.connected = is, .user = pads_[i].user};
}

SideChoice::Place SideChoice::beside(size_t i, int by) const {
  const int step = i != 0 ? 1 : stays_ ? 0 : 2;   // the main one has no middle
  return Place(std::clamp(int(pads_[i].place) + by * step, 0, 2));
}

bool SideChoice::coached(Place side) const {
  return std::any_of(pads_.begin(), pads_.end(), [&](const Pad& p) { return p.connected && p.coach && p.place == side; });
}

bool SideChoice::move(size_t i, int by) {   // 0x140C67970
  Pad& p = pads_[i];
  const Place to = beside(i, by);
  if (!p.connected || to == p.place) return false;
  if (i != 0 && p.coach) return false;
  if (to != Place::middle && coached(to)) return false;
  p.coach = false;
  p.place = to;
  return true;
}

bool SideChoice::coach(size_t i) {   // 0x140C68500, 0x140C686E0
  Pad& p = pads_[i];
  if (!p.connected) return false;
  if (p.coach) { p.coach = false; return true; }
  if (p.place == Place::middle || (i != 0 && p.place == pads_[0].place) || coached(p.place)) return false;
  return p.coach = true;
}

void SideChoice::user(size_t i, int by) {
  if (pads_[i].connected) pads_[i].user = uint8_t((pads_[i].user + by + int(kPresets)) % int(kPresets));
}

}  // namespace pes::menu
