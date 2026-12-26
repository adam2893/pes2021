# Tests by a person

Every major milestone is tried by the user where practical (guide 18.15). One entry per test: written before it with tasks and placeholders, completed after it with the verdict. Newest first.

**Four verdicts, kept apart:** automated correctness, fidelity to the original, integration, play. A finding is first repeated, then compared with the original. What equals the original stays; what does not is a fault, and gets a regression test where practical.

| Finding class | Meaning |
|---|---|
| fault | differs from the original, or breaks; repaired, with a test where practical |
| as in the original | unexpected but the same in PES 2021; stays |
| handling | our program, not the game (a command, a text, a view) |
| placeholder | known stand-in, register section 10 |

## S2 package B: a career by typed commands (planned)

- **Milestone:** closes with this test (`docs/s1-assessment-2026-12-26.md` 6.2, B, criterion 3). Commands: `docs/career-program.md`.
- **Build:** tag `s2b-playtest`; start it with `sh ~/Documents/pes2021/private-reference/playtest/s2b/play.sh` (saves and logs lie beside it in `saves/`). It stays as it is while the project goes on.
- **Task:** create a career and play it from the start of the season to the winter transfer window, without help from the source code. On the way: read the squad and one player, search for a player, buy or loan one, answer an offer for one of yours, renew a contract, answer a scene, set training and one scout, save, leave the program and carry on.
- **Look at:** does every command do what its text says; is a refusal understandable; do table, news, finances and squad fit together after matches and transfers; what feels unlike PES 2021.
- **Placeholder in it:** PH-1, your matches are simulated.
- **Known before the test, no need to report:** in this build your squad's morale moves only by your answers in scenes, not by matches or by the month. Players you leave out stay content. Since 27 December 2026 the project itself follows the original's rule (`docs/s2e-approval.md`); the test build keeps the old one. A career saved in the test build loads in the newer program and goes on with the new rules.
- **Repeat a session of this test only with this build.** Its logs fit the career rules of tag `s2b-playtest`; with a newer program the same commands give another career.
- **Notes while playing:** a line beginning with `#` goes into the log of the session; the logs lie beside the saves and repeat the session exactly.
- **Verdict:** open.
