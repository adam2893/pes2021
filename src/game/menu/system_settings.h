// What the original keeps for its user whatever the career: the pages of "System Settings" with their rows, words, limits and first values, and the
// personal presets of the controls. No drawing, no files. The effects belong to the parts that read a value; a value without a reader is only kept.
// Evidence: FINDINGS 2027-01-01 (system settings), the running original with a fresh system file.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <span>
#include <string>
#include <string_view>

#include "menu/pad_commands.h"

namespace pes::menu {

// A text of the game, alone, with a second one after a stroke, or with a number in it.
struct SettingWord {
  uint32_t text = 0;
  uint32_t joined = 0;   // 0: none
  int number = -1;       // below 0: none
};
using TextOf = std::function<std::string(uint32_t)>;
std::string words(const SettingWord& w, const TextOf& text);

struct Setting {
  std::string_view key;                  // its name in the file
  SettingWord name;
  uint32_t help = 0;                     // what the box over the rows says; 0: the page's own
  std::span<const SettingWord> choices;  // empty: a bar
  uint8_t most = 1;                      // the last value; the first one is 0
  uint8_t first = 0;                     // of a fresh system file
  int shown_from = 0;                    // the number beside the bar for the value 0
};

enum class SettingPage : uint8_t { cameras, match_screen, audio, game_speed, brightness, video, vibration, official, kCount };
struct SettingPageInfo {
  std::string_view key;
  uint32_t title;
  uint32_t help;      // 0: each row has its own
  int help_lines;
  std::span<const Setting> rows;
};
const SettingPageInfo& info(SettingPage page);

// Rows by name, for those who read a value.
enum class CameraFor : uint8_t { offline, offline_coop, online, online_coop, legend, team_play_lobby, spectate };
enum class MatchScreen : uint8_t { radar, name_plate, home_dots, away_dots, power_gauge, cursor, stamina, time_score, opponent_names, spectator_cursor, set_piece_guides };
enum class Volume : uint8_t { menu_effects, music, commentary, crowd, announcements, stadium_music, pitch };

// The kinds of camera in the order in which the page goes round them, with the three values it shows beside them (below 0: shown as unused).
struct CameraKind { uint8_t number; SettingWord name; int8_t zoom, height, angle; };
std::span<const CameraKind> camera_kinds();

// A user's controls. The rows are those of "Edit Personal Preset" below the name.
enum class PresetRow : uint8_t { commands, cursor_change, next_player, cursor_type, pass_support, through_ball, shot, directional, target, positioning, auto_feint, auto_sliding, teammates, kCount };
inline constexpr size_t kPresets = 32, kPresetRows = size_t(PresetRow::kCount);
std::span<const Setting> preset_rows();
SettingWord preset_help(PresetRow row, uint8_t value);   // it follows the value
struct Preset {
  std::string name;                          // empty: "User" and its number
  std::array<uint8_t, kPresetRows> rows{};
  bool cross = false;                       // the player is moved with the cross, not with the left stick
  PadCommands custom;
};
Preset first_preset();
void begin_commands(Preset& p, PadSet set);   // the answer on the page of the two kinds

class SystemSettings {
 public:
  SystemSettings();   // as with a fresh system file

  uint8_t get(SettingPage page, size_t row) const { return values_[size_t(page)].at(row); }
  template <typename Row> uint8_t get(SettingPage page, Row row) const { return get(page, size_t(row)); }
  void set(SettingPage page, size_t row, uint8_t value);   // no further than the row's last value; the graphics quality takes its rows with it
  std::span<const SettingWord> choices(SettingPage page, size_t row, bool custom) const;   // custom: the graphics quality can be "Custom"

  bool started = false;        // the questions of the first start have been answered
  uint8_t theme = 0;           // of the main menu
  bool theme_seen = false;     // the page has been visited: no mark at it any more
  std::array<Preset, kPresets> presets;
  uint8_t preset = 0;          // the one in use
  enum TrackList : uint8_t { in_menus, in_highlights, kTrackLists };
  std::array<std::set<int>, kTrackLists> silent;   // songs without a tick, by the game's number for them

  // As lines "name=value". What cannot be read or is out of range stays as it is at first.
  std::string lines() const;
  bool read_line(std::string_view line);   // whether it was one of these

 private:
  static constexpr size_t kMostRows = 16;
  std::array<std::array<uint8_t, kMostRows>, size_t(SettingPage::kCount)> values_{};
};

inline constexpr size_t kGraphicsQuality = 0;
inline constexpr uint8_t kCustomQuality = 3;
// The themes of the main menu in the order of their page (table 0x142697070): the club, and the number in the name of its pictures, which the files and a
// capture with Arsenal's give.
struct Theme { uint32_t team; uint8_t pictures; };   // team 0: the game's own
inline constexpr Theme kThemes[] = {{0, 0}, {101, 5}, {100, 3}, {120, 2}, {108, 1}, {127, 4}};

// "VS COM Record": 28 names, and what stands beside them as long as no match has been played.
struct RecordRow { uint32_t name; std::string_view empty; };
std::span<const RecordRow> com_record_rows();

}  // namespace pes::menu
