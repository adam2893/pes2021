// The dribble whose steps come row by row from the table of movements with the ball (anim::DribbleClips): so a player stops with the ball, turns on it
// and starts again. One call per frame, like dribble(). Source: PES2021.exe 1.01.00, action 93 (0x1425E33D8, AnimeDataDriven): 0x1407F7030, 0x140802B60 and
// what they call.
// fidelity: see docs/me/slice-c.md; what is not ported there says so in DribbleResult::missing.
#pragma once

#include <cstdint>
#include <optional>
#include <type_traits>

#include "match/player_dribble.h"

namespace pes::match {

// How his body stands to the way he goes, the numbers of the table. 0 to 3 and 8 look along it; from 4 to one side and from 9 to the other 45, 90, 135 and
// 180 degrees more each.
using TableStance = int32_t;

// What the decision or the controller asks of him.
struct TableOrder {
  const MoveOrder& move;
  const DribbleOrder& ball;
  bool slides = false, more_ways = false;   // TableWish
  float asked_way = -1.0f;   // the way of the stick or of the decision; below 0: none is asked for
  float next_way = -1.0f;    // the same as a touch sees it: below 0 also while a feint waits
};

// Whether his way turns off with a movement of the table, as a skill move out of it sees it. 0x1407FB9B0
struct TableDribbleMemory;
bool turns_by_table(const TableDribbleMemory& memory);

// What he wants from the table. 0x1407FD110
struct TableWish {
  enum class Look : int32_t { along, across, judged };   // how a stance is found: always along the way, always by the body, or by the rules
  Look from = Look::judged, to = Look::along;
  float way = 0;             // to go
  float facing = 0;          // wanted at the end
  int32_t kind = 0;          // 0 he stops, else the speed: 4 the fastest
  int32_t looks = 0;         // DribbleOrder::looks
  bool begins = false;       // another action goes over into this one
  bool faces = false;        // he keeps facing what his task faces
  bool slides = false;       // steps that slide the ball to a side count, too (name from the clips it allows)
  bool more_ways = false;    // the second list is made in more cases; meaning not established
  bool by_skill = false;     // a skill move of number 14 to 16 is asked for
  bool to_place = false;     // he was told a place to look at
  bool feints = false;       // rows with a feint only
  bool unused = false;       // no padding: part of the match state
};
static_assert(std::is_trivially_copyable_v<TableWish> && sizeof(TableWish) == 6 * sizeof(int32_t) + 8);

enum class TableStep : int32_t {
  entering,
  playing,    // a clip that brings him to the ball and on
  following   // he goes along with a slow ball, or waits for it
};

// What a player keeps of such a dribble from frame to frame, and also after it.
struct TableDribbleMemory {
  TableStep step = TableStep::entering, step_before = TableStep::entering;
  // The row, and the plan that it was taken with.
  int32_t row = 0;
  int32_t clip = 0;
  int32_t touch = 0;           // of the clip
  int32_t mirrored = false;
  float play_speed = 1.0f;
  int32_t start_frame = 0;     // match frame of the clip with which it begins
  int32_t since = 0;           // match frame in which that was
  int32_t counts_as_standing = false;   // may_leave_early of the row, until its touch: for a skill move he starts out of it
  int32_t frames = 0;          // until the touch, and
  int32_t frames_to_touch = 0; // the same as the search counted them: one more where he comes out of another action
  float turn = 0;              // of the body until then, degrees
  float facing = 0;            // when it was chosen
  Vec3 ball, place;            // at the touch
  TableStance from = 0, to = 0;     // of the row; as it plays, mirrored for a mirrored one
  TableStance asked_from = 0, asked_to = 0;
  int32_t pace = 0;            // anim::DribbleClip::Pace
  float ball_kmh = 0;          // anim::DribbleClip::ball_kmh
  TableWish wish;
  int32_t turns_itself = false;  // the clip or his way turns him, not the plan
  int32_t foot_follows = false;
  int32_t other_foot = false, reaches_far = false, keeps_facing = false, may_leave_early = false;
  int32_t way_was_cut = false;   // a sharp turn at speed was made smaller
  float last_way = -1.0f;        // TableWish::way of the last search
  int32_t goes_along = false;    // the last search ended with that instead of a row: he only goes along with the ball for now
  int32_t follows_ball = false;  // TableStep::following: with clips chosen by the ball's speed
  int32_t waits = false;         // TableStep::following: he lets the ball come (probable)
  int32_t by_skill = false;      // the row was taken for a skill move of number 14 to 16 and ends along the way
  int32_t feints = false;        // he was told to feint: number and way of the skill move
  int32_t trick = 151;           // 151: none
  float trick_way = 0;
  // As its clip plays.
  float way_at_touch = 0;        // his front at the touch without what the clip turns him until then, and
  float facing_at_touch = 0;     // with it
  int32_t turns_at = -1;         // match frame of the clip after which his body turns on into the second one; -1: it does so from the start
  int32_t feints_now = false;    // `feints` when the clip began
  int32_t has_stopped = false;   // he was told to stop and has stopped the ball with a touch
  int32_t keeps_row = false;     // no other row before the touch
  int32_t holds_on = false;      // nor another action; ends with a touch that is not the row's own
  int32_t may_change = false;    // TableOrder::more_ways: another row may come all the same
  int32_t leaves_late = false;   // the clip goes on for a while after its touch before it may be left
  int32_t with_ball = false;     // TableStep::following: he moves by the ball's own steps
  float bent = 0;                // the same: degrees by which he has been led off the ball's way
  int32_t shown_as = 4;          // the number of the action that all others see: 4, or 5 while he stands across the ball's way (2: PlayerAction::kind)
};
static_assert(std::is_trivially_copyable_v<TableDribbleMemory>);
static_assert(sizeof(TableDribbleMemory) == 47 * sizeof(int32_t) + 2 * sizeof(Vec3) + sizeof(TableWish));

// Around a player who dribbles so.
struct TableSituation {
  const DribbleSituation& dribble;
  float ball_to_him = 0;         // the direction, as the match keeps it
  float ball_distance = 0;       // metres, as the match keeps it
  int32_t touch_part = 20;       // of the last touch of the ball: the part of the body, as in anim::Touch
  // Of the present clip; a frame that begins another one changes them.
  int32_t played = 0;            // match frames, and
  float seconds = 0;
  int32_t since_start = 0;       // match frames that have passed since it began
  int32_t touch = 0;             // number of the next touch
  std::optional<Vec3> glide_extra;  // DribbleSituation::glide_extra
  bool in_action = false;        // he dribbles by the table already
  int32_t other_action = 0;      // the action that he is in, or that he was in before this dribble
  float ways_of_late = 0;        // how often his own touches of the last 2.5 seconds have turned the ball's way, a turn of 150 degrees counting 1
  float asked_way = 0;           // DribbleMemory::meant_way
  float way_before = 0;          // DribbleMemory::way_before_step
  int32_t gait = 0;              // dribble_class() and what other actions publish instead
  Vec3 trunk, foot, head;        // as published in the last frame
  // His command.
  bool skill_waits = false;      // a skill move of number 14 to 16
  bool other_skill_waits = false;
  bool feint_waits = false;      // a feint, or
  bool command_waits = false;    // anything of that sort (which commands count is probable)
  int32_t trick = 0;             // its number, and
  float trick_way = 0;
  bool skill_leads_on = false;   // out of a skill move: the published number of his movement is 63 or 64 (which one that is: not established)
  bool crosses_over = false;     // Skill::CrossOverTurn
};

// How another action goes over into this one.
struct TableBegin {
  bool stops = false;            // he is to stop,
  bool stops_at_first = false;   // because no speed is asked for; else to face `look_at` first
  Vec3 look_at;
  float way = 0;                 // the plain dribble would go
  bool also_slow = false;        // also when neither a speed nor a stop that it was made for is asked for (probable)
};

// What the plain dribble needs to go over into this one (DribbleSituation::table).
struct TableEntry {
  const TableOrder& order;
  TableDribbleMemory& memory;
  const TableSituation& situation;
};

// One frame. DribbleResult::leaves_for 4: in this same frame the dribble of single steps begins and takes over.
DribbleResult table_dribble(const TableOrder& order, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation);
// Whether a row of the table fits, and then the plan of it in the memory: it is played from the next frame on. Nothing when none fits.
std::optional<DribbleResult> begin_table_dribble(const TableOrder& order, const TableBegin& how, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation);
// The same for a feint that leads out of a skill move to where the stick points; the action does not begin yet.
bool leads_on_by_table(const TableOrder& order, float way, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation);
// The frame in which the action takes over from a skill move, TableSituation::other_action: without such a feint he goes along with the ball at once.
DribbleResult take_over_by_table(const TableOrder& order, TableDribbleMemory& memory, DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation);
// Whether another action may take over now.
bool may_leave_table_dribble(int32_t action, const TableOrder& order, const TableDribbleMemory& memory, const DribbleMemory& dribble, const PlayerMovement& motion, const TableSituation& situation);

}  // namespace pes::match
