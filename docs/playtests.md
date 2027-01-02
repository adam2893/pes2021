# Tests by a person

Every major milestone is tried by the user where practical (guide 18.15). One entry per test: written before it with tasks and placeholders, completed after it with the verdict. Newest first.

**Four verdicts, kept apart:** automated correctness, fidelity to the original, integration, play. A finding is first repeated, then compared with the original. What equals the original stays; what does not is a fault, and gets a regression test where practical.

| Finding class | Meaning |
|---|---|
| fault | differs from the original, or breaks; repaired, with a test where practical |
| as in the original | unexpected but the same in PES 2021; stays |
| handling | our program, not the game (a command, a text, a view) |
| placeholder | known stand-in, register section 10 |

## Demonstration C: two real teams from Local Match, played by the match engine in 3D (open; branch `integration` only)

- **Milestone:** the first joining of interface, match engine and graphics (`docs/integration.md`). About 20 minutes.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/demo-c/play.sh`. Your careers and the game's own folder are not touched. The start waits for a place among the large programs; `heavy status` shows for whom.
- **What it is:** an **unfinished match**. The computer plays both teams; you watch. There is no clock, no score, no referee, no throw-in, corner or goal kick: two seconds after the ball has left the pitch everybody stands at the beginning again. It never ends by itself and gives no result. Back (B, Escape) leads to the match's menu.

Buttons as in the table of UI-10 below.

| # | Task | Where to look, what to expect |
|---|---|---|
| 1 | "Kick Off", "Local Match", choose two clubs that you know well, "OK", "Kick Off" | the tip page (the first time it stands for some seconds), then the pitch from the original's camera |
| 2 | Look at the line-ups at the beginning, also directly after the ball has left the pitch | are the formations those of the "Game Plan" page? Is each man where he belongs: shirt number, name on the back, skin, hair? |
| 3 | Watch two minutes | does it look like these teams play football? What is the first thing that looks wrong? |
| 4 | Go back, change the home formation in "Game Plan", "Kick Off" again | the other formation on the pitch |
| 5 | Go back, "Strip": another kit; "Stadium": another ground, night or rain; "Kick Off" | the chosen kit and ground |
| 6 | The camera: does it follow the play as the original does with its first setting? | jerks, loss of the ball, too near or too far |
| 7 | Leave it on for five minutes | does it become slower? |

- **Known, not a finding:** everything under "What it is"; the level that was chosen, form, captain and substitutes do not count yet; hair and face of players who have no face of their own in the game are all alike (PH-G4); light and sky (PH-G2); no crowd, no seats (PH-G9); the length of the grass is always the same (IN-12); camera settings have no effect; no sound.
- **Verdict:** open.

## Graphics, demonstration A: one original player on an original pitch (done by the user 2 January 2027; passed)

- **Milestone:** G1 (`docs/gfx/plan.md`). Task list and build: `docs/gfx/demo-a.md`.
- **Verdict (project owner):** all 7 tasks passed. Play: accepted. Automated correctness, fidelity and integration keep their own open points (register PH-G1 to PH-G9).

## Graphics, demonstration B: the match engine with original players (done by the user 2 January 2027; passed, with a concern about speed)

- **Milestone:** G2 (`docs/gfx/plan.md`). Task list and build: `docs/gfx/demo-b.md`.
- **Verdict (project owner):** all 6 tasks passed. Play: accepted for this stage. Automated correctness, fidelity and integration keep their own open points.

| # | Finding | Class | What became of it |
|---|---|---|---|
| 1 | Changing the size of the window works | none | none |
| 2 | The graphics are still somewhat rough, acceptable for this stage | placeholder | PH-G1 to PH-G9; stages G4, G7, G8 and G9 |
| 3 | Few pictures a second with eleven against eleven, and clearly more the longer the match stays open | handling | cause found the same day, one plain fault repaired (everything was drawn, seen or not); measurements and what is left: `docs/gfx/speed.md`, register GR-1 |
| 4 | The game looks considerably more like PES 2021 | none | none |
## UI-11: League and Cup (done by the user 2 January 2027; all eleven tasks passed)

- **Milestone:** UI-11 (`docs/ui11-plan.md`). About 25 to 30 minutes; the tasks can be done in any order.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-11/play.sh`. Its own folder `saves` holds one league (place 1: English League, Arsenal, before the last match of the season) and one cup (place 1: AFC Champions League, Beijing Guoan, before the second leg of the round of 16). Your other careers and the game's own folder are not touched.
- **What it is:** "Kick Off", "League" and "Cup": a league season or a cup without a career around it, from the choice to the champion. **The match itself is still decided by a stand-in, at once after the page with a tip; the top of the window says so.** To be judged are the pages, the order of things and the rules of the competitions, not the results.

Buttons everywhere:

| | Controller (Xbox names) | Keyboard |
|---|---|---|
| move | cross or left stick | arrow keys |
| take (Confirm) | A | Enter |
| back (Return) | B | Escape |
| X button, Y button | X, Y | A key, W key |
| LB / RB | LB / RB | Q / E |

| # | Task | Where to look, what to expect |
|---|---|---|
| 1 | Main menu, first tile "Kick Off", "League", "New". Move down through the list | left the leagues with their badges, the KONAMI League last; right the clubs of the league you stand on |
| 2 | Take the English League, leave "General Settings" with "OK", choose a club | only clubs of that league; then the league's own menu with its badge and the first match day at the top left |
| 3 | "Forward Time", "To Next Match", "Kick Off", then "Next" until the menu is there again | result, results of the match day with a controller sign beside your club, the table, then at once the menu on the next match day; no calendar and no mails |
| 4 | In the same league look at "Game Plan", "My Team Info", "Database" | your eleven can be changed; schedule, squad, entered competitions, tables; no transfers, no money |
| 5 | "System", "Save" on place 2. Back to the main menu (back, "Yes"). "Kick Off", "League", "Load", place 1 (Arsenal, English League, 23/5/2021). Play the last match, then "Go to Next Season" | the saved leagues only, no careers and no cups; after the last match "Season Completed"; then the clubs that go up and down, a window about the new season, and the menu with the first match in August, which can be a cup match (here the European Super Cup on 11/8/2021) |
| 6 | "League", "New", the KONAMI League (press up once from the top of the list). On "Regulations" set the number of teams to 4; then "General Settings", a club, and the page "Participating Teams": press X; take a team, then another one | X brings new teams; taking two teams one after the other exchanges them; Y on a team opens the choice of another one. "Next" begins |
| 7 | "Cup", "New", the KONAMI Cup: 8 teams, "Knockout System", third place "On". Then the draw page "Tournament Draw" as in task 6 | the tree with both halves, final and match for the third place at the right |
| 8 | Play that cup to its end | after each match the results and the tree with the winners' lines coloured; at the end your place in the menu, and "Forward Time" is grey |
| 9 | "Cup", "Load", place 1: play the next match | pages in the blue and gold of the AFC Champions League; the results; if your club goes on, a page "Quarter-finals" with four pairs, then the menu with your next opponent |
| 10 | "League", "New", English League; in "General Settings" set "Number of Users" to 2. For each: a preset, then a club. Then play the first match day | the second person cannot take the first one's club; the first one's match, the menu at once for the second one, and only after the second match results and table, with two controller signs |
| 11 | Look at one more cup of your choice up to its menu, for example UEFA EURO 2020 or the European Masters Cup | its own colours and badge; only teams that may play in it |

- **Known limits, please ignore:** level, minutes and the kind of card rules have no effect before the match engine plays the match; both people of task 10 play with any controller, and when their teams meet both sides belong to the same one; the film before the EURO's menu is missing; no sound; no 3D figures.
- **Please note:** a button that does nothing or leads to the wrong page, a team that does not belong in a competition, a table or tree that is wrong, and pages that look other than in the original, with a screenshot.
- **Verdict (user, 2 January 2027): all eleven tasks passed.** No unexpected navigation, no error in the rules of a competition, no problem with saving or loading, nothing noticeable in the presentation. The limits named above were left out of the judgement. Tried on commit 990e2d66. This is the play verdict only; the full pass and the word for the merge are separate.

## UI-10: matches outside the career, and the match day of a career (done by the user 2 January 2027; all ten tasks passed)

