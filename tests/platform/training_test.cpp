// The rules behind the training pages, in a new career against what the running original showed for the same club (30 December 2026, 22 August of its first
// season): who can learn which skill and what it takes, and the arrows a training gives; then the days left and the end of a skill's training.
//   training_test <saves folder with a career in slot 1>      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "menu_app.h"
#include "ml/career_texts.h"
#include "ml/training_view.h"
#include "ml/user_training.h"

using namespace pes::ml::view;
using pes::platform::CareerSession;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

namespace {

struct Seen { const char* skill; int days; std::vector<std::string> conditions, players; size_t lines; };   // lines: of the words on how it is used

void check_skills(const CareerSession& s) {
  const auto& t = s.tables.development;
  const std::vector<Seen> original{
      {"Scissors Feint", 30, {"Dribbling 80", "Ball Control 75"}, {"Y. VERSCHAEREN", "Z. BAKKALI"}, 1},
      {"Double Touch", 0, {}, {"S. NASRI"}, 1},
      {"Rabona", 30, {"Low Pass 75", "Lofted Pass 75", "Finishing 75"}, {}, 2},
      {"Low Lofted Pass", 60, {"Lofted Pass 90"}, {}, 2},
      {"GK Long Throw", 45, {"GK Awareness 80", "Acceleration 80"}, {}, 2},
      {"Captaincy", 30, {"over 25", "has Fighting Spirit"}, {"P. \xC5\xBDULJ", "A. NAJAR"}, 1},
      {"Fighting Spirit", 45, {"Stamina 85", "Physical Contact 80"}, {}, 1}};
  const auto name = [&](int field) { return s.names.text(pes::ml::player_field_text(field)); };
  for (const Seen& o : original) {
    size_t skill = 0;
    while (skill < t.dev.skill_ids.size() && name(t.dev.skill_ids[skill]) != o.skill) ++skill;
    if (skill == t.dev.skill_ids.size()) { std::printf("no skill %s\n", o.skill); ++failures; continue; }
    std::vector<std::string> conditions, players;
    for (const SkillCondition& c : skill_conditions(t, skill))
      conditions.push_back(c.kind == SkillCondition::Kind::age ? "over " + std::to_string(c.least) : c.kind == SkillCondition::Kind::skill ? "has " + name(c.field) : name(c.field) + " " + std::to_string(c.least));
    for (const uint32_t p : skill_candidates(s.career.world, t, skill)) players.push_back(s.names.listed_player(s.career.world, p));
    std::printf("%s: %d days,", o.skill, skill_days(t, skill));
    for (const auto& c : conditions) std::printf(" [%s]", c.c_str());
    for (const auto& p : players) std::printf(" %s", p.c_str());
    std::printf("\n");
    if (o.days) CHECK(skill_days(t, skill) == o.days && conditions == o.conditions);
    CHECK(players == o.players && skill_command_texts(t, skill).size() == o.lines);
  }
}

// V. KOMPANY's page on "Build Up"; a youth goalkeeper's on the focused training with two points on shooting and one on dribbling.
void check_arrows(const CareerSession& s) {
  const auto arrows = [&](const Training& how) {
    std::string out;
    for (size_t i = 0; i < s.tables.development.dev.ability_ids.size(); ++i) { const auto n = training_arrows(s.tables.development, i, how); out += n ? char('0' + *n) : '-'; }
    return out;
  };
  constexpr int kBuildUp = 14;
  CHECK(arrows({.kind = kBuildUp}) == "02102301011102211" "22000000-032");
  CHECK(arrows({.kind = pes::ml::kFocusedTraining, .points = {2, 0, 1}}) == "11110020200020000" "00000000-210");
}

void check_days(CareerSession& s) {
  const auto& t = s.tables.development;
  pes::ml::World& w = s.career.world;
  const std::vector<uint32_t> players = skill_candidates(w, t, 0);
  CHECK(!skill_in_training(w, t) && players.size() == 2);
  if (players.size() != 2) return;
  CHECK(pes::ml::set_skill_training(w, players[0], t.dev.skill_ids[0]));
  const auto left = [&] { const auto now = skill_in_training(w, t); return now ? now->days_left : 0; };
  CHECK(left() == 30 && skill_candidates(w, t, 0) == std::vector{players[1]});
  pes::ml::skill_training_step(w, t, 1); CHECK(left() == 29);
  pes::ml::skill_training_step(w, t, 28); CHECK(left() == 1);
  pes::ml::skill_training_step(w, t, 1); CHECK(left() == 0 && w.dev[players[0]].f[size_t(t.dev.skill_ids[0])] == 1 && skill_candidates(w, t, 0) == std::vector{players[1]});
}

}  // namespace

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 2) return 2;
  CareerSession s(data, argv[1], "use");
  s.load(1);
  check_skills(s);
  check_arrows(s);
  check_days(s);
  std::printf("training: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
}
