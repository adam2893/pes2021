#include "profile.h"

#include <cstdlib>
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
  for (std::string line; std::getline(in, line);) {
    if (line.rfind("language=", 0) == 0) p.language = line.substr(9);
    else if (line.rfind("plan_seen=", 0) == 0) p.plan_seen = unsigned(std::strtoul(line.c_str() + 10, nullptr, 10));
    else if (!p.settings.read_line(line)) p.matches.read_line(line);
  }
  return p;
}

void write_profile(storage::Storage& files, const Profile& p) {
  const std::string text = "language=" + p.language + "\nplan_seen=" + std::to_string(p.plan_seen) + "\n" + p.settings.lines() + p.matches.lines();
  files.write(kFile, {text.begin(), text.end()});
}

}  // namespace pes::platform
