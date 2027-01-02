// A mail and the manager's mailbox (EditData +0x181ED6C, a ring of 128 records of 80 bytes with its month lists behind it). When mails are sent and in what
// order they show: ml/mailbox.h; their words: ml/career_texts.h.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ml/date.h"

namespace pes::ml {

// A mail as the original's record holds it (80 bytes).
struct Mail {
  static constexpr uint64_t kNoPlayer = 0xFFFF;
  static constexpr int32_t kNoMoney = 0x7FFFFFFF;
  int mail = 0, variant = 0;                                        // +0 row of TextTables::mails, +1
  uint32_t team = 0xFFFFFFFFu;                                      // +0x18
  std::array<uint64_t, 3> players{kNoPlayer, kNoPlayer, kNoPlayer};  // +0x24
  int32_t number = -1, money = kNoMoney;                            // +0x3C, +0x40
  uint8_t code = 0xFF;                                              // +0x44 injury type or role
  uint16_t reg = 0xFFFF;                                            // +0x46
  uint32_t date = kDateInvalid;                                     // +0x48 a date the text names
  uint32_t coach = 0;                                               // +0x20 a manager by his number in the files; 0 = the career's own
  static constexpr uint8_t kNoSentence = 65;
  std::array<uint8_t, 3> talks{kNoSentence, kNoSentence, kNoSentence};  // +0x4C mail 27: its sentences, rows of TextTables::talks
  bool operator==(const Mail&) const = default;
};

// One line of "The main schedule for <month>" (the box's lists, 16 entries of 32 bytes).
struct MonthEntry {
  // The numbers of the record. The original also collects birthdays (15) and leaves them out of the mail.
  enum Kind : uint8_t { FirstMatch = 1, LastMatch = 2, Cup = 4, Derby = 6, Rival = 7, Regulation103 = 8, NationalFriendly = 9, Event = 14 };
  uint8_t kind = 0;
  uint32_t date = kDateInvalid;
  uint16_t match = 0xFFFF, reg = 0xFFFF, round = 55;  // a match's record, competition and round
  uint8_t leg = 3;
  uint32_t opponent = 0xFFFFFFFFu;
  uint32_t event = 0;                                 // the calendar's event of kind 14
  bool operator==(const MonthEntry&) const = default;
};

// What training has brought a player (the queue EditData +0x16C6CF0, 100 records): told by the mails of the next stop, which empties it.
struct TrainingNews {
  enum Kind : uint8_t { SkillLearned = 9, StyleLearned = 10, RatingUp = 14, RatingDown = 15, SkillSoon = 16 };   // the numbers of the record
  uint8_t kind = 0;
  uint64_t player = Mail::kNoPlayer;
  int32_t what = 0;            // the skill's field, or the key of the playing style
  int32_t old = 0, by = 0;     // the overall rating a month ago and its change, without sign
  bool operator==(const TrainingNews&) const = default;
};
inline constexpr size_t kTrainingNews = 100, kReportRows = 10;

struct MailboxItem {
  Mail mail;
  uint32_t sent = kDateInvalid;    // +0x04
  bool unread = true;              // +0x10 bit 0
  uint8_t hours = 0;               // +0x14: the hours left on a transfer deadline day, 0 on others
  std::vector<MonthEntry> month;   // mail 92 only
  std::vector<TrainingNews> report;  // mail 91 only, at most kReportRows
  bool operator==(const MailboxItem&) const = default;
};
inline constexpr size_t kMailboxSize = 128, kMonthEntries = 16;

}  // namespace pes::ml
