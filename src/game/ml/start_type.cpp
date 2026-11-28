#include "ml/start_type.h"

#include <algorithm>

#include "competition/league_order.h"

namespace pes::ml {

size_t rebuild_user_squad(std::vector<PlayerFile>& files, std::map<uint32_t, std::vector<uint32_t>>& rosters, uint32_t user_club,
                          bool original_lineup) {
  size_t n10 = 0;
  for (const PlayerFile& f : files) n10 += f.state == 10;
  if (!original_lineup) {
    for (PlayerFile& f : files)
      if (f.state == 10) { f.state = 2; f.file_club = 0; }
    return n10;
  }
  std::vector<uint32_t>& squad = rosters[user_club];
  for (PlayerFile& f : files)
    if (std::find(squad.begin(), squad.end(), f.id) != squad.end()) {
      f.state = 1;
      if (f.file_club == user_club) f.file_club = 0;
    }
  squad.clear();
  for (PlayerFile& f : files)
    if (f.state == 10) {
      f.state = 0;
      f.file_club = user_club;
      squad.push_back(f.id);
    }
  return n10;
}

size_t cap_state3_players(std::vector<PlayerFile>& files) {
  std::vector<size_t> l;
  for (size_t i = 0; i < files.size(); ++i)
    if (files[i].state == 3) l.push_back(i);
  if (l.size() <= 40) return 0;
  for (size_t i = 0; i < l.size(); ++i) {
    const int v = files[l[i]].rating;  // read once, as the game's loop does
    for (size_t j = i + 1; j < l.size(); ++j)
      if (v < files[l[j]].rating) std::swap(l[i], l[j]);
  }
  for (size_t k = 40; k < l.size(); ++k) { files[l[k]].state = 2; files[l[k]].file_club = 0; }
  return l.size() - 40;
}

DivisionSwap swap_user_division(std::vector<Regulation>& regs, std::vector<Team>& teams, uint32_t user_handle, int user_league,
                                bool original_lineup, const std::function<uint8_t(uint32_t)>& key) {
  DivisionSwap out;
  Team* user = nullptr;
  for (Team& t : teams) if (t.handle == user_handle) user = &t;
  if (!user) return out;
  auto reg = [&](int id) -> Regulation* {
    for (Regulation& r : regs) if (r.id == id) return &r;
    return nullptr;
  };
  Regulation* league = reg(user_league);
  const bool special_kind = user->kind == 0x45 || user->kind == 0x46 || user->kind == 0x49 || user->kind == 0x4B;
  const bool has_below = league && (league->w304 & 0xC0000000u) == 0x40000000u && league->below != -1;
  // A club of a special kind (0x45, 0x46, 0x49, 0x4B) in ML mode 9, either start type (read 2026-11-28, 0x141262300): the lowest-valued
  // club (Competition_TeamList_CopySortedByValue, the last) of the division below the user league, or of the user league itself when it
  // has none, gives its slot to the user club; the user club takes that club's kind and country (+0x418, 1 when above 0x1FF; the kind
  // byte's bit 7 from the regulation's +0x304 bit 7, not a World field) and the club takes the user's old kind. In the league itself, a
  // slot already holding the user club is the one taken. The club leaves that regulation's list.
  if (special_kind) {
    Regulation* into = has_below ? reg(league->below) : league;
    if (!into || into->teams.empty()) return out;
    std::vector<uint32_t> sorted = into->teams;
    pes::competition::sort_by_key_desc(sorted, key);
    uint32_t p = sorted.back();
    size_t slot = 0;
    bool found = false;
    for (size_t i = 0; i < into->teams.size(); ++i) {
      if (!has_below && (into->teams[i] >> 14) == (user_handle >> 14)) { slot = i; p = into->teams[i]; found = true; break; }
      if (into->teams[i] == p && !found) { slot = i; found = true; if (has_below) break; }
    }
    into->teams[slot] = user_handle;
    Team* moved = nullptr;
    for (Team& t : teams) if (t.handle == p) moved = &t;
    if (!moved || moved == user) return out;
    const int old_kind = user->kind;
    user->kind = moved->kind;
    user->country = moved->country > 0x1FF ? 1 : moved->country;
    moved->kind = old_kind;
    out.swapped = p;
    return out;
  }
  if (!has_below || !original_lineup) return out;
  Regulation* lower = reg(league->below);
  if (!lower || lower->teams.empty()) return out;
  std::vector<uint32_t> sorted = lower->teams;  // Competition_TeamList_CopySortedByValue
  pes::competition::sort_by_key_desc(sorted, key);
  const uint32_t p = sorted.front();
  const auto li = std::find(lower->teams.begin(), lower->teams.end(), p);
  const auto ui = std::find(league->teams.begin(), league->teams.end(), user_handle);
  if (li == lower->teams.end() || ui == league->teams.end()) return out;
  *li = user_handle;
  *ui = p;
  Team* moved = nullptr;
  for (Team& t : teams) if (t.handle == p) moved = &t;
  if (moved) std::swap(user->kind, moved->kind);
  out.swapped = p;
  return out;
}

void reset_user_team_record(Team& user) { user.tier = 0; }

}  // namespace pes::ml
