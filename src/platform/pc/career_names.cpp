#include "pc/career_names.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

#include "formats/pesdb/pesdb.h"
#include "ml/general_settings.h"
#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/venue_table.h"

namespace pes::platform {

using pes::ml::TextValue;

std::string date_text(pes::ml::view::Day day) {
  if (!day) return "-";
  char b[24];
  std::snprintf(b, sizeof b, "%04d-%02d-%02d", day.year, day.month, day.day);
  return b;
}
std::string date_text(uint32_t date) { return date_text(pes::ml::view::day_of(date)); }

std::string grouped(int64_t number) {
  std::string out = std::to_string(number);
  for (size_t i = out.size(); i > (number < 0 ? 4u : 3u); i -= 3) out.insert(i - 3, ",");
  return out;
}

std::string money_text(int64_t hundreds) {
  std::string s = std::to_string(std::abs(hundreds * 100));
  for (size_t at = s.size(); at > 3;) s.insert(at -= 3, ",");
  return hundreds < 0 ? "-" + s : s;
}

std::string fill_places(std::string_view text, const std::vector<std::string>& values) {
  std::string out;
  size_t next = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] != '%' || i + 1 == text.size()) { out += text[i]; continue; }
    if (text[i + 1] == '%') { out += '%'; ++i; continue; }
    size_t k = i + 1, n = 0;
    const auto digits = [&] { size_t v = 0; while (k < text.size() && text[k] >= '0' && text[k] <= '9') v = v * 10 + size_t(text[k++] - '0'); return v; };
    n = digits();
    const bool numbered = k < text.size() && text[k] == '$' && n > 0;
    const size_t width_at = numbered ? ++k : i + 1;
    const size_t width = numbered ? digits() : n;
    if (k >= text.size() || (text[k] != 's' && text[k] != 'd') || width > 20) { out += text[i]; continue; }
    const size_t which = numbered ? n - 1 : next++;
    if (which < values.size()) {
      if (values[which].size() < width) out.append(width - values[which].size(), text[width_at] == '0' ? '0' : ' ');
      out += values[which];
    }
    if (numbered && k + 1 < text.size() && text[k + 1] == '|') ++k;
    i = k;
  }
  return out;
}

std::string fold_name(std::string_view name) {
  static constexpr std::string_view kFrom0xC0 =  // the base letters of U+00C0 to U+017F
      "aaaaaaaceeeeiiiidnooooo ouuuuypsaaaaaaaceeeeiiiidnooooo ouuuuypy"
      "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkkllllllllll"
      "nnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
  static_assert(kFrom0xC0.size() == 0x180 - 0xC0);
  std::string out;
  for (size_t i = 0; i < name.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(name[i]);
    if (c >= 0xC3 && c <= 0xC5 && i + 1 < name.size()) out += kFrom0xC0[size_t((c & 0x1F) << 6 | (static_cast<unsigned char>(name[++i]) & 0x3F)) - 0xC0];
    else out += c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : char(c);
  }
  return out;
}

constexpr uint32_t kFirstCup = 2;   // the European Club Championship, then the European Masters Cup, the European Super Cup and the South American Championship

CareerNames::CareerNames(const pes::vfs::Vfs& vfs, const std::string& language) {
  const auto file = [&](const char* name) { return vfs.read(std::string("common/etc/pesdb/") + name); };
  {
    const auto b = file("Player.bin");
    for (auto& p : pes::pesdb::parse_players(b.data(), b.size())) {
      listed_players_.emplace(p.id, std::move(p.names[3]));
      players_.emplace(p.id, std::move(p.names[2].empty() ? p.names[0] : p.names[2]));
    }
  }
  {
    const auto b = file("Team.bin");
    for (auto& t : pes::pesdb::parse_teams(b.data(), b.size())) {
      if (!t.national && !t.selection) clubs_.emplace_back(t.id, t.name);
      teams_.emplace(t.id, std::move(t.name));
    }
    std::sort(clubs_.begin(), clubs_.end(), [](const auto& a, const auto& c) { return a.second < c.second; });
  }
  {
    const auto b = file("CompetitionRegulation.bin");
    for (auto& r : pes::pesdb::parse_regulations(b.data(), b.size())) {
      std::string name = pes::pesdb::regulation_name(r, language);
      if (name.empty()) name = r.name_en;
      competitions_.emplace(r.id, name.empty() ? r.code : name);
      competition_pictures_.emplace(r.id, r.comp_id);
    }
  }
  {
    const auto b = file("Coach.bin");
    for (auto& c : pes::pesdb::parse_coaches(b.data(), b.size())) coaches_.emplace(c.id, Coach{std::move(c.name), c.country});
  }
  {
    const auto b = file("Country.bin");
    auto countries = pes::pesdb::parse_countries(b.data(), b.size());
    std::sort(countries.begin(), countries.end(), [](const auto& a, const auto& c) { return std::pair(a.place, a.id) < std::pair(c.place, c.id); });   // 0x140C9DEE0
    for (auto& c : countries) {
      country_list_.push_back({c.id, c.confederation});
      std::string& name = c.names[language];
      countries_.emplace(c.id, std::move(name.empty() ? c.names["eng"] : name));
    }
  }
  {
    const auto raw = file("Stadium.bin");
    stadiums_ = pes::ml::ground_names(pes::pesdb::unwrap(raw.data(), raw.size()));
  }
  const std::string texts = language + "/string/all.str";
  const auto add = [&](const std::vector<uint8_t>& b) { texts_.add(b.data(), b.size()); };
  if (vfs.from_mod(texts)) {   // the game's below the mod's, which may lack some or be damaged (the menus report that)
    try { add(vfs.read_game(texts)); } catch (const std::exception&) {}
    try { add(vfs.read(texts)); } catch (const std::exception&) {}
  } else {
    add(vfs.read(texts));
  }
  for (const auto& [regulation, competition] : competition_pictures_)
    if (const size_t which = competition - kFirstCup; competition >= kFirstCup && which < cups_.size() && cups_[which].empty()) cups_[which] = whole_competition(int(regulation));
}

