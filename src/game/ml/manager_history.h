// What a manager has behind him: an entry for every season at a club (its competitions with his place in them, its players and what became of them) and
// the titles he has won, and the players he keeps as his favourites. Shown by "Management Career"; nothing in the career's rules reads it.
//
// The original keeps the entries in EditData (+0x17B59E4, 200 of 2,020 bytes), the titles in a table by competition (+0x1798CA8, 70 of 200 dates) and the
// favourites as marks of its 80 development entries (+0x1719B84). Writers: EventCoachHistoryListener (days 0x140FCD130, 0x140FCD780, decided competitions
// 0x140FCE5A0, 0x140FCF260, prizes 0x140FCC9E0, favourites 0x140FCD5E0) and the handlers of a player who joins or leaves (0x140EF3DC0, 0x140F069E0).
// Compared with 683 memory dumps of careers of up to four seasons and two clubs (tests/game/manager_history_test.cpp).
// Not kept: nicknames, which this career does not have (UI-P24).
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pes::ml {

struct World;
struct CompetitionTables;
struct UserMoveRecord;

struct ManagerHistory {
  enum class Fate : uint8_t { stayed, joined, on_loan, left, released, retired, contract_over };   // of a player in the season
  static constexpr uint8_t kNoPrize = 6;
  struct Result {
    int competition = -1;
    uint8_t wins = 0;            // seasons in a row in which he won it, this one included
    uint8_t place = 0;           // competition_place (ml_day.h)
    bool operator==(const Result&) const = default;
  };
  struct Member {
    uint32_t player = 0;
    Fate fate = Fate::stayed;
    uint8_t prize = kNoPrize;    // player of the year: 0 the World's, 1 Europe's, 2 South America's, 3 Asia's
    bool best_player = false, top_scorer = false, top_assists = false, best_eleven = false;   // of a league
    bool operator==(const Member&) const = default;
  };
  struct Season {
    uint32_t began = 0, ends = 0, club = 0;
    uint8_t in_a_row = 1;        // seasons at this club
    std::vector<Result> results;
    std::vector<Member> squad;   // by the places of the line-up, then those who have gone
    bool operator==(const Season&) const = default;
  };
  struct Title {
    int competition = -1;
    uint32_t team = 0, date = 0;
    bool fresh = false;              // he has not seen it on "Past Glories"
    bool operator==(const Title&) const = default;
  };
  // What happened to a player of his: one line on the page of a favourite player.
  struct Note {
    enum class What : uint8_t {
      signed_for, on_loan_to, left, retired,                                       // team
      registered, role, prize,                                                     // number: the role (development phase); the prize as in Member
      title, best_player, top_scorer, top_assists, best_eleven,                    // competition, number: goals or assists
      goals_rank, assists_rank                                                     // competition, number, rank: second or third of a league
    };
    What what{};
    uint32_t date = 0;
    int competition = -1;
    uint32_t team = 0xFFFFFFFFu;
    uint16_t number = 0;
    uint8_t rank = 0;
    bool operator==(const Note&) const = default;
  };
  // Kept for every player of his squad from the first day on; forgotten when he leaves, unless he is a registered favourite.
  struct Diary {
    uint32_t player = 0xFFFFFFFFu;   // none: a free place, taken by the next player who comes
    bool ticked = false;             // a favourite from the next day on
    bool registered = false;
    bool fresh = false;              // a favourite he has not seen on "Favorite Players"
    std::vector<Note> notes;         // the oldest first; the last hundred
    bool operator==(const Diary&) const = default;
  };
  std::vector<Season> seasons;   // the oldest of 200 goes
  std::vector<Title> titles;     // in the order he won them
  uint32_t squad_club = 0xFFFFFFFFu;   // the club whose players have a diary
  std::vector<Diary> diaries;
  bool operator==(const ManagerHistory&) const = default;
};

inline constexpr size_t kMostFavourites = 11;

// The new day is there: an entry on the career's first day of play, on the first day of a season and on the first day at another club; the favourites ticked
// before are registered.
void history_day_reached(World& w, const CompetitionTables& t);
// The day being finished, after the awards: the competitions decided today, and the players of the year shown today.
void history_day_ends(World& w);
// A player joins or leaves his club; a player of his has a new role.
void history_player_moved(World& w, const UserMoveRecord& m);
void history_role_changed(World& w, uint32_t player, int role);

// Whether a player is a favourite of his, or will be with the next day.
bool favourite_ticked(const World& w, uint32_t player);
bool favourite_registered(const World& w, uint32_t player);
size_t favourites_ticked(const World& w);   // both, at most kMostFavourites
// Ticks a player of his squad, or takes the tick back. False, and nothing changes: eleven already, not his player, or registered (forget_favourite).
bool tick_favourite(World& w, uint32_t player);
void forget_favourite(World& w, uint32_t player);
// He has looked at the page: nothing on it is new any more.
void titles_seen(World& w);
void favourites_seen(World& w);

}  // namespace pes::ml
