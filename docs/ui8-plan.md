# UI-8: settings, options and the start of the game

Roadmap: `docs/interface-audit.md` section 7, rows UI-A10, UI-A11, UI-A12 (start); the former row UI-A15 is done. Written on 1 January 2027, branch `ui-8` on top of `ui-7`.

## 1. Accepted when

1. Every row of "System Settings" and "Options" opens the page the original has, with its texts, values and limits.
2. First values equal those of the original with a fresh system file (read off the running original on 1 January 2027).
3. Values survive a restart. They are written when the original writes them: on leaving "System Settings", by "Save System Data", at the end of the first start, and with a saved career.
4. A value that has an effect here already has it: theme and language. A value whose effect belongs to the match, the 3D picture or the sound is stored and handed out by one typed structure; the page does not pretend an effect, and the register names the milestone that gives it one.
5. The first start runs as in the original: title, language, control type, keys, brightness, the notice about saving, then the main menu with its words of welcome. Later starts: title, main menu.
6. Entries that need Konami's servers answer as the original does without a connection, and the program never opens a connection.
7. Pages are compared with captures of the running original (places of all parts, words, colours).
8. Careers and reference records do not change.
9. Play test by the user.

## 2. What the original does (seen 1 January 2027 in the lab copy, English)

| Page | Rows and first values |
|---|---|
| Theme Settings | Default (on), five club themes: Arsenal, Manchester United, Juventus, FC Barcelona, Bayern München; picture and colours of the main menu only, the other pages keep theirs; a mark "new" on the row until it has been visited |
| Advanced Camera Settings | Offline Modes Stadium, Offline Co-op Stadium, Online Modes, Online Co-op Dynamic Wide, Become a Legend Vertical, Team Play Lobby Dynamic Wide, Spectate Live Broadcast; each opens a page with eleven types in a ring and a preview; Zoom, Height, Angle shown, not changeable here |
| Match Screen Settings | Radar Bottom, Name Plate On, both dots Default, Power Gauge On, Cursor On, Stamina Off, Time/Score On, opponent names Off, Cursor Type User Name, Set Piece Guides On |
| Audio Settings | seven volumes, 15 of 15 |
| Game Speed Settings | 0 of -2 to 2 |
| Brightness Settings | contrast 50, brightness 50, by ones |
| Video Settings | sixteen rows (values of the lab machine) |
| Controller Vibration, Official Competition | On; Off |
| Options | Personal Presets (32 users, 14 rows), Soundtrack (two lists of 24 titles), VS COM Record (28 rows), Credits (rolling), Data Version, Save System Data |

## 3. Closing (1 January 2027)

The user's play test was completed (eight tasks, `docs/playtests.md`), pass s164b on `c3bcaa39` is green, and the user approved the merge within the stage's defined scope: pages, first values, limits, stored values, the order of the start. **Not accepted as implemented: every setting without effect** (UI-A10), and by the user's own observation **brightness and contrast**, whose bars change neither the preview nor the picture (UI-A18).
