// The mails of a day against the mailboxes of captured careers (EditData +0x181ED6C: 128 records of 80 bytes, behind them 16 month lists of 16 entries of 32
// bytes). A capture is used when its box holds a mail of the very day it was taken on; what send_mails sends for that day is compared with it, both ways,
// with every field and every line of the month's list. Without captures: the order of the box, the ring's limit, a first signing.
// Arguments: captures to compare instead of the fixed ones. Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/mailbox.h"
#include "ml/messages.h"
#include "ml/user_training.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
using namespace pes::ml;
int fails = 0;
void check(bool ok, const std::string& what) { if (!ok) { ++fails; std::printf("FAIL %s\n", what.c_str()); } }

// Chosen so that every mail found on the day of one of the 508 captures is among them, with some more months. Left out: probe66e/out/edit66e_3.bin, taken after
// the day's match, so that its month cannot be listed again.
constexpr const char* kCaptures[] = {
    "probe47/edit47_12.bin",
    "probe52/run1_edit52_menu.bin",
    "probe51/edit51_2.bin",
    "probe40/edit40_17.bin",
    "probe115/out/edit115_t2n2w1s31_20200821.bin",
    "probe40/edit40_15.bin",
    "probe40/edit40_7.bin",
    "probe42/edit42_8.bin",
    "probe114/out/edit114_20230307.bin",
    "probe114/out/edit114_20240201.bin",
    "probe45/edit45_13.bin",
    "probe47/edit47_9.bin",
    "probe45/edit45_10.bin",
    "probe40/edit40_16.bin",
    "probe42/edit42_33.bin",
    "probe43/edit43_3.bin",
    "probe71/out/edit71_181.bin",
    "probe48/edit48_6.bin",
    "probe52/run2_edit52_menu.bin",
    "probe56/editdata.bin",
    "probe40/edit40_7.bin",  // the day of the World Selection's names
    "probe40/edit40_15.bin",  // the first stops after the day of a continental cup's teams
    "s1e/cap/r3_20230626.bin",
    "s1e/cap/r1_20230315.bin",  // days on which a national coach is asked for his players
    "s1e/cap/r1_20230525.bin",
    "s1e/cap/r1_20230622.bin",
    "s1e/cap/r3_20220820.bin",
    "s1e/cap/r3_20220921.bin",
    "s1e/cap/r3_20221029.bin",
    "s1e/cap/r3_20230315.bin",
};

// Two captures of a career: one of a month, and the first stop of the next, with the month's report about the training.
const std::pair<const char*, const char*> kMonths[] = {
    {"s1e/cap/r1_20220829.bin", "s1e/cap/r1_20220902.bin"}, {"s1e/cap/r1_20230328.bin", "s1e/cap/r1_20230402.bin"}, {"s1e/cap/r1_20221231.bin", "s1e/cap/r1_20230101.bin"},
    {"s1e/cap/r1_20230526.bin", "s1e/cap/r1_20230606.bin"}, {"s1e/cap/r1_20230425.bin", "s1e/cap/r1_20230502.bin"},
    {"s1e/cap/r3_20220829.bin", "s1e/cap/r3_20220902.bin"}, {"s1e/cap/r3_20220929.bin", "s1e/cap/r3_20221003.bin"}, {"s1e/cap/r3_20221029.bin", "s1e/cap/r3_20221103.bin"},
    {"s1e/cap/r3_20221128.bin", "s1e/cap/r3_20221202.bin"}, {"s1e/cap/r3_20230228.bin", "s1e/cap/r3_20230307.bin"},
    {"s1e/cap/r3_20230328.bin", "s1e/cap/r3_20230402.bin"}, {"s1e/cap/r3_20230428.bin", "s1e/cap/r3_20230502.bin"},
    {"s1e/cap/r3_20230530.bin", "s1e/cap/r3_20230606.bin"}, {"s1e/cap/r3_20230630.bin", "s1e/cap/r3_20230701.bin"},
    {"s1e/cap/r3_20230726.bin", "s1e/cap/r3_20230804.bin"}, {"s1e/cap/r3_20230131.bin", "s1e/cap/r3_20230201.bin"},
};

