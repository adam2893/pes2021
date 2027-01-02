// Names and texts of the career program: the places in a text, dates and money; with PES_DATA also that every refusal of a command, every training kind
// and area, and every ability and skill has its text in the installed game.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ml/career_texts.h"
#include "ml/date.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "pc/career_names.h"
#include "vfs/vfs.h"

using namespace pes::ml;
using namespace pes::platform;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  CHECK(fill_places("%s beat %s", {"A", "B"}) == "A beat B");
  CHECK(fill_places("%2$s| is at %1$s|.", {"A", "B"}) == "B is at A.");
  CHECK(fill_places("%d of %d, 100%%", {"3", "11"}) == "3 of 11, 100%");
  CHECK(fill_places("%s and %s", {"A"}) == "A and ");
  CHECK(fill_places("%02d:%2d %2$03d", {"7", "7"}) == "07: 7 007" && fill_places("%02d", {"123"}) == "123" && fill_places("%99d", {"1"}) == "%99d");
  CHECK(fold_name("FÁBIO Şahin ŽIŽKA Łukasz Ñ ß") == "fabio sahin zizka lukasz n s");
  CHECK(fill_places("50% off", {}) == "50% off" && fill_places("%", {}) == "%" && fill_places("%2$", {"A"}) == "%2$");
  CHECK(money_text(12345) == "1,234,500" && money_text(0) == "0" && money_text(-10) == "-1,000" && money_text(10000) == "1,000,000");
  CHECK(date_text(make_date(2021, 8, 31)) == "2021-08-31" && date_text(kDateInvalid) == "-" && date_text(0) == "-");

  if (const char* data = std::getenv("PES_DATA")) {
    pes::vfs::Vfs vfs;
    vfs.mount_game(data);
    const CareerNames names(vfs, "eng");
    World w;
    w.date = make_date(2021, 9, 1);
    w.players.resize(1);
    w.dev.resize(1);
    w.players[0].id30 = 1;
    const auto complete = [&](const TextLine& l) {
      const std::string s = names.line(w, l, "M");
      if (!s.empty() && s[0] != '[' && s.find('%') == std::string::npos) return true;
      std::printf("text %u: \"%s\"\n", l.text, s.c_str());
      return false;
    };
    for (const int command : {kCmdOfferTransfer, kCmdOfferLoan, kCmdAcceptPurchase, kCmdAcceptOffer, kCmdExerciseBuyOut, kCmdRenewalOffer, kCmdReOffer})
      for (int code = 2; code <= 23; ++code)
        for (const TextLine& l : precheck_message(w, command, 0, {PrecheckResult::Kind::Code, code, {}, 0})) CHECK(complete(l));
    for (int kind = 0; kind <= 0x16; ++kind) CHECK(complete({training_kind_text(kind), {}}));
    for (int area = 0; area < 7; ++area) CHECK(complete({training_area_text(area), {}}));
    for (int field = 0; field < 0x6C; ++field) CHECK(complete({player_field_text(field), {}}));
    CHECK(player_field_text(0x10) != player_field_text(0x6C) && player_field_text(-1) == player_field_text(0x6C));
    CHECK(names.line(w, {}, "M").empty());   // the round of a cup of one match has no name
    const CareerNames american(vfs, "use");   // the name in the text's language, and the league that a phase belongs to
    CHECK(names.competition(27) == "Netherlands Cup" && american.competition(27) == "Dutch Cup");
    CHECK(american.competition(155) == "Regular season" && american.whole_competition(155) == "Jupiler Pro League" && american.whole_competition(17) == "English League");
    CHECK(names.find_clubs("101").size() == 1 && names.find_clubs("no such club").empty());
  } else {
    std::printf("the installed game's texts: not checked (PES_DATA)\n");
  }
  std::printf(fails ? "career_names: %d failures\n" : "career_names: ok\n", fails);
  return fails ? 1 : std::getenv("PES_DATA") ? 0 : 77;
}
