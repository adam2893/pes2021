// What a match outside a career is played by: the pages "General Settings" and "Stadium" of its menu with their rows, words, limits and first values, which
// ground allows which weather, and what the original remembers of them for its user. No drawing, no files.
// Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "menu/system_settings.h"

namespace pes::menu {

struct Ground {
  uint16_t id = 0;
  std::string name;
  bool roofed = false;   // of the weather only "Fine" is left
  bool snow = false;     // it can lie there
};
struct Ball {
  uint16_t id = 0;
  std::string name;
};
inline constexpr uint16_t kHomeGround = 0xFFFD, kRandomGround = 0xFFFE, kRandomBall = 0xFFFD;   // choices of the lists that are no ground and no ball
inline constexpr uint16_t kFixedGrassGround = 80;   // "eFootball.Pro Arena": the length of its grass cannot be chosen

enum class Hour : uint8_t { day, night, random };
enum class Sky : uint8_t { fine, rain, snow, random };
enum class SeasonOfYear : uint8_t { summer, winter, random };
enum class Grass : uint8_t { longer, normal, shorter, random };
enum class PitchState : uint8_t { dry, normal, wet, random };

struct RuleSettings {
  uint8_t level = 2;               // "Regular"
  uint8_t minutes = 10;
  bool extra_time = false, penalties = false, injuries = true;
  uint8_t substitutions = 3;
  bool one_more = true;            // a substitution more in extra time
  std::array<uint8_t, 2> condition{5, 5};   // home, away; 5: random
  bool operator==(const RuleSettings&) const = default;
};
struct PlaceSettings {
  uint16_t ground = kHomeGround;
  Hour hour = Hour::random;
  Sky sky = Sky::random;
  uint8_t strength = 0;            // of rain: 1 "Cloudy with rain", 2 "Rainy"
  SeasonOfYear season = SeasonOfYear::random;
  Grass grass = Grass::normal;
  PitchState pitch = PitchState::normal;
  bool operator==(const PlaceSettings&) const = default;
};

// What the user played with last: the rules, and ten grounds and balls with the latest first. Of these the first one that the match allows is taken again.
struct MatchMemory {
  static constexpr size_t kPlaces = 10;
  RuleSettings rules;
  std::vector<PlaceSettings> places;
  std::vector<uint16_t> balls;
  std::array<uint32_t, 2> teams{};          // the numbers of the teams chosen last, home and away; 0: none yet

  void played(const RuleSettings& with, const PlaceSettings& at, uint16_t ball);
  std::string lines() const;                // "name=value" each
  bool read_line(std::string_view line);    // whether it was one of these; what is out of range is left out
};

// What a match is really played with: nothing in it is "Random" any more.
struct KickOff {
  uint16_t ground = 0, ball = 0;
  bool night = false, winter = false;
  Sky sky = Sky::fine;
  uint8_t strength = 0;            // 0 to 2; of snow always 2
  Grass grass = Grass::normal;
  PitchState pitch = PitchState::normal;
  // Of both sides, home and away; filled by the menu of the match, not by the draws below.
  std::array<int, 2> strips{-1, -1};              // Strip::order; -1: none
  std::array<std::vector<uint8_t>, 2> pads;       // the controllers that play for it
  std::array<bool, 2> coached{};
  bool operator==(const KickOff&) const = default;
};
using Below = std::function<uint32_t(uint32_t)>;   // a number from 0 to one less, all equally likely
// `home`: the ground of the home club. Draws in the original's order.
KickOff settle(const PlaceSettings& place, uint16_t ball, const std::vector<Ground>& grounds, const std::vector<Ball>& balls, uint16_t home, const Below& below);
KickOff settle_fixture(const PlaceSettings& place, const Ground& ground, const Below& below);   // of a career's match; its ball is not chosen

// "General Settings"
class MatchRules {
 public:
  enum Row : uint8_t { level, minutes, extra_time, penalties, substitutions, home_condition, away_condition, injuries, ball, kRows };
  static constexpr uint8_t kLegend = 6;     // the last level, for who has earned it

  // `balls`: those of a friendly match in the order of the page; "Random" follows two or more. `usual`: the one taken when nothing is remembered.
  MatchRules(std::vector<Ball> balls, uint16_t usual, const MatchMemory& last, bool legend = false);

  static SettingWord name(Row row);
  static uint32_t help(Row row);            // 0 for the ball, which is shown instead
  size_t choices(Row row) const;
  bool locked(Row row) const { return choices(row) < 2; }   // the one ball of a competition
  SettingWord word(Row row, size_t choice) const;   // without a text: the name of balls()[choice]
  size_t get(Row row) const { return values_[row]; }
  void turn(Row row, int by);               // the last one is followed by the first

  const std::vector<Ball>& balls() const { return balls_; }
  uint16_t ball_id() const { return values_[ball] < balls_.size() ? balls_[values_[ball]].id : kRandomBall; }
  RuleSettings settings() const;

 private:
  size_t ball_choices() const { return balls_.size() > 1 ? balls_.size() + 1 : 1; }

  std::vector<Ball> balls_;
  bool legend_;
  std::array<size_t, kRows> values_{};
};

// "Stadium"
class MatchPlace {
 public:
  enum Row : uint8_t { ground, hour, weather, grass, pitch, kRows };
  enum class Sign : uint8_t { random, fine, cloudy, rain, snow };   // the five pictures beside the ground
  enum class Look : uint8_t { dark, bright, barred };

  // `grounds` in the order of the page; "Random" and the home club's own follow them. `home`: that one's number.
  MatchPlace(std::vector<Ground> grounds, uint16_t home, const MatchMemory& last);
  // Of a career's match, whose ground and season are fixed: what the page shows at first, whether the competition fixes the hour, and whether the ground is
  // the manager's own, so that he chooses its grass and how wet it is.
  struct Fixture { Ground ground; PlaceSettings first; bool hour_fixed = false, own_ground = false; };
  explicit MatchPlace(Fixture f);
  void opens();                             // the page is opened: what it remembered of other choices is gone

  static SettingWord name(Row row);
  size_t choices(Row row) const;
  SettingWord word(Row row, size_t choice) const;   // without a text: the name of grounds()[choice]
  size_t get(Row row) const;
  void turn(Row row, int by);
  bool locked(Row row) const;               // it follows from another row, or the match has it

  const std::vector<Ground>& grounds() const { return grounds_; }
  const Ground* played_on() const;          // nobody knows it while it is random
  Look look(Sign s) const;
  PlaceSettings settings() const;

 private:
  uint16_t ground_id() const { return ids_[ground_]; }
  bool roofed() const;
  bool snow() const;
  void fit_weather();                       // what the ground does not allow gives way
  void fit_grass();
  void show(const PlaceSettings& p);

  std::optional<Fixture> fixture_;          // until the page has been opened, its `first` is what counts
  bool opened_ = false;
  std::vector<Ground> grounds_;
  std::vector<uint16_t> ids_;               // the choices of the first row
  uint16_t home_;
  size_t ground_ = 0, hour_ = 0, weather_ = 0, grass_ = 0, pitch_ = 0;   // weather_: a number of the table in the source file
  std::vector<size_t> skies_;               // those of the table that the ground allows
  std::optional<size_t> before_roof_;
  size_t before_fixed_ = size_t(Grass::random);
  bool grass_locked_ = false;
};

}  // namespace pes::menu
