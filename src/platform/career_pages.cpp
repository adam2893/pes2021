#include "career_pages.h"

#include <cstdio>
#include <optional>
#include <utility>

#include "career_screens.h"
#include "ml/career_texts.h"
#include "ml/scenes.h"
#include "ml/season_run.h"

namespace pes::platform {
namespace {

using menu::CareerEntry;
constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;   // 1 January 9999
// Texts of the game.
constexpr uint32_t kReturn = 0x6C0029, kNo = 0x6C0007, kYes = 0x6C0006, kConfirm = 0x6C0023, kSkipMatch = 0x1900FC, kSkipQuestion = 0x11101B3, kLeaveQuestion = 0x12B0082;

class CareerPage : public Page {
 public:
  CareerPage(Pages& pages, CareerSession& session, uint32_t now) : pages_(pages), s_(session), contents_(session) { build(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) return;
    if (in.back && !view_->back(now)) { leave(now); return; }
    if (!in.confirm) return;
    if (const auto taken = view_->confirm(now)) take(*taken, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_->draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return view_->hints(); }
  Behind behind() const override { return Behind::moving; }

  // Shows the scenes of this stop one by one. A plain question in the place of the original's film and conversation (placeholder PH-7).
  void scenes(uint32_t now) {
    const int id = ml::career_scene(s_.career, s_.tables);
    if (id < 0) { build(now); return; }
    const ml::World& w = s_.career.world;
    const auto lines = ml::scene_lines(w, s_.tables, id, w.scenes[size_t(id)]);
    const auto said = [&](std::initializer_list<int> which) {
      std::string out;
      for (const int n : which)
        for (const auto& l : lines)
          if (l.line == n)
            if (const std::string t = s_.names.line(w, l.text, s_.manager); !t.empty()) out += (out.empty() ? "" : "\n") + t;
      return out;
    };
    screens::Question q;
    q.text = said({14, 15, 0});
    const bool asks = ml::scene_asks(s_.tables.scenes, id);
    std::vector<std::string> replies;
    if (asks) for (int a = 0; a < 3; ++a) { q.answers.push_back({said({2 + 2 * a})}); replies.push_back(said({3 + 2 * a})); }
    else q.answers.push_back({pages_.text(kConfirm)});
    pages_.ask(std::move(q), [this, asks, replies](size_t answer, uint32_t then) {
      ml::close_scene(s_.career.world, s_.tables, asks ? std::optional<int>(int(answer)) : std::nullopt, s_.career.rng);
      s_.unsaved = true;
      if (asks && !replies[answer].empty()) pages_.ask({"", replies[answer], {{pages_.text(kConfirm)}}}, [this](size_t, uint32_t after) { scenes(after); }, 0, then);
      else scenes(then);
    }, asks ? std::nullopt : std::optional<size_t>(0), now);
  }

 private:
  void build(uint32_t now) {
    // The marks of what is new are left out: the career does not know yet what its manager has seen (UI-P11).
    menu_.emplace(contents_.day(), [](uint8_t) { return true; }, [](uint8_t) { return false; });
    view_.emplace(pages_.lib(), *menu_, contents_.menu(), now);
  }

  void take(const menu::CareerMenu::Taken& t, uint32_t now) {
    if (t.panel) { pages_.missing("this page"); return; }
    switch (t.entry) {
      case CareerEntry::next: go_on(now); return;
      case CareerEntry::skip_match:
        pages_.ask({"", pages_.text(kSkipQuestion), {{pages_.text(kReturn)}, {pages_.text(kSkipMatch)}}}, [this](size_t answer, uint32_t then) { if (answer == 1) go_on(then); }, 0, now);
        return;
      default: break;
    }
    for (const auto& tab : menu_->tabs())
      for (const auto& e : tab.entries) if (e.id == t.entry) { pages_.missing(pages_.text(e.text)); return; }
  }

  void go_on(uint32_t now) {
    const ml::RunReport r = ml::career_next(s_.career, s_.tables, kFar);
    if (r.steps) s_.unsaved = true;
    if (r.must_choose_club) { pages_.notice("you have to choose a club first, and this program has no page for it yet"); return; }
    scenes(now);
  }

  void leave(uint32_t now) {
    pages_.ask({"", pages_.text(kLeaveQuestion), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) { if (answer == 1) pages_.close(then); }, 0, now);
  }

  Pages& pages_;
  CareerSession& s_;
  CareerScreens contents_;
  std::optional<menu::CareerMenu> menu_;
  std::optional<screens::CareerMenuView> view_;
};

}  // namespace

void open_career(Pages& pages, CareerSession& session, int slot, uint32_t now) {
  for (const std::string& note : session.load(slot)) std::printf("%s\n", note.c_str());
  const auto page = std::make_shared<CareerPage>(pages, session, now);
  pages.open(page);
  if (ml::career_scene(session.career, session.tables) >= 0) page->scenes(now);
}

}  // namespace pes::platform
