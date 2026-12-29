// A goalkeeper looks along the ball's coming flight: where he could catch it, play it away or punch it, whether he has to go now, and whether somebody else gets there first.
// Source: PES2021.exe 1.01.00, 0x140582E10 with 0x140582CB0, 0x140584EA0 and 0x140587920 (which saves are out of the question), 0x140508600 (others in the way), 0x1405912D0
// (points not worth a try), 0x140581D40 (catch), 0x140583EB0 and 0x140584480 (parry), 0x140587100 (punch).
// fidelity: exact against the original function run in the emulation oracle, with made-up situations (save_judge_check.py).
#pragma once

#include <array>
#include <cstdint>

#include "match/save_trial.h"

namespace pes::match {

// Somebody who may be at the ball before him.
struct SaveRacer {
  int32_t player = 255;            // 255: nobody
  float frames = 0;                // until he can have the ball
  bool sent = false;               // his decision has him go for it
  int32_t action = 0;              // kind
  int32_t played = 0, touch = 0;   // frames of a kick or trap: now, and at its touch (0: it has none)
  bool touched = false;            // it has met the ball
  bool lies = false;               // state 1 of action 21 (meaning probable)
  Vec3 place, step;                // now; of the last frame
  Vec3 aim;                        // where he is sent
  float reach = 0;                 // how high he gets to a ball, metres
};

// How the goalkeeper sees the ball in a coming frame, in his axes of now. 0x1406F9350
struct KeeperSight {
  Vec3 place;
  float facing = 0, body = 1.0f;   // height / 180 cm
  const PitchMeasures& pitch;
  float attack_side = 1;           // 1 or -1: his side attacks towards that end
  bool may_save = true;            // his present action lets go of him for a save
  int32_t behind_line = 0;         // where he stands: 0 on the pitch, 1 in the goal, 2 beside it
};
SeenBall seen_ball(const KeeperSight& he, const Vec3& ball);

struct SaveJudgeView {
  int32_t player = 0;              // the goalkeeper's number, as in SaveRacer
  SaveTrialView trial;
  KeeperSight sight;
  int32_t last = 0;                // the frame up to which he looks; 0: a quarter of a second
  bool thorough = false;           // looks out for others also when `last` is less than half a second away (name a guess)
  std::array<std::array<SaveRacer, 6>, 2> racers;   // of his side and of the other, who gets to the ball first first
  struct Opponent { Vec3 place, step; };
  std::array<Opponent, 11> opponents;   // step: the expected one
  float nearest_way = 0;           // direction from him to SaveSituation::nearest_opponent
  float own_frames = 0;            // until he can have the ball himself
  float height_cm = 180.0f;
  int32_t reaction = 0;            // match frames before he may react
  bool own_touch_last = false;     // his side has played the ball last
  Vec3 next_play;                  // where all expect the ball to be played next
  bool side_stays = false;         // his side does not go for the ball (byte 1767 of its data, meaning not established)
  bool presses = false, catches = false;   // his decision of the last frame: comes out to the ball; catches it
  bool steered = false;            // by a user
  int32_t asked_gait = 0;          // 0 to 4: he is sent at more than 0, 0.05, 8, 13.5 and 22 km/h
  int32_t played = 0, touch = 0;   // frames of his action: now, and at its touch
  Vec3 expected_step, looks_at;
  Vec3 met_last;                   // where he decided to meet the ball the last time
  bool lets_come = false;          // widens the angles at which he waits for a slow ball (byte 6572 of his decisions, meaning not established)
  bool only_low = false, only_high = false;   // for a while after a reaction he looks at one height only
  bool holds_line = false;         // of the movements at his body only those of a block (meaning not established)
};

struct SavePlan {
  struct Way {
    int32_t frame = -1;            // -1: none. Until he meets the ball; or, while he has time, the frames that he can still wait
    bool settled = false;          // no later point of the flight is worth waiting for
  };
  struct Catch : Way {
    int32_t meets = 0;             // frames until the ball is there
    bool close = false, other_close = false;   // as SaveOrder
    SaveClass wanted;
  } catching;
  struct Parry : Way {
    bool scoops = false;           // SaveKind::scoops_out instead of deflects
    bool under_threat = false;     // somebody is in the way, but the ball is high
  } parrying;
  Way punching;
  bool beaten = false;             // somebody else gets there first,
  int32_t beaten_from = 0;         // in this frame
};
// Of `s` it takes what he and the ball are; the point where he meets it and the order are the judge's own.
SavePlan judge_saves(const SaveSituation& s, const SaveJudgeView& view);

}  // namespace pes::match
