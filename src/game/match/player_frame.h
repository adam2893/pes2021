// One frame of one outfield player: what he is to do becomes steps on the pitch and touches of the ball.
// Source: the order of the parts in PES2021.exe 1.01.00 is in docs/me/slice-b.md ("Path of a steered player"); the change of the action is 0x1406EEA90,
// 0x1406EEBB0 and the tests of the two actions here (0x140782660, 0x1407BB320), the contact 0x1406EDCE0 and 0x1407B7720.
// fidelity: the parts as their headers say. Behavioural here, because the engine does not pose skeletons: the feet, which only decide on which side
// some turns begin, are taken as beside each other; and whether a foot reaches the ball is judged from the place where the clip has the ball at its
// touch. The original also lets the feet touch the ball by themselves, before or after that frame; not ported.
#pragma once

#include <array>
#include <optional>

#include "match/block_choice.h"
#include "match/dodge_choice.h"
#include "match/duel_start.h"
#include "match/kick_buttons.h"
#include "match/keeper_sends.h"
#include "match/kick_choice.h"
#include "match/match_state.h"
#include "match/player_command.h"
#include "match/player_skill.h"
#include "match/player_trap.h"
#include "match/press.h"
#include "match/save_choice.h"
#include "match/stagger_start.h"
#include "match/slide_choice.h"
#include "match/tackle_choice.h"

