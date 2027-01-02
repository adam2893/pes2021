// A career played with direct calls of the career code by a made-up manager who uses every command, and written down as the commands a person would type
// (typed_commands.h). The host program then reads that file: at every stop its career must be the same, byte for byte (S2 package B, acceptance 1).
//   typed_career_test <commands file> [<last day, such as 2022-01-02>]      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "audit_script.h"
#include "match/stand_in.h"
#include "ml/career.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/going_on.h"
#include "ml/manager_offers.h"
#include "ml/manager_posts.h"
#include "ml/scenes.h"
#include "ml/training_view.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_training.h"
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"
#include "scout/scout_day.h"
#include "talk_numbers.h"
#include "typed_commands.h"
#include "vfs/vfs.h"

using namespace pes::ml;

namespace {

constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;
constexpr uint32_t kClub = 101, kSeed = 0x049DA7B3u, kSecondSeed = 0x2F3D2, kManager = 136021;
constexpr int kBudget = 2;

struct Manager {
  Career c;
  MlTables t;
  TypedCommands typed;
  std::map<std::string, std::pair<int, int>> count{};  // command word -> carried out, refused
  uint32_t month = 0;
  int months = 0;
  bool day_over = false;  // a command took the deadline day's last hour

  const Team& club() { return *c.world.user_team(); }

  void note(const std::string& text, bool done) {
    auto& n = count[text.substr(0, text.find(' '))];
    ++(done ? n.first : n.second);
    look();
  }

  // A command of the dispatcher as the program runs it: pre-check, command, the deadline day's hours.
  bool command(const std::string& text, const UserCommand& u) {
    typed.type(c.world, text);
    const ValidatedCommand v = run_validated_command(c.world, t, u, nullptr, &c.rng);
    const bool done = v.kind == ValidatedCommand::Kind::Validated && v.report.result == CommandResult::Done;
    note(text, done);
    if (done && settles(u.id)) take_budget_change(c.world);   // the program tells it
    if (done) ran(u.id);
    return done;
  }

  void ran(int id) {
    const auto left = career_command_ran(c, t, id);
    if (left) look();   // the hours it took can bring an offer
    if (left && *left == 0) {
      career_next(c, t, kFar);
      look();
      typed.day_ended(c.world);
      day_over = true;
    }
  }

  bool counter(const std::string& text, const ReOffer& o) {
    typed.type(c.world, text);
    const int id = o.list == 2 ? kCmdRenewalReOffer : kCmdReOffer;
    const bool done = reoffer_precheck(c.world, t, o).kind == PrecheckResult::Kind::Allowed &&
                      run_user_reoffer(c.world, t, o, nullptr, &c.rng).result == OfferReport::Result::Done;
    note(text, done);
    if (done) ran(id);
    return done;
  }

  void scenes() {
    for (int id; (id = career_scene(c, t)) >= 0;) {
      std::optional<int> answer;
      if (scene_asks(t.scenes, id)) {
        answer = id % 3;
        typed.type(c.world, "answer " + std::to_string(*answer + 1));
        note("answer", true);
      }
      std::optional<int> second;
      if (scene_asks_again(id)) {
        second = 2;
        typed.type(c.world, "answer 3");
        note("answer", true);
      }
      close_scene(c.world, t, answer, c.rng, second);
    }
  }

  // The program looks at the talks after every command and stop, so this must too: a number depends on what was open at each look.
  void look() {
    open_talks.clear();
    for (const auto kind : {view::TalkKind::Purchase, view::TalkKind::Sale, view::TalkKind::Renewal})
      for (auto& x : view::talks(c.world, kind)) if (x.player && x.state != view::TalkState::Over) open_talks.push_back(std::move(x));
    numbers.update(open_talks);
  }
  std::string slot_name(size_t list, size_t slot) const {
    for (size_t i = 0; i < open_talks.size(); ++i)
      if (size_t(open_talks[i].kind) == list && open_talks[i].slot == slot) return std::string(1, "bsr"[list]) + std::to_string(numbers.of(i));
    return "no talks";
  }
  std::vector<view::TalkView> open_talks{};
  pes::platform::TalkNumbers numbers{};

