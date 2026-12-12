# A7 path L: the user club's loans, buy-out option, exercise (criteria, 2026-12-12, session 117)

Scope (user decision 2026-12-12, end of session 116): buy-out option construction, UI enablement, submit cleanup, registration,
execution, expiry and exercise. Baseline C27d / c27doff; T7 off; no promotion without approval. Evidence: notes
`private-reference/t7/a7/notes.md` "Session 117" and probe 102 (`private-reference/probe102/`, one user-played run on the 29/8/2022
save). Confidence: static readings are probable unless marked; probe 102 gives outcome compatibility for one run, not universal proof.

## 1. Ordered effects of the game

### 1.1 Offer construction and UI enablement (static; outcome: probe 100 and probe 102)
- UserClub_BuildOfferDraft 0x140EFEDB0 (ported in U1): a loan draft holds a TeamContract with a loan date and a BuyOutOption
  (value = fee(no loan) - fee(loan), a held unregistered PlayerContract). Its status byte +2 = 0.
- The UI commit sub_140B9DA20 writes each draft option from the screen: BuyOutOption byte +2 = (UI field 4 set), value =
  trunc(option value x UI field 5 multiplier), held PlayerContract wage = UI value; ResellOption and bonuses likewise (byte +2 = value
  != 0 / > 0). The port has no UI: the command carries the user's choice (buy-out included or not, value, wage), validated, and the
  default (not included) reproduces probe 100.

### 1.2 Submit cleanup and registration (static; outcome: probe 100 one id per unticked loan; probe 102 two ids for a ticked loan)
- UserClubTracker_PruneDraftOptions (U2e): a BuyOutOption with byte +2 = 0 or value 0 or a dead held contract is removed and its held
  PlayerContract erased from the draft. A kept BuyOutOption keeps the held PlayerContract in the draft: SubmitDraft registers it too
  (probe 102: TC 0x21 with one option, PC 0x20 with none, both in the list-0 slot).

