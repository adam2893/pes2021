# Kits: the record, the letters, and how a shirt is printed

Read from the Windows program (addresses are of `PES2021.exe` 1.01.00) with the PS4 program as a second reading. `src/engine/formats/kit/` reads the record, `src/engine/scene/letters` and
`src/engine/scene/marking` put the print together. Status: **probable** unless a line says otherwise. The layout is read from the original's own code and gives the right picture for the
teams looked at; a comparison with a picture of the running original is still to be made (with stage G3).

## Files

- `common/character0/model/character/uniform/team/UniformParameter.bin`: all records. u32 count, u32 place of the list, then rows of u32 place, u32 length, u32 place of the name
  (`101_DEF_1st_realUni.bin`: team, competition, kit). Each record also lies alone in `team/<team>/`; all 2,280 are byte for byte the same (`kit_golden`). Which of the two the original opens is
  not known; we read the common file.
- 1,424 records are 120 bytes long: kits with textures of their own. 856 are 96 bytes long (`<team>_DEF_1st.bin`): kits painted from patterns and
  colours, see "Painted kits". 226 of 648 teams have only painted ones, 41 have both; we then take the one with its own textures (which the original takes is not read).
- Textures: `Asset/model/character/uniform/texture/#windx11/<name>.ftex`, with `_srm`, `_back`, `_chest`, `_leg`, `_name`, `_name_ex`. The installed list names three kits of team 5392 whose
  textures do not exist.
- `team/UniNameFontPermissions.bin`: which accents a team's `_name_ex` sheet has. u32 key (team from bit 14 on; the rest is 265 in all nine rows), u32 count, the letters.
- `info_name_font.bin` in `common_package.fpk`: rows of a letter, its large form, and up to four plain letters in one number.

## Record of 120 bytes (0x141EA3190)

| Place | Bits | Meaning |
|---|---|---|
| 0 | 0-11 | short sleeve: thousands the kind (0 `sleeve_short`, 1 `sleeve_long`, 2 `sleeve_half`, 3 `s_inner`), rest the number of the model |
| 0 | 12-23 | sleeve of a player with long ones, the same way; with kind 3 the short sleeve is worn over it |
| 3 | | hem of the shorts, `pants_NNN` |
| 10, 13, 16 | | three colours of 3 bytes (not used here) |
| 20, 21 | | collar with short and with long sleeves, `collar_NNN` |
| 20 | 16-20, 21-25, 26-30, 31 | number on the shorts: height, place across, size, which leg |
| 24 | 0-4, 5-9, 10-13 | number on the back: height, size, gap |
| 24 | 14-18, 19-23, 24-28 | number on the chest: height, place across, size |
| 24 | 29-30 | 1: only the long sleeve, 2: only the short one |
| 24 | 31 | tight shirt (`_tight` parts) |
| 28 | 0-1 | kind of captain's mark (not used here) |
| 28 | 2 | numbers below ten are printed with a nought |
| 28 | 3-8, 9-13, 14-16 | name: height, size, shape (0 straight, 1 to 3 bent, above: none) |
| 28, 32 | 17-31, 0-24 | places of the four sleeve badges (not used here) |
| 36 | 5-7, 8-9 | weave of the cloth (not used here), width of the letters |
| 40, 56, 72, 88, 104 | 16 letters each | textures: kit, back, chest, leg, name |

Small numbers stand for places between two limits; the limits are the original's table at 0x142B464D0 and 0x142B46590 (readers 0x141E58C80 back, 0x141E58D90 chest, 0x141E594A0 shorts, 0x141E59150
and 0x141E59240 name, 0x141E592B0 and 0x141E58F60 badges). `kit.cpp` has them beside each field.

## Painted kits: record of 96 bytes (0x141EA3190, first half)

