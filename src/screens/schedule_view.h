// The original's schedule as a picture: the days of the season one below the other with the one in the focus enlarged, and beside them the opponent of
// that day's match with the strength of its lines. It shows what it is given and knows no career.
// Evidence: FINDINGS 2026-12-29 (the schedule).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

struct ScheduleDay {
  enum class Kind : uint8_t { blank, event, match } kind = Kind::blank;
  // The small pictures of the original for an event, by its own numbers.
  enum class Icon : uint8_t { none, competition, info, negotiation, record, offer_club, offer_nation, match_club, match_nation, international } icon = Icon::none;
  std::string month;                      // the headline while the day is in the focus
  int day = 0;                            // of the month
  std::string text;                       // of the event, or of the match in the enlarged row
  uint32_t competition = 0;               // of the match, by its emblem's number
  std::array<uint32_t, 2> teams{};        // by their emblems' numbers
  std::array<std::string, 2> names;
  std::optional<std::array<std::string, 2>> goals;
};

const char* icon_label(ScheduleDay::Icon icon);   // how the layouts call it

struct Opponent {
  uint32_t team = 0;
  std::string name;
  std::array<int, 3> lines{};             // forwards, midfield, defence: 0 to 100
  float stars = 0;                        // 0 to 5
  std::string rank;                       // among the clubs; empty: none
  std::string place;                      // in the competition; empty: none yet
};

class ScheduleView {
 public:
  ScheduleView(ui::Library& lib, std::vector<ScheduleDay> days, size_t focus);

  // Both say false when nothing moved.
  // To be told for every picture whether up and down are held: a day at once, and after 300 ms one more each time the rows have come to rest.
  bool hold(bool earlier, bool later, uint32_t now);
  bool month(bool later);                 // to the same day of the month before or after, in the first and the last month to the season's end
  size_t focus() const { return focus_; }
  void opponent(const std::optional<Opponent>& o);   // of the day in the focus; to be told after every move
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show();
  bool to(size_t day);
  ui::Library& lib_;
  std::vector<ScheduleDay> days_;
  size_t focus_;
  std::optional<uint32_t> held_, moved_;  // since when up or down is held, and the small rows glide
  ui::Scene scene_;
};

}  // namespace pes::screens
