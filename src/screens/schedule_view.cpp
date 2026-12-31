#include "screens/schedule_view.h"

#include <algorithm>
#include <utility>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kWindow = "main/window", kList = kWindow + "/page/choice", kSide = kWindow + "/nextMatch", kPower = kSide + "/loaderSwf/main/info";
constexpr int kRows = 18, kFocusRow = 7;   // the first and the last row lie outside the window until the list moves
constexpr float kWidth = 1134, kSideWidth = 558;
constexpr float kSmallEmblem = 38, kFocusEmblem = 75, kOpponentEmblem = 200;
constexpr uint32_t kHeld = 18, kGlide = 2;  // pictures: 300 ms, and the film of the rows
constexpr int kLargeDate = 25;              // the font of the day in the enlarged row, and its size
constexpr float kLargeDateScale = 0.79f;
constexpr float kGripRoom = 747.07f;        // the grip of the scroll bar has its lowest place this far down
constexpr float kGaugeRoom = 354.99f;       // a full gauge is this much longer than its two ends
constexpr uint32_t kOpponentTitle = 0x2BD007C, kClubRanking = 0x190085, kLeaguePlace = 0x1900B4;

ui::Library& with(ui::Library& lib) {
  for (const char* p : {"general/schedule", "parts/teamPower"}) lib.open(std::string("common/menu/") + p + ".bin");
  return lib;
}

std::string row(int i) { return i == kFocusRow ? kList + "/listItem_7" : kList + (i < kFocusRow ? "/listItems_0" : "/listItems_1") + "/listItem_" + std::to_string(i); }

}  // namespace

const char* icon_label(ScheduleDay::Icon i) {
  using enum ScheduleDay::Icon;
  switch (i) {
    case none: break;
    case competition: return "scheduleIcon_compeEmblem";
    case info: return "scheduleIcon_info";
    case negotiation: return "scheduleIcon_negotiation";
    case record: return "scheduleIcon_record";
    case offer_club: return "scheduleIcon_offerClub";
    case offer_nation: return "scheduleIcon_offerNational";
    case match_club: return "scheduleIcon_matchClub";
    case match_nation: return "scheduleIcon_matchNational";
    case international: return "scheduleIcon_international";
  }
  return "";
}

ScheduleView::ScheduleView(ui::Library& lib, std::vector<ScheduleDay> days, size_t focus)
    : lib_(with(lib)), days_(std::move(days)), focus_(std::min(focus, days_.empty() ? 0 : days_.size() - 1)), scene_(lib, "schedule") {
  // The dashes that stand for what is missing are always there; the layout shows them when it is told that nothing is known.
  for (const char* p : {"/hyphen", "/hyphens_0/hyphen_0", "/hyphens_0/hyphen_1", "/hyphens_1/hyphen_0", "/hyphens_1/hyphen_1", "/loaderSwf/main/info/hyphens/hyphen_0", "/loaderSwf/main/info/hyphens/hyphen_1", "/loaderSwf/main/info/hyphens/hyphen_2"})
    scene_.part(kSide + p).text = "-";
  static const std::array<std::pair<const char*, uint32_t>, 3> items{{{"/FW_item", 6619167}, {"/MF_item", 6619153}, {"/DF_item", 6619139}}};
  for (const auto& [item, text] : items) scene_.part(kPower + item).text = std::string(lib.text(text).value_or(""));
  for (int i = 0; i < kRows; ++i)
    for (const char* e : {"/icons/emblemCompe", "/infoMatchEmblem/emblem_home", "/infoMatchEmblem/emblem_away"}) scene_.part(row(i) + e).flat = true;
  scene_.part(kSide + "/loaderSwf/main/emblem/emblem").flat = true;
  ui::headline(scene_, kSide + "/headline", std::string(lib.text(kOpponentTitle).value_or("")), kSideWidth);
  show();
}

