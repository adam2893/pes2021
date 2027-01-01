// What the program itself remembers of its user, whatever the career: the original's system data. A small text beside the careers.
#pragma once
#include <string>

#include "menu/match_settings.h"
#include "menu/system_settings.h"
#include "storage/storage.h"

namespace pes::platform {

struct Profile {
  std::string language;   // folder of the chosen language of the texts; empty: none chosen yet
  // What the game plan shows a user once, whatever the career (0x1408EA710): the question about the simple settings, an explanation before the first team
  // sheet and one before the first advanced instructions, and the mark "New" at one of these.
  enum PlanOnce : unsigned { ask_simple = 1, explain_team_sheet = 2, explain_advanced = 4, mark_new = 8 };
  unsigned plan_seen = 0;
  menu::SystemSettings settings;
  menu::MatchMemory matches;   // outside the careers
};
Profile read_profile(storage::Storage& files);   // what is missing or cannot be read stays as it is at first
void write_profile(storage::Storage& files, const Profile& p);

}  // namespace pes::platform