std::vector<MailboxItem> captured(const std::vector<uint8_t>& e) {
  constexpr size_t kBox = 0x181ED6C, kMail = 80, kLists = kBox + kMail * kMailboxSize, kEntry = 32, kListCount = 16;
  std::vector<MailboxItem> out;
  if (e.size() < kLists + kEntry * kMonthEntries * kListCount) return out;
  const auto u16 = [&](size_t o) { return uint16_t(e[o] | e[o + 1] << 8); };
  const auto u32 = [&](size_t o) { return uint32_t(u16(o)) | uint32_t(u16(o + 2)) << 16; };
  const auto ref = [&](size_t o) { return uint64_t(u32(o)) | uint64_t(u32(o + 4)) << 32; };
  for (size_t o = kBox; o < kLists; o += kMail) {
    if (e[o] >= 100) continue;
    MailboxItem i;
    Mail& m = i.mail;
    m.mail = e[o]; m.variant = e[o + 1]; m.team = u32(o + 24); m.players = {ref(o + 36), ref(o + 44), ref(o + 52)};
    m.number = int32_t(u32(o + 60)); m.money = int32_t(u32(o + 64)); m.code = e[o + 68]; m.reg = u16(o + 70); m.date = u32(o + 72);
    if (const uint32_t coach = u32(o + 32); coach != 0xFFFFFFFFu && coach != kManagerCoachId) m.coach = coach;
    i.sent = u32(o + 4); i.unread = e[o + 16] & 1; i.hours = e[o + 20];
    if (u32(o + 8) == 1)
      for (size_t k = 0; k < kMonthEntries; ++k) {
        const size_t p = kLists + kEntry * (kMonthEntries * (e[o + 12] % kListCount) + k);
        if (u32(p) == 0 || u32(p) == 15) continue;  // empty, or a birthday the text leaves out
        i.month.push_back({uint8_t(u32(p)), u32(p + 4), uint16_t(u32(p + 8)), u16(p + 12), uint16_t(u32(p + 16)), uint8_t(u32(p + 20)), u32(p + 24), u32(p + 28)});
      }
    constexpr size_t kReports = 18432, kRow = 24;
    if (u32(o + 8) == 2)
      for (size_t k = 0; k < kReportRows; ++k)
        if (const size_t p = kBox + kReports + kRow * (kReportRows * (e[o + 12] % kListCount) + k); u32(p) != 0)
          i.report.push_back({uint8_t(u32(p)), ref(p + 4), u32(p + 20) == 108 ? 0 : int32_t(u32(p + 20)), int32_t(u32(p + 12)), int32_t(u32(p + 16))});
    out.push_back(std::move(i));
  }
  return out;
}

// Not sent by the port (ml/mailbox.h).
bool open_mail(int n) { return n == 15 || n == 21 || n == 27 || n == 83 || (n >= 86 && n <= 89) || n == 91; }

std::string words(const MailboxItem& i) {
  std::string s = "mail " + std::to_string(i.mail.mail) + "/" + std::to_string(i.mail.variant) + " team " + std::to_string(i.mail.team) + " number " + std::to_string(i.mail.number) +
                  " reg " + std::to_string(i.mail.reg) + " date " + std::to_string(i.mail.date);
  for (const MonthEntry& e : i.month)
    s += "\n    " + std::to_string(e.kind) + " " + std::to_string(date_month(e.date)) + "/" + std::to_string(date_day(e.date)) + " match " + std::to_string(e.match) + " reg " +
         std::to_string(e.reg) + " round " + std::to_string(e.round) + "/" + std::to_string(e.leg) + " team " + std::to_string(e.opponent) + " event " + std::to_string(e.event);
  return s;
}

