// The host's Master League save state (Gate E; engineering audit 2026-12-01 item 1). Our own format, versioned; not the game's save file.
//
// Two kinds, because the original game keeps some state for the life of the process, not in its save:
//  - SaveKind::Career: the persistent career state only (the World's EditData-equivalent fields). Left out, as the game leaves them out:
//    the main generator (Random_Xorshift128_Init, clock-seeded once at boot, FINDINGS 2026-11-04), the second generator (clock-seeded at
//    boot), World::objective_latch (0 at executable start), the renewal threshold table (renew_thr / renew_thr_set, filled by the first call
//    of a process), the agents' player-search index (built again at every load, ml::career_loaded) and their club plans (none after a
//    load). Loading gives those the values of a fresh process where known (latch 0, table unset); the generators are not provided
//    (WorldSave::rng empty), so the host seeds them as at boot by its own policy. The agents' search layers are in the career save, as in
//    the game's (0x140F717B0 writes each layer's cursor, set and clubs, 0x140F6DA40 reads them; session 145): without them the search
//    cycle would start again at every load. This is the
//    normal career save. A career loaded inside a running program keeps the process-lifetime state of that program instead of fresh values:
//    ml::keep_process_state.
//  - SaveKind::SessionSnapshot: everything, process-lifetime state and both generator states included. Loading resumes the same process
//    exactly (deterministic continuation, season_run_test criterion 6); for tests, replay and in-process checkpoints, not a career save.
//
// Files, slots and the save before the last one: ml/save_slots.h.
//
// Versions. Saves from kOldestWorldSave on load in every later version; older and newer ones are refused. A change of the format:
//  1. raise kWorldSaveVersion to N and say what N adds;
//  2. a new field goes through since<N>(a, x) in its io function: a save older than N leaves it at the struct's default, which must be right
//     for a career that has run without it (else convert it at the end of load_world, by the version);
//  3. a field that changes its type or goes away is read into a local in the io function for versions before N;
//  4. add the sample of N to tests/golden/saves (world_save_versions_test asks for one sample of every version and loads them all).
//
// Layout: "PESMLSAV", u32 version, then the checksummed payload: u8 kind, the fields, u64 FNV-1a of the payload. Every field is written
// explicitly, byte by byte, little-endian at its declared width; bools one byte (0 / 1), container sizes u64. No struct images, padding or
// host byte order.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "competition/league_order.h"
#include "competition/xorshift_alt.h"
#include "ml/ml_day.h"

