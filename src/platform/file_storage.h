// storage::Storage over one folder. macOS and Windows are built and tested; Linux, Android and iOS have the calls of macOS, untested.
//
// write: the bytes go to "<name>.tmp", are flushed to the disk and the file is renamed over <name>, then the folder is flushed. The rename
// is atomic, so a crash of the program leaves the old or the new file. A power cut is covered as far as the disk honours the flush
// (F_FULLFSYNC on Apple systems, FlushFileBuffers and a rename written through on Windows, fsync elsewhere). One program at a time per folder: two writers of the same name share the ".tmp" file.
#pragma once
#include <string>

#include "storage/storage.h"

namespace pes::platform {

class FileStorage final : public storage::Storage {
 public:
  explicit FileStorage(std::string folder);  // created when absent; throws when that fails
  std::vector<std::string> names() override;  // regular files, without ".tmp" leftovers of an interrupted write
  std::optional<std::vector<uint8_t>> read(const std::string& name) override;
  void write(const std::string& name, const std::vector<uint8_t>& bytes) override;
  void remove(const std::string& name) override;

 private:
  std::string path(const std::string& name) const;  // throws on anything but a plain file name
  std::string folder_;
};

}  // namespace pes::platform
