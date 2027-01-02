#include "side_choice_page.h"

#include <utility>

namespace pes::platform {
namespace {

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kCoachMode = 65575, kEditPreset = 4522016, kSelectPreset = 4521993;   // texts of the game

}  // namespace

using menu::SideChoice;

SideChoicePage::SideChoicePage(Pages& pages, SideChoice& sides, const UserSettings& user, uint32_t now)
    : pages_(pages), sides_(sides), user_(user), view_(pages.lib(), sides, names(), now) {}

void SideChoicePage::act(const MenuInput& in, uint32_t now) {
  bool changed = false;
  for (size_t i = 1; i < SideChoice::kPads; ++i) {
    const GuestPad& g = in.guests[i - 1];
    if (sides_.pad(i).connected != g.connected) { sides_.connect(i, g.connected); changed = true; }
    changed |= press(i, g.sideways, g.y, g.trigger);
  }
  const int by = !in.step ? 0 : in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
  changed |= press(0, by, in.y, in.trigger);
  if (changed) view_.show(sides_, names(), now);
  if (in.back) back(now);
  else if (in.x) edits_ = true, open_preset(pages_, user_.values, sides_.pad(0).user, now);
  else if (in.confirm) next(now);
}

void SideChoicePage::again(uint32_t now) {
  if (std::exchange(edits_, false)) user_.write();
  else returned(now);
  view_.show(sides_, names(), now);
}

std::vector<ui::ButtonHint> SideChoicePage::hints() const {
  const auto text = [this](uint32_t n) { return pages_.text(n); };
  return {{ui::kConfirmButton, text(kConfirm)}, {ui::kReturnButton, text(kReturn)}, {ui::kXButton, text(kEditPreset)}, {ui::kYButton, text(kCoachMode)}, {ui::kLeftTrigger, text(kSelectPreset), ui::kRightTrigger}};
}

bool SideChoicePage::press(size_t pad, int sideways, bool y, int trigger) {
  bool changed = sideways && sides_.move(pad, sideways);
  if (y) changed |= sides_.coach(pad);
  if (trigger) sides_.user(pad, trigger), changed = true;
  return changed;
}

screens::SideChoiceView::Names SideChoicePage::names() const {
  screens::SideChoiceView::Names out;
  for (size_t i = 0; i < out.size(); ++i) out[i] = preset_name(pages_, user_.values, sides_.pad(i).user);
  return out;
}

}  // namespace pes::platform
