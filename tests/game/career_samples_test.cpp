// A real career saved by every version of the program since kOldestWorldSave loads and carries on (src/game/ml/world_save.h, "Versions"). The
// samples hold game data, so they stay in PES_PRIVATE/career-samples ("career_v<N>.sav"); tests/golden/saves has one without game data per version,
// compared field by field (world_save_versions_test). Acceptance criteria, written first:
//  1. There is a sample of every version; each loads, as a career save, through the slot code and real files.
//  2. Loaded as after a restart (fresh generators), it runs ten steps with the options of a running career: the date moves on in each, matches
//     are played, nothing is reported as unsupported. The same load twice gives the same career.
//  3. Saved again it loads as the same career.
//  4. A sample from before version 40 gets its tactics (complete_tactics, as the terminal does): the positions stay, no record that has positions is left
//     without tactics, and completing it again changes nothing.
// Needs PES_DATA and PES_PRIVATE (77 without them). PES_WRITE_SAMPLE=<slot file of a session snapshot> writes the sample of this version from it.
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <vector>

#include "file_storage.h"
#include "ml/career_formations.h"
#include "ml/save_slots.h"
#include "ml/season_run.h"
#include "ml/scene_automation.h"
#include "pc/career_files.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
using namespace pes::ml;
namespace fs = std::filesystem;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const fs::path samples = fs::path(priv) / "career-samples", folder = fs::temp_directory_path() / ("pes_career_samples_" + std::to_string(::getpid()));
  platform::FileStorage slots(folder.string());
  if (const char* from = std::getenv("PES_WRITE_SAMPLE")) {
    fs::copy_file(from, folder / "career_0001.sav");
    save_slot(slots, 2, load_slot(slots, 1).world, "Sample", 0);
    fs::create_directories(samples);
    fs::copy_file(folder / "career_0002.sav", samples / ("career_v" + std::to_string(kWorldSaveVersion) + ".sav"));
    fs::remove_all(folder);
    return 0;
  }
  MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  t.competitions.derbies = platform::read_derbies(data);
  vfs::Vfs v;
  v.mount_game(data);
  platform::read_scout_countries(v, t.transfers.scout);
  const auto tactics = platform::career_tactics(v, std::string(data) + "/../PES2021.exe");
  const auto coach_teams = platform::teams_of_coaches(v);
  for (uint32_t version = kOldestWorldSave; version <= kWorldSaveVersion; ++version) {
    const fs::path sample = samples / ("career_v" + std::to_string(version) + ".sav");
    if (!fs::exists(sample)) { std::printf("FAIL no sample of version %u: %s\n", version, sample.c_str()); ++fails; continue; }
    fs::copy_file(sample, folder / "career_0001.sav", fs::copy_options::overwrite_existing);
    std::vector<uint8_t> ended[2];
    for (auto& end : ended) {
      SaveInfo info;
      WorldSave s = load_slot(slots, 1, SlotFile::Current, &info);
      World& w = s.world;
      CHECK(info.world_version == version && s.kind == SaveKind::Career && !s.rng && info.date == w.date && info.club == w.manager_club);
      if (version < 40) {
        const World before = w;
        const auto notes = complete_tactics(w, tactics, coach_teams, t.development.rating);
        size_t bad = 0;
        for (size_t i = 0; i < w.teams.size(); ++i) {
          const auto p = w.teams[i].tactics.positions();
          bad += p != before.teams[i].tactics.positions() || (p != std::array<uint8_t, 11>{} && w.teams[i].tactics.blocks[1].slider(0) == 0);
        }
        for (size_t i = 0; i < w.coaches.size(); ++i) bad += w.coaches[i].tactics.positions() != before.coaches[i].tactics.positions();
        CHECK(!notes.empty() && bad == 0);
        const auto saved = save_career(w);
        CHECK(complete_tactics(w, tactics, coach_teams, t.development.rating).empty() && save_career(w) == saved);
        if (&end == ended) for (const std::string& n : notes) std::printf("version %u: %s\n", version, n.c_str());
      }
      save_slot(slots, 2, w, "again", 0);
      CHECK(save_career(load_slot(slots, 2).world) == save_career(w));
      competition::Xorshift128 rng;
      rng.s = {123456789u, 0x159A55E5u, 0x1F123BB5u, 0x05491333u};
      auto alt = competition::XorshiftAlt::from_seed(7);
      MlOptions opt = career_options(w);
      opt.sim_user_matches = true;
      opt.scene_answer = first_answer();
      opt.alt_random = &alt;
      career_loaded(w, t, opt);
      size_t played = 0, unsupported = 0;
      uint32_t date = w.date;
      const uint32_t first = date;
      for (int k = 0; k < 10; ++k) {
        run_until(w, t, rng, make_date(int(date & 0xFFFF) + 2, 1, 1), opt, [&](const RunEvent& e, const World&, const competition::Xorshift128&) {
          if (e.stage != RunStage::AfterStep) return;
          played += e.day->matches_played;
          unsupported += e.day->unsupported.size() + e.day->agent_issues.size();
          for (const std::string& u : e.day->unsupported) std::printf("unsupported: %s\n", u.c_str());
        }, 1);
        CHECK(day_number(w.date) > day_number(date));
        date = w.date;
      }
      CHECK(played > 0 && unsupported == 0);
      if (&end == ended) std::printf("version %u: %08x to %08x, %zu matches\n", version, first, date, played);
      end = save_session(w, rng, &alt);
    }
    CHECK(ended[0] == ended[1]);
  }
  fs::remove_all(folder);
  std::printf(fails ? "FAILED: %d\n" : "ok\n", fails);
  return fails != 0;
}
