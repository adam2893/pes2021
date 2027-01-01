// The manager's mailbox: which mails a stop of the career sends (the pass 0x14133B1B0 over the 100 conditions process::mail::*), the month's list in one
// of them, and the box as its screen shows it (0x140B43C10, 0x140B43AD0).
// fidelity: read from the Windows binary; the month's list equals 57 captured ones, the other mails agree with captured boxes as far as
// tests/game/mailbox_test.cpp says.
// Sent: the mails of messages (mail_of) and, of those that tell a state, 0 to 4 (a career's first day), 5, 10 (entry to a
// continental cup), 13 and 14 (World Selection), 16 (manager of the
// year), 22 to 24, 28 to 30, 42, 44, 86, 87 and 91 (what training has brought), 92 and 93.
// Not sent (S1D-10): 21 (suspension), 27 (a negotiation has moved), 83, 88 (a skill learned in a match), 89 (a nickname).
#pragma once
#include <cstddef>
#include <vector>

#include "ml/career_texts.h"
#include "ml/ml_day.h"
#include "ml/ml_tables.h"

namespace pes::ml {

// The mails of the stop the career stands at, into World::mailbox. known: the messages that were there before the step. last_stop: the date he went on
// from; kDateInvalid on the first day of a new career. No draws. Returns how many
// were sent; they are the last ones of the box.
size_t send_mails(World& w, const MlTables& t, const std::vector<World::Message>& known, uint32_t last_stop);

// The original shows a manager whose league plays from August to May his career for the first time on 1 August; ours stands on 1 July before that. True
// on that day: the first mails wait for the next stop (captured: the mails 0 to 4 and the list of August on 1 August 2020, no mail of July).
bool first_stop_is_later(const World& w);

// What the mail "The main schedule for <month>" lists: from this day to the end of its month (0x1412E7110, 0x1412E72D0; its text 0x140EBD8E0).
std::vector<MonthEntry> month_schedule(const World& w, const CompetitionTables& t, uint32_t from);
// An entry's words: these texts with a blank between them.
std::vector<TextLine> month_entry_text(const World& w, const MonthEntry& e);

// The box as it is shown: positions in World::mailbox, the newest day first; on a day the fewest hours left, then the order they were sent in.
// shortcut: the original's sort leaves the order of equal ones open beyond 32 mails; stable here.
std::vector<size_t> mailbox_order(const World& w);
TextLine mail_sender(const MlTables& t, const Mail& m);
std::vector<uint64_t> mail_players(const Mail& m);   // whom its texts name

}  // namespace pes::ml