void unit() {
  World w;
  const auto put = [&](int day, uint8_t hours, int number) { MailboxItem i; i.sent = make_date(2021, 8, day); i.hours = hours; i.mail.mail = number; w.mailbox.push_back(i); };
  put(1, 0, 1); put(1, 0, 2); put(31, 12, 3); put(31, 10, 4); put(31, 10, 5); put(2, 0, 6);
  std::vector<int> order;
  for (const size_t i : mailbox_order(w)) order.push_back(w.mailbox[i].mail.mail);
  check(order == std::vector<int>({4, 5, 3, 6, 1, 2}), "the newest day first, on a deadline day the fewest hours left, else as they were sent");

  // The box keeps the last 128. A stop without anything new sends nothing; mail 5 goes out with the first signing only.
  w.mailbox.assign(kMailboxSize, {});
  w.date = make_date(2021, 8, 3);
  MlTables t;
  check(send_mails(w, t, {}, w.date) == 0 && w.mailbox.size() == kMailboxSize, "nothing new, no mail");
  World::Message m;
  m.id = msg::kNewSigning; m.a = uint64_t(7) << 32 | 7; m.date = w.date;
  w.messages = {m};
  check(send_mails(w, t, {}, w.date) == 2 && w.mailbox.size() == kMailboxSize && w.mailbox[kMailboxSize - 2].mail.mail == 5 && w.mailbox.back().mail.mail == 35, "a first signing");
  check(send_mails(w, t, {m}, w.date) == 0, "a message is told once");
  w.messages[0].a = uint64_t(8) << 32 | 8;
  check(send_mails(w, t, {}, w.date) == 1 && w.mailbox.back().mail.mail == 35, "a second signing");
}

