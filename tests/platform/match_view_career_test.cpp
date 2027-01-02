// The players of a real career in the match engine's test view: they have the body the original's record of them has, each of the eleven moves off after he
// is taken over in the middle of play, and gets a ball back that he kicked away. Found in the play test of 28 December 2026: the career handed over a
// height of 0, for which every ball is too high to play. Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "match/pitch_math.h"
#include "match/setup_teams.h"
#include "match_view.h"
#include "ml/career_view.h"
#include "ml/match_exchange.h"
#include "pc/career_files.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "practice.h"

using namespace pes::platform;
namespace view = pes::ml::view;

static int fails = 0;
static void expect(bool ok, const std::string& what) {
  if (!ok && ++fails < 20) std::printf("FAIL %s\n", what.c_str());
}

namespace {

// As Player_GetField reads them from the captured record.
void bodies(const std::vector<uint8_t>& capture, const pes::ml::World& w, const pes::ml::MlTables& t) {
  constexpr size_t kRecord = 0x17C;
  size_t seen = 0;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    if (!view::exists(w, i)) continue;
    const auto word = [&](size_t k) { uint32_t v; std::memcpy(&v, &capture[i * kRecord + 4 * k], 4); return v; };
    const auto byte = [&](size_t k) { return int(capture[i * kRecord + k]); };
    const std::pair<int, int> record[] = {{42, int(word(0) >> 31)}, {43, int(word(5) >> 31)}, {46, byte(0)}, {47, byte(1)}, {49, int(word(8) >> 26 & 3)}, {50, int(word(8) >> 28 & 3)},
                                          {51, byte(30) & 7}, {52, int(word(2) >> 28)}, {53, int(word(7) >> 19 & 7)}, {54, int(word(3) >> 28)}, {55, int(word(7) >> 6 & 31)},
                                          {56, int(word(7) >> 22 & 7)}, {57, int(word(4) >> 28)}, {58, byte(2)}};
    const auto fields = view::player_view(w, t.development, i).fields;
    for (const auto& [field, value] : record) expect(fields[size_t(field)] == value, "player " + std::to_string(i) + ", field " + std::to_string(field));
    ++seen;
  }
  expect(seen > 10000, "players compared: " + std::to_string(seen));
}

void steering(const std::string& data, const ViewedMatch& match) {
  const auto& eleven = match.eleven();
  const auto practice = std::make_unique<Practice>(data, eleven[match.first()].traits, 1);
  const auto& state = practice->state();
  const auto him = [&] { return state.motion[Practice::kPlayer].position; };
  const auto frame = [&](uint32_t buttons, float direction) { return practice->frame({buttons, {Stick{direction, 1.0f}, Stick{}}}); };
  for (size_t n = 0; n < eleven.size(); ++n) {
    const std::string who = "player " + std::to_string(n);
    take_over(*practice, eleven[(n + 10) % eleven.size()]);
    for (int k = 0; k < 60; ++k) frame(k > 5 && k < 18 ? uint32_t(Pad::short_pass) : 0u, 90);   // the one before him has just passed
    take_over(*practice, eleven[n]);
    const auto from = him();
    const float up_field = from.x > 0 ? 270.0f : 90.0f;   // so that no ball leaves the pitch, where nobody follows it
    for (int k = 0; k < 108; ++k) expect(!frame(0, up_field).missing, who + ": something not ported");
    expect(std::hypot(him().x - from.x, him().z - from.z) > 3, who + " does not move off");
    for (int k = 0; k < 10; ++k) frame(Pad::short_pass, up_field);
    bool gone = false, back = false;
    float direction = up_field;
    for (int k = 0; k < 1200 && !back; ++k) {
      const auto& ball = state.ball.now.position;
      if (k % 12 == 0) direction = 45 * std::round(pes::math::wrapped_degrees(std::atan2(ball.x - him().x, ball.z - him().z) * 57.29578f) / 45);   // the eight ways of a keyboard
      frame(0, direction);
      gone |= std::hypot(ball.x - him().x, ball.z - him().z) > 3;
      back = gone && state.control.owner == Practice::kPlayer;
    }
    expect(gone && back, who + (gone ? " does not get the ball back" : " does not kick it"));
  }
}

// Both teams as their coaches have them, and the computer plays both: everybody begins on his place, the ball is played, nobody is lost. One man of the second side is missing.
void two_teams(const std::string& data, pes::match::Setup setup) {
  setup.sides[1].places[9] = -1;
  const pes::match::MatchTeams teams = pes::match::teams_of(setup, kPitch);
  const auto practice = std::make_unique<Practice>(data, teams.traits[0], 1);
  practice->place_teams(teams, false);
  const auto& state = practice->state();
  for (int p = 0; p < 22; ++p) {
    const size_t side = size_t(p / 11), man = size_t(p % 11);
    expect(practice->plays(p) == (p != 20), "who stands on the pitch: " + std::to_string(p));
    if (p == 20) continue;
    const auto& there = teams.sheets[side].plan[0].places[man];
    expect(std::fabs(state.motion[size_t(p)].position.x - (side ? -there.x : there.x)) < 0.001f, "his place: " + std::to_string(p));
    expect(there.x < 0.5f && (man == 0) == (teams.sheets[side].plan[0].roles[man] == pes::match::Role::none), "place and role: " + std::to_string(p));
    expect(teams.traits[size_t(p)].number == setup.sides[side].squad[size_t(setup.sides[side].places[man])].id, "who he is: " + std::to_string(p));
  }
  int kicks = 0;
  for (int frame = 0, last = state.control.touch_frame; frame < 3000; ++frame) {
    practice->frame({});
    kicks += state.control.touch_frame != last, last = state.control.touch_frame;
  }
  for (int p = 0; p < 22; ++p) expect(std::isfinite(state.motion[size_t(p)].position.x) && std::fabs(state.motion[size_t(p)].position.x) < 70, "where he ends: " + std::to_string(p));
  expect(!practice->plays(20) && kicks > 10, "the ball is touched: " + std::to_string(kicks));
}

}  // namespace

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  auto t = read_ml_tables(std::string(data) + "/../PES2021.exe");
  pes::vfs::Vfs files;
  files.mount_game(data);
  read_fixed_fields(files, t.development);
  std::ifstream f(std::string(priv) + "/probe42/edit42_4.bin", std::ios::binary);
  const std::vector<uint8_t> capture{std::istreambuf_iterator<char>(f), {}};
  const auto w = load_ml_world(capture);
  bodies(capture, w, t);
  const auto ahead = view::manager_matches(w, false);
  const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const auto& x) { return !ahead.empty() && x.record == ahead[0].match; });
  if (m == w.matches.end()) return std::printf("FAIL no match to come\n"), 1;
  steering(data, viewed_match(pes::ml::match_setup(w, t.development, *m, 0), [](const auto&) { return std::string("team"); }, [](const auto& p) { return std::to_string(p.player); }));
  two_teams(data, pes::ml::match_setup(w, t.development, *m, 0));
  if (!fails) std::printf("match view of a career: ok\n");
  return fails ? 1 : 0;
}
