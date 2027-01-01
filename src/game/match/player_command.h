// From the buttons and sticks of a controller to what a player is to do: pad -> command -> order. The computer's decisions enter at the same
// place: a command, or an order of their own.
// Source: PES2021.exe 1.01.00, the think units FreeMove (0x1408B6EF0, 0x1408B6660) and Dribble (0x1408B6BD0, 0x1408B6460, 0x1408B7160) in
// 0x1408AC500, the message 0x140A66210, its reading 0x140519550, the way planner 0x140A76440 / 0x140A75C40 and the paces of 0x142106110.
// fidelity: exact for moving with and without the ball (docs/me/slice-b.md, B4). The kick buttons: kick_buttons.h. The trap: trap_order.h. Skill moves: skill_gestures.h, skill_order.h.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "match/flick_order.h"
#include "match/kick_situation.h"
#include "match/player_move.h"
#include "match/press.h"
#include "match/save_order.h"
#include "match/skill_choice.h"
#include "match/trap_choice.h"

namespace pes::match {

// What a user holds in one frame, as plain values: no device and no camera.
struct Stick {
  float direction = 0;  // on the pitch, degrees: 0 along z, 90 along x
  float strength = 0;   // 0 to 1
};
struct Pad {
  // The original's numbers; names of 8, 10, 17, 18 and 21 probable.
  enum Button : uint32_t {
    manual = 1u << 8, steady = 1u << 9, modifier = 1u << 10, sprint = 1u << 11,
    through_pass = 1u << 12, long_pass = 1u << 13, short_pass = 1u << 14, shoot = 1u << 15,
    slide = 1u << 17,
    press = 1u << 18,   // on the defence
    close = 1u << 21
  };
  uint32_t buttons = 0;
  std::array<Stick, 2> sticks;
  bool holds(Button b) const { return (buttons & b) != 0; }
};

// What a user has held in the last frames, the newest first.
class PadHistory {
 public:
  static constexpr int32_t kFrames = 100;
  void add(const Pad& pad) {
    newest_ = (newest_ + 1) % kFrames;
    frames_[static_cast<size_t>(newest_)] = pad;
  }
  const Pad& ago(int32_t frames) const { return frames_[static_cast<size_t>((newest_ - frames + kFrames) % kFrames)]; }
  bool pressed(Pad::Button b, int32_t frames) const { return ago(frames).holds(b) && !ago(frames + 1).holds(b); }   // so many frames ago
  // In this frame and once before it, at most `longest` frames ago. 0x140A5F290
  bool pressed_twice(Pad::Button b, int32_t longest = 13) const {
    if (!pressed(b, 0)) return false;
    for (int32_t ago = 1; ago <= longest; ++ago)
      if (pressed(b, ago)) return true;
    return false;
  }

