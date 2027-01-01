// Two players run into each other: how deep their trunks overlap, who gives way, and how far.
// Source: PES2021.exe 1.01.00, 0x1408C31C0 (push), 0x140A6D670 (share); the shape of the trunk from the table that 0x1408C4740 uses. The original lets a general
// physics engine find the overlap; here it is worked out from the two shapes.
// fidelity: exact for share and push; the overlap within 0.1 mm of the original's in the scene that was compared (docs/me/slice-c.md).
#pragma once

#include <optional>
#include <span>

#include "formats/anim/clip.h"
#include "match/pitch_math.h"

namespace pes::match {

inline constexpr float kTrunkRadius = 0.405f, kTrunkLength = 0.6f;  // metres

struct Trunk {
  Vec3 middle;
  anim::Rotation turned;  // its long way is y
};
// belly: the joint seen from the root, of a body of normal size.
Trunk trunk_at(const anim::Joint& belly, float size, const Vec3& place, float facing);
// Something round about a straight line: a trunk, a shin or a foot.
struct Rod {
  Vec3 from, to;
  float radius = 0;  // metres
};
Rod rod(const Trunk& trunk);
struct Overlap {
  float depth = 0;  // metres
  Vec3 away;        // from the other one, length 1
  Vec3 place;       // in the middle between the two lines
};
std::optional<Overlap> overlap(const Rod& own, const Rod& other);

// How he stands in a contact. The numbers are the original's. immovable: scenes, set pieces, a goalkeeper with the ball in his hands (probable). official: referee and linesmen.
enum class Footing : int32_t { usual = 0, immovable = 1, keeper_in_goal = 2, official = 3, plays_ball = 4, tackles = 5, in_the_air = 6 };

// What of a player's action decides how he stands and how much room he takes. 0x1406F6CE0
struct ContactStance {
  int32_t action = 2, frame = 0;       // his action and the frame of its clip
  int32_t last_touch = -1;             // frame of the clip's last touch of the ball; -1: none
  int32_t jumps_from = -1, lands = -1; // frames of the clip's jump; -1: none
  int32_t since_tackle = 255;          // PlayerAction::since_tackle
  int32_t since_ball_touched = 0;      // frames since anybody touched the ball
  int32_t work = 0;                    // PlayerPace::work
  int32_t play = 1;                    // PitchSituation::play
  bool touched_last = false;           // he was the last to touch the ball
  bool only_feint = false;             // of a kick (kind 15 of what was asked)
  bool owns_ball = false, in_the_air = false, keeper = false;
  bool behind_own_line = false;        // his own goal line, less than half the goal area's width from the middle
  bool scripted = false;               // led by a scene (the marks 0x60 of the action object, probable)
  bool wrestles = false;               // action 20, or 21 with one of its kinds 5 to 10
  bool wrestled_with = false;          // somebody in such an action pushed him in the frame before
  bool stands_tackle = false;          // action 13 of Tackle::kind 2, with the shoulder
  bool takes_room = false;             // an arm of his reaches for an opponent
  bool finer_body = false;             // wholly, in the frame before (MatchState::finer_body)
  bool guards = false;                 // runs beside or in front of an opponent, facing him
};
Footing footing_of(const ContactStance& s, float rate);  // of a player, not of an official
// How much room he takes now, metres: gives way at once, comes back by 0.48 m a second.
float room_of(const ContactStance& s, float before, float rate);

struct BodyInContact {
  Footing footing = Footing::usual;
  int32_t team = 0;
  int32_t strength = 0;       // Physical Contact, as it is now
  int32_t frame = 0;          // of his movement
  bool in_touch = false;      // (action state +60; name from its use, a guess)
  bool off_balance = false;   // dives, staggers or falls
  bool dodges = false;        // action 21 while he does not own the ball
  bool gives_no_way = false;  // a flag of the action that only one kick-off action has
  bool at_ball = false;       // owns the ball, or is the one of his team who goes for it
  bool owns_ball = false;
  float radius = 0.25f;       // how much room he takes at present; the rest of an opponent's trunk may overlap with it
  Vec3 step;                  // metres in this frame
  Vec3 expected;              // MovingPlayer::expected_step
  Vec3 shifted;               // by others, in the frame before
};
// The part of the push that `own` takes, 0 to 1.
float share_of_push(const BodyInContact& own, const BodyInContact& other, float rate);

struct TrunkContact {
  BodyInContact other;
  Overlap with;
  int32_t player = 0;  // his number
};
// Where this contact pushes him: from the other one, turned aside if one of the two has the ball or play has just begun. `early` as below.
Vec3 way_of_push(const BodyInContact& own, const TrunkContact& contact, bool early);
// How far all contacts of this frame together push him. `early`: in the first five seconds of play, or in phase 3 of the match (without a name yet).
std::optional<Vec3> pushed_by(const BodyInContact& own, std::span<const TrunkContact> contacts, bool early, float rate);

// Whoever runs into somebody at 19.4 km/h or more is also set back by a part of the way his pelvis has come in this frame, 10 km/h at most. It shows in his next
// step. 0x1406E3D80
struct RunIntoSomebody {
  int32_t action = 2, frame = 0, touch = 0;  // frame of the touch his action is about; 0: none
  Footing footing = Footing::usual;
  Vec3 pelvis_before, pelvis;                // over the pitch, at the end of the last frame and now
  std::optional<float> share;                // of the push he took in the frame before; none if he met nobody then
  float size = 1.0f;                         // PlayerTraits::size
};
Vec3 set_back(const RunIntoSomebody& own, float rate);

}  // namespace pes::match
