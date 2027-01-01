// The user's mods: a folder of folders laid over the game's files, in an order the user gives. Nothing is converted and nothing is written here; the game's
// own folders are never touched. What cannot be used is reported, never fatal. Format for modders: docs/modding.md.
//
// Order: mods.txt, one folder name per line, the first line wins (as the lines cpk.root of Sider, whose manual is the source of that rule and of the
// meaning of sider.ini: sider7-master, MIT). Without mods.txt: every folder, by name, the first name wins.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "vfs/vfs.h"

namespace pes::vfs {

struct Mod {
  std::string folder, name, version;    // name: of mod.ini, else the folder's
  std::vector<std::string> needs;       // as written in mod.ini: a folder, or a folder and the least version
  bool on = true;
  std::vector<std::string> sources;     // its folders and archives, the strongest first
  size_t replaced = 0, added = 0;       // files of the game it stands for; files the game does not have
  std::vector<std::string> notes;       // what was left out, and why
};

struct Conflict { std::string path; std::vector<std::string> mods; };   // folders; the first one wins

struct ModSet {
  std::vector<Mod> mods;                // the strongest first, those that are off included
  std::vector<Conflict> conflicts;      // by path
  std::vector<std::string> notes;       // about the list itself
  bool any() const;                     // is one of them on
  const Mod* owner(const Vfs& files, const std::string& path) const;   // whose file is served; nullptr: the game's
};

// The values of a text with lines "key = value"; comments begin with ';' or '#', quotes around a value are dropped. Keys may repeat; they are in small letters.
std::multimap<std::string, std::string> parse_settings(const std::string& text);
bool version_at_least(const std::string& version, const std::string& least);   // numbers between dots

// Mounts the mods of a folder above everything `files` has. No such folder: no mods, and `files` stays as it was.
ModSet mount_mods(Vfs& files, const std::string& folder);

std::string report(const ModSet& set, size_t most_conflicts = size_t(-1));   // plain text for the user; empty without mods and notes

}  // namespace pes::vfs
