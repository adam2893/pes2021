#include "vfs/vfs.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace pes::vfs {
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> whole_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) throw cpk::Error("vfs: cannot open " + path.string());
  std::vector<uint8_t> out(size_t(in.tellg()));
  in.seekg(0);
  if (!in.read(reinterpret_cast<char*>(out.data()), std::streamsize(out.size()))) throw cpk::Error("vfs: cannot read " + path.string());
  return out;
}

}  // namespace

std::string folded(std::string path) {
  for (char& c : path) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  return path;
}

// Header of four words, the second of which is the number of rows; then rows of 48 bytes that begin with the name in 36 bytes.
std::vector<std::string> parse_download_list(const std::vector<uint8_t>& b) {
  constexpr size_t kHeader = 16, kRow = 48, kName = 36, kRows = 64;
  if (b.size() < kHeader + kRow) return {};
  const uint32_t count = uint32_t(b[4]) | uint32_t(b[5]) << 8 | uint32_t(b[6]) << 16 | uint32_t(b[7]) << 24;
  if (count > kRows || b.size() < kHeader + count * kRow) return {};
  std::vector<std::string> out;
  for (size_t i = 0; i < count; ++i) {
    const char* name = reinterpret_cast<const char*>(&b[kHeader + i * kRow]);
    std::string s(name, std::find(name, name + kName, '\0'));
    if (s.empty() || s.find_first_of("/\\") != std::string::npos) return {};
    out.push_back(std::move(s));
  }
  return out;
}

void Vfs::add(std::string label, Source source) {
  const uint32_t si = uint32_t(sources_.size());
  sources_.reserve(sources_.size() + 1);  // reserve first so the two pushes below cannot throw apart
  labels_.reserve(labels_.size() + 1);
  sources_.push_back(std::move(source));
  labels_.push_back(std::move(label));
  const Source& s = sources_.back();
  index_.reserve(index_.size() + s.size());
  for (uint32_t i = 0; i < s.size(); ++i) {
    std::string path = s.path(i);
    if (mods_) path = spelling_.try_emplace(folded(path), path).first->second;
    const auto [it, fresh] = index_.try_emplace(path, Slot{si, i});
    if (fresh) continue;
    if (mods_ && it->second.source < first_mod_) game_.try_emplace(path, it->second);
    it->second = Slot{si, i};
    ++duplicates_;
  }
}

void Vfs::mount(std::string label, cpk::Archive archive) {
  add(std::move(label), {std::make_unique<cpk::Archive>(std::move(archive)), {}, {}});
}

void Vfs::mount_files(std::string label, std::string folder, std::vector<std::string> files) {
  add(std::move(label), {nullptr, std::move(folder), std::move(files)});
}

void Vfs::begin_mods() {
  if (mods_) return;
  mods_ = true;
  first_mod_ = uint32_t(sources_.size());
  spelling_.reserve(index_.size());
  for (const auto& [path, _] : index_) spelling_.emplace(folded(path), path);
}

bool Vfs::mount_file(const std::string& path) {
  const std::string name = fs::path(path).filename().string();
  try {
    mount(name, cpk::Archive::open(path));
    return true;
  } catch (const std::exception& e) {
    failed_.push_back(name + ": " + e.what());
    return false;
  }
}

size_t Vfs::mount_dir(const std::string& dir) {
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
  for (const auto& f : files) n += mount_file(f.string());
  return n;
}

size_t Vfs::mount_download(const std::string& dir) {
  std::vector<std::string> listed;
  std::error_code ec;
  const fs::path list = fs::path(dir) / "DpFileList.bin";
  if (fs::is_regular_file(list, ec)) try { listed = parse_download_list(whole_file(list)); } catch (const std::exception& e) { failed_.push_back(e.what()); }
  if (listed.empty()) return mount_dir(dir);
  size_t n = 0;
  for (const std::string& name : listed)
    if (fs::is_regular_file(fs::path(dir) / name, ec)) n += mount_file((fs::path(dir) / name).string());   // the original leaves out what is not there
  return n;
}

