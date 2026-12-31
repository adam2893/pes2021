#include "profile.h"

#include <sstream>

namespace pes::platform {
namespace {
constexpr const char* kFile = "profile";
}

Profile read_profile(storage::Storage& files) {
  Profile p;
  const auto bytes = files.read(kFile);
  if (!bytes) return p;
  std::istringstream in(std::string(bytes->begin(), bytes->end()));
  for (std::string line; std::getline(in, line);)
    if (line.rfind("language=", 0) == 0) p.language = line.substr(9);
  return p;
}

void write_profile(storage::Storage& files, const Profile& p) {
  const std::string text = "language=" + p.language + "\n";
  files.write(kFile, {text.begin(), text.end()});
}

}  // namespace pes::platform
