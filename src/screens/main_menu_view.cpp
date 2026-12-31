#include "screens/main_menu_view.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr int kTitleFont = 41;             // the program's choice, not the layout's
constexpr uint32_t kBelowTitle = 0x12C027C, kBelowText = 0xC80198;   // what lies below the menu without a connection
constexpr uint32_t kScrollPictures = 41;   // length of the layout's scroll_main_0 and scroll_0_main
constexpr float kCannotBeTaken = 0.4f;     // strength of such a choice; measured in a capture
const std::string kWindow = "main/window/dmm_main", kTop = kWindow + "/p_topMenu", kSub = kWindow + "/p_subMenu";

ui::Library& with_packages(ui::Library& lib) {
  for (const char* p : {"", "Bg", "Bg_0_tex"}) lib.open("common/menu/general/topModeSelectDMM" + std::string(p) + ".bin");
  return lib;
}

}  // namespace

MainMenuView::MainMenuView(ui::Library& lib, menu::MainMenu& menu, Background background, uint32_t now, std::optional<Notice> notice)
    : lib_(with_packages(lib)), menu_(menu), notice_(notice), background_(background), menu_scene_(lib, "topModeSelectDMM"), below_(lib, "topModeSelectDMM_belowMenu") {
  show_background(now);
  menu_scene_.part("main/window/dmmFooterSet").visible = false;
  menu_scene_.part("main/blurBg/blurRound").softens = true;
  for (size_t i = 0; i < 8; ++i) menu_scene_.part(kTop + "/choiceGroup_topMenu/c_topMenu_" + std::to_string(i) + "/topMenuIcon/topMenuIcon").label = "topMenuIcon_" + std::to_string(i);
  below_.part("window/pageGroup_0_4/iconNewAlert").visible = false;
  for (int i = 1; i < 10; ++i) below_.part(std::string("window/pageGroup_") + (i < 5 ? "0_4" : "5_9") + "/p_belowMenu_" + std::to_string(i)).visible = false;
  const std::string page = "window/pageGroup_0_4/p_belowMenu_0";
  below_.part(page).label = "belowMenu_offline";
  below_.part(page + "/headLine").font = kTitleFont;
  below_.part(page + "/headLine").text = text(kBelowTitle);
  below_.part(page + "/belowMenu_offline/description_offline").text = text(kBelowText);

  play(kWindow, menu_.in_submenu() ? "menu_sub" : "menu_top", now);
  play(menu_.in_submenu() ? kSub : kTop, menu_.in_submenu() ? "subMenu_frameInProceed" : "topMenu_frameInReturn", now);
  show_title(now);
  open_page(now);
}

size_t MainMenuView::places() const { return menu_.in_submenu() ? 5 : 8; }
std::string MainMenuView::choice(size_t place) const {
  return (menu_.in_submenu() ? kSub + "/choiceGroup_tileSub/c_tileSub_" : kTop + "/choiceGroup_topMenu/c_topMenu_") + std::to_string(place);
}

std::string MainMenuView::text(uint32_t number) const {
  const auto t = lib_.text(number);
  if (!t) throw std::runtime_error("no text " + std::to_string(number));
  return std::string(*t);
}

void MainMenuView::play(const std::string& part, const char* label, uint32_t now) {
  menu_scene_.part(part).label = label;
  menu_scene_.part(part).since = now;
}

void MainMenuView::show_background(uint32_t now) {
  const std::string bg = "main/base/bg_vi/bg_vi/dmmBg_vi", c = std::to_string(background_.colours), n = std::to_string(background_.footballer), all = "main/base/bg_player/anime_player", stand = all + "/playerLayout_" + n;
  play(bg, ("vi_0_" + c).c_str(), now);
  play(bg + "/vi_" + c, "dmmIn", now);
  play(all, ("playerLayout_" + n).c_str(), now);
  play(stand, "dmmIn", now);
  play(stand + "/bg_player_" + n + "/dmmBg_player_" + n, ("player_0_" + n).c_str(), now);
}

// The words beside the menu belong to the choice of the first page, also while a page behind it is open.
void MainMenuView::show_title(uint32_t now) {
  const menu::MainChoice* c = menu_.in_submenu() ? menu_.submenu() : menu_.page().at(menu_.focus());
  while (c->parent != menu::kFirstPage)
    c = &*std::ranges::find(menu::main_choices(), c->parent, &menu::MainChoice::id);   // every parent is in the table (main_menu_unit)
  const bool news = notice_ && notice_->choice == c->id;
  auto& title = menu_scene_.part(kWindow + "/textGroup/text_item");
  title.font = kTitleFont;
  title.text = text(news ? notice_->title : c->text);
  menu_scene_.part(kWindow + "/textGroup/text_value").text =
      news ? text(notice_->text) + "\n\x11" "cf08833ff" + text(notice_->hint) : text(c->description);
  play(kWindow + "/textGroup", "text_in", now);
}

// The layout hides the page that is left at once; the original shows it until its label has faded it out, as weak as what cannot be taken
// (captures of 1 January 2027 in the middle of both ways).
void MainMenuView::leave(const std::string& left, const std::string& entered, uint32_t now) {
  menu_scene_.part(left).alpha = kCannotBeTaken;
  menu_scene_.play("cursorOver", "cursorOut", now);   // its focus is given up; the entered page gets its own afterwards
  menu_scene_.part(entered).alpha.reset();
}

