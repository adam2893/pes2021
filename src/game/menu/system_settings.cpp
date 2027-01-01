#include "menu/system_settings.h"

#include <algorithm>
#include <charconv>
#include <vector>

namespace pes::menu {
namespace {

using W = SettingWord;

constexpr W kOnOff[]{{7077902}, {7077903}};
constexpr W kOffOn[]{{7077903}, {7077902}};
constexpr W kLowMediumHigh[]{{3211336}, {3211335}, {3211334}}, kLowHigh[]{{3211336}, {3211334}}, kOffMediumHigh[]{{7077903}, {3211335}, {3211334}};
constexpr W kQuality[]{{3211336}, {3211335}, {3211334}, {327728}};   // the last one only when a row has been changed by itself (0x140B2D140)

// The fourteen kinds that the original has a word for (0x140EA0820); the page goes round eleven of them.
constexpr W kCameraWords[]{{917533}, {917509}, {917514}, {917531}, {327728}, {917536}, {917537}, {917534}, {917535}, {917510}, {917526}, {917530}, {917538}, {917539}};
constexpr CameraKind kCameraKinds[]{
    {7, {917534}, -1, -1, -1}, {5, {917536}, 2, 2, -1}, {0, {917533}, 9, 7, 0},   {1, {917509}, 5, 7, 0},   {2, {917514}, 1, 7, 0},   {3, {917531}, 2, 2, 0},
    {11, {917530}, -1, -1, -1}, {8, {917535}, -1, -1, -1}, {9, {917510}, -1, -1, -1}, {10, {917526}, -1, -1, -1}, {12, {917538}, 2, 3, 6}};

constexpr Setting camera(std::string_view key, uint32_t name, uint32_t help, uint8_t first) { return {key, {name}, help, kCameraWords, 13, first}; }
constexpr Setting kCameras[]{   // names 0x140EA07A0, explanations 0x140AE7D00
    camera("offline", 3211341, 13500723, 12), camera("offline_coop", 3211342, 13500724, 12), camera("online", 3211343, 13500725, 5), camera("online_coop", 3211344, 13500726, 5),
    camera("legend", 3211345, 13500727, 9), camera("team_play_lobby", 3211346, 13500728, 5), camera("spectate", 65597, 13500736, 7)};

constexpr W kRadar[]{{983043}, {983043, 983055}, {36700179}};
constexpr W kDots[]{{7077944}, {4456463}, {4456464}, {4456465}, {4456466}, {4456467}, {4456468}, {4456469}, {4456470}, {4456471}};
constexpr W kSpectatorCursor[]{{32964610}, {2162688}, {7077903}};
constexpr Setting on_off(std::string_view key, W name, uint32_t help, bool on) { return {key, name, help, kOnOff, 1, uint8_t(on ? 0 : 1)}; }
constexpr Setting kMatchScreen[]{   // names 0x142693AA0, explanations 0x142693E40
    {"radar", {786560}, 13500659, kRadar, 2, 0}, on_off("name_plate", {786568}, 13500712, true), {"home_dots", {786561}, 13500660, kDots, 9, 0},
    {"away_dots", {786562}, 13500660, kDots, 9, 0}, on_off("power_gauge", {786563}, 13500661, true), on_off("cursor", {65569}, 13500486, true),
    on_off("stamina", {786520}, 3408097, false), on_off("time_score", {983050, 983053}, 13500662, true), on_off("opponent_names", {983057}, 13500664, false),
    {"spectator_cursor", {65596}, 13500735, kSpectatorCursor, 2, 0}, on_off("set_piece_guides", {786569}, 13500713, true)};

constexpr Setting volume(std::string_view key, uint32_t name, uint32_t help) { return {key, {name}, help, {}, 15, 15}; }
constexpr Setting kAudio[]{   // names 0x142694370, explanations 0x142694390
    volume("menu_effects", 393260, 13434899), volume("music", 393230, 13434900), volume("commentary", 393228, 13434901), volume("crowd", 393261, 13434902),
    volume("announcements", 393262, 13434903), volume("stadium_music", 393263, 13434904), volume("pitch", 393264, 13434905)};
constexpr Setting kSpeed[]{{"speed", {786452}, 0, {}, 4, 2, -2}};
constexpr Setting kBrightness[]{{"contrast", {3211339}, 0, {}, 100, 50}, {"brightness", {3211272}, 0, {}, 100, 50}};
constexpr Setting kVibration[]{{"vibration", {3211313}, 0, kOnOff, 1, 0}};
constexpr Setting kOfficial[]{{"feature_restrictions", {3211340}, 0, kOnOff, 1, 1}};

constexpr uint32_t kPercent = 36831271;
constexpr W kScale[]{{kPercent, 0, 50}, {kPercent, 0, 55}, {kPercent, 0, 60}, {kPercent, 0, 65}, {kPercent, 0, 70}, {kPercent, 0, 75},
                     {kPercent, 0, 80}, {kPercent, 0, 85}, {kPercent, 0, 90}, {kPercent, 0, 95}, {kPercent, 0, 100}};
template <size_t N> constexpr Setting graphics(std::string_view key, uint32_t name, const W (&choices)[N], uint8_t first) { return {key, {name}, 0, choices, uint8_t(N - 1), first}; }
constexpr Setting kVideo[]{   // names 0x140B2C740; the first values are those of "Medium", which a fresh system file had on the machine of the test
    graphics("quality", 3211318, kQuality, 1), graphics("depth_of_field", 3211319, kOffOn, 1), graphics("resolution_scale", 3211320, kScale, 10),
    graphics("texture_filtering", 3211321, kLowMediumHigh, 1), graphics("motion_blur", 3211322, kOffOn, 1), graphics("bloom", 3211323, kOffOn, 1),
    graphics("ambient_occlusion", 3211324, kOffMediumHigh, 1), graphics("shadows", 3211325, kLowHigh, 1), graphics("post_processing", 3211326, kOffOn, 1),
    graphics("lens_simulation", 3211327, kLowHigh, 1), graphics("effects", 3211328, kLowHigh, 1), graphics("cloth_simulation", 3211329, kOffOn, 1),
    graphics("pitchside", 3211330, kLowMediumHigh, 1), graphics("turf", 3211331, kLowMediumHigh, 1), graphics("goal_net", 3211332, kLowHigh, 1),
    graphics("spectators", 3211333, kLowMediumHigh, 1)};
constexpr std::array<std::array<uint8_t, 15>, 3> kQualities{{   // what Low, Medium and High make of the other rows (0x1414DB710); the scale as a place in kScale
    {0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {1, 10, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {1, 10, 2, 1, 1, 2, 1, 1, 1, 1, 1, 2, 2, 1, 2}}};

constexpr SettingPageInfo kPages[]{
    {"camera", 3211317, 0, 3, kCameras},         {"match_screen", 3211274, 0, 5, kMatchScreen}, {"audio", 393217, 0, 4, kAudio}, {"game", 3211280, 13500603, 5, kSpeed},
    {"picture", 3211314, 13500729, 4, kBrightness}, {"video", 3211315, 0, 0, kVideo},              {"controller", 3211312, 13500721, 4, kVibration},
    {"official", 3211316, 13500730, 4, kOfficial}};
static_assert(std::size(kPages) == size_t(SettingPage::kCount));

constexpr W kCommands[]{{327751}, {327752}, {327728}};
constexpr W kCursorChange[]{{7078081}, {7077912}, {7077910}, {65546}};
constexpr W kCursorType[]{{65547}, {7077903}, {65586}, {32964610}, {4521987}};
constexpr uint32_t kLevel = 7078219;
constexpr W kPassSupport[]{{7077903}, {kLevel, 0, 1}, {kLevel, 0, 2}, {kLevel, 0, 3}};
constexpr W kShot[]{{4522025}, {4522026}, {327746}};
constexpr W kSliding[]{{7078081}, {64880678}, {7077903}};
constexpr W kTeammates[]{{327747}, {327746}};
template <size_t N> constexpr Setting control(std::string_view key, uint32_t name, const W (&choices)[N], uint8_t first) { return {key, {name}, 0, choices, uint8_t(N - 1), first}; }
constexpr Setting kPresetRowTable[]{   // the rows 0x142679A38, each made by its own function from 0x140AD4290 on
    control("commands", 327680, kCommands, 0), control("cursor_change", 327688, kCursorChange, 1), control("next_player", 4522050, kOnOff, 0),
    control("cursor_type", 65557, kCursorType, 1), control("pass_support", 60948545, kPassSupport, 1), {"through_ball", {4522027}, 0, std::span(kShot).first(2), 1, 0},
    control("shot", 4522028, kShot, 0), control("directional_guide", 4522029, kOnOff, 0), control("target_guide", 4522030, kOnOff, 1),
    control("positioning_guide", 4522031, kOnOff, 0), control("auto_feint", 4522032, kOnOff, 0), control("auto_sliding", 4522020, kSliding, 1),
    control("teammates", 327745, kTeammates, 0)};
static_assert(std::size(kPresetRowTable) == kPresetRows);

// Names 0x1434ADEE0; the values as seen in the running original with a fresh system file.
constexpr RecordRow kRecord[]{
    {43253778, "0"}, {43253779, "0"}, {43253780, "0"}, {43253781, "0"}, {1703981, "-"}, {43253800, "0"}, {43253767, "0"}, {43253783, "0"}, {43253784, "0"}, {43253785, "0"},
    {43253810, "-"}, {43253798, "0"}, {43253802, "-"}, {43253789, "0"}, {43253791, "0"}, {43253792, "0"}, {43254017, "0.00"}, {43254018, "0.00"}, {43254022, "0.00"},
    {45940852, "0.00"}, {43254026, "-"}, {43254027, "-"}, {43254023, "0.00"}, {43254024, "0.00"}, {43254025, "0.00"}, {43254021, "0.00"}, {43254019, "0.00"}, {43254020, "0.00"}};

std::string lower_part(std::string_view page, std::string_view row) { return std::string(page) + "." + std::string(row); }

// "key=number" with a number no greater than `most`.
template <typename To>
bool take(std::string_view line, std::string_view key, int most, To& to) {
  if (!line.starts_with(key) || line.size() <= key.size() || line[key.size()] != '=') return false;
  const std::string_view number = line.substr(key.size() + 1);
  int v = 0;
  const auto [end, error] = std::from_chars(number.data(), number.data() + number.size(), v);
  if (error == std::errc{} && end == number.data() + number.size() && v >= 0 && v <= most) to = To(v);
  return true;
}

constexpr std::string_view kTrackKeys[]{"silent_in_menus=", "silent_in_highlights="};

template <typename Numbers>
std::string listed(const Numbers& numbers) {
  std::string out;
  for (const auto n : numbers) out += (out.empty() ? "" : ",") + std::to_string(n);
  return out;
}

std::vector<int> numbers(std::string_view text) {   // what is no number ends the list
  std::vector<int> out;
  for (const char *at = text.data(), *end = at + text.size(); at < end;) {
    int v = 0;
    const auto [next, error] = std::from_chars(at, end, v);
    if (error != std::errc{}) break;
    out.push_back(v);
    at = next < end ? next + 1 : end;
  }
  return out;
}

// Both halves of a set made by the user in one line.
bool take_custom(std::string_view line, std::string_view key, PadCommands& to) {
  if (!line.starts_with(key)) return false;
  const auto all = numbers(line.substr(key.size()));
  PadCommands c;
  if (all.size() != 2 * kPadButtons) return true;
  for (size_t i = 0; i < all.size(); ++i) {
    if (all[i] < 0 || all[i] >= int(kPadButtons)) return true;
    (i < kPadButtons ? c.attack : c.defence)[i % kPadButtons] = uint8_t(all[i]);
  }
  if (c.valid()) to = c;
  return true;
}

}  // namespace

std::span<const RecordRow> com_record_rows() { return kRecord; }

std::string words(const SettingWord& w, const TextOf& text) {
  std::string out = text(w.text);
  if (w.number >= 0)
    if (const size_t at = out.find("%d"); at != std::string::npos) out.replace(at, 2, std::to_string(w.number));
  return w.joined ? out + "/" + text(w.joined) : out;
}

const SettingPageInfo& info(SettingPage page) { return kPages[size_t(page)]; }
std::span<const CameraKind> camera_kinds() { return kCameraKinds; }
std::span<const Setting> preset_rows() { return kPresetRowTable; }

// 0x140AD51B0 and the tables behind 0x142679A78.
SettingWord preset_help(PresetRow row, uint8_t value) {
  static constexpr uint32_t kCursor[]{13500490, 13500498, 13500488, 13500497}, kNext[]{18415713, 18415714}, kPass[]{18415709, 18415710, 18415711, 18415712},
      kThrough[]{18415680, 18415681}, kShots[]{18415683, 18415684, 18415682}, kDirection[]{18415685, 18415692}, kTargets[]{18415686, 18415692},
      kPositions[]{18415687, 18415688}, kFeint[]{18415690, 18415691}, kSlide[]{18415649, 18415650, 18415651}, kMates[]{13369368, 13369369};
  const auto of = [value](std::span<const uint32_t> texts) { return SettingWord{texts[std::min<size_t>(value, texts.size() - 1)]}; };
  switch (row) {
    case PresetRow::commands: return {18415704};
    case PresetRow::cursor_change: return of(kCursor);
    case PresetRow::next_player: return of(kNext);
    case PresetRow::cursor_type: return {13500486};
    case PresetRow::pass_support: return of(kPass);
    case PresetRow::through_ball: return of(kThrough);
    case PresetRow::shot: return of(kShots);
    case PresetRow::directional: return of(kDirection);
    case PresetRow::target: return of(kTargets);
    case PresetRow::positioning: return of(kPositions);
    case PresetRow::auto_feint: return of(kFeint);
    case PresetRow::auto_sliding: return of(kSlide);
    case PresetRow::teammates: return of(kMates);
    case PresetRow::kCount: break;
  }
  return {};
}

Preset first_preset() {
  Preset p;
  for (size_t i = 0; i < kPresetRows; ++i) p.rows[i] = kPresetRowTable[i].first;
  return p;
}

// 0x140ABE960: the second kind also takes the place of the set the user has made, the first one does not.
void begin_commands(Preset& p, PadSet set) {
  p.rows[size_t(PresetRow::commands)] = uint8_t(set);
  if (set == PadSet::alternate) p.custom = pad_set(set, p.custom);
}

SystemSettings::SystemSettings() {
  for (size_t p = 0; p < std::size(kPages); ++p)
    for (size_t r = 0; r < kPages[p].rows.size(); ++r) values_[p][r] = kPages[p].rows[r].first;
  presets.fill(first_preset());
}

void SystemSettings::set(SettingPage page, size_t row, uint8_t value) {
  auto& rows = values_[size_t(page)];
  rows.at(row) = std::min(value, info(page).rows[row].most);
  if (page != SettingPage::video) return;
  if (row != kGraphicsQuality) rows[kGraphicsQuality] = kCustomQuality;
  else if (rows[row] < kQualities.size()) std::copy(kQualities[rows[row]].begin(), kQualities[rows[row]].end(), rows.begin() + 1);
}

std::span<const SettingWord> SystemSettings::choices(SettingPage page, size_t row, bool custom) const {
  const auto all = info(page).rows[row].choices;
  return page == SettingPage::video && row == kGraphicsQuality && !custom ? all.first(kCustomQuality) : all;
}

std::string SystemSettings::lines() const {
  std::string out;
  const auto line = [&out](std::string_view key, int value) { out += std::string(key) + "=" + std::to_string(value) + "\n"; };
  line("started", started);
  line("theme", theme);
  line("theme_seen", theme_seen);
  for (size_t p = 0; p < std::size(kPages); ++p)
    for (size_t r = 0; r < kPages[p].rows.size(); ++r) line(lower_part(kPages[p].key, kPages[p].rows[r].key), values_[p][r]);
  line("preset", preset);
  for (size_t i = 0; i < kTrackLists; ++i)
    if (!silent[i].empty()) out += std::string(kTrackKeys[i]) + listed(silent[i]) + "\n";
  const Preset fresh = first_preset();
  for (size_t i = 0; i < kPresets; ++i) {   // only what is not as at first: most of the 32 are never touched
    const std::string key = "preset" + std::to_string(i + 1);
    if (!presets[i].name.empty()) out += key + ".name=" + presets[i].name + "\n";
    for (size_t r = 0; r < kPresetRows; ++r)
      if (presets[i].rows[r] != fresh.rows[r]) line(lower_part(key, kPresetRowTable[r].key), presets[i].rows[r]);
    if (presets[i].cross) line(lower_part(key, "cross"), 1);
    if (presets[i].custom != fresh.custom) out += key + ".custom=" + listed(presets[i].custom.attack) + "," + listed(presets[i].custom.defence) + "\n";
  }
  return out;
}

bool SystemSettings::read_line(std::string_view line) {
  if (take(line, "started", 1, started) || take(line, "theme", int(std::size(kThemes)) - 1, theme) || take(line, "theme_seen", 1, theme_seen) ||
      take(line, "preset", int(kPresets) - 1, preset))
    return true;
  for (size_t p = 0; p < std::size(kPages); ++p)
    for (size_t r = 0; r < kPages[p].rows.size(); ++r)
      if (take(line, lower_part(kPages[p].key, kPages[p].rows[r].key), kPages[p].rows[r].most, values_[p][r])) return true;
  for (size_t i = 0; i < kTrackLists; ++i)
    if (line.starts_with(kTrackKeys[i])) {
      const auto ids = numbers(line.substr(kTrackKeys[i].size()));
      silent[i] = {ids.begin(), ids.end()};
      return true;
    }
  if (!line.starts_with("preset")) return false;
  for (size_t i = 0; i < kPresets; ++i) {
    const std::string key = "preset" + std::to_string(i + 1);
    if (line.starts_with(key + ".name=")) { presets[i].name = line.substr(key.size() + 6); return true; }
    if (take(line, lower_part(key, "cross"), 1, presets[i].cross) || take_custom(line, key + ".custom=", presets[i].custom)) return true;
    for (size_t r = 0; r < kPresetRows; ++r)
      if (take(line, lower_part(key, kPresetRowTable[r].key), kPresetRowTable[r].most, presets[i].rows[r])) return true;
  }
  return false;
}

}  // namespace pes::menu
