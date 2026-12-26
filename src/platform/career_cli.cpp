#include "career_cli.h"

#include <algorithm>
#include <cctype>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "file_storage.h"
#include "build_info.h"
#include "line_input.h"
#include "session_log.h"
#include "ml/calendar.h"
#include "ml/career.h"
#include "ml/career_texts.h"
#include "ml/career_values.h"
#include "ml/date.h"
#include "ml/deadline_day.h"
#include "ml/manager_offers.h"
#include "ml/manager_posts.h"
#include "ml/objectives_cycle.h"
#include "ml/save_slots.h"
#include "ml/scenes.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_training.h"
#include "pc/career_files.h"
#include "pc/career_names.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"
#include "scout/scout_day.h"
#include "vfs/vfs.h"

namespace pes::platform {

namespace {

using namespace pes::ml;

constexpr const char* kPositions[] = {"GK", "CB", "LB", "RB", "DMF", "CMF", "LMF", "RMF", "AMF", "LWF", "RWF", "SS", "CF"};
constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;  // 1 January 9999
constexpr uint32_t kNoTeam = 0xFFFFFFFFu;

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
  explicit Program(const CareerProgram& p) : files_(p.saves_dir), data_(p.data_dir) {
    vfs_.mount_game(data_);
    tables_ = read_ml_tables(data_ + "/../PES2021.exe");
    if (!tables_.complete()) throw std::runtime_error("PES2021.exe beside the Data folder is missing or not version 1.01.00");
    tables_.derbies = read_derbies(data_);
    read_scout_countries(vfs_, tables_.scout);
    names_.emplace(vfs_, p.language);
    chance(std::random_device{}());
  }

  // Everything of this session that is left to chance comes from one number: the start of the program's two generators (the game's start at the clock)
  // and the seed of a new career without seed=.
  void chance(uint32_t number) {
    chance_ = number;
    clock_.seed(number);
    for (uint32_t& s : career_.rng.s) s = uint32_t(clock_()) | 1u;
    career_.alt = pes::competition::XorshiftAlt::from_seed(uint32_t(clock_()));
  }

  int run(std::istream& script) {
    for (std::string raw; !done_ && std::getline(script, raw);) {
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
    std::ifstream exe(data_ + "/../PES2021.exe", std::ios::binary | std::ios::ate);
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
    log_.command("chance " + std::to_string(chance_));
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
          if (w.players[i].id30 == 0 || !w.dev[i].present) continue;
          const bool own = club() && w.players[i].team0 == club()->handle;
          if (it->names == Names::Everyone || own == (it->names == Names::Own)) complete_name(out, player(i), name);
        }
        break;
      case Names::Teams: for (const Team& t : w.teams) complete_name(out, names_->team(t.handle), name); break;
      case Names::Competitions: for (const auto& [reg, _] : w.regs) complete_name(out, names_->competition(reg), name); break;
      case Names::Talks:
        if (!name.empty() && name != typed) break;
        for (size_t list = 0; list < 3; ++list)
          for (size_t s = 0; s < w.deals.lists[list].size(); ++s) offer(kLists[list] + std::to_string(s + 1));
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
      if (w.players[i].id30 == 0 || !w.dev[i].present || fold_name(player(i)).find(want) == std::string::npos) continue;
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
      if (digits ? t.handle >> 14 == uint32_t(number(s, "club")) : name == fold_name(s)) return t.handle;
      if (!digits && name.find(fold_name(s)) != std::string::npos) found.push_back(t.handle);
    }
    if (found.size() == 1) return found[0];
    if (found.empty()) throw Refused("no club or national team is called \"" + s + "\"");
    std::string list;
    for (size_t i = 0; i < found.size() && i < 12; ++i) list += "\n  " + std::to_string(found[i] >> 14) + "  " + names_->team(found[i]);
    throw Refused("more than one team is called so; take the number:" + list);
  }

  // The competitions of the manager's club, the one with the most matches (his league) first.
  std::vector<int> own_competitions() {
    std::map<int, int> n;
    for (const Match& m : world().matches)
      if (club() && (m.home == club()->handle || m.away == club()->handle)) ++n[m.reg];
    std::vector<int> out;
    for (const auto& [reg, _] : n) out.push_back(reg);
    std::stable_sort(out.begin(), out.end(), [&](int a, int b) { return n[a] > n[b]; });
    return out;
  }

