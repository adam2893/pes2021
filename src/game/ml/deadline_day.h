// The transfer deadline day (calendar event 5 or 8: 31 August, 31 January): the user's 12 hours (session 146; FINDINGS "deadline day").
//
// On arrival the game gives the user 12 hours (MLDay_BeginScene_Update 0x141301960). A user command costs 0 to 3 of them
// (UserCommand_LimitForCommand 0x14156EC70; taken off by the "staffReport" scene 0x140B3CB10). While hours are left the date stands still:
// the day step runs again, so the clubs trade and answer within the day. "Proceed" (0x140B86420) or the last hour ends the day.
// fidelity: the hours, costs and gates are static readings (assembly); the repeated passes are runtime-confirmed (probe 51: six passes on
// 31 August 2022, 96 deals).
//
// A host calls begin_deadline_day when it stops on a day, spend_deadline_hours after each command that ran, and run_deadline_pass while
// hours are left. run_day is "proceed": it ends the deadline day and moves the date.
#pragma once
#include <cstdint>

#include "ml/ml_day.h"

namespace pes::ml {

constexpr uint32_t kDeadlineDayHours = 12;
constexpr int kCmdHourPasses = 0;   // "Skip One Hour" of the career's main menu: the table's row without a command, one hour (0x140B85170 case 16)

bool is_deadline_day(const World& w, uint32_t date);

// First call on a deadline day: 12 hours. A no-op on any other day and once started.
void begin_deadline_day(World& w);

// The hours a command takes now: 0 when no hours are counted. An unknown command takes them all (the game's 0xFFFFFFFF). Commands 8,
// 10 to 16, 19, 20 and 22 (all offers among them) leave the last hour; accepting an offer or a purchase (2, 3) may use it.
uint32_t deadline_command_hours(uint32_t hours_left, int command);

// Takes the command's hours off; returns the hours left. At 0 the deadline day is over (the next run_day finishes it).
uint32_t spend_deadline_hours(World& w, int command);

// "Proceed": no hours, not started.
void end_deadline_day(World& w);

// The day step repeated on the same date. False, and nothing runs, unless hours are left. In the game's order with hours left:
// ML_UserMatch_PostFlow returns at its start; ML_DayDriver runs the tracker step and skips the settlement, ML_DailyCompetitionStep,
// ML_UserClub_DailyUpdate and the date; ML_DayStep_Outer runs MLMode_DailyComponentsStep and the contract station again.
// shortcut: the day's CPU matches and their morale draws run once, in run_day after the last pass; the game plays them in the first pass and
// repeats the morale draws in each. The transfer work reads neither. Upgrade when the match simulation leaves run_day.
bool run_deadline_pass(World& w, const MlTables& t, pes::competition::Xorshift128& rng, DayReport* report = nullptr, const MlOptions& opt = {});

}  // namespace pes::ml
