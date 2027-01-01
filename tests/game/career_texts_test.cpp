// S1d package G: every message the career stores and every story scene leads to texts of the installed game, and the mails agree with the mailboxes of
// captured careers (EditData +0x181ED6C, 128 records of 80 bytes). Prints the messages that have no mail. Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "formats/strtab/strtab.h"
#include "ml/career_texts.h"
#include "ml/career_view.h"
#include "ml/diary.h"
#include "ml/messages.h"
#include "ml/scenes.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

namespace {
using namespace pes::ml;
int fails = 0;
void check(bool ok, const std::string& what) { if (!ok) { ++fails; std::printf("FAIL %s\n", what.c_str()); } }

std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

// The number of values a text takes: the highest "%n$", or the count of plain place holders.
size_t places(std::string_view s) {
  size_t plain = 0, highest = 0;
  for (size_t i = 0; i + 1 < s.size(); ++i) {
    if (s[i] != '%') continue;
    if (s[i + 1] == '%') { ++i; continue; }
    size_t k = i + 1, n = 0;
    while (k < s.size() && s[k] >= '0' && s[k] <= '9') n = n * 10 + size_t(s[k++] - '0');
    if (k < s.size() && s[k] == '$') highest = std::max(highest, n);
    else if (k < s.size() && (s[k] == 's' || s[k] == 'd')) ++plain;
  }
  return std::max(plain, highest);
}

struct Texts {
  const pes::strtab::TextTable& table;
  std::set<uint32_t> used;
  void line(const TextLine& l, const std::string& what) {
    const auto s = table.find(l.text);
    used.insert(l.text);
    check(s.has_value(), what + ": text " + std::to_string(l.text) + " is missing");
    if (s) check(places(*s) <= l.values.size(), what + ": text " + std::to_string(l.text) + " takes more values than it gets");
    for (const TextValue& v : l.values)
      if (v.kind == TextValue::Kind::Text) { used.insert(uint32_t(v.value)); check(table.find(uint32_t(v.value)).has_value(), what + ": a named text is missing"); }
  }
};

// The messages the career posts (docs/s1d-messages.tsv) and no mail condition looks at.
constexpr uint32_t kNoMail[] = {0x04, 0x11, 0x13, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x23, 0x2E, 0x30, 0x34, 0x36, 0x37, 0x38, 0x3F, 0x40, 0x42, 0x4F, 0x54, 0x56, 0x57,
                                0x5D, 0x61, 0x6E, 0x6F, 0x70, 0x71, 0x74, 0x76};
constexpr uint32_t kWithMail[] = {0x01, 0x08, 0x09, 0x0B, 0x0F, 0x16, 0x1D, 0x1E, 0x1F, 0x24, 0x29, 0x2A, 0x2B, 0x2C, 0x2F, 0x33, 0x39, 0x3C, 0x41, 0x46, 0x47, 0x51, 0x52, 0x53,
                                  0x5C, 0x63, 0x65, 0x6D, 0x72, 0x73};

void messages(const World& w, const MlTables& t, Texts& texts) {
  const uint32_t own = w.user_team()->roster.front();
  for (const uint32_t id : kWithMail)
    for (const uint16_t w28 : {0, 1, 2, 3, 6, 7, 8})
      for (const uint16_t w2a : {0, 5}) {
        World::Message m = player_message(w, id, own);
        m.b = m.c = m.a;
        m.team = w.user_team()->handle; m.w28 = w28; m.w2a = w2a; m.w30 = 17;
        const auto mail = mail_of(w, t.competitions, m);
        const std::string what = "message " + std::to_string(id) + " (" + std::to_string(w28) + ", " + std::to_string(w2a) + ")";
        if (!mail) { check(id == 0x39 && (w28 == 1 || w28 == 2), what + " has no mail"); continue; }
        texts.line(mail_title(t, *mail), what);
        texts.line(mail_body(t, *mail), what);
      }
  std::printf("messages without a mail:");
  for (const uint32_t id : kNoMail) { check(!mail_of(w, t.competitions, player_message(w, id, own)), "message " + std::to_string(id) + " has a mail"); std::printf(" %02X", id); }
  std::printf("\n");
}

void scenes(const World& w, const MlTables& t, Texts& texts) {
  int with = 0, ported = 0;  // 94 is ported as the constant false it is, and has no text
  for (int id = 0; id < int(kSceneCount); ++id) {
    size_t lines = 0;
    for (int draw = 0; draw <= std::max(0, scene_text_draw(id) - 1); ++draw)
      for (const int v : {-5, 0, 5})
        for (const int outcome : {1, 2, 4}) {
          SceneRecord r;
          r.values[0] = v; r.last_outcome = outcome; r.places = {1, 30};
          const auto l = scene_lines(w, t, id, r, draw);
          check(lines == 0 || !l.empty(), "scene " + std::to_string(id) + " loses its text");
          lines = std::max(lines, l.size());
          for (const SceneLine& s : l) texts.line(s.text, "scene " + std::to_string(id));
        }
    with += lines != 0;
    ported += scene_ported(id);
    check(lines != 0 || !scene_ported(id) || id == 94, "scene " + std::to_string(id) + " is ported and has no text");
  }
  check(with == 166, "166 scenes have texts, here " + std::to_string(with));
  std::printf("scenes with texts %d of %d, ported %d\n", with, int(kSceneCount), ported);
}

// Every sentence of the diary takes as many values as it gets; a scene counts on its own day only.
void diary(World w, const MlTables& t, Texts& texts) {
  pes::competition::Xorshift128 draws{{w.date, 1, 2, 3}};
  std::set<uint32_t> seen;
  const auto line = [&](const std::string& what) {
    const auto l = diary_line(w, t, draws);
    check(l.has_value(), what + " has no sentence");
    if (!l) return 0u;
    texts.line(*l, what);
    const auto s = texts.table.find(l->text);
    check(s && places(*s) == l->values.size(), what + ": text " + std::to_string(l->text) + " and its values");
    for (const TextValue& v : l->values) check(l->text < 14877190 || l->text == 14877200 || v.kind != TextValue::Kind::Player || view::player_of(v.value), what + " names nobody");
    seen.insert(l->text);
    return l->text;
  };
  w.scenes.assign(kSceneCount, {});
  w.followers.previous = w.followers.total = 1000;
  for (int i = 0; i < 400; ++i) line("a remark");
  const size_t remarks = seen.size();
  w.followers.total = 1100;
  check(line("a gain") == 14877188, "a gain of followers");
  w.followers.total = 1500;
  check(line("a surge") == 14877189, "a surge of followers");
  for (w.last_scene = 0; w.last_scene < 154; ++w.last_scene)
    for (const uint32_t answer : {0u, 1u, 2u, SceneRecord::kNoAnswer}) {
      SceneRecord& r = w.scenes[size_t(w.last_scene)];
      r.answer = answer, r.date = w.date;
      line("the diary after scene " + std::to_string(w.last_scene));
    }
  w.last_scene = 41;
  check(line("a talk") == 14877200, "a talk without a promise");
  w.scenes[41].date = w.season_start;
  check(line("the day after") == 14877189, "a scene of another day");
  std::printf("diary: %zu sentences, %zu of them remarks\n", seen.size(), remarks);
  check(remarks >= 7, "the remarks are drawn");
}

// Captures chosen for the mails they hold beside their messages.
constexpr const char* kCaptures[] = {"probe47/edit47_12.bin", "probe42/edit42_8.bin", "probe49/edit49_9.bin", "probe51/edit51_2.bin", "probe43/edit43_34.bin",
                                     "probe77/cap/edit77_7.bin", "probe39/edit39_6.bin", "probe40/edit40_7.bin", "probe49/edit49_5.bin", "probe71/out/edit71_183.bin",
                                     "probe47/edit47_7.bin", "probe49/edit49_1.bin", "probe45/edit45_10.bin", "probe45/edit45_13.bin", "probe47/edit47_9.bin", "probe110/out/edit110_3.bin"};

std::vector<Mail> mailbox(const std::vector<uint8_t>& e, uint32_t date) {
  constexpr size_t kBox = 0x181ED6C, kMail = 80, kMails = 128;
  std::vector<Mail> out;
  if (e.size() < kBox + kMail * kMails) return out;
  const auto u16 = [&](size_t o) { return uint32_t(e[o] | e[o + 1] << 8); };
  const auto u32 = [&](size_t o) { return u16(o) | u16(o + 2) << 16; };
  const auto ref = [&](size_t o) { return uint64_t(u32(o)) | uint64_t(u32(o + 4)) << 32; };
  for (size_t o = kBox; o < kBox + kMail * kMails; o += kMail) {
    if (e[o] >= 100 || u32(o + 4) != date) continue;
    Mail m;
    m.mail = e[o]; m.variant = e[o + 1]; m.team = u32(o + 24); m.players = {ref(o + 36), ref(o + 44), ref(o + 52)};
    m.number = int32_t(u32(o + 60)); m.money = int32_t(u32(o + 64)); m.code = e[o + 68]; m.reg = uint16_t(u16(o + 70)); m.date = u32(o + 72);
    out.push_back(m);
  }
  return out;
}

void captures(const std::string& priv, const CompetitionTables& t) {
  std::array<std::array<int, 3>, 100> same{};
  int compared = 0, messages = 0;
  for (const char* c : kCaptures) {
    const auto edit = slurp(priv + "/" + c);
    if (edit.empty()) { check(false, std::string("no capture ") + c); continue; }
    const World w = pes::platform::load_ml_world(edit);
    std::set<uint32_t> days;
    for (const auto& m : w.messages) if (m.id != 0xFF) days.insert(m.date);
    for (const uint32_t day : days) {
      const auto box = mailbox(edit, day);
      for (const auto& m : w.messages) {
        if (m.id == 0xFF || m.date != day) continue;
        const auto mail = mail_of(w, t, m);
        if (!mail) continue;
        ++messages;
        // The one mail for several messages (6, 11) and the mails of a player are found by their number and player.
        const auto it = std::find_if(box.begin(), box.end(), [&](const Mail& b) { return b.mail == mail->mail && (b.players[0] == mail->players[0]); });
        if (it == box.end()) continue;  // the mail pass has not run yet, or the mail was not sent (S1D-10)
        ++compared;
        Mail expected = *it, got = *mail;
        // Read today, the injury's length and the scouted player's state have moved on since a mail of an earlier day.
        if (got.mail == 19 && day != w.date) expected.date = got.date, expected.variant = got.variant, expected.team = got.team;
        if (expected == got) ++same[size_t(got.mail)][size_t(got.variant)];
        else check(false, std::string(c) + ": mail " + std::to_string(got.mail) + "/" + std::to_string(got.variant) + " against " + std::to_string(expected.mail) + "/" +
                              std::to_string(expected.variant) + ", number " + std::to_string(got.number) + "/" + std::to_string(expected.number) + ", team " +
                              std::to_string(got.team) + "/" + std::to_string(expected.team) + ", code " + std::to_string(got.code) + "/" + std::to_string(expected.code) +
                              ", reg " + std::to_string(got.reg) + "/" + std::to_string(expected.reg) + ", date " + std::to_string(got.date) + "/" + std::to_string(expected.date));
      }
    }
  }
  std::printf("captured mails: %d messages with a mail, %d mails found, equal by mail / variant:", messages, compared);
  for (size_t i = 0; i < same.size(); ++i) for (size_t v = 0; v < 3; ++v) if (same[i][v]) std::printf(" %zu/%zu:%d", i, v, same[i][v]);
  std::printf("\n");
  check(compared >= 30, "at least 30 captured mails are compared");
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("skip: PES_DATA / PES_PRIVATE not set\n"); return 77; }
  MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!t.texts.complete()) { std::printf("FAIL: the text tables are not read\n"); return 1; }
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  t.competitions.derbies = pes::platform::read_derbies(data);
  check(!t.competitions.derbies.empty(), "derbies read");
  const World w = pes::platform::load_ml_world(slurp(std::string(priv) + "/probe77/cap/edit77_3.bin"));
  if (!w.user_team()) { std::printf("skip: no capture\n"); return 77; }
  for (const char* language : {"eng", "use", "nld", "rus"}) {
    const std::string path = std::string(language) + "/string/all.str";
    if (!vfs.exists(path)) { std::printf("%s: not installed\n", language); continue; }
    pes::strtab::TextTable table;
    const auto raw = vfs.read(path);
    table.add(raw.data(), raw.size());
    Texts texts{table, {}};
    messages(w, t, texts);
    scenes(w, t, texts);
    diary(w, t, texts);
    std::printf("%s (%s): %zu texts, %zu used by messages and scenes\n", language, vfs.source(path).c_str(), table.size(), texts.used.size());
  }
  captures(priv, t.competitions);
  std::printf(fails ? "career_texts: %d failed\n" : "career_texts: ok\n", fails);
  return fails != 0;
}
