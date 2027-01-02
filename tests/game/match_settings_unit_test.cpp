// The rules of a match outside a career: what the rows offer, which ground allows which weather, what is remembered. Expected values are read from the
// original (FINDINGS 2027-01-02).
#include <cstdio>

#include "menu/match_settings.h"

using namespace pes::menu;
using Place = MatchPlace;
using Rules = MatchRules;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static void go(MatchPlace& p, Place::Row row, size_t to) { for (size_t i = 0; i < p.choices(row) && p.get(row) != to; ++i) p.turn(row, 1); }

static void rules() {
  MatchRules r({{0, "a"}, {22, "b"}}, 22, {});
  const size_t first[] = {2, 5, 0, 0, 4, 5, 5, 1, 1}, all[] = {6, 14, 2, 2, 8, 6, 6, 2, 3};
  for (size_t i = 0; i < Rules::kRows; ++i) { CHECK(r.get(Rules::Row(i)) == first[i]); CHECK(r.choices(Rules::Row(i)) == all[i]); }
  CHECK(r.word(Rules::level, 2).text == 131348);
  CHECK(r.word(Rules::minutes, 13).number == 30);
  CHECK(r.word(Rules::home_condition, 0).text == 131431 && r.word(Rules::home_condition, 4).text == 131427 && r.word(Rules::home_condition, 5).text == 131166);
  CHECK(r.ball_id() == 22 && r.word(Rules::ball, 1).text == 0);
  r.turn(Rules::ball, 1);
  CHECK(r.ball_id() == kRandomBall && r.word(Rules::ball, 2).text == 131252);
  r.turn(Rules::ball, 1);
  CHECK(r.ball_id() == 0);
  r.turn(Rules::level, -1);
  CHECK(r.settings().level == 1);
  r.turn(Rules::substitutions, 1);
  CHECK(r.settings().substitutions == 4 && !r.settings().one_more);
  MatchMemory m;
  m.rules.level = Rules::kLegend;
  m.balls = {7, 0, 22};   // 7 is not in the list: the next one is taken
  const MatchRules legend({{0, "a"}, {22, "b"}}, 22, m);
  CHECK(legend.choices(Rules::level) == 7 && legend.word(Rules::level, 6).text == 131459 && legend.ball_id() == 0);
  m.balls = {kRandomBall};
  const MatchRules cup({{51, "the only one"}}, 22, m);   // a competition's own ball: nothing to choose, not even "Random"
  CHECK(cup.ball_id() == 51 && cup.choices(Rules::ball) == 1 && cup.locked(Rules::ball) && !cup.locked(Rules::level) && !legend.locked(Rules::ball));
}

static const std::vector<Ground> kGrounds{{2, "open"}, {7, "snowy", false, true}, {50, "roofed", true}, {80, "arena", false, true}};

