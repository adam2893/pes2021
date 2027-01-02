#include "menu/match_settings.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <utility>

namespace pes::menu {
namespace {

constexpr uint32_t kOff = 7077899, kOn = 7077898, kRandom = 131252, kRandomMood = 131166, kLegendText = 131459, kMinutesText = 33816613, kHomeText = 2490422;
constexpr std::array<uint8_t, 14> kMinutes{5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 25, 30};
struct Changes { uint8_t men; bool one_more; uint32_t text; };
constexpr Changes kChanges[] = {{0, false, 131292}, {1, false, 131293}, {2, false, 131294}, {3, false, 131146}, {3, true, 131461}, {4, false, 131147}, {5, false, 131148}, {6, false, 131149}};
constexpr uint32_t kFirstLevel = 131346, kBestMood = 131431;   // the words stand one after the other, those of the moods from the best down
constexpr uint8_t kLevels = 6, kMoods = 6;

struct RowText { uint32_t name, help; };
constexpr RowText kRuleRows[MatchRules::kRows] = {{45875687, 13238444}, {131082, 33489002}, {131243, 33489008}, {131245, 33489009}, {131097, 33489010},
                                                  {131241, 13238441}, {131242, 13238441}, {45875689, 33489003}, {19660848, 0}};

struct Weather { SeasonOfYear season; Sky sky; uint8_t strength; SettingWord word; };
constexpr uint32_t kSummer = 131075, kWinter = 131076, kFine = 131080, kCloudy = 131458, kRainy = 131081, kSnowText = 131460;
constexpr Weather kWeathers[] = {   // 0x1434ABD90
    {SeasonOfYear::random, Sky::random, 0, {kRandom}},
    {SeasonOfYear::summer, Sky::random, 0, {kSummer, kRandom}},
    {SeasonOfYear::summer, Sky::fine, 0, {kSummer, kFine}},
    {SeasonOfYear::summer, Sky::rain, 1, {kSummer, kCloudy}},
    {SeasonOfYear::summer, Sky::rain, 2, {kSummer, kRainy}},
    {SeasonOfYear::winter, Sky::random, 0, {kWinter, kRandom}},
    {SeasonOfYear::winter, Sky::fine, 0, {kWinter, kFine}},
    {SeasonOfYear::winter, Sky::rain, 1, {kWinter, kCloudy}},
    {SeasonOfYear::winter, Sky::rain, 2, {kWinter, kRainy}},
    {SeasonOfYear::winter, Sky::snow, 2, {kWinter, kSnowText}},
};
constexpr size_t kWinterFine = 6, kWinterSnow = 9;
constexpr uint32_t kHours[] = {131072, 131073, kRandom}, kGrasses[] = {131456, 131455, 131454, kRandom}, kPitches[] = {131448, 19660951, 131449, kRandom};

template <typename List, typename Same>
std::optional<size_t> place_in(const List& list, Same same) {
  const auto at = std::find_if(std::begin(list), std::end(list), same);
  return at == std::end(list) ? std::nullopt : std::optional(size_t(at - std::begin(list)));
}
template <typename T>
std::optional<size_t> place_of(const std::vector<T>& list, T value) { return place_in(list, [&](T v) { return v == value; }); }

size_t turned(size_t at, int by, size_t of) { return (at + size_t(by > 0 ? 1 : of - 1)) % of; }

// The latest first, each once, ten at most (0x1414E1550, 0x1414E1480).
template <typename T, typename Same>
void remember(std::vector<T>& list, const T& value, Same same) {
  std::erase_if(list, same);
  list.insert(list.begin(), value);
  if (list.size() > MatchMemory::kPlaces) list.resize(MatchMemory::kPlaces);
}

}  // namespace

void MatchMemory::played(const RuleSettings& with, const PlaceSettings& at, uint16_t ball) {
  rules = with;
  remember(places, at, [&](const PlaceSettings& p) { return p.ground == at.ground; });
  remember(balls, ball, [&](uint16_t b) { return b == ball; });
}

namespace {
constexpr std::string_view kRulesLine = "friendly_rules=", kPlacesLine = "friendly_grounds=", kBallsLine = "friendly_balls=", kTeamsLine = "friendly_teams=";

void put(std::string& out, std::initializer_list<int> values) {
  for (const int v : values) out += (out.back() == '=' || out.back() == ';' ? "" : ",") + std::to_string(v);
}
// The numbers of a line after its name, in groups.
std::vector<std::vector<int>> numbers(std::string_view text) {
  std::vector<std::vector<int>> out(1);
  while (!text.empty()) {
    int v = 0;
    const auto [end, fault] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (fault != std::errc{}) return {};
    out.back().push_back(v);
    text.remove_prefix(size_t(end - text.data()));
    if (text.empty()) break;
    if (text.front() == ';') out.emplace_back();
    else if (text.front() != ',') return {};
    text.remove_prefix(1);
  }
  return out;
}
bool within(const std::vector<int>& values, std::initializer_list<int> most) {
  return values.size() == most.size() && std::equal(values.begin(), values.end(), most.begin(), [](int v, int m) { return v >= 0 && v <= m; });
}
}  // namespace

std::string MatchMemory::lines() const {
  std::string a(kRulesLine), b(kPlacesLine), c(kBallsLine);
  put(a, {rules.level, rules.minutes, rules.extra_time, rules.penalties, rules.injuries, rules.substitutions, rules.one_more, rules.condition[0], rules.condition[1]});
  for (const PlaceSettings& p : places) {
    if (b.back() != '=') b += ';';
    put(b, {p.ground, int(p.hour), int(p.sky), p.strength, int(p.season), int(p.grass), int(p.pitch)});
  }
  for (const uint16_t ball : balls) put(c, {ball});
  return a + "\n" + b + "\n" + c + "\n" + std::string(kTeamsLine) + std::to_string(teams[0]) + "," + std::to_string(teams[1]) + "\n";
}

bool MatchMemory::read_line(std::string_view line) {
  const auto is = [&](std::string_view name) {
    if (!line.starts_with(name)) return false;
    line.remove_prefix(name.size());
    return true;
  };
  if (is(kRulesLine)) {
    const auto read = numbers(line);
    if (read.size() != 1 || !within(read[0], {MatchRules::kLegend, 30, 1, 1, 1, 6, 1, kMoods - 1, kMoods - 1})) return true;
    const auto& v = read[0];
    const RuleSettings r{.level = uint8_t(v[0]), .minutes = uint8_t(v[1]), .extra_time = v[2] != 0, .penalties = v[3] != 0, .injuries = v[4] != 0,
                         .substitutions = uint8_t(v[5]), .one_more = v[6] != 0, .condition = {uint8_t(v[7]), uint8_t(v[8])}};
    if (std::find(kMinutes.begin(), kMinutes.end(), r.minutes) != kMinutes.end() && place_in(kChanges, [&](const Changes& c) { return c.men == r.substitutions && c.one_more == r.one_more; })) rules = r;
  } else if (is(kPlacesLine)) {
    places.clear();
    for (const auto& v : numbers(line))
      if (places.size() < kPlaces && within(v, {0xFFFF, 2, 3, 2, 2, 3, 3}))
        places.push_back({uint16_t(v[0]), Hour(v[1]), Sky(v[2]), uint8_t(v[3]), SeasonOfYear(v[4]), Grass(v[5]), PitchState(v[6])});
  } else if (is(kBallsLine)) {
    balls.clear();
    const auto read = numbers(line);
    if (read.size() == 1)
      for (const int v : read[0])
        if (balls.size() < kPlaces && v >= 0 && v <= 0xFFFF) balls.push_back(uint16_t(v));
  } else if (is(kTeamsLine)) {
    constexpr int kMostId = 0x3FFFF;
    if (const auto read = numbers(line); read.size() == 1 && within(read[0], {kMostId, kMostId})) teams = {uint32_t(read[0][0]), uint32_t(read[0][1])};
  } else {
    return false;
  }
  return true;
}

// ---- "General Settings"

MatchRules::MatchRules(std::vector<Ball> balls, uint16_t usual, const MatchMemory& last, bool legend) : balls_(std::move(balls)), legend_(legend || last.rules.level == kLegend) {
  const RuleSettings& r = last.rules;
  values_[level] = r.level;
  values_[minutes] = place_in(kMinutes, [&](uint8_t m) { return m == r.minutes; }).value_or(0);
  values_[extra_time] = r.extra_time;
  values_[penalties] = r.penalties;
  values_[substitutions] = place_in(kChanges, [&](const Changes& c) { return c.men == r.substitutions && c.one_more == r.one_more; }).value_or(4);
  values_[home_condition] = r.condition[0];
  values_[away_condition] = r.condition[1];
  values_[injuries] = r.injuries;
  const auto place = [this](uint16_t id) { return id == kRandomBall && balls_.size() > 1 ? std::optional(balls_.size()) : place_in(balls_, [&](const Ball& b) { return b.id == id; }); };
  std::optional<size_t> at;
  for (size_t i = 0; i < last.balls.size() && !at; ++i) at = place(last.balls[i]);
  values_[ball] = at ? *at : place(usual).value_or(ball_choices() - 1);
}

SettingWord MatchRules::name(Row row) { return {kRuleRows[row].name}; }
uint32_t MatchRules::help(Row row) { return kRuleRows[row].help; }

size_t MatchRules::choices(Row row) const {
  switch (row) {
    case level: return kLevels + (legend_ ? 1u : 0u);
    case minutes: return kMinutes.size();
    case substitutions: return std::size(kChanges);
    case home_condition: case away_condition: return kMoods;
    case ball: return ball_choices();
    default: return 2;
  }
}

SettingWord MatchRules::word(Row row, size_t choice) const {
  const uint32_t n = uint32_t(choice);
  switch (row) {
    case level: return {n < kLevels ? kFirstLevel + n : kLegendText};
    case minutes: return {kMinutesText, 0, kMinutes[choice]};
    case substitutions: return {kChanges[choice].text};
    case home_condition: case away_condition: return {n + 1 < kMoods ? kBestMood - n : kRandomMood};
    case ball: return {choice < balls_.size() ? 0 : kRandom};
    default: return {choice ? kOn : kOff};
  }
}

void MatchRules::turn(Row row, int by) { values_[row] = turned(values_[row], by, choices(row)); }

RuleSettings MatchRules::settings() const {
  const Changes& c = kChanges[values_[substitutions]];
  return {.level = uint8_t(values_[level]), .minutes = kMinutes[values_[minutes]], .extra_time = values_[extra_time] != 0, .penalties = values_[penalties] != 0,
          .injuries = values_[injuries] != 0, .substitutions = c.men, .one_more = c.one_more, .condition = {uint8_t(values_[home_condition]), uint8_t(values_[away_condition])}};
}

// ---- "Stadium"

// The home club's own ground stands in the list only when it is one of the list's (0x140AA6860). Of the user's last grounds the first one that is in it is
// taken; without one the choice is the home club's own, or else the last of the list.
MatchPlace::MatchPlace(std::vector<Ground> grounds, uint16_t home, const MatchMemory& last) : grounds_(std::move(grounds)), home_(home) {
  for (const Ground& g : grounds_) ids_.push_back(g.id);
  const bool own = place_of(ids_, home).has_value();
  ids_.push_back(kRandomGround);
  if (own) ids_.push_back(kHomeGround);
  const auto known = std::find_if(last.places.begin(), last.places.end(), [this](const PlaceSettings& p) { return place_of(ids_, p.ground).has_value(); });
  show(known == last.places.end() ? PlaceSettings{} : *known);
}

// 0x140AB8500. A weather without words (the weakest rain, which a career draws) shows the list's first ones; the page then writes those (0x140AB9E40).
MatchPlace::MatchPlace(Fixture f) : fixture_(std::move(f)), grounds_{fixture_->ground}, ids_{fixture_->ground.id}, home_(fixture_->ground.id) { show(fixture_->first); }

void MatchPlace::show(const PlaceSettings& p) {
  ground_ = place_of(ids_, p.ground).value_or(ids_.size() - 1);
  hour_ = size_t(p.hour);
  grass_ = size_t(p.grass);
  pitch_ = size_t(p.pitch);
  weather_ = place_in(kWeathers, [&](const Weather& w) { return w.season == p.season && w.sky == p.sky && (p.sky == Sky::fine || p.sky == Sky::random || w.strength == p.strength); }).value_or(0);
  fit_weather();
  fit_grass();
}

void MatchPlace::opens() {
  opened_ = true;
  before_roof_.reset();
  before_fixed_ = size_t(Grass::random);
  pitch_ = get(pitch);
  fit_weather();
  fit_grass();
}

const Ground* MatchPlace::played_on() const {
  const uint16_t id = ground_id() == kHomeGround ? home_ : ground_id();
  const auto at = place_in(grounds_, [&](const Ground& g) { return g.id == id; });
  return at ? &grounds_[*at] : nullptr;
}
bool MatchPlace::roofed() const { const Ground* g = played_on(); return g && g->roofed; }
bool MatchPlace::snow() const { const Ground* g = played_on(); return !g || g->snow; }

// 0x140ABA830, 0x140AB9160: a roof leaves three; the weather from before it comes back with the next ground without one.
void MatchPlace::fit_weather() {
  const bool roof = roofed();
  skies_ = roof ? std::vector<size_t>{0, 2, 6} : std::vector<size_t>{0, 2, 3, 4, 6, 7, 8};
  const bool winter = fixture_ && fixture_->first.season == SeasonOfYear::winter;
  if (winter) skies_ = roof ? std::vector<size_t>{kWinterFine} : std::vector<size_t>{5, 6, 7, 8};
  else if (fixture_) skies_ = roof ? std::vector<size_t>{2} : std::vector<size_t>{1, 2, 3, 4};
  if (!roof && snow() && (winter || !fixture_)) skies_.push_back(kWinterSnow);
  if (roof) {
    if (!before_roof_) before_roof_ = weather_;
  } else if (before_roof_) {
    weather_ = *std::exchange(before_roof_, std::nullopt);
  }
  if (!roof && !snow() && weather_ == kWinterSnow) weather_ = kWinterFine;
  if (!place_of(skies_, weather_)) weather_ = skies_.front();
}

// 0x140ABA450. As in the original "Random" counts as nothing to come back to: after that ground the grass is "Normal".
void MatchPlace::fit_grass() {
  constexpr size_t kNothing = size_t(Grass::random);
  const Ground* g = played_on();
  if (before_fixed_ == kNothing) before_fixed_ = grass_;
  grass_locked_ = g && g->id == kFixedGrassGround;
  if (grass_locked_) grass_ = size_t(Grass::normal);
  else if (before_fixed_ != kNothing) grass_ = std::exchange(before_fixed_, kNothing);
}

SettingWord MatchPlace::name(Row row) {
  constexpr SettingWord kNames[kRows] = {{131106}, {131159}, {131074, 131079}, {131446}, {131447}};
  return kNames[row];
}

size_t MatchPlace::choices(Row row) const {
  switch (row) {
    case ground: return ids_.size();
    case hour: return std::size(kHours);
    case weather: return skies_.size();
    case grass: return std::size(kGrasses);
    default: return std::size(kPitches);
  }
}

SettingWord MatchPlace::word(Row row, size_t choice) const {
  switch (row) {
    case ground: return {ids_[choice] == kHomeGround ? kHomeText : ids_[choice] == kRandomGround ? kRandom : 0};
    case hour: return {kHours[choice]};
    case weather: return kWeathers[skies_[choice]].word;
    case grass: return {kGrasses[choice]};
    default: return {kPitches[choice]};
  }
}

size_t MatchPlace::get(Row row) const {
  switch (row) {
    case ground: return ground_;
    case hour: return hour_;
    case weather: return *place_of(skies_, weather_);
    case grass: return grass_;
    default: break;
  }
  const Sky sky = kWeathers[weather_].sky;   // 0x140ABA130
  return sky == Sky::fine ? pitch_ : sky == Sky::random ? size_t(PitchState::random) : size_t(PitchState::wet);
}

bool MatchPlace::locked(Row row) const {
  if (choices(row) < 2 || (fixture_ && ((row == hour && fixture_->hour_fixed) || (row >= grass && !fixture_->own_ground)))) return true;
  return row == grass ? grass_locked_ : row == pitch && kWeathers[weather_].sky != Sky::fine;
}

void MatchPlace::turn(Row row, int by) {
  if (locked(row)) return;
  const size_t to = turned(get(row), by, choices(row));
  switch (row) {
    case ground:
      ground_ = to;
      fit_weather();
      fit_grass();
      break;
    case hour: hour_ = to; break;
    case weather: weather_ = skies_[to]; break;
    case grass: grass_ = to; break;
    default: pitch_ = to; break;
  }
}

MatchPlace::Look MatchPlace::look(Sign s) const {   // 0x140ABA5D0
  const Weather& w = kWeathers[weather_];
  const Sign now = w.sky == Sky::random ? Sign::random : w.sky == Sky::fine ? Sign::fine : w.sky == Sky::snow ? Sign::snow : w.strength == 1 ? Sign::cloudy : Sign::rain;
  if (s == now) return Look::bright;
  if (s == Sign::snow ? roofed() || !snow() : roofed() && (s == Sign::cloudy || s == Sign::rain)) return Look::barred;
  return Look::dark;
}

PlaceSettings MatchPlace::settings() const {
  if (fixture_ && !opened_) return fixture_->first;
  const Weather& w = kWeathers[weather_];
  return {ground_id(), Hour(hour_), w.sky, w.strength, w.season, Grass(grass_), PitchState(get(pitch))};
}

KickOff settle(const PlaceSettings& place, uint16_t ball, const std::vector<Ground>& grounds, const std::vector<Ball>& balls, uint16_t home, const Below& below) {   // 0x140C4F840
  constexpr uint16_t kUsualGround = 29;
  const auto of = [&](uint32_t n) { return below(1000) % n; };
  KickOff k;
  k.ground = place.ground == kHomeGround ? home : place.ground;
  if (place.ground == kRandomGround) {
    std::vector<uint16_t> pool;
    for (const Ground& g : grounds)
      if (place.hour != Hour::day || g.id != kFixedGrassGround) pool.push_back(g.id);
    k.ground = pool.empty() ? kUsualGround : pool[of(uint32_t(pool.size()))];
  }
  auto ground = std::find_if(grounds.begin(), grounds.end(), [&](const Ground& g) { return g.id == k.ground; });
  if (ground == grounds.end()) {
    k.ground = kUsualGround;
    ground = std::find_if(grounds.begin(), grounds.end(), [&](const Ground& g) { return g.id == k.ground; });
  }
  const bool roofed = ground != grounds.end() && ground->roofed, snow = ground != grounds.end() && ground->snow;

  k.winter = place.season == SeasonOfYear::random ? of(2) == 1 : place.season == SeasonOfYear::winter;
  k.night = k.ground == kFixedGrassGround || (place.hour == Hour::random ? of(2) == 1 : place.hour == Hour::night);
  k.sky = roofed ? Sky::fine : place.sky;
  k.strength = place.strength;
  if (k.sky == Sky::random) {
    k.sky = Sky::fine;
    if (of(100) >= 70) {
      k.sky = Sky::rain;
      k.strength = uint8_t(of(3));
      if (k.winter && !below(2)) k.sky = Sky::snow;
    }
  }
  if (k.sky == Sky::snow && !(snow && k.winter)) k.sky = Sky::rain;
  if (k.sky == Sky::snow) k.strength = 2;
  if (k.sky == Sky::fine) k.strength = 0;
  k.pitch = k.strength == 2 ? PitchState::wet : place.pitch == PitchState::random ? PitchState(of(3)) : place.pitch;
  k.grass = place.grass == Grass::random ? Grass(of(3)) : place.grass;
  k.ball = ball == kRandomBall && !balls.empty() ? balls[below(uint32_t(balls.size()))].id : ball;
  return k;
}

// 0x140C4F0F0: the shares are those of settle, but the rain wets no pitch here and the grounds have no hours of their own.
KickOff settle_fixture(const PlaceSettings& place, const Ground& ground, const Below& below) {
  KickOff k{.ground = ground.id, .sky = place.sky, .strength = place.strength, .grass = place.grass, .pitch = place.pitch};
  if (k.grass == Grass::random) k.grass = Grass(below(3));
  if (k.pitch == PitchState::random) k.pitch = PitchState(below(3));
  k.winter = place.season == SeasonOfYear::winter;
  k.night = place.hour == Hour::random ? below(1000) % 2 == 1 : place.hour == Hour::night;
  if (k.sky == Sky::random) {
    k.sky = Sky::fine;
    if (!ground.roofed) {
      k.strength = 0;
      if (below(1000) % 100 >= 70) {
        k.sky = Sky::rain;
        k.strength = uint8_t(below(1000) % 3);
        if (k.winter && !below(2)) k.sky = Sky::snow;
      }
    }
  }
  if (k.sky == Sky::snow && !(ground.snow && k.winter)) k.sky = Sky::rain;
  return k;
}

}  // namespace pes::menu
