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

constexpr uint32_t kCareerFile = 0x780025, kSystemFile = 0x3500C9, kWrites = 0xF90029, kReads = 0xF90001;
// Pictures. The original names each file it writes or reads for a second; ours takes no time. As filmed on 1 January 2027 (FINDINGS "a career is saved").
constexpr uint32_t kNamed = 61, kFolder = 68, kEmpty = 23;

// A window that nobody answers; it closes itself.
class FileWindow : public Page {
 public:
  FileWindow(Pages& pages, const std::string& text, uint32_t until, std::function<void(uint32_t)> then, uint32_t now)
      : pages_(pages), view_(pages.lib(), {"", text, {}}, now), until_(until), then_(std::move(then)) {}
  void act(const MenuInput&, uint32_t now) override {
    if (now < until_) return;
    pages_.close(now);
    then_(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  Behind behind() const override { return Behind::page; }

 private:
  Pages& pages_;
  screens::DialogView view_;
  uint32_t until_;
  std::function<void(uint32_t)> then_;
};

class SavesPage : public Page {
 public:
  // `loaded` empty: the page saves.
  SavesPage(Pages& pages, CareerSession& session, std::function<void(uint32_t)> loaded, uint32_t now, bool automatic = false)
      : pages_(pages), s_(session), contents_(session), loaded_(std::move(loaded)), automatic_(automatic) { show(size_t(std::max(s_.slot, 1)) - 1, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (leaves_) {
      if (loaded_ && gone(now)) {
        const auto loaded = loaded_;   // closing ends this page
        pages_.close(now);
        loaded(now);
      } else if (!loaded_ && now >= *leaves_ + kEmpty) names(pages_.text(kSystemFile), now, now, [this](uint32_t then) { pages_.close(then); });
      return;
    }
    if (in.step && view_->move(*in.step, now)) return;
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    const size_t row = view_->focus();
    const auto picture = rows_[row].picture;
    if (loaded_) {
      if (picture != SaveRow::Picture::career) return;
      for (const std::string& note : s_.load(int(row) + 1)) std::printf("%s\n", note.c_str());
      over_the_list(row, now, now);
    } else if (picture == SaveRow::Picture::fresh) {
      save(row, now, now);
    } else {
      pages_.ask({"", pages_.text(kOverwrite), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this, row](size_t answer, uint32_t then) {
        if (answer == 1) save(row, then + ui::movement_length(pages_.lib(), ui::Movement::out, true), then);
      }, 0, now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    if (!leaves_ || now < *leaves_) return view_->draw(now, nullptr, covered);
    if (gone(now)) return {};
    return ui::put(view_->draw(now), ui::movement_place(pages_.lib(), ui::Movement::out, now - *leaves_));
  }
  std::vector<ui::ButtonHint> hints() const override { return view_->hints(); }
  std::pair<std::vector<ui::ButtonHint>, float> footer(uint32_t now) const override {
    if (!leaves_) return {hints(), 1.0f};
    if (now < *leaves_ || gone(now)) return {};
    return {hints(), float(now - *leaves_) / float(ui::kFooterFade)};
  }

 private:
  bool gone(uint32_t now) const { return now >= *leaves_ + ui::movement_length(pages_.lib(), ui::Movement::out); }

  // `opens`: when the window begins to come, after the question before it.
  void names(const std::string& file, uint32_t opens, uint32_t now, std::function<void(uint32_t)> then) {
    pages_.writes(opens, opens + kFolder);
    pages_.open(std::make_shared<FileWindow>(pages_, file + "\n" + pages_.text(loaded_ ? kReads : kWrites), opens + kNamed, std::move(then), now));
  }

  void save(size_t row, uint32_t opens, uint32_t now) {
    if (automatic_) ml::set_auto_save(s_.career.world, true);
    s_.save(int(row) + 1);
    over_the_list(row, opens, now);
  }

  // The career's file is named over the list, then the list goes. After saving the file of the program's settings is named too; that one is written
  // elsewhere here.
  void over_the_list(size_t row, uint32_t opens, uint32_t now) {
    char number[16];
    std::snprintf(number, sizeof number, " %02d", int(row) + 1);
    names(pages_.text(kCareerFile) + number, opens, now, [this](uint32_t then) { leaves_ = then + ui::movement_length(pages_.lib(), ui::Movement::back_out, true); });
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
  std::optional<uint32_t> leaves_;   // when the list goes: the career is saved or loaded
};

}  // namespace

void open_load_page(Pages& pages, CareerSession& session, std::function<void(uint32_t)> loaded, uint32_t now) {
  pages.open(std::make_shared<SavesPage>(pages, session, std::move(loaded), now));
}

void open_save_page(Pages& pages, CareerSession& session, uint32_t now, bool automatic) { pages.open(std::make_shared<SavesPage>(pages, session, nullptr, now, automatic)); }

}  // namespace pes::platform
