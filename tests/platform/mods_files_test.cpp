// Real modifications of the community over the installed game, as they were distributed: a layout, pictures, a font, texts. Each is used instead of the
// game's file; without mods everything is as before; damaged versions of the same files give way to the game's own; the installation is not written to.
//   mods_files_test <empty working folder>      needs PES_DATA and PES_PRIVATE (ui7/mods-real); 77 without them
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "formats/afp/afp.h"
#include "menu_app.h"
#include "ui/library.h"
#include "vfs/mods.h"

namespace fs = std::filesystem;
using pes::platform::MenuApp;
using pes::ui::Library;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

namespace {

constexpr const char* kLayout = "common/menu/general/matchMenuSettingList.bin";
constexpr const char* kFont = "common/menu/font/ext_fnt.bin";
constexpr const char* kTexts = "eng/string/all.str";
constexpr const char* kShared = "common/menu/system/cmnPartsComposite.bin";

struct Game {
  pes::vfs::Vfs files;
  pes::vfs::ModSet mods;
  std::vector<std::string> told;
  std::optional<Library> lib;
  Game(const std::string& data, const std::string& folder) {
    files.mount_game(data);
    mods = pes::vfs::mount_mods(files, folder);
    lib.emplace([this](const std::string& p) { return files.read(p); }, "eng",
                Library::Mods{[this](const std::string& p) { return files.from_mod(p); }, [this](const std::string& p) { return files.read_game(p); },
                              [this](const std::string& s) { told.push_back(s); }});
  }
  Game(const Game&) = delete;
};

std::map<std::string, std::pair<uintmax_t, fs::file_time_type>> installation(const std::string& data) {
  std::map<std::string, std::pair<uintmax_t, fs::file_time_type>> out;
  for (const auto& e : fs::recursive_directory_iterator(fs::path(data) / "..")) out[e.path().string()] = {e.is_regular_file() ? e.file_size() : 0, e.last_write_time()};
  return out;
}

bool same(const pes::ui::DrawList& a, const pes::ui::DrawList& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i].node != b[i].node || a[i].vertices.size() != b[i].vertices.size() || bool(a[i].image) != bool(b[i].image)) return false;
    if (a[i].image && a[i].image->bytes != b[i].image->bytes) return false;
    for (size_t k = 0; k < a[i].vertices.size(); ++k)
      if (a[i].vertices[k].x != b[i].vertices[k].x || a[i].vertices[k].y != b[i].vertices[k].y || a[i].vertices[k].u != b[i].vertices[k].u) return false;
  }
  return true;
}

void put(const fs::path& file, const std::vector<uint8_t>& b) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}

}  // namespace

