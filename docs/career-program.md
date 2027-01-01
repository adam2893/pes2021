# The career program: how to start it and its commands

A Master League career you play by typing. It uses your installed PES 2021 (version 1.01.00) for all names, texts and data and changes nothing in it.
Your matches are decided by a stand-in, not by a match engine, and the program says so each time; there is no menu, picture or sound yet.

## Start

Build once, from the repository's folder (needs CMake, a C++ compiler and SDL3):

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2 --target pes_host
```

Start it with the game's `Data` folder (the one inside the folder that holds `PES2021.exe`):

```
./build/pes_host --data "eFootball-PES-2021/eFootball PES 2021/Data" --career
```

| Option | Meaning |
|---|---|
| `--saves <folder>` | where your saves lie; without it, the folder your system gives programs for their files |
| `--language <folder>` | the language of the game's texts, as the installed game names it (`eng` is the default; the program with menus starts in the language chosen in its settings) |
| `--script <file>` | reads the commands from a file instead of the keyboard; the program ends with the file |
| `--plain` | no line editing, history or Tab when typing |
| `--no-log` | no log of the session |

The typed career never saves by itself, also when Auto-save is switched on in the career's menu.

Reading the game's files takes some seconds. Then type `help` at any time for the list of commands.

## The same with the original's menus

`--menu` in place of `--career` opens the window with the original's screens, built from your own game files. Both programs read and write the same saves.

| Keyboard | Controller | What it does |
|---|---|---|
| arrows | cross, left stick | go through a page |
| Enter, X, Space | A | confirm |
| Escape, D | B | return |
| A | X | the button named at the foot, such as "Sort" |
| W | Y | the mailbox in the career's menu, else what the foot says |
| Q, E | LB, RB | turn pages |
| Z, C | LT, RT | turn lists |
| B | View | Help, where the foot names it |
| comma, full stop | right stick to the left and right | the other formation in the game plan |
| R | right stick pressed | automatic line-up in the game plan |

A choice that this program does not have yet is answered in the title of the window.

## A first career

```
clubs united              find a club and its number
managers                  the managers you can play as, with their numbers
new 101                   begin with club 101; other settings below
squad                     your players, each with a number such as #1234
next                      go on to the next stop
answer 1                  answer the scene that waits, when one asks you something
save                      keep the career
quit
```

Players can be named by number (`player 1234`) or by a part of the name (`player silva`); capitals and accents do not matter (`fabio` finds `FÁBIO`). When a
name fits several, the program lists them with their numbers and does nothing else; commands about your own players look among them first. The same holds
for clubs and competitions.

A career begins on 1 July 2020. In the big European leagues the first `next` leads to 1 August. An offer made on the very first day lapses until then, so
begin your business in August.

**Typing:** the up and down keys bring back earlier lines, the left and right keys move in the line, and Tab completes commands, settings and names (twice Tab
lists what fits). `buy bru` + Tab gives the names that begin so. This needs the system's libedit when the program is built (macOS has it); without it the
program works the same with plain lines.

Money is typed and shown in full (`12,500,000` or `12500000`), in whole hundreds. Dates are written `2020-08-31`.

## Examples

The numbers of players and talks are only examples; take yours from `squad`, `find` and `offers`.

**Manage the squad**

```
squad                             your players: rating, condition, stamina, morale, salary, end of contract
player 1234                       one player with abilities, skills and training
list 1234 transfer                put him on the transfer list; "list 1234 off" takes him off
list 1234 refuse                  no offers for him, please
train 1234                        what he can train
train 1234 7                      train him towards style 7 of that list
train 1234 speed=3 shooting=2     or give five points to areas
skill 1234                        skills he can learn; "skill 1234 85" starts one
```

**Search for players**

```
find silva                        every player with that name part, your own first
squad arsenal                     the players of another club
player 5678                       value, salary, contract, abilities
scout 1 on group=forwards area=brazil by=developing      send a scout
scouts                            his orders, and what he found some weeks later
```

**Buy a player**

```
buy 5678                          the offer goes out with the terms the game proposes
next                              days pass; the answer shows when it is there
offers                            b1 is your purchase; what his club and he say to your terms
accept b1                         when both agree, or when you agree to what they want
counter b1 fee=12,500,000 salary=2,400,000       otherwise: a better offer; what you leave out stays
```

`loan 5678 option=yes` asks for him on loan with an option to buy; `exercise 5678` uses the option later. `end b1` breaks the talks off.

**Sell a player**

```
offers                            s1 is an offer for a player of yours
counter s1 fee=8,000,000          ask for more
accept s1                         or "end s1"
```

**Renew a contract**

```
squad                             the last column: end of contract
renew 1234                        with the terms the game proposes
renew 1234 salary=3,000,000 goal=5,000        or your own salary and bonuses
next
counter r1 salary=3,400,000       when he wants more; or "accept r1" to give it
accept r1                         when he agrees; "refuse r1" lets the contract end
```

**Go on in time**

```
next                              to the next stop: a match day, news, a scene, an answer in talks
next 5                            five stops
go 2020-10-01                     to a date; stops earlier when something needs you
answer 2                          the answer to a scene
save                              any time no scene waits
```

## Settings of a new career

`new <club> setting=value ...`, all optional:

| Setting | Values | Default |
|---|---|---|
| `manager` | a number from `managers` | the first one |
| `name` | your name, `"in quotes"` when it has blanks | the manager's |
| `budget` | 0 to 4, small to large | 2 |
| `transfers` | how often other clubs trade, 0 to 4 | 2 |
| `negotiation` | how hard talks are, 0 (easy) to 4 | 2 |
| `salaries` | `annual` or `weekly`: how salaries are shown on the pages | `annual` |
| `currency` | `yen`, `euro`, `dollar`, `pound` or `real`: what the pages show amounts in; fixed for the career | `yen` |
| `level` | how strong the other side plays in your matches, 0 (Beginner) to 6 (Legend); the matches here are decided by a stand-in, which does not use it yet | 2 |
| `minutes` | the length of a match, 5 to 15, 20, 25 or 30; not used yet either | 10 |
| `attire` | `suit`, `shirt` or `sportswear`; kept, not shown | `suit` |
| `window` | `on` or `off`: transfers in the first window | on |
| `stops` | during a transfer window: `progress`, `every` (day), `5days`, `never` | progress |
| `lineup` | `club`: the club's own players; `original`: the Master League's made-up players | club |
| `league` | the league's number, only for a club that plays in none | |
| `country` | your nationality, a country's number: its national team may ask you | none |
| `seed`, `seed2` | numbers that make a career repeatable | by chance |

Whether the career starts in July or in August follows from the club's league, as in the original.

## Commands

**Time**

| Command | What it does |
|---|---|
| `next [n] [accept=yes]` | on to the next stop, or `n` stops; days on which nothing waits for you pass by. An offer that cannot be refused (full release fee, or free at the end of a contract) has to be accepted first: in the talks, or all together with `accept=yes` (also with `hour` and `go`) |
| `hour` | on a transfer deadline day: one hour passes |
| `go <date>` | on to a date; stops earlier when a scene, an answer in talks or the transfer deadline day needs you |
| `answer <1, 2 or 3>` | answers the scene that waits; until then only looking is possible. The first press conference asks twice |

On a transfer deadline day you have 12 hours. Offers and answers take hours, and the other clubs work on in between. `hour` lets one
hour pass without doing anything, `next` ends the day.

**Looking**

| Command | What it shows |
|---|---|
| `status` | date, club, money, next match |
| `headlines` | the news report of this stop |
| `settings [setting=value ...]` | the general settings of the career; with some of `transfers`, `negotiation`, `budget`, `salaries`, `level`, `minutes`, `stops` it changes them. Transfers in the first window and the currency are fixed when the career begins |
| `squad [club]` | the players of your club or another one |
| `tactics [club]` | the coach's three sets of three formations with their settings, and the six set-piece takers. Settings and roles are numbers here; the pages of the game plan name them |
| `plan [change] [tactics=1..3] [formation=1..3]` | your game plan: the eleven, the bench, the support settings; with one change of it (`plan help` names them: swap, list, place, fluid, style, instruct, switch, slider, captain, taker, join, choose, support, auto, copy, store, load, default). The same rules as the pages. The tactics do not change a match yet; the eleven and the bench do |
| `player <player>`, `find <part of a name>` | one player with abilities, skills and training; players of every club |
| `table [competition]`, `competitions` | a league's table; your competitions |
| `match` | your next match: both teams with their elevens, competition, ground, kick-off, and what happens when it is level. Who is injured on the day of the match is replaced in your eleven; he does not come back into it by himself, as in the original |
| `view` | the match engine's test view of that match, in a window; decides nothing (see below) |
| `fixtures [n]`, `results [n]` | your next and your last matches |
| `news [number]` | your mail, newest first, `*` = not read yet; with a number, the whole text (it counts as read then). The box keeps 128 mails and is saved |
| `finances`, `objectives` | budgets and income; what the owner wants, in our own words |
| `offers` | all talks about players: `b1` you buy, `s1` you sell, `r1` a renewal. Talks keep their number until they end; after `load` they are numbered afresh |
| `scouts`, `jobs` | your scouts and what they found; who offers you a post |

**Money**

| Command | What it does |
|---|---|
| `budgets [<line>]` | shows which budget takes gate receipts, sales, prizes, the owner's bonus and contract options; with the number of a line, that one goes to the other budget from now on |
| `shirt [<player> <number>]` | a player's number, exchanged with whoever has it; without them: who has which number |
| `favourites [<player> [off]]` | your favourite players, eleven at most; one is registered from the next day on, and his page keeps his diary |

**Players**

| Command | What it does |
|---|---|
| `buy <player> [exchange=<player>]` | offers for a player; with a player of yours in exchange |
| `loan <player> [term=short] [option=yes] [option-salary=]` | asks for him on loan, for half a season with `term=short`, with an option to buy (`option=` also takes a fee) and his salary then |
| `exercise <player>` | buys a player you have on loan by that option |
| `accept <talks>` | agrees: the purchase that was accepted, an offer for your player, a renewal |
| `counter <talks> [fee=] [salary=] [until=] [release=] [appearance=] [win=] [goal=] [cleansheet=] [exchange=] [option=]` | a new offer; what you leave out stays |
| `end <talks>` | breaks talks off |
| `release <player> sure=yes` | ends a player's contract today; the severance comes from the transfer budget |
| `renew <player> [salary=] [until=] [release=] [appearance=] [win=] [goal=] [cleansheet=]` | offers your player a new contract; without terms, the ones the game proposes |
| `refuse <talks>` | lets a contract run out |
| `list <player> transfer`, `loan`, `above`, `refuse` or `off` | on the transfer or loan list, only offers above his value, no offers, or none of it |

A purchase has two steps, as in the original: the offer goes out, the answer comes some days later, and `accept b1` makes it final. After a refusal you have
that day for a better offer; then the talks are over. Talks end without you when their day (`until`) passes.

As in the original:

- There is one set of talks about a player you want. While it is open no second offer for him goes out; change your terms with `counter`. After you broke
  talks off, or his club did, he cannot be asked again before the next stop.
- A renewal that waits for you is accepted by itself, on the player's terms, when the transfer window closes. The program says so on that day; `end` prevents it.
- A player on loan costs his fee, and nothing of your salary budget: his club goes on paying him.
- Budgets move at the end of a month, when the income of the month is booked. On 1 July the lists of competitions and transfers in `finances` begin anew.
- `gate` in `finances` is what your home matches took in the season. A share of 5 to 30 in 100 goes to the salary budget at the end of the month: most for a win
  against a club ranked above yours, less against a rival. How many people come depends on both teams' strength, how well known your players are and the seats of the ground.
  A full ground is confirmed by recordings of the original. The number on a ground that stays partly empty is read from its code only, not seen running yet. A match on a neutral ground brings nothing, also when you stand first (ties of the national cup, finals); `match` names the ground.

**Training and scouts**

| Command | What it does |
|---|---|
| `train <player>` | lists what he can train |
| `train <player> <number>` | trains him towards a playing style; 0 is balanced |
| `train <player> shooting=2 speed=3` | focused training: five points on `shooting`, `passing`, `dribbling`, `defence`, `speed`, `strength`, `goalkeeping` |
| `skill <player>`, `skill <player> <number, or off>` | lists the skills he can learn; the one he learns now, one player at a time; who can learn what is the original's rule |
| `scout <1, 2 or 3> [on or off] [group=] [position=] [area=] [by=] [budget=]` | a scout's orders; `scouts` shows them, and a wrong word lists the right ones |

**Your posts**

| Command | What it does |
|---|---|
| `jobs`, `take <team>`, `drop club` or `drop nation`, `ask <club>` | offers of clubs and national teams; choose one; give the choice up; ask a club yourself |

**Saves**

| Command | What it does |
|---|---|
| `save [slot]`, `load [slot]`, `saves` | slots 1 to 9999; the last one used is the default |
| `load <slot> previous` | the save before the last one of that slot |
| `delete <slot> sure=yes` | removes a slot for good |

A damaged or incomplete file is refused with its reason, and the save before it stays. While a scene waits for its answer nothing can be saved.
`load`, `new` and `quit` (or `exit`) ask for `sure=yes` when the open career has changed since it was saved.

A save holds the career but no random numbers, as in the original: a match played again after `load` may end differently. `chance <number>` as the first
command of a session fixes them; the same commands then give the same session.


## The test view of a match

`view` opens a window beside the career with your next match as the match engine can show it by now. Both elevens stand on the pitch where their positions
lie. You steer one of your own players with a ball, with the abilities he has in the career. You are alone with it: the others are marks, nobody receives a
pass. After a pass run after the ball yourself. `N` or the cross to the right starts again with the next player and the ball at his feet; `Backspace` or Start
brings the ball back, also when it has left the pitch.

- **It decides nothing.** `next` plays the match as before, with the stand-in. What the view reports back is a match that was broken off, and the career
  does not take such a report. The career, its random numbers and its saves stay as they were.
- **What is missing:** the other players only stand there, the ball passes them; no opponents, goalkeepers, referee, clock or goals. Where they stand is one plain
  place for each position, not the formation of the tactics. Form and stamina do not change the abilities there yet. Kits, names and pictures are plain.
- **Controls:** as in the window's lowest lines. The keyboard works without a controller.
- For checks without a window: `view frames=54` lets each of your eleven sprint for so many frames (54 are a second) and prints the metres;
  `view picture=file.bmp` writes the first picture. A session from a file (`--script`) passes over a plain `view`.

## When something goes wrong

Every typed session writes a log into the folder of the saves (`log_<date>_<time>.txt`; its name is shown at the start). It holds what is needed to repeat
the session: version and commit of the program, hashes of the game's database, the number all chance of the session comes from, the settings of the career,
every line you typed, saves and loads, refusals, errors and rules that are not built.

- **To note something while playing,** type a line that begins with `#`: `# the table looks wrong here`. It goes into the log and does nothing else.
- **To report a problem,** the log is enough when the career began in it. Otherwise all logs since the career began are needed: keep them with the saves.
- **To repeat a session,** give the log back as a script, with an empty folder for the saves; several logs one after the other, oldest first, into the same
  folder: `./build/pes_host --data ... --career --saves <empty folder> --script <log>`. After every command the log holds a fingerprint of the career; the
  program ends with an error at the first one that differs.

Every match of yours stands in the log with its start number and its whole report. A repeated log uses these reports and does not play the matches again, so
an old session can still be repeated when the match engine has changed. That holds for the match only: when a rule of the career changes, an old log repeats
exactly only in the build that wrote it.

The log is a script: commands as typed, and lines `#{...}` with one JSON object each for everything else.

**For tests**: `check` prints the career's fingerprint (`check <fingerprint>` ends the program with an error when it differs); `unported` lists the parts
of the original this career met that are not built.

## What a refusal means

`Refused:` and a sentence of the game: the original's own check says no, in its own words. A sentence without the game's tone is the program's: a word it
does not know, or something the original's menus would not offer. `not possible in this version` names a rule that is not rebuilt; nothing has happened then.

## Not in it

Known faults in careers whose matches are simulated (none you play here): the players miss the training progress a match gives, and an injured player can start. What your players do in
a match does not raise abilities yet.

Followers won or lost by results, the emergency list, the squad of a national team, and a match you play yourself.

Your matches are decided by a stand-in with the line-up the game picks: the rules the original has for matches between two computer clubs, without tactics,
substitutions, set-piece takers, weather, referees, cards and injuries, and without the minutes of the goals.
