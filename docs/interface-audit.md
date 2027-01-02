# The original's offline interface against ours: audit and coverage register (begun 1 January 2027)

Asked for by the user before UI-7. Program: master `91a7d6b2` (UI-6 merged). Every page one by one: `docs/interface-audit.tsv` (667 rows), **kept up by hand as work goes on**: a stage changes the rows it closes and the numbers here in the same commit; `src/tools/interface_coverage.py --check` (part of the light checks) refuses lost pages, pages without a stage, register rows that do not exist and numbers that do not agree. The column `original` says whether the page was seen in the running original (`seen`), compared in its own stage (`in its stage`), or is known from files only.
**Roadmap approved on 1 January 2027** with conditions (section 7, `docs/user-decisions.md`).

## 1. Result

The interface is far from complete. Nearly all that works belongs to one mode, the Master League.

- The original's files name **667 offline pages**. **95** of them never come up in this version or need Konami's servers (section 6). **572 belong to the goal.**
- Of these 572, **187 work fully, 35 partly, 350 are missing** (after stage UI-11, accepted on 3 January 2027, with 185, 35 and 352, and with the sound of the menus, AU-1, which is built and not accepted; after UI-10 157, 29 and 386). A page whose values have no effect before the match engine counts as partly.
- Of the 438: **234 can be built now**; 98 depend on the match engine; 106 on graphics, animation or sound. Of those last two groups 43 pages can be shown before their effect exists; 22 of them, those of the settings, options and the first start, are built in UI-8.
- Whole modes that are missing: Local Match, Random Selection Match, Co-op, Versus, League, Cup, Training, Become a Legend, Edit. In the register they stood in half a sentence of PH-6 ("outside the present roadmap"). They have rows of their own now (UI-A1 to UI-A17).

**Correction of an earlier number.** The count of UI-6 ("100 of 185 pages full") covered the Master League only and was too good there as well: four pages counted as full and two as partly done are never created by the program. Counted as here, its 207 pages are: 96 full, 18 partly, 33 missing that can be read or built now, 20 waiting for the match, 8 for graphics or sound, 32 excluded.

## 2. How it was counted

- **Pages:** the original's flow files name every page and its exits. 1,243 of 2,158 files belong to online modes and are left out; of the other 915, 667 are pages and 248 are steps without a picture.
- **Does the program create the page?** Its tables of pages were compared with the files: 556 have a creator of their own, 18 share one, 33 are plain question windows, 60 have none.
- **Menu entries:** read from the program's menu tables (main menu, Master League, Become a Legend) and seen in the running original on 1 January: Local Match up to kick-off, League, Cup, Edit, System Settings, Options, Become a Legend up to its main menu, Random Selection Match up to the match menu.
- **Not seen running:** Versus, Co-op, Training, pause, half time, result pages, and most pages of Become a Legend behind its menu. They are classified from files and tables only (probable).
- **State of ours:** code, register and the play tests, not guessed from names.
- **Cross-platform note:** Windows files and program only; the layouts and flow files are the authority here, and no question needed the PS4 program.

**Classes.** *Full*: opens, shows and does what the original's page does. *Partly*: works, a named part is missing. *Not implemented*: nothing stands in the way. *Match engine*: the page's content or effect comes from a played match. *Graphics, animation, sound*: its content or effect is a 3D picture, a film or a sound. *Excluded*: with the reason.
**Missing what?** *Presentation*: the rules exist, the page or picture is missing. *Function*: the page could stand, the rule behind it is missing. *Both*.

| Part | Pages | Full | Partly | Not implemented | Match engine | Graphics, sound | Excluded |
|---|---|---|---|---|---|---|---|
| Master League (with the settings reached from it counted below) | 198 | 132 | 10 | 9 | 10 | 2 | 35 |
| Edit | 194 | | | 107 | | 86 | 1 |
| During and after a match, training | 66 | | | | 52 | 3 | 11 |
| System Settings, Options | 38 | 7 | 1 | | 15 | 5 | 10 |
| Become a Legend | 33 | | | 25 | | 3 | 5 |
| Local Match, match menu | 31 | 9 | 10 | | 6 | 1 | 5 |
| Main menu, title, first start | 25 | 3 | 4 | 4 | 2 | 2 | 10 |
| Cup | 21 | 12 | 3 |  | 3 |  | 3 |
| League | 19 | 13 | 3 |  | 3 |  |  |
| Shared pages | 18 | 5 | 3 | 3 | | 1 | 6 |
| Random Selection Match | 9 | 5 | 2 | | | 1 | 1 |
| Test pages of the makers | 8 | | | | | | 8 |
| Versus | 7 | | | | 7 | | |
| **Together** | **667** | **187** | **35** | **148** | **98** | **104** | **95** |

