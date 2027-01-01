// The languages of the PC game's texts: a language can be chosen when the archive with its files is installed.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace pes::platform {

struct TextLanguage {
  const char* folder;   // of its files, "eng"
  uint32_t name;        // number of its name in the game's texts
};
std::vector<TextLanguage> installed_languages(const std::string& data_dir);   // in the order of the original's page

}  // namespace pes::platform
