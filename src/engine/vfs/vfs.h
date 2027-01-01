// Virtual file system over the game's CPK archives and, above them, folders and archives of mods. Keys are Entry::path() strings ('/' separators).
// When two sources hold the same path, the one mounted LAST wins. The original does the same within a folder's archives: of two binders with equal priority
// the one bound later is searched first, and the archives of the download folder have a higher priority than those of Data (FINDINGS "UI-7", probable).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "formats/cpk/cpk.h"

namespace pes::vfs {

// The names of the archives in the original's list of downloads (DpFileList.bin), in its order. Empty when it is not such a list.
std::vector<std::string> parse_download_list(const std::vector<uint8_t>& bytes);
std::string folded(std::string path);   // letters A to Z made small, as names of files are compared on Windows

class Vfs {
 public:
  // Opens every *.cpk directly inside dir (not recursive), sorted by filename; TOCs only.
  // Archives that fail to parse are skipped and listed in failed(). Returns archives mounted.
  size_t mount_dir(const std::string& dir);
  // The archives of a download folder: those of its DpFileList.bin in that order, as the original; without a readable list as mount_dir.
  size_t mount_download(const std::string& dir);
  // Mounts the game's data as the game sees it: data_dir (the Data folder), then the update pack folder data_dir/../download on top.
  size_t mount_game(const std::string& data_dir);
  // Mounts one already-open archive; later mounts override earlier ones on equal paths.
  void mount(std::string label, cpk::Archive archive);

  // Mounts an archive that is a file of this system, such as a stadium (Asset/model/bg/st048.cpk): its files stand beside all others, with the rank of the
  // source the archive comes from. So a mod's file of such a path stays above the game's archive, and a mod's archive takes the place of the game's whole one.
  // A second call does nothing. Throws cpk::Error when it is not there or damaged.
  void mount_inside(const std::string& path);

  // From here on mods are mounted: what comes now replaces a file whatever its capital letters, files are found the same way, and read_game still gives the
  // version of before.
  void begin_mods();
  // Files of a folder, `files` relative to it with '/' separators; they are opened when they are read.
  void mount_files(std::string label, std::string folder, std::vector<std::string> files);

  bool exists(const std::string& path) const { return find(path) != nullptr; }
  // Throws cpk::Error if the path is not mounted or the entry is bad.
  // Not thread-safe: archives share one stream each (see cpk::Archive::extract).
  std::vector<uint8_t> read(const std::string& path) const;
  std::vector<uint8_t> read_game(const std::string& path) const;   // without mods; throws as read
  // Label of the source that serves path, or "" if absent.
  std::string source(const std::string& path) const;
  bool from_mod(const std::string& path) const;

  std::vector<std::string> paths(const std::string& prefix) const;  // every mounted path that begins so, sorted
  std::vector<std::string> contents(size_t source) const;           // paths of one source, as the game writes them, whether or not it serves them
  const std::vector<std::string>& archives() const { return labels_; }  // labels of all sources, in the order of mounting

  size_t archive_count() const { return sources_.size(); }
  size_t file_count() const { return index_.size(); }
  size_t duplicate_count() const { return duplicates_; }  // entries that replaced an earlier path
  const std::vector<std::string>& failed() const { return failed_; }

 private:
  struct Slot { uint32_t source, entry; };
  struct Source {                          // an archive, or a folder with its files
    std::unique_ptr<cpk::Archive> archive;
    std::string folder;
    std::vector<std::string> files;
    uint32_t rank = 0;                     // the higher one serves a path: its own number, or that of the source it lies in
    size_t size() const { return archive ? archive->entries().size() : files.size(); }
    std::string path(size_t i) const { return archive ? archive->entries()[i].path() : files[i]; }
  };
  void add(std::string label, Source source);   // with its rank set
  bool of_mod(const Slot& slot) const { return mods_ && sources_[slot.source].rank >= first_mod_; }
  bool mount_file(const std::string& path);   // one archive of the disk; false and in failed() when it cannot be used
  const Slot* find(const std::string& path) const;
  std::vector<uint8_t> read(const Slot& slot) const;

  std::vector<std::string> labels_;
  std::vector<Source> sources_;
  std::unordered_map<std::string, Slot> index_;
  size_t duplicates_ = 0;
  std::vector<std::string> failed_;
  bool mods_ = false;
  uint32_t first_mod_ = 0;
  std::unordered_map<std::string, std::string> spelling_;   // folded path to the one of index_; filled by begin_mods
  std::unordered_map<std::string, Slot> game_;              // what mods have replaced
};

}  // namespace pes::vfs