The kit's picture is put together at 1024 x 1024 (0x1419E1750; on the PS4 0x2135520): from the lowest to the highest the whole shirt and five patterns, the whole shorts and four, the whole
socks and three, the whole collar and two. Each is a white picture of `Asset/model/character/uniform/edit/#windx11/` (`sh_`, `pa_`, `so_`, `ca_` with `base` or three digits), shown in one
colour where it is opaque. Number 0 is no pattern. Colours have six bits for each of red, green and blue, times four. `w12.20` is the word at byte 12 from bit 20 on.

| Layer | Pattern | Red | Green | Blue |
|---|---|---|---|---|
| shirt | | w12.20 | w12.26 | w16.20 |
| 1 to 5 | bytes 4 to 8 | w44.12, w44.18, w48.0, w48.6, w48.12 | w48.18, w52.0, w52.6, w52.12, w52.18 | w52.24, w56.0, w56.6, w56.12, w56.18 |
| shorts | | w16.26 | w20.20 | w20.26 |
| 1 to 4 | bytes 0 to 3 | w56.24, w60.0, w60.6, w60.12 | w60.18, w60.24, w64.0, w64.6 | w64.12, w64.18, w64.24, w68.0 |
| socks | | w24.20 | w24.26 | w28.20 |
| 1 to 3 | bytes 9 to 11 | w68.6, w68.12, w68.18 | w68.24, w72.0, w72.6 | w72.12, w72.18, w72.24 |
| collar | | w28.26 | w32.0 | w32.6 |
| 1, 2 | w28.10, w28.15 (5 bits) | w76.0, w76.6 | w76.12, w76.18 | w76.24, w80.0 |
| name `font/name00` to `12` | w40.28 (4 bits) | w40.18 | w44.0 | w44.6 |
| back `font/nb00a` to `12a` | w36.24 | w32.12 | w32.18 | w36.0 |
| chest `font/nb00b` to `12b` | w36.28 | w36.6 | w36.12 | w36.18 |
| shorts' number, the same files | w40.24 | w40.0 | w40.6 | w40.12 |

Letters number 0 are empty. Places, five bits each where nothing else is said, with the same limits as above: back height w24.0, size w24.5, gap w32.24 (4); chest across w20.5, height w20.0,
size w24.10; shorts left leg w32.31 (1), across w20.15, height w20.10, size w24.15; name height w92.6 (6), size w28.5, shape w32.28 (3). Collar model: 901 + w48.24 (4). Badges: words 12 and
16, bits 0 to 19. What the reader leaves alone (sleeves, hem of the shorts, weave) keeps its first value; we take model 1 for it (guess).

Left out: an emblem of the user's own, which is laid on top (only after editing); the kind of blending of the first layer and of the whole collar, which has a number of its own (5 and 1) that
is not followed to the graphics card.

## The print

The original draws one picture of 1600 x 256 for a shirt (0x1419E3C60): the name from 0 to 0.64 of the width (0x1419E1DF0), the number of the back to 0.88, the number of the chest in the upper half of the
rest, a small badge in the lower half. Shorts have a picture of 128 x 128 (0x1419E3A30). Digits: 0x1419E2C10 (gaps, the narrow 1, three digits) and 0x1419E4A90 (pieces of the sheet, which may lie or
stand). Letters: table at 0x142A96CE0, 78 letters on two sheets.

Where it lies on the cloth: 0x141A86310 (shirt: 0x1419A4D20 name, 0x1419A44F0 back, 0x1419A4BF0 chest) and 0x141A85FE0 (shorts, 0x1419A5000). The back of the shirt lies upside down in the kit's
picture, so the name is laid out turned by half a circle and the number of the back has a scale below zero.

How it covers the cloth is in the original's pixel shaders (`p_d8b93d05` shirt, `p_5df44e89` shorts) and written the same way in `p_scene.hlsl`.

Of our own: the pieces are laid over each other by their opacity. The original gives its three drawing calls the kinds 2, 4 and 6, which are not followed to the graphics card; only soft edges can differ.

## Mods

A pack for FootballLife with new teams works unchanged through `--mods`: its `UniformParameter.bin`, its textures and its own letters are taken (tried with teams 1027 and 5168, which the game has no such
kits for).