static void places() {
  MatchPlace p(kGrounds, 7, {});
  CHECK(p.choices(Place::ground) == 6 && p.get(Place::ground) == 5 && p.word(Place::ground, 5).text == 2490422 && p.word(Place::ground, 4).text == 131252);
  CHECK(p.played_on() && p.played_on()->id == 7);
  CHECK(p.get(Place::hour) == 2 && p.get(Place::weather) == 0 && p.get(Place::grass) == 1);
  CHECK(p.locked(Place::pitch) && p.get(Place::pitch) == 3);                                   // as the weather
  CHECK(p.choices(Place::weather) == 8 && p.word(Place::weather, 7).text == 131076 && p.word(Place::weather, 7).joined == 131460);
  go(p, Place::weather, 1);
  CHECK(!p.locked(Place::pitch) && p.get(Place::pitch) == 1);
  p.turn(Place::pitch, -1);
  go(p, Place::weather, 2);
  CHECK(p.locked(Place::pitch) && p.get(Place::pitch) == 2 && p.look(Place::Sign::cloudy) == Place::Look::bright);
  p.turn(Place::pitch, 1);
  go(p, Place::weather, 1);
  CHECK(p.get(Place::pitch) == 0);                                                              // his own again
  go(p, Place::weather, 7);
  CHECK(p.settings().sky == Sky::snow && p.look(Place::Sign::snow) == Place::Look::bright);
  go(p, Place::ground, 0);                                                                      // over the last one to a ground without snow
  CHECK(p.settings().sky == Sky::fine && p.settings().season == SeasonOfYear::winter && p.look(Place::Sign::snow) == Place::Look::barred && p.look(Place::Sign::rain) == Place::Look::dark);
  go(p, Place::weather, 3);
  p.turn(Place::ground, 1);
  CHECK(p.settings().strength == 2);
  p.turn(Place::ground, 1);                                                                     // under the roof
  CHECK(p.choices(Place::weather) == 3 && p.get(Place::weather) == 0 && p.look(Place::Sign::cloudy) == Place::Look::barred);
  p.turn(Place::ground, -1);
  CHECK(p.settings().sky == Sky::rain && p.settings().strength == 2);
  go(p, Place::grass, 0);
  go(p, Place::ground, 3);
  CHECK(p.locked(Place::grass) && p.get(Place::grass) == 1);
  p.turn(Place::ground, -1);
  CHECK(!p.locked(Place::grass) && p.get(Place::grass) == 0);
  go(p, Place::grass, 3);
  p.turn(Place::ground, 1);
  p.turn(Place::ground, -1);
  CHECK(!p.locked(Place::grass) && p.get(Place::grass) == 1);                                   // the original loses "Random" there
  const MatchPlace away(kGrounds, 99, {});                                                      // a home club whose ground is not in the list
  CHECK(away.choices(Place::ground) == 5 && away.get(Place::ground) == 4 && !away.played_on());
}

static void memory() {
  MatchMemory m;
  CHECK(m.rules == RuleSettings{});
  for (uint16_t i = 0; i < 12; ++i) m.played({.level = 4, .minutes = 20}, {.ground = i, .hour = Hour::night, .sky = Sky::rain, .strength = 1, .season = SeasonOfYear::winter}, i);
  m.played({.level = 4, .minutes = 20}, {.ground = 7, .sky = Sky::fine}, 7);
  CHECK(m.places.size() == 10 && m.places[0].ground == 7 && m.places[0].sky == Sky::fine && m.places[1].ground == 11 && m.places[9].ground == 2);
  CHECK(m.balls.size() == 10 && m.balls[0] == 7 && m.balls[1] == 11);
  m.teams = {1328, 42};
  MatchMemory again;
  std::string lines = m.lines();
  for (size_t at; (at = lines.find('\n')) != std::string::npos; lines.erase(0, at + 1)) CHECK(again.read_line(std::string_view(lines).substr(0, at)));
  CHECK(again.rules == m.rules && again.places == m.places && again.balls == m.balls && again.teams == m.teams);
  CHECK(again.read_line("friendly_teams=262144,1") && again.read_line("friendly_teams=7") && again.teams == m.teams);
  CHECK(!again.read_line("other=1"));
  for (const char* bad : {"friendly_rules=9,10,0,0,1,3,1,5,5", "friendly_rules=2,17,0,0,1,3,1,5,5", "friendly_rules=2,10,0,0,1,4,1,5,5", "friendly_rules=x", "friendly_rules="}) { CHECK(again.read_line(bad)); CHECK(again.rules == m.rules); }
  CHECK(again.read_line("friendly_grounds=7,1,9,0,0,0,0;8,1,1,1,1,1,1") && again.places.size() == 1 && again.places[0].ground == 8);
  m.places = {{.ground = 99}, {.ground = 50, .sky = Sky::fine, .season = SeasonOfYear::summer, .pitch = PitchState::wet}};
  const MatchPlace p(kGrounds, 7, m);                                                           // the first that the list has
  CHECK(p.get(Place::ground) == 2 && p.get(Place::weather) == 1 && p.get(Place::pitch) == 2);
}

