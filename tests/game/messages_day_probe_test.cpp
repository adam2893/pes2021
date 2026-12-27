// S1d package B, acceptance on captured one-day dump pairs (the 70 pairs of messages_stop_pairs.inc, probes 38-75): the production driver from the before
// dump, with the user's result of the after dump, must post what the game posted. Compared record by record (every field), as
// sets: the messages whose rule reads nothing but the World of the dump. Messages that follow a random draw (injuries, scouts, interest,
// CPU transfers, the growth roll) or the tracker's heap state (0x51, 0x65, 0x6D, 0x76) cannot be replayed from a dump alone; they are
// counted and listed, not judged. Skips (77) without PES_DATA and PES_PRIVATE. Argument: a pair's before dump name, to run that pair only.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/messages.h"
#include "ml/season_run.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
using Message = ml::World::Message;

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static std::string text(const Message& m) {
  char b[200];
  std::snprintf(b, sizeof b, "0x%02x a %llx team %x w28 %x w2a %x w2c %x w30 %x date %x", m.id, (unsigned long long)m.a, m.team, m.w28, m.w2a, m.w2c, m.w30, m.date);
  return b;
}
// ML_DayStep_Outer writes its date to +0x1789478 when it ends: a dump taken on the arrival at a stop does not hold that date's own records yet.
static bool outer_pending(const std::vector<uint8_t>& e, uint32_t date) {
  uint32_t last;
  std::memcpy(&last, e.data() + 0x1789478, sizeof last);
  return last != date;
}
// The records of `now` that `before` does not hold in the same slot, dated on or after `from`.
static std::vector<Message> posted(const std::vector<Message>& before, const std::vector<Message>& now, uint32_t from) {
  std::vector<Message> out;
  for (size_t i = 0; i < now.size(); ++i)
    if (now[i].id != 0xFF && (i >= before.size() || now[i] != before[i]) && !ml::date_before(now[i].date, from)) out.push_back(now[i]);
  return out;
}

int main(int argc, char** argv) {
  const char *priv = std::getenv("PES_PRIVATE"), *data = std::getenv("PES_DATA");
  if (!priv || !data) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  struct Pair { const char* dir; const char* a; const char* b; };
  static const Pair pairs[] = {
#include "messages_stop_pairs.inc"
  };
  static const uint32_t judged[] = {0x18, 0x19, 0x1A, 0x1B, 0x38, 0x46, 0x47, 0x54, 0x56, 0x57, 0x5C, 0x72};
  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  int fails = 0, done = 0;
  struct Count { int both = 0, ours = 0, game = 0; };
  std::map<uint32_t, Count> by_id;
  for (const Pair& p : pairs) {
    if (argc > 1 && std::strcmp(argv[1], p.a) != 0) continue;
    const std::string dir = std::string(priv) + "/" + p.dir + "/";
    const auto ea = slurp(dir + p.a), eb = slurp(dir + p.b);
    if (ea.empty() || eb.empty()) { std::printf("missing %s or %s\n", p.a, p.b); ++fails; continue; }
    ml::World w = platform::load_ml_world(ea);
    const ml::World after = platform::load_ml_world(eb);
    const uint32_t from = w.date;
    const bool before_pending = outer_pending(ea, from), after_pending = outer_pending(eb, after.date);
    std::map<uint32_t, const ml::Match*> results;
    for (const ml::Match& m : after.matches) results[m.record] = &m;
    for (ml::Match& m : w.matches)
      if (!m.recorded && w.user_team() && (m.home == w.user_team()->handle || m.away == w.user_team()->handle))
        if (const auto it = results.find(m.record); it != results.end() && it->second->recorded) {
          m.recorded = true;
          m.fin_done = false;
          m.goals = it->second->goals;
          m.lineup[0] = it->second->lineup[0];
          m.lineup[1] = it->second->lineup[1];
        }
    const std::vector<Message> before = w.messages;
    ml::MlOptions opt = ml::career_options(w);
    competition::Xorshift128 rng;
    rng.s = {1, 2, 3, 4};
    ml::run_until(w, t, rng, after.date, opt);
    std::vector<Message> ours = posted(before, w.messages, from), game = posted(before, after.messages, from);
    for (auto it = ours.begin(); it != ours.end();) {
      const auto g = std::find(game.begin(), game.end(), *it);
      if (g == game.end()) { ++it; continue; }
      ++by_id[it->id].both;
      game.erase(g);
      it = ours.erase(it);
    }
    const auto left = [&](const std::vector<Message>& list, const char* who, int Count::* n) {
      for (const Message& m : list) {
        ++(by_id[m.id].*n);
        const bool position = who[0] == 'o' ? after_pending && m.date == after.date : before_pending && m.date == from;
        const bool judge = !position && std::find(std::begin(judged), std::end(judged), m.id) != std::end(judged);
        if (judge) ++fails;
        if (position && std::find(std::begin(judged), std::end(judged), m.id) != std::end(judged))
          std::printf("     %s %s only, the dump lacks its date's outer step: %s\n", p.a, who, text(m).c_str());
        if (judge || argc > 1 || std::getenv("PES_VERBOSE")) std::printf("%s %s %s only: %s\n", judge ? "FAIL" : "    ", p.a, who, text(m).c_str());
      }
    };
    left(ours, "ours", &Count::ours);
    left(game, "game", &Count::game);
    ++done;
  }
  // The treble (0x5D) in the three careers whose user club won all three competitions: the game's once-a-season flag is set only where the rule holds,
  // and it is set wherever the rule holds and the dump's date has had its outer step on a status-2 day.
  static const char* const treble_dumps[] = {"probe40/edit40_5.bin", "probe40/edit40_6.bin", "probe40/edit40_7.bin", "probe42/edit42_3.bin", "probe42/edit42_4.bin",
                                             "probe42/edit42_8.bin", "probe114/out/edit114_20230502.bin", "probe114/out/edit114_20230613.bin", "probe114/out/edit114_20230628.bin"};
  int held = 0, asked = 0;
  if (argc == 1)
    for (const char* name : treble_dumps) {
      const auto e = slurp(std::string(priv) + "/" + name);
      if (e.empty()) { std::printf("missing %s\n", name); ++fails; continue; }
      ml::World w = platform::load_ml_world(e);
      const bool noted = w.treble_noted, step = !outer_pending(e, w.date) && ml::event_day_status(w, w.date, w.duty_from, w.august_start) == 2;
      w.treble_noted = false;
      for (Message& m : w.messages) ml::message_clear(m);
      ml::messages_outer_day(w, t.competitions, true);
      const auto n = std::count_if(w.messages.begin(), w.messages.end(), [](const Message& m) { return m.id == ml::msg::kTreble; });
      held += w.treble_noted;
      asked += w.treble_noted && step;
      std::printf("treble %s: rule %d, flag %d, asked on its date %d\n", name, w.treble_noted, noted, step);
      if (n != int(w.treble_noted) || (noted && !w.treble_noted) || (w.treble_noted && step && !noted)) { std::printf("FAIL treble %s\n", name); ++fails; }
    }
  if (argc == 1 && (held < 5 || asked < 1)) { std::printf("FAIL treble: the rule held in %d dumps, was asked in %d\n", held, asked); ++fails; }
  std::printf("id    equal ours game\n");
  for (const auto& [id, c] : by_id)
    std::printf("0x%02x %6d %4d %4d%s\n", id, c.both, c.ours, c.game,
                std::find(std::begin(judged), std::end(judged), id) != std::end(judged) ? "" : "  (not judged)");
  std::printf("messages_day_probe: %d pairs, %d failures\n", done, fails);
  return fails ? 1 : 0;
}
