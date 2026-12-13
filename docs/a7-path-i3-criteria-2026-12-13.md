# A7 path I, stage I3: the CPU agent's posted negotiations, ownership and release (criteria; session 124, 2026-12-13)

Status: **criteria before code** (not implemented). Static reading: `private-reference/t7/i3/notes.md` (Windows IDA, native.i64 copy;
decompiles in `private-reference/t7/i3/win/`). Confidence of every reading below: **probable** (one decompiler plus the assembly for
the list offsets; no runtime capture yet). Track B (reading) and C (port).

## 1. Problem

The fresh audit with incoming offers (session 123, `PES_AUDIT_OFFERS=1`) shows station `unreferenced` growing by about one per incoming
transfer offer: `post_incoming_offer` registers the transfer's PlayerContract, the user receiver drops its negotiation (no slot), and
nothing ever releases it. In the game that negotiation is held by the CPU agent, and its release is driven by the TeamContract's.

## 2. Readings the port must follow

- R1. The ComAgent store `*(agent+0x128)` has five negotiation vectors: lists 0..3 (`+24*k`) and list 4 (`+0x60`). Elements are
  negotiation handles holding a shared reference. `ComAgent_PostDealMessage` (0x140F94340) pushes every posted negotiation onto list 4
  (`sub_140F0F6D0`) before posting 0x10C0005. `ComAgent_RunDealStep` upserts list 4 (find the same subject, else append, then assign).
- R2. Purge `sub_140F960E0(agent, contract)`: erase from lists 0..4 every negotiation that has a live round on that contract's station id.
  The scan of 15,732 functions found no other list-4 eraser.
- R3. `ContractStation_Unregister` (0x140F58730) posts 0x10C0014. The ComAgent handler `sub_140F93210`:
  1. purges the negotiations holding the unregistered contract;
  2. returns if that contract's status is 6;
  3. otherwise collects the list-4 negotiations of the same contract group (`EvaluateNegotiation` flag 1: the group shared reference,
     not itself);
  4. for each collected negotiation that has rounds, purges it when `sub_140F93DA0(agent, 1, last contract)` holds or the last
     contract's status is 4 or 5;
  5. else posts 0x10C000E dated today, so the station unregisters every round's live contract at once.
- R4. `sub_140F93DA0(agent, 1, c)` in ML (game kind 9): true only for a TeamContract whose seller is the user club. A PlayerContract gives
  false (the player branch is game kind 10 only).
- R5. Completion: `ComAgent_ProcessDeal` purges every negotiation of the posted deal set after PostDeal_A / _B. `ComAgent_OnCounterOffer`
  makes the same choice as R3 for each collected negotiation: close today when R4 is false, else purge.

## 3. Proposed change (port)

- C1. The agent's list 4 as persistent state (`UserDeals` or `AgentState`; save version bump). Each entry is a posted negotiation plus
  its contract group (the TeamContract's group, which the PlayerContract joins). The incoming offer's two negotiations go there at
  posting (`post_incoming_offer`, the FlushDeals order).
- C2. The 0x10C0014 handler `agent_on_unregistered(World&, contract id, status, today)`. Every `unregister_contract` call site dispatches
  to it through one shared hook, not per caller. It implements R3 with R4. The close in step 5 reuses `on_slot_closed` with date ==
  today.
- C3. No arbitrary cleanup: an entry leaves list 4 only through R2 / R3 / R5.

## 4. Acceptance

- A1 (unit): an incoming transfer is refused, lapses or is closed by the user. Its TeamContract is unregistered when its slot-closed
  date comes, and the PlayerContract is unregistered the same day through R3. List 4 is empty afterwards. The station's free ids get
  both ids back in that order.
- A2 (unit): a contract with status 6 is unregistered. Only the purge runs (R3.2).
- A3 (unit): a collected TeamContract whose seller is the user club, or a last contract with status 4 or 5, is purged and not closed.
- A4 (unit): save / resume with a non-empty list 4 round-trips. The previous save version is refused.
- A5 (fresh audit with offers): station `unreferenced` stays 0 at every checkpoint, the integrity counts stay 0, and the station size is
  bounded (no per-offer growth).
- A6 (gates): default gates (offers off) are SAME vs the current baseline, because list 4 is only filled by the opt-in generator.
  Otherwise every difference gets attributed.
- Out of scope (I3b, needs its own reads): the CPU agent's handling of an *accepted* incoming offer (ProcessDeal with the user as
  seller: PostDeal, execution, the player's move). Also `ComAgent_OnMessage_10C0012`, the upsert of R1 for kind-2 rounds, and
  `sub_140F93210`'s `v4` (buyer equals the player's team slot; its use is unread).

## 5. Still to check before implementation

- The assembly of `sub_140F93210`'s LABEL_32 branch: `v55` is written only at entry, per the decompile.
- Whether `MessageQueue_Post` delivers synchronously, so that the handler sees a live contract. The handler starts with
  `ModeHandle_IsAlive` and returns on a dead handle. The session-99 note ("every listener sees it", dispatch inside a read scope)
  suggests synchronous delivery. A runtime check fits probe 103: break on `sub_140F93210` after an incoming refusal.
- PS4 twins of `sub_140F93210` / `sub_140F960E0` (mapped through `ContractStation_Unregister` = PS4 `sub_1251FB0`, the only function
  holding the immediate 0x10C0014, with 14 callers on both platforms).

**Cross-platform coverage:** Windows read: PostDealMessage, the list-4 push, the purge, the 0x10C0014 / 0x10C000E handlers,
EvaluateNegotiation (collection part), sub_140F93DA0, sub_140F918A0, sub_140F779B0, sub_140F01FA0, and the list-4 accessor scan.
PS4: Unregister mapped by its unique constant and caller count; PostDealMessage = sub_12254B0 (list 4 at +0x80 of 32-byte vectors,
agrees). ref.py has no candidates for the other ComAgent helpers, and the handler
twins are not mapped yet (next step, before implementation). The Windows reading came first because the port's state follows the
Windows layout and these functions are short.
