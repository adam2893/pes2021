#include "vfs/vfs.h"

#include <algorithm>
#include <filesystem>

namespace pes::vfs {

void Vfs::mount(std::string label, cpk::Archive archive) {
  const uint32_t ai = uint32_t(archives_.size());
  archives_.push_back(std::make_unique<cpk::Archive>(std::move(archive)));
  labels_.push_back(std::move(label));
  const auto& es = archives_.back()->entries();
  index_.reserve(index_.size() + es.size());
  for (uint32_t i = 0; i < es.size(); ++i) {
    auto [it, fresh] = index_.try_emplace(es[i].path(), Slot{ai, i});
    if (!fresh) { it->second = Slot{ai, i}; ++duplicates_; }
  }
}

size_t Vfs::mount_dir(const std::string& dir) {
  namespace fs = std::filesystem;
  std::vector<fs::path> files;
  for (const auto& de : fs::directory_iterator(dir))
    if (de.is_regular_file() && de.path().extension() == ".cpk") files.push_back(de.path());
  std::sort(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) { return a.filename() < b.filename(); });
  size_t n = 0;
  for (const auto& f : files) {
    try {
      mount(f.filename().string(), cpk::Archive::open(f.string()));
      ++n;
    } catch (const cpk::Error& e) {
      failed_.push_back(f.filename().string() + ": " + e.what());
    }
  }
  return n;
}

std::vector<uint8_t> Vfs::read(const std::string& path) const {
  auto it = index_.find(path);
  if (it == index_.end()) throw cpk::Error("vfs: no such path: " + path);
  const auto& a = *archives_[it->second.archive];
  return a.extract(a.entries()[it->second.entry]);
}

std::string Vfs::source(const std::string& path) const {
  auto it = index_.find(path);
  return it == index_.end() ? std::string() : labels_[it->second.archive];
}

}  // namespace pes::vfs
