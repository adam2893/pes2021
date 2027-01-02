// A7 path U2a: the CPU side's acceptance chances for a user offer (ComAgent_AcceptChance 0x140F7DE50): the club's for a TeamContract
// (ComAgent_ClubAcceptChance 0x140F7E800) and the player's for a PlayerContract (ComAgent_PlayerAcceptChance 0x140F7E040, transfer variant).
// Two separate mechanisms, never combined. Reads: FINDINGS sessions 109 / 110 / 111, private-reference/t7/a7/notes.md "Session 109" (R3)
// to "Session 111"; criteria docs/a7-path-u2a-criteria-2026-12-11.md. fidelity: behavioural, static (probable; Windows decompile and asm,
// PS4 twins in db/seeds/ps4). No draw anywhere in this module.
//
// Every function returns nullopt (with an issue) when an input the World does not hold is needed: the caller fails closed before its draw.
// The user club as buyer (seller a CPU club) and, from A7 I4, as seller of an incoming offer (club chance only).
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/user_tracker.h"

namespace pes::scout { class DayCalendar; }

namespace pes::ml {

constexpr int kRefusalTerm = -100000;  // 0xFFFE7960: the terms' "refuse" value (clamped to 0 by the chance)

struct ChanceContext {
  const World& w;
  const MlTables& t;
  const scout::DayCalendar& cal;
  uint32_t today;
  std::vector<std::string>& issues;
  // A7 I4: the day's generator, only for the seller-is-user fee term (the pending record's valuation may draw before the answer's draw).
  pes::competition::Xorshift128* rng = nullptr;
};

// ---- the player's chance (PlayerContract) ----
// ComAgent_PlayerAcceptBase (0x140F7E320 = PS4 0x12EB810), including the scouted floor.
std::optional<int> player_accept_base(const ChanceContext& c, uint32_t player, uint32_t buyer);
// ComAgent_PlanFlagWeightTerm (0x140F7CB50): 3 x (weights of the buyer's plan flags - of the club's).
int plan_flag_weight_term(const World& w, const MlTables& t, uint32_t player, uint32_t buyer, uint32_t club);
// ComAgent_ClubPlanByteTerm (0x140F7D4D0): (ranking byte of a - of b) x (half ? 10 : 20); an invalid side counts 0.
int club_standing_term(const World& w, uint32_t a, uint32_t b, bool half);
// ComAgent_LeagueSlotTerm (0x140F7C100): b's team id among a's three league-handle slots (+0x678), then among a's +0x658 trio.
int club_ties_term(const World& w, uint32_t a, uint32_t b, bool half);
// 0x140F7CC70: the weight of the plans his club has for a player. The club's chance subtracts it.
std::optional<int> plan_weight(const ChanceContext& c, uint32_t player, uint32_t club);
// Player_ContractYearsLong (0x140EE77D0), kind 0.
int longest_contract(int age);
// ComAgent_PlayerWageBonusTerm (0x140F7C450): single-precision ((bonus weights + offered wage) / reference wage - 1) x 100.
std::optional<int> wage_bonus_term(const ChanceContext& c, const Contract& pc);
// sub_140F7DAF0: the buyer's place in its league sorted by club rank (0 top three, 1 places 4..7, 3 the last three, else 2; 0 outside).
int league_class(const World& w, uint32_t team);
// ComAgent_PlayerContractYearsTerm (0x140F7C030), kind 0.
int contract_years_term(const World& w, uint32_t player, uint32_t end, uint32_t today);
// ComAgent_PlayerOptionTerm (0x140F7C8C0 = PS4 0x12EC650) for option kind k against the previous PlayerContract (nullptr: first round).
int option_term(const World& w, int base, const Contract& pc, int k, const Contract* prev = nullptr);
// ComAgent_PlayerOfferValueTerm (0x140F7BCF0) with its body 0x140F7BE70.
std::optional<int> offer_value_term(const ChanceContext& c, int base, const Contract& pc);
int offer_value_body(int base, int32_t value, int32_t cap, int meter, int32_t reference);
// ComAgent_PlayerSquadTrait12Term (0x141538E10 = PS4 0x1B806D0). nullopt when the phase-trait table is not loaded.
std::optional<int> squad_trait12_term(const World& w, const DevelopmentTables& t, uint32_t player);
// ---- the renewal variant (session 143, docs/a7-menu-renewal-criteria-2026-12-21.md; IDA decompile, probable) ----
// ComAgent_IsUserRenewal (0x140F80B60): a PlayerContract the user club buys for a player of its own.
bool is_user_renewal(const World& w, const Contract& pc);
// ComAgent_NegotiationRenewalScore (0x140F7F0F0): UserClub_RenewalScore (0x140F7F230) of the contract's player and buyer. nullopt when
// the buyer is not a held club or the player's record is not held.
std::optional<int> negotiation_renewal_score(const World& w, const MlTables& t, const Contract& pc);
// ComAgent_RenewalAcceptBase (0x140F7E590): 100 when `prev` is a registered contract other than `pc`; else by the score: > 20 -> 100,
// > -20 -> 80, else 50.
std::optional<int> renewal_accept_base(const ChanceContext& c, const Contract& pc, const Contract* prev);
// ComAgent_RenewalWageTerm (0x140F7C6F0): 0 when the reference wage (0x140EEDD80) is 0; the wage / bonus term when the offered wage is at
// least half of it; else -100000.
std::optional<int> renewal_wage_term(const ChanceContext& c, const Contract& pc);
// ComAgent_PlayerContractYearsTerm (0x140F7C030) with kind 2: years 1 .. renewal_term(age, 0), preferred renewal_term(age, nibble).
int renewal_years_term(const World& w, uint32_t player, uint32_t end, uint32_t today);
// The whole chance, clamped 0..100. ComAgent_PlayerAcceptChance (0x140F7E040): the renewal variant when is_user_renewal. `prev`: the previous round's PlayerContract (ComAgent_AcceptChance passes it only when the previous
// round's contract is a PlayerContract); it enters the four option terms only.
std::optional<int> player_accept_chance(const ChanceContext& c, const Contract& pc, const Contract* prev = nullptr);

// ---- the club's chance (TeamContract) ----
// ComAgent_ClubAcceptBase (0x140F7EB40) for the user club as buyer.
std::optional<int> club_accept_base(const ChanceContext& c, uint32_t player, uint32_t buyer, bool loan);
// ComAgent_FeeTerm (0x140F7D8A0) for the user club as buyer: 10000 when the fee reaches the seller's cap.
std::optional<int> fee_term(const ChanceContext& c, const Contract& tc);
// ComAgent_BuyOutOrLoanTerm (0x140F7CD30), the user-buyer branch (BuyOutOption).
std::optional<int> buy_out_term(const ChanceContext& c, const Contract& tc);
// ComAgent_ResellTerm (0x140F7D190), sign 1 (the user club buying).
int resell_term(int t1, const Contract& tc, float sign = 1.0f);
// Seller-is-user (A7 I4; buyer a CPU club, subject the user club): 0x140F7D8A0 with sign -1 and no cap short-circuit, the loan term of
// 0x140F7CD30 (a2 != 0) and 0x140F7D190 with sign -1. May draw (the pending record's valuation, needs ctx.rng: else nullopt + issue).
std::optional<int> seller_fee_term(const ChanceContext& c, const Contract& tc);
int loan_term(const ChanceContext& c, const Contract& tc);
std::optional<int> club_accept_chance(const ChanceContext& c, const Contract& tc);

// ComAgent_ScoutedFloor (0x140F7E7A0): r = 160 - PositionRating(13, 2); r > 100 -> 100, else max(r, min(v + 20, 100)); the larger of v and that.
int scouted_floor(int rating13, int v);

// ---- why an offer was refused (UI-9; the coach's mail 27, ml/negotiation_news.h) ----
// The term of the chance that speaks against the offer most, by the numbers of the original's lists. fidelity: static, probable (decompile and assembly).
enum class Refusal : uint8_t {
  none = 0, standing = 1, plans = 2, phase_19 = 3, phase_18 = 4, role = 5, rivals = 6, fee = 7, wage = 8, level = 9, years = 10, options = 11, offer_value = 12,
  renewal_wage = 14, morale = 15, loyalty = 16,
};
std::optional<Refusal> club_refusal(const ChanceContext& c, const Contract& tc);                                       // 0x140F801F0
std::optional<Refusal> player_refusal(const ChanceContext& c, const Contract& pc, const Contract* prev, bool loan);  // 0x140F7F300; on loan without the terms
std::optional<Refusal> renewal_refusal(const ChanceContext& c, const Contract& pc);                                    // 0x140F7FB90

}  // namespace pes::ml