void ScheduleView::show() {
  ui::headline(scene_, kWindow + "/headline", days_.empty() ? "" : days_[focus_].month, kWidth);
  for (int i = 0; i < kRows; ++i) {
    const std::string r = row(i);
    const long at = long(focus_) + i - kFocusRow;
    const bool there = at >= 0 && at < long(days_.size());
    const ScheduleDay d = there ? days_[size_t(at)] : ScheduleDay{};
    const float emblem = i == kFocusRow ? kFocusEmblem : kSmallEmblem;
    using Kind = ScheduleDay::Kind;
    scene_.part(r).label = d.kind == Kind::match ? "info_match" : d.kind == Kind::event ? "info_event" : "info_blank";
    ui::Part& date = scene_.part(r + "/date");
    // The season closes into a ring: before its first day and after its last stand the dates of the other end, without what is on them.
    const long n = long(days_.size());
    date.text = n ? std::to_string(days_[size_t((at % n + n) % n)].day) : "";
    date.align = 1;
    scene_.part(r + "/event").text = d.kind == Kind::match && i != kFocusRow ? "" : d.text;
    if (i == kFocusRow) {
      date.font = kLargeDate;
      date.text_scale = kLargeDateScale;
      date.text_colour = scene_.part(r + "/event").text_colour = ui::kFocusedText;
      scene_.part(r + "/plate").label = "cursorOver";
    }
    scene_.part(r + "/icons").visible = d.icon != ScheduleDay::Icon::none;
    scene_.part(r + "/icons").label = icon_label(d.icon);
    // The emblem in the enlarged row stands on its light plate, the others on the dark edge of the list.
    scene_.part(r + "/icons/emblemCompe").file = d.competition ? competition_emblem(lib_, d.competition, emblem, i == kFocusRow ? Ground::light : Ground::dark) : "";
    const std::string words = r + (i == kFocusRow ? "/infoMatch" : "/infoMatchText");
    for (size_t side = 0; side < 2; ++side) {
      const std::string s = side ? "_away" : "_home";
      scene_.part(r + "/infoMatchEmblem/emblem" + s).file = d.kind == Kind::match ? team_emblem(lib_, d.teams[side], kSmallEmblem, Ground::light) : "";
      scene_.part(words + "/teamName" + s).text = d.names[side];
      scene_.part(words + "/score" + s).text = d.goals ? (*d.goals)[side] : "";
    }
    scene_.part(words + "/text_hyphen").text = d.kind == Kind::match ? "-" : "";
  }
  const float down = days_.size() < 2 ? 0 : kGripRoom * float(focus_) / float(days_.size() - 1);
  scene_.part(kWindow + "/fakeScroll/scroll/scroll_pinch").move.second = down;
}

bool ScheduleView::to(size_t day) {
  if (day == focus_) return false;
  focus_ = day;
  show();
  return true;
}

bool ScheduleView::hold(bool earlier, bool later, uint32_t now) {
  if (!earlier && !later) { held_.reset(); return false; }
  if (!held_) held_ = now;
  else if (now - *held_ < kHeld) return false;
  if (moved_ && now - *moved_ < kGlide) return false;
  later = !earlier;
  if (days_.empty() || !to(later ? std::min(focus_ + 1, days_.size() - 1) : focus_ ? focus_ - 1 : 0)) return false;
  ui::Part& list = scene_.part(kList);
  list.label = later ? "scroll_up" : "scroll_down";
  list.since = now - 1;   // the picture of the press shows the film's second one already
  moved_ = now;
  return true;
}

bool ScheduleView::month(bool later) {
  if (days_.empty()) return false;
  const size_t first = focus_ - std::min(focus_, size_t(days_[focus_].day - 1));
  if (!later) return to(first ? focus_ - size_t(days_[first - 1].day) : 0);
  size_t last = focus_;
  while (last + 1 < days_.size() && days_[last + 1].day != 1) ++last;
  // By the length of the month in the focus, and the season is a ring: 31 May leads to its first day.
  return to(last + 1 == days_.size() ? last : (focus_ + size_t(days_[last].day)) % days_.size());
}

void ScheduleView::opponent(const std::optional<Opponent>& o) {
  scene_.part(kPower).label = o ? "teamPower_active" : "teamPower_inactive";
  scene_.part(kSide).label = !o ? "nextMatchInfo_none" : o->place.empty() ? "nextMatchInfo_ranking" : "nextMatchInfo_all";
  scene_.part(kSide + "/myTeamName").text = o ? o->name : "";
  scene_.part(kSide + "/loaderSwf/main/emblem/emblem").file = team_emblem(lib_, o ? o->team : 0, kOpponentEmblem);
  if (!o) return;
  static const std::array<const char*, 3> values{"paramValue_ofe", "paramValue_def", "paramValue_spd"};
  for (size_t i = 0; i < 3; ++i) {
    scene_.part(kPower + "/parameter/" + values[i]).text = std::to_string(o->lines[i]);
    const std::string gauge = kPower + "/parameter/gaugeTL_" + std::to_string(i);
    const float full = float(o->lines[i]) / 100;
    scene_.part(gauge).visible = full > 0;
    scene_.part(gauge + "/gaugeTL_1").widen = full;
    scene_.part(gauge + "/gaugeTL_2").move.first = -kGaugeRoom * (1 - full);
  }
  scene_.part(kPower + "/parameter/star/starValue").frame = 1 + uint32_t(o->stars * 2);   // one frame for every half star
  scene_.part(kSide + "/nextMatchInfo_1/myTeamRanking_item").text = std::string(lib_.text(kClubRanking).value_or(""));
  scene_.part(kSide + "/nextMatchInfo_1/myTeamRanking_value").text = o->rank.empty() ? "-" : o->rank;
  scene_.part(kSide + "/nextMatchInfo_0/myTeamPlace_item").text = std::string(lib_.text(kLeaguePlace).value_or(""));
  scene_.part(kSide + "/nextMatchInfo_0/myTeamPlace_value").text = o->place;
}

}  // namespace pes::screens