**Built is not accepted.** The column "built" of the table names the stage that built a page. A page counts as *verified* when its stage has a green full pass, and as *accepted* when the user has also passed the play test and given the word to merge. A page that works partly is accepted only as far as it goes; what is missing stays open under its register row. `src/tools/interface_coverage.py` prints the counts from this table:

| Stage | Full pass | Play test | Accepted |
|---|---|---|---|
| UI-1 to UI-6 | s162a | passed | 2027-01-01 |
| UI-7 | s163a | passed | 2027-01-01 |
| UI-8 | s164b | passed | 2027-01-01 |
| UI-9 | s165a, s166a | passed | 2027-01-02 |
| UI-10 | s167b, s168a | passed | 2027-01-02 |
| UI-11 | s169b | passed | 2027-01-03 |
| AU-1 | open | open | no |

## 3. Every menu entry

"Hours" are working hours of the development session, from the measured pace (section 7). "→" joins the stage that builds the page with the milestone that gives it its effect. "P" presentation, "F" function.

### 3.1 Main menu

| Path | Class | Missing | Register | Depends on | Stage | Hours |
|---|---|---|---|---|---|---|
| Kick Off > Local Match | partly (built in UI-10 up to kick-off and back) | F: effect of the settings; P: 3D figures, four tabs at Full Time | UI-A1 | match: stand-in PH-1 | UI-14, graphics | |
| Kick Off > Local Match (UEFA EURO 2020) | partly (built in UI-10) | as above | UI-A1 | as above | UI-14, graphics | |
| Kick Off > Co-op | not implemented | P: sides for several people. F: playing together | UI-A3 | match engine | UI-10 → UI-14 | 0.5 to 1 |
| Kick Off > Random Selection Match | partly (built in UI-10) | F: shirt numbers; P: the 3D scene after the draw | UI-A2 | match: PH-1 | graphics | |
| Kick Off > Versus | match engine | P and F: records between two users | UI-A3 | played matches | UI-14 | 1 to 2 |
| Kick Off > League > Continue, New, Load | built in UI-11 | section 3.4 | UI-A4 | match: PH-1 | UI-11 | done |
| Kick Off > Cup > Continue, New, Load | built in UI-11 | section 3.4 | UI-A5 | match: PH-1 | UI-11 | done |
| Kick Off > Training > Skills Training, Free Training | match engine | P and F: tasks, menu, pause | UI-A14 | ME slices D, E | UI-14 | 4 to 6 |
| Kick Off > Friendly Match Lobby, Team Play Lobby; the whole of eFootball; myClub; Featured Players; Statistics > Online Information, Online Stats, Live Updates | excluded | the original's offline answer is shown (UI-8) | - | none | | |
| Statistics > Replay Gallery | match engine | P and F: stored replays | UI-A17 | ME: E3 and F4; graphics | UI-15 | not estimated |
| Statistics > Legal and Privacy | excluded | cannot be chosen offline, in ours neither | - | none | | |
| Settings > Edit | not implemented | section 3.6 | UI-A7 to A9 | partly graphics | UI-12 | 23 to 34 |
| Settings > Apply Latest Live Update, Online Settings | excluded | the original's offline message is shown (UI-8) | - | none | | |
| Settings > System Settings, Options | every row opens; effects wait for match, graphics and sound | section 3.7 | UI-A10, A11 | as named there | UI-14, UI-15 | |
| Settings > Quit Game | full | | | | | |
| Master League > Continue, New, Load | full; the manager's figure is missing | P: 3D manager | UI-P12 | graphics | graphics | |
| Become a Legend > Continue, New, Load | not implemented | section 3.5 | UI-A6 | own match: ME | UI-13 | 24 to 38 |
| Before the main menu: company sign, title, questions of the first start (language, commands, brightness; no club, as the files had suggested) | partly | P: the film, the music, the rule that chooses the club of the title | UI-A12 | graphics, AU | UI-15 | |

### 3.2 Master League, its main menu

