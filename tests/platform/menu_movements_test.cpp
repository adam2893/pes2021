// How windows, the list of the career's menu and pages follow one another, picture by picture. The numbers are those of captures of the original (1 January
// 2027; FINDINGS "how windows and the career's list come and go"): strengths in 127ths, as the layouts keep them.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "engine/vfs/vfs.h"
#include "platform/menu_pages.h"
#include "screens/career_menu_view.h"
#include "screens/schedule_view.h"

namespace {

using namespace pes;
using platform::MenuInput;
using platform::Page;
using platform::Pages;

int fails = 0;

void check(const char* what, uint32_t at, int is, int should) {
  if (is == should) return;
  std::printf("%s, picture %u: %d instead of %d\n", what, at, is, should);
  ++fails;
}

// The dark sheet comes and goes by these steps.
constexpr int kComes[] = {0, 17, 34, 50, 65, 81, 93, 106, 115, 123, 127}, kGoes[] = {127, 108, 91, 74, 59, 44, 31, 18, 9, 2, 0};

int sheet_comes(int age) { return age < 0 ? 0 : kComes[std::min(age, 10)]; }
int sheet_goes(int age) { return age < 0 ? 127 : kGoes[std::min(age, 10)]; }

struct Seen { int sheet = 0, above = 0, buttons = 0, footer = 0; };   // strengths: the sheet, what lies over it below the game's name, the buttons at the foot; and how many pieces those are

Seen look(const Pages& pages, uint32_t now) {
  Seen out;
  bool over = false;
  const auto steps = [](float strength) { return int(std::lround(strength * 127)); };
  for (const ui::Draw& d : pages.draw(now)) {
    if (d.vertices.empty() || d.mul[3] == 0) continue;
    const auto [lowest, highest] = std::minmax_element(d.vertices.begin(), d.vertices.end(), [](const auto& a, const auto& b) { return a.y < b.y; });
    if (d.node == "veil") { out.sheet = steps(d.mul[3]); over = true; }
    else if (lowest->y > 970 && highest->y < 1060) { out.buttons = std::max(out.buttons, steps(d.mul[3])); ++out.footer; }
    else if (over && lowest->y > 100) out.above = std::max(out.above, steps(d.mul[3]));
  }
  return out;
}

class Plain : public Page {
 public:
  explicit Plain(Pages& pages) : pages_(pages) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (in.x) pages_.ask({"", "?", {{"No"}, {"Yes"}}}, [](size_t, uint32_t) {}, 0, now);
    if (in.y) pages_.choose({"", {{"One"}, {"Two"}}}, [](size_t, uint32_t) {}, now);
  }
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, "Return"}}; }

 private:
  Pages& pages_;
};

// The career's menu as `CareerPage` shows it, without a career.
class List : public Page {
 public:
  List(Pages& pages, uint32_t now) : pages_(pages), menu_(menu::career_tabs({}), [](uint8_t) { return true; }, [](uint8_t) { return false; }), view_(pages.lib(), menu_, {}, now) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) view_.back(now);
    if (!in.confirm || !view_.confirm(now)) return;
    pages_.open(std::make_shared<Plain>(pages_));
    view_.back(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::pair<std::vector<ui::ButtonHint>, float> footer(uint32_t now) const override { return view_.footer(now); }
  uint32_t ends_itself(uint32_t now) const override { return view_.list_closed(now) ? view_.kListGone : 0; }
  Behind behind() const override { return Behind::moving; }

 private:
  Pages& pages_;
  menu::CareerMenu menu_;
  screens::CareerMenuView view_;
};

MenuInput key(char k) {
  MenuInput in;
  in.confirm = k == 'a';
  in.back = k == 'b';
  in.x = k == 'x';
  in.y = k == 'y';
  if (k == 'r') in.step = ui::Step{ui::Direction::right, true};
  return in;
}

