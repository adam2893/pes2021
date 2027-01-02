// The pages "General Settings" and "Stadium" of a match's menu (layouts matchMenuSettingList, matchMenuStadium): rows with a sign, a name and a word that
// left and right change; above them an explanation, the ball, or the ground with five signs for the weather.
// Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "menu/match_settings.h"
#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class MatchSettingsView {
 public:
  struct Row { std::string name, value; bool locked = false; };
  enum class Kind : uint8_t { rules, place };
  MatchSettingsView(ui::Library& lib, Kind kind, const std::string& title, std::vector<Row> rows, uint32_t now);

  void rows(std::vector<Row> rows, uint32_t now);
  bool move(ui::Step step, uint32_t now);          // up and down; a locked row is passed over
  size_t focus() const { return focus_; }

  void help(std::string text);                     // over the rows of the rules, in place of the ball
  void picture(uint16_t id, size_t number, size_t of);   // a ball or a ground, or what its list has for none; its number in the list, from 1
  void signs(const std::array<menu::MatchPlace::Look, 5>& looks);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;

 private:
  void show(uint32_t now);

  Kind kind_;
  std::vector<Row> rows_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
