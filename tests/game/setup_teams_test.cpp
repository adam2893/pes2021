// The teams of a match from a setup (match/setup_teams.h): places and roles as the game plan of a recorded match has them, the three formations, the corrections of a line-up, the men's styles and the instructions.
#include <cstdio>

#include "match/setup_teams.h"

using namespace pes::match;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) ++failures, std::printf("FAIL %s\n", what);
}

constexpr PitchMeasures kPitch{{52.5599976f, 3.66f, 2.44f, 0.12f, 0.12f}, 34.0599976f, 47.0599976f, 9.16f, 36.14f, 20.1199989f, 2.5f, 54.3203125f, 54.4335938f, 9.15f, 41.5599976f};   // as in the recorded match

Setup setup() {
  Setup s;
  for (SetupSide& side : s.sides) {
    side.tactics[0] = pes::team::first_block();
    side.squad.resize(18), side.places.fill(-1);
    for (size_t n = 0; n < side.squad.size(); ++n) side.squad[n].id = static_cast<uint32_t>(100 * (1 + (&side - s.sides.data())) + n);
    for (int n = 0; n < 11; ++n) side.places[static_cast<size_t>(n)] = 17 - n;   // the squad's order is not the places'
  }
  return s;
}
}  // namespace

int main() {
  {
    const Vec3 back = place_in_plan({11, 64}, kPitch), middle = place_in_plan({25, 28}, kPitch), front = place_in_plan({43, 52}, kPitch);
    check(back.x == -41.04685592651367f && back.z == 7.7851433753967285f && middle.x == -27.030855178833008f && middle.z == -15.570283889770508f && front.x == -9.010284423828125f &&
              front.z == 9.5367431640625e-07f, "places equal those of the recorded match");
  }
  {
    Setup s = setup();
    pes::team::TacticBlock& block = s.sides[0].tactics[0];
    block.set_slot(1, 5, 12, 40, 52);
    const MatchTeams stiff = teams_of(s, kPitch);
    check(stiff.sheets[0].plan[1].roles[5] == Role::defensive_midfielder && stiff.sheets[0].plan[1].places[5].x == stiff.sheets[0].plan[0].places[5].x, "one formation for all phases");
    block.set_fluid(true);
    const MatchTeams fluid = teams_of(s, kPitch);
    check(fluid.sheets[0].fluid && fluid.sheets[0].plan[1].roles[5] == Role::centre_forward && fluid.sheets[0].plan[0].roles[5] == Role::defensive_midfielder, "three of them when it is fluid");
    check(stiff.traits[0].number == 117 && stiff.traits[10].number == 107 && stiff.traits[11].number == 217, "men in the order of the places");
  }
  {
    std::array<uint8_t, 11> p{0, 0, 9, 9, 9, 9, 9, 9, 9, 9, 9};   // two goalkeepers, no midfielder, too many forwards
    correct_rows(p);
    check(p == std::array<uint8_t, 11>{0, 1, 1, 5, 9, 9, 9, 9, 9, 5, 5}, "a line-up is made possible");
    std::array<uint8_t, 11> q{0, 1, 1, 1, 1, 1, 1, 1, 4, 4, 4};    // seven defenders, nobody in front
    correct_rows(q);
    check(q == std::array<uint8_t, 11>{0, 1, 1, 12, 1, 1, 5, 5, 4, 4, 4}, "too many defenders, no forward");
    std::array<uint8_t, 11> good = pes::team::first_block().positions();
    correct_rows(good);
    check(good == pes::team::first_block().positions(), "a usual one stays");
  }
  {
    Setup s = setup();
    SetupSide& side = s.sides[1];
    SetupPlayer& he = side.squad[static_cast<size_t>(side.places[3])];
    he.fields[59] = 11, he.fields[23] = 70, he.fields[38] = 71, he.fields[46] = 182, he.fields[15] = 72, he.fields[90] = 1, he.fields[22] = 90, he.fields[62] = 1, he.available = true;
    side.joins[1] = side.places[1];
    side.tactics[0].option(0) = 8, side.tactics[0].option_player(0) = static_cast<uint8_t>(side.places[9]);
    side.tactics[0].option(2) = 14, side.tactics[0].option_player(2) = static_cast<uint8_t>(s.sides[0].places[10]);
    side.tactics[0].option(3) = 12;
    side.places[7] = -1;
    const MatchTeams teams = teams_of(s, kPitch);
    const TeamSheet& sheet = teams.sheets[1];
    const SheetMan& man = sheet.men[3];
    check(man.styles[static_cast<size_t>(Role::full_back)] == 1u << 16 && man.styles[static_cast<size_t>(Role::winger)] == 0, "his style counts only where it belongs");
    check(man.in_air.heading == 70 && man.in_air.jump == 71 && man.in_air.height == 182 && man.defending == 72 && man.switches_at_once && man.wishes[2] == 2, "his abilities");
    check(teams.traits[14].playing_style == 1u << 16 && teams.traits[14].computer_styles == 1u << 1, "and his styles at the ball");
    check(sheet.plan_forwards[1] == 1 && sheet.plan_forwards[0] == -1, "who joins the attack");
    check(sheet.advanced[0].kind == 8 && sheet.advanced[0].player == 20 && sheet.advanced[2].kind == 14 && sheet.advanced[2].player == 10 && sheet.advanced[3].kind == 12, "instructions for a man");
    check(!teams.plays[18] && teams.plays[19] && teams.plays[0], "an empty place");
    s.level = 3;
    check(teams.level == 500 && teams_of(s, kPitch).level == 300, "the computer's level");
  }
  if (failures == 0) std::printf("setup_teams: ok\n");
  return failures != 0;
}