| Path | Class | Missing | Register | Depends on | Stage |
|---|---|---|---|---|---|
| The menu page itself | partly | P: 3D pictures of the news and the diary; stories that need the match engine | UI-P11, UI-P31 | pictures: graphics; ME | UI-9 |
| Advance Time > To Next Match; Proceed to Match in Coach Mode; Participant Settings | partly (menu, sides, weather; the match itself comes from the stand-in) | F: coach mode, several people, effect of the settings | UI-A1, UI-A3 | effect: ME | UI-14 |
| Advance Time > Next, Skip Match, Skip One Hour, Proceed To Next Season | partly | P: films before a first matchday, pictures of story scenes, two sounds of the calendar | UI-P12, P23, P30, PH-7 | graphics, AU | graphics |
| Team Management > Game Plan | partly | F: team spirit, heat map, marking an opponent | UI-P26, P28, P29 | S1b-M4; ME | next migration; UI-14 |
| Team Management > Negotiations | partly | P: a favourite player's figure | UI-P24 | graphics | UI-15 |
| Team Management > Training, Skill Training, Youth Team Training, Edit Player Number | full | | | | |
| Team Management > National Teams, Club Team | full | | | | |
| My Team Info > Schedule | full | | | | |
| My Team Info > Squad List, Player Status | partly | P and F: tactic pages, 3D player, bans | UI-P16 | S1b-M4; graphics; ME | next migration; UI-14 |
| My Team Info > Team Role List | full | | | | |
| My Team Info > Info on Entered Competitions, Club Performance | full, except the statistics of club and players | F: grey in ours; in the original grey until a played match gives figures | UI-P16 | ME | UI-14 |
| Manager's Office > accounts, budgets, Management Career, Favorite Players | full | | | | |
| Manager's Office > Messages | partly | F: four kinds of mail | S1D-10 | | UI-9 |
| Database > Competition Info | full | | | | |
| Database > Team Information, Transfer Market News, Individual Titles, both rankings | full | | | | |
| System > Save, Auto-save, General Settings | full | | | | |
| System > Save Team Data | partly | F: the original's own file, all its refusals | UI-P11 | | UI-12 |
| System > Import a myClub Player | excluded | Konami's server | | | |

### 3.3 Match menu (the same in every mode)

| Path | Class | Missing | Stage |
|---|---|---|---|
| Kick Off, Game Plan, General Settings (level, time, overtime, penalties, substitutions, condition, injuries, ball) | partly (UI-10) | F: the values are kept; minutes, level, substitutions and form are handed over, ball and injuries not yet; most act only in the match | UI-14 |
| Stadium (ground, time, season and weather, grass) | partly (UI-10) | F: the effect needs the match | UI-14 |
| Uniform | partly (UI-10: the choice and the rule of colours) | the picture is a 3D figure | graphics |
| Camera Settings, System Settings | partly (UI-10: pages and stored values) | F: the effect | UI-14 |

Register UI-A1. The two captains at the sides of the page are 3D figures.

### 3.4 League and Cup

| Path | Class | Missing | Register | Stage |
|---|---|---|---|---|
| New: choice of the competition with "League Info" or "Regulations", General Settings, participants, team, groups or draw by hand | built in UI-11 | level, minutes and cards act only in the match | UI-A4, A5 | UI-11 |
| League > Advance Time, Game Plan, My Team Info (Schedule, Squad List, Entered Competitions, Player Results), Database (Competition Info, Team Information, Club Ranking), System | built in UI-11 | two participants whose teams meet (UI-L2) | UI-A4 | UI-11 |
| Cup > Advance Time, Game Plan, Information, System | built in UI-11 | UI-L3 | UI-A5 | UI-11 |
| Films of competitions | graphics | | UI-P30 | graphics, AU |

