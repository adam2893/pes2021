#include "save_pages.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <optional>
#include <utility>

#include "career_screens.h"
#include "ml/career_view.h"
#include "ml/general_settings.h"
#include "screens/save_list_view.h"

namespace pes::platform {
namespace {

using screens::SaveRow;
constexpr int kPlaces = 20;   // of the original; a slot of ours beyond them makes the list longer
// Texts of the game.
constexpr uint32_t kLoad = 0x6D0004, kSave = 0x6D0005, kNothing = 0xF90022, kDamaged = 0xF70041, kFresh = 0x280002, kOverwrite = 0xF00025, kNo = 0x6C0007, kYes = 0x6C0006;

class SavesPage : public Page {
 public:
  // `loaded` empty: the page saves.
  SavesPage(Pages& pages, CareerSession& session, std::function<void(uint32_t)> loaded, uint32_t now, bool automatic = false)
      : pages_(pages), s_(session), contents_(session), loaded_(std::move(loaded)), automatic_(automatic) { show(size_t(std::max(s_.slot, 1)) - 1, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) return;
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    const size_t row = view_->focus();
    const auto picture = rows_[row].picture;
    if (loaded_) {
      if (picture != SaveRow::Picture::career) return;
      for (const std::string& note : s_.load(int(row) + 1)) std::printf("%s\n", note.c_str());
      const auto loaded = loaded_;   // closing ends this page
      pages_.close(now);
      loaded(now);
    } else if (picture == SaveRow::Picture::fresh) {
      save(row, now);
    } else {
      pages_.ask({"", pages_.text(kOverwrite), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this, row](size_t answer, uint32_t then) { if (answer == 1) save(row, then); }, 0, now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_->draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return view_->hints(); }

 private:
  void save(size_t row, uint32_t now) {
    if (automatic_) ml::set_auto_save(s_.career.world, true);
    s_.save(int(row) + 1);
    pages_.close(now);
  }

  void show(size_t focus, uint32_t now) {
    rows_.assign(kPlaces, loaded_ ? SaveRow{SaveRow::Picture::none, {pages_.text(kNothing)}} : SaveRow{SaveRow::Picture::fresh, {pages_.text(kFresh)}});
    for (const ml::SlotEntry& e : ml::list_slots(s_.files)) {
      if (e.slot < 1) continue;
      if (size_t(e.slot) > rows_.size()) rows_.resize(size_t(e.slot), rows_.back());
      rows_[size_t(e.slot) - 1] = row(e);
    }
    focus = std::min(focus, rows_.size() - 1);
    view_.emplace(pages_.lib(), pages_.text(loaded_ ? kLoad : kSave), rows_, focus, now);
  }

  SaveRow row(const ml::SlotEntry& e) const {
    try {
      const ml::WorldSave save = ml::load_slot(s_.files, e.slot);
      const ml::view::ManagerView m = ml::view::manager_view(save.world);
      const std::string league = m.league ? s_.names.whole_competition(*m.league) : "", team = contents_.club(m.club != ml::view::kNoTeam ? m.club : m.nation);
      // The third line: the competition of his next match, as seen in two careers (UI-P11); without a match to come, the league.
      const auto to_come = ml::view::manager_matches(save.world, false);
      return {SaveRow::Picture::career, {league.empty() ? team : team + " / " + league, contents_.date(ml::view::day_of(save.world.date)), to_come.empty() ? league : s_.names.whole_competition(to_come.front().competition)}};
    } catch (const std::exception& fault) {
      std::fprintf(stderr, "slot %d: %s\n", e.slot, fault.what());
      return {SaveRow::Picture::broken, {pages_.text(kDamaged)}};
    }
  }

  Pages& pages_;
  CareerSession& s_;
  CareerScreens contents_;
  std::function<void(uint32_t)> loaded_;
  bool automatic_;
  std::vector<SaveRow> rows_;
  std::optional<screens::SaveListView> view_;
};

}  // namespace

void open_load_page(Pages& pages, CareerSession& session, std::function<void(uint32_t)> loaded, uint32_t now) {
  pages.open(std::make_shared<SavesPage>(pages, session, std::move(loaded), now));
}

void open_save_page(Pages& pages, CareerSession& session, uint32_t now, bool automatic) { pages.open(std::make_shared<SavesPage>(pages, session, nullptr, now, automatic)); }

}  // namespace pes::platform
