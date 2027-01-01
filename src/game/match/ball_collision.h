// Finding what the ball runs into between two frames: the faces of goals, boards and stands, and the bodies of the players.
// Written after the game's physics library (order of the faces 0x141644BA0, groups 0x1418B4DF0, time of contact 0x1418BEE90, search on one face
// 0x1418C9E60, touch 0x1418C2C10; of two bodies that both move 0x1418BE0D0, support 0x1418C86F0, touch 0x1418B7940).
// fidelity: behavioural. The rules are the original's; its ball turns while it is searched for, which changes the last bits and now and then the
// moment of contact. docs/me/slice-a.md, "Search for obstacles", has the share of movements with equal contacts.
// Not here: the corner flags and other moving bodies.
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

// A part of a player's body, a rod with round ends. It moves and turns while the ball flies.
struct BodyPart {
  struct Place {
    Vec3 middle;
    Quaternion turned;  // its length lies along y
  };
  ContactKind kind = ContactKind::Body;
  uint8_t part = 0;   // Contact::part
  uint8_t state = 0;  // Contact::state; 2, 3, 7 and 8 let the ball through (group filter of the physics, 0x141AEBC50)
  int16_t player = kNoPlayer;
  float radius = 0, half = 0;  // metres; half its length without the ends
  Place before, now;
};

// At most one contact of each part, the last part first. `rate`: frames of the match per second.
std::vector<Contact> find_body_contacts(const Vec3& from, const Vec3& to, std::span<const BodyPart> parts, float rate);

// The ball flies straight from one place to the other. Contacts come in the order of the solids.
std::vector<Contact> find_contacts(const Vec3& from, const Vec3& to, std::span<const Solid> solids);

}  // namespace pes::match
