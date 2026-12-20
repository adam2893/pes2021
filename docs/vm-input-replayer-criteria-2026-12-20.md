# VM input replayer (criteria, session 138, 2026-12-20; user decision "Session 138 external review")

Purpose: run long VM simulation legs (rows 13 and 28 first) without the user pressing Proceed. Idea source: prospero-win
`src/pw_script_input.h` (LGPL-2.1+, read only; `docs/external-reference-2026-12-20.md`). Our own code; nothing copied.

## Design (to confirm by a VM test before first capture use)

- **Tool:** `src/tools/vm/replay_input.ps1` (PowerShell with an inline C# `SendInput` wrapper; no driver, no install). Runs on the VM in
  the user's interactive session through a scheduled task, as the probes start the game (`schtasks /run`), because `SendInput` reaches
  only the interactive desktop. Never writes game memory, files or the game folder.
- **Script format** (one event per line, `#` comments): `<ms> key <VK> <1|0>`, `<ms> tap <VK> [hold_ms]`, `<ms> wait <seconds>`,
  `on <regex>` (block until the regex appears in the watched log), `repeat <n> { ... }`, `until <regex>` (stop the enclosing repeat when the
  regex appears). Times are relative to the previous line; never negative.
- **Trigger:** the watched file is the cdb probe log (`out*/run*.txt`), tailed by position, so a breakpoint's printed line (for example the
  day step's date) starts, paces or ends a leg. A memory condition is expressed by making the cdb script print a marker line.
- **Focus guard:** an event is sent only while the game window (process `PES2021`) is in the foreground; otherwise the replayer waits
  and logs it. Keyboard only (PES 2021 menus accept keyboard); virtual XInput (needs a driver) is out of scope unless keyboard fails.
- **Safety:** a stop file (`replay.stop`), a maximum run time, and a maximum event count end the run; every sent event and every trigger
  match is logged with a timestamp to `replay_<tag>.log` next to the probe output. It never saves the game unless the script names that
  key sequence explicitly, and probe stage scripts keep their MD5 save backups.

## Session 139 direction (user decision "Session 139 direction")

- **Reusable infrastructure:** the replayer and its grammar live in `src/tools/vm/` as a general tool (with a Mac-side parser test);
  each probe or leg has its own script in its probe folder. No probe-specific logic in the tool.
- **State verification and unexpected dialogues come from game state, not the screen:** the leg's cdb script prints marker lines (the
  date at each day step, a break on the dialogue / message posters, any expected state); every input step names the marker it waits for
  (`expect <regex> within <s>`). An unexpected marker (an `abort_on <regex>` list, e.g. a dialogue poster), a missing expected marker at
  its timeout, or a focus loss beyond its timeout stops the run.
- **Failure handling = safe stop:** on any stop the tool sends no further input, writes a structured record (JSON lines: time, step,
  expected, observed, reason) and leaves the game for the stage script's MD5 save check. No automatic retry or skip that continues into a
  capture; a rerun is a new, logged run.
- **Explicit stopping conditions:** `until` markers, maximum run time, maximum events, stop file; each run's log ends with its stop reason.

## Acceptance criteria

- R1 Parser unit test (Mac, `tests/tools/replay_input_parse_test.py` against the same grammar file): valid lines, comments, nested
  repeat / until, and rejection of negative or unknown lines with the line number.
- R2 VM dry run: with Notepad focused, a script types a known string; the log matches the script event for event.
- R3 Trigger test: a cdb run on the game prints a marker; the replayer starts within 1 s of the marker line and logs the match.
- R4 Game test (user present once): from the 29/8/2022 save, the replayer advances the calendar by Proceed for 10 days, stops on the
  `until` date line, and the save files' MD5 equal the backup afterwards (no save).
- R5 Focus guard: with another window focused, no key is sent (log shows the wait); past its timeout the run stops with that reason.
- R6 Mismatch stop: a script expecting a marker that never comes stops at the timeout with a structured record; an `abort_on` marker
  stops at once; in neither case is another input sent.
- First capture use (rows 13 / 28) only after R1-R6 pass; each leg's script and log go to the probe folder.

## Status (session 139): on hold (user decision "Session 139 replayer")

- Built: `src/tools/vm/replay_input.ps1` (grammar extended with `quiet <regex> <s> within <t>`: wait until the marker stops, the game
  paused), VM self-test `src/tools/vm/selftest/`. R1 pass (ctest replay_input_parse). R2 pass (Notepad file "hello139", 22 events =
  script). R3 pass (marker match 750 ms after the log write on a cold start; 56 ms on the warm path in R4 try 2). R5 pass. R6 pass
  (timeout and abort_on stops, 0 events). Stop file pass (ended R4 try 1, 0 events).
- R4 open (three tries, saves MD5-equal to the backup after each): try 1 a `;` in a cdb `$$` comment froze the game at the first day
  step; try 2 the cdb console held the foreground (fix: cdb in its own minimized console); try 3 the ENTER after the first pause hit a
  match day's cutscene, no day step within 30 s, safe stop. Resume needs the match-day key flow and markers for match start / end and
  the message posters. Notes: `private-reference/replay139/notes.md`.

## S2 items approved in the same decision (recorded for the S2 milestone, not S1b work)

- OS-services checklist for the platform layer (prospero-win's service inventory and SP-FL-27's DLL override list as the list to check
  against).
- Async-signal-safe crash line for the Mac host (own code).
- Sider load order (in-process, after the game window exists, after dinput8 mods; SP-FL-27 `sider_loader/version.c`) as evidence for the
  mod-compatibility tier 3 documentation.

## Not used

The user has a jailbroken PS5 available (2026-12-20). No current task needs it; a native PS5 build stays deferred until after the UI and
renderer milestones.
