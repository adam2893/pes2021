# Duplicated state: findings before steps 5 and 6 (2026-11-18)

> Note (2026-11-20, engineering audit step 8): `ml_day.cpp` line numbers below refer to the file at commit 4ea06e7 or earlier, before the
> file was split. The code is unchanged but now spread over several files; see "Where the code is now" in `docs/engineering-audit-2026-11-18.md`.

This follows the engineering audit (`docs/engineering-audit-2026-11-18.md`) and remediation steps 1 to 4. It investigates the three duplicated fields whose model copies drift (audit metrics `dup_*`). No simulation code was changed.

Evidence levels:
- **recovered**: read in the executable;
- **observed**: seen in game dumps;
- **hypothesis**: not yet checked.

Scripts (local only): `private-reference/remediation/semantics/membership.py` (membership fields against team ref lists) and `refhi.py` (the squad-ref id). Decompiles are in `private-reference/pc/ghidra/membership1/`.

## 1. Morale and +0x13C bits 18-24

**What the game stores (observed, loader).** The game has one storage for morale: PlayerRecord +0x13C bits 18-24. Our `Player::morale` is decoded from it at load (`src/platform/pc/editdata.cpp:145`), and `Player::w13c` holds the raw word (`:158`). The game cannot disagree with itself; the two values are our copy and the original.

**Write paths in the model** (`src/game/ml/ml_day.cpp`):

| Line | Path | Updates the packed bits? |
|---|---|---|
| 821-836 | skipped user match: morale roll and final bonus (`set_m`) | yes |
| 933 | post-match morale pass, CPU club XIs (`++p.morale`) | **no** |
| 2095-2096 | user squad month-turn morale | yes |
| 2483 | season switch +1 for CPU club players (`set_morale`) | yes |
| 2596, 2645 | regen and reset records (`set_morale`) | yes |

**Why the count reaches 12,453.** Line 933 runs on every match day for every CPU club player in a final XI, with a 20% chance of +1 each time. The season switch rewrites CPU club players through `set_morale` (2483), which resynchronises them. So the count is small right after the switch (169 to 422 at each `.build` snapshot: players who were not at a CPU club at the switch). It then grows through the season: about 5,400 to 6,000 by October, about 10,500 by February, 12,100 to 12,500 at the season end. That matches the metrics exactly in shape.

**Readers.** Simulation code reads only `Player::morale` (`ml_day.cpp:933, 2094, 2483` and the tests). Nothing reads `w13c` bits 18-24. The player-event gates read bits 4, 5 and 26 of the same word, which line 933 does not touch. **The drift has no effect on any simulation result today.** It would matter as soon as anything writes the world back to an EditData image or reads the packed word.

**Expected invariant:** `morale == (w13c >> 18 & 0x7F)` at every point. This is a property of our representation, not a game rule.

**Smallest correction:** use `set_morale` at line 933. Byte-identical simulation (nothing reads the copy); the `dup_morale_*` count goes to 0.

**Test:** promote `dup_morale_differs_from_13c_bits18` to a hard audit invariant once it is 0.

## 2. `Player::team0` (PlayerRecord +0x12C)

**Recovered:**
- `Player_SetTeamSlot` (`0x1414C04D0`) writes a team handle into PlayerRecord `+0x12C + 4k` for slot `k < 3`. Slot 0 is +0x12C.
- `MLTransfer_Player_RemoveFromTeam` (`0x140F142B0`):
  - finds the team in slot 0 and removes the player from its squad (`Team_Squad_RemovePlayer` 0x1415720D0, transfer flag 1);
  - writes +0x160 = that team (the previous club) and clears +0x148 bits 17-18 (the listing bits);
  - sets slot 0 = invalid.
- `MLTransfer_Player_AddToTeam` (`0x140F13E90`):
  - with no destination: state 2 (free agent, +0x13C low bits), a contract date at +0x138, slot 0 = invalid;
  - otherwise: `Team_Squad_AddPlayer` into the destination, state 0, wage +0x15C and contract +0x138 from the deal, then slot 0 = the destination.

  A loan goes through the same add, so slot 0 is the club holding the player, not the owner.
- `Player_SetTeamSlot` has more than 25 other callers (competition setup, regulation rebuilds, the youth and retirement paths among them); not read.

**Observed** (six dumps: probe 42 dumps 2, 8 and 39 (2021; dump 39 is 1 August, in the summer window), probe 45 dump 20 (30 December 2021), probe 47 dump 12 (2022), probe 51 dump 7 (29 January 2023, in the winter window)). Every record in use falls in exactly one of these groups, with no exception in any dump:

| Player | +0x12C | Count in edit42_39 / edit51_7 |
|---|---|---|
| in a club's ref list, not on loan | that club | 15,661 / 15,623 |
| in a club's ref list, on loan | the holding club | 407 / 400 |
| in no club's ref list (state 1 free, 2 free agent, 3 youth, 4 left) | `0xFFFFFFFF` | 1,221 / 1,266 |

+0x130 holds the national side for players in a national squad, else `0xFFFFFFFF` (+0x134 not examined). So +0x12C is updated at the moment of every move, including inside windows.

**Expected invariant** (recovered and observed): for every record in use, +0x12C is the handle of the club whose squad holds the player, or invalid when no club does. National and exhibition sides do not touch slot 0.

**Model mutation paths that should set it, but do not:**
- `roster_remove` / `roster_add` (`src/game/ml/squad.h`), called from:
  - `apply_deals` (`ml_day.cpp:2250-2252`);
  - loan returns (2376-2377, 2397);
  - regen placement (2603, 2655, 2847);
  - winter leavers (2711);
  - contract expiry (2068).
- The transfer model's free signings and releases go through the same calls.

