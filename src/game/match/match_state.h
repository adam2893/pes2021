// The state of a running match: plain values without pointers, so a copy is a snapshot, an assignment puts it back, and one number per frame
// tells two runs apart. Every module of the match adds its part here (ball, kicks and the players' movement now; goalkeepers, team AI and referee
// later). Tuning values, player data and other things that never change during a match are no state: they are passed in separately.
//
// A part has no padding (the static_asserts below each part's definition list the size of its fields), so its bytes are its value.
#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

#include "match/arm_reach.h"
#include "match/ball_frame.h"
#include "match/ball_parts.h"
#include "match/contact_memory.h"
#include "match/keeper_move.h"
#include "match/kept_distances.h"
#include "match/match_random.h"
#include "match/player_body.h"
#include "match/player_command.h"
#include "match/player_dribble.h"
#include "match/player_kick.h"
#include "match/player_skill.h"
#include "match/player_table_dribble.h"
#include "match/player_trap.h"
#include "match/keeper_memory.h"
#include "match/save_start.h"
#include "match/skill_gestures.h"
#include "match/team_memory.h"

namespace pes::match {

// Data that one module writes and all others read. The game keeps two copies: readers see what was written up to the end of the last frame.
template <typename T>
struct Shared {
  T next;       // the writer's copy
  T published;  // what every other module reads
  void publish() { published = next; }
};

// The ball in a player's hands or fixed to his body. That player writes it when he takes the ball and lets it go; it stays from frame to frame.
struct HeldBall {
  int32_t player = kNoPlayer;
  bool held = false;
  std::array<uint8_t, 3> unused{};  // no padding
  BallPlace place;
};

// Who has the ball at his feet, and the last touch of it.
struct BallControl {
  int32_t owner = kNoPlayer;
  int32_t touch_player = kNoPlayer;
  int32_t touch_frame = 0;
  int32_t touch_kind = 0;    // the original's numbers: MoveMatch::touch_kind
  static constexpr int32_t kNoPart = 20;
  int32_t touch_part = kNoPart;   // touched_part() in the frame of the touch
  float touch_change = 0;    // of a ball that met something (kinds 10 to 14): how much slower or faster it became, km/h
  int32_t touch_restart = 0; // the kind of restart that the touch was; 0: none
  float touch_turn = 0;      // of a touch that ends a movement of the table dribble with which he plays the ball aside: how far that turned the ball's way, 0 to 180 degrees
  bool held_by(int32_t player) const { return owner == player && touch_kind == kHeld; }   // in his hands
  static constexpr int32_t kHeld = 8;
  bool operator==(const BallControl&) const = default;
};

// Who has touched the ball and who has had it, newest first.
struct BallHistory {
  struct Touch { int32_t player = kNoPlayer, frame = 0, kind = 0; Vec3 place; float turn = 0; int32_t part = BallControl::kNoPart, restart = 0, cross = false, changed = false; Vec3 velocity_before, velocity; int32_t how = 0, number = 0, lifted = false; };   // as in BallControl; where the ball then was; a lofted pass towards the front of the goal; the ball went on by more than 6 km/h differently
  struct Run { int32_t owner = kNoPlayer, frames = 0, last = 0; };     // kNoPlayer: nobody; then the count begins anew with every kick. `last`: the match frame that it has come to
  std::array<Touch, 8> touches;
  std::array<Run, 5> runs;
  int32_t side = 2;   // the team that counts as having the ball, also while nobody owns it; 2: not settled yet
};

// Where the ball is played next (next_play.h).
struct NextPlay {
  Vec3 place;
  int32_t player = kNoPlayer;   // who gets to a ball that is nobody's
  int32_t expected = kNoPlayer; // who is expected to have it next, also while he is still on his way; nobody while somebody has it
  int32_t jumped = false;       // in this frame the place has gone 4 m or more away, or to another player
  int32_t waited = 0;           // frames since the distances from the ball (KeptDistances) and with them the times of arrival were renewed
  int32_t holder = kNoPlayer;   // who has the ball or is about to have it
  std::array<int32_t, 2> awaited{kNoPlayer, kNoPlayer};   // for each side: the owner, or with a ball that is nobody's the opponent who is about to have it
  std::array<int32_t, 2> first{kNoPlayer, kNoPlayer};     // whom each side counts on to get to the ball first
};

// Where a player means to meet the ball (ball_plans.h). He looks anew only now and then and keeps it in between.
struct BallPlan {
  Vec3 at, newest;               // at a sprint; `at` stays behind `newest` for a moment after he has seen through a skill move
  Vec3 at_run;                   // the same at a run; not before the ball is at `at`
  int32_t frames = 0;            // until the ball is at `newest`
  int32_t run_frames = 0;        // and at `at_run`
  int32_t soon = BallPath::kPoints - 1;     // until he can have it,
  float listed = BallPath::kPoints - 1;       // and what the others know of that, renewed now and then (list_arrivals)
  int32_t how = 6;               // BallMeeting::how, and
  int32_t with_opponent = false; // the same of `at`
  int32_t fooled = 0;            // frames for which he keeps `at` after he has seen through a skill move
  int32_t known = false;         // he has looked since he is on the pitch
  Vec3 stops;                    // stop_offset() of the frame before: he looks before he knows this frame's
};
static_assert(sizeof(BallPlan) == 4 * sizeof(Vec3) + 7 * sizeof(int32_t) + sizeof(float));

// Of a standing tackle.
struct TackleMemory {
  int32_t step = 0;              // 1 on the way, 2 has met the ball, 3 has not
  int32_t began = 0;             // match frame
  int32_t victim = kNoPlayer;    // whom he goes for
  int32_t missed = false;        // he does not get there
  int32_t met = false;           // he has run into the victim since
  int32_t touched = 0;           // match frame of the last touch that he made with a tackle; 0: none
  int32_t kind = 7;              // Tackle::kind
  float facing_at_start = 0;
  Vec3 step_at_start;            // metres in a frame
  Vec3 aim;                      // where he means to meet the ball
};
// Of a sliding tackle.
struct SlideMemory {
  int32_t step = 0;              // 1 on the way, 2 has met the ball, 3 has not, 4 goes on in steps
  int32_t missed = false;        // he does not get there
  int32_t keeps_ball = false;    // he means to come out of it with the ball
  Vec3 aim;                      // where he means to meet the ball
};
static_assert(sizeof(SlideMemory) == 3 * sizeof(int32_t) + sizeof(Vec3));
static_assert(sizeof(TackleMemory) == 8 * sizeof(int32_t) + 2 * sizeof(Vec3));

// Of a player who throws himself into the way of a kick.
struct BlockMemory {
  int32_t step = 0;              // 1 on the way and after it, 2 goes on in steps
  Vec3 aim;                      // where he means to meet the ball
  float slides_on = 0;           // of a dive: how much of the clip's way after the touch he makes; 0: he stays on his feet
  int32_t met = false;           // he has got to the ball
};
static_assert(sizeof(BlockMemory) == 2 * sizeof(int32_t) + sizeof(Vec3) + sizeof(float));

// The ball that he has in his hands (ball_in_hands.h). Where it lies in one goes by the clip that he took it with, or got up with, and later walks with.
struct CaughtBall {
  int32_t hand = 0;              // Contact::part, 14 or 18; 0: he has none
  int32_t clip = anim::kNoClip, mirrored = false;
  int32_t hold = 0;              // number of the clip's hold
  int32_t passes = -1;           // frames since his arms began to pass it on; -1: they do not
  int32_t leaves = false;        // it leaves his hand in this frame
};
static_assert(sizeof(CaughtBall) == 6 * sizeof(int32_t));

// Of a goalkeeper who punts, throws or drops the ball.
struct ReleaseMemory {
  int32_t step = 0;              // 0 his arms still pass the ball on, 1 on the way, 2 (a drop) it has left his hands
  int32_t style = 0;             // FromHands::style
  int32_t other_row = 0;         // of the clip table: the movement with which he breaks it off
  int32_t may_stop = false, stopped = false;   // he may break it off; he has
};
static_assert(sizeof(ReleaseMemory) == 5 * sizeof(int32_t));

struct DuelMemory {
  int32_t step = 0;         // DuelStep; 0: begins, or the last one is over
  int32_t touches = 0;      // DuelNow::touches
  int32_t held_frames = 0;  // of the last duel: in his place between ball and opponent while the opponent was still on the way to his
  int32_t leant_frames = 0; // of the last duel: leaning on somebody who owns the ball; after 2 to 4 seconds that one loses his balance more easily (contact_judge.h)
  int32_t holds = 255;      // on whom he lays his hands (duel_hands.h),
  std::array<int32_t, 2> hands{};   // the left, the right
};
static_assert(sizeof(ArmReach) == 5 * sizeof(int32_t));
static_assert(sizeof(DuelMemory) == 7 * sizeof(int32_t));

struct DodgeMemory {
  int32_t style = 11;            // Dodge::style or Aside::from of his last one
  int32_t step = 0;              // 1: he has his hands in the net; 2: after that, and in every other one
  float turn = 0;                // off the net: by how much; round a post: the direction he turns to
};
static_assert(sizeof(DodgeMemory) == 2 * sizeof(int32_t) + sizeof(float));

struct SurpriseMemory {
  int32_t kind = 0;              // Surprise::Kind of his last one
  Vec3 step_before;              // his step when it began
};
static_assert(sizeof(SurpriseMemory) == sizeof(int32_t) + sizeof(Vec3));

// The action a player is in, beside how he moves.
struct PlayerAction {
  int32_t kind = 2, before = 2;  // the original's numbers: 2 moves, 4 dribbles (5: across the ball's way), 7 takes the ball, 8 to 10 kick (KickAction), 11 and 12 slide, 13 tackles, 14 gets into the way of a kick, 16 staggers, 17 falls, 18 does a skill move, 20 is surprised (something has happened to the ball), 56 to 61 saves (SaveKind), 21 dodges, 72 struggles for the ball (a duel)
  int32_t by_table = false, before_by_table = false;   // a dribble whose steps come from the table of movements: action 93 of the original, which the others see as a 4 or 5
  int32_t frames = 0;            // since it began, at most 255
  int32_t speed_class = 0;       // that the action before left him with (MoveSituation::speed_class)
  int32_t foot = 0;              // the foot that was next when the action before ended (MoveSituation::foot)
  int32_t touch = 0;             // number of the next touch in the present clip
  DodgeMemory dodge;
  SurpriseMemory surprise;
  // Frames since he left a stagger or DribbleStep::close_step; a duel; a tackle; an action with the ball (7 to 10); a dodge. At most 255. 0x1406EB440
  int32_t since_stagger = 255, since_duel = 255, since_tackle = 255, since_ball_action = 255, since_dodge = 255;
  DribbleMemory dribble;
  TableDribbleMemory table;      // while he dribbles by the table, and what is left of it
  KickMemory kick;
  TrapMemory trap;
  SkillMemory skill;
  StaggerMemory stagger;
  TackleMemory tackle;
  SlideMemory slide;
  BlockMemory block;
  SaveMemory save;
  KeeperMovement keeper;         // of a goalkeeper's own way of moving
  CaughtBall caught;
  ReleaseMemory release;
  DuelMemory duel;
  ArmReach arm;
  BallParts parts;   // which parts of him the ball flies through while he does this
  int32_t task = 0;  // what his decision had him do last (MoveOrder::kind), and where it sent him; the others see both
  int32_t task_frames = 0;       // for how many frames it has been the same
  int32_t task_before = 0;       // the last other one
  Vec3 target;
  int32_t pace = 0;  // and how fast, 0 to 4 (MoveOrder::speed)
  int32_t style = 2; // and how upright (MoveOrder::style)
  int32_t in_the_air = false;    // is_in_the_air() when his frame began
  int32_t behind_line = 0;       // behind_goal_line()
};

// What a user has pressed lately, for commands that take more than one frame.
struct UserInput {
  PadHistory held;
  SkillSearch search;
};

// What a player looks at, and what he keeps in view when he steps and stops without the ball (MoveOrder::look_at). The original chooses among 22 kinds of
// things for the first (0x1409F4D40) and by the state of the attack for the second (0x140515610); both belong to the decisions (slice D).
// placeholder: until then it is the ball for everybody for whom nothing is chosen.
struct Gaze {
  enum Kind : int32_t { ball, place, nothing } kind = ball;
  Vec3 at;
  Kind steps_kind = ball;
  Vec3 steps_at;
};

// How the parts of a player's plain body move, in the order of `kPlain` in body_parts.cpp. They are followed only while he is among the four nearest to the ball and
// within about 3.9 m of it; otherwise the last ones stay, so the first step after a pause leads from where he was then.
struct LimbMotion {
  struct Part {
    Vec3 at, step;                           // metres; `step`: since the frame before
  };
  std::array<Part, 11> parts;
  float ball_squared = 0;                    // his distance from the ball; worked out every third frame
  int32_t followed = false;
};

struct MatchState {
  uint32_t frame = 0;
  uint32_t out_frames = 0;                   // since the ball has left the pitch, until it is placed again; 0: it is in play
  Ball ball;
  Vec3 ball_body;                            // where the search for obstacles starts in the next frame
  HeldBall held_ball;
  Shared<BallPath> ball_path;
  Shared<BallReport> ball_report;
  std::array<KickRecord, kPlayers> kicks;    // the last one of each player; one who takes a ball keeps it until a part of him meets the ball
  std::array<MatchRandom, kPlayers> random;  // each player's own generator
  std::array<PlayerMovement, kPlayers> motion;
  std::array<PlayerBody, kPlayers> bodies;
  std::array<CommandMemory, kPlayers> commands;
  std::array<PlayerAction, kPlayers> actions;
  std::array<ContactMemory, kPlayers> contacts;
  std::array<Gaze, kPlayers> gazes;
  std::array<float, kPlayers> finer_body;    // above 0: the ball meets the finer body that three players near others have, 0: his plain one
  std::array<LimbMotion, kPlayers> limbs;
  std::array<UserInput, 2> users;            // shortcut: one user a side; more when several play together (milestone E)
  BallControl control;
  BallHistory history;
  NextPlay next_play;
  KeptDistances distances;
  CellMen cells;                             // on which cells of the pitch the men of both teams take room, and where nobody is:
  RoomCells rooms;                           // both as they were at the last look, every fourth frame
  std::array<BallPlan, kPlayers> plans;
  std::array<KeeperPlay, 2> keepers;         // the goalkeeper of each side
  std::array<TeamPlay, 2> teams;             // and what each side thinks of its play
  DefenceCounts defence;
  Shared<std::array<int32_t, kPlayers>> reactions;   // match frames before each may answer to what has happened to the ball (reaction_time.h)
};
static_assert(std::is_trivially_copyable_v<MatchState>);
static_assert(sizeof(MatchState) == 2 * sizeof(uint32_t) + sizeof(Ball) + sizeof(Vec3) + 2 * sizeof(int32_t) + sizeof(BallPlace) + 2 * (sizeof(BallPath) + sizeof(BallReport)) + kPlayers * (sizeof(KickRecord) + sizeof(MatchRandom) + sizeof(PlayerMovement) + sizeof(PlayerBody) + sizeof(CommandMemory) + sizeof(PlayerAction) + sizeof(ContactMemory) + sizeof(Gaze) + sizeof(float) + sizeof(LimbMotion) + sizeof(BallPlan)) + 2 * sizeof(UserInput) + sizeof(BallControl) + sizeof(BallHistory) + sizeof(NextPlay) + sizeof(KeptDistances) + sizeof(CellMen) + sizeof(RoomCells) + 2 * sizeof(KeeperPlay) + 2 * sizeof(TeamPlay) + sizeof(DefenceCounts) + 2 * kPlayers * sizeof(int32_t));
static_assert(sizeof(LimbMotion) == 11 * 2 * sizeof(Vec3) + sizeof(float) + sizeof(int32_t));
static_assert(sizeof(UserInput) == PadHistory::kFrames * (sizeof(uint32_t) + 4 * sizeof(float)) + 3 * sizeof(int32_t));
static_assert(sizeof(Gaze) == 2 * (sizeof(int32_t) + sizeof(Vec3)) && sizeof(BallControl) == 6 * sizeof(int32_t) + 2 * sizeof(float) && sizeof(BallHistory) == 176 * sizeof(int32_t) && sizeof(NextPlay) == sizeof(Vec3) + 9 * sizeof(int32_t) && sizeof(PlayerAction) == sizeof(DodgeMemory) + sizeof(SurpriseMemory) + sizeof(ArmReach) + sizeof(BallParts) + sizeof(SaveMemory) + sizeof(KeeperMovement) + sizeof(CaughtBall) + sizeof(ReleaseMemory) + 20 * sizeof(int32_t) + sizeof(Vec3) + sizeof(DribbleMemory) + sizeof(TableDribbleMemory) + sizeof(KickMemory) + sizeof(TrapMemory) + sizeof(SkillMemory) + sizeof(StaggerMemory) + sizeof(TackleMemory) + sizeof(SlideMemory) + sizeof(BlockMemory) + sizeof(DuelMemory));

// 64-bit FNV-1a over the bytes of the state. Equal states give equal numbers; -0 and 0 count as different, as they are to the original.
uint64_t checksum(const MatchState& state);

}  // namespace pes::match
