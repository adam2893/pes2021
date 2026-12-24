// Finding what the ball runs into between two frames: the faces of goals, boards and stands.
// Written after the game's physics library (order of the faces 0x141644BA0, groups 0x1418B4DF0, time of contact 0x1418BEE90, search on one face
// 0x1418C9E60, touch 0x1418C2C10).
// fidelity: behavioural. The rules are the original's; its ball turns while it is searched for, which changes the last bits and now and then the
// moment of contact. docs/me/slice-a.md, "Search for obstacles", has the share of movements with equal contacts.
// Not here: contacts with players, the corner flags and other moving bodies.
#pragma once

#include <array>
#include <span>
#include <vector>

#include "formats/geom/geom.h"
#include "match/ball_contacts.h"

namespace pes::match {

struct Face {
  std::array<Vec3, 4> corners;  // a triangle repeats a corner
  Vec3 normal;                  // the ball is stopped from this side only
};
Face make_face(const std::array<Vec3, 4>& corners);

// Everything that is one body for the physics: a goal, a row of boards, the stands.
struct Solid {
  ContactKind kind = ContactKind::Surroundings;
  std::vector<Face> faces;
};
Solid make_solid(ContactKind kind, std::span<const geom::Mesh> meshes);

// The ball flies straight from one place to the other. Contacts come in the order of the solids.
std::vector<Contact> find_contacts(const Vec3& from, const Vec3& to, std::span<const Solid> solids);

}  // namespace pes::match
