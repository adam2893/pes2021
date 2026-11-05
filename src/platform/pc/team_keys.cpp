#include "pc/team_keys.h"

#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "formats/pesdb/pesdb.h"
#include "pc/exe_tables.h"

namespace pes::platform {

std::map<uint32_t, uint8_t> compute_team_keys(const pes::vfs::Vfs& vfs, const std::string& exe, size_t* over_cap) {
  const auto tables = read_rating_tables(exe);
  if (!tables.complete()) throw std::runtime_error("rating tables unreadable from " + exe);
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  const auto players = pesdb::parse_players(pb.data(), pb.size());
  const auto rows = pesdb::parse_assignments(ab.data(), ab.size());
  std::unordered_map<uint32_t, uint8_t> rating;
  for (const auto& p : players)
    rating[p.id] = uint8_t(pes::team::player_rating(pesdb::player_getters(p), tables));  // truncated to a byte as the exe does
  std::map<uint32_t, std::vector<uint8_t>> roster;
  for (const auto& r : rows) {
    const auto it = rating.find(r.player_id);
    roster[r.team_id].push_back(it == rating.end() ? 0 : it->second);  // unknown player: counted, rated 0
  }
  std::map<uint32_t, uint8_t> keys;
  size_t over = 0;
  for (auto& [id, v] : roster) {
    over += v.size() > 40;
    keys[id] = uint8_t(pes::team::team_rating(v));
  }
  if (over_cap) *over_cap = over;
  return keys;
}

}  // namespace pes::platform