void MainMenuView::open_page(uint32_t now) {
  first_ = menu_.focus() < places() ? 0 : menu_.focus() - places() + 1;
  show_choices(now);
  show_focus(now, true);
}

void MainMenuView::show_choices(uint32_t now) {
  const auto page = menu_.page();
  if (menu_.in_submenu()) ui::scroll_bar(menu_scene_, kSub + "/scroll", page.size(), places(), first_);
  for (size_t place = 0; place < places(); ++place) {
    const std::string c = choice(place);
    const size_t i = first_ + place;
    menu_scene_.part(c).visible = i < page.size();
    if (i >= page.size()) continue;
    if (menu_.in_submenu()) {
      menu_scene_.part(c + "/tileSubChoice/textGroup/textGroup_parts/text").text = text(page[i]->text);
      menu_scene_.part(c + "/tileSubChoice").alpha = menu_.available(*page[i]) ? 1 : kCannotBeTaken;
    } else {
      play(c + "/alertIcon", notice_ && notice_->choice == page[i]->id ? "icon_on" : "icon_off", now);
    }
  }
}

void MainMenuView::show_focus(uint32_t now, bool entering) {
  for (size_t place = 0; place < places(); ++place) {
    const char* label = first_ + place == menu_.focus() ? "cursorOver" : "cursorOut";
    const std::string c = choice(place) + (menu_.in_submenu() ? "/tileSubChoice" : "/topMenuIcon");
    for (const std::string& p : menu_.in_submenu() ? std::vector{c, c + "/textGroup"} : std::vector{c})
      if (entering || menu_scene_.part(p).label != label) play(p, label, now);
  }
}

// The menu, the page below it and the three layouts of the background have the same movement, each over its own distance.
void MainMenuView::scroll(bool down, uint32_t now) {
  const char* label = down ? "scroll_main_0" : "scroll_0_main";
  for (const char* part : {"main/window", "main/base/bg_vi", "main/base/bg_player", "main/blurBg"}) play(part, label, now);
  below_.part("window").label = label;
  below_.part("window").since = now;
  is_below_ = down;
  moving_until_ = now + kScrollPictures;
}

bool MainMenuView::move(ui::Step step, uint32_t now) {
  if (now < moving_until_) return false;
  if (is_below_) {
    if (step.direction != ui::Direction::up) return false;
    scroll(false, now);
    return true;
  }
  const auto page = menu_.page();
  const auto parts = menu_scene_.boxes(now);
  std::vector<ui::Box> boxes;
  std::vector<size_t> which;   // the original looks only at choices that can be taken
  size_t from = 0;
  for (size_t i = first_; i < std::min(page.size(), first_ + places()); ++i) {
    if (!menu_.available(*page[i]) && i != menu_.focus()) continue;
    if (i == menu_.focus()) from = boxes.size();
    boxes.push_back(parts.at(choice(i - first_)));
    which.push_back(i);
  }
  size_t to = menu_.focus();
  if (const auto next = ui::next_choice(boxes, from, step, false)) to = which[*next];   // this menu does not go round
  else if (step.direction == ui::Direction::up && to == first_ && first_ > 0) --to;     // a longer page moves by one choice
  else if (step.direction == ui::Direction::down && to + 1 == first_ + places() && to + 1 < page.size()) ++to;
  if (to == menu_.focus()) {
    if (step.direction != ui::Direction::down || menu_.in_submenu()) return false;
    scroll(true, now);
    return true;
  }
  menu_.set_focus(to);
  if (menu_.focus() != to) return false;
  if (to < first_ || to >= first_ + places()) {
    first_ = to < first_ ? to : to - places() + 1;
    show_choices(now);
  }
  if (!menu_.in_submenu()) {
    show_title(now);
    background_ = {(background_.footballer + 1) % kFootballers, 1 - background_.colours};
    show_background(now);
  }
  show_focus(now, false);
  return true;
}

const menu::MainChoice* MainMenuView::confirm(uint32_t now) {
  if (is_below_ || now < moving_until_) return nullptr;   // the page below has nothing to take without a connection
  const bool from_first = !menu_.in_submenu();
  const menu::MainChoice* before = menu_.submenu();
  const menu::MainChoice* taken = menu_.confirm();
  if (taken || menu_.submenu() == before) return taken;
  if (from_first) {
    play(kWindow, "menu_sub", now);
    play(kTop, "topMenu_frameOutProceed", now);
    leave(kTop, kSub, now);
  }
  play(kSub, "subMenu_frameInProceed", now);
  open_page(now);
  return nullptr;
}

bool MainMenuView::back(uint32_t now) {
  if (is_below_ || now < moving_until_ || !menu_.back()) return false;
  if (menu_.in_submenu()) {
    play(kSub, "subMenu_frameInReturn", now);
  } else {
    play(kWindow, "menu_top", now);
    play(kTop, "topMenu_frameInReturn", now);
    play(kSub, "subMenu_frameOutReturn", now);
    leave(kSub, kTop, now);
  }
  open_page(now);
  return true;
}

ui::DrawList MainMenuView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out = menu_scene_.draw(now, report), below = below_.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(below.begin()), std::make_move_iterator(below.end()));
  return out;
}

}  // namespace pes::screens
