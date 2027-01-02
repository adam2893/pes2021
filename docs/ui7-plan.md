# UI-7: mods

Roadmap: `docs/ui-study-2026-12-28.md` section 7; rules of compatibility: guide 9.3, 10.6 and 11. Written on 1 January 2027, branch `ui-7`. Estimate of the study: 4 to 6 hours.

## 1. Accepted when

1. Without mods nothing changes: same files, same order, same careers, same pictures (full pass and the picture tests).
2. A layout, a font, a texture and a language text from real community files are used after their folder has been put into the mods folder. No file is converted and the installation is not written to (checksums before and after).
3. The order of mods is fixed by one text file, and the same folder gives the same result on every computer.
4. Each file that two mods bring is reported with the mod that wins. Mods with a missing requirement are left out and reported.
5. What the program cannot use (Lua modules, libraries, unknown folders, damaged files) is reported and skipped, never fatal. A damaged file of the presentation gives way to the game's own. A damaged file of the database stops the career with a message that names the mod.
6. All parts of one run that read game files for the user see the same mods: menus, career, names, creation of a career.
7. Headless comparisons with captures never see mods.
8. The precedence of game data, mods, edit data and saved careers is written down (section 4). Its open parts must be settled before UI-12.
9. A description for modders exists (`docs/modding.md`). Compatibility is stated only for what has been tried.
10. The user turns real mods on and off and sees the result.

## 2. How the original orders its archives

Read in the program (static, probable; FINDINGS "UI-7"): archives of the Data folder are bound in a fixed list, `dt00`, `dt81_000`, `dt10` to `dt20`, `dt30` to `dt44`, `dt70`, `dt90`. The archives of the `download` folder follow in the order of the rows of `DpFileList.bin`, with a higher priority. Within the same priority the archive bound last is searched first. Checked against the tables of contents of all archives: 83,380 paths, every one of the paths that lie in several archives is served by the archive the original would take.

Ours, before and after this stage:

| Point | Original | Ours |
|---|---|---|
| Data folder | fixed list, the later one wins | by file name, the later one wins: equal for every archive that is installed |
| `dt00_4K`, `dt11_4K` | bound only on a display of at least 3840 x 2160, then above the plain ones | always below the plain ones, so they never win: equal to the original on a smaller display; the larger one belongs to UI-15 |
| `dt81_000`, `dt90` | near the beginning; at the lowest priority | not in this installation |
| `download` folder | only archives of the list, in its order | now the same; without a readable list every archive, by name |

## 3. Design

- **Place.** The folder `mods` inside the folder of the careers, or the folder named by `--mods`. No folder: no mods.
- **Order.** `mods.txt` in that folder, one folder name per line, the first line wins, as with the lines `cpk.root` of Sider. Folders that are not listed are off. Without the file every folder is on, in the order of the names, the first name wins.
- **A mod** is a folder that holds game files in the game's own folders (`common/…`, `eng/…`), or archives (`*.cpk`), or an addition to Sider as it is distributed (`sider.ini` with its `cpk.root` lines, or a folder `livecpk`). An optional `mod.ini` gives name, version, requirements and roots.
- **Inside a mod** loose files win over archives, as with Sider; archives follow `DpFileList.bin` if the mod has one, otherwise their names.
- **Names of files** are compared without regard to capital letters, as on Windows. In the game's list no two paths differ only in capitals (83,380 paths checked).
- **The file system** (`src/engine/vfs`) gets folders beside archives. The one rule "the last one mounted wins" stays; mods are mounted from the lowest to the highest. The game's own version stays readable for the fallback.
- **Report.** `mods-report.txt` in the mods folder, a short form in the terminal, and `--check-mods` for a run without a window.

Left out on purpose: Lua modules of Sider, memory patches, libraries, changed programs (study, section 5); a page for choosing mods, because the original has none; conversion of formats; the temporary views of a match (they belong to the match-engine session until its slice C is merged).

## 4. Precedence of data

The order from weakest to strongest. "Settled" means built or read in the original; "proposed" must be confirmed before UI-12.

| Layer | What it holds | State |
|---|---|---|
| 1. Archives of the Data folder | everything | settled |
| 2. Archives of the `download` folder | updates; 30,000 players and teams, texts | settled |
| 3. Mods, lowest to highest | any file of layers 1 and 2, whole files only | settled in this stage |
| 4. Edit data | whole records of players, teams, managers, competitions, stadiums, squads, kits, leagues and game plans | the original's order is read (below); the order for ours is proposed and waits for the user's approval before UI-12 |
| 5. The saved career | what the career copied or changed since its first day | the original's rule is read (below); ours partly settled |

**What the original does** (2 January 2027; program for Windows, static reading with one decompiler, confidence probable; the contents of the file confirmed from real files; the addresses are in the working notes of UI-12):

