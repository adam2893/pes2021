#include "file_storage.h"

#ifdef _WIN32
#error "file_storage: no Windows version yet (FlushFileBuffers and MoveFileExW with MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)"
#endif

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <utility>

namespace pes::platform {
namespace {

constexpr const char* kTemporary = ".tmp";

[[noreturn]] void fail(const std::string& what, const std::string& path) {
  throw std::runtime_error(what + " " + path + ": " + std::strerror(errno));
}

struct File {
  int fd;
  ~File() { if (fd >= 0) ::close(fd); }
};

bool flush(int fd) {
#ifdef F_FULLFSYNC
  if (::fcntl(fd, F_FULLFSYNC) == 0) return true;  // some file systems (network folders) do not know it
#endif
  return ::fsync(fd) == 0;
}

bool ends_with(const std::string& s, const std::string& end) { return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0; }

}  // namespace

FileStorage::FileStorage(std::string folder) : folder_(std::move(folder)) { std::filesystem::create_directories(folder_); }

std::string FileStorage::path(const std::string& name) const {
  if (name.empty() || name[0] == '.' || name.find_first_of("/\\") != std::string::npos || ends_with(name, kTemporary))
    throw std::runtime_error("not a file name of the save folder: " + name);
  return folder_ + "/" + name;
}

std::vector<std::string> FileStorage::names() {
  std::vector<std::string> v;
  for (const auto& e : std::filesystem::directory_iterator(folder_))
    if (std::string n = e.path().filename().string(); e.is_regular_file() && n[0] != '.' && !ends_with(n, kTemporary)) v.push_back(std::move(n));
  std::sort(v.begin(), v.end());
  return v;
}

std::optional<std::vector<uint8_t>> FileStorage::read(const std::string& name) {
  const std::string p = path(name);
  const File f{::open(p.c_str(), O_RDONLY | O_CLOEXEC)};
  if (f.fd < 0) {
    if (errno == ENOENT) return std::nullopt;
    fail("cannot open", p);
  }
  std::vector<uint8_t> bytes;
  for (size_t have = 0;;) {
    bytes.resize(have + (size_t(1) << 20));
    const ssize_t n = ::read(f.fd, bytes.data() + have, bytes.size() - have);
    if (n < 0 && errno != EINTR) fail("cannot read", p);
    if (n > 0) have += size_t(n);
    if (n == 0) { bytes.resize(have); return bytes; }
  }
}

void FileStorage::write(const std::string& name, const std::vector<uint8_t>& bytes) {
  const std::string p = path(name), t = p + kTemporary;
  const auto give_up = [&](const char* what) {
    const int e = errno;
    ::unlink(t.c_str());
    errno = e;
    fail(what, p);
  };
  {
    const File f{::open(t.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644)};
    if (f.fd < 0) fail("cannot create", t);
    for (size_t done = 0; done < bytes.size();) {
      const ssize_t n = ::write(f.fd, bytes.data() + done, bytes.size() - done);
      if (n < 0 && errno != EINTR) give_up("cannot write");
      if (n > 0) done += size_t(n);
    }
    if (!flush(f.fd)) give_up("cannot flush");
  }
  if (::rename(t.c_str(), p.c_str()) != 0) give_up("cannot replace");
  // The new file is in place. The flush of the folder makes the rename itself last through a power cut; not every file system offers it.
  if (const File d{::open(folder_.c_str(), O_RDONLY | O_CLOEXEC)}; d.fd >= 0) flush(d.fd);
}

void FileStorage::remove(const std::string& name) {
  const std::string p = path(name);
  if (::unlink(p.c_str()) != 0 && errno != ENOENT) fail("cannot remove", p);
}

}  // namespace pes::platform
