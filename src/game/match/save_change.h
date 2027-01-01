// What a goalkeeper changes in a save while it runs: he aims anew at a ball that comes otherwise than he thought, throws himself at the rebound, goes along with an opponent who has pushed him, or
// pulls out of a high ball when one is about to run into him.
// Source: PES2021.exe 1.01.00, 0x1407682E0 (aims anew), 0x140766190 (a ball he scoops), 0x140766520 (another movement instead), 0x140753180 (pulls out) with 0x140761060, called by
// 0x140755C50 and, the third one, by 0x140757FB0.
// fidelity: exact against the original functions in made-up situations (save_change_check.py).
#pragma once

#include <optional>

#include "match/contact_memory.h"
#include "match/player_move.h"
#include "match/save_start.h"

namespace pes::match {

struct ChangeSituation {
  // Who has the ball, or else the nearest opponent who is about to kick it.
  struct AtBall {
    int32_t player = kNoPlayer;
    int32_t frame = 0, touch = 0;   // match frames that his movement has played, and its touch; 0: it has none
    float body_facing = 0;
    float to_keeper = 0;            // the direction from him to the goalkeeper
  };

  // The nearest opponent in front of him.
  struct Ahead {
    int32_t player = kNoPlayer;
    int32_t frame = 0, touch = 0;   // as of AtBall
  };

  const MoveSituation& around;
  const PlayerMovement& motion;
  const SaveMemory& save;
  const ContactMemory& contact;
  SaveKind kind = SaveKind::catches;
  float seconds = 0, touch = 0;     // of his movement: how far it is, and when it has the ball
  float play_speed = 1.0f;          // that it began with
  float size = 1.0f;                // height / 180 cm
  Vec3 last_step, recent_step;      // the second: the mean of the last ten
  Vec3 pelvis, belly, chest, head;  // on the pitch
  Vec3 pelvis_moved;                // over the pitch in the last frame
  float to_other = 0;               // metres to the one he met last
  AtBall at_ball;
  Ahead ahead;
  int32_t opponent_time = 0;        // frames until an opponent can be at the ball
  int32_t leaves_in = 249;          // frames until the ball runs out of play, as far as he sees it coming
  bool calm = false;                // and he may watch it go
  bool penalty = false;             // the last touch of the ball was one
  bool holds = false;               // the ball is in his hands
  bool leaves_save = false;         // PlayerOrder
};

struct SaveChange {
  std::optional<ClipStart> clip;    // none: his movement goes on
  std::optional<float> clip_speed;
  std::optional<BodyOrder::Spin> spin;
  std::optional<BodyOrder::Glide> glide;
  std::optional<LiftOrder> lift;
  bool ends_spin = false, ends_glide = false, ends_lift = false;
  bool aimed_anew = false, hurries = false, turned_once = false;   // what SaveMemory has to keep of it
  bool saves_again = false;         // the new movement counts as another save
};

int32_t at_ball(const MoveSituation& situation);   // AtBall::player. 0x140752980
int32_t ahead_of(const MoveSituation& situation, float facing);   // Ahead::player
SaveChange aims_anew(const ChangeSituation& situation);
SaveChange scoops_anew(const ChangeSituation& situation);
SaveChange saves_again(const ChangeSituation& situation, bool after_touch, MatchRandom& random);
bool pulls_out(const ChangeSituation& situation);
SaveChange pulled_out(const ChangeSituation& situation, MatchRandom& random);   // the movement that he does so with

}  // namespace pes::match
