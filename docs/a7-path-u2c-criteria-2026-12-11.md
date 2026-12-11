# A7 path U2c: the CPU's counter-offer to a user offer (criteria, 2026-12-11, session 113)

Written before code. Reads: FINDINGS "2026-12-11 session 113", `private-reference/t7/a7/notes.md` "Session 113" (caches
`ida/s113/{win,ps4}`, asm listings `ida/s113/asm_f289e0.txt`, `asm_f31280.txt`). Builds on U2a
(`docs/a7-path-u2a-criteria-2026-12-11.md`). Baseline C27d / c27doff; T7 off.

Static sources: Windows asm of the counter builder and both drawing functions (authority; Hex-Rays dropped every float argument of
the two drawing calls, so the decompile alone is wrong for this function), PS4 decompile of the builder's twin as the independent
second reading. No capture of the draws exists (probe 100 logged the counter terms, not the draws).

## 1. Ordered effects of the game (static)

ComAgent_AnswerOffer (0x140F2E780) returns 1 (counter) when AnswerFromChance gives 1 and ComAgent_AnswerStepCounterOrDecide gives
neither 0 nor 2. Before that it already took its one Below(100) (U2a). Then:

1. `prev` = the contract of the round one before the last (sub_140EE2A00(neg, kind 4 = any, back 1)); invalid with one round.
2. Counter builder sub_140F289E0(agent, contract, prev, k, hit, chance, many) (PS4 0x1219700): k is the answer kind (0 when the last
   round's kind is 1), many = more than two rounds.
   - A new contract of the same class, copied from the offer: base status member +4 (status), +8 (buyer), +0xC (status date) and the
     payload (virtual copy, probable full); then each option the offer holds is copied (TeamContract: ResellOption kind 5, BuyOutOption
     kind 6; PlayerContract: bonus options of kinds 0, 2, 1, 3).
   - TeamContract: factors (lo, hi) by k, chance (c), hit, many:
     k = 0: c >= 70 -> (1.05, 1.15); 50..69 -> hit ? (1.05, 1.15) : (1.2, 1.3); 30..49 -> (1.2, many ? 1.4 : 1.3);
     c < 30 -> many ? (1.5, 2.0) : (1.2, 1.3).
     k = 1: c >= 50 -> (0.85, 0.95); 30..49 -> (0.7, 0.8); c < 30 -> (0.6, 0.7).   Other k: no draw.
     Then sub_140F31BD0: lo100 = trunc(lo x 100f), n = trunc(hi x 100f) - lo100, fee = trunc(float(fee_first) x (float(Below(n) +
     lo100) / 100f)) (single precision throughout); cap = UserOffer_FeeCap(player, seller): cap > 0 and fee > cap -> cap; fee_first =
     fee; fee = max(fee - sum of the exchange players' values, 0).
   - PlayerContract: (lo, hi, flag, lo2, hi2) by k:
     k = 0: c >= 70 -> (1.0, 1.0, 1, 1.05, 1.15); 50..69 -> hit ? (1.05, 1.15, 0) : (1.05, 1.15, 1, 1.2, 1.3);
     30..49 -> (1.2, many ? 1.4 : 1.3, 0); c < 30 -> many ? (1.5, 2.0, 0) : (1.2, 1.3, 0).
     k = 2: by the score s of sub_140F7F0F0 (not read) and c (table in the notes).   k = 1 / other: no draw.
     Then sub_140F31280: flag != 0 -> the bonus kind with the lowest renewal option probability among kinds 0, 1 and (registered
     position <= 3 ? 3 : 2) (first minimum); if the contract has no option of that kind, one is added (value max(5, trunc(wage x 0.002 /
     0.003 / 0.004 / 0.004 for kinds 0 / 1 / 2 / 3))) and the wage draw uses (lo, hi); if it has one, nothing is added and the draw uses
     (lo2, hi2). flag = 0: (lo, hi). wage = trunc(float(wage) x (float(Below(n) + lo100) / 100f)). Exactly one draw (Below(0) when lo = hi
     still steps the generator).
   - prev valid: team k = 0: offer.fee_first < prev.fee_first < counter.fee_first -> the counter takes prev's fee_first and fee; team
     k = 1: prev.fee_first > counter.fee_first -> the same; player: offer.wage < prev.wage < counter.wage -> counter.wage = prev.wage.
3. ComAgent_PostNegotiationToStation(1) (same sale-object gate as 2 / 3): the offer's status is not written; the round {counter, kind
   (last kind == 1) + 1, today, ComAgent_RoundDeadline} is appended; the counter goes to the station queue and ContractStation_Step
   registers it with status 1 (next id); the negotiation reaches the user tracker (replace in place).

Draws per counter: the answer's Below(100) (U2a) plus exactly one Below(n) in the drawing function, nothing else.

## 2. Port design (reuse; no parallel implementation)

- `ml/user_answer.cpp`: `answer_offer` also returns k, hit and many; `send` handles outcome 1 through a counter builder in the same
  file that returns the counter contract or a fail-closed reason, then the existing `post` path extended for status 1 (register the
  counter with `register_contract(.., 1)`, append the round with the counter's id, `add_negotiation` list 0). One factor table function
  serves both contract classes (k 0 and 1); k 2 is unsupported (score unread, no port producer gives k = 2).
- Reuse: `offer_fee_cap` (ml/user_offer) for the cap, `answer_round_deadline` and `sale_object_present` (U2a), the Xorshift128 below.
- The bonus-kind choice is not ported. shortcut: the port's `Contract` holds four option values without presence; the only producer of
  PlayerContracts that reach the answer (the U1 draft) gives all four (value 0), so the game's lookup always finds and nothing is added.
  Upgrade when a producer creates a PlayerContract without some option (the renewal probability functions in ml/user_renewal are the
  candidates' values).
- Inputs that stay fail closed before any draw (unchanged U2a boundary): more than one round (prev), exchange players, path I / T7.
  New: k other than 0 / 1 for the class that draws, or an uncomputable cap (tracker-entry asking price) -> unsupported, marked as the
  boundary, no draw beyond the answer's.

## 3. Acceptance criteria

1. Factor tables: every branch of both classes (k 0 and 1; c at 29 / 30 / 49 / 50 / 69 / 70; hit; many) returns the asm values.
2. Team counter: fee from a known generator state equals the formula above in single precision, including a cap hit and a cap of 0.
3. Player counter: wage with flag 1 uses (lo2, hi2), with flag 0 (lo, hi); lo = hi draws Below(0) once and leaves the wage unchanged.
4. RNG consumption: a counter takes exactly two draws in total (Below(100), then Below(n) with the branch's n); a test compares the bound
   trace.
5. Registration and round: the counter is a new registered contract (next id, status 1) with the offer's buyer, player, seller, options
   and loan terms; the offer keeps status 1; the negotiation gains {counter id, kind 2, today, answer_round_deadline}; the user
   tracker holds the updated negotiation; the report records outcome 1.
6. Probe 100 compatibility: Davies (team, chance 65, hit) 338,470 -> 368,932 is reachable (draw 4 of n 10); 0xB6 (chance 71) is
   capped at 115,114. Outcome compatibility only, not an RNG replay.
7. No boundary is set for a supported counter; unsupported cases set `first_unsupported` once and take no counter draw.
8. Persistence: save / reload after a counter keeps the counter contract, the round and the RNG state; the existing save version holds
   all fields (no new state).
9. Gates vs c27d / c27doff all SAME (no ML baseline path produces user offers), ctest all pass, 0 skipped.

## 4. Open points (stated, not blocking)

- The counter's later life (the user accepting it or offering again) has no port producer yet: a second round stays fail closed, and
  the previous-contract rules above are read but not run. Next stage.
- ContractStation_Step's per-kind side effects for a kind-2 round (ResellOption checks, listener walks) are not read; messages are not
  posted by the port anyway (S1d).
- The payload copy (vtable +0x58) is taken as a full copy (probable): probe 100's counters keep player, seller and fee basis.
- The posting position, round date and sale object stay as recorded in U2a section 4.

## 5. Implementation status (session 113, branch `a7-path-u2c`)

- `ml/user_answer`: `counter_factors` (criterion 1), `counter_scale` (2, 3), `build_counter`, `post` with the counter (5). Port rows
  `db/seeds/ports/a7u2c.tsv`; seeds `a7s113.tsv`, `skip/a7s113.tsv`, PS4 rows in `ps4/functions.tsv`.
- Test `user_answer`: the factor tables at every band edge; the draw bound and value (Below(11) + 104 for (1.05, 1.15): single
  precision truncates 1.05f x 100 to 104), Below(0) for an equal range; the probe 100 values 368,932 (draw 5) and 115,114 (cap) reachable
  (6); the counter scenario on probe 98 (two draws with bounds {100, 11}, fee = the expected draw under the cap, the offer untouched at
  status 1, the counter registered with status 1 and the offer's buyer / seller / player / loan / options, the round {counter, 2, 31 Aug,
  31 Aug}, no boundary, nothing drawn the next day, save / reload identical) (4, 5, 7, 8).
- Changed expectations (intended, U2c replaces the U2a counter boundary): scenario 1 counts the counter's draw (two answers + one
  counter draw); the U2a "counter boundary" scenario became the counter scenario; the Option A save / reload scenario keeps only the
  unevaluable negotiation, because the counter's fail-closed branches cannot be reached by the port's first-round offers (k = 0; the
  chance needs the same fee cap before the draw).
- Gates: see the handoff (section 8) for the run against c27d / c27doff.