 private:
  std::array<Pad, kFrames> frames_{};
  int32_t newest_ = 0;
};

// Kinds of commands, numbered as in the original. Those a user cannot give come from the computer's decisions.
enum class CommandKind : int32_t {
  none = 0,
  slide = 1,
  tackle = 2,
  press = 4,
  keep = 9,  // goes on as he was told before
  stops = 17, stops_ahead = 18, stops_to_goal = 19,  // stands, and faces the way he does or the goal
  drops_ball = 21,  // a goalkeeper, out of his hands
  walk = 50, jog = 51, run = 52, sprint = 53,
  walk_watching = 54, jog_watching = 55, run_watching = 56, sprint_watching = 57,  // eyes on the ball
  second_stick = 68,
  dribble = 70, dribble_sprint = 71, dribble_steady = 74,
  long_pass = 80, short_pass = 82, through_pass = 83, shoot = 85, cross = 87, clear = 88,
  kick_feint = 91, skill = 92
};

struct PlayerCommand {
  CommandKind kind = CommandKind::none;
  int32_t degrees = 0;   // whole ones
  int32_t strength = 0;  // 0 to 127
  int32_t close = false;
  int32_t power = 0, flags = 0;  // of a kick: 0 to 127, and KickFlag; flags also of pressing: 1 when he sprints, and of dribble_steady: 1 when the second stick has just been pushed
  int32_t skill = 0, other_side = false;  // of a skill move: SkillCommand
  bool kicks() const { return kind >= CommandKind::long_pass && kind <= CommandKind::clear; }
  bool stops() const { return kind >= CommandKind::stops && kind <= CommandKind::stops_to_goal; }
  bool tricks() const { return kind == CommandKind::kick_feint || kind == CommandKind::skill; }
  float share() const { return static_cast<float>(strength) / 127.0f; }
};

// The kick button a user is on, from its press until the kick is played (kick_buttons.h).
struct KickPress {
  enum Order : int32_t { not_sent, sent, taken };
  enum ByItself : int32_t { no, punts, unheard };   // unheard: another command went out in that frame; it tries again after the next
  CommandKind kick = CommandKind::none;   // what the button stands for; none: no button
  int32_t phase = 0;                      // 0 up, 1 pressed in this frame, 2 held, 3 let go in this frame
  ByItself by_itself = no;                // the punt that comes without a button (KickMoment::in_hands)
  int32_t presses = 0;
  float gauge = 0;                        // the power so far, 0 to 1
  int32_t flags = 0;                      // KickFlag
  int32_t cross = false;                  // the long pass has become a cross
  Order order = not_sent;
  CommandKind given = CommandKind::none;  // the command that went out, and with what
  float sent_power = 0;
  int32_t sent_flags = 0, sent_degrees = 0, sent_strength = 0;
};

// What stays of a user's commands from frame to frame.
struct CommandMemory {
  int32_t with_ball = false, stick = 0;  // stick: 0 at rest, 1 just moved, 2 held, 3 let go
  int32_t second_only = false;
  std::array<float, 2> strength_before{};
  int32_t has_way = false;               // the player is on a way given by the commands before
  int32_t late = 0;                      // frames he has gone on without a command
  Vec3 target;
  int32_t speed = 0;
  float kmh = 0;
  int32_t action = 2;                    // of the last command to move
  uint32_t buttons_before = 0;
  KickPress kick;
  PlayerCommand waiting;                 // the command to kick that he has not been able to follow yet,
  int32_t waits_since = 0;               // and the frame of the match in which it came
  SkillOrder skill;                      // the same for a skill move: the last one,
  int32_t skill_waits = false;           // and whether it still waits
  FlickOrder flick;                      // and for a push of the second stick
  int32_t on_way = false;                // what he was asked to do in the frame before led him somewhere,
  Vec3 way_end;                          // to here
  int32_t wants_ball = false;            // a kick button was pressed and its order has not ended yet (DribbleOrder::chases)
  PressMemory press;                     // while he presses an opponent
  int32_t faces_ahead = false;           // the sprint button is down and was pressed twice (stop_command_from)
  int32_t since_sprint = 0;              // counts down after a sprint without the ball (watches_ball)
};
static_assert(sizeof(KickPress) == 13 * sizeof(int32_t) && sizeof(CommandMemory) == 10 * sizeof(int32_t) + 2 * sizeof(Vec3) + 3 * sizeof(float) + sizeof(KickPress) + 12 * sizeof(int32_t) + sizeof(SkillOrder) + sizeof(FlickOrder) + sizeof(PressMemory));

// The sprint button while both sticks rest: he stops, and once it has been held for a moment he turns to the goal, or stays as he faces if it was pressed
// twice. `turns`: he may be told to. The unit MoveStopFront, 0x1408B6810
PlayerCommand stop_command_from(const PadHistory& held, bool turns, float rate, int32_t& faces_ahead);

// The command that the sticks give to the player under the cursor in this frame.
PlayerCommand command_from(const Pad& pad, bool side_has_ball, CommandMemory& memory);

// Where a steered player gets when he is sent from one place to another in open play: past the goals, not into them, and no further than 1.5 m beyond the lines.
// 0x140516740 without the players of the computer, who stay inside the pitch, and without restarts.
Vec3 kept_out_of_goals(const Vec3& from, const Vec3& to, const PitchMeasures& pitch);

// Around the player who gets a command.
struct Commanded {
  Vec3 place;
  Vec3 in_view;
  bool with_ball = false;
  const PitchMeasures* pitch = nullptr;  // none: nothing keeps him from running on
};

// How a goalkeeper is to play the ball out of his hands: `kick` with the action 65 (punt), 66 (throw) or 68 (drops it), the number of the task and where it goes.
struct ReleaseOrder {
  KickOrder kick;
  int32_t style = 0;              // FromHands::style
  bool may_stop = false;          // he may break it off while the ball is still in his hand
};

// What a player is to do in a frame, whoever decides it.
struct PlayerOrder {
  int32_t action = 2;  // the original's number: 2 moves, 3 moves with his eyes on the ball, 4 dribbles, 5 dribbles steadily
  MoveOrder move;
  bool close = false;  // keeps the ball close (probable)
  int32_t looks = 0;   // DribbleOrder::looks
  int32_t manner = 0;  // DribbleOrder::manner
  bool chases = false; // DribbleOrder::chases
  bool covers = false; // the one his team's plan names to cover (its entry 58); the computer's own, until then nobody covers
  std::optional<KickOrder> kick;  // comes first; the rest counts while he cannot kick yet
  bool kick_found = false;        // a movement for it has been looked for in this frame already, and found
  std::optional<SkillOrder> skill;  // comes next; asked for in this frame only
  bool tackles = false;  // he goes for the ball of an opponent; in this frame only, and as soon as what he does lets him
  bool slides = false;   // the same with a slide
  std::optional<TrapOrder> trap;  // he takes the ball as soon as he can, and this is what he wants from it; also while he does it
  std::optional<SaveOrder> save;  // a goalkeeper: he saves the ball as soon as he can; also while he does it
  int32_t shot_in = 20;           // with action 71, a goalkeeper: he gets ready for a shot that comes in so many match frames
  bool leaves_save = false;       // he is to give up the save he is in, if it can still be done
  std::optional<ReleaseOrder> release;   // a goalkeeper with the ball in his hands: he punts, throws or drops it as soon as he can; also while he does it
  bool ball_aside = false, more_ways = false;   // with action 5: TableOrder::slides and ::more_ways
  std::optional<float> stick_way;  // where a user's stick points, whole degrees, below 0 while it rests; nothing: he goes to MoveOrder::target whatever the stick says
};
// What he has decided to do in this frame.
struct PlayerDecision {
  PlayerOrder order;
  bool missing = false;            // the original would do something here that is not ported
};
PlayerOrder order_from(const PlayerCommand& command, const Commanded& player, CommandMemory& memory);

// What he faces while he stops (0x1409F2990); to the goal with the ball (0x1409F2820): up the pitch, to the goal once it is aside of that, or across the pitch.
// `side`: 1 or -1, where his team attacks; `to_goal`: the way there from him, as the match keeps it.
void face_while_stopping(PlayerOrder& asked, CommandKind kind, bool with_ball, const PlayerMovement& motion, float side, float to_goal, const BallPath& ball);

// The owner of the ball while an order to kick or for a skill move waits.
struct WaitingOwner {
  Vec3 place;
  Vec3 step;                  // of the frame before
  float facing = 0;
  float height = 0;           // metres
  bool in_skill_move = false;
  bool slows_down = false;    // dribble_class() is 5
  bool on_way = false;        // CommandMemory::on_way
  float from_ball = 0;        // metres, as the match keeps them
};
// Whether he then goes on the way of his present step, whatever the sticks say; otherwise he stays at the ball. 0x1409F72C0. Not included: a ball that lies still by a rule
// of the match, and restarts.
bool goes_on_waiting(const WaitingOwner& player, const BallPath& ball, float rate);
// ... and what he is asked to do then: `hurries` at a sprint. 0x1405141F0 with the parts of 0x1426307F0; the pace is 0x140993CD0.
void ask_to_go_on(PlayerOrder& order, const Vec3& place, float way, bool hurries, const PitchMeasures& pitch);

// How an outfield player stands and steps without the ball, 0 to 3: more upright the further away it is. `before` is his style so far, `deep`: he is close to his own goal,
// `pressed`: until now he went for the man with the ball. 0x1409F3930 for open play.
int32_t style_at(float squared_to_ball, int32_t before, bool deep, bool pressed);

// An outfield player whom a user moves while the other side has the ball, or nobody.
struct Watcher {
  Vec3 place, target;
  Vec3 ball, ball_soon;       // now and in the next frame
  Vec3 next_play;             // NextPlay::place
  bool owned = false;         // the ball
  float side = 1;             // where his side attacks
  float goal_line = 52.5f;
  float near = 0;             // MoveConstants::watches_near
};
// Whether he keeps his front to the ball as he goes, though the user has not asked for it: between the ball and his own goal when he goes back, near it when he goes up the pitch.
// `unsettled`: across the pitch the man with the ball decides too, by a rule of its own (0x140966400), which is not ported.
enum class Watches { no, unsettled, yes };
Watches watches_ball(const Watcher& player);

}  // namespace pes::match
