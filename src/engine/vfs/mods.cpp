#include "vfs/mods.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <system_error>

namespace pes::vfs {
namespace fs = std::filesystem;

namespace {

std::string trimmed(const std::string& s) {
  const char* kBlank = " \t\r\n";
  const size_t a = s.find_first_not_of(kBlank);
  return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(kBlank) - a + 1);
}

std::optional<std::string> text_of(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  std::string s((std::istreambuf_iterator<char>(in)), {});
  return s.starts_with("\xEF\xBB\xBF") ? s.substr(3) : s;
}

// Names in a folder, sorted without regard to capital letters, so that every system gives the same order.
std::vector<std::string> names_in(const fs::path& folder, bool folders) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code kind;
    const std::string name = it->path().filename().string();
    if (name.starts_with(".") || !(folders ? it->is_directory(kind) : it->is_regular_file(kind))) continue;
    out.push_back(name);
  }
  std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) { return std::pair(folded(a), a) < std::pair(folded(b), b); });
  return out;
}

std::optional<std::string> name_in(const fs::path& folder, const std::string& name, bool folders) {
  for (const std::string& n : names_in(folder, folders)) if (folded(n) == folded(name)) return n;
  return std::nullopt;
}

// A folder named in an ini file, from the folder of that file. Empty when it leads out of the mod or is not there; `why` then says which.
std::optional<fs::path> folder_in(const fs::path& base, std::string named, std::string& why) {
  std::replace(named.begin(), named.end(), '\\', '/');
  if (named.starts_with("/") || (named.size() > 1 && named[1] == ':')) { why = "is not a folder of this mod"; return std::nullopt; }
  fs::path at = base;
  std::istringstream parts(named);
  for (std::string part; std::getline(parts, part, '/');) {
    if (part.empty() || part == ".") continue;
    if (part == "..") { why = "is not a folder of this mod"; return std::nullopt; }
    const auto there = name_in(at, part, true);
    if (!there) { why = "is not there"; return std::nullopt; }
    at /= *there;
  }
  return at;
}

std::vector<std::string> files_below(const fs::path& root) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code kind;
    if (it->path().filename().string().starts_with(".")) { if (it->is_directory(kind)) it.disable_recursion_pending(); continue; }
    if (it->is_regular_file(kind)) out.push_back(it->path().lexically_relative(root).generic_string());
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::string counted(size_t n, const char* one, const char* more) { return std::to_string(n) + " " + (n == 1 ? one : more); }

struct Root { std::string shown; fs::path folder; std::vector<std::string> files; };

struct Contents { std::vector<Root> roots; std::vector<std::string> archives; };   // roots: the strongest first; archives: the weakest first

// What a mod's folder holds for the game. `tops`: the folders at the top of the game's own files, folded.
Contents look_into(const fs::path& folder, const std::set<std::string>& tops, Mod& mod) {
  Contents out;
  const auto read_ini = [&](const char* name) {
    const auto file = name_in(folder, name, false);
    const auto text = file ? text_of(folder / *file) : std::nullopt;
    return text ? parse_settings(*text) : std::multimap<std::string, std::string>{};
  };
  const auto own = read_ini("mod.ini"), sider = read_ini("sider.ini");
  const auto value = [&](const char* key) { const auto it = own.find(key); return it == own.end() ? std::string() : it->second; };
  if (!value("name").empty()) mod.name = value("name");
  mod.version = value("version");
  for (auto [it, end] = own.equal_range("needs"); it != end; ++it) {
    std::istringstream list(it->second);
    for (std::string one; std::getline(list, one, ',');) if (!trimmed(one).empty()) mod.needs.push_back(trimmed(one));
  }

  std::set<fs::path> seen;
  size_t strangers = 0;
  std::string stranger;
  const auto add_root = [&](const std::string& shown, const fs::path& root) {
    if (!seen.insert(root).second) return;
    Root r{shown, root, {}};
    for (const std::string& f : files_below(root)) {
      if (tops.count(folded(f.substr(0, f.find('/'))))) { r.files.push_back(f); continue; }
      if (root == folder) continue;   // beside the game's folders lie descriptions, ini files, archives
      if (strangers++ == 0) stranger = shown + "/" + f;
    }
    if (r.files.empty()) { if (root != folder) mod.notes.push_back("\"" + shown + "\" holds no file in a folder of the game"); }
    else out.roots.push_back(std::move(r));
  };

  for (const auto* ini : {&own, &sider}) {
    if (!out.roots.empty()) break;
    if (const auto on = ini->find("livecpk.enabled"); on != ini->end() && on->second == "0") { mod.notes.push_back("sider.ini has livecpk.enabled = 0: its folders are off"); continue; }
    for (auto [it, end] = ini->equal_range("cpk.root"); it != end; ++it) {
      std::string why;
      if (const auto root = folder_in(folder, it->second, why)) add_root(it->second, *root);
      else mod.notes.push_back("\"" + it->second + "\" " + why);
    }
  }
  if (own.count("cpk.root") + sider.count("cpk.root") == 0) {
    add_root(".", folder);
    if (const auto live = name_in(folder, "livecpk", true); live && out.roots.empty())
      for (const std::string& n : names_in(folder / *live, true)) add_root(*live + "/" + n, folder / *live / n);
    if (out.roots.size() > 1) mod.notes.push_back("no sider.ini: the folders of livecpk are taken in the order of their names");
  }
  if (strangers) mod.notes.push_back(counted(strangers, "file lies", "files lie") + " outside the folders of the game and cannot be used, for example " + stranger);

  const auto listed = name_in(folder, "DpFileList.bin", false);
  if (listed) {
    const std::string text = text_of(folder / *listed).value_or("");
    for (const std::string& n : parse_download_list(std::vector<uint8_t>(text.begin(), text.end())))
      if (const auto there = name_in(folder, n, false)) out.archives.push_back(*there);
  }
  for (const std::string& n : names_in(folder, false)) {
    if (!folded(n).ends_with(".cpk") || std::find(out.archives.begin(), out.archives.end(), n) != out.archives.end()) continue;
    if (listed && !out.archives.empty()) mod.notes.push_back(n + " is not in DpFileList.bin and is left out, as in the original");
    else if (!listed) out.archives.push_back(n);
  }

  // Programs cannot run here: they change the original's own program.
  size_t programs = sider.count("lua.module") + sider.count("dll.module");
  std::string program = programs ? (sider.count("lua.module") ? sider.find("lua.module") : sider.find("dll.module"))->second : std::string();
  if (!programs)
    for (const std::string& f : files_below(folder)) {
      const std::string l = folded(f);
      if (!l.ends_with(".lua") && !l.ends_with(".dll") && !l.ends_with(".exe") && !l.ends_with(".asi")) continue;
      if (programs++ == 0) program = f;
    }
  if (programs) mod.notes.push_back(counted(programs, "module or program is", "modules or programs are") + " not run, for example " + program + ": what this mod does by program is missing");
  return out;
}