The drift grows each season because only the loader writes `team0`.

**Effect today:** `player_event_candidates` (`ml_day.cpp:157`) gates the daily player-event roll on `team0 == user club`. Players who joined the user club are left out; players who left it, or were released, stay in. Replays are unaffected (no move happens before the read). Free runs with the event roll on (`MlOptions::player_events`) use a wrong candidate list.

**Smallest correction:** in `roster_add` / `roster_remove`, set `team0` for club teams only (`is_club_team`). Add sets the team's handle; remove sets `0xFFFFFFFF`. The national squads and the exhibition side must not set it, matching the game's separate slot 1 and the observation that exhibition players keep their club. The helpers take a `Team&` and the player index; they need the `Player` too, so the signature gains the world or the player record. Free-run results change wherever the player-event roll runs; the audit runs it only if `player_events` is set, so its metrics are expected to stay identical (to be confirmed).

**Tests:**
- a hard invariant in the audit: `dup_player_12c_differs_from_roster_club == 0`, extended to "clubless implies invalid";
- the same check on every game dump in `ml_consistency` (it holds today: 0 in six dumps);
- a `squad` unit case: move, loan and release.

## 3. `Team::squad` (team +0x14C refs) and `Team::roster`

**Recovered and observed: one storage.** Both fields are decoded from the same game data, the team's 40 refs at +0x14C with the count at +0x424 bits 16-22 (`editdata.cpp:183-190`):
- `roster` keeps the index part;
- `squad` keeps the raw ref, compacted as `index | id << 16`.

The ref's high dword is the PlayerRecord +0x30 id (observed: 18,437 of 18,437 refs in edit42_39). The game's squad add and remove (`Team_Squad_AddPlayer` 0x141571EC0, `Team_Squad_RemoveRef` 0x141268AE0; read 2026-11-18 and ported in `squad.h`) write exactly this list, so in the game the "roster" and the "squad refs" cannot differ. `dup_club_squad_refs_differ_from_roster` is 0 in every game dump checked.

**Model:** `roster_add` / `roster_remove` port the game's list edit on `roster` and never touch `squad`. Once a club's roster changes, its refs describe the loaded squad forever.

**Readers of the stale copy:**
- `squad_slots` (`src/game/ml/renewal.cpp:47-60`, the CPU contract renewal): uses the refs when their non-null count equals the roster size. A club that lost one player and gained one keeps the count, so renewal then walks the departed player, misses the new one, and maps slots through `tm.slots` with indices from the old list. How often this happens in the five-season run was not measured.
- `manager_input` (`ml_day.cpp:166-188`, PlayerEvent_Manager lists for event types 8, 9 and 13): reads the user club's refs through `slots`, which `squad.h` renumbers against the roster. After any user roster change the slot-to-player mapping is wrong. Replays are unaffected; free runs with the event roll are.

**Expected invariant** (recovered): the squad refs are the roster in order, each ref = index | record +0x30 id.

**Smallest correction.** Make `roster` the only storage and form the refs from it when needed: `ref = index | id30 << 16`. This needs the record's +0x30 id, which the model does not keep today: a new `Player` field read at load. That removes `Team::squad` instead of syncing a second list. Behaviour changes:
- `squad_slots` always gets the true current squad;
- the renewal's slot mapping becomes consistent;
- free-run metrics will change (renewals), which is the purpose. It must be reported, not hidden.

**Regen ids (observed, settled):** a record reset at the season switch keeps its +0x30 id: 758 of 758 reset records (probe 42 dumps 7 to 8, 30 June to 1 July 2021) and 816 of 816 (probe 47 dumps 11 to 12, 2022); no record was freed or newly used across either switch. The id belongs to the record, not to the person. So the id can be read once at load and never changes in the model, and refs formed as `index | id << 16` stay exact through regens. A consequence the manager lists inherit from the game: a regen's refs equal his predecessor's.

**Tests:**
- hard audit invariant `dup_club_squad_refs_differ_from_roster == 0` (trivially true once there is one storage);
- `ml_consistency`: refs formed from the model's roster equal the game's refs on every dump pair where no move happens;
- a renewal regression on a club that lost one and gained one player.

## 4. Regression protection added before any fix

`tests/game/world_state.h` serialises every field of `World` (players, development records, teams, matches, finance, competitions, calendar and the rest) in a fixed order. It hashes each component (FNV-1a 64) and records the generator state. `static_assert`s on the struct sizes stop the build when a field is added without being serialised.

`ml_audit_test` writes the hashes at every stage with `PES_AUDIT_STATE=<file>`: start, every 1 October, 1 February, season end and season build. The default output is unchanged.

Baseline: five seasons, seed 0, start `probe38/edit38_1.bin` (current code, commit 3099cae plus this test-only change). 20 stages × 10 lines (8 components, `all`, `rng`). Two runs gave byte-identical files (`private-reference/remediation/state5_seed0_run1.tsv`, SHA-256 `3008f04c5416987b5286fee6433197f3cdfc4e7529e11c80ea444f5517a76190`), and the audit metrics stayed byte-identical to step 4's.

Any change meant to be behaviour-preserving (the `set_morale` fix, the `run_day` extraction) must reproduce this file exactly. A behaviour-changing fix (team0, squad refs) shows which components changed at which stage.

## 5. Proposed order (awaiting authorisation)

1. `set_morale` at `ml_day.cpp:933`. Snapshot must stay identical except the `players` component (the packed copy).
2. (Done: regens keep the +0x30 id, section 3.)
3. `team0` in the squad helpers, club teams only (section 2), with its invariant made hard.
4. One storage for the squad refs (section 3), with the renewal regression test. Expected to change free-run results; reported separately.
