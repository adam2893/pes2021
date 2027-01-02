#pragma once
// The original's tables that lead from a mail to the numbers of its texts (exe, read by platform/pc/exe_tables.cpp). Used by ml/career_texts.h.

#include <array>
#include <cstdint>
#include <vector>

namespace pes::ml {

struct TextTables {
  static constexpr int kNoValue = 25;
  static constexpr int kSum = 26;  // ours: the mail's number as an amount of money (the sentences about negotiations)
  struct Line { uint32_t text = 0; std::array<int, 4> values{kNoValue, kNoValue, kNoValue, kNoValue}; };  // values: the kinds of career_texts.cpp value()
  struct MailRow { Line title; std::array<Line, 3> body; int sender = 0; };  // body by variant; sender 0..8, 5 = the mail's club
  struct Name { int key = 0; uint32_t text = 0; };
  std::vector<MailRow> mails;           // 0x1427E3400 (100 rows of 88 bytes) and 0x1427E2F50 (100 rows of 12), by mail
  std::vector<Line> senders;            // 0x1427E5660 (9 rows of 24 bytes), by MailRow::sender
  std::vector<Line> talks;              // 0x1427E5740 (65 rows of 24 bytes): the sentences about negotiations, with the mails' kinds of value
  std::vector<Name> injuries;           // 0x1427D3770, by injury type
  std::vector<Name> statuses;           // 0x1427D37A8, by the player's state (+0x13C & 15)
  std::vector<uint32_t> places;         // 0x1427D37D0, places 1 to 30
  std::vector<uint32_t> roles;          // 0x142984D30, by role (development phase), 0 has none
  bool complete() const { return mails.size() == 100 && senders.size() == 9 && talks.size() == 65 && injuries.size() == 7 && statuses.size() == 4 && places.size() == 30 && roles.size() == 23; }
};

// The report's stories (0x142924F30: 342 lists of rows of 76 bytes) and the picture of each of their picture classes (0x1428E6CE0). Used by ml/news.h.
struct NewsTables {
  static constexpr size_t kStories = 342;
  static constexpr int kNoPicture = 44;    // a class without a picture of its own
  struct Row {
    int variant = 0, graphics = 0;         // graphics: the least setting of the original's graphics that tells it
    int category = 0;
    int priority = 0, priority_again = 0;  // the lowest first; the second once the career has told the story before
    int followers = 0;                     // what it brings his club
    int mode = 0;                          // 0 not in Become a Legend, 1 not in Master League, else in both
    uint32_t title = 0, body = 0, quote = 0;
    std::array<int, 3> picture{};          // classes: about the one side, about the other, in place of a picture of the match
    bool match_picture = false;            // told with a picture of the match when there is one
  };
  std::vector<std::vector<Row>> stories;
  std::vector<int> pictures;               // by class
  bool complete() const { return stories.size() == kStories && pictures.size() == size_t(kNoPicture); }
};

}  // namespace pes::ml