namespace pes::match {

// What stays the same during a match.
struct PlayerSetting {
  const anim::AnimationData& animation;
  const MoveConstants& moving;
  const DribbleConstants& dribbling;
  const TrapConstants& trapping;
  const SkillConstants& skills;
  const BallConstants& ball;
  BallWorld world;
  const KickTuning& kicking;
  KickGauge gauge;
  const SkillGestures& gestures;
  const ContactLimits& contacts;
  TackleConstants tackling{};
  SlideConstants sliding{};
  DuelConstants dueling{};      // nobody begins a duel with these
  DodgeConstants dodging{};     // nor a dodge
  PressConstants pressing{};
  BlockConstants blocking{};    // nobody gets into the way of a kick with these
  SaveConstants saving{};       // nor saves one
  HandReach from_hands{};       // nor throws it further than to his feet
  struct Build {
    uint8_t physical = 0, jump = 0;       // abilities 40 and 44
    float height = 180.0f;                // cm
    float size() const { return height / 180.0f; }
  };
  std::array<Build, kPlayers> builds{};   // of all players, as the others see them
};

// What a goalkeeper is good at, 40 to 99: SaveSituation has the names.
struct KeeperAbilities {
  uint8_t awareness = 40, catching = 40, clearing = 40, reflexes = 40, reach = 40;   // abilities 22 and 34 to 37; with the first he gets up faster
  bool stops_penalties = false, left_handed = false;           // the second: how he throws
  bool goes_out = false, stays_near = false;   // KeeperPlaceView
};

// A player as his data and condition have him in this frame.
struct PlayerTraits {
  Runner runner;
  float height = 180.0f;  // cm
  DribbleAbilities with_ball;
  KickAbilities kicking;
  uint8_t jump = 0;             // these four: KickView
  uint32_t number = 0;
  int32_t free_kick_style = 0, penalty_style = 0;
  PassHelp help;
  uint8_t place_kicking = 0;    // ability
  uint8_t usual_dribbling = 0, usual_control = 0;  // these three: TrapView
  bool trickster = false;
  uint8_t ball_winning = 40;    // ability 30
  uint8_t aggression = 40;      // ability 31
  bool destroyer = false;       // a playing style of his data (name probable): he goes into tackles that others leave
  uint8_t balance = 40;         // ability 41
  uint8_t offensive_awareness = 40;   // ability 20
  uint8_t defensive_awareness = 40;   // ability 21; it enters the rules of his reaction, too
  KeeperAbilities keeping;
  uint32_t playing_style = 0, computer_styles = 0;   // Abilities has them, a bit each
  int32_t skill_controls = -1;  // SkillView::controls
  RunningStyle running;
  Proportions proportions;
  float size() const { return height / 180.0f; }   // in every rule about distances and heights; Runner::body only where his clips carry him and how fast they play
  Performer performer(const anim::AnimationData& animation, float rate) const { return {animation, runner.body, rate, size(), {running.trunk_with_ball, running.arms_with_ball, running.trunk, running.arms, with_ball.left_footed, number}, proportions}; }
};
inline PlayerSetting::Build build_of(const PlayerTraits& traits) { return {traits.kicking.strength, traits.jump, traits.height}; }

struct PlayerFrame {
  bool touches = false;   // his touch went to the ball: MatchState::kicks has it
  bool missing = false;   // the original does something here that is not ported; he goes on as he was
  bool kick_taken = false;  // he has begun the kick he was asked for, or goes on with it
};

// Moves the player as `order` asks, with or without the ball. `match`: the state of play and the pitch; what concerns the ball is taken from the state.
// `hit`: another player makes him stagger or fall (PlayerContacts::judge); then the rest of the order waits, if his action lets that happen.
PlayerFrame move_player_frame(MatchState& state, int player, const PlayerOrder& order, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting,
                              const StaggerSituation* hit = nullptr);

// What every touch that keeps the ball leaves (0x1406E47A0): whose it is, and the foot drawn anew, which takes two random numbers.
void keep_ball(MatchState& state, const MoveSituation& s, const PlayerTraits& traits, int32_t touch_kind);

// Of a player and of the last touch, what the touches of a frame ask (ball_control.h). The last touch as it is before the players have played the frame.
// shortcut: his number on the pitch stands for his place in the squad; replace it when players are changed during a match.
PlayerAtBall player_at_ball(const MatchState& state, size_t player, const PlayerTraits& traits, const PlayerSetting& setting, float rate);
LastTouch last_touch_of(const MatchState& state);

bool nearest_of_team(const MatchState& state, int32_t player);   // to the ball
int32_t touch_frame(const MatchState& state, size_t player, const anim::AnimationData& animation, float rate);   // of his clip, in which his next touch comes; 0 without one
int32_t shown_touch_frame(const MatchState& state, size_t player, const anim::AnimationData& animation, float rate);   // as the others see it: that of the last touch stays
MoveMatch with_ball(MoveMatch match, const MatchState& state);   // the state of play with what the ball does in this frame
// How he and the players around him stand, for the rules of a movement.
MoveSituation situation(const MatchState& state, int player, const PlayerOrder& order, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting);
bool runs_on(int32_t action);   // somebody in this action is thought to go on as he moves now

// While the players act one after the other, everybody sees the others and whose the ball is as the last frame left them: what one has done waits here until all have acted.
class PlayersInTurn {
 public:
  explicit PlayersInTurn(MatchState& state) : state_(state) {}
  void acted(int player, const MatchState& published);  // after each player's frame
  void all_acted();
 private:
  struct Done { PlayerMovement motion; PlayerBody body; PlayerAction action; };
  MatchState& state_;
  std::array<std::optional<Done>, kPlayers> done_;
  std::optional<BallControl> touched_;   // by the last one of them who touched the ball
};

// What a player does who is given a command, by a user or by the computer, and what one does whom a user steers with a controller. All decide before anybody moves.
// The rest of an order to cross, which needs the ball, the receiver and the game's constants. Other orders stay as they are.
void complete_cross(KickOrder& order, int32_t player, const MatchState& state, const MoveMatch& match, const PlayerSetting& setting);

PlayerDecision command_player(MatchState& state, int player, const PlayerCommand& command, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting);
AskedKick asked_kick(const PlayerCommand& command);   // of a command to kick
// The steps of command_player that the computer's man at the ball takes, too (team_ball_man.cpp). What a command makes him do, but for kicks and skill moves:
PlayerDecision order_without_kick(MatchState& state, int player, const PlayerCommand& command, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting);
// whether a new order to kick takes the place of one that waits; what ends one that waits, beside the kick; whether the kick that it asked for is over, or was broken off;
bool replaces(const PlayerCommand& waiting, const PlayerCommand& next);
bool kick_order_ends(const MatchState& state, int player, int32_t since);
inline bool kick_has_ended(const PlayerAction& now, int32_t kick) { return now.frames <= 1 && now.before == kick && !is_open_play_kick(now.kind); }
// what the owner of the ball does while his order waits, and in the frame before a new order to kick comes (CommandKind::keep);
void go_on_or_not(const MatchState& state, int player, CommandKind kind, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder& asked);
// and how he takes the ball, if he does. `wanted`: where he means to go with it.
void take_ball(MatchState& state, int player, const PlayerCommand& command, const PlayerOrder& wanted, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, PlayerOrder& asked);
PlayerCommand user_command(MatchState& state, int player, const Pad& pad, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting);   // once a frame for each user
PlayerDecision steer_player(MatchState& state, int player, const Pad& pad, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting);
// The same as move_player_frame for what they decided: a command waits until it has been followed.
PlayerFrame follow_command(MatchState& state, int player, const PlayerDecision& decision, const PlayerTraits& traits, const MoveMatch& match, const PlayerSetting& setting, const StaggerSituation* hit = nullptr);

}  // namespace pes::match
