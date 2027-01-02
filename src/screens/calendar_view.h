// The original's page of the passing days: two weeks as a sheet of a calendar, over which the light goes from the day of the last stop to that of the new
// one, and above them a picture of what the day is about. It runs by itself and ends by itself. It shows what it is given and knows no career.
// Evidence: FINDINGS 2026-12-30 (the calendar between two stops).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "screens/schedule_view.h"
#include "ui/scene.h"

namespace pes::screens {

// What stands above the days.
struct CalendarPicture {
  enum class Kind : uint8_t { none, event, draw, match } kind = Kind::none;   // draw: of a competition, with its emblem
  int ground = 0;                         // the picture behind it, by the number of its file
  std::string text;                       // of the event, or competition and round of the match
  uint32_t competition = 0;               // by its emblem's number, 0: none is shown
  std::array<uint32_t, 2> teams{};        // by their emblems' numbers
  std::array<std::string, 2> names;
};

struct CalendarContent {
  static constexpr size_t kLead = 2, kSheet = 14, kMost = 28;   // days before the first; days on a sheet; more days than kMost do not pass at once
  struct Day {
    int day = 0;                          // of the month
    ScheduleDay::Icon icon = ScheduleDay::Icon::none;
    uint32_t competition = 0;
    std::string title;                    // the line above the picture while the light is here
  };
  std::vector<Day> days;                  // from kLead days before the first on, whole sheets
  size_t passed = 1;                      // from the first day to the last, 1 to kMost
  CalendarPicture first, last;
  bool last_comes_late = false;           // the last day's icon and picture appear only after the light has stood there for a while
};

class CalendarView {
 public:
  CalendarView(ui::Library& lib, CalendarContent content, uint32_t now);

  void go(uint32_t now);                  // to be called with every picture; may also come later
  bool over() const { return step_ == Step::over; }
  size_t days() const { return done_; }   // that have passed so far
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  enum class Step : uint8_t { opening, day, turning, standing, resting, leaving, over };
  void next();                            // what is due at due_
  void light(size_t cell);
  void cursor(size_t row, const char* label, uint32_t since);
  void date(size_t row, std::string text);
  void turn_sheet();
  void sheet(size_t first_row, size_t first_day);
  void picture(const CalendarPicture& p);
  void title();
  size_t sheet_day() const { return done_ + CalendarContent::kLead; }

  ui::Library& lib_;
  CalendarContent c_;
  ui::Scene scene_;
  Step step_ = Step::opening;
  uint32_t born_, due_, left_ = 0;
  size_t done_ = 0, cell_ = CalendarContent::kLead, top_ = 0;   // days passed; the cell with the light; the first day of the sheet
};

}  // namespace pes::screens
