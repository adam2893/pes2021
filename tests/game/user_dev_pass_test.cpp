// B10 step 5: the user-team development pass (ml/user_dev_pass.h). Acceptance criteria, written before the run:
//  1. add_progress: below the cap progress += delta (negative clamps at 0); at the cap edge a player outside the manager's club gets
//     0xFF, one inside without a table entry or with +0x10C < 100 gets 0xFE; 0xFF stays.
//  2. Captures (needs PES_PRIVATE and PES_DATA): every one-day dump pair of probes 38, 40, 42, 43, 44, 45, the pass run on the day being
//     finished (dump k's date) over dump k+1's World with the user club's dev bytes of dump k (progress of dump k+1 on user-match days,
//     whose match flow awards come first): pairs, phase and bucket exact for every user-club player-day; progress differs on exactly the
//     six known player-days (private-reference/b10/notes.md: one gate-A tie order, probe 42 day 180 p302; five +2 jumps from another
//     writer on non-match days). Any other difference fails.
//  3. Message kRoleChanged: none of those days has one, in the game or here. In probes 46, 51 and 77 the store holds four: with the player's role of the dump
//     before and his lock open, the pass of the record's date posts the same record, and only for that player.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <tuple>

#include "ml/calendar.h"
#include "ml/messages.h"
#include "ml/user_dev_pass.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  // 1.
  {
    pes::ml::World w;
    w.players.resize(2);
    w.dev.resize(2);
    w.players[0].team0 = 0xFFFFFFFFu;
    w.dev[0].progress = 10;
    pes::ml::add_progress(w, 0, 1);
    CHECK(w.dev[0].progress == 11);
    pes::ml::add_progress(w, 0, -20);
    CHECK(w.dev[0].progress == 0);
    w.dev[0].progress = 0xFE;
    pes::ml::add_progress(w, 0, 1);  // no manager's club: outside it
    CHECK(w.dev[0].progress == 0xFF);
    pes::ml::add_progress(w, 0, 1);
    CHECK(w.dev[0].progress == 0xFF);
  }
  const char* priv = std::getenv("PES_PRIVATE");
  const char* data = std::getenv("PES_DATA");
  if (!priv || !data) {
    std::printf("PES_PRIVATE / PES_DATA not set: capture checks skipped\n");
    return 77;
  }
  // 2.
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const std::set<std::tuple<int, int, uint32_t>> known = {{42, 180, 302}, {42, 184, 333}, {42, 185, 330}, {42, 188, 327},
                                                          {43, 226, 294}, {45, 361, 325}};
  long player_days = 0, bad = 0, known_seen = 0, role_records = 0;
  const auto role_changes = [](const pes::ml::World& w) {
    std::vector<pes::ml::World::Message> r;
    for (const auto& m : w.messages) if (m.id == pes::ml::msg::kRoleChanged) r.push_back(m);
    return r;
  };
  for (int p : {38, 40, 42, 43, 44, 45}) {
    pes::ml::World w0;
    bool have = false;
    for (int k = 1; k <= 60; ++k) {
      const auto e = slurp(std::string(priv) + "/probe" + std::to_string(p) + "/edit" + std::to_string(p) + "_" + std::to_string(k) + ".bin");
      if (e.empty()) continue;
      pes::ml::World w1 = pes::platform::load_ml_world(e);
      if (have && (w1.day == w0.day + 1 || (w1.day == 0 && w0.day == 364))) {
        pes::ml::World h = w1;
        h.date = w0.date;
        h.day = w0.day;
        bool match_day = false;
        for (const auto& m : w1.matches) {
          const auto *a = w1.team_of(m.home), *b = w1.team_of(m.away);
          if (m.date == h.date && a && b && (a->user || b->user)) match_day = true;
        }
        for (size_t i = 0; i < h.dev.size(); ++i) {
          if (!h.dev[i].user_club) continue;
          h.dev[i].pairs = w0.dev[i].pairs;
          h.dev[i].phase = w0.dev[i].phase;
          h.dev[i].bucket = w0.dev[i].bucket;
          h.dev[i].progress = match_day ? w1.dev[i].progress : w0.dev[i].progress;
        }
        for (size_t s = 0; s < h.training.size() && s < w0.training.size(); ++s)
          if (h.training[s].since_phase == 0 && w0.training[s].ref == h.training[s].ref) h.training[s].since_phase = w0.training[s].since_phase;
        pes::ml::user_dev_pass(h, t);
        role_records += long(role_changes(h).size() + role_changes(w1).size());
        for (size_t i = 0; i < h.dev.size(); ++i) {
          if (!h.dev[i].user_club || !w0.dev[i].user_club) continue;
          ++player_days;
          const auto &o = h.dev[i], &g = w1.dev[i];
          const bool prog = !match_day && o.progress != g.progress;
          if (o.pairs != g.pairs || o.phase != g.phase || o.bucket != g.bucket) {
            std::printf("probe %d day %d p%zu: pairs/phase/bucket differ\n", p, h.day, i);
            ++bad;
          } else if (prog) {
            if (known.count({p, h.day, uint32_t(i)})) { ++known_seen; continue; }
            std::printf("probe %d day %d p%zu: progress %d, game %d\n", p, h.day, i, o.progress, g.progress);
            ++bad;
          }
        }
      }
      w0 = std::move(w1);
      have = true;
    }
  }
  std::printf("user-club player-days %ld, unexplained differences %ld, known progress differences %ld of %zu\n", player_days, bad,
              known_seen, known.size());
  CHECK(player_days == 3728 && bad == 0 && known_seen == long(known.size()) && role_records == 0);
  // 3.
  int roles = 0;
  for (const auto& [before, after] : {std::pair{"/probe46/edit46_1.bin", "/probe46/edit46_2.bin"}, std::pair{"/probe51/edit51_1.bin", "/probe51/edit51_2.bin"},
                                      std::pair{"/probe77/cap/edit77_3.bin", "/probe77/cap/edit77_4.bin"}}) {
    const auto a = slurp(std::string(priv) + before), b = slurp(std::string(priv) + after);
    CHECK(!a.empty() && !b.empty());
    if (a.empty() || b.empty()) continue;
    const pes::ml::World w0 = pes::platform::load_ml_world(a), w1 = pes::platform::load_ml_world(b);
    for (const auto& record : role_changes(w1)) {
      const auto player = uint32_t(record.a & 0xFFFF);
      pes::ml::World h = w1;
      for (auto& m : h.messages) if (m.id == pes::ml::msg::kRoleChanged) pes::ml::message_clear(m);
      h.date = record.date;
      h.day = pes::ml::calendar_row(record.date);
      h.dev[player].phase = w0.dev[player].phase;
      for (auto& e : h.training) if (e.ref == record.a) e.since_phase = 15;
      pes::ml::user_dev_pass(h, t);
      const auto posted = role_changes(h);
      CHECK(posted.size() == 1 && posted[0] == record && w0.dev[player].phase != record.w28);
      ++roles;
    }
  }
  CHECK(roles == 4);
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}