// The schedule of a season from 1 July to 30 June, as the original's went on 1 January 2027 (FINDINGS "the schedule moves").
void schedule(ui::Library& lib) {
  std::vector<screens::ScheduleDay> days;
  for (const int length : {31, 31, 30, 31, 30, 31, 31, 28, 31, 30, 31, 30}) for (int d = 1; d <= length; ++d) days.push_back({.day = d});
  constexpr size_t may_31 = 334, april_1 = 274, march_1 = 243, june_30 = 364;
  screens::ScheduleView view(lib, days, may_31);
  const auto month = [&](bool later, size_t should) { view.month(later); check("schedule, month", uint32_t(should), int(view.focus()), int(should)); };
  month(false, may_31 - 30);   // 1 May
  month(false, april_1);
  month(false, march_1);
  month(true, april_1);
  for (const size_t at : {may_31 - 30, june_30 - 29, june_30, june_30}) month(true, at);
  view.hold(true, false, 0);
  month(false, may_31 - 2);    // from 29 June to 29 May
  for (const uint32_t now : {100, 200}) view.hold(false, false, now), view.hold(false, true, now);
  month(true, 0);              // from 31 May round to 1 July
  month(false, 0);

  // Held: at once, after 18 pictures, then every second one; the small rows are a third of a row late in the picture of a step and in place in the next.
  view.hold(false, false, 300);
  const auto row = [&](uint32_t now) {
    float y = 0;
    for (const ui::Draw& d : view.draw(now)) if (d.node.find("listItem_8") != d.node.npos && !d.vertices.empty()) y = std::max(y, d.vertices.front().y);
    return int(std::lround(y));
  };
  const int rest = row(300);
  int days_on = 0;
  for (uint32_t i = 0; i < 40; ++i) {
    const bool stepped = view.hold(false, true, 301 + i);
    check("schedule, held", i, stepped, i == 0 || (i >= 18 && i % 2 == 0));
    days_on += stepped;
    check("schedule, rows", i, row(301 + i) - rest, stepped ? 15 : 0);
  }
  check("schedule, days", 40, int(view.focus()), days_on);
}

}  // namespace

int main() try {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  vfs::Vfs files;
  files.mount_game(data);
  ui::Library lib([&files](const std::string& path) { return files.read(path); }, "eng");
  for (const char* p : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"}) lib.open("common/menu/system/" + std::string(p) + ".bin");

  Pages pages(lib);
  pages.open(std::make_shared<Plain>(pages));
  uint32_t now = 100;
  const auto press = [&](char k) { now += 100; pages.act(key(k), now); };

  press('x');   // a question comes with its sheet, its buttons follow
  for (int i = 0; i < 12; ++i) check("question comes, sheet", i, look(pages, now + i).sheet, sheet_comes(i));
  check("question comes, buttons", 11, look(pages, now + 11).footer, 0);
  press('b');   // it goes in eight pictures, the sheet begins to go in the last of them
  for (int i = 0; i < 18; ++i) check("question goes, sheet", i, look(pages, now + i).sheet, sheet_goes(i - 7));
  check("question goes", 6, look(pages, now + 6).above > 0, 1);
  check("question goes", 8, look(pages, now + 8).above, 0);
  press('y');
  press('b');   // of a menu of choices the sheet goes at once, the menu two pictures later
  for (int i = 0; i < 12; ++i) check("menu goes, sheet", i, look(pages, now + i).sheet, sheet_goes(i));
  check("menu goes", 2, look(pages, now + 2).above, 127);

  pages.open(std::make_shared<List>(pages, now));
  press('r');
  press('a');   // the list: its sheet one picture after it, the buttons when it is there
  for (int i = 0; i < 13; ++i) check("list comes, sheet", i, look(pages, now + i).sheet, sheet_comes(i - 1));
  check("list comes", 4, look(pages, now + 4).above, 50);
  check("list comes, buttons", 11, look(pages, now + 11).footer, 0);
  for (const auto& [age, strength] : {std::pair{17, 63}, std::pair{20, 95}, std::pair{21, 106}, std::pair{23, 127}}) check("list comes, buttons", age, std::abs(look(pages, now + age).buttons - strength) <= 2, 1);
  const int list_buttons = look(pages, now + 50).footer;
  press('b');
  for (int i = 0; i < 18; ++i) {
    const Seen s = look(pages, now + i);
    check("list goes, sheet", i, s.sheet, sheet_goes(i - 7));
    check("list goes, its own buttons", i, s.footer == list_buttons, i < 8);
    check("list goes, buttons", i, s.buttons, 127);
  }
  press('a');
  press('a');   // an entry is taken: the menu is gone with its list, the sheet goes over what is behind it
  for (int i = 0; i < 18; ++i) check("entry taken, sheet", i, look(pages, now + i).sheet, sheet_goes(i - 7));
  const auto pieces = [&](uint32_t age) { return int(pages.draw(now + age).size()); };
  check("entry taken, the menu", 8, pieces(7) > pieces(8) + 20, 1);
  check("entry taken, buttons", 8, look(pages, now + 8).buttons, 127);
  check("entry taken, buttons", 10, look(pages, now + 10).footer, 0);

  schedule(lib);
  std::printf("menu movements: %d failures\n", fails);
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("menu_movements_test: %s\n", e.what());
  return 1;
}