- **Milestone:** UI-10 (`docs/ui10-plan.md`). About 25 minutes; the tasks can be done in any order, but 7 needs 6.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-10/play.sh`. Its own folder `saves` holds one career: place 1, Manchester B on 16 August 2020, a match day. Your other careers and the game's own folder are not touched.
- **What it is:** the first tile of the main menu, "Kick Off", leads through the original's pages to a match and back. **The match itself is still decided by a stand-in, at once after the page with a tip; the top of the window says so.** To be judged are the pages, not the results.

Buttons everywhere:

| | Controller (Xbox names) | Keyboard |
|---|---|---|
| move | cross or left stick | arrow keys |
| take (Confirm) | A | Enter |
| back (Return) | B | Escape |
| X button, Y button | X, Y | A key, W key |
| LB / RB, LT / RT | LB / RB, LT / RT | Q / E, Z / C |
| picture without the page (Toggle Display) | View | B key |

| # | Task | Where to look, what to expect |
|---|---|---|
| 1 | Main menu, first tile: "Kick Off", "Local Match". On the page with the controllers press right, then left | your controller changes between "Home" and "Away"; it never stands in the middle |
| 2 | Take. Answer the question about Live Update with "Yes" | two messages, that the service cannot be reached and that the data cannot be used; then the teams |
| 3 | Choose a team for home and one for away: down through the leagues, take, down through the clubs, take, "OK". Once press Y on a closed list | leagues, then parts of the world with national teams, classic teams at the end; Y takes a team by chance |
| 4 | The menu before the match, "Kick Off" in the middle. Go left: "Stadium", "Strip"; right: "Game Plan", "General Settings", "Camera Settings", "System Settings". Change something in each | both clubs with their elevens; the values stay when you come back to the page. They do not change the match yet |
| 5 | "Kick Off". Look at the bottom left during the page "Game Tips" | a tip and a small green ring that turns; then "Full Time" with the score, the players' marks and buttons at the bottom. Afterwards try "Rematch", "Select Team" and "Top Menu" |
| 6 | Main menu, "Master League", "Load", place 1. In the career: "System" (the last tab), "Save Team Data", take the first row | "Team Data 01 / Saving", then the career's menu |
| 7 | Leave the career (back, "Yes"), "Local Match": as home team take "User Data", the last row of the list of leagues | after both teams are chosen: "Load Home Team Data.", the list with your team, then the match menu with your career's club and its players |
| 8 | The career again: "Forward Time", "To Next Match" | the same menu with the badge of the English Super Cup between the clubs; "General Settings" is grey and does nothing. Change two players in "Game Plan", go back, "Kick Off"; "Next" at "Full Time" leads to the results and on to the calendar. A normal league match also shows the table |
| 9 | Main menu, "Kick Off", "Local Match (UEFA EURO 2020)" | green-blue pages, national teams of Europe only, its own badge and grounds |
| 10 | "Kick Off", "Random Selection Match": two teams, then for each side up to four categories (or "OK" at once), then "Trade Rounds" 1 or 2, OK. In the trade: the player you want from the other side, the one you protect, the one you would give | 24 players a side fill the page from the bottom; the chosen exchange happens unless the other side protected its player |

- **Known limits, please ignore:** the two players beside the clubs, the strips and stadiums in 3D; settings have no effect on the stand-in's match; at "Full Time" only the players' marks, not the other four pages; no sound; several controllers can be set but not played with; "Edit Personal Preset" values have no effect; a page with a tip stands for three seconds.
- **Please note:** a button that does nothing or leads to the wrong page, a team or player that does not belong there, and pages that look other than in the original, with a screenshot.
- **Verdict (user, 2 January 2027): all ten tasks passed without unexpected behaviour.** Merged and closed the same day.

## UI-9b: the news report (done by the user 2 January 2027; passed; one observation was a fault of these instructions, its retest passed the same day)

- **Milestone:** UI-9, second part (`docs/ui9-plan.md`). About 15 minutes.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-9b/play.sh`. It contains UI-9 as well. Its own folder `saves` holds two careers with Manchester B: place 1 on 31 August 2020, place 2 on 23 September 2020 with two stories.
- **What it is:** the news at the top of the career's menu: up to eight stories at a stop, with the original's texts, quotes and order.

| # | Task | Expected |
|---|---|---|
| 1 | Begin a career, answer the first press conference | it asks twice: your words on the post, then the style of football you want |
| 2 | Go on to the stop after it, look at the news for a minute | the stories change by themselves every eight seconds, with as many dots as stories |
| 3 | On the career's menu press down, then right: the news panel gets a light frame and the footer says "Change News Story". Turn the stories by hand: **right stick to the right or left; on a keyboard full stop (.) and comma (,)** | the next and the one before; a long story has more than one page of text |
| 4 | Play a few match days, a transfer window and a cup draw, and read the news at each stop | stories about your last match, the next one, injuries, offers, competitions; names, clubs and results are right |
| 5 | "My Team Info": compare the followers before and after a stop with news about your club | the number has grown |

- **Known limits, please ignore:** most stories have a club's badge as their picture, because the original shows your players in 3D there; stories about the course of a match, cards and possession are missing until the match engine plays your matches.
- **Please note:** a story with a wrong name, club, number or day, or one that does not fit what happened.
- **Result (user, 2 January 2027):** all tasks passed except task 3: "I cannot manually scroll between news stories."
- **Answer (2 January 2027), class handling:** the instructions named no buttons. The original turns the stories with the right stick while the focus is on the news (its own footer says so; seen in the running original the same day), and so does this program. Turned forward and back in the saved career of this test without a fault; automated tests of it come with branch `ui-10`. Nothing of the program was changed.
- **Retest (one minute):** place 2, task 3 as it is written now.

## UI-9: the rest of the Master League (done by the user 2 January 2027; passed; one observation was a fault of these instructions, its retest passed the same day)

- **Milestone:** UI-9 (`docs/ui9-plan.md`). About 25 minutes; the three careers can be tried in any order.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-9/play.sh`. Its own folder `saves` holds three careers with Manchester B: place 1 on 20 August 2026, manager of Brazil as well, on a call-up day; place 2 on 28 October 2025, a match day, three days before the derby; place 3 on 31 August 2020, the last day of the transfer window. Your other careers and the game's own folder are not touched.
- **What it is:** what was still empty or missing in the Master League: the national team by hand, the sports director's comments, the diary's line, the dots for something new, more kinds of mail, a fuller schedule.

| # | Task | Expected |
|---|---|---|
| 1 | Place 1. Look at the career's menu: the dot above a tab, the line under the small picture on the left | a dot while something in that tab is new; one sentence about the day, the followers or the team |
| 2 | "Team Management", "National Teams", "National Team selection": choose a man of the squad, then one of the candidates, and answer the question | the new man stands last in the squad; the window of the first visit comes once |
| 3 | In the same submenu: "Edit Squad Number", "Game Plan", "Schedule" | the numbers of the 23 and a number exchanged; the plan of Brazil; the team's matches with date and opponent |
| 4 | Go on with time to 2 September (skip the matches of the club) | before time goes on, a question about the national squad; on the day of the match the menu has Brazil's flag and colours, and "Team Management" has "Club Team" for the club's pages |
| 5 | Place 2. "Forward Time", "Skip Match", go through the results and the table. Look at the strip at the top of the calendar "Forward Time", which comes by itself and stays about two seconds | first an ordinary match, Derby WB against Manchester B, before a blue stadium at night; then the calendar goes on to 30 October, "National Team Squad Announcement" |
| 5b | "Forward Time", "Next". Look at the same strip | the calendar goes on to 31 October; the match against Manchester United has a brown picture of a crowd with raised arms; after it a talk about the derby |
| 6 | "My Team Info", "Schedule": turn through the year | cup rounds that can still come stand on their days, friendlies have a ball |
| 7 | "Database", competitions: turn through the categories; open the European club championship and a national one | the same categories in the same order as you know them from the original |
| 8 | Place 3. "Team Management", "Negotiations", "My Team": go down the list slowly | beside each player a remark of one to three sentences that fits him (contract, role, loan, offers) |
| 9 | There: renew a contract; change salary, years and release fee | the remark beside the page changes with the offer and warns when something is too low or too long |
| 10 | "Other Teams" or "Advanced Search": make an offer for a player, send it, go on a few days, read "Messages" | remarks for the club's part and the player's part; later a mail "Negotiations with ..." that says how it went |

- **Known limits, please ignore:** the news at the top of the menu stay empty (the next step, UI-9b); the small pictures of the diary and the news are 3D scenes; matches come from the stand-in; no sound.
- **Please note:** a remark that does not fit its player, a dot that stays although you have looked, and pages that look other than in the original, with a screenshot.
- **Result (user, 2 January 2027):** all tasks passed except one point of task 5: no cheering crowd at the Manchester derby, and no pictures of ordinary matches seen either.
- **Answer (2 January 2027), class handling:** both pictures are built and come. They lie behind the two clubs at the top of the calendar that runs by itself, and only there, for about two seconds. The instructions did not say where to look, and were wrong about the day: the calendar stops on 30 October first, so the derby's picture needs one more "Next". Repeated with the saved career of this test, by the software drawer and by the graphics card: the blue stadium at Derby WB, the crowd at Manchester United. The running original showed the same crowd the same day at the Manchester derby of 3 January 2023, so the rule, which had been read only, is now also seen. Nothing of the program was changed.
- **Not part of this, and not there yet:** the two pictures inside the career's menu. The original shows small 3D scenes there (two men on a path, players at a wall of sponsors); this program shows an empty stadium and club badges until the graphics milestone.
- **Retest (two minutes):** tasks 5 and 5b as they are written now.

## UI-8: start of the game, settings and options (done by the user 1 January 2027; all eight tasks completed, one observation)

- **Milestone:** UI-8 (`docs/ui8-plan.md`). About 20 minutes; task 1 first, the others in any order.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-8/play.sh`. Its own folder `saves` is empty: the program starts as on the first day. Settings are kept in the text file `saves/profile`. Deleting that file brings the first start back. Your careers of the other test folders and the game's own folder are not touched.
- **What it is:** the program begins like the original, and every row of "System Settings" and "Options" opens its page, takes a value and keeps it. Up, down, left, right: arrow keys; take: Enter; back: Escape; buttons of a controller as before.

