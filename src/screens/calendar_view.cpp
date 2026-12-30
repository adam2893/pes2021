#include "screens/calendar_view.h"

#include <algorithm>
#include <cstdio>
#include <string_view>
#include <utility>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kWindow = "main/window", kPage = kWindow + "/page", kAbove = kWindow + "/image/loaderSwf_upon/image", kMatch = kAbove + "/imageMatch";
constexpr float kWidth = 1422;
constexpr float kDayEmblem = 120, kTeamEmblem = 186, kCompetitionEmblem = 108;
constexpr uint32_t kTitle = 1638982, kNextMatch = 1966358;   // texts of the game
// Of the days' numbers, as in the captures; the layout names none of the three. Colour: palette id, white.
constexpr int kDateColour = 1, kDateFont = 21;
constexpr float kDateScale = 0.5625f;
constexpr uint32_t kSecond = 60;            // the page rests this long before the first day, before a late icon and at the end
// How long the layout's clips play, in pictures.
constexpr uint32_t kDay = 19, kFastDay = 9, kTurn = 10, kIcon = 29;

ui::Library& with(ui::Library& lib) {
  lib.open("common/menu/general/scheduleProceed.bin");
  return lib;
}

std::string row(size_t i) { return kPage + "/choiceGroup/choice/listItem_" + std::to_string(i); }

}  // namespace

CalendarView::CalendarView(ui::Library& lib, CalendarContent content, uint32_t now)
    : lib_(with(lib)), c_(std::move(content)), scene_(lib, "scheduleProceed"), born_(now), due_(now + ui::movement_length(lib, ui::Movement::in) + kSecond) {
  constexpr size_t kMargin = CalendarContent::kSheet;
  c_.passed = std::clamp<size_t>(c_.passed, 1, CalendarContent::kMost);
  c_.days.resize(std::max(c_.days.size(), c_.passed + CalendarContent::kLead + 2 * kMargin));
  ui::headline(scene_, kWindow + "/headline", std::string(lib.text(kTitle).value_or("")), kWidth);
  scene_.part(kPage).label = "calendar_stop";
  sheet(CalendarContent::kSheet, 0);
  cursor(CalendarContent::kSheet + cell_, "cursor_show", now);
  picture(c_.first);
  title();
}

void CalendarView::cursor(size_t at, const char* label, uint32_t since) {
  const std::string r = row(at);
  const bool here = std::string_view(label) != "cursor_off" && std::string_view(label) != "cursor_hide";
  scene_.part(r).label = label;
  scene_.part(r).since = since;
  ui::Part& plate = scene_.part(r + "/plate_0");
  plate.label = here ? "cursorOver" : "cursorOut";
  plate.since = since;
}

void CalendarView::date(size_t at, std::string text) {
  ui::Part& p = scene_.part(row(at) + "/date");
  p.text = std::move(text);
  p.align = 1;
  p.text_colour = kDateColour;
  p.font = kDateFont;
  p.text_scale = kDateScale;
}

void CalendarView::sheet(size_t first_row, size_t first_day) {
  for (size_t i = 0; i < CalendarContent::kSheet; ++i) {
    const CalendarContent::Day& d = c_.days[first_day + i];
    const std::string r = row(first_row + i);
    const bool late = c_.last_comes_late && first_day + i == c_.passed + CalendarContent::kLead;
    cursor(first_row + i, "cursor_off", 0);
    date(first_row + i, std::to_string(d.day));
    scene_.part(r + "/icon/iconType").label = icon_label(late ? ScheduleDay::Icon::none : d.icon);
    scene_.part(r + "/icon/iconType/emblemCompe").flat = true;
    scene_.part(r + "/icon/iconType/emblemCompe").file = competition_emblem(lib_, d.competition, kDayEmblem, Ground::light);
  }
}

void CalendarView::title() { scene_.part(kWindow + "/listHeader/schedule").text = c_.days[sheet_day()].title; }