// The draws in the order they are made; what is asked for more than there is fails.
static KickOff drawn(const PlaceSettings& place, std::vector<uint32_t> draws, uint16_t ball = 1) {
  const std::vector<Ground> grounds{{5, "open", false, true}, {6, "roof", true, false}, {7, "south", false, false}, {80, "arena", false, false}};
  size_t at = 0;
  const KickOff k = settle(place, ball, grounds, {{1, "a"}, {2, "b"}}, 7, [&](uint32_t n) { CHECK(at < draws.size() && draws[at] < n); return at < draws.size() ? draws[at++] : 0u; });
  CHECK(at == draws.size());
  return k;
}

static void kick_off() {
  PlaceSettings p;   // the home ground, all else left to chance but the grass and the pitch
  CHECK((drawn(p, {1, 0, 69}) == KickOff{7, 1, false, true, Sky::fine, 0, Grass::normal, PitchState::normal}));
  CHECK((drawn(p, {1, 1, 70, 1, 0}) == KickOff{7, 1, true, true, Sky::rain, 1, Grass::normal, PitchState::normal}));   // no snow lies in the south
  p.ground = 5;
  CHECK((drawn(p, {1, 1, 70, 1, 0}) == KickOff{5, 1, true, true, Sky::snow, 2, Grass::normal, PitchState::wet}));
  CHECK((drawn(p, {0, 1, 99, 2}) == KickOff{5, 1, true, false, Sky::rain, 2, Grass::normal, PitchState::wet}));
  p.ground = 6;
  CHECK(drawn(p, {1, 1}).sky == Sky::fine);
  p.ground = 80;
  CHECK(drawn(p, {1, 0}).night);
  p = {kRandomGround, Hour::day, Sky::fine, 0, SeasonOfYear::summer, Grass::random, PitchState::random};
  CHECK((drawn(p, {5, 2, 3, 1}, kRandomBall) == KickOff{7, 2, false, false, Sky::fine, 0, Grass::longer, PitchState::wet}));   // three to choose from by day
  p.hour = Hour::night;
  CHECK(drawn(p, {7, 0, 0}).ground == 80);
  p.ground = 99;
  CHECK(drawn(p, {0, 0}).ground == 29);
}

// A career's match: its ground and season are fixed, and what else may be turned follows from its competition and from whose ground it is.
static void fixture() {
  const PlaceSettings first{.ground = 7, .hour = Hour::night, .sky = Sky::fine, .strength = 2, .season = SeasonOfYear::winter, .grass = Grass::shorter, .pitch = PitchState::dry};
  const auto never = [](uint32_t) -> uint32_t { ++fails; return 0; };
  const Ground ground = kGrounds.at(1);
  MatchPlace home({.ground = ground, .first = first, .own_ground = true});
  CHECK(home.choices(Place::ground) == 1 && !home.locked(Place::hour) && !home.locked(Place::grass) && !home.locked(Place::pitch));
  CHECK(home.settings() == first);
  home.opens();
  home.turn(Place::grass, 1);
  home.turn(Place::hour, 1);
  CHECK(home.settings().grass != Grass::shorter && home.settings().hour != Hour::night && home.settings().season == SeasonOfYear::winter);
  home.turn(Place::weather, 1);
  CHECK(home.settings().sky == Sky::rain && home.locked(Place::pitch));
  const MatchPlace away({.ground = ground, .first = first, .hour_fixed = true});
  CHECK(away.locked(Place::hour) && !away.locked(Place::weather) && away.locked(Place::grass) && away.locked(Place::pitch));
  // The weakest rain has no words: it stays as long as the page is closed, and is "Random" once it was open.
  PlaceSettings light = first;
  light.sky = Sky::rain, light.strength = 0;
  MatchPlace weak({.ground = ground, .first = light});
  CHECK(weak.settings().sky == Sky::rain && weak.settings().strength == 0);
  const KickOff k = settle_fixture(weak.settings(), ground, never);
  CHECK(k.ground == ground.id && k.night && k.winter && k.sky == Sky::rain && k.strength == 0 && k.grass == Grass::shorter && k.pitch == PitchState::dry);
  weak.opens();
  CHECK(weak.settings().sky == Sky::random);
}

int main() {
  rules();
  fixture();
  kick_off();
  places();
  memory();
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails != 0;
}
