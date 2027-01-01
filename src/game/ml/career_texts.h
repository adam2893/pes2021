#pragma once
// From a message of the manager's store and from a story scene to the texts of the installed game: numbers for formats/strtab, and the values that fill
// their places. No text is held here. Names, dates and amounts are written by whoever shows the text.
// fidelity: read from the Windows binary. Mails: the conditions process::mail::* (0x14133B1B0 runs them; vtable slot 2) and the tables of
// ml/text_tables.h; compared with the mailboxes of captured careers (tests/game/career_texts_test.cpp). Scenes: 0x140F34EC0, static.
// Of the 64 mails of a Master League career 28 tell a message of this store, 8 a message of a later stage (match injuries, job offers, monthly report,
// emergency signing), 24 a state of the career or of a player's development and no message, and 4 can never be sent.
// When mails are sent and the mailbox they go to: ml/mailbox.h.

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/mail.h"
#include "ml/ml_day.h"
#include "ml/text_tables.h"

namespace pes::ml {

struct TextValue {
  enum class Kind : uint8_t {
    None, Coach,   // the manager, or another one by his number in the files
    Player,        // a squad ref
    Team,          // a team handle
    Competition,   // a regulation
    Number, Money, Month, Date,
    Salary,        // a yearly one, shown as the career's settings have it
    Country,       // its number in the files
    Text,          // the number of another text; in the upper half the number that text names, if it has a place for one; it may be below 0
    Names,         // the number of a text whose place another text takes, that one's number in the upper half
  };
  Kind kind = Kind::None;
  uint64_t value = 0;
  bool operator==(const TextValue&) const = default;
};

struct TextLine {
  uint32_t text = 0;
  std::vector<TextValue> values;  // in the order of the text's places; a list of players is one place: Mail::players
};

// The mail that tells this message; none for the messages no mail condition looks at (they feed scenes, talks and the news report).
std::optional<Mail> mail_of(const World& w, const CompetitionTables& t, const World::Message& m);
TextLine mail_line(const MlTables& t, const Mail& m, const TextTables::Line& l);  // a row's text with this mail's values
TextLine mail_title(const MlTables& t, const Mail& m);
TextLine mail_body(const MlTables& t, const Mail& m);
// Mail 27's sentences, a blank line between them, instead of its body (0x140ED51B0).
std::vector<TextLine> talks_text(const MlTables& t, const Mail& m);
std::vector<TextLine> training_report_text(const std::vector<TrainingNews>& report);  // mail 91, one under the other, instead of its body (0x140ED5C90)

// The names of the training kinds 0 to 0x16 and of the focused training's seven areas (the training menu's tables 0x14269C960 and 0x14269C928).
uint32_t training_kind_text(int kind);
uint32_t training_area_text(int area);
// The name of a player's field (Player_GetField ids: 14 to 41 abilities, 60 to 107 playing styles and skills); a field without one gives "Select None"
// (0x1415132B0).
uint32_t player_field_text(int field);

// The title of a match's round, as the original writes it over results and fixtures ("Matchday 1", "Quarterfinals - 2nd Leg"): 0x14152A590, the form
// that its callers take for the career's lists. leg: tell which one of a tie it is. Text 0: such a match has none (super cups, matches outside a competition).
TextLine round_text(const World& w, const Match& m, bool leg = true);
// The same of a round that is not drawn yet (0x140CADE70); leg: 0 the first, 1 the second, else none.
TextLine expected_round_text(const World& w, int reg, int round, int leg);

// A text of a scene's conversation. line: 0 what is said first, 1 its second page, 2 / 4 / 6 and on the manager's answers, 3 / 5 / 7 and on what follows
// each, 14 to 16 headings. style: the voice or the box (not read further). A line with several texts shows them one after the other.
struct SceneLine { int line = 0, style = 0; TextLine text; };

// The scenes 180, 181 and 184 choose among 3, 3 and 8 texts with one draw of the career's generator each time the screen builds them; 0 for the others.
int scene_text_draw(int scene);
std::vector<SceneLine> scene_lines(const World& w, const MlTables& t, int scene, const SceneRecord& r, int draw = 0);

}  // namespace pes::ml