namespace pes::ml {

inline constexpr uint32_t kOldestWorldSave = 38;  // the format at the end of S1
inline constexpr uint32_t kWorldSaveVersion = 53;  // 53: which mode it is, League and Cup beside the career (UI-11); an older save is a career. 52: the weather of his match (UI-10). 51: the news report (UI-9b). 50: the shirt numbers of the national squads (UI-9); complete_nation_shirts gives an older save some. // 49: the settings of display and matches, the attire (UI-6); an older save has the defaults. // 48: the manager's game plan (UI-5): who joins the attack, his support settings, three stored plans; an older save has none. // 47: what the staff has explained (UI-4); nothing in an older save. // 46: who came from the youth team (UI-4). // 45: the players' shirt numbers (UI-4); an older save needs ml::complete_shirts. // 44: the manager's seasons, titles and favourite players (UI-4); an older save starts the record with its next day. // 43: the club's money as its pages show it (UI-4); an older save counts it from its next step on. // 42: what released players cost (UI-4); none in an older save. // 41: the mailbox (UI-3); an older save starts with an empty one. // 40: tactics and set-piece takers (S1E-4); an older save needs ml::complete_tactics. // 39: TrainingEntry::top_ratings (MD1); 0 is right for a career whose matches were simulated. // 38: the manager's posts, his choice of an offer and the clubs' preset budget (S1e E). // 37: the coaches, their moves and the coach of the year (S1e B), the offers to the manager, his nationality and national team (S1e C). // 36: goals, assists and role in Match::result, World::awards, monthly_eleven and players_of_year (S1d D), World::scenes, followers and job, Player::joined (S1d E/F). // 35: World::treble_noted (S1d messages). // 34: World::last_results (S1c E, the next season's continental lists). // 33: the club ranking's strengths (S1c RANK-1). // 32: the agents' search layers in the career save (T7 W3), their club plans in the session snapshot (T7 J2). // 31: RegWords::next (+0x78, T7-A8-1). // 30: World::transfer_stops (settings audit S131-2). // 29: A7 I3 (UserDeals::agent_posted, the CPU agent's list 4). // 28: the dated calendar (World::calendar replaces events / event_first; calendar correction). // 27: A7 I2b (World::agents.deal_queue). // 26: A7 I2a (PendingEvent::clubs / value). // 25: A7 I2a-0 (Contract::serial, ContractStation::next_serial, UserDeals::entries / loaned_in / loaned_out / entries_known). // 24: World::player_events (the pending-event vector, integrated audit IA1). // 23: A7 path L (Contract::BuyOut::held, UserDeals::queued_b). // 22: A7 path U2e (Contract::option_fixed). // 21: A7 path U2a (UserDeals::agent_lists, first_unsupported). // 20: A7 path U1 (UserDeals::offers, Contract::offer_value / fee_first / resell / buyout, Player::f147). // 19: A7 path E (Finance::last_fee / wage_commit / ledger; Contract::player / fee / loan_date). // 18: ContractStation ids from 0, max_id sentinel kNoContract, free list first-out (session 103). // 17: A7 stage 2b (Contract::end / wage / options, UserDeals::entry_state, World::deadline_hours / deadline_started / renewal_setting); 16: World::deals (A7 stage 1: contract station, deferred unregisters, tracker lists); 15: f148 without byte 1 (+0x149 held in Player::f149 only); 14: f148 without byte 0 (days out held in Player::days_out only); 13: Player::post_draw removed, f148 without byte 2 (C26a, the loan bit in f14a only); 12: TrainingEntry::style, style_progress, style_progress0 (U9); 11: World::scout, contract_gate, season_start, user_wake_date (B3); 10: World::agents.index (session snapshot, T7); 9: Player::stored_age / stored_rating (T7 process 23); 8: TrainingEntry::acc, Match::result (B10b); 7: World::messages (S1d N1); 6: World::training_hold_key (B10 D2b); 2: save kinds (1 was the snapshot only, refused); 3: Team::competitions (team +0x2EC slots), RegWords::w2f8; 4: Finance::pending; 5: World::training

enum class SaveKind : uint8_t { Career = 1, SessionSnapshot = 2 };

struct WorldSave {
  World world;
  std::optional<pes::competition::Xorshift128> rng;  // session snapshots only (`trace` is not saved: null after a load)
  std::optional<pes::competition::XorshiftAlt> alt;  // session snapshots taken with MlOptions::alt_random set
  SaveKind kind = SaveKind::Career;
};

// Both throw std::logic_error while a story scene is open (ml::scenes_waiting): it is closed first.
std::vector<uint8_t> save_career(const World& w);
std::vector<uint8_t> save_session(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt* alt);

// The checksum of a session save without the marks of something new: two careers with the same one are the same in everything else a save holds, both generators included.
uint64_t session_fingerprint(const World& w, const pes::competition::Xorshift128& rng, const pes::competition::XorshiftAlt& alt);

// Throws std::runtime_error on anything but a complete save of a version from kOldestWorldSave to this one: bad magic, other version, unknown
// kind, checksum mismatch, truncation, trailing bytes, a bool other than 0 / 1 or a duplicate map key.
WorldSave load_world(const std::vector<uint8_t>& bytes);

// A career save loaded inside a running program: `loaded` takes over what the game keeps for the life of its process from the career that ran
// before it, instead of the fresh process's values. The host likewise goes on with its two generators. Nothing else outlives the career in
// the game: the agents' index is built again (career_loaded), their club plans are gone.
// static reading (FINDINGS 2026-12-26 "a career loaded in the running program"); no capture.
void keep_process_state(const World& running, World& loaded);

}  // namespace pes::ml
