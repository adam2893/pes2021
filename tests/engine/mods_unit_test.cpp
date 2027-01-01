// The user's mods over a small made-up game: order, names of files, archives, folders of Sider, requirements, damaged parts. No game data.
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "vfs/mods.h"

#define main cpk_unit_main
#include "cpk_unit_test.cpp"
#undef main

namespace fs = std::filesystem;
using pes::vfs::ModSet;
using pes::vfs::Vfs;

static int wrong = 0;
#define MCHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++wrong; } } while (0)

static void put(const fs::path& file, const std::string& text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}
static void put(const fs::path& file, const Bytes& b) { put(file, std::string(b.begin(), b.end())); }
static Bytes bytes(const std::string& s) { return Bytes(s.begin(), s.end()); }
static Bytes archive(const std::string& dir, const std::string& name, const std::string& text) { return build_cpk({{dir, name, bytes(text), text.size()}}, true); }
static bool has(const std::vector<std::string>& notes, const std::string& words) {
  for (const auto& n : notes) if (n.find(words) != std::string::npos) return true;
  return false;
}

int main() {
  const fs::path root = fs::temp_directory_path() / "pes_mods_unit_test", mods = root / "mods";
  fs::remove_all(root);
  put(root / "Data" / "dt10.cpk", build_cpk({{"common/menu", "List.bin", bytes("game"), 4}, {"eng/string", "all.str", bytes("words"), 5}, {"common/menu", "other.bin", bytes("same"), 4}}, true));
  const auto game = [&] { Vfs v; v.mount_game((root / "Data").string()); return v; };
  const auto text = [](const Vfs& v, const std::string& path) { const auto b = v.read(path); return std::string(b.begin(), b.end()); };

  {  // no folder, an empty folder: nothing changes
    Vfs v = game();
    MCHECK(pes::vfs::mount_mods(v, "").mods.empty() && pes::vfs::mount_mods(v, mods.string()).mods.empty());
    fs::create_directories(mods);
    const ModSet s = pes::vfs::mount_mods(v, mods.string());
    MCHECK(!s.any() && pes::vfs::report(s).empty() && v.archive_count() == 1 && !v.exists("COMMON/menu/List.bin"));
  }
  put(mods / "Alpha" / "common" / "menu" / "list.bin", "alpha");                       // other capital letters than the game's
  put(mods / "Alpha" / "readme.txt", "about");
  put(mods / "beta" / "common" / "menu" / "List.bin", "beta");
  put(mods / "beta" / "common" / "menu" / "New.bin", "new");
  {  // without a list: by name, the first wins
    Vfs v = game();
    const ModSet s = pes::vfs::mount_mods(v, mods.string());
    MCHECK(s.mods.size() == 2 && s.mods[0].folder == "Alpha" && s.any());
    MCHECK(text(v, "common/menu/List.bin") == "alpha" && v.exists("common/menu/LIST.bin") && v.source("common/menu/List.bin") == "Alpha");
    MCHECK(v.read_game("common/menu/List.bin") == bytes("game") && v.read_game("common/menu/other.bin") == bytes("same"));
    MCHECK(v.from_mod("common/menu/List.bin") && !v.from_mod("common/menu/other.bin"));
    MCHECK(text(v, "common/menu/new.bin") == "new");
    bool none = false;
    try { v.read_game("common/menu/New.bin"); } catch (const pes::cpk::Error&) { none = true; }
    MCHECK(none);
    MCHECK(s.conflicts.size() == 1 && s.conflicts[0].path == "common/menu/List.bin" && s.conflicts[0].mods == (std::vector<std::string>{"Alpha", "beta"}));
    MCHECK(s.mods[0].replaced == 1 && s.mods[0].added == 0 && s.mods[1].replaced == 1 && s.mods[1].added == 1);
    MCHECK(s.owner(v, "common/menu/List.bin") == &s.mods[0] && s.owner(v, "common/menu/other.bin") == nullptr);
    MCHECK(pes::vfs::report(s).find("common/menu/List.bin: Alpha wins over beta") != std::string::npos);
    MCHECK(pes::vfs::report(s, 0).find("and 1 more") != std::string::npos);
  }
  {  // the list: first line wins, what is not listed is off
    put(mods / "mods.txt", "# mine\r\nBETA\r\nabsent\r\nalpha\r\nbeta\r\n");
    put(mods / "gamma" / "common" / "menu" / "List.bin", "gamma");
    Vfs v = game();
    const ModSet s = pes::vfs::mount_mods(v, mods.string());
    MCHECK(s.mods.size() == 2 && s.mods[0].folder == "beta" && text(v, "common/menu/List.bin") == "beta");
    MCHECK(has(s.notes, "\"absent\"") && has(s.notes, "\"gamma\" is off"));
  }
  {  // an addition to Sider: its lines in order, folders that are not its own, modules
    put(mods / "side" / "sider.ini", "; cpk.root = \".\\off\"\r\nlivecpk.enabled = 1\r\nCPK.root = \".\\LiveCPK\\One\" ; first\r\ncpk.root = \".\\livecpk\\two\"\r\ncpk.root = \"c:\\games\\x\"\r\ncpk.root = \"..\\beta\"\r\ncpk.root = \".\\livecpk\\gone\"\r\nlua.module = \"camera.lua\"\r\n");
    put(mods / "side" / "livecpk" / "one" / "common" / "menu" / "List.bin", "one");
    put(mods / "side" / "livecpk" / "two" / "common" / "menu" / "List.bin", "two");
    put(mods / "side" / "livecpk" / "two" / "common" / "menu" / "other.bin", "two");
    put(mods / "side" / "livecpk" / "two" / "strange" / "x.bin", "?");
    put(mods / "side" / "livecpk" / "off" / "common" / "menu" / "other.bin", "off");
    put(mods / "mods.txt", "side\n");
    Vfs v = game();
    const ModSet s = pes::vfs::mount_mods(v, mods.string());
    MCHECK(text(v, "common/menu/List.bin") == "one" && text(v, "common/menu/other.bin") == "two" && s.conflicts.empty() && s.mods[0].replaced == 2);
    const auto& n = s.mods[0].notes;
    MCHECK(has(n, "c:\\games\\x\" is not a folder of this mod") && has(n, "..\\beta\" is not a folder of this mod") && has(n, "gone\" is not there"));
    MCHECK(has(n, "camera.lua") && has(n, "strange/x.bin") && !v.exists("strange/x.bin"));
    put(mods / "side" / "sider.ini", "livecpk.enabled = 0\ncpk.root = \".\\livecpk\\one\"\n");
    Vfs w = game();
    MCHECK(!pes::vfs::mount_mods(w, mods.string()).any() && text(w, "common/menu/List.bin") == "game");
    fs::remove(mods / "side" / "sider.ini");   // without it the folders of livecpk, by name
    Vfs x = game();
    pes::vfs::mount_mods(x, mods.string());
    MCHECK(text(x, "common/menu/List.bin") == "one" && text(x, "common/menu/other.bin") == "off");
  }
  {  // archives: by name or by the mod's own list, below its loose files; a damaged one is left out
    put(mods / "packs" / "a.cpk", archive("common/menu", "List.bin", "a"));
    put(mods / "packs" / "b.cpk", archive("common/menu", "List.bin", "b"));
    put(mods / "packs" / "c.cpk", "not an archive");
    put(mods / "mods.txt", "packs\n");
    Vfs v = game();
    const ModSet s = pes::vfs::mount_mods(v, mods.string());
    MCHECK(text(v, "common/menu/List.bin") == "b" && has(s.mods[0].notes, "c.cpk cannot be read") && s.conflicts.empty());
    Bytes list(16 + 2 * 48, 0);
    list[0] = 100; list[4] = 2;
    std::copy_n("b.cpk", 5, list.begin() + 16);
    std::copy_n("a.cpk", 5, list.begin() + 64);
    put(mods / "packs" / "DpFileList.bin", list);
    Vfs w = game();
    const ModSet t = pes::vfs::mount_mods(w, mods.string());
    MCHECK(text(w, "common/menu/List.bin") == "a" && has(t.mods[0].notes, "c.cpk is not in DpFileList.bin"));
    put(mods / "packs" / "common" / "menu" / "List.bin", "loose");
    Vfs x = game();
    pes::vfs::mount_mods(x, mods.string());
    MCHECK(text(x, "common/menu/List.bin") == "loose");
    // the same list in the game's own download folder
    fs::create_directories(root / "download");
    for (const char* f : {"a.cpk", "b.cpk", "DpFileList.bin"}) fs::copy_file(mods / "packs" / f, root / "download" / f);
    put(root / "download" / "z.cpk", archive("common/menu", "List.bin", "z"));
    Vfs y = game();
    MCHECK(text(y, "common/menu/List.bin") == "a" && y.archive_count() == 3);
    fs::remove_all(root / "download");
    list[4] = 65;
    MCHECK(pes::vfs::parse_download_list(list).empty() && pes::vfs::parse_download_list({1, 2, 3}).empty());
  }
  {  // requirements and versions; what one mod takes away, another one may need
    put(mods / "base" / "mod.ini", "name = The base\nversion = 1.10\n");
    put(mods / "base" / "common" / "menu" / "List.bin", "base");
    put(mods / "more" / "mod.ini", "needs = base 1.9   ; the base\n");
    put(mods / "more" / "common" / "menu" / "other.bin", "more");
    put(mods / "late" / "mod.ini", "needs = base 2, Alpha\n");
    put(mods / "late" / "common" / "menu" / "other.bin", "late");
    put(mods / "last" / "mod.ini", "needs = late\ncpk.root = files\n");
    put(mods / "last" / "files" / "common" / "menu" / "other.bin", "last");
    put(mods / "mods.txt", "last\nlate\nmore\nbase\nempty\n");
    fs::create_directories(mods / "empty");
    Vfs v = game();
    const ModSet s = pes::vfs::mount_mods(v, mods.string());
    MCHECK(!s.mods[0].on && !s.mods[1].on && s.mods[2].on && s.mods[3].on && !s.mods[4].on);
    MCHECK(has(s.mods[1].notes, "base 2") && has(s.mods[0].notes, "late") && has(s.mods[4].notes, "no files"));
    MCHECK(text(v, "common/menu/other.bin") == "more" && s.mods[3].name == "The base");
    MCHECK(pes::vfs::report(s).find("on   The base 1.10 (folder base): 1 file of the game replaced, 0 new") != std::string::npos);
  }
  MCHECK(pes::vfs::version_at_least("1.10", "1.9") && pes::vfs::version_at_least("1", "1.0") && !pes::vfs::version_at_least("", "0.1") && pes::vfs::version_at_least("v2b", "2"));
  fs::remove_all(root);
  if (!wrong) std::printf("mods unit: ok\n");
  return wrong ? 1 : 0;
}