| # | Task | Expected |
|---|---|---|
| 1 | Start. Wait for the sign and the title, press any key. Answer the questions: language, kind of commands (go back once from there), the list of commands, brightness, the notices | the original's pages in the original's order; no question about a favourite club (the original has none); then the main menu with "Welcome!" |
| 2 | "Settings", "System Settings", "Theme Settings": choose a club, go back to the main menu | the main menu in the club's colours and with its player; all other pages as before |
| 3 | "Advanced Camera Settings", open one of its rows and go through the types | eleven types in a ring; the three bars show values but cannot be reached, as in the original |
| 4 | Change something in "Match Screen", "Audio", "Game Speed", "Brightness", "Video" and "Controller Vibration" | the values move; in "Video", any change turns the first row to "Custom" |
| 5 | "Options", "Personal Preset": open a user, change the name and some rows, change a command, choose another user as the main one | a command already in use changes places with the new one; a message names the main user |
| 6 | "Soundtrack": take some ticks away, then "Reset"; "VS COM Record"; "Credits", hold "take" for a while; "Data Version"; "Save System Data" | the record is empty; the credits roll faster while held |
| 7 | Choose "myClub" or an entry of eFootball | the original's message that the service is not available |
| 8 | Quit, start again, look at what you changed | no questions this time; all values are kept |

- **Known limits, please ignore:** the film between sign and title is missing, and so is all sound; most values have no effect yet, because they belong to the match, the picture of the match or the sound; no match picture behind the camera page; the brightness page lacks the effect on its two test pictures; the club on the title page is chosen by chance.
- **Please note:** pages that look or behave other than you know them from the original, with a screenshot.
- **Verdict (user, 1 January 2027): all eight tasks completed successfully.** One observation:

| Task | Finding | Class | What follows |
|---|---|---|---|
| 1 and 4 | the bars for brightness and contrast, in the first start and in "System Settings", do not visibly change the preview picture | known limit of the stage, not finished | register row UI-A18: the effect on the preview and the effect on what is drawn, both with UI-15. The bars exist and keep their values; **the function is not counted as implemented** |

- **Approval (user, the same day):** merge into master, push, dashboard, closing within the stage's defined scope.

## UI-7: mods (done by the user 1 January 2027; all seven tasks passed)

