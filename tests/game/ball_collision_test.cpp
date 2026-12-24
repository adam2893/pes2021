// The contacts found for 300 recorded movements of the ball at goal, boards and stands, against those the original found.
// Usage: ball_collision_test [-v]. Reads $PES_PRIVATE/me/collision (game files and recordings, not in this repo); 77 without it.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>

#include "formats/geom/geom.h"
#include "match/ball_collision.h"

using namespace pes::match;

namespace {
Solid load(const std::string& file, ContactKind kind) {
  std::ifstream in(file, std::ios::binary);
  const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
  return make_solid(kind, pes::geom::parse(bytes));
}
float apart(const Vec3& a, const Vec3& b) { return pes::math::length(a - b); }
// 0.1 mm: the recording's ball turns, which moves the last bits.
bool same(const Contact& a, const Contact& b) {
  return a.kind == b.kind && apart(a.place, b.place) < 0.0001f && apart(a.normal, b.normal) < 0.0001f && std::fabs(a.gap - b.gap) < 0.0001f;
}
void print(const char* who, const Contact& c) {
  std::printf("   %s %2d place %.4f %.4f %.4f normal %.4f %.4f %.4f gap %.4f\n", who, int(c.kind), c.place.x, c.place.y, c.place.z,
              c.normal.x, c.normal.y, c.normal.z, c.gap);
}
}  // namespace

int main(int argc, char** argv) {
  const char* root = std::getenv("PES_PRIVATE");
  const std::string dir = std::string(root ? root : "private-reference") + "/me/collision/";
  std::ifstream moves(dir + "hops/moves.txt");
  if (!moves) {
    std::printf("SKIP: no recorded movements in %s\n", dir.c_str());
    return 77;
  }
  const bool verbose = argc > 1 && !std::strcmp(argv[1], "-v");
  const std::vector<Solid> solids{load(dir + "goal_l.geom", ContactKind::Goal), load(dir + "goal_r.geom", ContactKind::Goal),
                                        load(dir + "bill_lg_belgium.geom", ContactKind::Boards),
                                        load(dir + "stand_st042.geom", ContactKind::Surroundings)};
  struct Count { int movements = 0, equal = 0, faces = 0; float farthest = 0; } all;
  std::map<std::string, Count> places;
  std::string word, name;
  while (moves >> word >> name) {
    Vec3 from, to;
    size_t n = 0;
    moves >> from.x >> from.y >> from.z >> to.x >> to.y >> to.z >> n;
    std::vector<Contact> theirs(n);
    for (Contact& c : theirs) {
      int kind = 0;
      moves >> word >> kind >> c.place.x >> c.place.y >> c.place.z >> c.normal.x >> c.normal.y >> c.normal.z >> c.gap;
      c.kind = ContactKind(kind);
      c.gap = std::fabs(c.gap);  // recorded in the physics library; the game's own record has no sign
    }
    const std::vector<Contact> found = find_contacts(from, to, solids);
    const bool whole = std::ranges::equal(theirs, found, same);
    const bool faces = std::ranges::equal(theirs, found, [](const Contact& a, const Contact& b) { return a.kind == b.kind && apart(a.normal, b.normal) < 0.0001f; });
    for (Count* c : {&all, &places[name.substr(0, name.find(':'))]}) {
      ++c->movements, c->equal += whole, c->faces += faces;
      if (faces)
        for (size_t i = 0; i < n; ++i) c->farthest = std::max(c->farthest, apart(theirs[i].place, found[i].place));
    }
    if (verbose && !whole) {
      std::printf("%s from %.4f %.4f %.4f to %.4f %.4f %.4f\n", name.c_str(), from.x, from.y, from.z, to.x, to.y, to.z);
      for (const Contact& c : theirs) print("game", c);
      for (const Contact& c : found) print("ours", c);
    }
  }
  places["all"] = all;
  for (const auto& [place, c] : places)
    std::printf("%-9s %3d movements, %3d with the game's contacts to 0.1 mm, %3d with the same faces in the same order (places up to %.0f mm apart)\n", place.c_str(),
                c.movements, c.equal, c.faces, 1000 * c.farthest);
  // The rest differs by rounding, see docs/me/slice-a.md "Search for obstacles". These numbers may only grow.
  return all.movements == 300 && all.equal >= 272 && all.faces >= 297 ? 0 : 1;
}
