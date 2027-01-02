# UI-12: Edit, data

Roadmap: `docs/interface-audit.md` section 7. Branch `ui-12`, begun on 3 January 2027 on top of `menu-audio`. Register rows: UI-A7, UI-A9, UI-P11 (Save Team Data), UI-M4. Looks (UI-A8) belong to UI-15.

**State: only the reader of the original's edit file is built (part B). Nothing of it is used by the program yet. The layer (part A) and the pages wait for the user's decisions in section 5.**

## 1. Accepted when

1. "Edit" opens from the main menu with the question of the first visit, and leads by buttons to every page of the stage and back, with the automatic saving on leaving.
2. A change is seen in every mode that begins afterwards: single match, League, Cup, new career, database pages. In a running career it is seen where the original shows it (section 3).
3. The installation and the mods are never written to. Edit data is a file of ours in the folder of the saves, with a version; a damaged one is refused with a message and the game starts without it.
4. An edit file of the original is read, and its players, teams, managers, competitions, stadiums, squads, leagues and game plans arrive in ours. What it holds for looks is kept unread for UI-15, not thrown away. Writing one is not claimed.
5. Limits are those of the original's field tables, not chosen by us.
6. Without edit data nothing changes: reference careers stay identical.
7. Transfers and national squads keep the original's refusals (size of a squad, goalkeepers, number of squads a player is in).
8. A changed structure of competitions works in League, Cup and a new career, or is refused where the original refuses it.
9. Pages are compared with captures of the running original. Import and export are tried with real files that other people made.
10. Full pass green, play test by the user, the user's word for the merge.

## 2. Parts, in this order

| Part | Content | State |
|---|---|---|
| A | The layer: edit data above the mods; our file; loading at start; a career keeps its first day | waits for decisions 1 and 2 |
| B | Reader of the original's edit file | **built** (`src/engine/formats/editfile/`), tested on two real files; not yet used by the program; the source of the key is open (decision 3) |
| C | Edit menu, save, load, first visit | open; 12 pages |
| D | Players: name, basic settings, positions, abilities, skills, style, copy | open; about 35 pages |
| E | Teams: name, colours, manager, numbers, game plan, rivals, partners; managers | open; game plan and numbers exist as career pages |
| F | Transfer, national squads | open; squad lists exist |
| G | Competitions, their structure, stadium names | open |
| H | Import and export, pictures | open; needs files other people share |

Used again: squad lists, player card, game plan, number pages, competition lists, text entry and the save dialogs of UI-4 to UI-11. New: a page with many number fields of a player, the choice of colours, the choice of positions on a pitch.

## 3. What a career keeps and what it reads anew (UI-M4)

Ours from the code of this branch; the original's from static reading (Windows, one decompiler, probable).

| Values | Original | Ours | Same? |
|---|---|---|---|
| Players: abilities, positions, skills, style, growth, contract, condition | the career's | the career's (`World::players`) | yes |
| Players: names | today's | today's (`CareerNames`) | yes |
| Players: foot, height, weight, ways of running and kicking, celebration | today's | today's (`DevelopmentTables::fixed_fields`, 14 fields) | yes |
| Players: age, nationality, home club | the career's (today's age is only kept beside it, for the stored value) | the career's | yes |
| Players: the number a player wants to keep | in no save; lost on loading | the same (FINDINGS 2026-12-31) | yes |
| Players that no longer exist | a stand-in name | shown by number, counted in a note | differs, no crash in either |
| Teams: squad, numbers, game plan, manager, budget | the career's | the career's | yes |
| Teams: name, country, home stadium | the career's (the whole team record is in the save) | name today's; country and stadium the career's | **name differs** |
| Managers: name | the career's (the whole record) | today's | **differs** |
| Competitions: teams, rules, dates | the career's | the career's | yes |
| Competitions: name | the career's (the whole regulation record) | today's | **differs** |
| Stadiums: name | not read | today's | open |
| Rivalries, weather of a ground, rules for cards, countries of scouts | not read | read from the files at every start | open |
| Kits, colours, badges, faces | today's | today's | yes |

The three that differ can only be seen once teams, managers or competitions can be renamed, by edit data or by a mod that changes their table. Part A repairs them: the save keeps what edit data said about teams, managers and competitions on the first day, and the career is opened with that; names, looks and the 14 fields of players come from today's.

## 4. How the layer is meant to work (part A, proposed)

Every table of the database is read through the virtual file system (`common/etc/pesdb/<Table>.bin`, checked on 3 January 2027: 12 files of the program read them, none goes around it). Edit data is therefore one more source above the mods: it takes the table that the layers below give, puts the changed values in, and hands on the result. No mode needs code of its own, and without edit data the files below are handed on untouched.

## 5. Decisions for the user

1. **Order of the data:** files of the game, updates, mods, edit data, the career's own copy (`docs/ui7-plan.md` section 4). It is the original's order.
2. **What an edited record takes over:** (a) the whole record, as the original does; (b) only the values that were changed. **Recommended: (b).** Without mods both give the same game: in the real unedited file every record compared equals the game's own tables, and the one edited player differs from them in the one edited value out of 107. With mods, (a) would undo a mod for every team from the first edit on, because the original writes all teams, squads and plans into its file.
3. **Where the key of the original's saves comes from.** They are encrypted with one key for all users. It is public in community tools, but it does not stand openly in the game's program. Either the user puts a small key file into the folder of the saves, or our program brings the key with it. Only the reading of original edit files depends on it. **Recommended: the key file**, as nothing of the original then goes into our program; it can be changed later.

## 6. Open

- Refusals known from the game's texts (186 messages of Edit read on 3 January 2027; which page shows which is not read): a team keeps at least 16 players, 23 in the message for the other kind of team (probably national teams); the nationality of a player registered to a national team cannot be changed back; at most 160 new players and 9,999 changed looks; file names of letters, figures, dashes and underscores. None speaks of an edit refused because a career, League or Cup exists; only the clubs of the three leagues for own teams are fixed when a career begins.
- A transfer made in Edit and a running career: the career brings its own squads, so no effect is expected; to be seen once in the original.
- 160 places for players made new; 21 managers of the file have no row in the game's table.
- Colours of a team equal the game's colour table for about three of four teams; where the others come from is not known (UI-15).
- After two edits, 59 further teams changed one mark each and 8 kits of other teams were in the file: not explained.

## 7. Cross-platform coverage

The PS4 reference has no pair for the classes that load, save and manage edit data (status unresolved), so the reading is Windows only. The file format is confirmed by data: two files written by the running game.
