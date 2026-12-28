// How his feet are led to places on the pitch while a clip plays: the standing foot to its place beside the ball, and the foot that meets the ball to the ball.
// Between a clip and the pitch this is what hides that no clip fits exactly.
// Source: PES2021.exe 1.01.00, 0x1406FD740 (the standing foot), 0x1406FB580, 0x1406FB8A0, 0x1406FA880 and 0x1406FF2E0 (the foot at the ball), 0x140A94C30 (the path), and
// HumanLegIk: 0x141B25030, 0x141B25090, 0x141B20860 (fades), 0x141B27F20 (the leg, anim::lead_foot).
// fidelity: behavioural; docs/me/slice-c.md, "Feet that are led". Not included: hands led to the ball, the planting of feet that stand on their own while clips
// change or he glides (0x1406F19F0; up to 17 cm for a quarter of a second in recorded scenes) and what set pieces leave out.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

#include "formats/anim/leg.h"
#include "match/pitch_math.h"

namespace pes::match {
struct BodyOrder;
struct Performer;
struct PlayerBody;
struct PlayerMovement;

// What a movement asks for in a frame; carried out in this order.
struct FeetOrder {
  // A clip begins that brings him to the ball: its standing foot has a place there.
  struct Stand {
    float facing = 0;    // his front at the touch, planned
    // How his front is foretold for the moment in which the foot comes down.
    enum class Turn : int32_t { with_spin, with_spin_and_clip, with_clip_and_rest } turn = Turn::with_spin;
  };
  std::optional<Stand> stands;
  bool lets_go = false;  // of the foot at the ball
  struct Meeting {
    Vec3 ball;           // where it will be at the touch
    float facing = 0;    // his front then. A dribble gives the way of the step instead, without the clip's own turn (kept as it is)
    int32_t touch = 0;   // of the clip
    bool takes_spot = false;  // the foot is led by its point for this touch from now on, also while an older lead still shows
  };
  std::optional<Meeting> meets;
  struct Start {
    bool swings = false;           // on an arc around the hip
    int32_t spot = 10;             // of the foot: one of a table, 10 the clip's own
    std::optional<float> at;       // seconds of the clip, when it does not start now
  };
  std::optional<Start> starts;     // unless his foot is on its way already
  std::optional<Vec3> ball_moves;  // the ball will be here after all: the goal follows, slowly
};

// A leg while its foot is led.
struct FootLead {
  enum class State : int32_t { off, coming, on, going };
  State state = State::off;
  float age = 0, length = 0;  // frames, while it comes or goes
  float weight = 1.0f;        // how much of the lead shows, beside that
  Vec3 target;                // on the pitch
  Vec3 spot;                  // the point of the foot that is led there (anim::lead_foot)
  // Seen from his place and facing after the last frame.
  Vec3 clip_ankle;            // as the clips alone have it
  Vec3 hip, toes;             // hip: where the leg begins; toes: the ball of the foot
  Vec3 strikes;               // halfway from the ankle to the point that meets the ball in the clip's first touch
  float sole = 0;             // height of the lower of two points under the foot

  bool leads() const { return state == State::coming || state == State::on; }
};

struct FootLeads {
  std::array<FootLead, 2> legs;     // left, right
  struct Standing {
    int32_t waits = 0;              // FeetOrder::Stand came, and this frame decides about it
    FeetOrder::Stand order;
    int32_t led = 0, hurries = 0;
    float step = 0, done = 0;       // shares of the way
    float dip = 0;                  // how far the sole was under the ground, never above 0
    std::array<Vec3, 3> way;
  } standing;
  struct AtBall {
    int32_t leg = -1, touch = 0, swings = 0, spot = 10;
    Vec3 next_goal, next_after;     // for the next start
    Vec3 from, middle, goal, after;
    float begins = 0;               // seconds of the clip
    float weight = 0;               // then
  } at_ball;
};
static_assert(std::is_trivially_copyable_v<FootLeads>);
static_assert(sizeof(FootLead) == sizeof(int32_t) + 4 * sizeof(float) + 6 * sizeof(Vec3));
static_assert(sizeof(FootLeads::Standing) == 3 * sizeof(int32_t) + sizeof(FeetOrder::Stand) + 3 * sizeof(float) + 3 * sizeof(Vec3));
static_assert(sizeof(FootLeads) == 2 * sizeof(FootLead) + sizeof(FootLeads::Standing) + 4 * sizeof(int32_t) + 6 * sizeof(Vec3) + 2 * sizeof(float));

// Before the clips play: where his feet are to go in this frame. `motion` is where he still stands, but with the clip of this frame.
void lead_feet(PlayerBody& body, const PlayerMovement& motion, const BodyOrder& asked, const Performer& performer);
void let_go(FootLeads& feet, float rate);  // of the ball, as every action does that ends; 0x1406FA7C0
// Bends his legs so far as the leads show; `place` is his while he is posed.
void show_leads(FootLeads& feet, anim::Pose& pose, const PlayerMovement& motion, const Vec3& place, const Performer& performer);

}  // namespace pes::match