std::string CareerNames::player_by_id(uint32_t id) const {
  const auto it = players_.find(id);
  return it == players_.end() || it->second.empty() ? "player " + std::to_string(id) : it->second;
}

std::string CareerNames::player(const pes::ml::World& w, uint32_t index) const {
  return index < w.players.size() ? player_by_id(w.players[index].id30) : "-";
}

std::string CareerNames::listed_player(const pes::ml::World& w, uint32_t index) const {
  const std::string listed = index < w.players.size() ? listed_player_by_id(w.players[index].id30) : "";
  return listed.empty() ? player(w, index) : listed;
}

std::string CareerNames::listed_player_by_id(uint32_t id) const {
  const auto it = listed_players_.find(id);
  return it == listed_players_.end() ? "" : it->second;
}

std::string CareerNames::team(uint32_t handle) const {
  if (handle == 0xFFFFFFFFu) return "-";
  const auto it = teams_.find(pes::ml::view::team_id(handle));
  return it == teams_.end() || it->second.empty() ? "team " + std::to_string(pes::ml::view::team_id(handle)) : it->second;
}

std::string CareerNames::text(uint32_t number, const std::vector<std::string>& values) const {
  const auto t = game_text(number);
  return t ? fill_places(*t, values) : std::string();
}

std::optional<std::string> CareerNames::game_text(uint32_t number) const {
  const auto t = texts_.find(number);
  if (!t) return std::nullopt;
  std::string out(*t);
  for (size_t at = 0; (at = out.find("\x11n", at)) != std::string::npos;) {
    const size_t which = at + 2 < out.size() ? size_t(uint8_t(out[at + 2]) - 'a') : cups_.size();
    if (which >= cups_.size()) { at += 2; continue; }
    out.replace(at, 3, cups_[which]);
    at += cups_[which].size();
  }
  return out;
}

uint32_t CareerNames::competition_picture(int reg) const {
  const auto it = competition_pictures_.find(uint32_t(reg));
  return it == competition_pictures_.end() ? 0 : it->second;
}

std::string CareerNames::whole_competition(int reg) const {
  const uint32_t of = competition_picture(reg);
  uint32_t first = uint32_t(reg);
  for (const auto& [id, picture] : competition_pictures_)
    if (of && picture == of) first = std::min(first, id);
  return competition(int(first));
}

std::string CareerNames::competition(int reg) const {
  const auto it = competitions_.find(uint32_t(reg));
  return it == competitions_.end() || it->second.empty() ? "competition " + std::to_string(reg) : it->second;
}

std::string CareerNames::country(int id) const {
  const auto it = countries_.find(uint32_t(id));
  return it == countries_.end() || it->second.empty() ? "country " + std::to_string(id) : it->second;
}

CareerNames::Coach CareerNames::coach(uint32_t id) const {
  const auto c = coaches_.find(id);
  return c == coaches_.end() ? Coach{} : c->second;
}
std::string CareerNames::stadium(int id) const {
  const auto it = stadiums_.find(id);
  return it == stadiums_.end() || it->second.empty() ? "stadium " + std::to_string(id) : it->second;
}

std::vector<std::pair<uint32_t, std::string>> CareerNames::find_clubs(const std::string& part) const {
  const std::string want = fold_name(part);
  std::vector<std::pair<uint32_t, std::string>> out;
  for (const auto& club : clubs_) {
    const std::string name = fold_name(club.second);
    if (name == want || std::to_string(club.first) == want) return {club};
    if (name.find(want) != std::string::npos) out.push_back(club);
  }
  return out;
}

