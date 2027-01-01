// What the user is told about their mods (engine/vfs/mods.h): short in the terminal, whole in mods-report.txt in the folder of the mods.
#pragma once
#include <string>

#include "vfs/mods.h"

namespace pes::platform {

void tell_mods(const vfs::ModSet& set, const std::string& folder);                  // nothing without mods
void tell_of_mod_file(const std::string& sentence, const std::string& folder);      // about one file, when it is first needed

// --check-mods: the report, and every layout, picture, font, text file and the names of the database that come from a mod are read once. No window, no
// career. The program's exit code: 0, 1 when something cannot be used.
int check_mods(const std::string& data_dir, const std::string& mods_dir, const std::string& language);

}  // namespace pes::platform
