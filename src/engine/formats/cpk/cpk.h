// CPK archive reader (TOC only). Format note: docs/formats/cpk.md
#pragma once
#include <cstdint>
#include <istream>
#include <memory>
#include <string>
#include <vector>

#include "formats/cpk/error.h"

namespace pes::cpk {

struct Entry {
  std::string dir, name;
  uint64_t offset = 0;          // absolute file offset of the stored bytes
  uint64_t stored_size = 0;
  uint64_t extracted_size = 0;
  int64_t id = -1;              // -1: archive has no ID column
  std::string path() const;     // dir and name joined with '/', '\' turned into '/'
};

class Archive {
 public:
  static Archive open(const std::string& path);                  // throws Error
  static Archive from_stream(std::unique_ptr<std::istream> in);  // throws Error
  // An archive that is an entry of this one, as the stadiums are. Read where it lies when it is stored as it is, else from memory. Throws Error.
  Archive inside(const Entry& e) const;

  const std::vector<Entry>& entries() const { return entries_; }
  uint64_t file_size() const { return size_; }
  // Reads only this entry's bytes; decompresses CRILAYLA when stored != extracted.
  // Not thread-safe: all reads share one stream (seek + read). Serialise calls externally.
  std::vector<uint8_t> extract(const Entry& e) const;

 private:
  static Archive open(const std::string& path, uint64_t base, uint64_t size);
  void read_contents();

  std::unique_ptr<std::istream> in_;
  std::string path_;        // of the file on the disk; empty for a stream
  uint64_t base_ = 0;       // where the archive begins in it
  uint64_t size_ = 0;
  std::vector<Entry> entries_;
};

}  // namespace pes::cpk
