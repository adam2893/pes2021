#include "career_cli.h"

#include <algorithm>
#include <cctype>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "career_session.h"
#include "build_info.h"
#include "line_input.h"
#include "match_log.h"
#include "practice_view.h"
#include "session_log.h"
#include "talk_numbers.h"
#include "match/stand_in.h"
#include "ml/calendar.h"
#include "ml/career.h"
#include "ml/career_texts.h"
#include "ml/mailbox.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/deadline_day.h"
#include "ml/going_on.h"
#include "ml/manager_history.h"
#include "ml/manager_offers.h"
#include "ml/manager_posts.h"
#include "ml/match_exchange.h"
#include "ml/objectives_cycle.h"
#include "ml/played_match.h"
#include "ml/game_plan.h"
#include "ml/player_actions.h"
#include "ml/save_slots.h"
#include "ml/scenes.h"
#include "ml/shirt_numbers.h"
#include "ml/money_view.h"
#include "ml/training_view.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_training.h"
#include "mods_report.h"
#include "pc/career_files.h"
#include "pc/career_names.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"
#include "scout/scout_day.h"
#include "vfs/vfs.h"

namespace pes::platform {

namespace {

using namespace pes::ml;
using view::kNoTeam;

constexpr const char* kPositions[] = {"GK", "CB", "LB", "RB", "DMF", "CMF", "LMF", "RMF", "AMF", "LWF", "RWF", "SS", "CF"};
constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;  // 1 January 9999

// A line that cannot be carried out: the text is the answer to the person who typed it.
struct Refused : std::runtime_error { using std::runtime_error::runtime_error; };
struct Unsupported : Refused { using Refused::Refused; };  // a rule of the original that is not built

std::string lower(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');  // the bytes of accented letters stay, in every locale
  return s;
}

int64_t number(const std::string& s, const char* what) {
  size_t used = 0;
  int64_t v = 0;
  try { v = std::stoll(s, &used, 0); } catch (const std::exception&) { used = 0; }
  if (used == 0 || used != s.size()) throw Refused(std::string(what) + ": \"" + s + "\" is no number");
  return v;
}

// Typed amounts are money as shown; the game counts in hundreds.
int32_t money(const std::string& s, const char* what) {
  std::string digits;
  for (const char c : s) if (c != ',') digits += c;
  const int64_t v = number(digits, what);
  if (v < 0 || v % 100 != 0 || v / 100 > 99999999) throw Refused(std::string(what) + ": whole hundreds from 0 to 9,999,999,900");
  return int32_t(v / 100);
}

uint32_t date_of(const std::string& s) {
  int y = 0, m = 0, d = 0;
  char rest = 0;
  if (std::sscanf(s.c_str(), "%d-%d-%d%c", &y, &m, &d, &rest) != 3 || y < 2000 || y > 9999 || m < 1 || m > 12 || d < 1 || d > month_length(m))
    throw Refused("\"" + s + "\" is no date; write it as 2021-08-31");
  return make_date(y, m, d);
}

struct Line {
  std::string command;
  std::vector<std::string> words;            // without the options
  std::map<std::string, std::string> options;  // key=value
  std::string text() const {
    std::string s;
    for (const std::string& w : words) s += (s.empty() ? "" : " ") + w;
    return s;
  }
  const std::string* option(const char* key) const { const auto it = options.find(key); return it == options.end() ? nullptr : &it->second; }
};

// Words are split at blanks; "..." keeps blanks together, also after key=.
Line parse(const std::string& raw) {
  Line l;
  std::vector<std::string> all;
  std::string word;
  bool quoted = false, any = false;
  for (const char c : raw) {
    if (c == '"') { quoted = !quoted; any = true; continue; }
    if (!quoted && (c == ' ' || c == '\t' || c == '\r')) {
      if (any) all.push_back(word);
      word.clear();
      any = false;
      continue;
    }
    word += c;
    any = true;
  }
  if (any) all.push_back(word);
  for (size_t i = 0; i < all.size(); ++i) {
    const size_t eq = all[i].find('=');
    if (i == 0) l.command = lower(all[i]);
    else if (eq != std::string::npos && eq > 0) l.options[lower(all[i].substr(0, eq))] = all[i].substr(eq + 1);
    else l.words.push_back(all[i]);
  }
  return l;
}

class Program {
 public:
  explicit Program(const CareerProgram& p) : session_(p.data_dir, p.saves_dir, p.language, p.mods_dir) {
    tell_mods(session_.mods, p.mods_dir);
    career_.play_match = [this](const pes::match::Setup& s) { return play(s); };
  }

  int run(std::istream& script) {
    scripted_ = true;
    std::vector<std::string> lines;
    for (std::string raw; std::getline(script, raw);) lines.push_back(raw);
    for (const std::string& raw : lines)  // a log holds the report of a match after the command that played it
      if (raw.rfind("#{\"event\":\"match\"", 0) == 0) logged_reports_[logged(raw, "seed")] = logged(raw, "report");
    for (const std::string& raw : lines) {
      if (done_) break;
      std::printf("> %s\n", raw.c_str());
      line(raw);
      std::fflush(stdout);
    }
    return failed_checks_ ? 2 : 0;
  }

  int run(bool editing, const std::string& log_folder) {
    if (!log_folder.empty()) begin_log(log_folder);
    LineInput in(editing, [this](const std::string& before, const std::string& word) { return completions(before, word); });
    std::printf("Type \"help\" for the commands, \"new\" or \"load\" to begin.%s\n", in.editing() ? " Tab completes commands and names." : "");
    bool warned = false;
    while (!done_) {
      const auto raw = in.read((open_ ? date_text(world().date) : std::string("career")) + "> ");
      if (!raw) {  // the end of the input, Ctrl-D in a terminal
        if (!unsaved_ || warned) break;
        warned = true;
        std::printf("\nThe career has changed since it was saved: \"save\", or once more to leave without it.\n");
        continue;
      }
      warned = false;
      line(*raw);
    }
    log_.event("end", {{"saved", !unsaved_}});
    std::printf("\n");
    return failed_checks_ ? 2 : 0;
  }

 private:
  enum class Names { None, Own, Others, Everyone, Clubs, Teams, Competitions, Talks };
  struct Command {
    const char* name;
    const char* usage;
    const char* help;
    void (Program::*run)(const Line&);
    bool needs_career = true;   // refused before "new" or "load"
    bool while_scene = false;   // also while a scene waits for its answer
    Names names = Names::None;  // what Tab offers after the command, beside `words`
    const char* words = "";     // the settings it knows, and what else Tab offers
    bool changes() const { return run == &Program::begin || run == &Program::load || run == &Program::answer || (needs_career && !while_scene); }
  };
  static const std::vector<Command>& commands();

  World& world() { return career_.world; }
  const Team* club() { return world().user_team(); }
  std::string player(uint32_t i) { return names_->player(world(), i); }
  std::string text(const TextLine& l, const std::vector<uint64_t>& players = {}) { return names_->line(world(), l, manager_, players); }
  std::string field(int f) { return text({player_field_text(f), {}}); }  // an ability or a skill

  // ---- the log of a typed session

  static std::string hex(uint64_t v) { char b[20]; std::snprintf(b, sizeof b, "%016" PRIx64, v); return b; }
  static uint64_t fnv(const char* p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) { h ^= uint8_t(p[i]); h *= 1099511628211ull; }
    return h;
  }

