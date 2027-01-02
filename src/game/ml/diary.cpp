#include "ml/diary.h"

#include <array>
#include <cstdlib>

#include "ml/career_view.h"
#include "ml/ml_day_internal.h"
#include "ml/player_card.h"
#include "ml/scenes.h"

namespace pes::ml {
namespace {
using Kind = TextValue::Kind;

struct Arg {
  enum Of : uint8_t { None, Coach, Own, Size, Player, Team, Competition } of = None;
  uint8_t n = 0;
};
constexpr Arg kCoach{Arg::Coach}, kOwn{Arg::Own}, kSize{Arg::Size};
constexpr Arg player(uint8_t n) { return {Arg::Player, n}; }
constexpr Arg team(uint8_t n) { return {Arg::Team, n}; }
constexpr Arg competition(uint8_t n) { return {Arg::Competition, n}; }

constexpr int kElse = -1;   // every answer without a row of its own, and a scene that asks nothing
struct Row { uint8_t first, last; int8_t answer; uint32_t text; std::array<Arg, 3> args = {}; };
constexpr Row kRows[] = {
    {0, 0, kElse, 14877132, {kCoach}}, {0, 0, 1, 14877133, {kCoach}}, {0, 0, 2, 14877134, {team(0), kCoach}}, {1, 1, kElse, 14877138, {kCoach}},
    {1, 1, 1, 14877139, {kCoach}}, {1, 1, 2, 14877137, {kCoach, team(0)}}, {2, 2, kElse, 14877138, {kCoach}}, {2, 2, 1, 14877139, {kCoach}},
    {2, 2, 2, 14877140, {kCoach}}, {3, 3, kElse, 14877141, {kCoach}}, {3, 3, 1, 14877142, {kCoach}}, {3, 3, 2, 14877143, {kCoach}},
    {4, 4, kElse, 14877144, {kCoach}}, {4, 4, 1, 14877145, {kCoach}}, {4, 4, 2, 14877146, {kCoach}}, {5, 5, kElse, 14877147, {kCoach, team(0)}},
    {5, 5, 1, 14877148, {kCoach}}, {5, 5, 2, 14877149, {kCoach}}, {6, 6, kElse, 14877153, {kCoach}}, {6, 6, 1, 14877154, {kCoach}},
    {6, 6, 2, 14877155, {kCoach}}, {7, 15, kElse, 14876977, {kCoach}}, {16, 16, kElse, 14876978, {kCoach}}, {17, 17, kElse, 14876979, {kCoach}},
    {18, 18, kElse, 14876980, {}}, {19, 19, kElse, 14876981, {competition(0), kCoach}}, {20, 20, kElse, 14876978, {kCoach}}, {21, 23, kElse, 14876980, {}},
    {24, 24, kElse, 14876982, {}}, {25, 25, kElse, 14876983, {kCoach}}, {26, 27, kElse, 14876980, {}}, {28, 28, kElse, 14876982, {}},
    {29, 29, kElse, 14876984, {kCoach}}, {30, 30, kElse, 14876985, {kCoach}}, {31, 31, kElse, 14876986, {kCoach}}, {32, 32, kElse, 14876987, {kCoach}},
    {33, 33, kElse, 14876988, {kCoach}}, {34, 34, kElse, 14877064, {player(0)}}, {35, 35, kElse, 14877065, {player(0)}},
    {37, 37, kElse, 14877067, {player(0)}}, {38, 38, kElse, 14877068, {player(0)}}, {39, 39, kElse, 14877069, {player(0)}},
    {41, 41, kElse, 14877200, {player(0), kCoach}}, {41, 41, 1, 14877081, {kCoach, player(0)}}, {41, 41, 2, 14877082, {kCoach}},
    {43, 44, kElse, 14877089, {kCoach}}, {43, 44, 1, 14877090, {kCoach}}, {43, 44, 2, 14877091, {kCoach}}, {46, 46, kElse, 14877095, {player(0)}},
    {47, 47, kElse, 14877096, {player(0), kCoach}}, {48, 48, kElse, 14877097, {team(0)}}, {49, 49, kElse, 14877098, {team(1)}},
    {50, 50, kElse, 14877099, {team(0), team(1)}}, {52, 52, kElse, 14877101, {team(0)}}, {53, 53, kElse, 14877102, {team(0)}},
    {55, 55, kElse, 14877104, {team(0)}}, {57, 57, kElse, 14877106, {team(0), kCoach}}, {58, 58, kElse, 14877046, {team(0), player(0)}},
    {59, 59, kElse, 14877047, {kCoach}}, {60, 60, kElse, 14877048, {team(0), kCoach}}, {62, 62, kElse, 14877052, {player(0), kCoach}},
    {62, 62, 1, 14877053, {kCoach, team(0)}}, {62, 62, 2, 14877054, {kCoach}}, {63, 63, kElse, 14877055, {kCoach}}, {63, 63, 1, 14877056, {player(0), kCoach}},
    {63, 63, 2, 14877057, {kCoach}}, {64, 64, kElse, 14877058, {kCoach}}, {64, 64, 1, 14877059, {kCoach}}, {64, 64, 2, 14877060, {}},
    {65, 65, kElse, 14877061, {kCoach}}, {65, 65, 1, 14877062, {kCoach}}, {65, 65, 2, 14877063, {kCoach}}, {66, 66, kElse, 14877125, {player(0)}},
    {67, 67, kElse, 14877126, {player(0), team(1)}}, {68, 68, kElse, 14877127, {player(0)}}, {69, 69, kElse, 14877128, {player(0)}},
    {70, 70, kElse, 14877129, {player(0)}}, {71, 71, kElse, 14877118, {player(0), team(0)}}, {72, 72, kElse, 14877119, {kOwn}},
    {74, 74, kElse, 14877121, {player(0), team(0)}}, {75, 75, kElse, 14877113, {player(0)}}, {76, 76, kElse, 14877114, {team(0), player(0)}},
    {77, 77, kElse, 14877115, {player(0)}}, {78, 78, kElse, 14877116, {player(0), team(0)}}, {79, 79, kElse, 14877117, {player(0)}},
    {80, 80, kElse, 14877122, {team(0), player(0)}}, {81, 81, kElse, 14877123, {team(0), player(0)}}, {82, 82, kElse, 14877124, {player(0)}},
    {83, 83, kElse, 14877130, {player(0), team(1)}}, {84, 84, kElse, 14877131, {player(0), team(0)}}, {85, 85, kElse, 14876989, {}},
    {86, 86, kElse, 14876990, {}}, {88, 88, kElse, 14876992, {}}, {89, 89, kElse, 14876993, {}}, {90, 90, kElse, 14876994, {kCoach}},
    {90, 90, 1, 14876995, {kCoach}}, {90, 90, 2, 14876996, {player(0), player(1), kCoach}}, {91, 91, kElse, 14876997, {kCoach}}, {91, 91, 1, 14876998, {kCoach}},
    {91, 91, 2, 14876999, {kCoach}}, {92, 92, kElse, 14877000, {}}, {92, 92, 1, 14877001, {kCoach}}, {92, 92, 2, 14877002, {team(2), kCoach}},
    {93, 93, kElse, 14877003, {kCoach}}, {93, 93, 1, 14877004, {kCoach}}, {93, 93, 2, 14877005, {team(0), kCoach}}, {95, 95, kElse, 14877009, {kOwn}},
    {96, 96, kElse, 14877010, {kOwn}}, {97, 97, kElse, 14877011, {kOwn, team(0)}}, {100, 100, kElse, 14877014, {}}, {101, 101, kElse, 14877015, {team(1)}},
    {102, 102, kElse, 14877016, {kSize}}, {103, 103, kElse, 14877017, {}}, {104, 104, kElse, 14877018, {}}, {105, 105, kElse, 14877019, {kOwn}},
    {106, 106, kElse, 14877020, {kOwn}}, {107, 107, kElse, 14877021, {kOwn, team(0)}}, {108, 108, kElse, 14876990, {}}, {109, 109, kElse, 14877022, {kCoach}},
    {109, 109, 1, 14877023, {kCoach}}, {109, 109, 2, 14877024, {team(0), kCoach}}, {110, 110, kElse, 14877025, {kCoach}}, {110, 110, 1, 14877026, {kCoach}},
    {110, 110, 2, 14877027, {}}, {111, 111, kElse, 14877028, {kCoach}}, {111, 111, 1, 14877029, {kCoach}}, {111, 111, 2, 14877030, {kCoach}},
    {112, 112, kElse, 14877031, {kCoach}}, {112, 112, 1, 14877032, {kCoach}}, {112, 112, 2, 14877033, {kCoach}}, {113, 113, kElse, 14877034, {}},
    {113, 113, 1, 14877035, {}}, {113, 113, 2, 14877036, {}}, {117, 117, kElse, 14877071, {kCoach}}, {117, 117, 1, 14877072, {kCoach}},
    {117, 117, 2, 14877073, {kCoach}}, {118, 118, kElse, 14877074, {player(0), kCoach}}, {118, 118, 1, 14877075, {kCoach}}, {118, 118, 2, 14877076, {kCoach}},
    {119, 119, kElse, 14877077, {kCoach}}, {119, 119, 1, 14877078, {kCoach}}, {119, 119, 2, 14877079, {kCoach}}, {149, 149, kElse, 14877108, {kCoach}},
    {150, 150, kElse, 14877109, {kCoach}}, {151, 151, kElse, 14877110, {}}, {152, 152, kElse, 14877111, {kCoach, competition(0)}},
    {153, 153, kElse, 14877112, {kCoach}}};

const Row* row_of(int scene, uint32_t answer) {
  const Row* found = nullptr;
  for (const Row& r : kRows)
    if (scene >= r.first && scene <= r.last && (r.answer == kElse || uint32_t(r.answer) == answer)) found = &r;   // an answer's own row stands behind the common one
  return found;
}

TextValue value(const World& w, const SceneRecord& r, const std::array<uint16_t, 3>& competitions, const Arg& a) {
  switch (a.of) {
    case Arg::Coach: return {Kind::Coach, 0};
    case Arg::Own: return {Kind::Team, w.manager_club};
    case Arg::Size: return {Kind::Number, uint64_t(std::abs(int64_t(r.values[0])))};
    case Arg::Player: return {Kind::Player, r.players[a.n]};
    case Arg::Team: return {Kind::Team, r.teams[a.n]};
    case Arg::Competition: return {Kind::Competition, competitions[a.n]};
    case Arg::None: break;
  }
  return {};
}

// One of them by chance; with two or more the last is never taken (the original draws below the count less one).
std::optional<uint32_t> one_of(const std::vector<uint32_t>& players, pes::competition::Xorshift128& draws) {
  if (players.empty()) return {};
  return players[draws.below(uint32_t(players.size() - 1))];
}

TextLine remark(const World& w, const Team& club, pes::competition::Xorshift128& draws) {
  constexpr uint32_t kRank = 14877190, kFanClub = 14877191, kBond = 14877192, kInSync = 14877193;
  // The styles in attack and defence of the tactics for attacking and for defending, and the words of their two values.
  struct Style { uint32_t text; size_t block, flag; std::array<uint32_t, 2> words; };
  static constexpr std::array<uint32_t, 2> kAttack{3997812, 3997782}, kDefence{3997820, 3997774};
  static constexpr std::array<Style, 4> kStyles{{{14877194, 0, 0, kAttack}, {14877195, 0, 4, kDefence}, {14877196, 1, 0, kAttack}, {14877197, 1, 4, kDefence}}};
  constexpr int kBondPhase = 2, kCloseFrom = 80;
  const TextValue coach{Kind::Coach, 0}, own{Kind::Team, club.handle};
  for (;;) {
    const uint32_t which = draws.below(8);
    if (which == 0) return {kRank, {own, {Kind::Number, uint64_t(view::club_rank(w, club.handle))}}};
    if (which == 1) return {kFanClub, {own, {Kind::Number, uint64_t(w.finance.fans)}}};
    if (which >= 4) {
      const Style& s = kStyles[which - 4];
      return {s.text, {coach, {Kind::Text, s.words[club.tactics.blocks[s.block].flag(s.flag) != 0]}}};
    }
    std::vector<uint32_t> close;
    for (const uint32_t p : club.roster)
      if (which == 2 ? w.dev[p].phase == kBondPhase : view::affection_of(w, p) >= kCloseFrom) close.push_back(p);
    if (const auto p = one_of(close, draws)) return {which == 2 ? kBond : kInSync, {coach, {Kind::Player, uint64_t(w.players[*p].id30) << 32 | *p}}};
  }
}
}  // namespace

std::optional<TextLine> diary_line(const World& w, const MlTables& t, pes::competition::Xorshift128& draws) {
  constexpr uint32_t kBump = 14877188, kSurge = 14877189;
  if (w.last_scene >= 0 && size_t(w.last_scene) < w.scenes.size()) {
    const SceneRecord& r = w.scenes[size_t(w.last_scene)];
    if (const Row* row = r.date == w.date ? row_of(w.last_scene, r.answer) : nullptr) {
      TextLine out{row->text, {}};
      const auto competitions = scene_competitions(w, t, w.last_scene, r);
      for (const Arg& a : row->args) if (a.of != Arg::None) out.values.push_back(value(w, r, competitions, a));
      return out;
    }
  }
  const Team* club = detail::club_job_team(w);
  if (!club) return {};
  const int64_t gained = int64_t(w.followers.total) - int64_t(w.followers.previous);
  if (gained >= 100) return TextLine{gained >= 500 ? kSurge : kBump, {{Kind::Team, club->handle}}};
  return remark(w, *club, draws);
}

}  // namespace pes::ml
