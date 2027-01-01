#include "match/keeper_penalty.h"

#include <cmath>

#include "match/action_groups.h"
#include "match/match_random.h"

namespace pes::match {
namespace {

constexpr int32_t kShot = 5, kTakesPenalty = 54;   // a kind of touch; BoardPlayer::action
constexpr float kBeside = 1.2f;                    // metres from him to where the ball comes: nearer he need not go there

Vec3 a_metre_aside(Vec3 place, int32_t side) {
  go(place, static_cast<float>(side) * 180.0f, 1.0f);
  return place;
}

// Where does the ball really go? He looks once the shot has been on its way for more than two frames.
void looks_again(const KeeperMindView& v, SaveWays& ways, KeeperDecision& d) {
  const MatchBoard& b = v.asks.board;
  const BoardPlayer& he = b.players[static_cast<size_t>(v.asks.player)];
  const int32_t last = crosses_line(b).value_or(static_cast<int32_t>(b.rate * 1.1f));
  const auto since = static_cast<float>(b.frame - v.touch.frame);
  const bool aside = std::fabs(b.ball.point(last).position.z - he.place.z) >= kBeside;
  if (aside && (v.asks.steered || since <= b.rate * 0.2f)) return;
  const SavePlan& plan = ways.plan(last, false);
  if (plan.catching.settled) {
    d.task = KeeperTask::catches, d.frame = plan.catching.frame & 0xFF;
    d.close = plan.catching.close, d.other_close = plan.catching.other_close;
    return;
  }
  if (plan.catching.frame >= 0) return;
  int32_t frame = 0;
  if (!aside || since > b.rate * 0.25f) {
    const auto way = ways.blocks_late();
    if (way.can) {
      d.task = KeeperTask::blocks_late, d.frame = way.frame & 0xFF;
      d.close = way.close, d.late = way.block;
      return;
    }
    frame = way.frame;
  }
  if (aside ? ways.sees_off(true, 0) : ways.sees_off(false, frame & 0xFF)) d.task = KeeperTask::sees_off;
}

}  // namespace

bool taker_shows_side(const MatchBoard& b) {
  if (!is_player(b.restart.taker)) return false;
  const BoardPlayer& taker = b.players[static_cast<size_t>(b.restart.taker)];
  return taker.action == kTakesPenalty && taker.touch >= taker.played && 14 * static_cast<int32_t>(b.rate) / 48 == taker.touch - taker.played;
}

void decide_at_penalty(const KeeperMindView& v, bool helped, SaveWays& ways, PenaltyGuess& guess, MatchRandom& random, KeeperDecision& d) {
  const MatchBoard& b = v.asks.board;
  const BoardPlayer& he = b.players[static_cast<size_t>(v.asks.player)];
  if (d.task == KeeperTask::none || d.task == KeeperTask::blocks_late || d.task == KeeperTask::saving_move || d.task == KeeperTask::sees_off) d.task = KeeperTask::keeps_place;
  const auto since = static_cast<uint32_t>(b.frame - v.touch.frame);
  if (!helped) {
    if (v.touch.kind == kShot && since >= 2) {
      if (guess.side != PenaltyGuess::kStays) {
        const bool his = ways.has_it_there(static_cast<float>(guess.side) * 180.0f);
        d.task = his ? KeeperTask::catches : KeeperTask::deflects;
        if (!his) guess.towards = a_metre_aside(he.place, guess.side);
      }
    } else if (taker_shows_side(b)) {
      guess.side = random.share_of(3);
      d.task = KeeperTask::ready;
      if (guess.side == PenaltyGuess::kStays) guess.towards.y = -1.0f;
      else guess.towards = a_metre_aside(he.place, guess.side);
      return;
    }
  }
  if (saves_or_picks_up(he.action) || saves_or_picks_up(v.asks.asked_action)) return;
  if (d.task == KeeperTask::keeps_place && v.touch.kind == kShot && since > 2) looks_again(v, ways, d);
  if (v.touch.restart != kPenaltyRestart) {
    decide_save(v.asks, ways, d);
    if (d.task == KeeperTask::none) d.task = KeeperTask::saving_move;
  }
  if (taker_shows_side(b)) d.task = KeeperTask::ready, guess.towards.y = -1.0f;
}

}  // namespace pes::match
