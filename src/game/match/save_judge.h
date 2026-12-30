// A goalkeeper looks along the ball's coming flight: where he could catch it, play it away or punch it, whether he has to go now, and whether somebody else gets there first.
// Source: PES2021.exe 1.01.00, 0x140582E10, 0x14058BD90, 0x14058C910 and 0x14058E700 (a later catch, parry and punch) and 0x140587F40 (somebody comes with the ball) with 0x140582CB0, 0x140584EA0 and 0x140587920 (which saves are out of the question), 0x140508600 (others in the way), 0x1405912D0
// (points not worth a try), 0x140581D40 (catch), 0x140583EB0 and 0x140584480 (parry), 0x140587100 (punch).
// fidelity: exact against the original function run in the emulation oracle, with made-up situations (save_judge_check.py).
#pragma once

#include <cstdint>

#include "match/match_board.h"
#include "match/save_trial.h"

namespace pes::match {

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

// What his last look along the flight said: whether somebody else gets there first, and in which frame. It stays until he looks again.
struct Beaten {
  int32_t is = false, from = 0;
};

struct SaveJudgeView {
  const MatchBoard& board;
  int32_t player = 0;              // the goalkeeper
  SaveTrialView trial;
  KeeperSight sight;
  int32_t last = 0;                // the frame up to which he looks; 0: a quarter of a second
  bool thorough = false;           // looks out for others also when `last` is less than half a second away (name a guess)
  float nearest_way = 0;           // direction from him to SaveSituation::nearest_opponent
  int32_t reaction = 0;            // match frames before he may react
  bool own_touch_last = false;     // his side has played the ball last
  bool side_stays = false;         // his side does not go for the ball (byte 1767 of its data, meaning not established)
  bool steered = false;            // by a user
  int32_t asked_gait = 0;          // 0 to 4: he is sent at more than 0, 0.05, 8, 13.5 and 22 km/h
  Vec3 looks_at;
  Vec3 met_last;                   // where he decided to meet the ball the last time
  bool lets_come = false;          // when he last went for the ball he let it come to him (KeeperPlay::lets_come): it widens the angles at which he waits for a slow one
  struct Marks {
    int32_t one_height = 0;        // for so many match frames after a reaction he looks at one height only:
    bool only_low = false, only_high = false;
    bool holds_line = false;       // of the movements at his body only those of a block (meaning not established)
  } marks, marks_before;           // of this frame, and as the frame before left them: a later save and the movements go by those
  Beaten beaten_before;            // as the frame before left it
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

struct SaveChance {
  bool can = false;
  int32_t frame = -1;              // as SavePlan::Way::frame. Also set when he cannot
};
// What he could do from another place in `waits` frames: how he would come there. The frames in the answers count from then, and he looks at `last` frames from there on.
// Of the view `last` and `thorough` are not used.
struct SaveFrom {
  Vec3 place, step;
  float facing = 0;                // 0 up to 360 degrees
  int32_t gait = 0;                // as SaveJudgeView::asked_gait
};
SaveFrom goes_on(const SaveSituation& s, const SaveJudgeView& view, int32_t waits);   // with the step of now
struct LaterCatch : SaveChance {
  bool beaten = false;             // SavePlan::beaten, by then
  int32_t meets = 0;               // as SavePlan::Catch::meets
};
LaterCatch judge_later_catch(const SaveSituation& s, const SaveJudgeView& view, const SaveFrom& from, int32_t waits, int32_t last);
SaveChance judge_later_parry(const SaveSituation& s, const SaveJudgeView& view, const SaveFrom& from, int32_t waits, int32_t last);
SaveChance judge_later_punch(const SaveSituation& s, const SaveJudgeView& view, const SaveFrom& from, int32_t waits, int32_t last);
// Goes to meet somebody who comes with the ball: he would have it in his hands before the other plays it again. 0x140587F40
SaveChance judge_tackle(const SaveSituation& s, const SaveJudgeView& view);
// Somebody else meets the ball on its way to where he can have it. 0x140508600, asked for no frame
bool others_first(const SaveSituation& s, const SaveJudgeView& view);

}  // namespace pes::match
