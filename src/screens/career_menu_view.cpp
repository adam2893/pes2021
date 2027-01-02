#include "screens/career_menu_view.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>

#include "ui/shared_parts.h"
#include "ui/text.h"

namespace pes::screens {
namespace {

constexpr float kCannotBeTaken = 0.4f;     // strength of such a choice, as on the main menu
constexpr float kSmallText = 0.667f;       // the layout's scale for the small texts
constexpr uint32_t kRankings = 0x1A0005, kNext = 0x1B0000, kFollowers = 0x3300BF, kPartners = 0x3300C1;   // texts the program sets
const std::string kNews = "main/window/p_news/";
constexpr size_t kNewsLines = 4;   // at a time
const std::string kTab = "main/window/p_menu/c_menu_", kPanel = "main/window/p_newsMenu/c_newsChoice_", kListPage = "main/window/pGroup_deepSub/p_subDeep_3",
                  kEntry = kListPage + "/c_sub_";
constexpr size_t kListPlaces = 7;
constexpr uint32_t kListThere = 11;        // pictures in which the list comes

ui::Library& with_packages(ui::Library& lib) {
  for (const char* p : {"general/modeMainMenuFl", "parts/cmnIconNew"}) lib.open("common/menu/" + std::string(p) + ".bin");
  for (const char* p : {"compe_acl", "compe_pes", "compe_icc"}) lib.open("common/menu/general/modeMainMenuFl_tex/mainMenu_" + std::string(p) + ".bin");
  return lib;
}

std::string at(const std::string& prefix, size_t n) { return prefix + std::to_string(n); }

}  // namespace

size_t ranking_window(size_t teams, size_t own) { return teams <= kRankingRows || own < 5 ? 0 : std::min(own - 5, teams - kRankingRows); }

CareerMenuView::CareerMenuView(ui::Library& lib, menu::CareerMenu& menu, CareerMenuContent content, uint32_t now)
    : lib_(with_packages(lib)), menu_(menu), content_(std::move(content)), info_(lib, "modeMainMenuFl"), bar_(lib, "modeMainMenuFlMenu"), list_(lib, "modeMainMenuFlDialog") {
  fill_page();
  news_since_ = now;
  show_focus(now);
  if (menu_.entry()) show_list(now, true);
}

std::string CareerMenuView::text(uint32_t number) const {
  const auto t = lib_.text(number);
  if (!t) throw std::runtime_error("no text " + std::to_string(number));
  return std::string(*t);
}

void CareerMenuView::fill_page() {
  const CareerMenuContent& c = content_;
  const Ground ground = ground_of(c.colour);
  const char* const on_colour = ground == Ground::light ? "emblemColor_black" : "emblemColor_white";
  const auto boxes = info_.boxes(0), bar_boxes = bar_.boxes(0);
  const auto width = [](const auto& all, const std::string& p) { const ui::Box& b = all.at(p); return b.x1 - b.x0; };
  const auto put = [&](const std::string& p, const std::string& t) { info_.part(p).text = t; };
  const auto lines = [&](const std::string& p, const std::string& t) {
    ui::TextStyle small;
    small.scale = kSmallText;
    small.wrap = true;
    return ui::wrapped_lines(t, width(boxes, p + "0"), small, [&](int n) { return lib_.font(n); });
  };

  // The bar with the tabs.
  const ui::Colour tint{c.colour.r, c.colour.g, c.colour.b, 255};
  const std::string menu = "main/window/p_menu";
  bar_.part(menu).label = on_colour;
  bar_.part(menu + "/menuPlate").tint = tint;
  bar_.part(menu + "/emblem").file = team_emblem(lib_, c.team, width(bar_boxes, menu + "/emblem"), ground);
  for (size_t i = 0; i < menu_.tabs().size(); ++i) {
    const auto& tab = menu_.tabs()[i];
    const std::string t = at(kTab, i);
    bar_.part(t + "/menuTextGroup/menuText/itemName").text = text(tab.title.text);
    bar_.part(t + "/menuTextGroup").label = menu_.available(tab) ? "choiceState_active" : "choiceState_inactive";
    bar_.part(t + "/menuTextGroup/menuText").label = on_colour;
    bar_.part(t + "/menuNewAlertGroup").label = menu_.is_new(tab) ? "newIcon_on" : "newIcon_off";
    bar_.part(t + "/menuNewAlertGroup/menuNewAlert").label = on_colour;
  }

  // Diary and news.
  info_.part("main/window/p_journal").label = "journal_start";
  info_.part("main/window/p_journal/journal_img").label = "journalImage_blank";
  const std::string remark = "main/window/p_journal/journal_text/journal_text_";
  const auto diary = lines(remark, c.diary);
  for (size_t i = 0; i < std::min<size_t>(5, diary.size()); ++i) put(at(remark, i), diary[i]);
  info_.part("main/window/p_news").label = "news_stop";
  for (const char* p : {"d_news_current", "d_news_previous"}) info_.part(kNews + p).visible = false;
  info_.part(kNews + "newsNumberGroup0").visible = !c.news.empty();
  for (const auto& n : c.news) news_lines_.push_back(lines(kNews + "newsText/news_text_", n.text));
  show_news();
  show_picture("d_news_current", story_);

  // The ranking.
  put("main/window/p_leagueRank/leagueRank_listHeader", text(kRankings));
  for (size_t i = 0; i < kRankingRows; ++i) {
    const std::string row = at(at(kPanel, 2) + "/d_leagueRank_", i);
    bar_.part(row).visible = i < c.ranking.size();
    if (i >= c.ranking.size()) continue;
    const auto& r = c.ranking[i];
    bar_.part(row + "/leagueRank_rank").text = r.place;
    bar_.part(row + "/leagueRank_teamName").text = r.name;
    bar_.part(row + "/leagueRank_point").text = r.points;
    bar_.part(row + "/leagueRank_emblem").file = team_emblem(lib_, r.team, width(bar_boxes, row + "/leagueRank_emblem"));
  }

  // Four matches.
  for (size_t i = 0; i < 4; ++i) {
    const std::string d = at("main/window/p_schedule/d_schedule_", i);
    info_.part(d).visible = i < c.matches.size();
    if (i >= c.matches.size()) continue;
    const auto& m = c.matches[i];
    info_.part(d).label = m.score ? "schedule_result" : "schedule_match";
    info_.part(d + "/emblemCompe").file = competition_emblem(lib_, m.competition, width(boxes, d + "/emblemCompe"));
    info_.part(d + "/schedule_emblem_home").file = team_emblem(lib_, m.home, width(boxes, d + "/schedule_emblem_home"));
    info_.part(d + "/schedule_emblem_away").file = team_emblem(lib_, m.away, width(boxes, d + "/schedule_emblem_away"));
    info_.part(d + "/schedule_next").label = m.next ? "next_on" : "next_off";
    put(d + "/schedule_next/schedule_next", text(kNext));
    put(d + "/schedule_time", m.time);
    put(d + "/schedule_stadium", m.stadium);
    put(d + "/schedule_date", m.date);
    if (!m.score) continue;
    const std::string s = d + "/schedule_score";
    info_.part(s).label = m.score->penalties ? "pkScore_on" : "pkScore_off";
    put(s + "/score_home", m.score->home);
    put(s + "/score_away", m.score->away);
    put(s + "/score_hyphen", "-");
    if (!m.score->penalties) continue;
    put(s + "/pkScore_home", (*m.score->penalties)[0]);
    put(s + "/pkScore_away", (*m.score->penalties)[1]);
  }

  // Followers and partners.
  const std::string info = "main/window/p_info";
  info_.part(info).label = on_colour;
  info_.part(info + "/emblemBaseFollower").tint = tint;
  info_.part(info + "/emblem_follower").file = team_emblem(lib_, c.followed, width(boxes, info + "/emblem_follower"), ground);
  put(info + "/follower_listHeader", text(kFollowers));
  put(info + "/follower_hashtag", c.hashtag);
  put(info + "/follower_number", c.followers);
  put(info + "/sponsor_listHeader", text(kPartners));
  for (size_t i = 0; i < 3; ++i)
    info_.part(at(info + "/loaderTex_sponsor_", i)).file = "common/demo/fixdemoobj/item_backboard_" + std::string(c.national ? "national" : "club") +
        "/sourceimages/tga/#windx11/edit_sponsor_0" + std::to_string(i + 1) + (c.national ? "_v2" : "") + "_bsm_alp.ftex";
}

void CareerMenuView::show_news() {
  const auto& news = content_.news;
  if (news.empty()) return;
  const std::string dots = kNews + "newsNumberGroup0", count = "setNumNews_" + std::to_string(news.size());
  info_.part(dots).label = count;
  info_.part(dots + "/newsNumberGroup1").label = count;
  for (size_t i = 0; i < news.size(); ++i) info_.part(at(dots + "/newsNumberGroup1/newsNumber_", i)).label = i == story_ ? "newsNumber_active" : "newsNumber_inactive";
  info_.part(kNews + "newsText/news_title").text = news[story_].title;
  const auto& lines = news_lines_[story_];
  for (size_t i = 0; i < kNewsLines; ++i) {
    const size_t line = sheet_ * kNewsLines + i;
    info_.part(at(kNews + "newsText/news_text_", i)).text = line < lines.size() ? lines[line] : "";
  }
}

// 0x140CD6220.
void CareerMenuView::show_picture(const std::string& place, size_t story) {
  const std::string p = kNews + place;
  info_.part(p).visible = story < content_.news.size();
  if (story >= content_.news.size()) return;
  const auto& n = content_.news[story];
  const auto boxes = info_.boxes(0);
  const auto width = [&](const std::string& part) { const auto b = boxes.find(part); return b == boxes.end() ? 200.0f : b->second.x1 - b->second.x0; };
  info_.part(p).label = n.competition ? "newsImage_textureEmblemCompe" : n.team ? "newsImage_textureEmblemTeam" : "newsImage_texture";
  info_.part(p + "/loaderTex").picture = n.picture;
  if (n.competition) info_.part(p + "/emblemCompe").file = competition_emblem(lib_, *n.competition, width(p + "/emblemCompe"));
  if (n.team) info_.part(p + "/emblem").file = team_emblem(lib_, *n.team, width(p + "/emblem"));
}

bool CareerMenuView::more_news() const { return content_.news.size() > 1 || (!news_lines_.empty() && news_lines_[story_].size() > kNewsLines); }

bool CareerMenuView::turn_news(bool back, uint32_t now) {
  if (!more_news()) return false;
  const size_t n = content_.news.size(), before = story_;
  if (back && sheet_ > 0) --sheet_;
  else if (!back && (sheet_ + 1) * kNewsLines < news_lines_[story_].size()) ++sheet_;
  else story_ = back ? (story_ + n - 1) % n : (story_ + 1) % n, sheet_ = 0;
  news_since_ = now;
  show_news();
  if (story_ != before) {
    show_picture("d_news_previous", before);
    show_picture("d_news_current", story_);
    info_.part("main/window/p_news").label = "news_change";
    info_.part("main/window/p_news").since = now;
  }
  return true;
}

void CareerMenuView::run_news(uint32_t now) {
  constexpr uint32_t kStays = 8 * 60;
  if (now - std::min(now, news_since_) >= kStays) turn_news(false, now);
}

void CareerMenuView::show_focus(uint32_t now) {
  const auto over = [&](ui::Scene& s, const std::string& p, bool focused) {
    const char* label = focused ? "cursorOver" : "cursorOut";
    if (s.part(p).label == label) return;
    s.part(p).label = label;
    s.part(p).since = now;
  };
  for (size_t i = 0; i < menu_.tabs().size(); ++i) over(bar_, at(kTab, i), !menu_.panel() && menu_.tab() == i);
  for (size_t i = 0; i < menu::CareerMenu::kPanels; ++i) over(bar_, at(kPanel, i), menu_.panel() == menu::CareerMenu::Panel(i));
  const bool ranking = menu_.panel() == menu::CareerMenu::Panel::ranking;   // long names run while the focus is on them
  for (size_t i = 0; i < content_.ranking.size(); ++i) {
    auto& name = bar_.part(at(at(kPanel, 2) + "/d_leagueRank_", i) + "/leagueRank_teamName");
    if (ranking != name.scroll_since.has_value()) name.scroll_since = ranking ? std::optional(now) : std::nullopt;
  }
  if (!menu_.entry()) return;
  for (size_t i = 0; i < kListPlaces; ++i) {
    over(list_, at(kEntry, i) + "/subGroup", menu_.entry() == i);
    over(list_, at(kEntry, i) + "/subGroup/plate", menu_.entry() == i);
    list_.part(at(kEntry, i) + "/subGroup/itemName").text_colour = menu_.entry() == i ? std::optional(ui::kFocusedText) : std::nullopt;
  }
}

void CareerMenuView::show_list(uint32_t now, bool open) {
  list_.part("main/window").label = open ? "frameInProceed" : "frameOutReturn";
  list_.part("main/window").since = list_since_ = now;
  if (!open) return;
  list_seen_ = true;
  list_.part("main/window/pGroup_deepSub").label = at("subDeepLocate_", menu_.tab());
  const auto& entries = menu_.tabs()[menu_.tab()].entries;
  for (size_t i = 0; i < kListPlaces; ++i) {
    const std::string e = at(kEntry, i);
    list_.part(e).visible = i < entries.size();
    if (i >= entries.size()) continue;
    list_.part(e + "/subGroup/itemName").text = text(entries[i].text);
    list_.part(e).alpha = menu_.available(entries[i]) ? 1 : kCannotBeTaken;
    list_.part(e + "/subGroup/loaderSwf_new").visible = menu_.is_new(entries[i]);
    for (int k = 0; k < 9; ++k) list_.part(at(e + "/subGroup/plate/plate_slice_/plate_slice_", size_t(k))).label = i % 2 ? "color_1" : "color_0";
  }
  show_focus(now);
}

bool CareerMenuView::move(ui::Step step, uint32_t now) {
  std::vector<ui::Box> boxes;
  std::vector<size_t> which;
  size_t from = 0;
  const auto add = [&](const ui::Box& b, size_t id, bool here) {
    if (here) from = boxes.size();
    boxes.push_back(b);
    which.push_back(id);
  };
  if (menu_.entry()) {
    const auto parts = list_.boxes(now);
    const auto& entries = menu_.tabs()[menu_.tab()].entries;
    for (size_t i = 0; i < entries.size(); ++i) if (menu_.available(entries[i])) add(parts.at(at(kEntry, i)), i, menu_.entry() == i);
    if (const auto to = ui::next_choice(boxes, from, step, true)) menu_.focus_entry(which[*to]); else return false;
  } else {
    const auto parts = bar_.boxes(now);
    const size_t tabs = menu_.tabs().size();
    for (size_t i = 0; i < tabs; ++i) if (menu_.available(menu_.tabs()[i])) add(parts.at(at(kTab, i)), i, !menu_.panel() && menu_.tab() == i);
    for (size_t i = 0; i < menu::CareerMenu::kPanels; ++i) add(parts.at(at(kPanel, i)), tabs + i, menu_.panel() == menu::CareerMenu::Panel(i));
    const auto to = ui::next_choice(boxes, from, step, true);
    if (!to) return false;
    if (which[*to] < tabs) menu_.focus_tab(which[*to]); else menu_.focus_panel(menu::CareerMenu::Panel(which[*to] - tabs));
  }
  show_focus(now);
  return true;
}

std::optional<menu::CareerMenu::Taken> CareerMenuView::confirm(uint32_t now) {
  const bool was_open = menu_.entry().has_value();
  const auto taken = menu_.confirm();
  if (!was_open && menu_.entry()) show_list(now, true);
  return taken;
}

bool CareerMenuView::back(uint32_t now) {
  if (!menu_.back()) return false;
  show_list(now, false);
  return true;
}

std::vector<ui::ButtonHint> CareerMenuView::buttons(bool list) const {
  std::vector<ui::ButtonHint> out{{ui::kConfirmButton, text(0x6C0023)}, {ui::kReturnButton, text(0x6C0029)}};
  if (list) return out;
  const bool news = menu_.panel() == menu::CareerMenu::Panel::news;
  if (news) out.erase(out.begin());
  out.insert(out.begin(), {ui::kHelpButton, text(0x6C0030)});
  out.push_back({ui::kYButton, text(0x330088)});
  if (news && more_news()) out.push_back({ui::kRightStick, text(0x190274)});
  return out;
}

std::vector<ui::ButtonHint> CareerMenuView::hints() const { return buttons(menu_.entry().has_value()); }

std::pair<std::vector<ui::ButtonHint>, float> CareerMenuView::footer(uint32_t now) const {
  const uint32_t age = now - std::min(now, list_since_);
  if (!list_seen_) return {hints(), 1.0f};
  if (!menu_.entry()) return {buttons(age < kListGone), 1.0f};
  return {buttons(true), std::min(1.0f, float(age - std::min(age, kListThere)) / float(ui::kFooterFade))};
}

ui::DrawList CareerMenuView::draw(uint32_t now, ui::SceneReport* report, bool covered) const {
  const auto shown = [&](const ui::Scene& s) { return covered ? ui::draw_covered(s, now, report) : s.draw(now, report); };
  ui::DrawList out = shown(info_);
  const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
  add(shown(bar_));
  if (list_seen_ && !covered) {
    // Of 26 captures of 1 January 2027: it follows the list by one picture when that comes, and begins to go in the last picture of the one that goes.
    const uint32_t age = now - std::min(now, list_since_), waits = menu_.entry() ? 1 : kListGone - 1;
    const ui::Place sheet = age < waits ? ui::Place{0, 0, menu_.entry() ? 0.0f : 1.0f} : ui::veil_place(lib_, menu_.entry().has_value(), age - waits);
    if (sheet.strength > 0) out.push_back(std::move(ui::put({ui::veil()}, sheet).front()));
  }
  if (list_seen_) add(shown(list_));
  return out;
}

}  // namespace pes::screens