### 1.3 Answer, acceptance and execution (static + probe 102)
- The CPU answers the loan TeamContract (path U machinery; AnswerGuard's sub_140F2C0E0 is 0 before an exercise since byte +0x10 = 0).
- Acceptance = path E. SdComponent_PostDeal_B: contracts held by the deal contracts' BuyOutOptions (sub_140F21630(contract, .., 6) =
  the kind-6 option) get an invalid status date, so they do not execute (to confirm in PostDeal_B's lines during implementation).
- ExecuteDeal_Mode0 with the loan TeamContract only: one move record kind 1 (to = buyer, from = seller, loan end = TC +0x14) and
  TransferManager_ApplyLoanTerms = the shared `execute_moves` loan path. Probe 102: +0x148 bit 16 set, +0x160 = seller, +0x16C = the
  loan date, contract end and wage unchanged.
- Finance at acceptance: UserFinance_CommitAnswer TeamContract branch, ledger kind 2 for a loan (already ported).
- Station: status 4 -> 5 at activation; the loan TeamContract stays registered (needed by the exercise).

### 1.4 Exercise (UserClub_ExerciseBuyOutOption 0x140EFDCA0; static + probe 102)
- Preconditions (each failure returns without change): contract registered, TeamContract, buyer = user club, loan date valid, player in
  the user team's slot list, BuyOutOption present. The function then sets the option's payload byte +0x10 = 1 (virtual 0x140F79190,
  probe 102: called from 0x140EFE196) and tests it.
- New TeamContract: buyer, player, seller copied; fees +0xC = +0x10 = the buy-out value; no loan date. Deal {new TC, held PC}, each
  with a round {status 1, today, today}, registered in the tracker (sub_140F0F790, list to confirm) and posted 0x10C0005: the seller's
  agent answers synchronously. Only status 3 on the new TC continues (probe 102: 3).
- SdComponent_PostDeal_A: date = the PostDeal_B activation rule; each deal contract: status 4, status date, UserFinance_CommitAnswer
  (TC: transfer budget, last fee, ledger kind 1; PC: wage reserve, the player is on loan); then 0x10C0009 -> TransferManager mode 1.
- TransferManager_ExecuteDeal_B (due today: synchronous; probe 102 same day): move kind 3; player +0x148 bit 16 cleared, +0x16C
  invalid; from the held PC: wage +0x15C = PC +0xC, +0x144 bit 30 = (PC +0x10 > 0), contract end +0x138 = PC +8; exchange members
  moved (none here); user-club kind-3 move -> 0x10C0017. Probe 102 1/1/2023 dump agrees on all written fields.

### 1.5 Expiry (static, to read during implementation)
- ContractExpiry_PostMove 0x140FCFAF0 (BuyOutOption byte +0x10 == 0 -> move 0x10C000D) and the port's loan return
  (`return_due_loans`); the loan TeamContract's unregistration at the return.

### 1.6 Renewal option prune (probe 102, outside path L; correction needs approval)
- 1/1/2023: four SubmitDraft calls from DailyStepFirst; every renewal PlayerContract holds 0 options after the submit. The port keeps
  them. Correction prepared separately with a baseline promotion proposal (it changes C27d idle state).

## 2. Port changes (behaviour)
1. Offer command: an optional buy-out choice (included, value, wage); `prune_draft_options` drops the BuyOutOption when not included
   (the U2e shortcut removed) and with it the held PlayerContract; included: the held PC is registered with the TC.
2. Acceptance of a loan (user_commands): remove the loan refusal; PostDeal_B's held-contract set (invalid date); the loan move through
   `execute_moves`; loan TC kept registered (status 5).
3. New user command "exercise buy-out" (dispatcher case 0x12): the preconditions, the flag, the new TC, the synchronous answer through
   the shared answer code, PostDeal_A (shared activation date and commit_answer), ExecuteDeal_B (new shared function next to
   `execute_moves`), the mode-1 queue when not due.
4. Expiry: per 1.5 after the read; refuse explicitly (unsupported) any branch not read.
5. Save: the BuyOut flag (`byte_10`) is already saved; held-PC registration needs no new field unless the read shows one.

## 3. Acceptance criteria
- A1 Unticked loan: one registered TeamContract, no option, no held PC (probe 100).
- A2 Ticked loan: TC with one BuyOutOption (value, held PC wage from the command) and the held PC registered, both in one list-0 slot.
- A3 Accepted loan: player on loan at the user club (loan bit, loan end = TC date, previous club = seller), contract and wage unchanged,
  ledger kind 2, transfer budget charged, held PC not executed, loan TC status 5.
- A4 Exercise: each precondition failure changes nothing; success: flag set, new TC fee = value, answer status 3 path, PostDeal_A
  statuses and finance, ExecuteDeal_B fields as probe 102 (end, wage, bit 30, loan bit and date cleared); refused answer: no change
  beyond the registration.
- A5 Save / resume between offer, acceptance and exercise reproduces the same state.
- A6 Gates: build, ctest (0 skipped), both five-season audits vs C27d / c27doff all SAME (idle runs make no user loans).

## 4. Implementation record (session 118)
Reads that closed the open points (notes "Session 118", FINDINGS "session 118"): PostDeal_B's held set (status 4, Date_Invalid) and
ContractStation_PostDeal_C leaving the held contracts out of the posted deal (1.3 confirmed); the exercise's slot (list 0, {new TC,
held PC}), the negotiation's +24 contract read by ComAgent_AnswerGuard (answer 3, no draw), PostDeal_A in full, the pending reservation
kept after ExecuteDeal_B (probe 102 dumps); ContractExpiry_PostMove (1.5: held PC status 7, the loan TC untouched); RunDueDeals' queue
order (mode 0, then mode 1).

Port (section 2): 1. `OfferCommand` / `UserCommand` buy-out terms; the prune of a not-enabled or value-0 option and its held PC at the
draft; `BuyOut::held` (save v23). 2. Command 3's loan form (contract_b = kNoContract), the held set, the pure loan move in
`execute_deal`; a loan deal holding a PlayerContract no option holds stays Unsupported. 3. Command 0x12 `run_exercise`, PostDeal_A,
`execute_buyout` (player_moves.cpp, next to `execute_moves`) through `execute_deal_b`, the mode-1 queue `UserDeals::queued_b` run after
the mode-0 queue. 4. Expiry: the held PC's status 7 in `return_loans_with`; the loan TC's own end is not read (it stays registered,
reported here). 5. Save v23.

Deviations and limits, all explicit: the game re-registers an activated loan contract as a squad entry (new id) and empties the slot at
once; the port keeps the activated contract (the apply step is not ported), so the exercise is refused (Unsupported) until the loan
contract is in force and its slot cleared, and the contract ids differ from the game's. The +24 anchor is passed only to the
exercise's synchronous answer (not stored in Negotiation). A re-offer of a loan with an enabled buy-out is refused; an unenabled one is
re-offered without the option (guess: the rebuilt option's enable byte is 0). The 0x10C0017 listeners and the loan TC's end are reported,
not ported. Refused exercises (static only, no capture): the flag, the new contract (status 2) and the slot stay.

Tests: `user_offer` (A1, A2, invalid terms, save), `user_loan_unit` (A3, A4 incl. refusal and the mode-1 queue, A5, expiry).