void CalendarView::picture(const CalendarPicture& p) {
  using Kind = CalendarPicture::Kind;
  char name[32];
  std::snprintf(name, sizeof name, "%02d", p.ground);
  lib_.open(std::string("common/menu/general/scheduleProceed_tex/scheduleProceed_bg_") + name + ".bin");
  scene_.part(kWindow + "/image/scheduleProceed_bg").picture = std::string("scheduleProceed-bg-") + name;
  scene_.part(kWindow + "/image/loaderSwf_upon").visible = p.kind != Kind::none;
  scene_.part(kAbove).label = p.kind == Kind::match ? "image_match" : p.kind == Kind::draw ? "image_eventDraw" : "image_event";
  scene_.part(kAbove + "/event").text = p.text;
  scene_.part(kAbove + "/emblemCompe").flat = true;
  scene_.part(kAbove + "/emblemCompe").file = competition_emblem(lib_, p.competition, kCompetitionEmblem);
  scene_.part(kMatch + "/nextMatch").text = std::string(lib_.text(kNextMatch).value_or(""));
  scene_.part(kMatch + "/matchSchedule").text = p.text;
  for (size_t side = 0; side < 2; ++side) {
    const std::string s = side ? "_away" : "_home";
    scene_.part(kMatch + "/emblem" + s).file = team_emblem(lib_, p.teams[side], kTeamEmblem);
    scene_.part(kMatch + "/teamName" + s).text = p.names[side];
  }
}

void CalendarView::light(size_t cell) {
  const bool fast = c_.passed >= CalendarContent::kSheet;
  cursor(CalendarContent::kSheet + cell, fast ? "cursor_showFast" : "cursor_show", due_);
  cell_ = cell;
  step_ = Step::day;
  due_ += fast ? kFastDay : kDay;
}

// The old sheet moves out above the new one.
void CalendarView::turn_sheet() {
  constexpr size_t kSheet = CalendarContent::kSheet;
  sheet(0, top_);
  top_ += kSheet;
  sheet(kSheet, top_);
  scene_.part(kPage).label = "calendar_scroll";
  scene_.part(kPage).since = due_;
  step_ = Step::turning;
  due_ += kTurn;
}

void CalendarView::next() {
  constexpr size_t kSheet = CalendarContent::kSheet;
  switch (step_) {
    case Step::opening:
    case Step::day: {
      if (done_ == c_.passed) {
        step_ = c_.last_comes_late ? Step::standing : Step::resting;
        due_ += kSecond;
        return;
      }
      ++done_;
      const bool turn = cell_ + 1 >= kSheet;
      if (!turn) {
        cursor(kSheet + cell_, "cursor_hide", due_);
        light(cell_ + 1);
      } else {
        turn_sheet();
        cursor(cell_, "cursor_on", due_);
      }
      if (!c_.last_comes_late && done_ == std::max<size_t>(1, c_.passed / 2)) picture(c_.last);
      title();
      return;
    }
    case Step::turning:
      // With a whole sheet or more to go the original turns once more at once; the change of the picture may fall into the days it skips.
      if (c_.passed - done_ >= kSheet) {
        turn_sheet();
        done_ += kSheet;
      } else {
        light(0);
      }
      return;
    case Step::standing: {
      const std::string r = row(kSheet + cell_) + "/icon";
      scene_.part(r + "/iconType").label = icon_label(c_.days[sheet_day()].icon);
      scene_.part(r).label = "iconVisible_show";
      scene_.part(r).since = due_;
      picture(c_.last);
      step_ = Step::resting;
      due_ += kIcon + kSecond;
      return;
    }
    case Step::resting:
      step_ = Step::leaving;
      left_ = due_;
      due_ += ui::movement_length(lib_, ui::Movement::out);
      return;
    case Step::leaving:
      step_ = Step::over;
      return;
    case Step::over: return;
  }
}

void CalendarView::go(uint32_t now) {
  while (step_ != Step::over && now >= due_) next();
}

ui::DrawList CalendarView::draw(uint32_t now, ui::SceneReport* report) const {
  CalendarView v = *this;   // the picture of a moment does not depend on whether the pictures before it were drawn
  v.go(now);
  if (v.over()) return {};
  const bool leaving = v.step_ == Step::leaving;
  ui::move_page(v.lib_, v.scene_.part(kWindow), leaving ? ui::Movement::out : ui::Movement::in, now - (leaving ? v.left_ : v.born_));
  return v.scene_.draw(now, report);
}

}  // namespace pes::screens
