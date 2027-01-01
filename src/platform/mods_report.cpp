#include "mods_report.h"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <set>

#include "pc/career_names.h"
#include "ui/library.h"
#include "ui/text.h"

namespace pes::platform {
namespace {

std::string report_file(const std::string& folder) { return (std::filesystem::path(folder) / "mods-report.txt").string(); }

}  // namespace

void tell_mods(const vfs::ModSet& set, const std::string& folder) {
  constexpr size_t kInTerminal = 10;   // conflicts
  const std::string whole = vfs::report(set);
  if (whole.empty()) return;
  std::printf("%s", vfs::report(set, kInTerminal).c_str());
  std::ofstream out(report_file(folder), std::ios::binary);   // a folder that cannot be written to keeps the report in the terminal
  out << whole;
}

void tell_of_mod_file(const std::string& sentence, const std::string& folder) {
  std::printf("mods: %s\n", sentence.c_str());
  std::ofstream(report_file(folder), std::ios::binary | std::ios::app) << sentence << "\n";
}

int check_mods(const std::string& data_dir, const std::string& mods_dir, const std::string& language) try {
  vfs::Vfs files;
  files.mount_game(data_dir);
  const vfs::ModSet set = vfs::mount_mods(files, mods_dir);
  if (set.mods.empty()) { std::printf("no mods in %s\n", mods_dir.c_str()); return 0; }
  tell_mods(set, mods_dir);
  size_t faults = 0, read = 0;
  const auto tell = [&](const std::string& s) { ++faults; tell_of_mod_file(s, mods_dir); };
  const auto library = [&](const std::string& of) {
    return ui::Library([&](const std::string& p) { return files.read(p); }, of,
                       ui::Library::Mods{[&](const std::string& p) { return files.from_mod(p); }, [&](const std::string& p) { return files.read_game(p); }, tell});
  };
  ui::Library lib = library(language);
  bool fonts = false, database = false;
  std::set<std::string> texts;
  for (size_t s = 0; s < files.archive_count(); ++s) {
    for (const std::string& path : files.contents(s)) {
      if (!files.from_mod(path) || files.source(path) != files.archives()[s]) continue;
      if (path.ends_with(".dds") || path.ends_with(".png")) { ++read; lib.file(path); }
      else if (path.starts_with("common/menu/font/")) { ++read; fonts = true; }
      else if (path.starts_with("common/menu/") && path.ends_with(".bin")) { ++read; try { lib.open(path); } catch (const std::exception&) {} }   // told already
      else if (path.ends_with("/string/all.str")) { ++read; texts.insert(path.substr(0, path.find('/'))); }
      else if (path.starts_with("common/etc/pesdb/")) { ++read; database = true; }
    }
  }
  if (fonts) for (int n = 1; n < 256; ++n) if (ui::font_info(n)) lib.font(n);
  for (const std::string& of : texts) { ui::Library l = library(of); l.text(0); }
  if (database) try { CareerNames(files, language); } catch (const std::exception& e) { tell(std::string("the database cannot be used: ") + e.what()); }
  std::printf("%zu files of kinds this program knows were read, %zu remarks. %s\n", read, faults, report_file(mods_dir).c_str());
  return faults ? 1 : 0;
} catch (const std::exception& e) {
  std::fprintf(stderr, "mods: %s\n", e.what());
  return 1;
}

}  // namespace pes::platform
