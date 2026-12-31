// What the program itself remembers of its user, whatever the career: the original's system data. A small text beside the careers.
#pragma once
#include <string>

#include "storage/storage.h"

namespace pes::platform {

struct Profile {
  std::string language;   // folder of the chosen language of the texts; empty: none chosen yet
};
Profile read_profile(storage::Storage& files);   // what is missing or cannot be read stays as it is at first
void write_profile(storage::Storage& files, const Profile& p);

}  // namespace pes::platform