// Turns off every mod whose needs are not met, again and again, because that can take away what another one needs.
void check_needs(std::vector<Mod>& mods) {
  for (bool again = true; again;) {
    again = false;
    for (Mod& m : mods) {
      if (!m.on) continue;
      for (const std::string& need : m.needs) {
        const size_t space = need.find_last_of(" \t");
        const auto is_on = [&](const std::string& folder, const std::string& least) {
          return std::any_of(mods.begin(), mods.end(), [&](const Mod& o) { return o.on && folded(o.folder) == folded(folder) && version_at_least(o.version, least); });
        };
        if (is_on(need, "") || (space != std::string::npos && is_on(trimmed(need.substr(0, space)), need.substr(space + 1)))) continue;
        m.on = false;
        again = true;
        m.notes.push_back("off: it needs \"" + need + "\", which is not there, is off or is older");
        break;
      }
    }
  }
}

}  // namespace

bool ModSet::any() const { return std::any_of(mods.begin(), mods.end(), [](const Mod& m) { return m.on; }); }

const Mod* ModSet::owner(const Vfs& files, const std::string& path) const {
  if (!files.from_mod(path)) return nullptr;
  const std::string label = files.source(path);
  for (const Mod& m : mods) if (std::find(m.sources.begin(), m.sources.end(), label) != m.sources.end()) return &m;
  return nullptr;
}

std::multimap<std::string, std::string> parse_settings(const std::string& text) {
  std::multimap<std::string, std::string> out;
  std::istringstream lines(text);
  for (std::string line; std::getline(lines, line);) {
    line = trimmed(line);
    const size_t eq = line.find('=');
    if (line.empty() || line[0] == ';' || line[0] == '#' || eq == std::string::npos) continue;
    std::string value = trimmed(line.substr(eq + 1));
    if (value.size() > 1 && value.front() == '"') value = value.substr(1, value.find('"', 1) - 1);   // what follows the closing quote is a comment
    else if (const size_t note = value.find_first_of(";#"); note != std::string::npos && note > 0 && (value[note - 1] == ' ' || value[note - 1] == '\t')) value = trimmed(value.substr(0, note));
    out.emplace(folded(trimmed(line.substr(0, eq))), value);
  }
  return out;
}

bool version_at_least(const std::string& version, const std::string& least) {
  const auto numbers = [](const std::string& s) {
    std::vector<int> out;
    for (const char *p = s.data(), *end = p + s.size(); p < end;) {
      int n = 0;
      const auto r = std::from_chars(p, end, n);
      if (r.ec != std::errc{}) { ++p; continue; }
      out.push_back(n);
      p = r.ptr;
    }
    while (!out.empty() && out.back() == 0) out.pop_back();
    return out;
  };
  return numbers(version) >= numbers(least);
}

