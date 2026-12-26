// Virtual file system over mounted CPK archives. Keys are Entry::path() strings, matched exactly
// (case-sensitive, '/' separators).
// Duplicate rule (fidelity: guess): when two archives hold the same path, the archive mounted LAST
// wins. mount_dir mounts in sorted filename order. Whether the game really resolves duplicates
// this way is not verified.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "formats/cpk/cpk.h"

namespace pes::vfs {

class Vfs {
 public:
  // Opens every *.cpk directly inside dir (not recursive), sorted by filename; TOCs only.
  // Archives that fail to parse are skipped and listed in failed(). Returns archives mounted.
  size_t mount_dir(const std::string& dir);
  // Mounts the game's data as the game sees it: data_dir (the Data folder), then the update pack
  // folder data_dir/../download on top, so update files win (boot regulation count 214, FINDINGS
  // 2026-11-03). shortcut: mounts every *.cpk in download/ instead of parsing DpFileList.bin (it
  // lists only dt80_100E_x64.cpk in the pinned install); parse it if a pack ever ships unlisted cpks.
  // shortcut: mounts only the Data folder's archives; LiveCPK / sider folder overrides need another mount source (docs/ml-constructor-plan-2026-11-20.md section 12).
  size_t mount_game(const std::string& data_dir);
  // Mounts one already-open archive; later mounts override earlier ones on equal paths.
  void mount(std::string label, cpk::Archive archive);

  bool exists(const std::string& path) const { return index_.count(path) != 0; }
  // Throws cpk::Error if the path is not mounted or the entry is bad.
  // Not thread-safe: archives share one stream each (see cpk::Archive::extract).
  std::vector<uint8_t> read(const std::string& path) const;
  // Label of the archive that serves path, or "" if absent.
  std::string source(const std::string& path) const;

  std::vector<std::string> paths(const std::string& prefix) const;  // every mounted path that begins so, sorted
  const std::vector<std::string>& archives() const { return labels_; }  // their labels, in the order of mounting

  size_t archive_count() const { return archives_.size(); }
  size_t file_count() const { return index_.size(); }
  size_t duplicate_count() const { return duplicates_; }  // entries that replaced an earlier path
  const std::vector<std::string>& failed() const { return failed_; }

 private:
  struct Slot { uint32_t archive, entry; };
  std::vector<std::string> labels_;
  std::vector<std::unique_ptr<cpk::Archive>> archives_;
  std::unordered_map<std::string, Slot> index_;
  size_t duplicates_ = 0;
  std::vector<std::string> failed_;
};

}  // namespace pes::vfs