int main(int argc, char** argv) try {
  const char *data = std::getenv("PES_DATA"), *own = std::getenv("PES_PRIVATE");
  const std::string real = own ? std::string(own) + "/ui7/mods-real" : "";
  if (!data || !fs::is_directory(real)) return 77;
  if (argc != 2) return 2;
  const fs::path work = argv[1];
  const auto before = installation(data);

  Game plain(data, ""), modded(data, real);
  std::printf("%s", pes::vfs::report(modded.mods, 5).c_str());
  CHECK(plain.mods.mods.empty() && plain.files.file_count() == 83380);
  CHECK(modded.mods.mods.size() == 3 && modded.mods.mods[0].on && modded.mods.mods[1].on && modded.mods.mods[2].on);

  // the layout: its movie comes from the mod's file and is another one
  for (Game* g : {&plain, &modded}) g->lib->open(kLayout);
  const auto* a = plain.lib->layout("matchMenuSettingList");
  const auto* b = modded.lib->layout("matchMenuSettingList");
  CHECK(a && b && a->script.children.size() == b->script.children.size() && a->timeline.names != b->timeline.names);
  CHECK(modded.files.from_mod(kLayout) && plain.files.read(kLayout) != modded.files.read(kLayout));

  // a picture the game does not have, and every picture of the mods can be read
  size_t pictures = 0, added = 0;
  for (size_t s = plain.files.archive_count(); s < modded.files.archive_count(); ++s)
    for (const std::string& path : modded.files.contents(s)) {
      if (!path.ends_with(".dds") && !path.ends_with(".png")) continue;
      ++pictures;
      const auto image = modded.lib->file(path);
      CHECK(image && image->width > 0);
      added += !plain.files.exists(path);
      if (!plain.files.exists(path)) CHECK(!plain.lib->file(path));
    }
  std::printf("%zu pictures read, %zu of them new to the game\n", pictures, added);
  CHECK(pictures > 100);

  // the fonts: letters that are new or drawn otherwise
  size_t letters = 0, other = 0;
  for (int number = 0; number < 8; ++number) {
    const auto *f = plain.lib->font(number), *g = modded.lib->font(number);
    CHECK(!f == !g);
    if (!f || !g) continue;
    for (char32_t c = 1; c < 0x110000; ++c) {
      const auto *a = f->find(c), *b = g->find(c);
      letters += b != nullptr;
      if (b) other += !a || a->w != b->w || a->h != b->h || f->rgba(*a) != g->rgba(*b);
    }
  }
  std::printf("fonts: %zu letters, %zu of them new or drawn otherwise\n", letters, other);
  CHECK(other > 0);

  // the texts
  size_t texts = 0;
  for (uint32_t group = 0; group < 256; ++group)
    for (uint32_t n = group << 16; n < (group << 16) + 3000; ++n) texts += plain.lib->text(n) != modded.lib->text(n);
  std::printf("texts: %zu differ\n", texts);
  CHECK(texts > 0);
  for (const std::string& s : modded.told) std::printf("told: %s\n", s.c_str());
  CHECK(modded.told.empty());

  // the main menu: no folder of mods, an empty one and none of the option are the same picture
  fs::create_directories(work / "none");
  const MenuApp one({data, (work / "s1").string(), "eng", {}, 7}), two({data, (work / "s2").string(), "eng", {}, 7, (work / "none").string()});
  CHECK(same(one.draw(2000), two.draw(2000)));
  MenuApp with({data, (work / "s3").string(), "eng", {}, 7, real});
  CHECK(!with.draw(2000).empty() && !same(one.draw(2000), with.draw(2000)));

  // damaged versions: cut off, overwritten, empty. The menus stand and say so.
  for (int kind = 0; kind < 3; ++kind) {
    const fs::path bad = work / ("bad" + std::to_string(kind));
    for (const char* path : {kLayout, kFont, kTexts, kShared, "common/menu/general/modeMainMenuFl.bin"}) {
      auto bytes = plain.files.read(path);
      if (kind == 0) bytes.resize(bytes.size() / 2);
      if (kind == 1) for (size_t i = 16; i < bytes.size(); i += 7) bytes[i] = uint8_t(i * 31);
      if (kind == 2) bytes.clear();
      put(bad / "damaged" / path, bytes);
    }
    std::vector<std::string> told;
    const MenuApp app({data, (work / "s4").string(), "eng", {}, 7, bad.string(), [&](const std::string& s) { told.push_back(s); }});
    CHECK(same(one.draw(2000), app.draw(2000)) && !told.empty());
    Game broken(data, bad.string());
    broken.lib->open(kLayout);
    CHECK(broken.lib->layout("matchMenuSettingList") && broken.lib->font(1) && broken.lib->text(3407936) == plain.lib->text(3407936) && broken.told.size() == 3);
  }
  // the mod's layout, whose numbers have the smallest byte first, with single bytes overwritten: an exception at most
  const auto stored = modded.files.read(kLayout);
  const auto whole = pes::afp::unwrap(stored.data(), stored.size());
  std::mt19937 lots(1);
  size_t refused = 0;
  for (int i = 0; i < 400; ++i) {
    auto bytes = whole;
    for (int k = 0; k < 3; ++k) bytes[64 + lots() % (i % 2 ? 0x200 : bytes.size() - 64)] = uint8_t(lots());
    Library lib([&](const std::string&) { return bytes; }, "eng");
    try { lib.open(kLayout); } catch (const std::exception&) { ++refused; }
  }
  std::printf("overwritten layouts: %zu of 400 refused\n", refused);

  // a layout that lacks parts: one of another page under its name
  put(work / "other" / "wrong" / kShared, plain.files.read(kLayout));
  const MenuApp lacking({data, (work / "s5").string(), "eng", {}, 7, (work / "other").string()});
  CHECK(same(one.draw(2000), lacking.draw(2000)));

  CHECK(installation(data) == before);
  std::printf("mods files: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
} catch (const std::exception& e) {
  std::printf("mods files: %s\n", e.what());
  return 1;
}
