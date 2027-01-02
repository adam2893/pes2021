// Where a player meets a ball that is not his: the first place on its way that he reaches in time and can play it at. While an opponent has the ball, its way is where that opponent
// is thought to take it.
// Source: PES2021.exe 1.01.00, 0x140677700 with 0x140676F40, 0x140677580, 0x140678F10, 0x140679170, 0x140676B50, 0x140678990, 0x1406792A0, 0x140679470, 0x140679D00 and 0x140A4EB80;
// 0x14092ED30 asks it (when, for whom and what is kept).
// fidelity: equal to the original's function (ball_meeting_check.py) for given run times, which reach_time.h tells.
#pragma once

#include <array>
#include <optional>

#include "match/match_board.h"

namespace pes::match {

// How long a player runs to a place, in seconds; none: he or the place is too far from the pitch.
class RunTimes {
 public:
  virtual ~RunTimes() = default;
  virtual std::optional<float> seconds_to(const Vec3& place, int32_t pace) = 0;
};

// How the ball comes to where he meets it. The numbers are the original's.
enum class BallSource : int32_t {
  on_its_own = 0,
  with_runner = 2,        // an opponent goes on with it
  kicked_past = 3,        // an opponent is about to kick it
  with_late_skill = 4,    // out of a skill move that he sees through
  with_skill = 5,
  to_his_action = 6,      // he traps, kicks or stops it already
};

// Up to where he can play a ball that comes so. 0x140A4EB80
namespace ball_height { enum : int32_t { low = 0, lower_half = 1, hip = 2, chest = 3, head = 4, over_head = 5, jump = 6, high_jump = 7, hands = 8 }; }
float plays_up_to(const BoardPlayer& player, int32_t height);   // metres

struct BallMeeting {
  bool found = false;             // false: he never gets to it, and the place is the end of its way
  bool with_opponent = false;     // an opponent has it
  bool sees_skill = false;        // and does a skill move that he sees through
  BallSource how = BallSource::to_his_action;
  int32_t frames = 0;             // until the ball is there
  Vec3 place;
};

// What the rule needs beyond the picture of the pitch.
struct BallMeetingView {
  const MatchBoard& board;
  int32_t player = 0;
  int32_t reacts_in = 0;                     // frames until he has seen the last touch
  int32_t holder = kNoPlayer;                // who has the ball or is about to have it, NextPlay::holder
  std::array<int32_t, 2> first{kNoPlayer, kNoPlayer}, goalkeepers{kNoPlayer, kNoPlayer};   // first: of each side at the ball
  std::array<float, 2> attack_side{1.0f, -1.0f};
  int32_t side_has = 2;                      // BallHistory::side
  int32_t plays_next = kNoPlayer;            // NextPlay::player
  // The last touch.
  int32_t touch_kind = 0, since = 0;         // MoveMatch::touch_kind; frames ago
  int32_t touch_restart = 0;                 // of which restart it was (2: the ball may come from beside the pitch)
  int32_t pass_kind = 0;                     // of a pass: 3 and 4 are high ones
  int32_t receiver = kNoPlayer;              // whom it was meant for; where to: KickNote::second
  // What the side's plan has for him.
  bool sent_to_ball = false;                 // tactics' work 58
  std::array<int32_t, 22> looks_after = nobody();   // whom of the other side each player is to look after
  bool closes_down = false;                  // one of the four who go at the man with the ball
  // What he had in mind so far.
  Vec3 before;                               // the answer of the last time, for the same pace
  BallSource how_before = BallSource::on_its_own;   // for the highest pace
  int32_t plan = 0;                          // what he means to do with the ball (the original's number: 18, 22 and 24 head it, 21 and 25 something high; probable)
  bool waits_low = false;                    // state 3 of a player who goes for the ball; meaning not established
  float goes_on = 0;                         // a way that he has begun to go and keeps for a moment; 0 or less: none
  Vec3 stop_offset;                          // how far he comes with a stop
  bool hands = false;                        // a goalkeeper who may take it with them
  int32_t trap_frames = 0, tackle_frames = 0;   // that the ball is away at least to be trapped, or tackled for: TrapRules::soonest(), soonest_tackle()
  std::array<int32_t, 22> soon{};            // frames until each player can have the ball, of the last time he was asked; a large number for one who does not play
  // The opponent with the ball.
  int32_t pace = 0;                          // that he is sent at, WayPlan
  bool has_way = true;                       // he is sent somewhere
  std::optional<float> skill_turn;           // where to a skill move is going to turn him, degrees
  bool skill_shown = false;                  // it cannot be hidden any more

  static constexpr std::array<int32_t, 22> nobody() {
    std::array<int32_t, 22> all{};
    all.fill(kNoPlayer);
    return all;
  }
};

// `pace` 1 to 4; `not_before`: frames.
BallMeeting meets(const BallMeetingView& v, RunTimes& runs, int32_t pace, int32_t not_before);

}  // namespace pes::match
