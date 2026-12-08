# Baseline proposal C27: A7 stage 2b, user-club renewal requests (session 101, 2026-12-08)

**Status: awaiting user approval. C26b stays authoritative. T7 stays disabled and unpromoted.**

Branch `a7-stage2b-renewals-r2` (cb46413, on master 2c19ed5's parent bd2852a + 3 commits).
Criteria: `docs/a7-renewals-criteria-2026-12-08.md`.
Gate log: `private-reference/remediation/run_s101.log`.

## What changes

The user club's renewal requests on 1 January (calendar event 6) and their automatic acceptance on 31 August / 31 January (events 5
and 8). The acceptance writes the new contract end and wage to the player record the same day. The library option is
`MlOptions::user_renewals`; the audit turns it on by default, and `PES_AUDIT_NO_RENEWALS=1` switches it off. On promotion, the library
default flips to on and save v17 becomes the baseline. The only new draws come from the creator: 4 x Below(100) per request plus one
Below(10) per option hit. The player's answer takes no draw.

## Evidence (game vs internal)

- **Game, exact:**
  - The creator draw count and the generator state after each of the 4 probe-95 requests (`user_renewal_test` V1) and the 4 probe-97
    requests (V1b).
  - Candidate selection and the counts (4, 3) on the probe 95 dump, and (2, 3) on the probe 51 dump.
  - End dates p302 2028-08-31, p14051 2024-08-31 and p296 2025-08-31.
  - The answer round {2, 1 Jan, 31 Jan} with no draw (probe 97), and acceptance and application on 31 January (probes 95, 51, 97).
- **Game via oracle:** the game's four option-probability functions run on the probe 95 dump; they found the kind-2 line gate.
- **Static (probable):** the wage written on acceptance, record +0x144 bit 30 (not held), and the score parts. The 12 candidate
  scores (probe 95 / 51) are printed by `user_renewal_test`.
- **Internal tests:** `user_renewal_unit` covers boundaries, skips, the gate fields, persistence, and save/resume across 1 Jan, 15 Jan
  and 31 Jan.

## Gates (worktree build-opt, asserts on)

| Run | ctest | Standard audit | Idle audit |
|---|---|---|---|
| s101r (renewals on) vs c26b | 136/136, 0 skipped | METRICS / LOG / STATE / STEPS SAME | differs (attributed below), exit 0 |
| s101roff (renewals on, scouting off) vs c26boff | 136/136 | all SAME | differs, **exit 4** (see below) |
| s101n (renewals off) vs c26b | 136/136 | LOG / STATE / STEPS SAME; METRICS only adds `run.renewals 0` | IDLE LOG / STATE SAME; METRICS only adds `run.renewals 0` |

- The standard audit clears the user flag, so it has no user club and no requests. SAME is the expected result, not a gap.
- s101n shows that the code is C26b-equivalent with the option off.

## Attribution of the idle-audit differences

- **First divergence:** the first 1 January of the run (2022-01-01; the audit starts 2021-03-16), with the creator draws of the
  requests. Every later idle difference follows from those draws, from the renewed contracts, or from both. Individual attribution of
  the downstream metric changes is not attempted. The same convention applied at C26a and C26b.
- **Renewed contracts keep user players on the roster:**

  | February snapshot | s101r rostered | c26b rostered | s101roff rostered | c26boff rostered |
  |---|---|---|---|---|
  | 2022-02-07 | 16026 | 16021 | 16034 | 16022 |
  | 2023-02-07 | 15999 | 15981 | 16000 | 15992 |
  | 2024-02-07 | 16065 | 16005 | 16032 | n/a in the summary |

- **Invariants, scouting on:**
  - C26b reaches `club_roster_below_11` / `user_club_roster_below_11` on 2023-10-03, with played and unplayed records whose side has
    fewer than 11 players (regs 17, 23, 108, ...).
  - With renewals, none of these occur. Only `club_roster_below_18` / `user_club_roster_below_18` remain, from 2024-10-03 (1 club, the
    user club).
- **New structural invariant, scouting off:** `dup_player_12c_set_without_club`, 1 record from 2023-02-07: p10286, age 16, slot 0 =
  CPU club 1218, roster 39. The cause is C26b code: `roster_add` (ml/squad.h) sets +0x12C even when `add_and_rebuild` refuses the
  append because the squad already holds 40 (Team_Squad_AddPlayer's 40 cap). This path is reached here only because the changed draw
  stream filled club 1218.
  - Not caused by renewal logic: the player is not a user player.
  - Whether the game behaves the same is not read. The caller that added a 16-year-old to a full club on 2023-02-07 is not identified.
  - This is a C26b residual that the new stream exposed. Proposed handling: track it and read the caller (S2), and do not suppress it.
    Promotion would carry one known structural failure in the scouting-off idle audit. Alternatively, fix the caller first, before
    promotion.

## Residuals carried

Criteria section 6:
- the gate field meanings;
- the writer of entry state 3;
- the readers of the handle set;
- record +0x144 bit 30;
- the offer value;
- option consumers;
- the probability path (not on the automatic path);
- the UI path;
- the tracker step on skipped calendar days;
- plus the `roster_add` slot-0 issue above.

## Decision needed

1. Promote C27 = C26b + A7 stage 2b (references s101r / s101roff, after a reproduction run), library default on, save v17. Or keep it
   off.
2. The scouting-off structural failure: accept it as a tracked residual for C27, or fix the 40-cap caller first.