  // The audits' scripted buyer and seller, one action at a time because each can move the others.
  void trade(ia2::ScriptState& st) {
    for (int n = 0; n < 8 && !day_over; ++n) {
      World& w = c.world;
      const auto plan = ia2::plan(w, t, ia2::Scenario::Mixed, st);
      if (plan.empty()) return;
      const ia2::Action a = plan.front();
      bool done = false;
      if (a.kind == ia2::Action::Kind::Reoffer) {
        ReOffer o;
        o.list = a.list;
        o.slot = a.slot;
        o.fee = a.fee;
        done = counter("counter " + slot_name(size_t(a.list), a.slot) + (a.fee ? " fee=" + std::to_string(int64_t(*a.fee) * 100) : ""), o);
      } else {
        UserCommand u;
        u.contract_a = a.contract_a;
        u.contract_b = a.contract_b;
        u.slot = uint32_t(a.slot);
        if (a.kind == ia2::Action::Kind::Offer) {
          st.last_offer_week = day_number(w.date) / 7;
          if (a.cmd != kCmdOfferTransfer) ++st.loan_offers;
          u.id = a.cmd;
          u.player = a.player;
          u.player_id = w.players[a.player].id30;
          u.buyer = w.manager_club;
          u.seller = a.seller;
          u.buyout = a.buyout;
          done = command((a.cmd == kCmdOfferTransfer ? "buy " : "loan ") + std::to_string(a.player) + (a.cmd == kCmdOfferShortLoan ? " term=short" : "") +
                             (a.buyout ? " option=yes" : ""), u);
        } else if (a.kind == ia2::Action::Kind::ExerciseBuyOut) {
          u.id = kCmdExerciseBuyOut;
          done = command("exercise " + std::to_string(find_contract(w.deals.station, a.contract_a)->player), u);
        } else {
          const bool buys = a.kind == ia2::Action::Kind::AcceptPurchase;
          u.id = buys ? kCmdAcceptPurchase : kCmdAcceptOffer;
          done = command("accept " + slot_name(buys ? 0 : 1, a.slot), u);
        }
      }
      if (!done) st.failed.insert({int(a.kind), a.key});
      if (!done && a.key.first == kNoContract && a.kind != ia2::Action::Kind::Offer) return;  // the same plan would come again
    }
  }

  // Renewals: he accepts what is agreed; a counter-offer he answers with more money, breaks off or refuses, in turn.
  void renewals() {
    World& w = c.world;
    for (size_t s = 0; s < w.deals.lists[2].size() && !day_over; ++s) {
      const TrackerSlot& slot = w.deals.lists[2][s];
      if (slot.negotiations.empty() || slot.negotiations[0].rounds.empty()) continue;
      const Round& last = slot.negotiations[0].rounds.back();
      const Contract* k = find_contract(w.deals.station, last.contract);
      if (!k) continue;
      if (k->status == 3) {
        UserCommand u;
        u.id = kCmdAcceptRenewal;
        u.contract_a = k->id;
        u.slot = uint32_t(s);
        command("accept " + slot_name(2, s), u);
        return;
      }
      if (k->status != 1 || last.kind == 1) continue;
      const int turn = months % 3;
      if (turn == 0) {
        ReOffer o;
        o.list = 2;
        o.slot = s;
        o.wage = k->wage + k->wage / 10;
        o.options = k->options;
        (*o.options)[kOptionGoal] = 50;
        counter("counter " + slot_name(2, s) + " salary=" + std::to_string(int64_t(*o.wage) * 100) + " goal=5000", o);
      } else {
        const std::string text = (turn == 1 ? "refuse " : "end ") + slot_name(2, s);
        typed.type(w, text);
        note(text, (turn == 1 ? refuse_renewal(w, s) : end_negotiations(w, 2, s)).result == CommandResult::Done);
      }
      return;
    }
  }