- It reads the database files again and then lays the edit file over them. The result is one set of records in memory, used by every mode.
- The edit file holds nine lists. A record in it replaces every value of the record in the database, whether that value was edited or not. Names are the exception: they are taken only when they are marked as edited or the database has none. Players and managers that the database does not know are made new when the file marks them as created.
- Players and kits stand in the file only once they were edited; teams, managers, competitions, stadiums, squads, leagues and game plans stand in it completely from the day it is made (3 January 2027, read from two real files of the running game, one before and one after a known edit; confirmed for these two). So a mod goes on acting on players that were never edited, but no longer on teams, squads and the other complete lists.
- A team in the file gets the squad of the file; a team that is not in it keeps the squad of the database, and with it that of a mod.
- Loading a career brings back its own teams, competitions and managers whole. Players are joined: abilities, positions and skills come from the career, names, appearance and age from the database and edit data of today. A player that no longer exists gets a stand-in name, and the career opens.

**Proposed for ours:** the same order, 1 to 5 as in the table. Edit data becomes one more layer above the mods, which changes the tables that layers 1 to 3 give, so that every mode sees it through the reading code that exists. Recommended: it keeps only the values that were really changed, for every list, so that a mod goes on acting on all the rest; without mods both ways give the same game. The user chooses. A career keeps the teams, competitions and managers of its first day; new names and looks reach it.

Rules that follow:

- A mod replaces a whole database table, never single rows. Two mods that change players cannot be merged by the file system; the report shows the conflict. Edit data is the layer for single values.
- A career copies values from layers 1 to 4 on the day it begins. Later changes of those layers do not reach the copied values. What is read from the database each time (names, pictures, grounds) follows the mods of the day. Which value belongs to which group is listed before UI-12 from the code and from the original's own rule for edit data in a running career.
- A career that was begun with other database files than those of today can refer to players or teams that no longer exist. It must open without a crash, as the original does; a warning is proposed for UI-12 together with edit data.

## 5. Proof files

| Kind | Community file | Replaces |
|---|---|---|
| layout | handball modification v0.21: `common/menu/general/matchMenuSettingList.bin` | the same path in `dt11` |
| texture | The Gaffer's regenerated faces, `common/render/symbol/player/…dds`; faces of Football Life | player pictures |
| font | Football Life, `common/menu/font/ext_fnt.bin` | the same path in the game |
| language | Football Life, `<language>/string/all.str` | the same path in `dt80` |

## 6. Tried

On 1 January 2027 with the files as their makers distribute them, in `private-reference/ui7/mods-real`. Test `mods_files` repeats the first five rows; it needs the game and that folder.

| Mod | What was tried | Result |
|---|---|---|
| handball modification v0.21, layout of "Match Settings" | read, shown beside the game's own (`ui_screen movie`) | **works as a layout:** the tree equals the game's own except for one added row, the tenth. **No page uses it yet** ("Match Settings" comes with UI-10). Its two modules are not run, so the mod as a whole does not work |
| The Gaffer, regenerated faces | 90 pictures read through the file system | read; **shown** only for a player with such a number, which the modules of that mod would create. They are not run |
| Football Life 2027, pictures | 94 pictures read | read; shown where the pages show players and clubs |
| Football Life 2027, font and texts | all fonts compared letter by letter, texts of 256 groups | 51 letters are drawn otherwise or new, 273 texts differ; both used by the menus |
| damaged files (cut off, overwritten, empty) of a layout, a font, the texts, the shared parts and the main menu | start of the menus | the game's own are used and each file is named |
| Football Life 2027, database | a career with Anderlecht from the beginning to 1 August | begins and runs, with the players and clubs of that database. Not tried: a whole season |
| a career begun with a mod, opened without it, and the other way round | opened and continued | opens; players who are missing in today's database are shown by number, and a note says how many |
| "Winning Eleven & Japan Menu Mod" by Eduardo Lleite, a mod for Sider (chosen and tried by the user) | put into the mods folder and used in the menus | works without any change to its files (the user's word, 1 January 2027) |
| layouts of a controls addition for SmokePatch (sides, keys) | read | read; their pages do not exist here yet |

Three forms occur in files of the community that the game's own files do not use, and are read now: pictures in the older compression DXT1 and DXT5 and without compression (the game's own: BC7); pictures inside the game's "WESYS" wrapper with another second byte; a layout whose numbers are stored with the smallest byte first.

**Not tried, therefore not claimed:** other mods; kits, stadiums, models, sounds (nothing shows them yet); a mod that consists only of archives from the community (the form itself is tested with made archives).

## 7. Open

Rows UI-M1 to UI-M5 of `docs/s1b-obligations.md`.

## 8. Closing (1 January 2027)

The user's play test passed (seven tasks, `docs/playtests.md`), pass s163a on `40a320b1` is green, and the user approved the merge. **Accepted is the use of files from folders beside the game**, for the pages that exist. Not accepted and still open: Lua modules (UI-M3) and libraries (`.dll`), which are named and not run; models, kits, stadiums and other graphics, and sounds (UI-M5, with the graphics milestone and AU); the views of a match (UI-M1); flow files (UI-M2); a career with the database of another day (UI-M4). One mod of Sider that works is no statement about others.
