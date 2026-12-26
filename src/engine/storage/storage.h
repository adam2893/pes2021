// Where the program keeps its own files (saves). Game code sees this interface only; each platform supplies the folder and the calls
// (src/platform/file_storage.h for POSIX systems). Never the game installation: that is read through vfs::Vfs.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pes::storage {

// Names are plain file names (no folders). Every call throws std::runtime_error when the platform fails; the message says what failed.
class Storage {
 public:
  virtual ~Storage() = default;
  virtual std::vector<std::string> names() = 0;  // sorted
  virtual std::optional<std::vector<uint8_t>> read(const std::string& name) = 0;  // none when there is no such file
  // The whole file or nothing: when the call throws or the program is stopped inside it, the file still has its old content (or is still
  // absent). When it returns, the content has been handed to the disk.
  virtual void write(const std::string& name, const std::vector<uint8_t>& bytes) = 0;
  virtual void remove(const std::string& name) = 0;  // no such file: nothing happens
};

}  // namespace pes::storage