  // Once a month: a contract, the list window, a skill, an exchange, a wish for another club.
  void monthly() {
    World& w = c.world;
    if ((w.date >> 16 & 0xFF) == month) return;
    month = w.date >> 16 & 0xFF;
    ++months;
    std::vector<uint32_t> men = club().roster;
    std::stable_sort(men.begin(), men.end(), [&](uint32_t a, uint32_t b) { return day_number(contract_date(w.players[a])) < day_number(contract_date(w.players[b])); });
    for (size_t k = 0; k < 3 && k < men.size() && !day_over; ++k) {
      UserCommand u;
      u.id = kCmdRenewalOffer;
      u.player = men[k];
      u.player_id = w.players[u.player].id30;
      std::string text = "renew " + std::to_string(u.player);
      if (k == 1) {
        u.wage = w.players[u.player].wage * 2;
        u.options = {{10, 20, 0, 0}};
        text += " salary=" + std::to_string(int64_t(*u.wage) * 100) + " appearance=1000 win=2000";
      }
      command(text, u);
    }
    if (day_over) return;
    const uint32_t listed = men[size_t(months) % men.size()];
    static constexpr const char* kLists[] = {"transfer", "loan above", "refuse", "off"};
    PlayerListing b;
    b.transfer = months % 4 == 0;
    b.loan = b.above_value = months % 4 == 1;
    b.refuse_all = months % 4 == 2;
    std::string text = "list " + std::to_string(listed) + " " + kLists[months % 4];
    typed.type(w, text);
    note(text, set_player_listing(w, listed, b).result == CommandResult::Done);
    // The first skill from the month's on that somebody of the club can learn, and he who can.
    const auto& skills = t.development.dev.skill_ids;
    uint32_t pupil = listed;
    int learnt = kNoSkill;
    for (size_t i = 0; i < skills.size() && learnt == kNoSkill && months % 5 != 4; ++i)
      if (const auto able = view::skill_candidates(w, t.development, (size_t(months) + i) % skills.size()); !able.empty()) pupil = able.front(), learnt = skills[(size_t(months) + i) % skills.size()];
    text = "skill " + std::to_string(pupil) + " " + (learnt == kNoSkill ? "off" : std::to_string(learnt));
    typed.type(w, text);
    note(text, set_skill_training(w, pupil, learnt));
    int kind = months % 22;
    while (!training_kind_allowed(w, listed, kind, t.development.training)) kind = (kind + 1) % 22;
    text = "train " + std::to_string(listed) + " " + std::to_string(kind);
    typed.type(w, text);
    note(text, set_training_kind(w, listed, kind, t.development.training));
    text = "train " + std::to_string(men.front()) + " shooting=2 speed=" + std::to_string(months % 5);
    typed.type(w, text);
    note(text, set_focused_training(w, men.front(), {2, 0, 0, 0, months % 5, 0, 0}));
    pes::scout::ScoutOrder o{months % 4 != 3, uint32_t(2 + months % 3), 13, uint32_t(1 + months % 12), uint32_t(1 + months % 5), months % 2 == 0};
    static constexpr const char* kGroups[] = {"forwards", "midfielders", "defenders"};
    static constexpr const char* kAreas[] = {"england", "france", "italy", "netherlands", "spain", "portugal", "russia", "denmark", "switzerland", "scotland", "turkey", "belgium"};
    static constexpr const char* kModes[] = {"rating", "developing", "utility", "skills", "none"};
    text = "scout " + std::to_string(1 + months % 3) + (o.active ? " on" : " off") + " group=" + kGroups[months % 3] + " area=" + kAreas[months % 12] + " by=" + kModes[months % 5] +
           " budget=" + (o.within_budget ? "keep" : "ignore");
    typed.type(w, text);
    note(text, pes::scout::set_scout_order(w, size_t(months % 3), o));
    for (const Team& other : w.teams) {
      if (other.user || other.non_club || other.kind == 0 || other.roster.size() < 20) continue;
      if (int(other.handle >> 14) % 7 != months % 7) continue;
      text = "ask " + std::to_string(other.handle >> 14);
      typed.type(w, text);
      note(text, request_club(w, other.handle));
      UserCommand u;
      u.id = kCmdOfferTransfer;
      u.player = other.roster[size_t(months) % other.roster.size()];
      u.player_id = w.players[u.player].id30;
      u.buyer = w.manager_club;
      u.seller = w.players[u.player].team0;
      u.exchange = men.back();
      command("buy " + std::to_string(u.player) + " exchange=" + std::to_string(*u.exchange), u);
      break;
    }
  }

