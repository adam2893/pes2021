#include "match/hands_law.h"

#include <cmath>

#include "match/match_board.h"

namespace pes::match {
namespace {

constexpr int32_t kLetGo = 8, kDeflection = 13, kBlocked = 14, kKind16 = 16;   // kinds of touch; the meanings of the last three are probable or not established

// Feet, shins, thighs. 0x1404C8D70
constexpr bool foot_or_leg(int32_t part) { return part == 2 || part == 3 || part == 5 || part == 6 || part == 13 || part == 14 || part == 17 || part == 18; }

// Nothing: it stays as it was. All that is remembered of the ball is his own.
std::optional<bool> may_handle(const HandsLaw& s) {
  if (!s.no_steps && (s.place.x >= 0.0f) == (s.attack_side > 0.0f)) return false;   // in the other half
  for (const BallHistory::Touch& touch : s.history.touches) {
    const bool oldest = &touch == &s.history.touches.back();
    if (touch.player == s.keeper) {
      if (touch.kind == kKind16) return false;
    } else if (touch.kind != kBlocked) {
      if (!is_player(touch.player) || side_of(touch.player) != side_of(s.keeper)) return true;
      if (touch.kind != kDeflection) {
        if (touch.kind == kKind16 || (touch.kind >= 1 && touch.kind <= 7 && foot_or_leg(touch.part))) return false;
        return oldest && touch.kind >= 1 && touch.kind <= 7 ? std::nullopt : std::optional(true);
      }
      if (!oldest && !foot_or_leg(touch.part)) return true;
    }
    if (oldest) return std::nullopt;
  }
  return false;
}

}  // namespace

void judge_hands(HandsAllowed& allowed, const HandsLaw& s) {
  const BallHistory::Touch& last = s.history.touches[0];
  if (is_player(last.player)) {
    if (last.kind == kLetGo && side_of(last.player) == side_of(s.keeper) && allowed.let_go == kNoPlayer) allowed.let_go = last.player;
    if (allowed.let_go != last.player || s.phase == 3 || last.kind == kKind16) allowed.let_go = kNoPlayer;
  }
  const std::optional<bool> may = allowed.let_go != kNoPlayer ? false : may_handle(s);
  if (!may) return;
  allowed.handles = *may;
  allowed.picks_up = *may && (s.no_steps || (-s.attack_side * s.ball.x > s.pitch.penalty_area_x && s.pitch.penalty_area_half_width > std::fabs(s.ball.z)));
}

}  // namespace pes::match