- **Milestone:** UI-7 (`docs/ui7-plan.md`). About 15 minutes; tasks 1 to 4 in this order.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-7/play.sh`. Its own folder `saves` holds in place 1 a new career with Anderlecht, begun without mods. The mods lie in `~/Documents/pes2021/private-reference/playtest/ui-7/saves/mods`; which of them are on stands in the text file `mods.txt` there. A line with `#` in front is off. Change the file with TextEdit, save it, start the program again. Your other careers and the game's own folder are not touched.
- **What it is:** files made by the community are used in place of the game's, without changing the installation. Six folders are prepared: "football life" (database, texts, button symbols of Football Life 2027), "original words" (the game's own English texts once more, to see the order), "regen faces", "handball", "damaged example" (the main menu's layout cut off in the middle) and "needs another" (asks for a mod that is not there).

| # | Task | Expected |
|---|---|---|
| 1 | Start with everything off; look at the main menu, load place 1, look at the squad list, quit | all as in UI-6 |
| 2 | Switch "football life" on. Main menu; then "Master League", "New", choose a league and look at the clubs | the first entry is called "Football Life 2027"; other squads, clubs with full names, other button symbols at the foot |
| 3 | Begin a career there, go on a few days, save it in place 2, quit. Open `mods-report.txt` in the mods folder | the career runs with those players; the report names what is on, off and replaced |
| 4 | Switch "original words" on as well (its line stands above "football life") | the squads stay those of Football Life, the words are the game's own again. The report names `eng/string/all.str` and who wins |
| 5 | Switch "football life" off and load place 2 | the career opens; men who are not in the game's own database are called "player" and a number |
| 6 | Switch only "damaged example" and "needs another" on | the menu stands as always; the terminal and the report say which file is damaged, and that the second one is off and why |
| 7 | If you have mods of your own for the sider program: put one folder in, add its name to `mods.txt` | layouts, pictures and texts of pages that exist here are used; its modules are named as not run |

- **Known limits, please ignore:** no page for choosing mods (the original has none); modules (`.lua`, `.dll`) are not run, so the handball mod changes nothing you can see, and the faces of "regen faces" belong to players that only its module would create; kits, stadiums, models and sounds are counted but nothing shows them yet; the match view uses the game's own files only; "Football Life 2027" has English texts only.
- **Please note:** anything that looks wrong with a mod on, with the report and a screenshot.
- **Verdict (user, 1 January 2027): all seven tasks passed without unexpected behaviour.**

| # | Result | What was tried |
|---|---|---|
| 1 | passed | start of the unmodified game |
| 2 | passed | replaced database and files of Football Life |
| 3 | passed | a career begun, continued and saved with the mod |
| 4 | passed | order of mods and two mods with the same file |
| 5 | passed | a career with the mod loaded after Football Life was switched off |
| 6 | passed | the damaged file gave way to the game's own; the mod with a missing requirement was left out |
| 7 | passed | a mod of the user's own for Sider: **"Winning Eleven & Japan Menu Mod" by Eduardo Lleite**. It worked perfectly and without any change to its files |

- **Approval (user, the same day):** merge into master, push, dashboard, closing. The obligations for Lua modules, libraries, graphics and sound of mods stay registered (UI-M1 to UI-M5).

## UI-6: a whole career by buttons, languages, movements (done by the user 1 January 2027; all eleven tasks passed)

- **Milestone:** UI-6 (`docs/ui6-plan.md`), the last stage of the interface's roadmap. About 30 minutes; tasks 1 to 3 in this order, the others in any order.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-6/play.sh`. Its own folder `saves` holds in place 1 an Arsenal career on 23 May 2021, the morning of the last league match, and in place 2 a Vasco da Gama career on 31 December 2020, the last day of its season. Your other careers are not touched.
- **What it is:** everything from the first page to the end of a season without typing. Pages, windows and the career's list now move as in the original. Buttons as before; **Help** is the button "View" of a controller or the key B, where the foot of a page names it.

| # | Task | Expected |
|---|---|---|
| 1 | Main menu, "Master League", "New": go through all the pages; change name, nationality and some of the general settings; begin | the pages in the original's order; the career begins with its first scenes and the letter of welcome |
| 2 | In that career: Help on the career's menu, read two topics; open "Game Plan" for the first time and Help there | lists with texts; Help in the game plan can show the explanations again |
| 3 | "System": General Settings (change one), Auto-save on, "Next" | what is fixed is dark; when the career saves itself the menu gives way to an empty background with a folder at the edge, then comes back |
| 4 | Leave to the main menu. "Settings", "System Settings", "Language": choose another language, look around, change back | all texts change; the program remembers it |
| 5 | Load place 1: "Skip Match", go on | results, table, then the team of the season with a letter |
| 6 | Go on to 30 June; look at "Database" before and after | transfer news, individual titles, both rankings, "Team Information" with national teams |
| 7 | "Proceed To Next Season" | a page of who goes up and down, a question, the new season's calendar |
| 8 | Load place 2 and go on | the same page for the Brazilian league, on 31 December |
| 9 | "Team Management", "Squad List": choose a player for "Compare", leave, open another list of players | he is still the one compared with |
| 10 | "Schedule": hold up and down, then press left and right. Then "System", "Save": save in an empty place, then again in the same one | the list runs, and jumps by month; two windows (the career, then "System Data"); the second time a question first |
| 11 | Go in and out of pages quickly, also with "Return" | movements as you know them from PES 2021; presses during a movement are lost, as there |

- **Known limits, please ignore:** no sound; no 3D figures, films, news or diary; no marks for something new; System Settings and Options hold rows that say they are not available; the national team's squad; "Save Team Data" and the myClub entries; the match is played by a stand-in.
- **Please note:** anything that behaves differently from PES 2021, with the page it was on; a screenshot helps.
- **Verdict (user, 1 January 2027):** play: **passed**, all eleven tasks, no unexpected behaviour and no observations reported. Automated correctness: pass s162a (verification log). Fidelity: measured (`docs/ui6-plan.md` section 4, FINDINGS 2026-12-31 and 2027-01-01), with the registered gaps open. Integration: the career is the same as by typed commands; the match is still a stand-in (PH-1). Which controller or keyboard was used was not said, so UI-P8 (a real controller) stays open.

## UI-5: the game plan (done by the user 31 December 2026; all ten tasks passed)

- **Milestone:** UI-5 (`docs/ui5-plan.md`). About 20 minutes; the tasks can be done in any order.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-5/play.sh`. Its own folder `saves` holds a new career with Anderlecht (1 July 2020) in place 1. Your other careers are not touched.
- **What it is:** the original's page "Game Plan" with its sub-pages, built from your own game files: Career menu, "Team Management", "Game Plan". Buttons as before; on the pitch the arrows go from man to man. With a fluid formation the right stick to the left or right (keyboard comma and full stop) changes the one that is shown; the foot of each page names its buttons.

| # | Task | Expected |
|---|---|---|
| 1 | Open "Game Plan", then "Team Sheet". Take a man with the confirm button, go to another, confirm | they change places; below the pitch both are shown with the new rating before you confirm |
| 2 | Hold the confirm button on a man of the pitch and move him with the stick or arrows; let go | he stands there; dark parts of the pitch are those he cannot play in; his position may change, or a menu asks which of two |
| 3 | Take a man from the substitutes and put him over a starter; look at his "Player Details" and its four pages | exchange as in 1; the abilities of both side by side with arrows |
| 4 | Automatic line-up on the team sheet: push the right stick in (keyboard R) | a new eleven |
| 5 | "Preset Tactics": choose another formation, change attacking and defensive instructions, choose an advanced instruction | the small moving pitch shows what the instruction means |
| 6 | "Preset Tactics": switch "Fluid Formation" on, and change one of the three formations | three formations: kick-off, with the ball, without it |
| 7 | "Player Settings": captain, a taker, a player to join the attack. "Support Settings": change some | the captain's sign moves; "Auto-Select Lineup" by ability or form changes the eleven |
| 8 | "Data Management": save your plan, change something, load it again | everything is back |
| 9 | Leave the page, save the career, load it, open "Game Plan" again | the plan is as you left it |
| 10 | "Next" to a match, "Skip Match", look at the plan again | your eleven played; an injured or suspended man is replaced |

- **Known limits, please ignore:** no team spirit (the shield, arrows and heat map; UI-P26); no "Help" and no explanation at the first visit (UI-P27); the moving figures do not wear your club's colours (UI-P28); no sound; pages appear without movement (UI-6). The instructions, "Players to Join Attack" and most support settings are kept and handed to the match, but the match is still played by a stand-in that does not use them.
- **Please note:** anything that behaves differently from PES 2021, with the page it was on; a screenshot helps.
- **Verdict (user, 31 December 2026):** play: **passed**, all ten tasks completed, no unexpected behaviour reported. Automated correctness and fidelity: measured (`docs/ui5-plan.md` section 4, FINDINGS 2026-12-31), with the gaps UI-P16 and UI-P26 to UI-P29 open. Integration: the plan is saved with the career and handed to the match, whose stand-in uses the eleven only. Which controller or keyboard was used was not said, so UI-P8 (a real controller) stays open.

## UI-4: running the club (done by the user 31 December 2026; tasks 1 to 9 passed, task 10 not met)

- **Milestone:** UI-4 (`docs/ui4-plan.md`). About 30 minutes; the tasks can be done in any order and in parts.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-4/play.sh`. Its own folder `saves` holds a new career with Anderlecht (1 July 2020) in place 1 and the same career on 31 August 2020, the last day of the transfer window, in place 2. Your other careers are not touched.
- **What it is:** the original's pages for transfers, scouts, training, money, the manager and the club, built from your own game files. Buttons as in UI-3; "Y" (keyboard W) opens the mailbox, LB / RB and LT / RT turn pages and lists.

| # | Task | Expected |
|---|---|---|
| 1 | Load place 1; open some pages for the first time (Player Status, Skill Training, Club Performance) | a letter of the staff explains each page, once in the career |
| 2 | "Next" to 1 August. "Team Management", "Negotiations", "Advanced Search": look for a player, send him an offer; ask for another one on loan | the offer page with its bars; afterwards the staff's letter |
| 3 | "Next" for a few stops; look at "Other Teams" and the mailbox | answers come after some days; accept, ask for other terms, or end the talks |
| 4 | "My Team": renew a contract; open "Transfer Policy" of another player; release one you do not need | a question before the release, with what it costs |
| 5 | "Scouting": give a scout an order | the six settings with the map; players found after some days |
| 6 | "Training", then "Skill Training": change one player's training, let one learn a skill | the change stands in the list |
| 7 | "Manager's Office": account, budget settings, "Management Career" with favourites, "Manager Offers" | figures of your club; tick a favourite player |
| 8 | "My Team Info": Player Status, Team Role List, Club Performance. "Team Management": exchange two shirt numbers | the numbers have changed sides |
| 9 | Load place 2: "Skip One Hour", make an offer, go on to the end of the day | the letter with the clock; offers cost hours; at the end a question |
| 10 | If an offer pays the full release fee, or a player leaves for nothing: "Next" | a question first: "Return" or "Accept Offer". It may not happen in your test |

- **Known limits, please ignore:** no sound; pages appear without movement (UI-6); no 3D figures, films, news or diary; no marks for something new; the sports director makes no comment; the development sheet and the two pages for tactics say that they are missing; the match is played by a stand-in; game plan, rankings and system settings are not there yet (UI-5, UI-6).
- **Please note:** anything that behaves differently from PES 2021, with the page it was on; a screenshot helps.

**Verdict (user, 31 December 2026):** tasks 1 to 9 passed "as far as I could tell", with no unexpected behaviour. **Task 10 was not met and stays unverified by hand** (register UI-P25).

| Dimension | Verdict |
|---|---|
| Automated correctness | pass s160b: 247 of 247 tests, all ten careers identical to the references |
| Fidelity to the original | 94 pictures compared, exceptions named; 16 of 26 screens lack something (`docs/ui4-plan.md` section 5) |
| Integration | a transfer window by buttons equals the typed one, 58 of 58 |
| Play | passed for tasks 1 to 9; task 10 open |

## UI-4, first part: the calendar between two stops (done by the user 30 December 2026: fine)

- **Verdict (user, build 6438165a):** "okay, done, i think its fine?" No differences named; whether the optional comparison beside the original (task 5) was done was not said.

- **Milestone:** UI-4, first item (UI-P23, found by the user in the play test of UI-3). About 5 to 10 minutes.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-4-calendar-fixed/play.sh`. Its own folder `saves` holds a copy of a new career with Anderlecht (1 July 2020) in place 1.
- **What it is:** the page "Advance Time" of PES 2021 with its movement, built from your own game files. Buttons as in UI-3.

| # | Task | Expected |
|---|---|---|
| 1 | Load place 1, "Advance Time", "Next" | 1 August comes without the calendar, as in the original on the first day of a season |
| 2 | "Next" again, several times, to the first match (22 August) | the career goes from 1 to 16, 21 and 22 August, as the original does; the calendar slides in, the light goes from day to day, the picture above changes, the page goes by itself; a day of negotiations gets its icon a moment after the light has arrived |
| 3 | "My Team Info", "Schedule", scroll up to 1 August | "Negotiation Day" stands on the days the career stopped on, and on no other day of the window |
| 4 | "Skip Match", then "Next" | results, table, then the calendar with the next event |
| 5 | If you like: the same steps in the original beside it | the same order, speed and pictures |

- **Found by the user in the first build (`ui-4-calendar`), repaired:** the career stopped on every day of the transfer window, so every day kept "Negotiation Day". Now only days on which something waits for you are stops.
- **Known limits, please ignore:** no sound; a match against a rival has the ordinary picture; the other pages still appear without movement (UI-6); news and films are missing as before.

## UI-3: a month of a career on the original's screens (done by the user 30 December 2026; works, presentation incomplete)

- **Milestone:** UI-3, the first playable career (`docs/ui3-plan.md`). About 25 minutes.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-3/play.sh`. Its own folder `saves` holds a new career with Anderlecht (1 July 2020) in place 1; your other careers are not touched.
- **What it is:** the career's menus of PES 2021, built from your own game files. Everything you do changes the same career as the typed program does.
- **Buttons** (the original's, as its running program answers them):

| On the controller | Keyboard | Does |
|---|---|---|
| cross, left stick | arrows | move |
| lower button | Enter or X | confirm |
| right button | Escape or D | return |
| upper button | W | mailbox, from the career menu |
| left button | A | sort, in the squad list |
| LB / RB | Q / E | turn the pages at the right |
| LT / RT | Z / C | turn the lists at the left |

| # | Task | Expected |
|---|---|---|
| 1 | Master League, "Load", first place | the career menu of Anderlecht: six groups at the top, next matches below, table at the right |
| 2 | "Advance Time", "Next", until 1 August | a dialog of the press waits with three answers; choose one |
| 3 | Open the mailbox with W, then once more by "Manager's Office", "Messages" | the same mails, new ones marked until they were looked at, text at the right |
| 4 | "My Team Info", "Schedule": go through a few weeks, open a match day | the days one by one, opponent and his strength; the round with all its matches |
| 5 | "My Team Info", "Squad List": turn the lists (Z / C) and the pages (Q / E), sort with A | seven lists, nine pages about the chosen player |
| 6 | There: confirm on a player, compare him with another, then look at his pages alone | the comparison stands below; "Offensive Tactic", "Defensive Tactic" and "Development Sheet" show a frame only and say that they are missing |
| 7 | "Database", "Competition Info": the league, "Rankings" | the table; before the first match all have 0 points |
| 8 | Go on to the first match (22 August), choose "Skip Match", and play two or three more | it asks the first time; then the results of the round, then the table, with your result in both |
| 9 | Look at the days around 31 August | the last day of the transfer window goes by the hour ("Skip One Hour") |
| 10 | "System", "Save" into the second place; leave the career with return; "Load" the second place | the same day, table and mails as before |
| 11 | Choose some entries that are not built, for example "Budget Report" | the window's title says that it is not available yet (our own message) |
| 12 | If you like: compare one or two screens with the original by eye | places, letters and colours alike; movements may differ (they were not compared) |

- **Known limits, please ignore:** no sound (AU). Matches are decided by a stand-in, not played (PH-1). Story scenes are plain questions without film (PH-7), an hour of the last transfer day is a dialog instead of the staff's report (PH-8). Entries without a page say so in the window's title (PH-6). No news and no diary in the career menu, no 3D player, group and cup pages missing, some coming cup days empty in the schedule. The full list: register UI-P11 to UI-P16.
- **If something is wrong:** note the day and the screen, and leave the program without saving over place 1. The folder `saves` then holds what is needed to repeat it.
- **Verdict (user, 30 December 2026):** all tasks done; **it works as it should as far as the user can tell.** Differences from the original that the user named, with screenshots:
  1. Story scenes are text only, without film: known (PH-7, graphics milestone).
  2. No calendar with its movement while the days go by: **not known before to the register, our omission** (UI-P23).
  3. No movements when pages open: confirmed for the career's pages, the register said otherwise and is corrected (UI-P10, UI-6).
  4. No news on the career's main page: known (UI-P11).
  5. The last hours of the transfer window are a plain dialog (PH-8), the 3D player is missing (UI-P16): known.
  Lost key presses (UI-P21): none reported. The screenshots are not kept in the repository.

## UI-2: the original's main menu, live (passed 29 December 2026; a real controller open)

- **Milestone:** UI-2, window, input and renderer (`docs/ui-study-2026-12-28.md` section 7). About 15 minutes.
- **Build and folder:** `sh ~/Documents/pes2021/private-reference/playtest/ui-2-fixed/play.sh` (with finding 1 repaired; `ui-2/` is the first version). It stays as it is while the project goes on.
- **What it is:** the main menu of PES 2021, built from your own game files and drawn by the graphics card. A controller may be connected before or during the test.
- **Buttons:** arrow keys, or cross and left stick. Confirm: Enter, Space, or the lower controller button. Back: Escape, Backspace, or the right controller button. These are our choice (UI-P6).

| # | Task | Expected |
|---|---|---|
| 1 | Move over the seven round pictures, slowly and with a held key | the title and its words slide in for each; the glow follows; it stops at the edges, as in the original |
| 2 | Open Kick Off and go down to the last choice and up again | ten choices in five places, the list moves on by one |
| 3 | Open Master League and go back | "Continue" cannot be taken, because there is no automatic save here |
| 4 | Confirm a mode, for example Master League, "New" | the window's title says that it is not available yet (our own message, PH-6) |
| 5 | Do the same with a controller; pull it out and connect it again | the same; nothing stays pressed |
| 6 | Make the window small, very wide, very high, full screen | the menu stays sharp and keeps its shape; black at the sides or above and below |
| 7 | Watch the movements: do they run evenly? | 60 pictures a second; when the window closes, the terminal shows the measured times |
| 9 | On the lower row press down, then up again (new, after finding 1) | the picture slides to "Featured Players", four empty cards and a text, as in the original without a connection; up brings the menu back with the same choice |
| 10 | Move over the round pictures and watch the background (new) | each new choice brings another footballer and other colours, four in turn, as in the original |
| 8 | Choose Settings, then the choice that leaves the game | the program ends at once; the original asks first (UI-P6) |

- **Known limits:** no sound; no blur behind the lower panel (UI-P4); no bar beside the list of Kick Off. Below the menu the original also blurs the footballer (UI-P4).
- **Finding 1 (user, 29 December 2026): fault, repaired the same day** (546 of 546 pieces equal to a capture; FINDINGS "below the main menu"); the user's second look: as expected. One cannot move down to "Featured Players", as one can in the original. The gap was known (FINDINGS, "moving through a menu") but missing from the limits above. Found on the way: the background did not change with the choice; repaired too.
- **Verdict (user, 29 December 2026):** **passed.** Keyboard as expected; finding 1 repaired and seen again; the eight controller tasks (cross, left stick, resting stick, Kick Off, "Featured Players", disconnecting with a direction held, connecting again, connecting after the start) all as expected. **The controller was an emulated DualShock 4** (PadLink, an app that turns a phone into a controller), so a real one is still untried: UI-P8.

## S1E-4: tactics and set-piece takers (28 December 2026, passed on 29 December)

- **Purpose:** a career shows the coach's tactics and who takes set pieces, and an older save gets them. Nothing on the pitch changes yet; there is nothing to set, so 5 to 10 minutes are enough.
- **Build and folder:** `private-reference/playtest/s1e4/`, started with `sh play.sh`. It has a career saved by the version before this one in slot 1.

| # | Task | Expected |
|---|---|---|
| 1 | `load 1` | the career opens and says that the tactics come from the game's files and the manager's by a rule |
| 2 | `tactics` | two sets of three formations, settings as numbers, six takers by name. Compare the positions and the takers with a new Arsenal career in the original, if you like |
| 3 | `tactics` with the number of another club (`clubs united` lists numbers) | that club's coach has other settings |
| 4 | `save 2`, `next` until a match is played, `save 3`, `load 2`, `tactics` | the same tactics as before |
| 5 | `view` on a match day | the players stand in the coach's formation |

- **Known limits:** settings and roles have numbers instead of names, because the original's names have not been read. A match is still decided by a stand-in (PH-1), so tactics change nothing.
- **Verdict (user, 29 December 2026, by the output the user sent):** tasks 1 to 3 as expected; task 4: the same tactics after `load 2`, but `next` had stopped on the morning of the match, so no match lay between the two saves (that part is covered by automated tests only); task 5: **passed** with the whole pitch in view (Tab): eleven a side, a goalkeeper in each goal, nobody on top of another; each stands where the `tactics` of Arsenal and Brighton put him. The two look like mirror images because both coaches have the same places in the game's files (only the two central midfielders differ in kind, DMF and CMF).
- **Handling:** `clubs` alone is refused, it needs a part of the name (`clubs united`); the task text was wrong.

## UI-1: three original menu screens beside ours (28 December 2026, passed on 29 December)

- **Milestone:** UI-1, the layout player (`docs/ui-study-2026-12-28.md` section 7). About 5 minutes; there is nothing to operate yet, the first test with a controller comes with UI-2.
- **Where:** folder `~/Documents/pes2021/private-reference/playtest/ui-1/`. For each screen `a_original` (picture taken from the original), `b_ours` (drawn by our program from your game files, nothing taken from the captured picture) and `c_difference_x4` (four times enlarged difference; black = equal).
- **Tasks:** (1) open 1a and 1b (main menu), change between them with the arrow keys and say whether anything moves or changes colour; (2) the same with 2a and 2b (Master League page); (3) the same with 3a and 3b (Choose Lineup Type).
- **Known differences, please ignore:** the original blurs the footballer behind the lower panel of the main menu; a thin dark outline around "Confirm" and "Return"; very slightly different edges of small letters.
- **Verdicts:** automated correctness: see `docs/ui-study-2026-12-28.md` section 9. Fidelity: measured, same place. Integration: none yet (a tool draws the pictures). Play: **passed** (user, 29 December 2026: "they all look good").

## Match engine V1: one player with a ball (passed 1 January 2027; the button "steady" is tried again)

- **Milestone:** first step after slice B of the match engine (`docs/me/roadmap.md`). About 20 minutes. It does not hold up other work.
- **Build:** start with `sh ~/Documents/pes2021/private-reference/playtest/me-v2/play.sh solo` (since 1 January 2027 the merged slice C, 878fcedd; the program of slice B stays in `me-v1`). It stays as it is while the project goes on. A controller may be connected before or during the test; the keyboard works too.
- **What it is:** a pitch from above, plain shapes, one player, one ball. Everything that moves is computed by our own engine from the data of your installed game: movements, touches of the ball, kicks, flight of the ball. No recording is played.

| | Controller | Keyboard |
|---|---|---|
| move | left stick | W A S D |
| sprint / defending: eyes on the ball | RB / RT | left Shift / Space |
| short pass, through pass, long pass, shot | A, Y, B, X | K, I, L, J (hold: more power) |
| manual pass or shot, modifier | LT, LB | E, Q |
| press of the right stick | right stick in | C |
| skill moves | right stick | arrow keys |
| ball back to the start, near or whole view | Start, Back | Backspace, Tab |
| pause, end | | P, Esc |

- **Task:**
  1. Without the ball: walk, run, sprint, stop, turn sharply in both directions. (3 minutes)
  2. Run to the ball, take it along, dribble at a jog and at a sprint, turn with it, let go of the stick. (4 minutes)
  3. Short pass, through pass, long pass, shot, each with little and with full power, while standing and while running; shoot at the goal from 20 and from 11 metres. (5 minutes)
  4. Run after your own pass and take the ball while it still rolls or bounces. (3 minutes)
  5. Skill moves: they start from the right stick, as in your own game (command setting "simple"). Hold it ahead of the player, to their left, to their right or behind them, and push the left stick within a quarter of a second. Hold RT, push the right stick shortly to one side and let it go: a feint without touching the ball. Tap RB twice while moving. Press the right stick in twice while the left one is pushed: the ball goes up over the opponent. Try each while standing, dribbling and sprinting. (4 minutes)
  6. Anything that looks wrong: remember roughly when it was. Everything pressed is written to `recordings/` beside the program and can be played again exactly.
- **Look at:** does the player do what you press, and when; do speed, turning and first touch feel like PES 2021; do passes and shots have the right pace and height.
- **Placeholder in it:** the view (plain shapes, no animation of the body); no opponent, goalkeeper, team mates or referee; a ball that leaves the pitch rolls on until you call it back. Passes go in the direction of the stick, because nobody is there to receive them.
- **Known limits:** `docs/me/slice-b.md`, "Not ported" under B6 to B8.
- **Try with an emulated DualShock 4 (user, 29 December 2026; phone app PadLink, two recordings, repeated without a window):** the user reports that the buttons work. The second recording confirms it for short, through and long pass, shot, sprint and "ball back"; two skill moves started. Skill moves are hard to judge from above without animations.
  - *Finding 1: slow, steady (RT / R2) changes nothing while he dribbles.* The recording repeated without that button gives the same pace and the same touches. **No fault as far as compared:** the original, run twice from one state for 120 frames with and without the button (match-engine session, same day), gives the same place, speed, facing, action and clip in every frame. The button only sets a mark in the message; who reads it, perhaps near an opponent, is not read yet (slice C).
  - *Finding 2, known gap, closed 30 December 2026:* the line "not ported yet" appeared while the right stick alone was held in a dribble. That is the dribble with close control ("Finesse Dribble" in the game's own command list). It is part of the engine since slice C; see "Slow movement and close control" below.
- **Verdict (user, 1 January 2027, program 878fcedd, keyboard):** **passed**, 5 of 5 tasks; `play.sh alone` (V2 task 5) passed as well. A real controller is still untried (UI-P8).
  - *Finding 3: Space changes nothing while dribbling.* The recording (9,000 frames) holds Space more than twenty times, the longest for four seconds: the key arrives. The pace asked for stays 16 km/h with the ball. **Not a fault of the engine as far as compared (finding 1); our instructions were wrong:** they called the button "slow". In the original the pace of a dribble is 16 km/h, or 28 with sprint; neither this button nor the tilt of the stick changes it. The button belongs to the man without the ball, whose eyes stay on the ball while he side-steps. Instructions and help text are corrected. Retest: `play.sh defend`, part B of `RETEST.md` in the folder.
- **Retest, part B (user, 2 January 2027, `defend-2027-01-02_09-45-18.txt`):** **passed**: Space while defending.

## Match engine V2: one against one, with two users (passed by the user 1 January 2027; the steered opponent is not covered yet)

- **Milestone:** match engine slice C (`docs/me/slice-c.md`, criterion C-10). About 15 minutes. A second person makes it better; alone it works too, see task 5. It does not hold up other work.
- **Build:** `sh ~/Documents/pes2021/private-reference/playtest/me-v2/play.sh duel` (master 878fcedd, slice C as merged). The folder stays as it is while the project goes on. Two controllers, or one controller for the player with the ball and the keyboard for the opponent.
- **What it is:** the picture of V1 with an opponent (red) and a goalkeeper (orange) who decides for himself. What happens when the two men meet is computed by our own engine from the data of your installed game: who gives way, who stumbles or falls, who gets the ball.
- **Buttons of the man without the ball:** A (keyboard K), held: go for the ball and tackle. B (L): slide. The other buttons are those of V1. As soon as he has the ball the buttons change sides.

| # | Task | Expected |
|---|---|---|
| 1 | Run at the goal with the ball; the opponent comes from the front and holds the button to press (3 minutes) | he closes in and tackles by himself when he is near enough; sometimes he wins the ball, sometimes he is beaten |
| 2 | Run beside each other, shoulder to shoulder, at a jog and at a sprint; the one without the ball steers into the other (3 minutes) | they push each other; the arms go up; the weaker or slower one loses a step; after some seconds of leaning the man with the ball stumbles more easily |
| 3 | Slide from the front, from the side and from behind, near and too far away (3 minutes) | a slide that comes too early misses; one that meets the leg brings the man down |
| 4 | Pass or shoot while the opponent stands in the way or slides into the way (2 minutes) | the ball bounces off him; he puts a leg or his body into the way of a shot near him |
| 5 | Alone: `play.sh alone`. The opponent stands in the way and you have all buttons. Go past him close by, at a jog and at a sprint, and use skill moves (4 minutes) | he is a body that you can run into, not a ghost |

- **Look at:** do two men who meet feel like in PES 2021; is it too easy or too hard to win the ball; do they ever stand inside each other.
- **Placeholders in it:** the view (plain shapes); the opponent has no mind of his own; no team mates, no referee, so a foul is not whistled and a ball that leaves the pitch rolls on until you call it back (Start or Backspace).
- **Known limits:** register ME-C3 to ME-C8 (`docs/s1b-obligations.md`). Arms and legs of two men can lie in each other for a few frames.
- **If something looks wrong:** remember roughly when it was. Everything pressed is written to `recordings/` beside the program and can be played again exactly.
- **Verdict (user, 1 January 2027, program 878fcedd):** **passed**, 4 of 4 tasks of the duel and 2 of 2 alone; nothing unexpected.
  - *What the recording covers:* it holds the buttons of one user only (16,279 frames, keyboard, no controller). Nobody steered the opponent; he moved 11 metres in all and tackled 55 frames long by the engine's own rules when the ball came near him. So an opponent who presses, runs shoulder to shoulder, slides or steps into a shot has **not been tried by a person yet**.
  - *Repair of the test:* since 1 January a start file with buttons steers the player with the ball and the user steers the opponent, so one person with a keyboard is enough: `play.sh defend`, `play.sh block`. Retest: part C of `RETEST.md`.
- **Retest, part C (user, 2 January 2027, `defend-2027-01-02_09-45-18.txt`, `block-2027-01-02_09-46-59.txt`):** **passed**: pressing, contact, slide tackle and blocked shot all worked with the opponent steered by a person.

## Match engine V3: the goalkeeper and the penalty (tasks 1 to 3 and 5 passed 1 January 2027; task 4 is tried again)

- **Milestone:** match engine slice C (`docs/me/slice-c.md`, criterion C-10). About 15 minutes, for one person. It does not hold up other work.
- **Build:** `sh ~/Documents/pes2021/private-reference/playtest/me-v2/play.sh keeper` for tasks 1 to 4, `play.sh penalty` for task 5.
- **What it is:** nobody steers the goalkeeper. He chooses his place, comes out, saves, gets up and picks the ball up by the rules of the original. After a catch your controller has him until the ball is gone.

| # | Task | Expected |
|---|---|---|
| 1 | Shoot from 25, 16 and 11 metres, low and high, straight at him and into the corners (4 minutes) | he moves along his line with the ball, dives, catches weak shots and turns hard ones aside |
| 2 | Run at him with the ball, straight and from the side; shoot late or go round him (4 minutes) | he comes out at some point and throws himself at the ball |
| 3 | Roll the ball towards him slowly; let it lie near his goal (2 minutes) | he picks it up, or clears it with his foot |
| 4 | After a catch: walk with him, throw (A or K), throw into space (Y or I), punt (B or L), put the ball down (RB or left Shift twice) (2 minutes) | he does each; after six seconds without a button he punts by himself |
| 5 | Ten penalties: direction with the left stick, hold X (J) for the power; low, high, into the middle (3 minutes) | he guesses a side or waits; some go in, some are saved; Start or Backspace sets up the next one |

- **Look at:** does he save about as much as a goalkeeper of the game does; does he ever stand still when he should not, or dive when nothing comes.
- **Placeholders in it:** the view; nobody receives his throws and punts; no referee, no restart after a goal.
- **Known limits:** in the penalty nobody else stands on the pitch and there is no run-up to choose; register ME-C1, ME-C2, ME-C6.
- **Verdict (user, 1 January 2027, program 878fcedd):** tasks 1, 2, 3 and 5 **passed**. Task 4 **open**: the user never noticed that the goalkeeper was theirs.
  - *Finding 4:* the recording (10,852 frames) has one catch. The goalkeeper was the user's for 7.5 seconds and walked almost 7 metres as the keys said; no throw or punt was pressed, and he punted by himself. **A fault of the test view, not of the engine or the keys:** nothing on the screen said that the goalkeeper was theirs, and the help text said that he decides for himself. Repaired: a yellow ring and the buttons appear while he is the user's, and the view follows him. Without a window every button works after a catch: walking, throw, throw into space, punt, ball down, punt by himself. Retest: `play.sh hands`, part A of `RETEST.md`; the first shot there is caught.
- **Retest, part A (user, 2 January 2027, `hands-2027-01-02_09-37-02.txt`):** **passed**: all six actions of the goalkeeper worked. With that all five tasks are passed.

## Slow movement and close control (investigation, open; asked for by the user 2 January 2027)

The user misses the slower running and the dribble with close control that they remember from PES 2021. Three inputs are looked at one by one, always in the original program first: one recorded match, one state, the player with the ball (S5, player 5), 30 frames with the full stick, then 150 frames of the case. One scene, one player: **confirmed** for that scene, **probable** for every other.

| Input, with the ball | The original | Our engine | Finding |
|---|---|---|---|
| left stick tilted 1/4, 1/2, full | same pace (14 to 17 km/h), same seven touches, equal in every printed value | the same: 16 km/h asked for | no mechanic in this version: nothing to port |
| R2 held, full stick and stick 0.4 | equal to the run without R2 | equal | no slow dribble on R2 in this version. The texts still hold an older help line for a dribble on R2 ("Deft Touch Dribble") that no code refers to, so the memory is **probably** of an older PES |
| L1 held, full stick | an ordinary dribble, 14 to 17 km/h | not compared yet | no slow pace from L1 in this scene |
| right stick held, alone or together with the left, fully or half way | after about one second the dribble changes: 9 to 12 km/h, the ball 0.25 to 0.45 m away, the player keeps facing where he faced | the same change, same three clips, 7 to 15 km/h; touches some frames apart (known difference of the touch chain, slice B) | the mechanic the user remembers, **probable**. It is built. The keyboard has it on the **arrow keys**; the instructions never said so |

- In the user's own recording of V1 (`solo-2027-01-01_16-21-55.txt`) it ran: from frame 8027 an arrow key is held for 236 frames, and the engine goes over to the close dribble at 5 to 12 km/h. An arrow key that is only tapped starts a skill move instead. A scripted run of the test program confirms the task given to the user (`RETEST.md`, part D): straight ahead 11 to 13 km/h instead of 16, sideways 8 to 10 km/h with the facing unchanged, the ball 0.25 to 0.4 m away.
- **Still to be answered by the original:** the same three inputs without the ball (our engine jogs at 11 km/h below a tilt of 0.7 and with R2; a keyboard always tilts fully), and close control near an opponent, sprint.
- **Closed when:** each of these cases is run in the original and in our engine from the same state and the pace agrees or the difference has a row in the register (ME-C17), and the user has tried the held arrow key.

## MD1, part 6: the match engine's window beside the career (prepared 27 December 2026, accepted 28 December 2026 after a repair)

- **Purpose:** you see your own next match in the match engine's window and steer your own players in it, with the abilities they have in the career.
- **Build:** `private-reference/playtest/md1-view-fixed` (the first try used `md1-view`), started with `sh play.sh`: the joined branch `md1-view` (test view, one player with a ball, and MD1 with the repairs after its play test). The same saved match days as MD1; slot 11 is the prepared cup tie again. About 15 minutes.

| # | Task | Look at |
|---|---|---|
| 1 | `load 11`, `match`, then `view` | the same two elevens in both, with Mkhitaryan for the injured Saka; every player stands where his position belongs |
| 2 | Steer your forward: run, sprint, dribble, turn, shoot, pass | as in the V1 test: does he do what you press |
| 3 | `N` through the whole eleven, sprint and dribble with a quick winger, a centre back and the goalkeeper | the difference between them is there, and fits what you know of them from PES 2021 |
| 4 | Close the window with Esc, then `next` | the career goes on as if there had been no window; the result comes from the stand-in, and the program says so |

- **Placeholders in it:** PH-2 to PH-5 (plain picture; the others only stand there; what a player looks at; places by position).
- **First try (project owner, 28 December 2026):** not passed. A player taken over with `N` stood still until he kicked; after that he ran through the ball and never got it back. No pass to a team mate was possible.
  - *Stood still, ran through the ball:* **a fault of ours.** The career handed the match a height of 0 cm for every player (also no left foot, weight, or way of running and kicking), so every ball counted as too high to play. Repeated without a window on a captured career: 1,320 of 1,320 tries stood still, 0 of 132 balls won back. Repaired: 0 stand still; 109 balls won back, 21 were out of play, 2 were circled by the crude steering of the check (eight directions, corrected twice a second). Existing saves work. Regression test `match_view_career`.
  - *No pass to a team mate; `N` starts again:* not a fault but the placeholder PH-3: one player alone with a ball, the others are marks. The text in the window now says so, and says when the ball is out.
  - *Why no check found it:* the view's own test set the height by hand, and the steering had not been tried with players of a career before the build was handed over.
- **Second try (project owner, 28 December 2026, `md1-view-fixed`):** no fault reported. The movements have weight and physics behind them; the forward is noticeably faster than the goalkeeper, by how much is hard to say. Whether the players feel like themselves in PES 2021 cannot be judged from above without animations: that question goes to a later view with animated players, it is neither passed nor failed here.
- **Verdict: accepted (project owner, 28 December 2026).** Task 4 (`next` after the window) is not in the log of the second try; checked by script with the same build instead: with and without the view before it, `next` gives the same match and the same career.

## MD1: a match day from both teams to the day after (27 December 2026)

- **Purpose:** criterion 4 of `docs/md1-plan.md`: match days as the user goes through them. A stand-in decides the match, so its result was not under test.
- **Build:** commit `d14de197` (`private-reference/playtest/md1`). Its saves and logs are kept with checksums (`private-reference/s2g/md1-playtest-20261227`). Both logs were repeated with the tested build: all 39 career checks in them came out the same.
- **Played by the project owner:** the seven tasks, two sessions.

| # | Task | Look at |
|---|---|---|
| 1 | `chance 38` as the first command, `load 11`, `match`, `next` (a cup tie) | both elevens make sense; competition, ground and kick-off; what happens when it is level at the end. After it: the score with what came after 90 minutes, scorers, ratings |
| 2 | `squad`, `table`, `finances`, `news` | your starters lost stamina, the others did not; the news fit the result. The tie brings no gate: neutral ground, as in the original |
| 3 | `load 11 sure=yes`, `next` | the career stands before the match again and plays it anew. **The result may be another one, as in the original:** a save holds no random numbers |
| 4 | `load 12 sure=yes`, `match`, `next` (a cup final) | the final is called one, on its own ground; prize money in `finances`; the news after it |
| 5 | `load 13 sure=yes`, `match`, `next` (your national team) | the eleven of the national team, one goalkeeper, sensible positions; the result does not enter the league table |
| 6 | `exit sure=yes`, start again, repeat task 1 | the same match as the first time: `chance` fixes the random numbers of a session |
| 7 | `new` with a club you like, then play five match days with `next` | the program tells you on a match day that there is a match; `match` always shows your next one; results, table, morale and stamina fit together. Save on one match day, go on, load it: career as before the match |

| # | Result (project owner) |
|---|---|
| 1 | passed: Arsenal and Bristol R 1:1 after extra time, 5:4 on penalties; result, scorers, ratings and progress to the next round shown |
| 2 | passed: only the players who took part lost stamina; the tie left the league table alone; no gate on neutral ground |
| 3 | passed: the career stood before the match again; played anew it ended 3:1, as a save holds no random numbers |
| 4 | passed: Manchester B and Arsenal 0:0, 2:0 after extra time; prize money added, no gate on neutral ground |
| 5 | passed: Uruguay and Italy 0:0, one goalkeeper a side, players in their positions, mail about tired internationals |
| 6 | passed: after a new start with `chance 38` the same line-ups, result, scorers and ratings as in task 1 |
| 7 | passed: a new Arsenal career, two friendly defeats (0:3, 0:3), then 2:0, 2:0 in the league and 0:1 in a friendly; first in the table with 2 played, 6 points and 3:0 goals; preseason prize 2,000,000, gate of a league match 1,434,800; saved, went on, loaded: date, results, table and money as before |

Looked into afterwards:

| # | Finding | Class | What became of it |
|---|---|---|---|
| 1 | Saka started the cup tie although injured for eight days | **fault** | repeated. The original repairs the manager's line-up when the day of his match begins: whoever cannot play is replaced, the others stay, and he is on the bench when he is back. No injured player of a manager starts in any captured state (652). Repaired, for saves of the tested build too; tests `match_day_career`, `career_view`. Who replaces him follows the code and an emulation, not yet a capture (RV-6). **Careers whose matches are simulated still have the fault** (register S1b-M3; repaired with the next migration of the references) |
| 2 | Results after extra time and penalties are hard to read | handling | the final score stands first now: "2:0 ..., after extra time (0:0 after 90 minutes)", "..., Arsenal won 5:4 on penalties" |
| 3 | No mail about a cup won or a final lost | as in the original (static, probable) | none of its 86 kinds of mail and none of its 205 story scenes tells of a single cup won or lost. It has messages without a mail for the quarter-final, semi-final and final of the day, and for league and both cups won together; best player and top scorer of a competition get a mail |
| 4 | The table was not compared before and after the international | observation | now a check in `match_day_career`: his club's row is the same before and after a match of his national team |
| 5 | Slot 11 was overwritten after task 6 | handling | the prepared save is kept in the evidence folder and is slot 11 of the test folder of part 6. In the test folder `load 11 previous` still opens it. Slots 21 and 22 hold the new career before and after the last match |

- **Not shown by this test:** exact numbers of money, morale, stamina and growth. For them the comparisons with recordings and references stay in force (`FINDINGS.md`, "Evidence, kept apart").
- **Placeholders met:** PH-1, a stand-in plays the matches: no minutes of goals, no injuries, cards or substitutions, 90 minutes for every starter. Tactics (S1E-4), shirt numbers (S2-B-3) and the eleven by hand (UI-L1) are not there. Followers change by scenes only (S1D-8). Training counters after simulated matches are a known gap (S1b-M2).
- **Verdict (project owner, 27 December 2026):** all seven tasks passed; **the part of MD1's acceptance played by hand is approved.** MD1 stays open until the match engine's test view is joined and the full verification has passed.

## S2 package B: check of the corrected program (27 December 2026)

- **Purpose:** closes package B; only what was repaired. Commands: `docs/career-program.md`.
- **Build:** commit `fde4a2a1`, with the gate receipts. Its saves, log and program are kept with checksums (`private-reference/s2b/playtest-check-20261227`); typed in again, the log gives the same career at every command.
- **Played by the project owner:** a new career from 1 January to 25 March 2020.

| Check | Result |
|---|---|
| A second loan offer for a player under negotiation | refused with its reason |
| An offer to a player without a club | answered on the day announced |
| One of two talks ended | the other kept its number; ended and settled talks left the list |
| A loan carried out | once: squad 23 to 24, fee 1,162,400 taken once; a further offer for him refused |
| `objectives`, and what `finances` says is not built | in plain words |
| Gate of the first home match | 894,600 |
| Salary budget on 1 February | 79,500 more. Recomputed: 67,100 are the share of the gate (7.5 % after a defeat), 12,400 the daily income from the squad's fans in January |
| Save and leave | worked |
| Mail older than the last 20 | not reached by 25 March; now an automated test (`career_program`): 39 mails in half a season, the 19 older ones open in the right order, a number beyond the last is refused |

Looked into afterwards:

| # | Finding | Class | What became of it |
|---|---|---|---|
| 1 | Scene 43 showed three answers, but a later `answer 1` was refused: "no scene waits for an answer" | handling; the state was right | the first `answer 1` had been taken: the manager's reply was shown, and the next scene of the day followed, a team talk (scene 154) that asks nothing. After `objectives` a second `answer 1` found nothing to answer. The refusal now says that a scene without answers to choose from needs none |
| 2 | `offersnext`, refused as an unknown command (also in the first test) | handling of any command line | the arrow key brings `offers` back, and `next` typed after it is added to it. Pasted and quickly typed line ends all arrive (tried) |

- **Placeholders met:** PH-1, your matches are simulated; followers change by scenes only (S1D-8).
- **Verdict (project owner, 27 December 2026):** satisfied, on condition that finding 1 is explained and older mail verified. Both are done, so **package B is accepted**. No further long test of the career by hand unless a new fault of weight calls for one.

## S2 package B: a career by typed commands (27 December 2026)

- **Milestone:** closes with this test (`docs/s1-assessment-2026-12-26.md` 6.2, B, criterion 3). Commands: `docs/career-program.md`.
- **Build:** tag `s2b-playtest`, kept unchanged with its saves and logs (`private-reference/playtest/s2b`, read-only copy with checksums in `private-reference/s2b/playtest-evidence-20261227`). Its logs repeat only with this build.
- **Played by the project owner:** a career from 1 January to 1 July 2020, the start of the mid-season transfer window: squad, search, a loan, talks and counter-offers, a sale, two renewals, scenes, training, scouts, saving, leaving and carrying on. All tasks were done; the sale and the accepted renewal were right, saving and loading too.
- **Placeholder in it:** PH-1, your matches are simulated.

| # | Finding | Class | What became of it |
|---|---|---|---|
| 1 | A player on loan could be signed twice through two talks: twice in the squad, two fees, two notices | **fault** | repaired: the original's menu rule stands before every offer; same for purchases, exchanges and offers with a later start; test `user_commands_unit` |
| 2 | A renewal was accepted on the last day of the window without the manager's word | as in the original (static) | the program says so on that day |
| 3 | Gate receipts stay at zero | **fault**: a part that was not built and was not in the register | built and measured apart from the repairs (register S2-P2): the receipts equal the captures; every career with a manager has more money for salaries. The bonus is rightly zero in the league |
| 4 | Followers stay the same for months | known gap, S1D-8 | the program says so in `finances` |
| 5 | A loan leaves the free salary budget as it was | as in the original: the owner's club pays on (static) | explained in the manual |
| 6 | Numbers of talks change when others end | handling | repaired: a number stays until its talks end |
| 7 | Closed talks show "?: over" | handling | repaired: they are gone from the list, and the end is told once, by its outcome |
| 8 | An objective reads "open DummyJudge" | handling | repaired: goals in our own words |
| 9 | A famous forward has no club at the start | as in the original: the game's own data give him only a national team | none |

Found by going through all logs and by repeating them:

| # | Finding | Class | What became of it |
|---|---|---|---|
| 10 | A player without a club never answers: nobody without a club could be signed | **fault** | repaired; signed, saved and loaded in a trial |
| 11 | Settled talks take the name of the next player who gets an offer; closing them would have removed his offer | **fault** (found while trying the repair of 1) | repaired; test `user_tracker_unit` |
| 12 | On 1 July both budgets rise a little more than the sale | as in the original: the month's income (captured) | explained in the manual |
| 13 | `finances` lists no competitions and no transfers after 1 July | as in the original (captured) | explained in the manual |
| 14 | Eight mails about the youth team on one day | as in the original: one for each player (static) | none |
| 15 | A second team ("B") bids for a player | as in the original: only a club and its own second team do not trade (static, probable) | none |
| 16 | Offers for a player stay open after his renewal, or after he announced his retirement | no rule against it in what we have read of the original (probable) | none |
| 17 | A scene calls one win and two defeats "not a bad start" | as in the original: points against what a club of this rank should have (its rule was run in the emulator) | none |
| 18 | The club stands last after 19 matches | chance: over 22 other seeds it takes as many points as clubs of the same strength | none |
| 19 | "exit" is not known; mail older than the last 20 cannot be found | handling | repaired |

- **Packages C, D and E:** the tested build is older than package E. None of the faults was repaired by these packages: master, with all three in it, still showed them before the repairs.
- **Verdicts:** automated correctness: three faults of the engine (1, 10, 11), repaired with tests. Fidelity: 2, 5, 9 and 12 to 17 stay; gate receipts (3) were missing and are built since. Integration: career, saves and program worked together over seven months. Play: complete without help from the code.
- **Acceptance: conditional** (project owner, 27 December 2026): package B is accepted when the blocking findings are resolved and the corrected program is verified. Met the same day by the check above.
