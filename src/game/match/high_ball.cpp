#include "match/high_ball.h"

#include <algorithm>

#include "match/action_groups.h"
#include "match/next_play.h"

namespace pes::match {
namespace {

constexpr int32_t kLast = BallPath::kPoints - 1;
float over(const BoardPlayer& he) { return static_cast<float>(he.height_cm) * 0.01f / 1.8f * kBodyHeights[11]; }

}  // namespace

bool stays_high(const MatchBoard& board, int32_t player) {
  const float above = over(board.players.at(static_cast<size_t>(player))) + 0.1f;
  const auto second = static_cast<int32_t>(board.rate), last = static_cast<int32_t>(board.rate * 1.1f);
  for (int32_t n = 0; board.ball.point(n).position.y <= above;) {
    if ((n += second / 6) > last) return false;
  }
  return true;
}

int32_t frames_down(const MatchBoard& board, int32_t player) {
  const float above = over(board.players.at(static_cast<size_t>(player)));
  const auto height = [&](int32_t n) { return board.ball.point(n).position.y; };
  if (board.ball.step(0, board.rate).y <= 0.0f || height(0) > above) {
    int32_t n = 0;
    while (n < kLast && !(height(n) < above)) ++n;
    return n;
  }
  for (int32_t n = 0; n <= kLast; ++n) if (!(height(n) > above) && !(board.ball.step(n, board.rate).y >= 0.0f)) return n;
  return 0;
}

bool high_ball(const MatchBoard& board, int32_t player) {
  int32_t who = board.others_of(player)[0].player;
  const int32_t mate = board.arrivals[static_cast<size_t>(side_of(player))][0].player;
  const auto soon = [&](int32_t p) { return board.players[static_cast<size_t>(p)].soon; };
  int32_t first = is_player(who) ? soon(who) : 1000;
  if (is_player(mate) && first > soon(mate)) first = soon(mate), who = mate;
  if (!is_player(who)) return false;
  const BoardPlayer& o = board.players[static_cast<size_t>(who)];
  const int32_t n = at_the_ball(o.action) && o.touch != 0 && o.played <= o.touch ? std::min(o.touch - o.played, kLast) : frames_to_pass(board.ball, board.next_place);
  const float size = static_cast<float>(o.height_cm) / 180.0f;
  if (board.ball.point(n).position.y > (kBodyHeights[7] * size + kBodyHeights[6] * size) * 0.5f) return true;
  if (static_cast<float>(first) > static_cast<float>(static_cast<int32_t>(board.rate)) * 0.4f + static_cast<float>(frames_down(board, player))) return false;
  return stays_high(board, player);
}

}  // namespace pes::match