void captures(const std::string& priv, const MlTables& t, std::vector<std::string> files) {
  std::map<int, std::array<int, 3>> tally;  // by mail: equal, only in the capture, only here
  int days = 0, unjudged = 0;
  for (const std::string& file : files) {
    std::ifstream f(priv + "/" + file, std::ios::binary);
    const std::vector<uint8_t> edit{std::istreambuf_iterator<char>(f), {}};
    if (edit.empty()) { check(false, "no capture " + file); continue; }
    World w = pes::platform::load_ml_world(edit);
    std::vector<MailboxItem> today = captured(edit);
    std::erase_if(today, [&](const MailboxItem& i) { return i.sent != w.date || open_mail(i.mail.mail); });
    if (today.empty()) continue;
    ++days;
    const auto has = [&](int n) { return std::any_of(today.begin(), today.end(), [&](const MailboxItem& i) { return i.mail.mail == n; }); };
    w.mailbox.clear();
    w.signing_explained = !has(5);
    const uint32_t before = has(1) ? kDateInvalid : has(93) ? date_from_day_number(day_number(make_date(date_year(w.date), date_month(w.date), 1)) - 1) : has(10) ? date_from_day_number(day_number(w.date) - 2) : w.date;
    // A mail whose message the career has already let go cannot be judged: only the box still knows of it.
    const auto told = [&](int n) {
      constexpr int kStates[] = {0, 1, 2, 3, 4, 10, 13, 14, 16, 22, 23, 24, 30, 42, 92, 93};
      if (std::find(std::begin(kStates), std::end(kStates), n) != std::end(kStates)) return true;
      return std::any_of(w.messages.begin(), w.messages.end(), [&](const World::Message& m) {
        if (m.id == 0xFF || (m.date != w.date && m.id != msg::kClubOffer)) return false;
        if (n == 28 || n == 29) return m.id == msg::kClubOffer;
        const auto mail = mail_of(w, t.competitions, m);
        return mail && mail->mail == n;
      });
    };
    std::erase_if(today, [&](const MailboxItem& i) { const bool gone = !told(i.mail.mail); unjudged += gone; return gone; });
    send_mails(w, t, {}, before);
    std::erase_if(w.mailbox, [&](const MailboxItem& i) { return i.sent != w.date || open_mail(i.mail.mail); });
    for (MailboxItem& i : today) {
      if (i.mail.mail == 93) i.mail.date = date_from_day_number(day_number(make_date(date_year(w.date), date_month(w.date), 1)) - 1);  // its month counts
      const auto it = std::find_if(w.mailbox.begin(), w.mailbox.end(), [&](const MailboxItem& x) { return x.mail == i.mail && x.month == i.month; });
      ++tally[i.mail.mail][it == w.mailbox.end()];
      if (it == w.mailbox.end()) std::printf("  %s: captured %s\n", file.c_str(), words(i).c_str());
      else w.mailbox.erase(it);
    }
    for (const MailboxItem& i : w.mailbox) { ++tally[i.mail.mail][2]; std::printf("  %s: here only %s\n", file.c_str(), words(i).c_str()); }
  }
  std::printf("captured days %d, mails without their message %d; mail: equal / captured only / here only:", days, unjudged);
  for (const auto& [n, c] : tally) { std::printf("  %d: %d/%d/%d", n, c[0], c[1], c[2]); fails += c[1] + c[2] != 0; }
  std::printf("\n");
}
// The month's report: the ratings of a month ago come from the earlier capture, the players from the later one. Whoever's abilities moved between the turn and
// the stop, or came to the squad meanwhile, is not judged.
void reports(const std::string& priv, const MlTables& t) {
  int equal = 0, other = 0, moved = 0;
  for (const auto& [before, after] : kMonths) {
    const auto read = [&](const char* file) {
      std::ifstream f(priv + "/" + file, std::ios::binary);
      return std::vector<uint8_t>{std::istreambuf_iterator<char>(f), {}};
    };
    const std::vector<uint8_t> edit = read(after);
    const World past = pes::platform::load_ml_world(read(before));
    World w = pes::platform::load_ml_world(edit);
    const uint32_t today = w.date;
    std::map<uint64_t, int> turned;
    for (World::TrainingEntry& e : w.training) {
      const World::TrainingEntry* was = find_training_entry(past, uint32_t(e.ref & 0xFFFF));
      turned[e.ref] = e.month_rating;
      e.month_rating = was && was->ref == e.ref ? was->month_rating : 0;
    }
    w.date = date_from_day_number(day_number(make_date(date_year(today), date_month(today), 1)) - 1);
    w.training_news.clear();
    month_training_report(w, t.development);
    const auto box = captured(edit);
    const auto mail = std::find_if(box.begin(), box.end(), [&](const MailboxItem& i) { return i.mail.mail == 91 && i.sent == today; });
    check(mail != box.end(), std::string("the report of ") + after);
    if (mail == box.end()) continue;
    const auto judged = [&](const TrainingNews& n) { return std::any_of(w.training.begin(), w.training.end(), [&](const auto& e) { return e.ref == n.player && e.month_rating == turned[e.ref]; }); };
    std::vector<TrainingNews> ours = w.training_news, theirs = mail->report;
    const size_t rows = theirs.size();
    moved += int(std::erase_if(theirs, [&](const TrainingNews& n) { return !judged(n); }));
    std::erase_if(ours, [&](const TrainingNews& n) { return !judged(n); });
    if (!std::equal(theirs.begin(), theirs.end(), ours.begin(), ours.begin() + std::ptrdiff_t(std::min(ours.size(), theirs.size())))) {
      sort_training_news(w);   // told at a later stop: a day's step has put them in order
      ours = w.training_news;
      std::erase_if(ours, [&](const TrainingNews& n) { return !judged(n); });
    }
    const bool same = (rows == kReportRows ? ours.size() >= theirs.size() : ours.size() == theirs.size()) && std::equal(theirs.begin(), theirs.end(), ours.begin());
    (same ? equal : other) += int(theirs.size());
    if (!same) {
      std::printf("  %s: rows %zu, here %zu\n", after, theirs.size(), ours.size());
      for (const auto& list : {theirs, ours}) { for (const TrainingNews& n : list) std::printf(" %d:%u %d by %d/%d", n.kind, unsigned(n.player & 0xFFFF), n.old, n.by, n.what); std::printf("\n"); }
    }
  }
  std::printf("months' reports: %d rows equal, %d in other lists, %d not judged\n", equal, other, moved);
  check(other == 0 && equal >= 30, "the months' reports");
}
}  // namespace

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  unit();
  if (fails) return 1;
  if (!data || !priv) { std::printf("skip: PES_DATA / PES_PRIVATE not set\n"); return 77; }
  MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  t.competitions.derbies = pes::platform::read_derbies(data);
  captures(priv, t, argc > 1 ? std::vector<std::string>(argv + 1, argv + argc) : std::vector<std::string>(std::begin(kCaptures), std::end(kCaptures)));
  reports(priv, t);
  std::printf(fails ? "mailbox: %d failed\n" : "mailbox: ok\n", fails);
  return fails != 0;
}
