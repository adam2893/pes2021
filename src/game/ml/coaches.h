// The coaches: who coaches which team, the coach market of the computer clubs and the coach of the year.
//
// A coach record holds the line-up of the team he coaches (EditData +0xC4CA0C, 600 bytes each: positions, 40 slots, captain and tactics), so a coach who
// changes clubs brings his positions along. The World keeps the line-up with the team (Team::pos, slots, captain) and in the coach only while he is free.
// Records: one per team in team order, then the manager at his club, then the manager as national coach. The first coach of the manager's club stays free.
//
// The market (CoachAgent_OnCalendarEvent 0x140FD2630): on 1 July (not in 2020) and on 1 January one club of the last three of each country's first league is
// drawn, three of all drawn clubs are kept, and on one day of the next ten each takes the coach of another.
// The coach of the year (EditData +0x182D388) is decided on calendar event 41 and published on event 42, after the players of the year.
// Read 2026-12-25 (IDA; FINDINGS "S1e package B"); the draw equals probe 48's logged one and the original's in the emulator, the moves nine
// captured rings.
// Not held: the tactics of a record, the coaches' faces and names (Coach.bin), the news of a move (S1d's mail store).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"

namespace pes::ml {

struct World;
struct DevelopmentTables;
struct MlTables;
struct Team;

inline constexpr uint16_t kNoCoach = 0xFFFF;
inline constexpr uint32_t kManagerCoachId = 0xFFFFFFF5u;  // both records of the manager
inline constexpr size_t kRecentCoaches = 32;
inline constexpr int kFirstCareerYear = 2020;  // the game's constant, not a setting: no summer market in it, and its own rule for the coach of the year

struct Coach {
  uint32_t id = 0;        // Coach.bin id
  bool favoured = false;  // +0x38 bit 14 = Team.bin bit 672: ten places better in the first year's award; guess: a coach with his real name
  // The line-up of a coach without a team; meaningless while a team has him. Empty: the first line-up of a record no file fills (seat_coach).
  std::array<uint8_t, 11> pos{};
  std::array<uint8_t, 40> slots{};
  uint8_t captain = 0xFF;
  bool operator==(const Coach&) const = default;
};

// A coach's agreed change of team. Not in EditData: a World loaded from a capture between the draw and the day does not know it.
struct CoachMove {
  uint16_t coach = kNoCoach;
  uint32_t to = 0xFFFFFFFFu, from = 0xFFFFFFFFu;
  uint32_t date = 0;
  bool operator==(const CoachMove&) const = default;
};

struct CoachOfYear {
  struct Prize {
    uint16_t coach = kNoCoach;
    uint32_t club = 0xFFFFFFFFu, national = 0xFFFFFFFFu;
    bool operator==(const Prize&) const = default;
  };
  struct Winner {  // the coach of the last winner of a competition
    uint16_t coach = kNoCoach;
    bool by_user = false;
    bool operator==(const Winner&) const = default;
  };
  enum Title { ChampionsLeague, WorldCup, ClubWorldCup };
  Prize published, decided;
  int year = 0;
  std::array<Winner, 3> winners;  // by Title, since the last decision
  bool operator==(const CoachOfYear&) const = default;
};

// The team a coach has, or null.
Team* team_of_coach(World& w, uint16_t coach);
const Team* team_of_coach(const World& w, uint16_t coach);

// A coach without a team, drawn evenly from all of them (0x14158ADE0); the manager's records are no candidates. kNoCoach without a draw when there is none.
uint16_t draw_free_coach(const World& w, pes::competition::Xorshift128& rng);

// The team gets the coach with his line-up, which is then chosen anew for its squad; its old coach is free. False when nothing changes.
bool seat_coach(World& w, const DevelopmentTables& t, uint32_t team, uint16_t coach);

// CoachMarket_ExecuteMove (0x140F6A830): the team gets the coach with his line-up, which is then chosen anew for its squad, and its old coach is free. The
// coach goes to the end of the recent coaches (0x140F69BE0) and message 0x30 names the club he leaves. A coach who only leaves stays until the next one
// takes his place. When the coach is the manager his career follows (ml/manager_posts.h), which draws.
void make_coach_move(World& w, const MlTables& t, const CoachMove& m, uint32_t date, pes::competition::Xorshift128& rng,
                     std::vector<std::string>* issues = nullptr);

// The clubs one of which each country gives to the market: per country the last three of its first league with more than three clubs, without the manager's.
// Take them before the season build: the game reads the last finished table of a league whose new season has no match yet.
std::vector<std::vector<uint32_t>> coach_market_clubs(const World& w);

// Computer moves (0x140FA1AF0): a draw per country, the shuffle of the drawn clubs, a day within ten.
void draw_coach_moves(World& w, const std::vector<std::vector<uint32_t>>& countries, uint32_t date, pes::competition::Xorshift128& rng);
// The day of the market: the draw, then the moves of that day itself.
void coach_market_day(World& w, const MlTables& t, const std::vector<std::vector<uint32_t>>& countries, uint32_t date,
                      pes::competition::Xorshift128& rng);

// The daily step (0x140F6B540) of a date: makes the moves that are due and form a closed ring, then forgets the older ones.
void coach_moves_day(World& w, const MlTables& t, uint32_t date, pes::competition::Xorshift128& rng, std::vector<std::string>* issues = nullptr);

// The coach's part of the awards (last part of 0x140FC6CB0), after players_of_year_day. Draws a Below(100) in the first year only.
void coach_of_year_day(World& w, pes::competition::Xorshift128& rng);

// The manager's move is agreed (0x140F9F2D0; a post that only ends: 0x140FA5550): the coach of the new team leaves it, and the old team takes a coach
// without a team (0x14158ADE0: evenly from all of them, the manager's own second record left out).
void agree_move(World& w, uint16_t manager, uint32_t to, uint32_t from, uint32_t date, pes::competition::Xorshift128& rng);

}  // namespace pes::ml