The rules of leagues, cups, groups and draws exist from the career. Twelve shared pages between two days (reports, draws, the director's comment) never come up in the Master League; in League and Cup only one of them comes up, the draw of the AFC Champions League's quarter-finals (built in UI-11); the other eleven can only belong to Become a Legend (UI-A16).

### 3.5 Become a Legend

| Path | Class | Missing | Stage |
|---|---|---|---|
| New > General Settings, Existing Player (league, club, player) | not implemented | P and F | UI-13 |
| New > Original Player (nationality, name, foot, position, style) | not implemented; looks and movements: graphics | P and F | UI-13 → graphics |
| Main menu, Advance Time | not implemented | P: the Master League's page with another menu. F: the calendar exists; what one player's career adds is not read | UI-13 |
| Player Menu > Messages, My Data, Training, Preferred Position, Preferred Number, Career Records | not implemented | P and F | UI-13 |
| Negotiations > List of Offers, Transfer Request | not implemented | P and F | UI-13 |
| My Team Info, Database, System | not implemented | P: pages of the Master League; F: "Save Player Data" (a file with the own player) | UI-13 |
| His own match, his mark and the points for training from it | match engine | F | UI-14 |
| Opening scenes, closing film | graphics | P | graphics, AU |

Register UI-A6. This is the largest gap of function: the rules of this mode have not been read at all.

### 3.6 Edit

| Path | Class | Missing | Register | Stage |
|---|---|---|---|---|
| Players > Name, Basic Settings, positions, abilities, skills, style, Base Copy | not implemented | P and F; the figure beside them is 3D | UI-A7 | UI-12 |
| Players > Appearance, Motion | graphics | faces, hair, body, clothing on a 3D figure | UI-A8 | graphics |
| Teams > Team Name, Team Color, Changing Managers, Number, Game Plan, Rival Clubs, Official Partners | not implemented | P and F | UI-A7 | UI-12 |
| Teams > Uniform, Emblem, Home Field, Banner | graphics | seen on 3D figures and grounds | UI-A8 | graphics |
| Managers, National Team Selection, Transfer, Stadiums, Competitions, Competition Structure | not implemented; emblems: graphics | P and F | UI-A7 | UI-12 |
| Import/Export: teams, competitions, pictures | not implemented | P and F; the format of files other people share has to be read | UI-A9 | UI-12 |
| Save, Load, the question at the first visit | not implemented | F: edited data beside the game's own, used by every mode, and reading the original's edit file | UI-A7 | UI-12 |

### 3.7 System Settings and Options

| Path | Class | Missing | Register | Stage |
|---|---|---|---|---|
| System Settings > Theme Settings | full | | | |
| > Advanced Camera, Match Screen, Game Speed, Controller Vibration, PES 2021 Official Competition | match engine | the effect with the match (page and stored value exist) | UI-A10 | UI-14 |
| > Audio | partly (AU-1, built) | the bars of commentary, crowd and match sounds have nothing to change yet | UI-A10, UI-P9 | AU, UI-15 |
| > Brightness, Video | graphics | the effect on the picture of the match; the test pictures of the brightness page, which do not change with the bars | UI-A10, UI-A18 | UI-15 |
| > In-Game Text | full | | UI-P14 | |
| Options > Personal Preset Settings | match engine | the effect with the match (32 users with keys and aids are stored) | UI-A10, UI-P6 | UI-14 |
| > Soundtrack | full (AU-1, built) | | UI-P9 | |
| > VS COM Record | match engine | figures from played matches (the page exists) | UI-A11 | UI-14 |
| > Credits, Data Version, Save System Data | full | | | |
| > Help | full: it only leads back to the main menu, in the original on the PC, too | | | |

### 3.8 During and after a match

Pause (replay, camera, plan, sides, commands, settings), half time, penalties, result, statistics of teams and players, rematch: 52 pages with the training, all dependent on slices D and E of the match engine (UI-A13, UI-A14).

## 4. Parts that are not pages

| Part | Class | Register | Milestone |
|---|---|---|---|
| Displays over the match: score, radar, name plates, strength and stamina bars, line-up card, notes on goals and changes | match engine | UI-A13 | ME; about 40 layouts are in the files |
| Loading pages with "Game Tips" | built in UI-10 | UI-A12 | UI-10 |
| Colours, background and film by competition | built in UI-11; film: graphics | UI-A5, UI-L4 | UI-11 |
| 3D figures on pages, story scenes, opening and closing scenes, films | graphics | PH-7, UI-P11, P16, P30 | graphics, AU |
| Sound of the menus | built, not accepted | UI-P9 | AU-1 |
| Commentary, crowd, stadium and the sounds of play | sound | UI-P9 | AU, later parts |
| Languages with other line breaks, screens of another shape than 16:9, controller models | not verified | UI-P14, UI-P8 | as registered |

## 5. What can be done now, without match engine and graphics

260 pages fully or to a named rest, and the page with its stored value for 43 more:

- everything in System Settings and Options except what a value changes in match, picture and sound; theme, credits, versions, title, first start;
- the national squad and the small rests of the Master League;
- Local Match and Random Selection Match up to kick-off, with the match menu and "Save Team Data"; the result comes from the stand-in (PH-1), and the program says so;
- League and Cup, played with the stand-in, as the career is today;
- in Edit all data: names, abilities, positions, transfers, squads, managers, competitions, import and export;
- Become a Legend except his own match, 3D looks and films.

**What this does not give:** a match that can be played. Every mode built before the match engine ends at the stand-in, and PH-1 stays open.

## 6. Excluded, with the reason

95 pages; nothing else is left out on purpose. The warning about too little space on the disk joined them on 1 January 2027: the check before it always answers that there is room in this version (read).

| Group | Pages | Reason |
|---|---|---|
| Pages no code of this version creates | 59, 8 of them test pages | names searched in the program in any case of letters: none is made by it (probable) |
| Pages of the Master League without any way to them | 13 | no entry, row or step opens them, or a condition always skips them (read in UI-6; probable) |
| Konami's servers: account, lists of players to sign, friends, ratings | 16 | the service is not ours and cannot be reproduced; its offline answer is shown since UI-8 |
| Network ports of online play | 3 | online only |
| Choice of a team while a console installs | 1 | no such state on this version |
| Second form of the language page | 1 | our installation opens the other one (UI-P14) |
| Live update permit in Edit | 1 | server data |

If a page turns out to appear after all, it returns to the count.

### Review of the exclusions (1 January 2027, asked for by the user)

- **The 1,243 files of the folder `Online`** were all read and every exit from the other 915 files followed. 28 lead there: 7 through the sign-in or the pages "Online Settings", which come only after it; 12 from the match menu, the choice of sides and the end of a match back to the online mode the match belongs to; 2 to lists of online users and rooms; 2 steps of the language page without a picture, whose effect ours has; 5 to myClub (2), the avatar, the live news and a test step. The main menu sends every online entry through the sign-in, which offline ends in the message "The online service is currently unavailable" (seen). **No page of that folder belongs to an offline mode (probable).** Steps, not pages, may still be used by both.
- **Pages without code:** the names were searched again without regard to capital letters. One was wrongly excluded and is back in the count: **"Save Player Data"** of Become a Legend. Its tab "System" lists the entry, and the menu opens the window in its own code without using the flow file.
- **Entries against lists:** the program's lists of what each tab of the Master League and of Become a Legend shows were read. "Team Status", "Season Salary Budget" and "League Ranking (Europe)" stand in the table of names but in no list; "Team Results" is in no list of Become a Legend. They stay excluded.
- **Limit of the method:** windows that a page opens in its own code have no flow file and are not counted here. Each stage therefore reads the code of its pages for such windows, and adds a row to the register if one is missing.

## 7. Proposed roadmap

**Basis:** UI-3 to UI-6 took about 52 hours for about 120 pages, tests and documents included: 0.44 hours a page. Simple lists go faster, unread rules slower. The ranges for Edit and Become a Legend are the least sure; each of these stages begins with a reading step of at most two hours that corrects its own number.

| Stage | Delivers | Needs | Accepted when | Hours |
|---|---|---|---|---|
| **UI-7 Mods** (closed and merged 1 January 2027) | as approved on 28 December | | as approved | 4 to 6 |
| **UI-8 Settings and start** (closed and merged 1 January 2027) | System Settings, Options, Personal Preset, theme, title and first start, offline answers of online entries | | every row opens; values survive a restart and equal the original's defaults and limits; rows without effect say so | 10 to 14 |
| **UI-9 Master League, the rest, with UI-9b, the news** (closed and merged 2 January 2027) | national squad (S1E-9), schedule, mails, competitions, comments, diary and news | | a national post is played by buttons; careers without a person stay identical to the references | 10 to 15 |
| **UI-10 Matches outside the career** (closed and merged 2 January 2027) | Local Match, EURO 2020, Random Selection Match, sides, match menu, Save Team Data, loading pages | stand-in | each way leads to kick-off and back with a result; the draw's rule is read, not invented | 14 to 21 |
| **UI-11 League and Cup** (accepted 3 January 2027) | both modes from choice to the end, their saves | UI-10 | a league season and a cup to the final by buttons; tables and draws by the rules already verified | 14 to 21 |
| **AU, part 1: sound of the menus** (approved 2 January 2027, comes before UI-12; built 3 January 2027, not accepted) | music, menu sounds, triggers, loops, transitions, volumes, soundtrack, on one sound architecture that the match can use later; `docs/audio-study.md` | UI-11 accepted; Local Match handed over to the integration | every sound number of a page comes from the original's data; decoded samples agree with a second decoder; songs, fades and volumes compared with a recording; play test by ear | 8 to 14 |
| **UI-12 Edit, data** | own edit data, players, teams, transfers, competitions, import and export | UI-7 | a change is seen in every mode; the installation is not touched; an edit file of the original is read | 23 to 34 |
| **UI-13 Become a Legend** | **approved for study and planning only:** rules, fidelity criteria, measured estimate; then a separate decision. Its menus alone do not count as the mode | UI-9, UI-10 | the study names every rule of the mode, where it stands in the program, and what needs the played match | study 4 to 8; building to be estimated by it (24 to 38 was a guess) |
| **UI-14 The interface of a match** (new, for what waits for the match engine) | pause, half time, penalties, result, statistics, displays; **Versus**, **Co-op** and Coach Mode with several people; **Skills Training and Free Training**; effect of keys, camera, speed and match screen | match engine E3; Free Training can begin after D3 | every entry of Kick Off plays to its end; 67 pages full | 22 to 35 |
| **UI-15 The interface with picture and sound** (new) | looks, kits, signs, stadiums and banners in Edit, brightness, video, 3D figures on pages, films, volumes, soundtrack; **Replay Gallery** | graphics milestone and AU; the gallery also E3 and replay from commands (F4) | 106 pages full; a stored match is shown again | Edit 25 to 40 once a figure can be shown; the rest with those milestones |
| **UI-16 Additions to the interface** (future, registered 2 January 2027) | menus, submenus, settings pages and controls the original does not have, looking and working like its own; section 10 | UI-7, UI-12; each page also needs the function it controls | section 10 | not estimated |
| **UI-8 to UI-12 together** | | | | **71 to 105** |

**Conditions of the approval (user, 1 January 2027):** UI-7 to UI-12 may begin without another word; each needs a green full pass, the user's play test and the user's word before it is merged and closed. While one waits, the next goes on in a branch of its own. UI-14 and UI-15 are assignments of work to milestones, not yet approved for building. Shared functions are built once and used by every mode where the original does so. **Before UI-12** the order of the original's data, mods, edit data and career saves is written down and approved (`docs/ui7-plan.md` begins it). Pages known from files only are seen in the running original before their fidelity is claimed. Until 4 January: UI-7, UI-8, UI-9, then UI-10; the match-engine session goes first for heavy runs.

The tactic pages of a player, team spirit and the heat map come with the next migration of the reference careers (S1b-M4), 2 to 3 hours.

**Recommended order:** as numbered. UI-7 first, because it decides how every later page finds its files, and Edit builds on it. Then UI-8 and UI-9: short, and they remove most of the "not available" answers met in a career. UI-10 before UI-11 and UI-13, which use its match menu. If the match engine reaches slice E3 earlier, UI-14 goes before UI-12. Each stage has its own branch, criteria before the work, a play test, a full pass and its own approval for merging.

**The interface counts as complete** when all 572 pages are full, or the user has accepted a named rest. UI-6 and the stages above do not declare that.

## 8. Open and uncertain

- The pages listed in section 2 as not seen running; they are looked at in the original at the beginning of their stage.
- When the eleven shared pages of UI-A16 appear in Become a Legend.
- The rules of Become a Legend, of the draw in Random Selection Match and of the formats for import and export are not read; their hours are estimates from similar work.
- The count weighs a plain question window like a page full of rules. Hours, not pages, show the size of the work.

## 9. Reassessment after UI-7 to UI-10 (2 January 2027)

Asked for by the user when UI-7 was closed: what is left of interface, graphics and sound, and what depends on the match engine. Counts from the coverage register.

| What holds the page back | Pages | Resolved by |
|---|---|---|
| Nothing but work on the interface | 182 missing, and the 29 that work partly | UI-11 (34 alone, 12 together with UI-13, 6 more up to the match), UI-12 (114), UI-13 after its study (26) |
| The match engine | 98 | UI-14, after slice E3; Free Training after D3 |
| Graphics or sound | 106 | UI-15, with the graphics stages G3 to G9 and milestone AU |

- **Match engine.** Slice D (a whole side plays, in work in its own session) is the next step everything in UI-14 waits for. What UI-10 added for it: every kind of match goes through the same match interface, which now carries ground, hour, weather, pitch, minutes, level, the number of substitutions and each player's form, so that slice E3 replaces one part, the stand-in, in all modes at once. Strips, ball, grass, sides, coach and the rule for injuries are kept by the pages but have no place in the interface yet; they are added when the engine can use them.
- **Graphics.** The graphics session draws 22 original players, kits, ball, goals and stadiums in the match engine's test view. UI-15 needs one thing from it first: a single figure with its kit on a menu page. With that, the captains of the match menu, the pictures of the career's menu and news, the strips and most of Edit's 86 pages follow from one building block. It is worth asking for that block before the match view is complete.
- **Sound.** The sound of the menus is built on branch `menu-audio` (3 January 2027, `docs/audio-study.md` section 6) and waits for its full pass, its play test and the user's word. Crowd, commentary and the sounds of play need the match engine's events.
- **Order.** UI-11, the sound of the menus, then UI-12 (2 January 2027). UI-13's study can run while a stage waits for its play test. If slice E3 comes earlier, UI-14 goes before UI-12, as approved.
- **Risk.** Two branches of the match engine and the graphics grow beside this one. Files more than one of them touches are the match interface, the program's start and the presentation views; master is merged into the others after each stage.

## 10. Additions to the interface: milestone UI-16 and the rule for the architecture (user, 2 January 2027)

**Status: registered, not begun, not approved for building. UI-11 and the order of the stages stay as they are.** The pages of this milestone are not among the original's 572 and never count towards them.

**Aim.** Menus, submenus, settings pages and controls that the original does not have can be added so that a player cannot tell them from the original's, in look or in use. Examples given by the user:
- management of mods: on and off, order of loading, dependencies, report on compatibility;
- graphics: ray tracing, DLSS, FSR, XeSS, MetalFX, HDR, frame generation and others;
- optional changes to the play and additions to the Master League;
- further settings for sound, camera and speed.

**Rules for the architecture**
1. An added page uses the original's layouts, fonts, pictures, controls, transitions, navigation, sounds and languages through the same code as the original's pages. Drawing and navigation are not written a second time.
2. An addition names the menu it belongs to and its place there. The original menu is not edited for it, and no unrelated page changes.
3. Entries, pages and settings have lasting names of their own, not positions. Names of a mod carry the mod's name, so that two mods cannot collide.
4. A setting states its kind, its allowed values, its default, where it is stored, on which conditions it is shown or can be changed, and when it takes effect: at once, at the next match, after loading again, or after a restart. The page tells the player the last two.
5. What the machine can do is asked through one narrow interface of the platform. Pages know no graphics library. A feature the machine lacks is hidden or grey with a reason.
6. Settings are kept apart from careers. One that changes the rules of a career is stored with that career as well, so that the career stays repeatable.
7. Texts come from tables of the addition, by language, with English where a language is missing. The original's tables are not changed.
8. Without additions, and with every addition switched off, pages, play and careers are exactly the original's. Enhancements are off until the player switches them on.
9. A control whose function does not exist is not shown as working and not counted as built.

**What exists to build on:** pages are drawn from the original's layouts (`ui::Scene`), one stack of pages handles input, transitions and windows (`Pages`), a settings page is a list of described rows (`choices_page.h`, from UI-11), and mods can replace files through the virtual file system (UI-7). **What is missing:** menus and their order are fixed in the program, settings have a fixed store, added texts have no table, and a mod cannot register anything. Until UI-16, new settings pages use the list of rows where the original's page allows it; nothing else is built ahead.

**For mods, to be decided in the study at the milestone's start:** a data file in the mod's folder that registers pages and settings, read and checked like every other foreign file. It would need no program code. Whether scripts may react to a setting belongs to the Lua obligation.

**Dependencies.** Graphics pages come after the features they control. DLSS, MetalFX, frame generation and ray tracing need access to the graphics device that the chosen library (SDL3 GPU) does not give; this is registered as a limit of the renderer. Menu sounds wait for milestone AU.

**Accepted when**
- a page for managing mods and a page of settings are added without a change to an original menu's code;
- both are compared with original pages of the same kind (measures, fonts, colours, movement, keys) and pass the user's play test;
- a test mod registers a settings page with data alone, a faulty one is refused with a reason, and the page disappears with the mod;
- defaults, missing hardware, stored values and the notice about a restart are tested;
- with everything off, the pages compared with captures and the reference careers are unchanged.