ModSet mount_mods(Vfs& files, const std::string& folder) {
  ModSet set;
  std::error_code ec;
  if (folder.empty() || !fs::is_directory(folder, ec)) return set;
  const std::vector<std::string> there = names_in(folder, true);
  if (const auto list = name_in(folder, "mods.txt", false)) {
    std::set<std::string> taken;
    std::istringstream lines(text_of(fs::path(folder) / *list).value_or(""));
    for (std::string line; std::getline(lines, line);) {
      line = trimmed(line);
      if (line.empty() || line[0] == '#' || line[0] == ';' || !taken.insert(folded(line)).second) continue;
      const auto it = std::find_if(there.begin(), there.end(), [&](const std::string& n) { return folded(n) == folded(line); });
      if (it == there.end()) set.notes.push_back("mods.txt names \"" + line + "\", but there is no such folder");
      else set.mods.push_back({.folder = *it, .name = *it});
    }
    for (const std::string& n : there) if (!taken.count(folded(n))) set.notes.push_back("\"" + n + "\" is off: it is not in mods.txt");
  } else {
    for (const std::string& n : there) set.mods.push_back({.folder = n, .name = n});
  }
  if (set.mods.empty()) return set;

  std::set<std::string> tops;
  for (const std::string& p : files.paths("")) if (const size_t at = p.find('/'); at != std::string::npos) tops.insert(folded(p.substr(0, at)));
  std::vector<Contents> contents;
  for (Mod& m : set.mods) contents.push_back(look_into(fs::path(folder) / m.folder, tops, m));
  for (size_t i = 0; i < set.mods.size(); ++i)
    if (contents[i].roots.empty() && contents[i].archives.empty()) {
      set.mods[i].on = false;
      set.mods[i].notes.push_back("off: it holds no files for the game");
    }
  check_needs(set.mods);
  if (!set.any()) return set;

  files.begin_mods();
  std::map<std::string, std::vector<size_t>> users;   // path to the mods that bring it, the weakest first
  const auto note = [&](size_t mod, size_t source) { for (std::string& p : files.contents(source)) if (auto& u = users[std::move(p)]; u.empty() || u.back() != mod) u.push_back(mod); };
  const std::vector<std::string> game = files.paths("");
  const std::set<std::string> known(game.begin(), game.end());
  for (size_t i = set.mods.size(); i-- > 0;) {
    Mod& m = set.mods[i];
    if (!m.on) continue;
    for (const std::string& a : contents[i].archives) {
      const std::string label = m.folder + "/" + a;
      try { files.mount(label, cpk::Archive::open((fs::path(folder) / m.folder / a).string())); }
      catch (const std::exception& e) { m.notes.push_back(a + " cannot be read: " + e.what()); continue; }
      m.sources.insert(m.sources.begin(), label);
      note(i, files.archive_count() - 1);
    }
    for (size_t r = contents[i].roots.size(); r-- > 0;) {
      Root& root = contents[i].roots[r];
      const std::string label = root.shown == "." ? m.folder : m.folder + "/" + root.shown;
      files.mount_files(label, root.folder.string(), std::move(root.files));
      m.sources.insert(m.sources.begin(), label);
      note(i, files.archive_count() - 1);
    }
    if (m.sources.empty()) { m.on = false; m.notes.push_back("off: none of its archives can be read"); }
  }
  for (const auto& [path, mods] : users) {
    for (size_t i : mods) ++(known.count(path) ? set.mods[i].replaced : set.mods[i].added);
    if (mods.size() < 2) continue;
    Conflict c{path, {}};
    for (size_t k = mods.size(); k-- > 0;) c.mods.push_back(set.mods[mods[k]].folder);
    set.conflicts.push_back(std::move(c));
  }
  return set;
}

std::string report(const ModSet& set, size_t most_conflicts) {
  std::ostringstream out;
  if (!set.mods.empty()) out << "Mods, the first one wins:\n";
  for (const Mod& m : set.mods) {
    out << (m.on ? "  on   " : "  off  ") << m.name;
    if (!m.version.empty()) out << " " << m.version;
    if (m.name != m.folder) out << " (folder " << m.folder << ")";
    if (m.on) out << ": " << counted(m.replaced, "file", "files") << " of the game replaced, " << m.added << " new";
    out << "\n";
    for (const std::string& n : m.notes) out << "         " << n << "\n";
  }
  for (const std::string& n : set.notes) out << "  " << n << "\n";
  if (!set.conflicts.empty()) out << counted(set.conflicts.size(), "file is", "files are") << " in more than one mod:\n";
  for (size_t i = 0; i < std::min(most_conflicts, set.conflicts.size()); ++i) {
    out << "  " << set.conflicts[i].path << ": " << set.conflicts[i].mods.front() << " wins over";
    for (size_t k = 1; k < set.conflicts[i].mods.size(); ++k) out << (k > 1 ? ", " : " ") << set.conflicts[i].mods[k];
    out << "\n";
  }
  if (set.conflicts.size() > most_conflicts) out << "  and " << set.conflicts.size() - most_conflicts << " more\n";
  return out.str();
}

}  // namespace pes::vfs
