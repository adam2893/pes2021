#include "save_pages.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <exception>
#include <optional>
#include <utility>

#include "career_screens.h"
#include "file_window.h"
#include "ml/career_view.h"
#include "ml/general_settings.h"
#include "ml/stored_team.h"
#include "screens/save_list_view.h"

namespace pes::platform {
namespace {

using screens::SaveRow;
constexpr int kPlaces = 20;   // of the original; a slot of ours beyond them makes the list longer
// Texts of the game.
constexpr uint32_t kLoad = 0x6D0004, kSave = 0x6D0005, kNothing = 0xF90022, kDamaged = 0xF70041, kFresh = 0x280002, kOverwrite = 0xF00025, kNo = 0x6C0007, kYes = 0x6C0006;

constexpr uint32_t kCareerFile = 0x780025, kTeamFile = 7078161, kSystemFile = 0x3500C9, kWrites = 0xF90029, kReads = 0xF90001;
constexpr uint32_t kEmpty = 23;   // pictures, as filmed on 1 January 2027 (FINDINGS "a career is saved")

class SavesPage : public Page {
 public:
  enum class Of : uint8_t { careers, teams };
  using Loaded = std::function<void(int slot, uint32_t now)>;
  // `loaded` empty: the page saves.
  SavesPage(Pages& pages, CareerSession& session, Of of, Loaded loaded, uint32_t now, bool automatic = false)
      : pages_(pages), s_(session), contents_(session), of_(of), loaded_(std::move(loaded)), automatic_(automatic) { show(of_ == Of::careers ? size_t(std::max(s_.slot, 1)) - 1 : 0, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (leaves_) {
      if (loaded_ && gone(now)) {
        const auto loaded = loaded_;   // closing ends this page
        const int slot = int(view_->focus()) + 1;
        pages_.close(now);
        loaded(slot, now);
      } else if (!loaded_ && of_ == Of::teams && gone(now)) pages_.close(now);
      else if (!loaded_ && of_ == Of::careers && now >= *leaves_ + kEmpty) names(pages_.text(kSystemFile), now, now, [this](uint32_t then) { pages_.close(then); });
      return;
    }
    if (in.step && view_->move(*in.step, now)) return;
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    const size_t row = view_->focus();
    const auto picture = rows_[row].picture;
    if (loaded_) {
      if (picture != filled()) return;
      if (of_ == Of::careers) for (const std::string& note : s_.load(int(row) + 1)) std::printf("%s\n", note.c_str());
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
    pages_.writes(opens, opens + kFolderStays);
    pages_.open(std::make_shared<FileWindow>(pages_, file + "\n" + pages_.text(loaded_ ? kReads : kWrites), opens + kFileNamed, std::move(then), now));
  }

  void save(size_t row, uint32_t opens, uint32_t now) {
    if (automatic_) ml::set_auto_save(s_.career.world, true);
    if (of_ == Of::careers) s_.save(int(row) + 1);
    else ml::save_slot(teams_, int(row) + 1, s_.career.world, s_.manager, int64_t(std::time(nullptr)));
    over_the_list(row, opens, now);
  }

  // The career's file is named over the list, then the list goes. After saving the file of the program's settings is named too; that one is written
  // elsewhere here.
  void over_the_list(size_t row, uint32_t opens, uint32_t now) {
    char number[16];
    std::snprintf(number, sizeof number, " %02d", int(row) + 1);
    names(pages_.text(of_ == Of::careers ? kCareerFile : kTeamFile) + number, opens, now, [this](uint32_t then) { leaves_ = then + ui::movement_length(pages_.lib(), ui::Movement::back_out, true); });
  }

  void show(size_t focus, uint32_t now) {
    rows_.assign(kPlaces, loaded_ ? SaveRow{SaveRow::Picture::none, {pages_.text(kNothing)}} : SaveRow{SaveRow::Picture::fresh, {pages_.text(kFresh)}});
    for (const ml::SlotEntry& e : ml::list_slots(files())) {
      if (e.slot < 1) continue;
      if (size_t(e.slot) > rows_.size()) rows_.resize(size_t(e.slot), rows_.back());
      rows_[size_t(e.slot) - 1] = row(e);
    }
    focus = std::min(focus, rows_.size() - 1);
    view_.emplace(pages_.lib(), pages_.text(loaded_ ? kLoad : kSave), rows_, focus, now);
  }

  SaveRow::Picture filled() const { return of_ == Of::careers ? SaveRow::Picture::career : SaveRow::Picture::team; }
  storage::Storage& files() { return of_ == Of::careers ? static_cast<storage::Storage&>(s_.files) : teams_; }

  SaveRow row(const ml::SlotEntry& e) {
    try {
      const ml::WorldSave save = ml::load_slot(files(), e.slot);
      const ml::view::ManagerView m = ml::view::manager_view(save.world);
      const std::string league = m.league ? s_.names.whole_competition(*m.league) : "", team = contents_.club(m.club != ml::view::kNoTeam ? m.club : m.nation);
      // The third line: the competition of his next match, as seen in two careers (UI-P11); without a match to come, the league.
      const auto to_come = ml::view::manager_matches(save.world, false);
      return {filled(), {league.empty() ? team : team + " / " + league, contents_.date(ml::view::day_of(save.world.date)), to_come.empty() ? league : s_.names.whole_competition(to_come.front().competition)}};
    } catch (const std::exception& fault) {
      std::fprintf(stderr, "slot %d: %s\n", e.slot, fault.what());
      return {SaveRow::Picture::broken, {pages_.text(kDamaged)}};
    }
  }

  Pages& pages_;
  CareerSession& s_;
  CareerScreens contents_;
  Of of_;
  ml::TeamFiles teams_{s_.files};
  Loaded loaded_;
  bool automatic_;
  std::vector<SaveRow> rows_;
  std::optional<screens::SaveListView> view_;
  std::optional<uint32_t> leaves_;   // when the list goes: the career is saved or loaded
};

}  // namespace

void open_load_page(Pages& pages, CareerSession& session, std::function<void(uint32_t)> loaded, uint32_t now) {
  pages.open(std::make_shared<SavesPage>(pages, session, SavesPage::Of::careers, [loaded = std::move(loaded)](int, uint32_t then) { loaded(then); }, now));
}

void open_save_page(Pages& pages, CareerSession& session, uint32_t now, bool automatic) { pages.open(std::make_shared<SavesPage>(pages, session, SavesPage::Of::careers, nullptr, now, automatic)); }

void open_team_save_page(Pages& pages, CareerSession& session, uint32_t now) { pages.open(std::make_shared<SavesPage>(pages, session, SavesPage::Of::teams, nullptr, now)); }

void open_team_load_page(Pages& pages, CareerSession& session, std::function<void(int, uint32_t)> chosen, uint32_t now) {
  pages.open(std::make_shared<SavesPage>(pages, session, SavesPage::Of::teams, std::move(chosen), now));
}

}  // namespace pes::platform