  int competition_arg(const std::string& s) {
    if (s.empty()) {
      const auto own = own_competitions();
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

  std::string player_line(uint32_t i) {
    const World& w = world();
    const Player& p = w.players[i];
    const int pos = w.dev[i].f[0];
    char b[200];
    std::snprintf(b, sizeof b, "#%-6u %-3s %-24s age %2d  rating %2d  ", i, pos >= 0 && pos < 13 ? kPositions[pos] : "?", player(i).c_str(), p.age & 0xFF,
                  offer_rating13(w, tables_, i));
    return b + (p.team0 == kNoTeam ? std::string("no club") : names_->team(p.team0));
  }

  std::string match_line(const Match& m) {
    const bool over = m.played || m.recorded;
    char score[16] = "-";
    if (over && m.home_goals >= 0) std::snprintf(score, sizeof score, "%d:%d", m.home_goals, m.away_goals);
    char b[240];
    std::snprintf(b, sizeof b, "%s  %-26s %5s  %-26s %s", date_text(m.date).c_str(), names_->team(m.home).c_str(), score, names_->team(m.away).c_str(),
                  names_->competition(m.reg).c_str());
    return b;
  }

  std::vector<const Match*> own_matches(bool over) {
    std::vector<const Match*> out;
    for (const Match& m : world().matches)
      if (((m.home == world().manager_club || m.away == world().manager_club) || (world().national_job != kNoTeam && (m.home == world().national_job || m.away == world().national_job))) &&
          (m.played || m.recorded) == over)
        out.push_back(&m);
    std::stable_sort(out.begin(), out.end(), [](const Match* a, const Match* b) { return day_number(a->date) < day_number(b->date); });
    return out;
  }

  // The career keeps a message only for the stop that shows it; the mail of this session stays readable here.
  // shortcut: not in a save, until the original's mailbox is built (S1D-10).
  struct Letter { std::string date, title, body; };
  void take_mail(const std::vector<World::Message>& before, bool show) {
    for (const World::Message& m : world().messages) {
      if (m.id == 0xFF || std::find(before.begin(), before.end(), m) != before.end()) continue;
      const auto mail = mail_of(world(), tables_, m);
      if (!mail) continue;
      letters_.insert(letters_.begin(), {date_text(m.date), text(mail_title(tables_.texts, *mail), players_of(*mail)), text(mail_body(tables_.texts, *mail), players_of(*mail))});
      if (show) std::printf("  Mail: %s\n", letters_.front().title.c_str());
    }
  }
  static std::vector<uint64_t> players_of(const Mail& m) {
    std::vector<uint64_t> out;
    for (const uint64_t p : m.players) if (p >> 32) out.push_back(p);
    return out;
  }

  // ---- talks: list 0 purchases "b1", list 1 sales "s1", list 2 renewals "r1"

  static constexpr const char* kLists = "bsr";
  struct Talk { size_t list = 0, slot = 0; };

  Talk talk_arg(const Line& l) {
    const std::string s = l.words.empty() ? "" : lower(l.words[0]);
    const char* at = s.empty() ? nullptr : std::strchr(kLists, s[0]);
    if (!at || s.size() < 2) throw Refused("which talks? their number in \"offers\", such as b1, s1 or r1");
    Talk t{size_t(at - kLists), 0};
    const int64_t n = number(s.substr(1), "talks");
    if (n < 1 || n > int64_t(world().deals.lists[t.list].size())) throw Refused("there are no talks " + s);
    t.slot = size_t(n - 1);
    return t;
  }

  struct Term { const Contract* contract; const Round* round; };
  std::vector<Term> last_terms(const TrackerSlot& s) {
    std::vector<Term> out;
    for (const Negotiation& n : s.negotiations)
      if (!n.rounds.empty())
        if (const Contract* c = find_contract(world().deals.station, n.rounds.back().contract)) out.push_back({c, &n.rounds.back()});
    return out;
  }

  // What the original's menu lets him accept: terms the other side has agreed to or has put forward itself. The command does not look (static, probable).
  static bool acceptable(const std::vector<Term>& all, size_t list) {
    const uint8_t own_round = list == 1 ? 2 : 1;
    return !all.empty() && std::all_of(all.begin(), all.end(), [&](const Term& x) { return x.contract->status == 3 || (x.contract->status == 1 && x.round->kind != own_round); });
  }

  std::string terms(const Contract& c) {
    std::string s;
    if (c.kind == kContractTeam) {
      s = is_invalid_date(c.loan_date) ? "fee " + money_text(c.fee) : "loan until " + date_text(c.loan_date) + ", fee " + money_text(c.fee);
      for (const uint64_t m : c.members) s += ", with " + player(uint32_t(m & 0xFFFF)) + " in exchange";
      if (c.buyout) s += ", option to buy for " + money_text(c.buyout->value);
      if (c.resell) s += ", share of a resale " + std::to_string(c.resell->value);
      return s;
    }
    s = "contract until " + date_text(c.end) + ", salary " + money_text(c.wage);
    static constexpr const char* kBonus[] = {"appearance", "win", "goal", "clean sheet"};
    for (size_t k = 0; k < 4; ++k) if (c.options[k]) s += std::string(", ") + kBonus[k] + " bonus " + money_text(c.options[k]);
    if (c.offer_value) s += ", release fee " + money_text(c.offer_value);
    return s;
  }

  void show_talk(size_t list, size_t slot) {
    const TrackerSlot& s = world().deals.lists[list][slot];
    const auto subject = slot_subject(world().deals.station, s);
    const uint8_t own_round = list == 1 ? 2 : 1;
    const auto all = last_terms(s);
    uint32_t until = kDateInvalid, from = kDateInvalid;
    bool refused = false, agreed = true, final = true, mine = false, counter = false;
    for (const auto& [c, round] : all) {
      final = final && c->status >= 4;
      if (!is_invalid_date(c->status_date)) from = c->status_date;
      refused = refused || c->status == 2;
      agreed = agreed && c->status >= 3;
      if (c->status == 1) { (round->kind != own_round ? counter : mine) = true; until = round->date_b; }
    }
    const std::string state = all.empty() ? "over" : final ? "settled" + (is_invalid_date(from) ? "" : ", from " + date_text(from)) : refused ? "refused: \"counter\" or \"end\"" : agreed && list != 1 ? "agreed: \"accept\" makes it final" : agreed ? "accepted" :
                              mine ? "your offer waits for an answer" : counter ? std::string(list == 1 ? "an offer for him" : "a counter-offer") + ": \"accept\", \"counter\" or \"end\"" : "open";
    std::printf("  %c%zu  %s: %s%s\n", kLists[list], slot + 1, subject ? player(*subject).c_str() : "?", state.c_str(),
                !is_invalid_date(until) ? (" (until " + date_text(until) + ")").c_str() : "");
    for (const auto& [c, round] : all) {
      const uint32_t other = list == 1 ? c->buyer : c->kind == kContractTeam ? uint32_t(c->subject) : kNoTeam;
      const char* says = c->status == 2 ? "says no to " : c->status >= 3 ? "agrees to " : round->kind == own_round ? "" : list == 1 ? "offers " : "wants ";
      std::printf("        %s: %s%s\n", other != kNoTeam ? names_->team(other).c_str() : "the player", says, terms(*c).c_str());
    }
  }

  // ---- a stop

  // Shows the scenes of this stop up to the first that asks for an answer; those that only tell something are closed as they are read.
  void scenes() {
    while ((scene_ = career_scene(career_, tables_)) >= 0) {
      const SceneRecord& r = world().scenes[size_t(scene_)];
      const auto lines = scene_lines(world(), tables_, scene_, r);
      const bool asks = scene_asks(tables_, scene_);
      const auto say = [&](int n, const char* before) {
        for (const SceneLine& l : lines) if (l.line == n) std::printf("%s%s\n", before, text(l.text).c_str());
      };
      std::printf("\n--- Scene %d\n", scene_);
      for (const int n : {14, 15, 0}) say(n, "");
      if (!asks) { close_scene(world(), tables_, std::nullopt, career_.rng); continue; }
      for (int a = 0; a < 3; ++a) say(2 + 2 * a, ("  answer " + std::to_string(a + 1) + ": ").c_str());
      return;
    }
  }

  // What waits for the manager at this stop.
  void waits() {
    if (scene_ >= 0) return;
    const World& w = world();
    if (w.job.dismissed) std::printf("You have been dismissed. Clubs may offer you a post: \"jobs\".\n");
    if (must_choose_club(w)) std::printf("Today you have to choose a club: \"jobs\", then \"take\".\n");
    if (w.deadline_hours) std::printf("Transfer deadline day: %u hours are left. Offers and answers take hours; \"next\" ends the day.\n", w.deadline_hours);
  }

  std::set<std::pair<size_t, uint32_t>> talks() {
    std::set<std::pair<size_t, uint32_t>> out;
    for (size_t l = 0; l < 3; ++l)
      for (const TrackerSlot& s : world().deals.lists[l])
        if (const auto subject = slot_subject(world().deals.station, s)) out.insert({l, *subject});
    return out;
  }

  void forget_talks() {
    seen_.clear();
    for (const Contract& c : world().deals.station.contracts) seen_[{c.id, c.serial}] = c.status;
    talks_ = talks();
  }

  // The talks in which the other side has moved since the last look, and those that are gone.
  bool new_answers(bool show) {
    bool any = false;
    for (size_t l = 0; l < 3; ++l)
      for (size_t s = 0; s < world().deals.lists[l].size(); ++s) {
        bool fresh = false;
        for (const auto& [c, round] : last_terms(world().deals.lists[l][s])) {
          const auto it = seen_.find({c->id, c->serial});
          fresh = fresh || it == seen_.end() || it->second != c->status;
        }
        if (fresh && show) show_talk(l, s);
        any = any || fresh;
      }
    const auto open = talks();
    for (const auto& talk : talks_)
      if (show && !open.count(talk)) std::printf("  The talks about %s are over.\n", player(talk.second).c_str());
    forget_talks();
    return any;
  }

  // One step; false when nothing moved.
  bool step(uint32_t until) {
    const uint32_t from = world().date;
    const std::vector<World::Message> before = world().messages;
    const uint32_t post = world().manager_club;
    const RunReport r = career_next(career_, tables_, until, [&](const RunEvent& e, const World&, const pes::competition::Xorshift128&) {
      if (e.stage == RunStage::AfterStep) for (const auto* list : {&e.day->unsupported, &e.day->agent_issues}) for (const std::string& s : *list) unported_.insert(s);
    });
    if (r.must_choose_club) throw Refused("you have to choose a club first: \"jobs\", then \"take\". Without an offer the career is over.");
    if (r.steps == 0) return false;
    unsaved_ = true;
    std::printf("\n%s\n", date_text(world().date).c_str());
    for (const Match* m : own_matches(true))
      if (day_number(m->date) >= day_number(from) && day_number(m->date) < day_number(world().date)) std::printf("  %s\n", match_line(*m).c_str());
    take_mail(before, true);
    if (world().manager_club != post) std::printf("  You now manage %s.\n", names_->team(world().manager_club).c_str());
    scenes();
    waits();
    return true;
  }

  void need_club() { if (!club() || world().job.dismissed) throw Refused("you have no club"); }

  // The refusal in the game's own words.
  [[noreturn]] void refuse(int command, uint32_t player, const PrecheckResult& r) {
    if (r.kind == PrecheckResult::Kind::Unsupported) throw Unsupported("not possible in this version: " + r.reason);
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
    const auto level = [&](const char* key, int otherwise) {
      const std::string* v = l.option(key);
      if (!v) return otherwise;
      const int64_t n = number(*v, key);
      if (n < 0 || n > 4) throw Refused(std::string(key) + ": 0 to 4");
      return int(n);
    };
    const auto choice = [&](const char* key, const char* a, const char* b, bool otherwise) {
      const std::string* v = l.option(key);
      if (!v) return otherwise;
      if (*v != a && *v != b) throw Refused(std::string(key) + ": " + a + " or " + b);
      return *v == a;
    };
    s.budget_level = level("budget", 2);
    s.transfer_frequency = level("transfers", 2);
    s.negotiation = level("negotiation", 2);
    s.first_window = choice("window", "on", "off", true);
    s.club_team_lineup = choice("lineup", "club", "original", true);
    if (const std::string* v = l.option("stops")) {
      static const std::map<std::string, uint32_t> kStops = {{"progress", 0}, {"never", 31}, {"every", 1}, {"5days", 5}};
      const auto it = kStops.find(*v);
      if (it == kStops.end()) throw Refused("stops: progress, never, every or 5days");
      s.stops = it->second;
    }
    if (const std::string* v = l.option("league")) s.user_league = int(number(*v, "league"));
    if (const std::string* v = l.option("country")) s.nationality = uint16_t(number(*v, "country"));
    const auto pool = career_coach_pool(vfs_);
    for (const CoachFile& c : pool.records) if (s.coach == 0 && !pool.legends.count(c.id)) s.coach = c.id;
    if (const std::string* v = l.option("manager")) s.coach = uint32_t(number(*v, "manager"));
    if (std::none_of(pool.records.begin(), pool.records.end(), [&](const CoachFile& c) { return c.id == s.coach; }))
      throw Refused("there is no manager " + std::to_string(s.coach) + "; \"managers\" lists them");
    const uint32_t seed = l.option("seed") ? uint32_t(number(*l.option("seed"), "seed")) : uint32_t(clock_());

    std::printf("Building the career of %s ...\n", found[0].second.c_str());
    std::fflush(stdout);
    const auto c = construct_world(vfs_, data_ + "/../PES2021.exe", found[0].first, seed, World{}, s);
    if (!c.ok() || !c.s0) throw Refused("the career cannot be created: " + (c.issues.empty() ? std::string("unknown reason") : c.issues.front()));
    career_.world = c.world;
    career_.rng.s = c.rng.s;
    if (const std::string* v = l.option("seed2")) career_.alt = pes::competition::XorshiftAlt::from_seed(uint32_t(number(*v, "seed2")));
    manager_ = l.option("name") ? *l.option("name") : names_->player_by_id(s.coach);
    log_.event("career", {{"club", found[0].first}, {"seed", seed}, {"seed2", l.option("seed2") ? *l.option("seed2") : "chance"}, {"manager", s.coach}, {"budget", s.budget_level},
                          {"transfers", s.transfer_frequency}, {"negotiation", s.negotiation}, {"window", s.first_window}, {"stops", s.stops}, {"club_lineup", s.club_team_lineup},
                          {"league", s.user_league}, {"country", uint32_t(s.nationality)}, {"date", date_text(world().date)}});
    opened();
  }

  void opened() {
    open_ = true;
    unsaved_ = false;
    scene_ = -1;
    unported_.clear();
    letters_.clear();
    take_mail({}, false);
    career_loaded(world(), tables_, played_options(career_));  // before any command can change what the clubs' agents know of the players
    forget_talks();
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
    slot_ = slot_arg(l, slot_);
    save_slot(files_, slot_, world(), manager_, int64_t(std::time(nullptr)));
    unsaved_ = false;
    std::printf("Saved in slot %d.\n", slot_);
    log_.event("save", {{"slot", slot_}, {"date", date_text(world().date)}, {"version", kWorldSaveVersion}});
  }

  void load(const Line& l) {
    may_lose_career(l);
    const int slot = slot_arg(l, slot_);
    const bool previous = l.words.size() > 1 && lower(l.words[1]) == "previous";
    SaveInfo info;
    WorldSave s = load_slot(files_, slot, previous ? SlotFile::Previous : SlotFile::Current, &info);
    if (open_) keep_process_state(world(), s.world);
    world() = std::move(s.world);
    if (s.rng) career_.rng.s = s.rng->s;  // a session snapshot brings its own
    if (s.alt) career_.alt = *s.alt;
    slot_ = slot;
    manager_ = info.title;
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

  void next(const Line& l) {
    const int64_t n = l.words.empty() ? 1 : number(l.words[0], "stops");
    for (int64_t i = 0; i < n && scene_ < 0; ++i) {
      step(kFar);
      new_answers(true);
    }
  }

  void go(const Line& l) {
    if (l.words.empty()) throw Refused("until when? such as: go 2021-08-31");
    const uint32_t until = date_of(l.words[0]);
    if (day_number(until) <= day_number(world().date)) throw Refused("that day is over");
    while (scene_ < 0 && step(until)) {
      if (new_answers(true) || world().deadline_hours || must_choose_club(world())) return;
    }
  }

  void answer(const Line& l) {
    if (scene_ < 0) throw Refused("no scene waits for an answer");
    const int64_t n = l.words.empty() ? 0 : number(l.words[0], "answer");
    if (n < 1 || n > 3) throw Refused("answer 1, 2 or 3");
    const int id = scene_;
    const auto lines = scene_lines(world(), tables_, id, world().scenes[size_t(id)]);
    std::vector<std::string> reply;
    for (const SceneLine& s : lines) if (s.line == int(1 + 2 * n)) reply.push_back(text(s.text));
    for (const SceneLine& s : lines)  // the first press conference goes on; whether that answer changes anything in the original is not read
      if (s.line == 1) reply.push_back("(The game asks him next: \"" + text(s.text) + "\" That question is not built.)");
    if (!close_scene(world(), tables_, int(n - 1), career_.rng)) throw Refused("this scene does not take that answer");
    for (const std::string& s : reply) std::printf("%s\n", s.c_str());
    unsaved_ = true;
    scenes();
    waits();
  }

  void status(const Line&) {
    const World& w = world();
    std::printf("%s  %s, manager of %s\n", date_text(w.date).c_str(), manager_.c_str(), names_->team(w.manager_club).c_str());
    if (w.national_job != kNoTeam) std::printf("  and of %s\n", names_->team(w.national_job).c_str());
    if (!club()) return;
    const auto own = own_competitions();
    if (!own.empty()) {
      const int place = competition_place(w, own[0], club()->handle);
      std::printf("  %s%s\n", names_->competition(own[0]).c_str(), place >= 1 && place < kNoPlace ? (", place " + std::to_string(place)).c_str() : "");
    }
    std::printf("  transfer budget %s, salaries: %s free of %s\n", money_text(w.finance.transfer).c_str(), money_text(wage_headroom(w)).c_str(), money_text(w.finance.wage).c_str());
    std::printf("  squad %zu players, transfer window %s, talks %zu\n", club()->roster.size(), window_open() ? "open" : "closed",
                w.deals.lists[0].size() + w.deals.lists[1].size() + w.deals.lists[2].size());
    const auto ahead = own_matches(false);
    if (!ahead.empty()) std::printf("  next match: %s\n", match_line(*ahead.front()).c_str());
  }

  bool window_open() {
    std::vector<std::string> issues;
    return pes::scout::DayCalendar(world(), false, issues).window_open(world().date);
  }

  void squad(const Line& l) {
    const World& w = world();
    const Team* t = l.words.empty() ? club() : w.team_of(club_arg(l.text()));
    if (!t) throw Refused("you have no club; name one");
    std::vector<uint32_t> men = t->roster;
    std::stable_sort(men.begin(), men.end(), [&](uint32_t a, uint32_t b) { return w.dev[a].f[0] < w.dev[b].f[0]; });
    std::printf("%s, %zu players\n  number  pos name                     age rating cond stamina morale       salary  contract\n", names_->team(t->handle).c_str(), men.size());
    for (const uint32_t i : men) {
      const Player& p = w.players[i];
      const int pos = w.dev[i].f[0];
      std::string notes;
      if (p.days_out) notes += "  injured " + std::to_string(p.days_out) + " days";
      if (on_loan(p)) notes += "  on loan from " + names_->team(p.loan_owner) + " until " + date_text(p.loan_end);
      if (p.f14a & 2) notes += "  transfer list";
      if (p.f14a & 4) notes += "  loan list";
      if (p.w13c >> 26 & 1) notes += "  retires";
      std::printf("  #%-6u %-3s %-24s %3d %6d %4d %7d %6d %12s  %s%s\n", i, pos >= 0 && pos < 13 ? kPositions[pos] : "?", player(i).c_str(), p.age & 0xFF,
                  offer_rating13(w, tables_, i), p.cond, p.stamina, p.morale, money_text(p.wage).c_str(), date_text(contract_date(p)).c_str(), notes.c_str());
    }
    if (l.words.empty())
      for (const ContractRef& r : w.deals.loaned_out)
        if (const Contract* c = find_contract(w.deals.station, r.id); c && c->serial == r.serial)
          std::printf("  lent: %s to %s until %s\n", player(c->player).c_str(), names_->team(c->buyer).c_str(), date_text(c->loan_date).c_str());
  }

  void show_player(const Line& l) {
    const uint32_t i = player_arg(l.text());
    const World& w = world();
    const Player& p = w.players[i];
    std::printf("  %s\n", player_line(i).c_str());
    std::printf("  value %s, salary %s, contract until %s%s\n", money_text(record_value(w, tables_.rating, i)).c_str(), money_text(p.wage).c_str(),
                date_text(contract_date(p)).c_str(), on_loan(p) ? (", on loan from " + names_->team(p.loan_owner) + " until " + date_text(p.loan_end)).c_str() : "");
    std::printf("  condition %d of 4, stamina %d, morale %d%s%s\n", p.cond, p.stamina, p.morale, p.days_out ? ", injured for " : "",
                p.days_out ? (std::to_string(p.days_out) + " days").c_str() : "");
    if (const World::TrainingEntry* e = find_training_entry(w, i); e && club() && p.team0 == club()->handle) {
      std::string points;
      if (e->kind == kFocusedTraining)
        for (int a = 0; a < 7; ++a) if (e->weights[size_t(a)]) points += ", " + text({training_area_text(a), {}}) + " " + std::to_string(e->weights[size_t(a)]);
      std::printf("  training: %s%s%s\n", text({training_kind_text(e->kind), {}}).c_str(), points.c_str(),
                  e->skill != kNoSkill ? (", learns " + field(e->skill)).c_str() : "");
    }
    std::string abilities, skills;
    for (int f = 14; f < 42; ++f) abilities += (abilities.empty() ? "" : (f - 14) % 6 ? ", " : ",\n             ") + field(f) + " " + std::to_string(w.dev[i].f[size_t(f)]);
    for (int f = 60; f < kNoSkill; ++f) if (w.dev[i].f[size_t(f)]) skills += (skills.empty() ? "" : ", ") + field(f);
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
    for (const int reg : own_competitions()) std::printf("  %-6d %s\n", reg, names_->competition(reg).c_str());
  }

  void fixtures(const Line& l) {
    const size_t n = l.words.empty() ? 10 : size_t(std::max<int64_t>(1, number(l.words[0], "matches")));
    const auto all = own_matches(false);
    for (size_t i = 0; i < all.size() && i < n; ++i) std::printf("  %s\n", match_line(*all[i]).c_str());
    if (all.empty()) std::printf("  none\n");
  }

  void results(const Line& l) {
    const size_t n = l.words.empty() ? 10 : size_t(std::max<int64_t>(1, number(l.words[0], "matches")));
    const auto all = own_matches(true);
    for (size_t i = all.size() > n ? all.size() - n : 0; i < all.size(); ++i) std::printf("  %s\n", match_line(*all[i]).c_str());
    if (all.empty()) std::printf("  none\n");
  }

  void news(const Line& l) {
    if (!l.words.empty()) {
      const int64_t n = number(l.words[0], "mail");
      if (n < 1 || n > int64_t(letters_.size())) throw Refused("there is no mail " + l.words[0]);
      const Letter& m = letters_[size_t(n - 1)];
      std::printf("%s  %s\n%s\n", m.date.c_str(), m.title.c_str(), m.body.c_str());
      return;
    }
    for (size_t i = 0; i < letters_.size() && i < 20; ++i) std::printf("  %2zu  %s  %s\n", i + 1, letters_[i].date.c_str(), letters_[i].title.c_str());
    if (letters_.empty()) std::printf("  no mail\n");
  }

  void finances(const Line&) {
    const World& w = world();
    const auto& f = w.finance;
    std::printf("  transfer budget %s\n  salary budget   %s, of it free %s\n  followers       %u\n", money_text(f.transfer).c_str(), money_text(f.wage).c_str(),
                money_text(wage_headroom(w)).c_str(), w.followers.total);
    for (const auto& e : f.entries)
      if (e.reg >= 0) std::printf("  %-32s prize %s, bonuses %s, gate %s\n", names_->competition(e.reg).c_str(), money_text(e.prize).c_str(), money_text(e.bonus).c_str(), money_text(e.gate).c_str());
    for (const auto& e : f.ledger)
      if (e.ref >> 32) std::printf("  transfer: %s %s\n", player(uint32_t(e.ref & 0xFFFF)).c_str(), money_text(e.amount).c_str());
  }

  void objectives(const Line&) {
    static constexpr const char* kStates[] = {"", "open", "reached", "missed"};
    const World& w = world();
    bool any = false;
    for (size_t id = 0; id < objective_classes().judge.size(); ++id) {
      const OwnerObjective& o = w.objectives[id];
      if (o.state < 1 || o.state > 3) continue;
      any = true;
      const char* name = objective_classes().judge[id].name;
      std::printf("  %-8s %s%s\n", kStates[o.state], name ? name : ("objective " + std::to_string(id)).c_str(), o.reg != 0xFFFF ? (", " + names_->competition(o.reg)).c_str() : "");
    }
    if (!any) std::printf("  none\n");
  }

  void offers(const Line&) {
    static constexpr const char* kTitles[] = {"Players you want to sign", "Offers for your players", "Renewals"};
    for (size_t l = 0; l < 3; ++l) {
      std::printf("%s\n", kTitles[l]);
      if (world().deals.lists[l].empty()) std::printf("  none\n");
      for (size_t s = 0; s < world().deals.lists[l].size(); ++s) show_talk(l, s);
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

  void accept(const Line& l) {
    const Talk t = talk_arg(l);
    const auto lasts = last_terms(world().deals.lists[t.list][t.slot]);
    if (lasts.empty()) throw Refused("these talks are over");
    if (!acceptable(lasts, t.list)) throw Refused(std::all_of(lasts.begin(), lasts.end(), [](const Term& x) { return x.contract->status >= 4; }) ? "that is settled already" : "the other side has not agreed; \"offers\" shows what it says");
    UserCommand c;
    c.id = t.list == 0 ? kCmdAcceptPurchase : t.list == 1 ? kCmdAcceptOffer : kCmdAcceptRenewal;
    c.contract_a = lasts[0].contract->id;
    c.contract_b = lasts.size() > 1 ? lasts[1].contract->id : kNoContract;
    c.slot = uint32_t(t.slot);
    command(c);
  }

  // The terms a person may set, by the words of "counter" and "renew".
  void contract_terms(const Line& l, std::optional<int32_t>& wage, std::optional<uint32_t>& end, std::optional<std::array<int32_t, 4>>& bonus, const Contract* now) {
    if (const std::string* v = l.option("salary")) wage = money(*v, "salary");
    if (const std::string* v = l.option("until")) end = date_of(*v);
    static constexpr const char* kKeys[] = {"appearance", "win", "goal", "cleansheet"};
    for (size_t k = 0; k < 4; ++k)
      if (const std::string* v = l.option(kKeys[k])) {
        if (!bonus) bonus = now ? now->options : std::array<int32_t, 4>{};
        (*bonus)[k] = money(*v, kKeys[k]);
      }
  }

  void counter(const Line& l) {
    const Talk t = talk_arg(l);
    ReOffer o;
    o.list = int(t.list);
    o.slot = t.slot;
    const auto lasts = last_terms(world().deals.lists[t.list][t.slot]);
    const Contract* own = nullptr;
    for (const auto& [c, round] : lasts) if (c->kind == kContractPlayer) own = c;
    contract_terms(l, o.wage, o.end, o.options, own);
    if (const std::string* v = l.option("fee")) o.fee = money(*v, "fee");
    if (const std::string* v = l.option("release")) o.offer_value = money(*v, "release");
    if (const std::string* v = l.option("exchange")) o.exchange = *v == "none" ? kNoExchange : player_arg(*v, true);
    if (const std::string* v = l.option("option")) { o.buyout = *v != "no"; if (*v != "no" && *v != "yes") o.buyout_value = money(*v, "option"); }
    if (const std::string* v = l.option("option-salary")) o.buyout_wage = money(*v, "option-salary");
    const int id = t.list == 2 ? kCmdRenewalReOffer : kCmdReOffer;
    const auto subject = slot_subject(world().deals.station, world().deals.lists[t.list][t.slot]);
    if (!subject) throw Refused("these talks are over");
    const PrecheckResult pre = offer_precheck(world(), tables_, id, *subject, world().deals.lists[t.list][t.slot]);
    if (pre.kind != PrecheckResult::Kind::Allowed) refuse(id, *subject, pre);
    const OfferReport r = run_user_reoffer(world(), tables_, o, nullptr, &career_.rng);
    if (r.result != OfferReport::Result::Done) throw Refused(reason(r.issues));
    std::printf("Your offer is on its way.\n");
    ran(id, r.issues);
  }

  void end(const Line& l) {
    const Talk t = talk_arg(l);
    const CommandReport r = end_negotiations(world(), t.list, t.slot);
    if (r.result != CommandResult::Done) throw Refused(reason(r.issues));
    unsaved_ = true;
    forget_talks();
    std::printf("The talks are over.\n");
  }

  void renew(const Line& l) {
    need_club();
    UserCommand c;
    c.id = kCmdRenewalOffer;
    c.player = player_arg(l.text(), true);
    c.player_id = world().players[c.player].id30;
    if (world().players[c.player].team0 != club()->handle) throw Refused("he does not play for you");
    std::optional<int32_t> wage;
    std::optional<uint32_t> until;
    std::optional<std::array<int32_t, 4>> bonus;
    contract_terms(l, wage, until, bonus, nullptr);
    if (until) throw Refused("the length of a renewal is the game's; you set the salary and the bonuses");
    if (bonus && !wage) throw Refused("set the salary with the bonuses: salary=...");
    if (wage) c.renewal = UserCommand::RenewalTerms{*wage, bonus.value_or(std::array<int32_t, 4>{})};
    command(c);
  }

  void refuse_talks(const Line& l) {
    const Talk t = talk_arg(l);
    if (t.list != 2) throw Refused("\"refuse\" is for renewals (r1); \"end\" closes other talks");
    const CommandReport r = refuse_renewal(world(), t.slot);
    if (r.result != CommandResult::Done) throw Refused(reason(r.issues));
    unsaved_ = true;
    forget_talks();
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
      for (int k = 0; k <= 21; ++k) if (training_kind_allowed(world(), i, k, tables_.training)) std::printf("  %2d  %s\n", k, text({training_kind_text(k), {}}).c_str());
      std::printf("  or five points: train %u shooting=3 passing=2\n", i);
      return;
    }
    if (focus ? !set_focused_training(world(), i, points) : !set_training_kind(world(), i, *kind, tables_.training))
      throw Refused(focus ? "there are five points to give" : "his positions do not allow that style; \"train " + std::to_string(i) + "\" lists what he can train");
    unsaved_ = true;
    std::printf("Done.\n");
  }

  static constexpr const char* kGroups[] = {"weakest", "any", "forwards", "midfielders", "defenders", "goalkeepers"};
  static constexpr const char* kModes[] = {"", "rating", "developing", "utility", "skills", "none"};
  static constexpr const char* kRegions[] = {"all", "england", "france", "italy", "netherlands", "spain", "portugal", "russia", "denmark", "switzerland", "scotland", "turkey", "belgium",
                                           "europe", "brazil", "argentina", "chile", "colombia", "southamerica", "", "centralamerica", "china", "thailand", "asia", "africa"};

  void scouts(const Line&) {
    if (!world().scout) throw Refused("this career has no scouts");
    for (size_t k = 0; k < 3; ++k) {
      const pes::scout::ScoutRecord& r = world().scout->records[k];
      const uint32_t area = r.flags & 0xFF;
      std::printf("  scout %zu %s  group=%s position=%s area=%s by=%s budget=%s\n", k + 1, uint8_t(r.w1c) ? "on " : "off", r.kind < 6 ? kGroups[r.kind] : "?",
                  r.position < 13 ? kPositions[r.position] : "any", area < std::size(kRegions) ? kRegions[area] : "?", r.mode < 6 ? kModes[r.mode] : "?",
                  r.flags & 0x300 ? "keep" : "ignore");
      for (const auto& e : r.slots) if (pes::scout::ref_valid(e.ref)) std::printf("     found %s  %s\n", date_text(e.date).c_str(), player_line(uint32_t(e.ref & 0xFFFF)).c_str());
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
    const auto choice = [&](const std::string& v, const auto& names, const char* what) {
      const auto it = std::find_if(std::begin(names), std::end(names), [&](const char* name) { return *name && v == name; });
      if (it != std::end(names)) return uint32_t(it - std::begin(names));
      std::string all;
      for (const char* name : names) if (*name) all += (all.empty() ? "" : ", ") + std::string(name);
      throw Refused(std::string(what) + ": " + all);
    };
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
    if (!chosen) {
      for (int f = 60; f < kNoSkill; ++f) if (!world().dev[i].f[size_t(f)]) std::printf("  %3d  %s\n", f, field(f).c_str());
      return;
    }
    if (!set_skill_training(world(), i, number_of ? int(number(what, "skill")) : kNoSkill)) throw Refused("no such skill, or he has it already");
    unsaved_ = true;
    std::printf("Done.\n");
  }

  void jobs(const Line&) {
    const ManagerOffers& o = world().manager_offers;
    for (const auto* list : {&o.clubs, &o.nations})
      for (const PostOffer& p : *list)
        std::printf("  %-6u %-26s until %s%s\n", p.team >> 14, names_->team(p.team).c_str(), date_text(p.answer_by).c_str(),
                    p.team == o.chosen_club || p.team == o.chosen_nation ? "  chosen" : "");
    if (o.clubs.empty() && o.nations.empty()) std::printf("  no offers\n");
    if (o.request) std::printf("  you asked %s; the answer comes on %s\n", names_->team(o.request->club).c_str(), date_text(o.request->answer_on).c_str());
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
    chance(uint32_t(number(l.words[0], "chance")));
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

  FileStorage files_;
  std::string data_;
  pes::vfs::Vfs vfs_;
  MlTables tables_;
  std::optional<CareerNames> names_;
  Career career_;
  std::string manager_;
  bool open_ = false, unsaved_ = false, done_ = false;
  int slot_ = 1, scene_ = -1, failed_checks_ = 0;
  std::map<std::pair<uint16_t, uint32_t>, uint8_t> seen_;  // contracts of the talks and their status at the last look
  std::vector<Letter> letters_;                               // the newest first
  std::set<std::pair<size_t, uint32_t>> talks_;               // the talks open then, by list and player
  std::set<std::string> unported_;                         // parts of the original met and not built
  std::mt19937 clock_;
  uint32_t chance_ = 0;
  SessionLog log_;
  std::set<std::string> logged_unported_;
};

const std::vector<Program::Command>& Program::commands() {
  using P = Program;
  static const std::vector<Command> all = {
      {"help", "help [command]", "the commands", &P::help, false},
      {"clubs", "clubs <part of a name>", "clubs to manage, with their numbers", &P::clubs, false, false, Names::Clubs},
      {"managers", "managers", "managers to play as", &P::managers, false},
      {"new", "new <club> [setting=value ...]", "begin a career; settings: docs/career-program.md", &P::begin, false, false, Names::Clubs, "manager= name= budget= transfers= negotiation= window= stops= lineup= league= country= seed= seed2= sure=yes"},
      {"save", "save [slot]", "keep the career", &P::save},
      {"load", "load [slot] [previous]", "carry on a kept career, or the save before it", &P::load, false, false, Names::None, "previous sure=yes"},
      {"saves", "saves", "the kept careers", &P::saves, false},
      {"delete", "delete <slot> sure=yes", "remove a slot", &P::erase, false, false, Names::None, "sure=yes"},
      {"quit", "quit [sure=yes]", "end the program", &P::quit, false, false, Names::None, "sure=yes"},
      {"next", "next [n]", "go on to the next stop, or n stops", &P::next},
      {"go", "go <date>", "go on to a date; stops when something needs you", &P::go},
      {"answer", "answer <1|2|3>", "answer the scene that waits", &P::answer, true, true},
      {"status", "status", "date, club, money, next match", &P::status, true, true},
      {"squad", "squad [club]", "the players", &P::squad, true, true, Names::Teams},
      {"player", "player <player>", "one player", &P::show_player, true, true, Names::Everyone},
      {"find", "find <part of a name>", "players of every club", &P::find, true, true, Names::Everyone},
      {"table", "table [competition]", "a league's table", &P::table, true, true, Names::Competitions},
      {"competitions", "competitions", "your club's competitions", &P::competitions, true, true},
      {"fixtures", "fixtures [n]", "your next matches", &P::fixtures, true, true},
      {"results", "results [n]", "your last matches", &P::results, true, true},
      {"news", "news [number]", "your mail, or one mail", &P::news, true, true},
      {"finances", "finances", "budgets and income", &P::finances, true, true},
      {"objectives", "objectives", "what the owner wants", &P::objectives, true, true},
      {"offers", "offers", "all talks about players", &P::offers, true, true},
      {"buy", "buy <player> [exchange=<player>]", "offer for a player", &P::buy, true, false, Names::Others, "exchange="},
      {"loan", "loan <player> [term=short] [option=yes|<fee>]", "ask for a player on loan", &P::loan, true, false, Names::Others, "term=short option=yes"},
      {"exercise", "exercise <player>", "buy a player you have on loan by his option", &P::exercise, true, false, Names::Own},
      {"accept", "accept <talks>", "agree: a purchase, an offer for your player, a renewal", &P::accept, true, false, Names::Talks},
      {"counter", "counter <talks> [fee=] [salary=] [until=] ...", "a new offer in open talks", &P::counter, true, false, Names::Talks, "fee= salary= until= release= appearance= win= goal= cleansheet= exchange= option= option-salary="},
      {"end", "end <talks>", "break off talks", &P::end, true, false, Names::Talks},
      {"renew", "renew <player> [salary=] [bonuses]", "offer your player a new contract", &P::renew, true, false, Names::Own, "salary= appearance= win= goal= cleansheet="},
      {"refuse", "refuse <talks>", "do not renew a contract", &P::refuse_talks, true, false, Names::Talks},
      {"list", "list <player> transfer|loan|above|refuse|off", "how you take offers for a player", &P::list, true, false, Names::Own, "transfer loan above refuse off"},
      {"train", "train <player> [<style number>, or areas=points]", "how a player trains; without a choice: what he can", &P::train, true, false, Names::Own, "shooting= passing= dribbling= defence= speed= strength= goalkeeping="},
      {"skill", "skill <player> [<number>|off]", "the skill a player learns; without a number: what he can", &P::skill, true, false, Names::Own, "off"},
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
