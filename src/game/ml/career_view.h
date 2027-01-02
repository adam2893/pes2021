// What the rest of the program may know of a career: the typed commands, the user interface, the match. Plain values, copied; nothing here can change the
// career, and nobody outside it has to know how the original packs its records. src/tools/check_views.py (a test) keeps it so.
// Players and teams are named by the numbers the career uses (`player`, `team`); `id` is the number in the game's files, for names and pictures.
#pragma once
#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/career_texts.h"
#include "ml/ml_day.h"

namespace pes::ml::view {

inline constexpr uint32_t kNoTeam = pes::competition::kInvalidTeamHandle;

struct Day {
  int year = 0, month = 0, day = 0;  // year 0: no date
  explicit operator bool() const { return year != 0; }
  auto operator<=>(const Day&) const = default;
};
Day day_of(uint32_t date);

// The file number of a team, and the team with that number (kNoTeam: none).
uint32_t team_id(uint32_t team);
uint32_t team_with_id(const World& w, uint32_t id);

// Registered position of a player and position of a place in a formation.
enum class Position { GK, CB, LB, RB, DMF, CMF, LMF, RMF, AMF, LWF, RWF, SS, CF };

// The values of a player by the original's field number (Player_GetField); the names are the game's own (player_field_text).
enum class Field : uint8_t {
  RegisteredPosition = 0, OffensiveAwareness = 14, DefensiveAwareness, GkAwareness, Dribbling, BallControl, TightPossession, Finishing, LowPass, LoftedPass,
  Heading, BallWinning, Aggression, PlaceKicking, Curl, GkCatching, GkClearing, GkReflexes, GkReach, WeakFootAccuracy, Speed, PhysicalContact, Balance,
  KickingPower, Acceleration, Jump, Stamina, Conditioning, InjuryResistance, StrongerFoot, WeakFootUsage = 44, Age, Height, Weight, GoalCelebration = 58,
  FirstComputerStyle = 60, FirstSkill = 67, Count = 108
};
inline constexpr Field kFirstAbility = Field::OffensiveAwareness, kLastAbility = Field::InjuryResistance;

struct PlayerView {
  uint32_t player = 0, id = 0;
  int age = 0;
  Position position = Position::GK;
  int rating = 0;               // at his registered position
  int condition = 0;            // 0 to 4
  int stamina = 0, morale = 0;  // 0 to 100
  int days_injured = 0;
  uint32_t team = kNoTeam;      // where he plays
  struct Loan { uint32_t owner = kNoTeam; Day until; };
  std::optional<Loan> loan;
  Day contract_until;
  int64_t salary = 0, value = 0;  // in the game's units of 100
  bool on_transfer_list = false, on_loan_list = false, ends_career = false;
  std::array<int, size_t(Field::Count)> fields{};  // before the form of the day
  int field(Field f) const { return fields[size_t(f)]; }
};
bool exists(const World& w, uint32_t player);
PlayerView player_view(const World& w, const DevelopmentTables& t, uint32_t player);

struct TeamView {
  uint32_t team = kNoTeam, id = 0;
  bool national = false, managed = false;
  int country = 0, stadium = -1;
  std::vector<uint32_t> squad;            // players in the team's order
  std::array<Position, 11> formation{};
  std::array<int, 40> places{};           // per place the index in `squad`, -1 empty: eleven starters, then the bench
  int captain = -1;                       // index in `squad`
};
TeamView team_view(const World& w, uint32_t team);
// The squad by position, as a list shows it.
std::vector<PlayerView> squad_view(const World& w, const DevelopmentTables& t, uint32_t team);

struct MatchView {
  uint32_t match = 0;
  int competition = 0;
  Day day;
  int hour = -1, minute = -1;  // -1: not set yet
  uint32_t home = kNoTeam, away = kNoTeam;
  bool over = false;
  std::optional<pes::competition::MatchGoals> goals;
  bool extra_time = false;  // by the rules of the tie, before penalties
  int stadium = 0;
  bool night = false;
};
MatchView match_view(const Match& m);
// The matches of the manager's teams (club and national team), by day: those that are over, or those to come.
std::vector<MatchView> manager_matches(const World& w, bool over);
// The competitions of the manager's club, the one with the most matches (his league) first.
std::vector<int> club_competitions(const World& w);

// A league's table. Before its first match every club has 0 and the order of the competition's own list, and nobody has a place.
struct TableView {
  struct Row {
    uint32_t team = kNoTeam;
    int place = 0;               // clubs the rules cannot tell apart share it; 0: none yet
    int played = 0, wins = 0, draws = 0, losses = 0, goals_for = 0, goals_against = 0, points = 0;
  };
  std::vector<Row> rows;         // empty: the competition has no table
};
TableView table_view(const World& w, int competition);

// A competition's group stage: the table of each group, and how the original calls them (0x140AF5790, 0x140AF52B0). competition: any part of it.
struct GroupStageView {
  std::vector<TableView> groups;   // empty: there is none
  bool letters = false;            // "Group A", else "Group 1"
  size_t own = 0;                  // the first one with a team of the manager; 0 without one
};
GroupStageView group_stage(const World& w, int competition);

// Two teams that meet once or twice. Not a cup's tie: a match of any other competition is one that is played once.
struct TieView {
  using Goals = std::array<int, 2>;                         // of the two teams
  enum class End : uint8_t { open, normal, away_goals, extra_time, extra_time_away_goals, penalties };   // how it ended (0x141515300)
  std::array<uint32_t, 2> teams{kNoTeam, kNoTeam};  // the home side of the first leg first; kNoTeam: not known yet
  bool two_legs = false;
  std::vector<Goals> legs;                                  // those that are over, extra time included
  Goals extra{}, penalties{};                               // of these goals the ones of extra time; both of the last leg
  End end = End::open;
  int winner = -1;                                          // which of the two; -1: open
  bool known() const;                                       // both teams
  Goals total() const;
};
TieView tie_view(const World& w, const Match& m);           // the tie of one of its matches

// What a match day of the manager brought: the round his match belongs to, his match first, and the table that evening. The world may have gone on
// since; results of later days are left out.
struct RoundView {
  int competition = 0;
  bool over = false;              // his match
  TextLine title;                 // round_text
  std::vector<TieView> ties;      // the others in the order of the match table; one of two legs with what was played by then
  TableView table;                // empty for a cup
  GroupStageView groups;          // of a group's match: all of them that evening
};
RoundView round_view(const World& w, uint32_t match);

// The AFC Champions League's quarter-finals, on the day the game shows who was drawn together: in that Cup before the manager's first leg (CmnLotCheck), in a
// League on the day of the calendar's event for it, when the manager's club is among them. Nothing on any other day, and nothing in a career.
std::optional<RoundView> drawn_today(const World& w);

// The day the career stands at.
struct CalendarView {
  Day today;
  bool transfer_window = false;
  bool window_ends = false;     // today is a transfer window's last day
  uint32_t deadline_hours = 0;  // hours left of the transfer deadline day; 0 on any other day
  std::optional<MatchView> match;  // the manager's match of today, still to be played
};
CalendarView calendar_view(const World& w);

// A season day by day as the original's schedule shows it: at most one thing a day, the manager's match before any event.
struct ScheduleDayView {
  enum class Ball { none, clubs, nations };
  Day day;
  std::optional<MatchView> match;
  Ball ball = Ball::none;         // a friendly match has the picture of a ball instead of its competition's (0x140CB1460)
  TextLine round;                 // of the match or of the round that can still come (round_text)
  std::optional<int> expected;    // a day to come without match and event on which this competition can have a round of his
  int event = 0;                  // the number of the calendar's event; 0: none
  TextLine text;                  // of the event
  bool window = false;            // a transfer window is open
  bool until_reached = false;     // the page of the passing days shows this event only once the day has come (0x140B00E20)
};
std::vector<ScheduleDayView> season_schedule(const World& w, const CompetitionTables& t);   // 365 days from the first of the month in which the career's year begins
bool rivals(const World& w, const CompetitionTables& t, uint32_t a, uint32_t b);   // clubs with a derby of any kind, or one is among the other's rivals
TextLine event_line(int event);  // the words of a calendar event; text 0 when it has none

// The matches of his national team from today on (0x141511410): of its competitions' fixtures at most one a day, and after them the days on which the next
// stage of the last of these competitions is played, if it has one.
struct NationalFixture {
  Day day;
  int competition = 0;
  TextLine round;
  uint32_t opponent = kNoTeam;   // not known yet
};
std::vector<NationalFixture> national_schedule(const World& w, const CompetitionTables& t);

// How strong the original calls a team: its lines from 0 to 100 and one to five stars by halves.
struct StrengthView { int forwards = 0, midfield = 0, defence = 0; float stars = 0; };
StrengthView strength_view(const World& w, const DevelopmentTables& t, uint32_t team);
// The club's place in the ranking of clubs; 0: none.
int club_rank(const World& w, uint32_t team);

// What the manager has left unanswered and loses when the transfer deadline day ends (0x140B871B0): talks with a club, or the renewal of a contract.
enum class Unanswered { nothing, transfers, renewals };
Unanswered unanswered_talks(const World& w);

// Talks about one player. `Purchase`: he is to come; `Sale`: another club wants him; `Renewal`: his own contract.
enum class TalkKind { Purchase, Sale, Renewal };
enum class TalkState { Over, Settled, Refused, Agreed, WaitsForAnswer, WaitsForManager, Open };
struct TalkView {
  TalkKind kind = TalkKind::Purchase;
  size_t slot = 0;                 // its place among the talks of this kind
  std::optional<uint32_t> player;
  TalkState state = TalkState::Over;
  Day until, from;                 // the day the offer lapses; the day a settled deal takes effect
  bool can_accept = false;         // the other side agreed or made the offer itself (static, probable)
  struct Terms {
    enum class Says { Own, Offers, Refuses, Agrees } says = Says::Own;  // Own: the manager's offer, without an answer yet
    uint32_t other = kNoTeam;                                          // the other side; kNoTeam: the player himself
    uint16_t contract = 0;                                             // its number, for a command about it
    uint64_t mark = 0;                                                 // changes with every new offer and answer
    bool in_force = false;                                             // the deal is done and waits for its day
    bool personal = false;                                             // terms with the player, else with a club
    int64_t fee = 0;                                                   // with a club
    Day loan_until;                                                    // a loan, else a transfer
    std::vector<uint32_t> exchange;                                    // players who go the other way
    std::optional<int64_t> option_to_buy;
    std::optional<int> resale_share;                                   // per cent
    Day contract_until;                                                // with the player
    int64_t salary = 0, release_fee = 0;
    std::array<int64_t, 4> bonuses{};                                  // appearance, win, goal, clean sheet
    std::optional<int64_t> before;                                     // the fee or the salary of the round before
  };
  std::vector<Terms> terms;
};
TalkView talk_view(const World& w, TalkKind kind, size_t slot);
std::vector<TalkView> talks(const World& w, TalkKind kind);

// The manager and his posts.
struct ManagerView {
  uint32_t club = kNoTeam, nation = kNoTeam;
  bool dismissed = false;
  std::optional<int> league, place;  // of his club; a place once the table is known
};
ManagerView manager_view(const World& w);

// Offers of a post, clubs first, in the order they came.
struct PostsView {
  struct Offer { uint32_t team = kNoTeam; Day until; bool nation = false, chosen = false; };
  std::vector<Offer> offers;
  struct Request { uint32_t club = kNoTeam; Day answer_on; };
  std::optional<Request> request;  // the club he has asked himself
};
PostsView posts_view(const World& w);

// Money in the game's units of 100.
struct FinanceView {
  int64_t transfer_budget = 0, salary_budget = 0, salary_free = 0;
  uint32_t followers = 0;
  struct Competition { int competition = 0; int64_t prize = 0, bonuses = 0, gate = 0; };
  std::vector<Competition> competitions;  // this season's income
  struct Transfer { uint32_t player = 0; int64_t amount = 0; };
  std::vector<Transfer> transfers;
};
FinanceView finance_view(const World& w);

struct ObjectiveView {
  enum class State { Open = 1, Reached, Missed } state = State::Open;
  int objective = 0;
  std::optional<int> competition;
  int target = 0;  // the last place that still counts, for objective 86
};
std::vector<ObjectiveView> objectives_view(const World& w);

// The three scouts; empty when the career has none. The numbers of a scout's order are those of its command.
struct ScoutView {
  bool active = false, keeps_limits = false;
  bool nobody = false, news = false;      // he finds nobody for this order; something the manager has not seen
  uint32_t group = 0, position = 0, region = 0, mode = 0;
  struct Found { uint32_t player = 0; Day day; };
  std::vector<Found> found;
};
std::vector<ScoutView> scouts_view(const World& w);

// What the manager has not seen yet: the marks on the career menu and its pages (MainMenuML_IsNew 0x140F10980, 0x140B6B810, 0x140B6CD70).
struct Unseen {
  bool first_day = false;                                      // the career's first day of play: the mark of "Next"
  bool messages = false;
  bool my_team = false, other_teams = false, youth = false, scouting = false;   // the ways of "Negotiations"
  bool talks = false;                                          // a player whose talks have news, listed or not
  bool titles = false, favourites = false, offers = false;     // the ways of "Management Career"
  bool negotiations() const { return talks || scouting; }
};
Unseen unseen(const World& w);

// The players the manager's club has lent out.
struct LentView { uint32_t player = 0, to = kNoTeam; Day until; std::optional<int64_t> option; };   // option: what the club may buy him for
std::vector<LentView> lent_view(const World& w);

// The player a stored reference names; nothing when it names none.
std::optional<uint32_t> player_of(uint64_t ref);

}  // namespace pes::ml::view
