# Stadiums

Loader: `src/engine/scene/stadium.{h,cpp}`. Tests: `fox2_unit`, `stadium_golden` (all stadiums by day and by night in the rain). Addresses are of the Windows program 1.01.00.

An archive `Asset/model/bg/st<number>.cpk` holds one stadium: 54 in the game, of which st058 is empty and st048 is the ground without stands. Beside it `common.cpk` and
`common_ext.cpk` hold what all share. Each part is a pair: `.fpk` with the models, `.fpkd` with the scene files (`docs/formats/fox2.md`) that place them.

| Package under `st<number>/` | What | Here |
|---|---|---|
| `#Win/st…` | stands, roof, surroundings; layers of baked light | drawn, without the baked light (G7) |
| `#Win/st…_{d,n}{f,r}` | what differs by day or night, fine or rain | the one that fits |
| `pitch/`, `tv/`, `cornerflag/…_<team>` | pitch; screens; a home team's own flags | drawn; the screens stay empty |
| `scarecrow/` (and `_cl`) | photographers, cameras, chairs | the first drawn |
| `staff/`, `cheer/`, `big_flag/`, `standsFlag/`, `audi/` | people who move, banners, flags, places of the crowd | not yet (G9) |
| `light/…_{af,ar}` | sun, exposure, glow and colour tables by the hour, all lamps, computed sky | glow and tables (`docs/formats/light.md`); the rest in G7 |
| `common/ad/#Win/ad_<stadium>_{normal,acl,olc,eu}` | names and logos on walls | `normal` |
| `common/bill/<set>/` | boards round the pitch | by the rule below |

**Models.** The entities `StadiumModel`, `EnlightenStadiumModel` and `BillModel` name a file and a place. The program gives the numbers their names itself where it registers the class
(0x141900550, confirmed): direction FRONT, BACK, LEFT, RIGHT, CENTER, DEFAULT; kind STAND_LOWER, STAND_MIDDLE, STAND_UPPER, CHEER, STAFF_BILL_FACE, STAFF_BILL_BACK, STAFF_SCARECROW_A to C,
STAFF_CAMERAMAN, STAFF_STEWARD, STAFF_COACH, STAFF_CRANECAMERA, STAFF_OTHERS, GAME, DEMO, PK, DEFAULT; draw mode NORMAL, SHADOW_ONLY, DISABLE_SHADOW; demo group NONE, BENCH,
DEMO_ROUTE, STAND, OTHER_CAMERAMAN, OTHERS, NOT_DEMO1, OUTSIDE. DEMO models are left out of a match.

- Place: scale, turn, shift, then the parent's, if the entity has one. A pivot is the point that turn and scale leave in place (probable: photographers and chairs stand right). The
  shear of 80 entities is not applied.
- Flags: bit 1 means visible (probable: the models without it are second copies made of all others of a group). Bit 0 is not read: the captured lamps hang on their parents although it is off,
  and no model in six stadiums has a parent (2,069 looked at).
- A name with `_ForSnow` is a snow model (0x1419b1730, confirmed). Puddles are known here by their shader and left out in dry weather (guess).

**Boards.** `common/bg/model/bg/bill/config/config.xml` is a list of conditions. The first one that fits counts (0x141a0bcd0, confirmed): each of `stid`, `compeid`, `region`, `language`,
`title` and `onlinestatus` must be -1 or equal; `hometeamid` must be -1, or the home team with `teamexclusion` 0, or any other team with 1. Called by 0x141ecb8e0, which makes the path
of the package. Open: which `onlinestatus` a match without a line has. The rules that ask for 0 give the boards with films; here rules that ask for it are passed over (PH-G9).

**Mods.** A stadium of Sider's stadium server has the same paths under `Asset/`, often with a number the game does not have. Its folder works as a mod without changes: Anfield (st004)
of SP Football Life 2027, 444 files, was drawn with `--mods <folder> --ground st004`.