namespace {
// 0x141567760: the currency's text has the sign and the number in its first place; the second one no amount of the game fills.
std::string money_of(const CareerNames& names, const pes::ml::World& w, int64_t hundreds, bool with_plus) {
  constexpr std::array<uint32_t, 5> kSigns{1639057, 1639059, 1639058, 1639060, 1639061};
  constexpr uint32_t kPlus = 1573145, kMinus = 7077986;
  const int64_t n = pes::ml::shown_money(w, hundreds);
  const std::string sign = n < 0 ? names.text(kMinus) : with_plus ? names.text(kPlus) : "";
  std::string out = names.text(kSigns.at(size_t(w.preferences.currency)), {sign + grouped(n < 0 ? -n : n), ""});
  while (out.ends_with(' ')) out.pop_back();
  return out;
}
}  // namespace

std::string CareerNames::amount(const pes::ml::World& w, int64_t hundreds) const { return money_of(*this, w, hundreds, false); }
std::string CareerNames::signed_amount(const pes::ml::World& w, int64_t hundreds) const { return money_of(*this, w, hundreds, true); }
std::string CareerNames::money_sign(const pes::ml::World& w) const { return amount(w, 0).substr(0, amount(w, 0).find(' ')); }

std::string CareerNames::days_out(int days) const {
  constexpr uint32_t kDays = 1639085, kWeeks = 1704276, kMonths = 42008849;
  if (days <= 0) return "";
  if (days < 7) return text(kDays, {std::to_string(days)});
  if (days < 31) return text(kWeeks, {std::to_string(days / 7)});
  return text(kMonths, {std::to_string(int(float(days) / 31.0f + 0.5f))});
}

std::string CareerNames::value(const pes::ml::World& w, const TextValue& v, const std::string& manager, const std::vector<uint64_t>& players) const {
  constexpr uint32_t kJanuary = 1638812, kDate = 7078092;
  switch (v.kind) {
    case TextValue::Kind::Coach: return v.value ? coach(uint32_t(v.value)).name : manager;
    case TextValue::Kind::Country: return country(int(v.value));
    case TextValue::Kind::Player: {
      if (players.size() < 2) return listed_player(w, pes::ml::view::player_of(v.value).value_or(UINT32_MAX));
      std::string all;
      for (const uint64_t p : players) all += (all.empty() ? "" : ", ") + listed_player(w, pes::ml::view::player_of(p).value_or(UINT32_MAX));
      return all;
    }
    case TextValue::Kind::Team: return team(uint32_t(v.value));
    case TextValue::Kind::Competition: return competition(int(v.value));
    case TextValue::Kind::Round: return competition(int(uint32_t(v.value))) + " " + text(uint32_t(v.value >> 32));
    case TextValue::Kind::Number: return std::to_string(int64_t(v.value));
    case TextValue::Kind::Money: return amount(w, int64_t(v.value));
    case TextValue::Kind::Salary: return amount(w, pes::ml::shown_salary(w, int32_t(v.value)));
    case TextValue::Kind::Month: return text(kJanuary + uint32_t(std::clamp(pes::ml::date_month(uint32_t(v.value)), 1, 12) - 1));
    case TextValue::Kind::Date: {
      const pes::ml::view::Day d = pes::ml::view::day_of(uint32_t(v.value));
      return d ? text(kDate, {std::to_string(d.year), std::to_string(d.month), std::to_string(d.day)}) : date_text(d);
    }
    case TextValue::Kind::Text: return line(w, {uint32_t(v.value), {{TextValue::Kind::Number, uint64_t(int64_t(v.value) >> 32)}}}, manager);
    case TextValue::Kind::Names: return line(w, {uint32_t(v.value), {{TextValue::Kind::Text, v.value >> 32}}}, manager);
    case TextValue::Kind::DaysOut: return days_out(int(v.value));
    case TextValue::Kind::Group: {
      constexpr uint32_t kLetter = 60948499, kNumber = 5111821;
      const auto reg = w.reg_words.find(int(v.value));
      if (reg == w.reg_words.end()) return {};
      const int naming = reg->second.group_naming(), place = reg->second.group_index();
      if (naming == 1) return text(kLetter, {std::string(1, char('A' + place))});
      return naming == 0 ? text(kNumber, {std::to_string(place + 1)}) : "";
    }
    case TextValue::Kind::None: break;
  }
  return {};
}

std::string CareerNames::line(const pes::ml::World& w, const pes::ml::TextLine& l, const std::string& manager, const std::vector<uint64_t>& players) const {
  std::vector<std::string> values;
  for (const TextValue& v : l.values) values.push_back(value(w, v, manager, players));
  if (l.text == 0 && values.size() == 1) return values.front();  // a name by itself
  if (l.text == 0) return {};   // nothing to say: the round of a cup of one match
  const auto text = game_text(l.text);
  if (!text) return "[text " + std::to_string(l.text) + "]";
  return fill_places(*text, values);
}

}  // namespace pes::platform