size_t Vfs::mount_game(const std::string& data_dir) {
  const size_t n = mount_dir(data_dir);
  const std::string dl = (fs::path(data_dir) / ".." / "download").lexically_normal().string();
  std::error_code ec;
  return fs::is_directory(dl, ec) ? n + mount_download(dl) : n;
}

const Vfs::Slot* Vfs::find(const std::string& path) const {
  auto it = index_.find(path);
  if (it == index_.end() && mods_)
    if (const auto s = spelling_.find(folded(path)); s != spelling_.end()) it = index_.find(s->second);
  return it == index_.end() ? nullptr : &it->second;
}

std::vector<uint8_t> Vfs::read(const Slot& slot) const {
  const Source& s = sources_[slot.source];
  return s.archive ? s.archive->extract(s.archive->entries()[slot.entry]) : whole_file(fs::path(s.folder) / s.files[slot.entry]);
}

std::vector<uint8_t> Vfs::read(const std::string& path) const {
  const Slot* slot = find(path);
  if (!slot) throw cpk::Error("vfs: no such path: " + path);
  return read(*slot);
}

std::vector<uint8_t> Vfs::read_game(const std::string& path) const {
  const Slot* slot = find(path);
  if (slot && mods_ && slot->source >= first_mod_) {
    const auto it = game_.find(spelling_.at(folded(path)));
    slot = it == game_.end() ? nullptr : &it->second;
  }
  if (!slot) throw cpk::Error("vfs: no such path in the game: " + path);
  return read(*slot);
}

uint64_t Vfs::size(const std::string& path) const {
  const Slot* slot = find(path);
  if (!slot) throw cpk::Error("vfs: no such path: " + path);
  const Source& s = sources_[slot->source];
  if (s.archive) return s.archive->entries()[slot->entry].extracted_size;
  std::error_code bad;
  const auto n = fs::file_size(fs::path(s.folder) / s.files[slot->entry], bad);
  if (bad) throw cpk::Error("vfs: cannot be read: " + path);
  return n;
}

std::vector<uint8_t> Vfs::read_part(const std::string& path, uint64_t from, uint64_t size) const {
  const Slot* slot = find(path);
  if (!slot) throw cpk::Error("vfs: no such path: " + path);
  const Source& s = sources_[slot->source];
  if (s.archive) return s.archive->extract(s.archive->entries()[slot->entry], from, size);
  if (const uint64_t all = this->size(path); from > all || size > all - from) throw cpk::Error("vfs: a part past the end of " + path);
  std::ifstream in(fs::path(s.folder) / s.files[slot->entry], std::ios::binary);
  std::vector<uint8_t> out(size_t(size), 0);
  in.seekg(std::streamoff(from));
  if (!in.read(reinterpret_cast<char*>(out.data()), std::streamsize(size))) throw cpk::Error("vfs: cannot be read: " + path);
  return out;
}

std::string Vfs::source(const std::string& path) const {
  const Slot* slot = find(path);
  return slot ? labels_[slot->source] : std::string();
}

bool Vfs::from_mod(const std::string& path) const {
  const Slot* slot = find(path);
  return slot && mods_ && slot->source >= first_mod_;
}

std::vector<std::string> Vfs::paths(const std::string& prefix) const {
  std::vector<std::string> out;
  for (const auto& [path, _] : index_) if (path.compare(0, prefix.size(), prefix) == 0) out.push_back(path);
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<std::string> Vfs::contents(size_t source) const {
  const Source& s = sources_.at(source);
  std::vector<std::string> out;
  for (size_t i = 0; i < s.size(); ++i) {
    std::string path = s.path(i);
    if (mods_) if (const auto it = spelling_.find(folded(path)); it != spelling_.end()) path = it->second;
    out.push_back(std::move(path));
  }
  return out;
}

}  // namespace pes::vfs