  void posts() {
    World& w = c.world;
    const auto& o = w.manager_offers;
    const uint32_t team = !o.nations.empty() ? o.nations.front().team : must_choose_club(w) && !o.clubs.empty() ? o.clubs.front().team : 0xFFFFFFFFu;
    if (team == 0xFFFFFFFFu || team == o.chosen_nation || team == o.chosen_club) return;
    typed.type(w, "take " + std::to_string(team >> 14));
    note("take", choose_offer(w, team));
  }
};

}  // namespace

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc < 2) { std::fprintf(stderr, "usage: typed_career_test <commands file> [<last day>]\n"); return 1; }
  int y = 2022, m = 1, d = 2;
  if (argc > 2 && std::sscanf(argv[2], "%d-%d-%d", &y, &m, &d) != 3) return 1;
  const int64_t last = day_number(make_date(y, m, d));

  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  Manager one{{}, pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe"), TypedCommands(argv[1], kClub, kSeed, kSecondSeed, kManager, kBudget)};
  one.t.competitions.derbies = pes::platform::read_derbies(data);
  one.t.competitions.grounds = pes::platform::read_grounds(data);
  pes::platform::read_scout_countries(vfs, one.t.transfers.scout);
  pes::platform::CareerSettings s;
  s.coach = kManager;
  s.budget_level = kBudget;
  const auto built = pes::platform::construct_world(vfs, std::string(data) + "/../PES2021.exe", kClub, kSeed, World{}, s);
  if (!built.ok() || !built.s0) { std::printf("the career was not created\n"); return 1; }
  one.c.world = built.world;
  one.c.rng.s = built.rng.s;
  one.c.alt = pes::competition::XorshiftAlt::from_seed(kSecondSeed);
  one.c.play_match = [&](const pes::match::Setup& x) { return pes::match::stand_in_match(x, one.t.development.rating); };  // as the program has it
  career_loaded(one.c.world, one.t, played_options(one.c));

  ia2::ScriptState st;
  int stops = 0;
  while (day_number(one.c.world.date) < last) {
    one.scenes();
    one.day_over = false;
    if (one.c.world.user_team() && !one.c.world.job.dismissed) {
      one.renewals();
      if (!one.day_over) one.trade(st);
      if (!one.day_over) one.monthly();
    }
    if (one.day_over) continue;  // already at the next stop
    one.posts();
    one.typed.check(one.c.world, one.c.rng, one.c.alt);
    ++stops;
    if (before_going_on(one.c.world, one.t, GoingOn::hour)) {   // only sales that nobody can refuse; the command answers the other questions itself
      one.note("forced", accept_forced_sales(one.c.world, one.t, one.c.rng));
      one.typed.accepts_sales();
    }
    if (career_next(one.c, one.t, kFar).steps == 0) { std::printf("the career stands still\n"); return 1; }
    one.look();
    if (!stops_for_manager(one.c.world, one.c.world.date)) { std::printf("the career stops on %08x, a day that is not his\n", one.c.world.date); return 1; }
  }
  std::printf("typed career: %d stops to %02u.%02u.%u\n", stops, one.c.world.date >> 24, one.c.world.date >> 16 & 0xFF, one.c.world.date & 0xFFFF);
  for (const auto& [word, n] : one.count) std::printf("  %-10s %4d done %4d refused\n", word.c_str(), n.first, n.second);
  return 0;
}