  void begin_log(const std::string& folder) {
    if (!log_.open(folder)) { std::printf("No log of this session: %s cannot be written.\n", log_.path().c_str()); return; }
    std::printf("Log of this session: %s\n", log_.path().c_str());
    char now[32];
    const std::time_t t = std::time(nullptr);
    std::strftime(now, sizeof now, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
    log_.event("session", {{"log", 1}, {"program", kProgramVersion}, {"commit", kProgramCommit}, {"save_version", kWorldSaveVersion}, {"time", now}});
    // What the game's files are: the program file by size and header, the archives by name, the database file by file.
    std::ifstream exe(session_.exe, std::ios::binary | std::ios::ate);
    const int64_t size = exe ? int64_t(exe.tellg()) : 0;
    std::string head(4096, '\0');
    exe.seekg(0);
    exe.read(head.data(), std::streamsize(head.size()));
    SessionLog::Fields database;
    static const std::string kDatabase = "common/etc/pesdb/";
    for (const std::string& path : vfs_.paths(kDatabase)) {
      const std::vector<uint8_t> b = vfs_.read(path);
      database.push_back({path.substr(kDatabase.size()), hex(fnv(reinterpret_cast<const char*>(b.data()), b.size())) + " " + vfs_.source(path)});
    }
    std::string archives;
    for (const std::string& a : vfs_.archives()) archives += (archives.empty() ? "" : " ") + a;
    log_.event("content", {{"program_file", SessionLog::object({{"size", size}, {"header", hex(fnv(head.data(), head.size()))}})}, {"archives", archives},
                           {"files", int64_t(vfs_.file_count())}, {"replaced", int64_t(vfs_.duplicate_count())}, {"database", SessionLog::object(database)}});
    log_.command("chance " + std::to_string(session_.chance_number));
  }

  // The text a log line gives for `key`; only for values without quotation marks of their own.
  static std::string logged(const std::string& line, const std::string& key) {
    const std::string mark = "\"" + key + "\":\"";
    const size_t at = line.find(mark);
    return at == std::string::npos ? "" : line.substr(at + mark.size(), line.find('"', at + mark.size()) - at - mark.size());
  }

  // After a command that can change the career: what it met that is not built, and the fingerprint a replay has to reach.
  void log_state() {
    if (!log_ || !open_) return;
    for (const std::string& s : unported_) if (logged_unported_.insert(s).second) log_.event("unported", {{"text", s}});
    if (scene_ < 0) log_.command("check " + hex(session_fingerprint(world(), career_.rng, career_.alt)));
  }

  void line(const std::string& raw) {
    log_.command(raw);
    if (raw.empty() || raw[0] == '#') return;
    const Line l = parse(raw);
    if (l.command.empty()) return;
    const auto& all = commands();
    const auto it = std::find_if(all.begin(), all.end(), [&](const Command& c) { return l.command == c.name; });
    try {
      if (it == all.end()) throw Refused("no command \"" + l.command + "\"; \"help\" lists them");
      if (it->needs_career && !open_) throw Refused("no career is open: \"new\" or \"load\" first");
      if (it->needs_career && !it->while_scene && scene_ >= 0) throw Refused("a scene waits for your answer: \"answer 1\", \"answer 2\" or \"answer 3\"");
      for (const auto& [key, _] : l.options)
        if ((" " + std::string(it->words)).find(" " + key + "=") == std::string::npos) throw Refused(l.command + " has no setting \"" + key + "\": " + it->usage);
      (this->*it->run)(l);
    } catch (const Unsupported& e) {
      std::printf("Refused: %s\n", e.what());
      log_.event("unsupported", {{"text", e.what()}});
    } catch (const Refused& e) {
      std::printf("Refused: %s\n", e.what());
      log_.event("refused", {{"text", e.what()}});
    } catch (const std::exception& e) {
      std::printf("Failed: %s\n", e.what());
      log_.event("failed", {{"text", e.what()}});
    }
    if (it != all.end() && it->changes()) log_state();
  }

  // ---- Tab

  // The words of `name` that carry on what is typed after the command: for "bruno f" the word "FERNANDES" of "BRUNO FERNANDES".
  static void complete_name(std::set<std::string>& out, const std::string& name, const std::string& typed) {
    std::istringstream in(name);
    const std::vector<std::string> words{std::istream_iterator<std::string>(in), {}};
    const size_t more = size_t(std::count(typed.begin(), typed.end(), ' '));
    for (size_t i = 0; i + more < words.size(); ++i) {
      std::string part = words[i];
      for (size_t k = 1; k <= more; ++k) part += " " + words[i + k];
      if (fold_name(part).compare(0, typed.size(), typed) == 0) out.insert(words[i + more]);
    }
  }

  std::vector<std::string> completions(const std::string& before, const std::string& word) {
    const std::string typed = lower(word);
    std::set<std::string> out;
    const auto offer = [&](const std::string& s) { if (s.compare(0, typed.size(), typed) == 0) out.insert(s); };
    const Line l = parse(before);
    if (l.command.empty()) {
      for (const Command& c : commands()) if (open_ || !c.needs_career) offer(c.name);
      return {out.begin(), out.end()};
    }
    const auto it = std::find_if(commands().begin(), commands().end(), [&](const Command& c) { return l.command == c.name; });
    if (it == commands().end()) return {};
    std::istringstream words(it->words);
    for (std::string w; words >> w;) offer(w);
    if (l.command == "scout") {
      for (const char* g : kGroups) offer(std::string("group=") + g);
      for (const char* a : kRegions) if (*a) offer(std::string("area=") + a);
      for (const char* m : kModes) if (*m) offer(std::string("by=") + m);
    }
    std::string name = fold_name(before);  // what stands after the command
    for (int part = 0; part < 2; ++part) name.erase(0, part ? name.find_first_of(" \t") : name.find_first_not_of(" \t"));
    name.erase(0, name.find_first_not_of(" \t"));
    if (l.text().empty() && typed.empty() && it->names != Names::Own && it->names != Names::Talks) return {out.begin(), out.end()};  // no list of thousands
    name += typed;
    if (it->names == Names::Clubs) { for (const auto& [_, club_name] : names_->find_clubs("")) complete_name(out, club_name, name); return {out.begin(), out.end()}; }
    if (!open_) return {out.begin(), out.end()};
    const World& w = world();
    switch (it->names) {
      case Names::Own: case Names::Others: case Names::Everyone:
        for (uint32_t i = 0; i < w.players.size(); ++i) {
          if (!view::exists(w, i)) continue;
          const bool own = club() && w.players[i].team0 == club()->handle;
          if (it->names == Names::Everyone || own == (it->names == Names::Own)) complete_name(out, player(i), name);
        }
        break;
      case Names::Teams: for (const Team& t : w.teams) complete_name(out, names_->team(t.handle), name); break;
      case Names::Competitions: for (const auto& [reg, _] : w.regs) complete_name(out, names_->competition(reg), name); break;
      case Names::Talks:
        if (!name.empty() && name != typed) break;
        { const auto all = all_talks(); for (size_t i = 0; i < all.size(); ++i) offer(talk_name(all[i], i)); }
        break;
      default: break;
    }
    return {out.begin(), out.end()};
  }

  // ---- finding what a person names

  // Of several players called so, those of his club count first where a command is about his own, then those called exactly so.
  uint32_t player_arg(const std::string& s, bool own = false) {
    if (s.empty()) throw Refused("which player? his number (see \"squad\", \"find\") or his name");
    const std::string digits = s[0] == '#' ? s.substr(1) : s;
    if (std::all_of(digits.begin(), digits.end(), [](unsigned char c) { return std::isdigit(c); }) && !digits.empty()) {
      const int64_t i = number(digits, "player");
      if (i >= int64_t(world().players.size()) || world().players[size_t(i)].id30 == 0) throw Refused("there is no player " + digits);
      return uint32_t(i);
    }
    std::vector<uint32_t> found = find_players(s, world().players.size());
    if (found.empty()) throw Refused("no player is called \"" + s + "\"");
    const auto prefer = [&](const auto& better) {
      if (std::any_of(found.begin(), found.end(), better)) std::erase_if(found, [&](uint32_t i) { return !better(i); });
    };
    if (own) prefer([&](uint32_t i) { return club() && world().players[i].team0 == club()->handle; });
    const std::string want = fold_name(s);
    prefer([&](uint32_t i) { return fold_name(player(i)) == want; });
    if (found.size() == 1) return found[0];
    std::string list;
    for (size_t k = 0; k < found.size() && k < 9; ++k) list += "\n  " + player_line(found[k]);
    throw Refused("more than one player is called so; take his number:" + list);
  }

  std::vector<uint32_t> find_players(const std::string& s, size_t most) {
    const std::string want = fold_name(s);
    std::vector<uint32_t> own, others;
    const World& w = world();
    for (uint32_t i = 0; i < w.players.size(); ++i) {
      if (!view::exists(w, i) || fold_name(player(i)).find(want) == std::string::npos) continue;
      (club() && w.players[i].team0 == club()->handle ? own : others).push_back(i);
    }
    own.insert(own.end(), others.begin(), others.end());
    if (own.size() > most) own.resize(most);
    return own;
  }

  uint32_t club_arg(const std::string& s) {
    const World& w = world();
    if (s.empty()) throw Refused("which club? its number or its name");
    std::vector<uint32_t> found;
    const bool digits = std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); });
    for (const Team& t : w.teams) {
      const std::string name = fold_name(names_->team(t.handle));
      if (digits ? view::team_id(t.handle) == uint32_t(number(s, "club")) : name == fold_name(s)) return t.handle;
      if (!digits && name.find(fold_name(s)) != std::string::npos) found.push_back(t.handle);
    }
    if (found.size() == 1) return found[0];
    if (found.empty()) throw Refused("no club or national team is called \"" + s + "\"");
    std::string list;
    for (size_t i = 0; i < found.size() && i < 12; ++i) list += "\n  " + std::to_string(view::team_id(found[i])) + "  " + names_->team(found[i]);
    throw Refused("more than one team is called so; take the number:" + list);
  }

  int competition_arg(const std::string& s) {
    if (s.empty()) {
      const auto own = view::club_competitions(world());
      if (own.empty()) throw Refused("your club plays in no competition; name one");
      return own[0];
    }
    const bool digits = std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); });
    std::vector<int> found;
    for (const auto& [reg, _] : world().regs) {
      const std::string name = fold_name(names_->competition(reg));
      if (digits ? reg == int(number(s, "competition")) : name == fold_name(s)) return reg;
      if (!digits && name.find(fold_name(s)) != std::string::npos) found.push_back(reg);
    }
    if (found.size() == 1) return found[0];
    if (found.empty()) throw Refused("no competition is called \"" + s + "\"");
    std::string list;
    for (size_t i = 0; i < found.size() && i < 12; ++i) list += "\n  " + std::to_string(found[i]) + "  " + names_->competition(found[i]);
    throw Refused("more than one competition is called so; take the number:" + list);
  }

  // ---- what is shown

  static uint32_t choice(const std::string& v, const auto& names, const char* what) {
    const auto it = std::find_if(std::begin(names), std::end(names), [&](const char* name) { return *name && v == name; });
    if (it != std::end(names)) return uint32_t(it - std::begin(names));
    std::string all;
    for (const char* name : names) if (*name) all += (all.empty() ? "" : ", ") + std::string(name);
    throw Refused(std::string(what) + ": " + all);
  }
  static const char* position(view::Position p) { return kPositions[size_t(p)]; }

  std::string player_line(uint32_t i) {
    const view::PlayerView p = view::player_view(world(), tables_.development, i);
    char b[200];
    std::snprintf(b, sizeof b, "#%-6u %-3s %-24s age %2d  rating %2d  ", i, position(p.position), player(i).c_str(), p.age, p.rating);
    return b + (p.team == kNoTeam ? std::string("no club") : names_->team(p.team));
  }

  std::string match_line(const view::MatchView& m) {
    char b[240];
    std::snprintf(b, sizeof b, "%s  %-26s %5s  %-26s %s", date_text(m.day).c_str(), names_->team(m.home).c_str(), m.goals ? final_score(*m.goals).c_str() : "-", names_->team(m.away).c_str(),
                  names_->competition(m.competition).c_str());
    return b + (m.goals ? how_decided(*m.goals, m.extra_time, names_->team(m.home), names_->team(m.away)) : "");
  }
  // The goals of the whole match, without the penalties.
  static std::string final_score(const pes::competition::MatchGoals& g) { return std::to_string(g.home + g.et_home) + ":" + std::to_string(g.away + g.et_away); }
  static std::string how_decided(const pes::competition::MatchGoals& g, bool extra_time, const std::string& home, const std::string& away) {
    std::string s;
    const bool shoot_out = g.pen_home != g.pen_away;
    if (g.et_home || g.et_away || (shoot_out && extra_time)) s += ", after extra time (" + std::to_string(g.home) + ":" + std::to_string(g.away) + " after 90 minutes)";
    if (shoot_out) s += ", " + (g.pen_home > g.pen_away ? home : away) + " won " + std::to_string(std::max(g.pen_home, g.pen_away)) + ":" + std::to_string(std::min(g.pen_home, g.pen_away)) + " on penalties";
    return s;
  }

  // ---- the manager's matches

  struct PlayedHere { pes::match::Setup setup; pes::match::Report report; bool from_log; };

  // Career::play_match. The stand-in plays, or the log that is repeated brings the report it had.
  pes::match::Report play(const pes::match::Setup& s) {
    const std::string seed = hex(s.seed);
    const auto it = logged_reports_.find(seed);
    const bool from_log = it != logged_reports_.end();
    const pes::match::Report r = from_log ? report_from(it->second) : pes::match::stand_in_match(s, tables_.development.rating);
    log_.event("match", {{"date", date_text(s.match.date)}, {"home", names_->team(s.sides[0].team)}, {"away", names_->team(s.sides[1].team)},
                         {"score", final_score(r.goals) + how_decided(r.goals, s.rules.extra_time, names_->team(s.sides[0].team), names_->team(s.sides[1].team))}, {"seed", seed}, {"report", report_text(r)}});
    played_.push_back({s, r, from_log});
    return r;
  }

  void show_report(const PlayedHere& p) {
    std::printf("    %s\n", p.from_log ? "The log that is repeated gave this result." : "A stand-in played it, not the match engine; it does not know the minutes of the goals.");
    for (size_t side = 0; side < 2; ++side) {
      const auto& players = p.report.players[side];
      std::string goals, assists, ratings;
      const auto add = [&](std::string& to, uint32_t who, const std::string& n) { to += (to.empty() ? "" : ", ") + player(who) + n; };
      const auto times = [](int n) { return n > 1 ? " " + std::to_string(n) : std::string(); };
      if (p.report.goal_list) {
        for (const auto& g : *p.report.goal_list) if (size_t(g.side) == side)
          add(goals, g.scorer, " " + std::to_string(g.minute.minute) + (g.minute.added ? "+" + std::to_string(g.minute.added) : "") + "'" + (g.own_goal ? " (own goal)" : ""));
      } else {
        for (const auto& x : players) if (x.goals) add(goals, x.player, times(x.goals));
        if (!goals.empty()) goals += " (minute unknown)";
      }
      for (const auto& x : players) {
        if (x.assists) add(assists, x.player, times(x.assists));
        if (x.played) add(ratings, x.player, " " + std::to_string(x.rating / 10) + "." + std::to_string(x.rating % 10));
      }
      std::printf("    %s: %s%s%s\n", names_->team(p.setup.sides[side].team).c_str(), goals.empty() ? "no goal" : ("goals " + goals).c_str(), assists.empty() ? "" : "; assists ", assists.c_str());
      if (p.setup.sides[side].managed) std::printf("      ratings: %s\n", ratings.c_str());
    }
  }

  // His match of today, or else the next one.
  const Match& next_match() {
    const World& w = world();
    const Match* m = match_of_today(w);
    if (!m) {
      const auto ahead = view::manager_matches(w, false);
      if (!ahead.empty()) for (const Match& x : w.matches) if (x.record == ahead.front().match && view::day_of(x.date) == ahead.front().day) { m = &x; break; }
    }
    if (!m) throw Refused("no match of yours is fixed");
    return *m;
  }

  // What the next match would be given if it kicked off now.
  void match(const Line&) {
    const World& w = world();
    const Match* m = &next_match();
    const bool today = m == match_of_today(w);
    const pes::match::Setup s = match_setup(w, tables_.development, *m, 0);
    char kick_off[24] = "";
    if (s.hour >= 0) std::snprintf(kick_off, sizeof kick_off, ", kick-off %d:%02d", s.hour, std::max(s.minute, 0));
    const char* round = s.round == 0x33 ? " quarter-final" : s.round == 0x34 ? " semi-final" : s.round == 0x35 ? " final" : "";  // competition/fixtures.h
    std::printf("%s - %s\n  %s%s, %s%s, %s\n", names_->team(s.sides[0].team).c_str(), names_->team(s.sides[1].team).c_str(), names_->competition(s.competition).c_str(), round,
                date_text(m->date).c_str(), kick_off, s.stadium ? names_->stadium(s.stadium).c_str() : "the ground is not chosen yet");
    if (s.rules.leg == 1) std::printf("  Second leg. The first ended %d:%d, seen from the home side of this one.\n", s.rules.first_home, s.rules.first_away);
    if (s.rules.leg != 0 && (s.rules.extra_time || s.rules.penalties))
      std::printf("  If it is level at the end: %s.\n", !s.rules.penalties ? "extra time" : s.rules.extra_time ? "extra time, then penalties" : "penalties");
    if (!today) std::printf("  Not today: both teams as they stand now.\n");
    for (const auto& side : s.sides) {
      if (side.squad.empty()) { std::printf("%s: the squad comes on the day of the match.\n", names_->team(side.team).c_str()); continue; }
      std::printf("%s%s\n  pos name                     rating cond stamina\n", names_->team(side.team).c_str(), side.managed ? " (yours)" : "");
      std::string bench;
      for (size_t k = 0; k < 23; ++k) {  // eleven places, then the twelve the original's line-up fills
        if (side.places[k] < 0) { if (k < 11) std::printf("  %-3s nobody\n", kPositions[side.formation[k]]); continue; }
        const pes::match::SetupPlayer& p = side.squad[size_t(side.places[k])];
        if (k >= 11) { bench += (bench.empty() ? "" : ", ") + player(p.player); continue; }
        std::printf("  %-3s %-24s %6d %4d %7d%s%s\n", kPositions[side.formation[k]], player(p.player).c_str(), view::player_view(w, tables_.development, p.player).rating, p.form, p.fitness,
                    side.places[k] == side.captain ? "  captain" : "", p.available ? "" : "  injured");
      }
      if (side.managed) std::printf("  bench: %s\n", bench.empty() ? "nobody" : bench.c_str());
    }
    std::printf("\"next\" plays it. A stand-in decides it, not the match engine: these two elevens, by the rules the original has for matches between computer clubs.\n"
                "Substitutions, weather, referees, cards and injuries are not in it; tactics and set-piece takers (\"tactics\") do not change it.\n");
  }

  // The match engine's test view of that match, beside the career: it changes nothing here, and its report goes no further than the screen.
  void view_match(const Line& l) {
    const std::string *frames = l.option("frames"), *picture = l.option("picture");
    if (scripted_ && !frames && !picture) {
      std::printf("The test view needs somebody at the window; a session from a file passes it over.\n");
      return;
    }
    const int64_t n = frames ? number(*frames, "frames") : 0;
    if (frames && (n < 1 || n > 1000)) throw Refused("frames: 1 to 1000");
    const pes::match::Setup s = match_setup(world(), tables_.development, next_match(), 0);
    if (s.sides[0].squad.empty() && s.sides[1].squad.empty()) throw Refused("both squads come on the day of the match");
    const ViewedMatch v = viewed_match(s, [&](const auto& side) { return names_->team(side.team); }, [&](const auto& p) { return player(p.player); });
    std::printf("Test view of %s - %s. It decides nothing: \"next\" plays the match as before.\n", v.teams[0].c_str(), v.teams[1].c_str());
    for (size_t side = 0; side < 2; ++side) {
      std::printf("%s%s\n", v.teams[side].c_str(), side == v.user ? " (yours; plays to the right)" : v.sides[side].empty() ? ": the squad comes on the day of the match" : "");
      for (const ViewedPlayer& p : v.sides[side]) std::printf("  %-3s %s\n", kPositions[p.position], p.name.c_str());
    }
    std::printf("Abilities as they stand in the career; form and stamina change nothing there yet. The others only stand, where the coach's formation puts them; the distances are ours.\n");
    std::fflush(stdout);
    if (picture) return save_match_view(data_, v, *picture);
    double seconds = 0;
    if (frames) {
      const auto practice = std::make_unique<Practice>(data_, v.eleven().front().traits, 1);
      const std::vector<float> metres = sprint_of_each(*practice, v, int(n));
      for (size_t i = 0; i < metres.size(); ++i)
        std::printf("  %s, speed %d, acceleration %d: %.2f m in %d frames\n", v.eleven()[i].name.c_str(), v.eleven()[i].traits.runner.speed, v.eleven()[i].traits.runner.acceleration, double(metres[i]), int(n));
      seconds = double(n * int64_t(metres.size())) / double(Practice::kRate);
    } else {
      seconds = run_match_view(data_, v);
    }
    log_.event("view", {{"date", date_text(s.match.date)}, {"home", v.teams[0]}, {"away", v.teams[1]}, {"seconds", int64_t(seconds)}});
    std::printf("Left after %d seconds. Its report is not used: %s.\n", int(seconds), pes::match::report_fault(s, pes::platform::left_match(s, seconds)).c_str());
  }

  // The titles of the mails this step has brought, the oldest first.
  void show_new_mail(size_t brought) {
    const auto& box = world().mailbox;
    for (size_t i = box.size() - std::min(brought, box.size()); i < box.size(); ++i) std::printf("  Mail: %s\n", text(mail_title(tables_, box[i].mail), mail_players(box[i].mail)).c_str());
  }

  // ---- talks: list 0 purchases "b1", list 1 sales "s1", list 2 renewals "r1"

  static constexpr const char* kLists = "bsr";
  view::TalkView talk_arg(const Line& l) {
    const std::string s = l.words.empty() ? "" : lower(l.words[0]);
    const char* at = s.empty() ? nullptr : std::strchr(kLists, s[0]);
    if (!at || s.size() < 2) throw Refused("which talks? their number in \"offers\", such as b1, s1 or r1");
    const int64_t n = number(s.substr(1), "talks");
    const auto all = all_talks();
    for (size_t i = 0; i < all.size(); ++i) if (all[i].kind == view::TalkKind(at - kLists) && numbers_.of(i) == n) return all[i];
    throw Refused("there are no talks " + s);
  }

  std::string talk_name(const view::TalkView& t, size_t i) const { return kLists[size_t(t.kind)] + std::to_string(numbers_.of(i)); }

  std::string terms(const view::TalkView::Terms& c) {
    std::string s;
    if (!c.personal) {
      s = c.loan_until ? "loan until " + date_text(c.loan_until) + ", fee " + money_text(c.fee) : "fee " + money_text(c.fee);
      for (const uint32_t p : c.exchange) s += ", with " + player(p) + " in exchange";
      if (c.option_to_buy) s += ", option to buy for " + money_text(*c.option_to_buy);
      if (c.resale_share) s += ", share of a resale " + std::to_string(*c.resale_share);
      return s;
    }
    s = "contract until " + date_text(c.contract_until) + ", salary " + money_text(c.salary);
    static constexpr const char* kBonus[] = {"appearance", "win", "goal", "clean sheet"};
    for (size_t k = 0; k < 4; ++k) if (c.bonuses[k]) s += std::string(", ") + kBonus[k] + " bonus " + money_text(c.bonuses[k]);
    if (c.release_fee) s += ", release fee " + money_text(c.release_fee);
    return s;
  }

  // `i`: its place in all_talks().
  void show_talk(const view::TalkView& t, size_t i) {
    const bool sale = t.kind == view::TalkKind::Sale;
    const auto state = [&]() -> std::string {
      switch (t.state) {
        case view::TalkState::Over: return "over";
        case view::TalkState::Settled: return "settled" + (t.from ? ", from " + date_text(t.from) : "");
        case view::TalkState::Refused: return "refused: \"counter\" or \"end\"";
        case view::TalkState::Agreed: return sale ? "accepted" : "agreed: \"accept\" makes it final";
        case view::TalkState::WaitsForAnswer: return "your offer waits for an answer";
        case view::TalkState::WaitsForManager: return std::string(sale ? "an offer for him" : "a counter-offer") + ": \"accept\", \"counter\" or \"end\"";
        case view::TalkState::Open: break;
      }
      return "open";
    }();
    std::printf("  %s  %s: %s%s\n", talk_name(t, i).c_str(), player(*t.player).c_str(), state.c_str(),
                t.until ? (" (until " + date_text(t.until) + ")").c_str() : "");
    for (const auto& x : t.terms) {
      using Says = view::TalkView::Terms::Says;
      if (!x.personal && x.other == kNoTeam) continue;  // he has no club: nobody to pay
      const char* says = x.says == Says::Refuses ? "says no to " : x.says == Says::Agrees ? "agrees to " : x.says == Says::Own ? "" : sale ? "offers " : "wants ";
      std::printf("        %s: %s%s\n", x.other != kNoTeam ? names_->team(x.other).c_str() : "the player", says, terms(x).c_str());
    }
  }

  // ---- a stop

  // Shows the scenes of this stop up to the first that asks for an answer; those that only tell something are closed as they are read.
  void scenes() {
    first_answer_.reset();
    while ((scene_ = career_scene(career_, tables_)) >= 0) {
      const SceneRecord& r = world().scenes[size_t(scene_)];
      const auto lines = scene_lines(world(), tables_, scene_, r);
      const bool asks = scene_asks(tables_.scenes, scene_);
      const auto say = [&](int n, const char* before) {
        for (const SceneLine& l : lines) if (l.line == n) std::printf("%s%s\n", before, text(l.text).c_str());
      };
      std::printf("\n--- Scene %d\n", scene_);
      for (const int n : {14, 15, 0}) say(n, "");
      if (!asks) { close_scene(world(), tables_, std::nullopt, career_.rng); continue; }
      for (int a = 0; a < 3; ++a) say(2 + 2 * a, ("  answer " + std::to_string(a + 1) + ": ").c_str());
      return;
    }
    show_new_mail(std::exchange(career_.new_mails, 0));
  }

  // What waits for the manager at this stop.
  void waits() {
    if (scene_ >= 0) return;
    const World& w = world();
    if (w.job.dismissed) std::printf("You have been dismissed. Clubs may offer you a post: \"jobs\".\n");
    if (const Match* m = match_of_today(w))
      std::printf("Match today: %s - %s. \"match\" shows it, \"next\" plays it.\n", names_->team(m->home).c_str(), names_->team(m->away).c_str());
    if (must_choose_club(w)) std::printf("Today you have to choose a club: \"jobs\", then \"take\".\n");
    if (w.deadline_hours) std::printf("Transfer deadline day: %u hours are left. Offers and answers take hours; \"next\" ends the day.\n", w.deadline_hours);
    if (view::calendar_view(w).window_ends) {
      const auto all = all_talks();
      for (size_t i = 0; i < all.size(); ++i)
        if (all[i].kind == view::TalkKind::Renewal && all[i].state == view::TalkState::WaitsForManager)
          std::printf("The window closes tonight: what %s asks for in %s is then accepted for you, unless you answer or end the talks.\n", player(*all[i].player).c_str(), talk_name(all[i], i).c_str());
    }
  }

  // The open talks, purchases first; talks that have ended keep an empty place in the game's lists until the next day.
  std::vector<view::TalkView> all_talks() {
    std::vector<view::TalkView> out;
    for (const auto kind : {view::TalkKind::Purchase, view::TalkKind::Sale, view::TalkKind::Renewal})
      for (auto& t : view::talks(world(), kind)) if (t.player && t.state != view::TalkState::Over) out.push_back(std::move(t));
    numbers_.update(out);
    return out;
  }

  struct TalksBefore { uint32_t club, contract; };  // the manager's club and the end of the player's contract at the last look

  void remember_talks(const std::vector<view::TalkView>& all) {
    seen_.clear(), talks_.clear();
    for (const view::TalkView& t : all) {
      for (const auto& x : t.terms) seen_.insert(x.mark);
      talks_.insert({{t.kind, *t.player}, {world().manager_club, contract_date(world().players[*t.player])}});
    }
  }

  // How talks ended that are gone since the last look.
  void show_end(view::TalkKind kind, uint32_t i, const TalksBefore& before) {
    const Player& p = world().players[i];
    const std::string name = player(i);
    const bool same_post = club() && world().manager_club == before.club, ours = same_post && p.team0 == before.club;
    if (kind == view::TalkKind::Purchase && ours) std::printf("  %s is your player now.\n", name.c_str());
    else if (kind == view::TalkKind::Sale && same_post && !ours) std::printf("  %s has left for %s.\n", name.c_str(), names_->team(p.team0).c_str());
    else if (kind == view::TalkKind::Renewal && ours && contract_date(p) != before.contract)
      std::printf("  %s has a new contract until %s.\n", name.c_str(), date_text(view::day_of(contract_date(p))).c_str());
    else std::printf("  The talks about %s are over.\n", name.c_str());
  }

  // The talks in which the other side has moved since the last look, and those that are gone.
  bool new_answers(bool show) {
    bool any = false;
    const auto all = all_talks();
    for (size_t i = 0; i < all.size(); ++i) {
      const bool fresh = std::any_of(all[i].terms.begin(), all[i].terms.end(), [&](const auto& x) { return !seen_.count(x.mark); });
      if (fresh && show) show_talk(all[i], i);
      any = any || fresh;
    }
    const auto before = talks_;
    remember_talks(all);
    for (const auto& [talk, was] : before) if (show && !talks_.count(talk)) show_end(talk.first, talk.second, was);
    return any;
  }

  // One step; false when nothing moved.
  bool step(uint32_t until) {
    const view::Day from = view::day_of(world().date);
    const uint32_t post = world().manager_club;
    played_.clear();
    const RunReport r = career_next(career_, tables_, until, [&](const RunEvent& e, const World&, const pes::competition::Xorshift128&) {
      if (e.stage == RunStage::AfterStep) for (const auto* list : {&e.day->unsupported, &e.day->agent_issues}) for (const std::string& s : *list) unported_.insert(s);
    });
    if (r.must_choose_club) throw Refused("you have to choose a club first: \"jobs\", then \"take\". Without an offer the career is over.");
    if (r.steps == 0) return false;
    unsaved_ = true;
    std::printf("\n%s\n", date_text(world().date).c_str());
    for (const view::MatchView& m : view::manager_matches(world(), true))
      if (m.day >= from && m.day < view::day_of(world().date)) {
        std::printf("  %s\n", match_line(m).c_str());
        for (const PlayedHere& p : played_) if (p.setup.match.record == m.match && view::day_of(p.setup.match.date) == m.day) show_report(p);
      }
    if (world().manager_club != post) std::printf("  You now manage %s.\n", names_->team(world().manager_club).c_str());
    scenes();
    waits();
    return true;
  }

  void need_club() { if (!club() || world().job.dismissed) throw Refused("you have no club"); }

  // The refusal in the game's own words.
  [[noreturn]] void refuse(int command, uint32_t player, const PrecheckResult& r) {
    if (r.kind == PrecheckResult::Kind::Unsupported) throw Unsupported("not possible in this version: " + r.reason);
    if (r.kind == PrecheckResult::Kind::NotOffered) throw Refused(r.reason);
    std::string s;
    for (const TextLine& l : precheck_message(world(), command, player, r)) s += (s.empty() ? "" : " ") + text(l);
    throw Refused(s.empty() ? "the game does not allow it (its code " + std::to_string(r.code) + ")" : s);
  }

  void ran(int command, const std::vector<std::string>& issues) {
    for (const std::string& s : issues) std::printf("  note: %s\n", s.c_str());
    unsaved_ = true;
    if (const auto left = career_command_ran(career_, tables_, command)) {
      if (*left == 0) { std::printf("That was the last hour of the deadline day.\n"); step(kFar); return; }
      std::printf("%u hours are left.\n", *left);
    }
    new_answers(true);
  }

  static std::string reason(const std::vector<std::string>& issues) { return issues.empty() ? "the game does not allow it now" : issues.back(); }

  void command(const UserCommand& c) {
    const ValidatedCommand v = run_validated_command(world(), tables_, c, nullptr, &career_.rng);
    if (v.kind != ValidatedCommand::Kind::Validated) refuse(c.id, v.player, v.precheck);
    if (v.report.result != CommandResult::Done) throw Refused(reason(v.report.issues));
    std::printf("Done.\n");
    if (settles(c.id)) {
      const BudgetChange by = take_budget_change(world());
      if (by.transfer || by.salary) std::printf("  transfer budget %s%s, salary budget %s%s\n", by.transfer > 0 ? "+" : "", money_text(by.transfer).c_str(), by.salary > 0 ? "+" : "", money_text(by.salary).c_str());
    }
    ran(c.id, v.report.issues);
  }

  // ---- the commands

  void help(const Line& l) {
    for (const Command& c : commands()) {
      if (!l.words.empty() && lower(l.words[0]) != c.name) continue;
      std::printf("  %-52s %s\n", c.usage, c.help);
    }
  }

  void clubs(const Line& l) {
    if (l.words.empty()) throw Refused("part of the club's name, such as: clubs united");
    size_t n = 0;
    for (const auto& [id, name] : names_->find_clubs(l.text())) if (++n <= 40) std::printf("  %-6u %s\n", id, name.c_str());
    if (n == 0) std::printf("  none\n");
  }

  void managers(const Line&) {
    const CoachPool pool = career_coach_pool(vfs_);
    for (const bool legend : {false, true})
      for (const CoachFile& c : pool.records)
        if ((pool.legends.count(c.id) != 0) == legend) std::printf("  %-8u %s%s\n", c.id, names_->player_by_id(c.id).c_str(), legend ? "  (legend)" : "");
  }

  template <class T> static T one_of(const std::string& word, const char* key, const std::vector<std::string>& words) {
    const auto it = std::find(words.begin(), words.end(), word);
    if (it != words.end()) return T(it - words.begin());
    std::string all;
    for (const std::string& w : words) all += (all.empty() ? "" : &w == &words.back() ? " or " : ", ") + w;
    throw Refused(std::string(key) + ": " + all);
  }

  inline static const std::vector<std::string> kStopWords{"progress", "never", "every", "5days"}, kCurrencies{"yen", "euro", "dollar", "pound", "real"};
  static constexpr std::array<uint32_t, 4> kStops{0, 31, 1, 5};   // by those words

  // "General Settings", what the line names of it.
  static void read_settings(const Line& l, GeneralSettings& s) {
    const auto level = [&](const char* key, auto& to, int most) {
      if (const std::string* v = l.option(key)) {
        const int64_t n = number(*v, key);
        if (n < 0 || n > most) throw Refused(std::string(key) + ": 0 to " + std::to_string(most));
        to = std::remove_reference_t<decltype(to)>(n);
      }
    };
    level("budget", s.budget, 4);
    level("transfers", s.transfers, 4);
    level("negotiation", s.negotiation, 4);
    level("level", s.preferences.match_level, World::Preferences::kHighestLevel);
    level("minutes", s.preferences.match_minutes, 30);
    if (const std::string* v = l.option("window")) s.first_window = one_of<int>(*v, "window", {"off", "on"}) == 1;
    if (const std::string* v = l.option("salaries")) s.preferences.weekly_salaries = one_of<int>(*v, "salaries", {"annual", "weekly"}) == 1;
    if (const std::string* v = l.option("currency")) s.preferences.currency = one_of<World::Preferences::Currency>(*v, "currency", kCurrencies);
    if (const std::string* v = l.option("stops")) s.stops = kStops[one_of<size_t>(*v, "stops", kStopWords)];
    if (const char* fault = settings_fault(s)) throw Refused(fault);
  }

  void settings(const Line& l) {
    GeneralSettings s = general_settings(world());
    if (!l.options.empty()) {
      read_settings(l, s);
      change_settings(world(), s);
      unsaved_ = true;
    }
    const auto& p = s.preferences;
    std::printf("  transfers=%d negotiation=%d budget=%d window=%s salaries=%s level=%d minutes=%d currency=%s stops=%s\n", s.transfers, s.negotiation, s.budget, s.first_window ? "on" : "off",
                p.weekly_salaries ? "weekly" : "annual", p.match_level, p.match_minutes, kCurrencies[size_t(p.currency)].c_str(),
                kStopWords[size_t(std::find(kStops.begin(), kStops.end(), s.stops) - kStops.begin()) % kStops.size()].c_str());
  }

  void begin(const Line& l) {
    may_lose_career(l);
    const auto found = l.words.empty() ? std::vector<std::pair<uint32_t, std::string>>{} : names_->find_clubs(l.text());
    if (found.empty()) throw Refused("which club? its number or its name; \"clubs united\" searches");
    if (found.size() > 1) {
      std::string list;
      for (size_t i = 0; i < found.size() && i < 12; ++i) list += "\n  " + std::to_string(found[i].first) + "  " + found[i].second;
      throw Refused("more than one club is called so; take the number:" + list);
    }
    CareerSettings s;
    GeneralSettings general;
    read_settings(l, general);
    if (const std::string* v = l.option("attire")) general.preferences.attire = one_of<World::Preferences::Attire>(*v, "attire", {"suit", "shirt", "sportswear"});
    s.use(general);
    if (const std::string* v = l.option("lineup")) s.club_team_lineup = one_of<int>(*v, "lineup", {"original", "club"}) == 1;
    if (const std::string* v = l.option("league")) s.user_league = int(number(*v, "league"));
    if (const std::string* v = l.option("country")) s.nationality = uint16_t(number(*v, "country"));
    const auto pool = career_coach_pool(vfs_);
    for (const CoachFile& c : pool.records) if (s.coach == 0 && !pool.legends.count(c.id)) s.coach = c.id;
    if (const std::string* v = l.option("manager")) s.coach = uint32_t(number(*v, "manager"));
    if (std::none_of(pool.records.begin(), pool.records.end(), [&](const CoachFile& c) { return c.id == s.coach; }))
      throw Refused("there is no manager " + std::to_string(s.coach) + "; \"managers\" lists them");
    const uint32_t seed = l.option("seed") ? uint32_t(number(*l.option("seed"), "seed")) : uint32_t(session_.lots());

    std::printf("Building the career of %s ...\n", found[0].second.c_str());
    std::fflush(stdout);
    std::optional<uint32_t> second;
    if (const std::string* v = l.option("seed2")) second = uint32_t(number(*v, "seed2"));
    session_.begin(found[0].first, s, l.option("name") ? *l.option("name") : names_->player_by_id(s.coach), seed, second);
    log_.event("career", {{"club", found[0].first}, {"seed", seed}, {"seed2", l.option("seed2") ? *l.option("seed2") : "chance"}, {"manager", s.coach}, {"budget", s.budget_level},
                          {"transfers", s.transfer_frequency}, {"negotiation", s.negotiation}, {"window", s.first_window}, {"stops", s.stops}, {"club_lineup", s.club_team_lineup},
                          {"league", s.user_league}, {"country", uint32_t(s.nationality)}, {"date", date_text(world().date)}});
    opened();
  }

  void opened() {
    scene_ = -1;
    numbers_ = {};
    unported_.clear();
    remember_talks(all_talks());
    status({});
    scenes();
    waits();
  }

  void may_lose_career(const Line& l) {
    if (open_ && unsaved_ && !l.option("sure")) throw Refused("the open career has changed since it was saved; \"save\" it, or add sure=yes");
  }

  static int slot_arg(const Line& l, int otherwise) {
    if (l.words.empty()) return otherwise;
    const int64_t n = number(l.words[0], "slot");
    if (n < 1 || n > 9999) throw Refused("slots go from 1 to 9999");
    return int(n);
  }

  void save(const Line& l) {
    session_.save(slot_arg(l, slot_));
    std::printf("Saved in slot %d.\n", slot_);
    log_.event("save", {{"slot", slot_}, {"date", date_text(world().date)}, {"version", kWorldSaveVersion}});
  }

  void load(const Line& l) {
    may_lose_career(l);
    const int slot = slot_arg(l, slot_);
    const bool previous = l.words.size() > 1 && lower(l.words[1]) == "previous";
    SaveInfo info;
    for (const std::string& note : session_.load(slot, previous ? SlotFile::Previous : SlotFile::Current, &info)) std::printf("Note: %s.\n", note.c_str());
    log_.event("load", {{"slot", slot}, {"previous", previous}, {"date", date_text(info.date)}, {"version", info.world_version}});
    opened();
  }

  void saves(const Line&) {
    const auto all = list_slots(files_);
    if (all.empty()) std::printf("  no saves\n");
    for (const SlotEntry& e : all)
      for (const SlotEntry::File& f : e.files) {
        std::printf("  %4d%s  ", e.slot, f.which == SlotFile::Previous ? " previous" : "         ");
        if (f.info) std::printf("%s  %-26s %s\n", date_text(f.info->date).c_str(), names_->team(f.info->club).c_str(), f.info->title.c_str());
        else std::printf("cannot be loaded: %s\n", f.fault.c_str());
      }
  }

  void erase(const Line& l) {
    if (l.words.empty() || !l.option("sure")) throw Refused("delete <slot> sure=yes removes both saves of the slot for good");
    remove_slot(files_, slot_arg(l, 0));
    std::printf("Slot %s is empty.\n", l.words[0].c_str());
  }

  void quit(const Line& l) {
    may_lose_career(l);
    done_ = true;
  }

  // The original's questions before time goes on (ml/going_on.h). Those that take only a yes are answered by the command itself.
  void ask_first(const Line& l, GoingOn how) {
    const auto q = before_going_on(world(), tables_, how);
    if (!q || q->kind != GoingOnQuestion::Kind::sales) return;
    std::string who;
    for (const uint32_t p : q->players) who += (who.empty() ? "" : ", ") + player(p);
    const std::string* yes = l.option("accept");
    if (!yes || *yes != "yes") throw Refused(text(q->text) + " (" + who + ") Accept them in the talks, or add accept=yes to accept them all and go on.");
    accept_forced_sales(world(), tables_, career_.rng);
    unsaved_ = true;
    std::printf("Accepted: the offers for %s.\n", who.c_str());
  }

  void next(const Line& l) {
    const int64_t n = l.words.empty() ? 1 : number(l.words[0], "stops");
    for (int64_t i = 0; i < n && scene_ < 0; ++i) {
      ask_first(l, view::calendar_view(world()).match ? GoingOn::match : GoingOn::day);
      step(kFar);
      new_answers(true);
    }
  }

  void hour(const Line& l) {
    if (!world().deadline_hours) throw Refused("this is no transfer deadline day");
    ask_first(l, GoingOn::hour);
    ran(ml::kCmdHourPasses, {});
  }

  void go(const Line& l) {
    if (l.words.empty()) throw Refused("until when? such as: go 2021-08-31");
    const uint32_t until = date_of(l.words[0]);
    if (day_number(until) <= day_number(world().date)) throw Refused("that day is over");
    const auto asked = [&] { ask_first(l, view::calendar_view(world()).match ? GoingOn::match : GoingOn::day); return true; };
    while (scene_ < 0 && asked() && step(until)) {
      if (new_answers(true) || world().deadline_hours || must_choose_club(world())) return;
    }
  }

  void answer(const Line& l) {
    if (scene_ < 0) throw Refused("no scene waits for an answer; one that shows no answers to choose from needs none");
    const int64_t n = l.words.empty() ? 0 : number(l.words[0], "answer");
    if (n < 1 || n > 3) throw Refused("answer 1, 2 or 3");
    const int id = scene_;
    const auto lines = scene_lines(world(), tables_, id, world().scenes[size_t(id)]);
    const auto said = [&](int line) {
      std::vector<std::string> out;
      for (const SceneLine& s : lines) if (s.line == line) out.push_back(text(s.text));
      return out;
    };
    const auto print = [](const std::vector<std::string>& texts, const char* before = "") { for (const std::string& s : texts) std::printf("%s%s\n", before, s.c_str()); };
    if (scene_asks_again(id) && !first_answer_) {
      first_answer_ = int(n - 1);
      print(said(int(1 + 2 * n)));
      print(said(1));
      for (int a = 0; a < 3; ++a) print(said(8 + 2 * a), ("  answer " + std::to_string(a + 1) + ": ").c_str());
      return;
    }
    const auto first = std::exchange(first_answer_, std::nullopt);
    const std::vector<std::string> reply = said(int((first ? 7 : 1) + 2 * n));
    if (!(first ? close_scene(world(), tables_, first, career_.rng, int(n - 1)) : close_scene(world(), tables_, int(n - 1), career_.rng)))
      throw Refused("this scene does not take that answer");
    print(reply);
    unsaved_ = true;
    scenes();
    waits();
  }

  void headlines(const Line&) {
    for (const NewsItem& n : world().news) {
      std::printf("  %s\n    %s", names_->line(world(), n.title, manager_).c_str(), names_->line(world(), n.body, manager_).c_str());
      if (n.quote.text != 0) std::printf(" %s", names_->line(world(), n.quote, manager_).c_str());
      std::printf("\n");
    }
    if (world().news.empty()) std::puts("  nothing new");
  }

  void status(const Line&) {
    const World& w = world();
    const view::ManagerView m = view::manager_view(w);
    std::printf("%s  %s, manager of %s\n", date_text(w.date).c_str(), manager_.c_str(), names_->team(m.club).c_str());
    if (m.nation != kNoTeam) std::printf("  and of %s\n", names_->team(m.nation).c_str());
    if (!club()) return;
    if (m.league) std::printf("  %s%s\n", names_->competition(*m.league).c_str(), m.place ? (", place " + std::to_string(*m.place)).c_str() : "");
    const view::FinanceView f = view::finance_view(w);
    std::printf("  transfer budget %s, salaries: %s free of %s\n", money_text(f.transfer_budget).c_str(), money_text(f.salary_free).c_str(), money_text(f.salary_budget).c_str());
    std::printf("  squad %zu players, transfer window %s, talks %zu\n", club()->roster.size(), view::calendar_view(w).transfer_window ? "open" : "closed", all_talks().size());
    const auto ahead = view::manager_matches(w, false);
    if (!ahead.empty()) std::printf("  next match: %s\n", match_line(ahead.front()).c_str());
  }

  void squad(const Line& l) {
    const World& w = world();
    const Team* t = l.words.empty() ? club() : w.team_of(club_arg(l.text()));
    if (!t) throw Refused("you have no club; name one");
    const auto men = view::squad_view(w, tables_.development, t->handle);
    std::printf("%s, %zu players\n  number  pos name                     age rating cond stamina morale       salary  contract\n", names_->team(t->handle).c_str(), men.size());
    for (const view::PlayerView& p : men) {
      std::string notes;
      if (p.days_injured) notes += "  injured " + std::to_string(p.days_injured) + " days";
      if (p.loan) notes += "  on loan from " + names_->team(p.loan->owner) + " until " + date_text(p.loan->until);
      if (p.on_transfer_list) notes += "  transfer list";
      if (p.on_loan_list) notes += "  loan list";
      if (p.ends_career) notes += "  retires";
      std::printf("  #%-6u %-3s %-24s %3d %6d %4d %7d %6d %12s  %s%s\n", p.player, position(p.position), player(p.player).c_str(), p.age, p.rating, p.condition, p.stamina,
                  p.morale, money_text(p.salary).c_str(), date_text(p.contract_until).c_str(), notes.c_str());
    }
    if (l.words.empty())
      for (const view::LentView& v : view::lent_view(w))
        std::printf("  lent: %s to %s until %s\n", player(v.player).c_str(), names_->team(v.to).c_str(), date_text(v.until).c_str());
  }

  // The numbers as the original's records hold them: what its sliders, switches and options are called and do on the pitch has not been read.
  void tactics(const Line& l) {
    const World& w = world();
    const Team* t = l.words.empty() ? club() : w.team_of(club_arg(l.text()));
    if (!t) throw Refused("you have no club; name one");
    std::printf("%s, tactics of the coach. They do not change a match yet.\n", names_->team(t->handle).c_str());
    for (size_t b = 0; b < t->tactics.blocks.size(); ++b) {
      const pes::team::TacticBlock& block = t->tactics.blocks[b];
      std::printf("  set %zu\n", b + 1);
      for (size_t f = 0; f < block.kFormations; ++f) {
        std::printf("    formation %zu:", f + 1);
        for (size_t s = 0; s < 11; ++s) {
          const auto place = block.place(f, s);
          const uint8_t code = block.position(f, s);
          std::printf(" %s %d/%d%s", code < std::size(kPositions) ? kPositions[code] : "?", place[0], place[1], s < 10 ? "," : "\n");
        }
      }
      std::printf("    sliders");
      for (size_t i = 0; i < block.kSliders; ++i) std::printf(" %d", block.slider(i));
      std::printf(", switches");
      for (size_t i = 0; i < block.kFlags; ++i) std::printf(" %d", block.flag(i));
      std::printf(", options");
      for (size_t i = 0; i < block.kOptions; ++i) std::printf(" %d", block.option(i));
      std::printf("\n");
    }
    std::printf("  set pieces\n");
    for (size_t role = 0; role < t->tactics.takers.size(); ++role) {
      const uint8_t k = t->tactics.takers[role];
      std::printf("    role %zu: %s\n", role + 1, k < t->roster.size() ? player(t->roster[k]).c_str() : "nobody");
    }
  }

  // The game plan (ml/game_plan.h), one change at a time: each is written at once, as when the page is left after it.
  void plan(const Line& l) {
    need_club();
    World& w = world();
    const auto& rating = tables_.development.rating;
    Team p = *club();
    static constexpr const char* kUse =
        "plan [tactics=1..3] [formation=1..3] and one of: swap <place> <place>; places <place> <place>; list <0..14>; place <place> <position> <depth> <across>; fluid on|off; style <1..9>; "
        "instruct <1..4> <code> [player]; switch <1..7> on|off; slider <1..5> <value>; captain <player>; taker <1..6> <player>; join <1..3> <player>|nobody; "
        "choose repair|ability|form|any; support <1..5> <value>; auto off|ability|form|any; copy <1..3>; store <1..3>; load <1..3>; default";
    const auto option = [&](const char* key) { const std::string* v = l.option(key); const int64_t n = v ? number(*v, key) : 1; if (n < 1 || n > 3) throw Refused(kUse); return size_t(n - 1); };
    const size_t b = option("tactics"), f = option("formation");
    pes::team::TacticBlock& block = p.tactics.blocks[b];
    if (l.words.empty()) { show_plan(p); return; }
    const auto word = [&](size_t i) -> const std::string& { if (i >= l.words.size()) throw Refused(kUse); return l.words[i]; };
    const auto num = [&](size_t i, int64_t from, int64_t to) { const int64_t n = number(word(i), "plan"); if (n < from || n > to) throw Refused(kUse); return n; };
    const auto on = [&](size_t i) { if (word(i) != "on" && word(i) != "off") throw Refused(kUse); return word(i) == "on"; };
    const auto mode = [&](size_t i, const char* none) {
      const std::string& s = word(i);
      if (s == none) return s == "off" ? 0 : pes::match::kLineupRepair;
      if (s == "ability") return pes::match::kLineupByAbility;
      if (s == "form") return pes::match::kLineupByForm;
      if (s == "any") return pes::match::kLineupRebuild;
      throw Refused(kUse);
    };
    const auto who = [&](size_t i) {
      std::string s = word(i);
      for (size_t k = i + 1; k < l.words.size(); ++k) s += " " + l.words[k];
      const auto at = std::find(p.roster.begin(), p.roster.end(), player_arg(s, true));
      if (at == p.roster.end()) throw Refused("he is not in your squad");
      return uint8_t(at - p.roster.begin());
    };
    const std::string& what = word(0);
    bool done = true;
    if (what == "swap") done = plan::exchange(w, p, b, size_t(num(1, 1, 40) - 1), size_t(num(2, 1, 40) - 1), rating);
    else if (what == "places") done = plan::exchange_places(block, f, size_t(num(1, 1, 11) - 1), size_t(num(2, 1, 11) - 1));   // the men go, not their parts
    else if (what == "list") done = plan::choose_formation(block, club()->tactics.blocks[b], f, size_t(num(1, 0, 14) == 0 ? 0 : num(1, 0, 14) + (block.fluid() ? 2 : 0)));
    else if (what == "place") {
      std::string upper = word(2);
      for (char& c : upper) c = char(std::toupper(static_cast<unsigned char>(c)));
      done = plan::place_slot(block, f, size_t(num(1, 1, 11) - 1), uint8_t(num(3, 0, 47)), uint8_t(num(4, 0, 104)), uint8_t(choice(upper, kPositions, "position")));
    } else if (what == "fluid") block.set_fluid(on(1));
    else if (what == "style") done = plan::choose_style(block, size_t(num(1, 1, 9) - 1));
    else if (what == "instruct") {
      const uint8_t code = uint8_t(num(2, 0, 16));
      done = plan::set_instruction(p, b, size_t(num(1, 1, 4) - 1), code, l.words.size() > 3 ? std::optional<uint8_t>(who(3)) : std::nullopt);
    } else if (what == "switch") done = plan::set_switch(block, size_t(num(1, 1, 7) - 1), on(2));
    else if (what == "slider") done = plan::set_slider(block, size_t(num(1, 1, 5) - 1), uint8_t(num(2, 1, 10)));
    else if (what == "captain") done = plan::set_captain(p, who(1));
    else if (what == "taker") done = plan::set_taker(w, p, size_t(num(1, 1, 6) - 1), who(2), rating);
    else if (what == "join") done = plan::set_joins(p, size_t(num(1, 1, 3) - 1), word(2) == "nobody" ? pes::team::kNoTaker : who(2));
    else if (what == "choose") plan::choose_lineup(w, p, b, mode(1, "repair"), rating);
    else if (what == "auto") p.tactics.support.lineup = uint8_t(mode(1, "off"));
    else if (what == "support") {
      auto& s = p.tactics.support;
      uint8_t* const fields[] = {&s.substitutions, &s.offside_trap, &s.change_preset, &s.switch_preset, &s.attack_level};
      const size_t i = size_t(num(1, 1, 5) - 1);
      *fields[i] = uint8_t(num(2, 0, i == 0 ? 3 : 1));
    } else if (what == "copy") block = p.tactics.blocks[size_t(num(1, 1, 3) - 1)];
    else if (what == "store") done = store_game_plan(w, size_t(num(1, 1, 3) - 1), p);
    else if (what == "load") {
      const World::StoredPlan& from = w.stored_plans[size_t(num(1, 1, 3) - 1)];
      if (!from.used) throw Refused("nothing is stored there");
      plan::load(w, p, from, rating);
    } else if (what == "default") plan::restore_default(w, p, *club(), rating);
    else throw Refused(kUse);
    if (!done || !set_game_plan(w, p)) throw Refused("the game plan does not allow it");
    unsaved_ = true;
    show_plan(p);
  }

  void show_plan(const Team& p) {
    const auto name = [&](uint8_t k) { return k < p.roster.size() ? player(p.roster[k]) : std::string("nobody"); };
    for (size_t s = 0; s < 40; ++s) {
      if (p.slots[s] >= p.roster.size()) continue;
      const auto place = p.tactics.blocks[0].place(0, std::min<size_t>(s, 10));
      if (s < 11) std::printf("  %2zu %-3s %2d/%-3d %s%s\n", s + 1, kPositions[std::min<size_t>(p.tactics.blocks[0].position(0, s), 12)], place[0], place[1], name(p.slots[s]).c_str(), p.slots[s] == p.captain ? "  captain" : "");
      else std::printf("  %2zu            %s\n", s + 1, name(p.slots[s]).c_str());
    }
    std::printf("  join the attack: %s, %s, %s\n", name(p.tactics.joins[0]).c_str(), name(p.tactics.joins[1]).c_str(), name(p.tactics.joins[2]).c_str());
    const auto& s = p.tactics.support;
    std::printf("  support: %d %d %d %d %d, eleven chosen: %d; fluid: %d %d %d\n", s.substitutions, s.offside_trap, s.change_preset, s.switch_preset, s.attack_level, s.lineup,
                p.tactics.blocks[0].fluid(), p.tactics.blocks[1].fluid(), p.tactics.blocks[2].fluid());
    std::printf("  the rest: \"tactics\"\n");
  }

  void show_player(const Line& l) {
    const uint32_t i = player_arg(l.text());
    const World& w = world();
    const view::PlayerView p = view::player_view(w, tables_.development, i);
    std::printf("  %s\n", player_line(i).c_str());
    std::printf("  value %s, salary %s, contract until %s%s\n", money_text(p.value).c_str(), money_text(p.salary).c_str(), date_text(p.contract_until).c_str(),
                p.loan ? (", on loan from " + names_->team(p.loan->owner) + " until " + date_text(p.loan->until)).c_str() : "");
    std::printf("  condition %d of 4, stamina %d, morale %d%s%s\n", p.condition, p.stamina, p.morale, p.days_injured ? ", injured for " : "",
                p.days_injured ? (std::to_string(p.days_injured) + " days").c_str() : "");
    if (const World::TrainingEntry* e = find_training_entry(w, i); e && club() && p.team == club()->handle) {
      std::string points;
      if (e->kind == kFocusedTraining)
        for (int a = 0; a < 7; ++a) if (e->weights[size_t(a)]) points += ", " + text({training_area_text(a), {}}) + " " + std::to_string(e->weights[size_t(a)]);
      std::printf("  training: %s%s%s\n", text({training_kind_text(e->kind), {}}).c_str(), points.c_str(),
                  e->skill != kNoSkill ? (", learns " + field(e->skill)).c_str() : "");
    }
    std::string abilities, skills;
    const int first = int(view::kFirstAbility);
    for (int f = first; f <= int(view::kLastAbility); ++f)
      abilities += (f == first ? "" : (f - first) % 6 ? ", " : ",\n             ") + field(f) + " " + std::to_string(p.fields[size_t(f)]);
    for (int f = int(view::Field::FirstComputerStyle); f < kNoSkill; ++f) if (p.fields[size_t(f)]) skills += (skills.empty() ? "" : ", ") + field(f);
    std::printf("  abilities: %s\n  skills: %s\n", abilities.c_str(), skills.empty() ? "none" : skills.c_str());
  }

  void find(const Line& l) {
    if (l.words.empty()) throw Refused("part of a player's name, such as: find silva");
    const auto found = find_players(l.text(), 40);
    for (const uint32_t i : found) std::printf("  %s\n", player_line(i).c_str());
    if (found.empty()) std::printf("  nobody\n");
  }

  void table(const Line& l) {
    const int reg = competition_arg(l.text());
    std::printf("%s\n", names_->competition(reg).c_str());
    const auto rows = reg_table(world(), reg);
    if (rows.empty()) std::printf("  no table: not a league, or no match has been played\n");
    int place = 0;
    for (const auto& r : rows)
      std::printf("  %2d %c %-26s %3d played  %3d:%-3d  %3d points\n", ++place, r.team == world().manager_club ? '*' : ' ', names_->team(r.team).c_str(), r.played, r.goals_for,
                  r.goals_against, r.points);
  }

  void competitions(const Line&) {
    for (const int reg : view::club_competitions(world())) std::printf("  %-6d %s\n", reg, names_->competition(reg).c_str());
  }

  void fixtures(const Line& l) {
    const size_t n = l.words.empty() ? 10 : size_t(std::max<int64_t>(1, number(l.words[0], "matches")));
    const auto all = view::manager_matches(world(), false);
    for (size_t i = 0; i < all.size() && i < n; ++i) std::printf("  %s\n", match_line(all[i]).c_str());
    if (all.empty()) std::printf("  none\n");
  }

  void results(const Line& l) {
    const size_t n = l.words.empty() ? 10 : size_t(std::max<int64_t>(1, number(l.words[0], "matches")));
    const auto all = view::manager_matches(world(), true);
    for (size_t i = all.size() > n ? all.size() - n : 0; i < all.size(); ++i) std::printf("  %s\n", match_line(all[i]).c_str());
    if (all.empty()) std::printf("  none\n");
  }

  void news(const Line& l) {
    const std::vector<size_t> order = mailbox_order(world());
    const auto title = [&](const MailboxItem& i) { return text(mail_title(tables_, i.mail), mail_players(i.mail)); };
    if (!l.words.empty()) {
      const int64_t n = number(l.words[0], "mail");
      if (n < 1 || n > int64_t(order.size())) throw Refused("there is no mail " + l.words[0]);
      MailboxItem& i = world().mailbox[order[size_t(n - 1)]];
      i.unread = false;
      std::printf("%s  %s\n", date_text(i.sent).c_str(), title(i).c_str());
      for (const TextLine& t : training_report_text(i.report)) std::printf("%s\n", text(t).c_str());
      const std::vector<TextLine> talks = talks_text(tables_, i.mail);
      for (const TextLine& t : talks) std::printf("%s%s\n", &t == talks.data() ? "" : "\n", text(t).c_str());
      if (i.month.empty() && i.report.empty() && talks.empty()) std::printf("%s\n", text(mail_body(tables_, i.mail), mail_players(i.mail)).c_str());
      for (const MonthEntry& e : i.month) {
        std::string words;
        for (const TextLine& t : month_entry_text(world(), e)) words += (words.empty() ? "" : " ") + text(t);
        std::printf("  %s  %s\n", date_text(e.date).c_str(), words.c_str());
      }
      return;
    }
    for (size_t k = 0; k < order.size() && k < 20; ++k) {
      const MailboxItem& i = world().mailbox[order[k]];
      std::printf("  %2zu%s %s  %s\n", k + 1, i.unread ? "*" : " ", date_text(i.sent).c_str(), title(i).c_str());
    }
    if (order.empty()) std::printf("  no mail\n");
    if (order.size() > 20) std::printf("  %zu older ones: \"news 21\" to \"news %zu\"\n", order.size() - 20, order.size());
  }

  void finances(const Line&) {
    const view::FinanceView f = view::finance_view(world());
    std::printf("  transfer budget %s\n  salary budget   %s, of it free %s\n  followers       %u\n", money_text(f.transfer_budget).c_str(), money_text(f.salary_budget).c_str(),
                money_text(f.salary_free).c_str(), f.followers);
    for (const auto& c : f.competitions)
      std::printf("  %-32s prize %s, bonuses %s, gate %s\n", names_->competition(c.competition).c_str(), money_text(c.prize).c_str(), money_text(c.bonuses).c_str(), money_text(c.gate).c_str());
    for (const auto& t : f.transfers) std::printf("  transfer: %s %s\n", player(t.player).c_str(), money_text(t.amount).c_str());
  }

  // What the owner asks for, in our own words (the original's line for each goal is not read), by the class that judges it (ml/objectives_cycle.h).
  std::string goal(const view::ObjectiveView& o) {
    static const std::map<std::string, const char*> kGoals = {
        {"LeagueXXRank", "finish in the top # of the league"}, {"SSCompeChamp", "win @"}, {"LeagueWin", "win the league"}, {"ClOrReveOrAclEntry", "earn a place in the continental cup"},
        {"ClEntryTicket", "earn a place in the first continental cup"}, {"ElEntryTicket", "earn a place in a continental cup"}, {"ElEntryToPlayoff", "reach the play-off for a continental cup"},
        {"League6Rank", "finish in the top 6 of the league"}, {"League9Rank", "finish in the top 9 of the league"}, {"LeagueUp3Rank", "finish in the top 3 of the league"},
        {"Low4Rank", "stay out of the last 4 places"}, {"Low3Rank", "stay out of the last 3 places"}, {"DemotionTeam", "stay in the league"}, {"StepUp", "win promotion"},
        {"SplitLeague", "reach the upper half when the league divides"}, {"SplitToUpper", "reach the upper half when the league divides"},
        {"SplitNonePoToUpper", "reach the upper half when the league divides"}, {"NextLgWin", "win the next league match"}, {"Lg1stFixtureWin", "win the first league match"},
        {"DerbyWin", "win the derby"}, {"DerbyDraw", "do not lose the derby"}, {"OwnWin", "beat the rival"}, {"RivalDraw", "do not lose to the rival"}, {"LgScWin", "win the national super cup"},
        {"UefaScWin", "win the continental super cup"}, {"CwcWin", "win the club world cup"}, {"ICCWin", "win the preseason tournament"}, {"LgCpWin", "win the national cup"},
        {"LgCpFinalWin", "win the final of the national cup"}, {"LgCpSemiFinalToFinal", "reach the final of the national cup"}, {"SsFinalWin", "win the final of the continental cup"},
        {"SsSemiFinalToFinal", "reach the final of the continental cup"}, {"SsQFinalToSemiFinal", "reach the semi-finals of the continental cup"},
        {"SsGl1stFixtureNextStage", "get through the group of the continental cup"}, {"LgPoWin", "win the league's play-off"}};
    const char* id = objective_classes().request[size_t(o.objective)].name;
    const auto it = kGoals.find(id ? id : "");
    std::string s = it != kGoals.end() ? it->second : "goal " + std::to_string(o.objective) + (id ? std::string(" (") + id + ")" : "");
    const std::string where = o.competition ? names_->competition(*o.competition) : "";
    if (const size_t at = s.find('#'); at != std::string::npos) s.replace(at, 1, std::to_string(o.target));
    if (const size_t at = s.find('@'); at != std::string::npos) return s.replace(at, 1, where.empty() ? "the competition" : where);
    return where.empty() ? s : s + ", " + where;
  }

  void objectives(const Line&) {
    static constexpr const char* kStates[] = {"", "open", "reached", "missed"};
    const auto all = view::objectives_view(world());
    for (const view::ObjectiveView& o : all) std::printf("  %-8s %s\n", kStates[int(o.state)], goal(o).c_str());
    if (all.empty()) std::printf("  none\n");
  }

  void offers(const Line&) {
    static constexpr const char* kTitles[] = {"Players you want to sign", "Offers for your players", "Renewals"};
    const auto all = all_talks();
    for (size_t l = 0; l < 3; ++l) {
      std::printf("%s\n", kTitles[l]);
      bool none = true;
      for (size_t i = 0; i < all.size(); ++i) if (all[i].kind == view::TalkKind(l)) show_talk(all[i], i), none = false;
      if (none) std::printf("  none\n");
    }
  }

  void bid(const Line& l, int id) {
    need_club();
    UserCommand c;
    c.id = id;
    c.player = player_arg(l.text());
    c.player_id = world().players[c.player].id30;
    c.buyer = club()->handle;
    c.seller = world().players[c.player].team0;
    if (c.seller == c.buyer) throw Refused("he plays for you");
    if (const std::string* v = l.option("exchange")) c.exchange = player_arg(*v, true);
    if (const std::string* v = l.option("option")) { c.buyout = true; if (*v != "yes") c.buyout_value = money(*v, "option"); }
    if (const std::string* v = l.option("option-salary")) c.buyout_wage = money(*v, "option-salary");
    command(c);
  }
  void buy(const Line& l) { bid(l, kCmdOfferTransfer); }
  void loan(const Line& l) { bid(l, l.option("term") && *l.option("term") == "short" ? kCmdOfferShortLoan : kCmdOfferLoan); }

  void exercise(const Line& l) {
    need_club();
    const uint32_t i = player_arg(l.text(), true);
    UserCommand c;
    c.id = kCmdExerciseBuyOut;
    for (const ContractRef& r : world().deals.loaned_in)
      if (const Contract* k = find_contract(world().deals.station, r.id); k && k->serial == r.serial && k->player == i) c.contract_a = k->id;
    if (c.contract_a == kNoContract) throw Refused("he is not on loan at your club");
    command(c);
  }

  void release(const Line& l) {
    need_club();
    UserCommand c;
    c.id = kCmdRelease;
    c.player = player_arg(l.text(), true);
    const auto actions = view::player_actions(world(), tables_, view::NegotiationList::my_team, c.player);
    if (!actions || std::find(actions->management.begin(), actions->management.end(), view::PlayerAction::release) == actions->management.end())
      throw Refused("he cannot be released now");
    if (!l.option("sure")) throw Refused("he goes at once and for good, for a severance of " + money_text(severance(world(), c.player)) + "; add sure=yes");
    command(c);
  }

  void accept(const Line& l) {
    const view::TalkView t = talk_arg(l);
    if (!t.can_accept) throw Refused(t.state == view::TalkState::Settled ? "that is settled already" : "the other side has not agreed; \"offers\" shows what it says");
    UserCommand c;
    c.id = t.kind == view::TalkKind::Purchase ? kCmdAcceptPurchase : t.kind == view::TalkKind::Sale ? kCmdAcceptOffer : kCmdAcceptRenewal;
    c.contract_a = t.terms[0].contract;
    c.contract_b = t.terms.size() > 1 ? t.terms[1].contract : kNoContract;
    c.slot = uint32_t(t.slot);
    command(c);
  }

  // The terms a person may set, by the words of "counter" and "renew".
  void contract_terms(const Line& l, OfferTerms& o, const view::TalkView::Terms* now) {
    if (const std::string* v = l.option("salary")) o.wage = money(*v, "salary");
    if (const std::string* v = l.option("until")) o.end = date_of(*v);
    if (const std::string* v = l.option("release")) o.offer_value = money(*v, "release");
    static constexpr const char* kKeys[] = {"appearance", "win", "goal", "cleansheet"};
    for (size_t k = 0; k < 4; ++k)
      if (const std::string* v = l.option(kKeys[k])) {
        if (!o.options) {
          o.options.emplace();
          if (now) std::copy(now->bonuses.begin(), now->bonuses.end(), o.options->begin());
        }
        (*o.options)[k] = money(*v, kKeys[k]);
      }
  }

  void counter(const Line& l) {
    const view::TalkView t = talk_arg(l);
    ReOffer o;
    o.list = int(t.kind);
    o.slot = t.slot;
    const view::TalkView::Terms* own = nullptr;
    for (const auto& x : t.terms) if (x.personal) own = &x;
    contract_terms(l, o, own);
    if (const std::string* v = l.option("fee")) o.fee = money(*v, "fee");
    if (const std::string* v = l.option("exchange")) o.exchange = *v == "none" ? kNoExchange : player_arg(*v, true);
    if (const std::string* v = l.option("option")) { o.buyout = *v != "no"; if (*v != "no" && *v != "yes") o.buyout_value = money(*v, "option"); }
    if (const std::string* v = l.option("option-salary")) o.buyout_wage = money(*v, "option-salary");
    const int id = t.kind == view::TalkKind::Renewal ? kCmdRenewalReOffer : kCmdReOffer;
    const PrecheckResult pre = reoffer_precheck(world(), tables_, o);
    if (pre.kind != PrecheckResult::Kind::Allowed) refuse(id, *t.player, pre);
    const OfferReport r = run_user_reoffer(world(), tables_, o, nullptr, &career_.rng);
    if (r.result != OfferReport::Result::Done) throw Refused(reason(r.issues));
    std::printf("Your offer is on its way.\n");
    ran(id, r.issues);
  }

  void end(const Line& l) {
    const view::TalkView t = talk_arg(l);
    const CommandReport r = end_negotiations(world(), size_t(t.kind), t.slot);
    if (r.result != CommandResult::Done) throw Refused(reason(r.issues));
    unsaved_ = true;
    remember_talks(all_talks());
    std::printf("The talks are over.\n");
  }

  void renew(const Line& l) {
    need_club();
    UserCommand c;
    c.id = kCmdRenewalOffer;
    c.player = player_arg(l.text(), true);
    c.player_id = world().players[c.player].id30;
    if (world().players[c.player].team0 != club()->handle) throw Refused("he does not play for you");
    contract_terms(l, c, nullptr);
    command(c);
  }

  void refuse_talks(const Line& l) {
    const view::TalkView t = talk_arg(l);
    if (t.kind != view::TalkKind::Renewal) throw Refused("\"refuse\" is for renewals (r1); \"end\" closes other talks");
    const CommandReport r = refuse_renewal(world(), t.slot);
    if (r.result != CommandResult::Done) throw Refused(reason(r.issues));
    unsaved_ = true;
    remember_talks(all_talks());
    std::printf("His contract will not be renewed.\n");
  }

  void list(const Line& l) {
    need_club();
    if (l.words.size() < 2) throw Refused("list <player> with one or more of: transfer, loan, above, refuse, off");
    PlayerListing b;
    std::string who;
    for (const std::string& raw : l.words) {
      const std::string w = lower(raw);
      if (w == "transfer") b.transfer = true;
      else if (w == "loan") b.loan = true;
      else if (w == "above") b.above_value = true;
      else if (w == "refuse") b.refuse_all = true;
      else if (w != "off") who += (who.empty() ? "" : " ") + raw;
    }
    const CommandReport r = set_player_listing(world(), player_arg(who, true), b);
    if (r.result != CommandResult::Done) throw Refused(reason(r.issues));
    unsaved_ = true;
    std::printf("Done.\n");
  }

  void train(const Line& l) {
    need_club();
    static constexpr const char* kAreas[] = {"shooting", "passing", "dribbling", "defence", "speed", "strength", "goalkeeping"};
    std::array<int, 7> points{};
    bool focus = false;
    for (const auto& [key, value] : l.options) {
      const auto a = std::find_if(std::begin(kAreas), std::end(kAreas), [&, &key = key](const char* n) { return key == n; });
      if (a == std::end(kAreas)) throw Refused("no training area is called \"" + key + "\": shooting, passing, dribbling, defence, speed, strength, goalkeeping");
      points[size_t(a - std::begin(kAreas))] = int(number(value, "points"));
      focus = true;
    }
    std::string who = l.text();
    std::optional<int> kind;
    if (!focus && l.words.size() > 1 && std::all_of(l.words.back().begin(), l.words.back().end(), [](unsigned char c) { return std::isdigit(c); })) {
      kind = int(number(l.words.back(), "training"));
      who.resize(who.size() - l.words.back().size() - 1);
    }
    const uint32_t i = player_arg(who, true);
    if (!find_training_entry(world(), i) || world().players[i].team0 != club()->handle) throw Refused("he does not train with you");
    if (!focus && !kind) {
      for (int k = 0; k <= 21; ++k) if (training_kind_allowed(world(), i, k, tables_.development.training)) std::printf("  %2d  %s\n", k, text({training_kind_text(k), {}}).c_str());
      std::printf("  or five points: train %u shooting=3 passing=2\n", i);
      return;
    }
    if (focus ? !set_focused_training(world(), i, points) : !set_training_kind(world(), i, *kind, tables_.development.training))
      throw Refused(focus ? "there are five points to give" : "his positions do not allow that style; \"train " + std::to_string(i) + "\" lists what he can train");
    unsaved_ = true;
    std::printf("Done.\n");
  }

  void budgets(const Line& l) {
    need_club();
    static constexpr std::array<uint32_t, view::kBudgetChoices> kNames{1901329, 1901330, 1901331, 3342530, 1901334, 5046283, 1901333};
    auto choices = view::budget_choices(world());
    if (!l.words.empty()) {
      const auto n = number(l.words.front(), "line");
      if (n < 1 || size_t(n) > choices.size()) throw Refused("the lines are 1 to " + std::to_string(choices.size()));
      auto& c = choices[size_t(n - 1)];
      c = c == view::Budget::transfers ? view::Budget::salaries : view::Budget::transfers;
      view::set_budget_choices(world(), choices);
      unsaved_ = true;
    }
    for (size_t i = 0; i < choices.size(); ++i)
      std::printf("  %zu  %-28s %s\n", i + 1, text({kNames[i], {}}).c_str(), text({choices[i] == view::Budget::transfers ? 1639046u : 1639047u, {}}).c_str());
  }

  static constexpr const char* kGroups[] = {"weakest", "any", "forwards", "midfielders", "defenders", "goalkeepers"};
  static constexpr const char* kModes[] = {"", "rating", "developing", "utility", "skills", "none"};
  static constexpr const char* kRegions[] = {"all", "england", "france", "italy", "netherlands", "spain", "portugal", "russia", "denmark", "switzerland", "scotland", "turkey", "belgium",
                                           "europe", "brazil", "argentina", "chile", "colombia", "southamerica", "", "centralamerica", "china", "thailand", "asia", "africa"};

  void scouts(const Line&) {
    const auto all = view::scouts_view(world());
    if (all.empty()) throw Refused("this career has no scouts");
    for (size_t k = 0; k < all.size(); ++k) {
      const view::ScoutView& v = all[k];
      std::printf("  scout %zu %s  group=%s position=%s area=%s by=%s budget=%s\n", k + 1, v.active ? "on " : "off", v.group < 6 ? kGroups[v.group] : "?",
                  v.position < 13 ? kPositions[v.position] : "any", v.region < std::size(kRegions) ? kRegions[v.region] : "?", v.mode < 6 ? kModes[v.mode] : "?",
                  v.keeps_limits ? "keep" : "ignore");
      for (const auto& f : v.found) std::printf("     found %s  %s\n", date_text(f.day).c_str(), player_line(f.player).c_str());
    }
  }

  void scout(const Line& l) {
    need_club();
    if (!world().scout) throw Refused("this career has no scouts");
    const int64_t n = l.words.empty() ? 0 : number(l.words[0], "scout");
    if (n < 1 || n > 3) throw Refused("which scout? 1, 2 or 3");
    const pes::scout::ScoutRecord& r = world().scout->records[size_t(n - 1)];
    pes::scout::ScoutOrder o{uint8_t(r.w1c) != 0, r.kind, r.position, r.flags & 0xFF, r.mode, (r.flags & 0x300) != 0};
    if (l.words.size() > 1) {
      const std::string s = lower(l.words[1]);
      if (s != "on" && s != "off") throw Refused("scout " + l.words[0] + " on, or off");
      o.active = s == "on";
    }
    for (const auto& [key, value] : l.options) {
      if (key == "group") { o.kind = choice(lower(value), kGroups, "group"); o.position = 13; }
      else if (key == "area") o.region = choice(lower(value), kRegions, "area");
      else if (key == "by") o.mode = choice(lower(value), kModes, "by");
      else if (key == "budget") { if (value != "keep" && value != "ignore") throw Refused("budget: keep or ignore"); o.within_budget = value == "keep"; }
      else if (key != "position") throw Refused("a scout has no setting \"" + key + "\": group, position, area, by, budget");
    }
    if (const std::string* v = l.option("position")) {
      std::string upper = *v;
      for (char& c : upper) if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
      o.position = lower(*v) == "any" ? 13 : choice(upper, kPositions, "position");
    }
    if (!pes::scout::set_scout_order(world(), size_t(n - 1), o)) throw Refused("that position is not in the group; set the group first or with it");
    unsaved_ = true;
    std::printf("Done. The next search is in two weeks.\n");
  }

  void skill(const Line& l) {
    need_club();
    if (l.words.empty()) throw Refused("skill <player> <number, or off>; without a number: what he can learn");
    const std::string what = lower(l.words.back());
    const bool number_of = l.words.size() > 1 && std::all_of(what.begin(), what.end(), [](unsigned char c) { return std::isdigit(c); });
    const bool chosen = number_of || (l.words.size() > 1 && what == "off");
    std::string who = l.text();
    if (chosen) who.resize(who.size() - what.size() - 1);
    const uint32_t i = player_arg(who, true);
    if (!find_training_entry(world(), i) || world().players[i].team0 != club()->handle) throw Refused("he does not train with you");
    const auto learns = [&](int wanted) {   // the original's page offers him only then; the one he learns now counts too
      const auto& ids = tables_.development.dev.skill_ids;
      const auto at = std::find(ids.begin(), ids.end(), wanted);
      if (at == ids.end()) return false;
      const auto all = view::skill_candidates(world(), tables_.development, size_t(at - ids.begin()));
      const auto now = view::skill_in_training(world(), tables_.development);
      return std::find(all.begin(), all.end(), i) != all.end() || (now && now->player == i && ids[now->skill] == wanted);
    };
    if (!chosen) {
      for (const int f : tables_.development.dev.skill_ids) if (learns(f)) std::printf("  %3d  %s\n", f, field(f).c_str());
      return;
    }
    if (number_of && !learns(int(number(what, "skill")))) throw Refused("no such skill, or not one he can learn; \"skill <player>\" says what he can");
    set_skill_training(world(), i, number_of ? int(number(what, "skill")) : kNoSkill);
    unsaved_ = true;
    std::printf("Done.\n");
  }

  void shirt(const Line& l) {
    need_club();
    const World& w = world();
    if (l.words.empty()) {
      std::map<uint16_t, uint32_t> by_number;
      for (const view::PlayerView& p : view::squad_view(w, tables_.development, club()->handle)) by_number[w.players[p.player].shirt] = p.player;
      for (const auto& [n, p] : by_number) std::printf("  %3d  #%-6u %s\n", n, p, player(p).c_str());
      return;
    }
    const std::string n = l.words.back();
    if (l.words.size() < 2 || !std::all_of(n.begin(), n.end(), [](unsigned char c) { return std::isdigit(c); })) throw Refused("shirt <player> <number>; without them: who has which");
    std::string who = l.text();
    who.resize(who.size() - n.size() - 1);
    const uint32_t i = player_arg(who, true);
    const auto wanted = number(n, "shirt");
    if (wanted < 1 || wanted > kNoShirtLeft || !w.user_team() || !change_shirt(world(), *w.user_team(), i, uint16_t(wanted))) throw Refused("a player of your club, and a number from 1 to 999");
    unsaved_ = true;
    std::printf("%s has the number %d.\n", player(i).c_str(), w.players[i].shirt);
  }

  void favourites(const Line& l) {
    need_club();
    if (l.words.empty()) {
      for (const auto& d : world().history.diaries)
        if (d.ticked) std::printf("  %-26s%s\n", names_->player(world(), d.player).c_str(), d.registered ? "" : "  from tomorrow on");
      return;
    }
    const bool off = l.words.size() > 1 && lower(l.words.back()) == "off";
    std::string who = l.text();
    if (off) who.resize(who.size() - 4);
    const uint32_t i = player_arg(who, true);
    if (off && favourite_registered(world(), i)) forget_favourite(world(), i);
    else if (off != favourite_ticked(world(), i) || !tick_favourite(world(), i)) throw Refused("a favourite plays for you, there are eleven at most, and only a favourite can be given up");
    unsaved_ = true;
    std::printf("Done.\n");
  }

  void jobs(const Line&) {
    const view::PostsView v = view::posts_view(world());
    for (const auto& o : v.offers)
      std::printf("  %-6u %-26s until %s%s\n", view::team_id(o.team), names_->team(o.team).c_str(), date_text(o.until).c_str(), o.chosen ? "  chosen" : "");
    if (v.offers.empty()) std::printf("  no offers\n");
    if (v.request) std::printf("  you asked %s; the answer comes on %s\n", names_->team(v.request->club).c_str(), date_text(v.request->answer_on).c_str());
  }

  void take(const Line& l) {
    const uint32_t team = club_arg(l.text());
    if (!choose_offer(world(), team)) throw Refused(names_->team(team) + " makes you no offer");
    unsaved_ = true;
    std::printf("Chosen. It is carried out on the last day of the offers; until then you can choose another or \"drop\" it.\n");
  }

  void drop(const Line& l) {
    const std::string what = l.words.empty() ? "" : lower(l.words[0]);
    if (what != "club" && what != "nation") throw Refused("drop club, or drop nation");
    drop_choice(world(), what == "nation");
    unsaved_ = true;
    std::printf("Done.\n");
  }

  void ask(const Line& l) {
    const uint32_t team = club_arg(l.text());
    if (!request_club(world(), team)) throw Refused("you cannot ask " + names_->team(team) + ": your own club, no club, or asked already");
    unsaved_ = true;
    std::printf("Asked. The answer comes on %s.\n", date_text(world().manager_offers.request->answer_on).c_str());
  }

  void unported(const Line&) {
    for (const std::string& s : unported_) std::printf("  %s\n", s.c_str());
    if (unported_.empty()) std::printf("  none\n");
  }

  void set_chance(const Line& l) {
    if (l.words.empty()) throw Refused("chance <number>, before a career is open");
    if (open_) throw Refused("a career is open already");
    session_.chance(uint32_t(number(l.words[0], "chance")));
  }

  void check(const Line& l) {
    if (!open_ && !l.words.empty()) { ++failed_checks_; done_ = true; std::printf("CHECK FAILED: no career is open\n"); return; }
    if (!open_) throw Refused("no career is open: \"new\" or \"load\" first");
    const uint64_t now = session_fingerprint(world(), career_.rng, career_.alt);
    std::printf("%016" PRIx64 "\n", now);
    if (l.words.empty()) return;
    if (std::strtoull(l.words[0].c_str(), nullptr, 16) == now) return;
    ++failed_checks_;
    std::printf("CHECK FAILED on %s\n", date_text(world().date).c_str());
    done_ = true;
  }

  CareerSession session_;
  FileStorage& files_ = session_.files;
  const std::string& data_ = session_.data;
  const pes::vfs::Vfs& vfs_ = session_.vfs;
  const MlTables& tables_ = session_.tables;
  const CareerNames* names_ = &session_.names;
  Career& career_ = session_.career;
  std::string& manager_ = session_.manager;
  bool &open_ = session_.open, &unsaved_ = session_.unsaved;
  const int& slot_ = session_.slot;
  bool done_ = false, scripted_ = false;
  int scene_ = -1, failed_checks_ = 0;
  std::optional<int> first_answer_;   // to a scene that asks again
  std::set<uint64_t> seen_;                                      // the offers and answers shown at the last look (TalkView::Terms::mark)
  std::map<std::pair<view::TalkKind, uint32_t>, TalksBefore> talks_;  // the talks open then, by kind and player
  TalkNumbers numbers_;
  std::set<std::string> unported_;                         // parts of the original met and not built
  SessionLog log_;
  std::set<std::string> logged_unported_;
  std::vector<PlayedHere> played_;                         // his matches of the last step
  std::map<std::string, std::string> logged_reports_;      // of the log that is repeated: seed of the match, report
};

