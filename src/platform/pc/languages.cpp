#include "pc/languages.h"

#include <filesystem>
#include <system_error>

namespace pes::platform {
namespace {

// Order 0x142695E80, folders 0x1434FCE70, names 0x142695EE0.
constexpr TextLanguage kLanguages[] = {
    {"jpn", 3407942}, {"eng", 3407936}, {"use", 3408068}, {"fra", 3407937}, {"ger", 3407938}, {"ita", 3407939}, {"spa", 3407940}, {"mex", 3408069},
    {"rus", 3408067}, {"gre", 3408064}, {"swe", 3408065}, {"nld", 3408066}, {"por", 3408054}, {"kor", 3407941}, {"bra", 3408079}, {"tur", 3408078},
    {"chi", 3408007}, {"zha", 3408104}, {"ara", 3408099}, {"ags", 3408101}, {"chl", 3408102}, {"man", 3408106}, {"can", 3408107},
};

}  // namespace

// As 0x14040D6E0: by the name of the archive.
std::vector<TextLanguage> installed_languages(const std::string& data_dir) {
  std::vector<TextLanguage> out;
  std::error_code fault;
  for (const TextLanguage& l : kLanguages)
    if (std::filesystem::exists(std::filesystem::path(data_dir) / ("dt20_" + std::string(l.folder) + "_x64.cpk"), fault)) out.push_back(l);
  return out;
}

}  // namespace pes::platform
