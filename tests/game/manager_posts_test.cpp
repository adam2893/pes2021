// S1e package E: the manager's change of club against the original.
//  1. The day of the move alone. A captured career on 30 June 2022 (Liverpool, Benfica's offer taken) is the input of the port's step and was the input of
//     the original's own code in the emulator (MLDay_TrackerComponentsStep 0x140F67E10 on the full memory image): every field the World holds and
//     the generator must come out equal. Not covered: the scouts, whose block is not in the captured career data (read only).
//  2. A national team beside the club, against the captured career twelve days later.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/manager_offers.h"
#include "ml/manager_posts.h"
#include "ml/ml_day.h"
#include "ml/world_diff.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
using namespace pes::ml;
using pes::competition::Xorshift128;
constexpr uint32_t kBenfica = 0x2FC063;

int g_bad = 0;
void check(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "ok  " : "BAD ", what.c_str()); g_bad += !ok; }

World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  return pes::platform::load_ml_world(e);
}

void show(const WorldDiff& d) {
  for (const FieldStat& f : d.fields)
    if (!f.same()) {
      std::printf("     %s: %zu of %zu equal, %zu / %zu in one only\n", f.field.c_str(), f.equal, f.compared, f.only_ref, f.only_got);
      for (const auto& x : f.examples) std::printf("        %s\n", x.substr(0, 300).c_str());
    }
}

// The loader reads the line-ups of the present club's matches only: those of his old club are in the port's World and not in the reference's.
void same_fields(const World& ref, const World& got, const std::set<std::string>& but) {
  WorldDiff d = compare_worlds(ref, got);
  std::erase_if(d.fields, [&](const FieldStat& f) { return f.field == "match.lineup" || but.contains(f.field); });
  show(d);
  check(std::all_of(d.fields.begin(), d.fields.end(), [](const FieldStat& f) { return f.same(); }), "every other field of the World");
}

void one_step(const std::string& dir, const MlTables& t) {
  World w = load(dir + "s1e/cap/r1_g.bin");
  const World ref = load(dir + "s1e/emu/leave_g.bin");
  Xorshift128 rng, end;
  rng.s = {0x21AAE9C8u, 0x54067EA0u, 0xE18D54FBu, 0xDC830819u};
  end.s = {0x05F5236Du, 0xCB3A849Au, 0xE31F32E0u, 0x4B6C2941u};
  rng.next();  // the scouting day before it
  w.agents.layers_built = true;
  w.manager_offers.clubs.push_back({kBenfica, w.date, w.date});
  check(choose_offer(w, kBenfica), "the offer is taken");
  std::vector<std::string> issues;
  check(manager_offers_leave_day(w, t, w.date, rng, &issues), "the move is made on the day");
  for (const auto& s : issues) check(false, s);
  check(rng.s == end.s, "the generator stands where the original's does");
  same_fields(ref, w, {});
  // Parts of the World that compare_worlds leaves out.
  check(w.messages == ref.messages, "messages");
  int entries = 0, kinds = 0;
  const World after = load(dir + "s1e/cap/r1_j.bin");  // the captured morning after: the emulated run does not choose the training kinds
  check(w.training.size() == ref.training.size() && after.training.size() == ref.training.size(), "size of the training table");
  for (size_t i = 0; i < w.training.size(); ++i) {
    const auto &a = w.training[i], &b = ref.training[i];
    entries += a.ref != b.ref || a.weights != b.weights || a.b103 != b.b103 || a.b104 != b.b104 || a.appearances != b.appearances || a.since_phase != b.since_phase ||
               a.acc != b.acc || a.skill != b.skill;
    const auto it = std::find_if(after.training.begin(), after.training.end(), [&](const auto& e) { return e.ref == a.ref; });
    if (a.ref >> 32 && it != after.training.end()) kinds += a.kind != it->kind || a.style != it->style || a.style_progress != it->style_progress;
  }
  check(!entries, "training entries (" + std::to_string(entries) + " differ)");
  check(!kinds, "training kinds and styles against the next morning (" + std::to_string(kinds) + " differ)");
  int objectives = 0;
  for (size_t i = 0; i < w.objectives.size(); ++i) {
    const auto &a = w.objectives[i], &b = ref.objectives[i];
    objectives += a.state != b.state || a.started != b.started || a.decided != b.decided || a.reg != b.reg || a.team != b.team || a.squad_ref != b.squad_ref ||
                  a.id_bits != b.id_bits || a.news != b.news || a.flag != b.flag || a.bits != b.bits;
  }
  check(!objectives, "objectives (" + std::to_string(objectives) + " differ)");
  const auto &f = w.finance, &g = ref.finance;
  check(f.last_fee == g.last_fee && f.wage_commit == g.wage_commit && f.transfer_snapshot == g.transfer_snapshot && f.headroom == g.headroom && f.rank_pos == g.rank_pos,
        "finance: last fee, wage commitment, snapshot, headroom, rank");
  check(f.ledger.size() == g.ledger.size() && f.pending.size() == g.pending.size(), "finance: ledger and pending signings");
  check(w.streaks.wins == ref.streaks.wins && w.streaks.league_wins == ref.streaks.league_wins && w.streaks.losses == ref.streaks.losses &&
        w.streaks.league_losses == ref.streaks.league_losses, "streaks");
}

// 2. A national team beside the club: Germany's offer of 4 August 2022, taken. The reference is the career's next stop on 16 August.
void national(const std::string& dir, const MlTables& t) {
  World w = load(dir + "s1e/cap/r1_o.bin");
  const World ref = load(dir + "s1e/cap/r1_p.bin");
  Xorshift128 rng;
  const Xorshift128 start = rng;
  constexpr uint32_t kGermany = 0xB4278;
  w.manager_offers.nations.push_back({kGermany, w.date, w.date});
  check(choose_offer(w, kGermany), "the national team's offer is taken");
  std::vector<std::string> issues;
  const uint32_t day = w.date;
  check(manager_offers_leave_day(w, t, day, rng, &issues), "he becomes the national team's manager");
  for (const auto& s : issues) check(false, s);
  check(rng.s == start.s, "without a draw");
  check(w.job.nations == ref.job.nations && w.job.nation_left == ref.job.nation_left && w.job.club_left == ref.job.club_left, "his posts");
  for (size_t i = 0; i < w.job.clubs.size(); ++i)
    check(w.job.clubs[i].team == ref.job.clubs[i].team && w.job.clubs[i].from == ref.job.clubs[i].from && w.job.clubs[i].until == ref.job.clubs[i].until, "club row " + std::to_string(i));
  int users = 0;
  for (size_t i = 0; i < w.teams.size(); ++i) users += w.teams[i].user != ref.teams[i].user;
  check(!users, "teams he manages (" + std::to_string(users) + " differ)");
  int posted = 0, missing = 0;
  for (const auto& m : ref.messages) if ((m.id == 0x30 || m.id == 0x31) && m.date == day) ++posted, missing += std::find(w.messages.begin(), w.messages.end(), m) == w.messages.end();
  check(posted && !missing, "messages of the day (" + std::to_string(posted) + ", " + std::to_string(missing) + " missing)");
}
}  // namespace

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  one_step(std::string(priv) + "/", t);
  national(std::string(priv) + "/", t);
  std::printf("%d bad\n", g_bad);
  return g_bad ? 1 : 0;
}