const std::vector<Program::Command>& Program::commands() {
  using P = Program;
  static const std::vector<Command> all = {
      {"help", "help [command]", "the commands", &P::help, false},
      {"clubs", "clubs <part of a name>", "clubs to manage, with their numbers", &P::clubs, false, false, Names::Clubs},
      {"managers", "managers", "managers to play as", &P::managers, false},
      {"new", "new <club> [setting=value ...]", "begin a career; settings: docs/career-program.md", &P::begin, false, false, Names::Clubs, "manager= name= budget= transfers= negotiation= window= stops= salaries= level= minutes= currency= attire= lineup= league= country= seed= seed2= sure=yes"},
      {"settings", "settings [setting=value ...]", "the general settings of the career, and changes of them", &P::settings, true, false, Names::None, "transfers= negotiation= budget= salaries= level= minutes= stops="},
      {"save", "save [slot]", "keep the career", &P::save},
      {"load", "load [slot] [previous]", "carry on a kept career, or the save before it", &P::load, false, false, Names::None, "previous sure=yes"},
      {"saves", "saves", "the kept careers", &P::saves, false},
      {"delete", "delete <slot> sure=yes", "remove a slot", &P::erase, false, false, Names::None, "sure=yes"},
      {"quit", "quit [sure=yes]", "end the program", &P::quit, false, false, Names::None, "sure=yes"},
      {"exit", "exit [sure=yes]", "the same", &P::quit, false, false, Names::None, "sure=yes"},
      {"next", "next [n] [accept=yes]", "go on to the next stop, or n stops", &P::next, true, false, Names::None, "accept=yes"},
      {"hour", "hour [accept=yes]", "on a transfer deadline day: let one hour pass", &P::hour, true, false, Names::None, "accept=yes"},
      {"go", "go <date> [accept=yes]", "go on to a date; stops when something needs you", &P::go, true, false, Names::None, "accept=yes"},
      {"answer", "answer <1|2|3>", "answer the scene that waits", &P::answer, true, true},
      {"status", "status", "date, club, money, next match", &P::status, true, true},
      {"headlines", "headlines", "the news report of this stop", &P::headlines, true, true},
      {"squad", "squad [club]", "the players", &P::squad, true, true, Names::Teams},
      {"tactics", "tactics [club]", "formations, their settings and the set-piece takers, as numbers", &P::tactics, true, true, Names::Teams},
      {"plan", "plan [change] [tactics=1..3] [formation=1..3]", "your game plan and one change of it; \"plan help\" names them", &P::plan, true, true, Names::Own, "tactics= formation="},
      {"player", "player <player>", "one player", &P::show_player, true, true, Names::Everyone},
      {"find", "find <part of a name>", "players of every club", &P::find, true, true, Names::Everyone},
      {"table", "table [competition]", "a league's table", &P::table, true, true, Names::Competitions},
      {"competitions", "competitions", "your club's competitions", &P::competitions, true, true},
      {"match", "match", "your next match: both teams, competition, ground, kick-off", &P::match, true, true},
      {"view", "view", "the match engine's test view of that match; decides nothing", &P::view_match, true, true, Names::None, "frames= picture="},
      {"fixtures", "fixtures [n]", "your next matches", &P::fixtures, true, true},
      {"results", "results [n]", "your last matches", &P::results, true, true},
      {"news", "news [number]", "your mail, or one mail", &P::news, true, true},
      {"finances", "finances", "budgets and income", &P::finances, true, true},
      {"budgets", "budgets [<line>]", "which budget takes each kind of income; with a line's number: the other one", &P::budgets, true},
      {"favourites", "favourites [<player> [off]]", "your favourite players, eleven at most; with a player: one more, or off", &P::favourites, true, false, Names::Own, "off"},
      {"objectives", "objectives", "what the owner wants", &P::objectives, true, true},
      {"offers", "offers", "all talks about players", &P::offers, true, true},
      {"buy", "buy <player> [exchange=<player>]", "offer for a player", &P::buy, true, false, Names::Others, "exchange="},
      {"loan", "loan <player> [term=short] [option=yes|<fee>] [option-salary=]", "ask for a player on loan", &P::loan, true, false, Names::Others, "term=short option= option-salary="},
      {"exercise", "exercise <player>", "buy a player you have on loan by his option", &P::exercise, true, false, Names::Own},
      {"accept", "accept <talks>", "agree: a purchase, an offer for your player, a renewal", &P::accept, true, false, Names::Talks},
      {"counter", "counter <talks> [fee=] [salary=] [until=] ...", "a new offer in open talks", &P::counter, true, false, Names::Talks, "fee= salary= until= release= appearance= win= goal= cleansheet= exchange= option= option-salary="},
      {"end", "end <talks>", "break off talks", &P::end, true, false, Names::Talks},
      {"renew", "renew <player> [salary=] [until=] ...", "offer your player a new contract", &P::renew, true, false, Names::Own, "salary= until= release= appearance= win= goal= cleansheet="},
      {"release", "release <player> sure=yes", "end a player's contract today, for a severance", &P::release, true, false, Names::Own, "sure=yes"},
      {"refuse", "refuse <talks>", "do not renew a contract", &P::refuse_talks, true, false, Names::Talks},
      {"list", "list <player> transfer|loan|above|refuse|off", "how you take offers for a player", &P::list, true, false, Names::Own, "transfer loan above refuse off"},
      {"train", "train <player> [<style number>, or areas=points]", "how a player trains; without a choice: what he can", &P::train, true, false, Names::Own, "shooting= passing= dribbling= defence= speed= strength= goalkeeping="},
      {"skill", "skill <player> [<number>|off]", "the skill a player learns; without a number: what he can", &P::skill, true, false, Names::Own, "off"},
      {"shirt", "shirt [<player> <number>]", "a player's number, exchanged with whoever has it; without them: who has which", &P::shirt, true, false, Names::Own},
      {"scouts", "scouts", "your scouts' orders and finds", &P::scouts, true, true},
      {"scout", "scout <1|2|3> [on|off] [group= position= area= by= budget=]", "a scout's orders", &P::scout, true, false, Names::None, "on off group= position= area= by= budget=keep budget=ignore"},
      {"jobs", "jobs", "who offers you a post", &P::jobs, true, true},
      {"take", "take <team>", "choose an offered post", &P::take, true, false, Names::Teams},
      {"drop", "drop club|nation", "give the choice up", &P::drop, true, false, Names::None, "club nation"},
      {"ask", "ask <club>", "ask a club for a post", &P::ask, true, false, Names::Teams},
      {"unported", "unported", "parts of the original this career met that are not built", &P::unported, true, true},
      {"chance", "chance <number>", "what is left to chance in this session, for logs", &P::set_chance, false},
      {"check", "check [fingerprint]", "the career's fingerprint, for tests", &P::check, false},
  };
  return all;
}

}  // namespace

int run_career(const CareerProgram& p) {
  try {
    Program program(p);
    if (p.script.empty()) return program.run(p.editing, p.log ? p.saves_dir : "");
    std::ifstream in(p.script);
    if (!in) throw std::runtime_error("cannot read " + p.script);
    return program.run(in);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "career: %s\n", e.what());
    return 1;
  }
}

}  // namespace pes::platform
