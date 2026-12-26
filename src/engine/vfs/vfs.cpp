#include "vfs/vfs.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace pes::vfs {

void Vfs::mount(std::string label, cpk::Archive archive) {
  const uint32_t ai = uint32_t(archives_.size());
  auto owned = std::make_unique<cpk::Archive>(std::move(archive));
  archives_.reserve(archives_.size() + 1);  // reserve first so the two pushes below cannot throw apart
  labels_.reserve(labels_.size() + 1);
  archives_.push_back(std::move(owned));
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
  std::error_code ec;
  fs::directory_iterator it(dir, ec);
  for (; !ec && it != fs::directory_iterator(); it.increment(ec)) {
    std::error_code sec;
    if (it->is_regular_file(sec) && !sec && it->path().extension() == ".cpk") files.push_back(it->path());
  }
  if (ec) failed_.push_back(dir + ": " + ec.message());
  std::sort(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) { return a.filename() < b.filename(); });
  size_t n = 0;
  for (const auto& f : files) {
    try {
      mount(f.filename().string(), cpk::Archive::open(f.string()));
      ++n;
    } catch (const std::exception& e) {
      failed_.push_back(f.filename().string() + ": " + e.what());
    }
  }
  return n;
}

size_t Vfs::mount_game(const std::string& data_dir) {
  const size_t n = mount_dir(data_dir);
  const std::string dl = (std::filesystem::path(data_dir) / ".." / "download").lexically_normal().string();
  std::error_code ec;
  return std::filesystem::is_directory(dl, ec) ? n + mount_dir(dl) : n;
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

std::vector<std::string> Vfs::paths(const std::string& prefix) const {
  std::vector<std::string> out;
  for (const auto& [path, _] : index_) if (path.compare(0, prefix.size(), prefix) == 0) out.push_back(path);
  std::sort(out.begin(), out.end());
  return out;
}

}  // namespace pes::vfs
