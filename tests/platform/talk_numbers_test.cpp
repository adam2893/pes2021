// The numbers of talks in the career program (src/platform/talk_numbers.h): a number stays with its talks until they end, whatever ends beside them.
#include <cstdio>

#include "talk_numbers.h"

using namespace pes::ml::view;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static TalkView talk(TalkKind kind, uint32_t player, uint32_t club) {
  TalkView t;
  t.kind = kind;
  t.player = player;
  t.terms.resize(2);
  t.terms[0].other = club;
  t.terms[1].personal = true;
  return t;
}

int main() {
  pes::platform::TalkNumbers n;
  const TalkView a = talk(TalkKind::Purchase, 10, 1), b = talk(TalkKind::Purchase, 11, 1), c = talk(TalkKind::Purchase, 12, 2);
  const TalkView s = talk(TalkKind::Sale, 20, 3), s2 = talk(TalkKind::Sale, 20, 4);
  n.update({a, b, s, s2});
  CHECK(n.of(0) == 1 && n.of(1) == 2 && n.of(2) == 1 && n.of(3) == 2);  // each kind counts for itself; two clubs may want one player
  n.update({b, s2});
  CHECK(n.of(0) == 2 && n.of(1) == 2);  // the neighbours ended: nothing moves up
  n.update({b, c, s2});
  CHECK(n.of(0) == 2 && n.of(1) == 3 && n.of(2) == 2);  // the freed 1 is not given to others while talks are open
  n.update({c, a, s2});
  CHECK(n.of(0) == 3 && n.of(1) == 4);  // new talks about a player of before are new talks
  n.update({s2});
  n.update({a, s2});
  CHECK(n.of(0) == 1 && n.of(1) == 2);  // none were open: from 1 again
  TalkView settled = b;
  settled.terms.erase(settled.terms.begin());
  n.update({a, b});
  n.update({settled});
  CHECK(n.of(0) == 2);  // the seller's part of a settled purchase goes before the rest
  std::puts(fails ? "FAILED" : "talk_numbers ok");
  return fails != 0;
}
