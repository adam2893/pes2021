# Kits: the record, the letters, and how a shirt is printed

Read from the Windows program (addresses are of `PES2021.exe` 1.01.00) with the PS4 program as a second reading. `src/engine/formats/kit/` reads the record, `src/engine/scene/letters` and
`src/engine/scene/marking` put the print together. Status: **probable** unless a line says otherwise. The layout is read from the original's own code and gives the right picture for the
teams looked at; a comparison with a picture of the running original is still to be made (with stage G3).

## Files

- `common/character0/model/character/uniform/team/UniformParameter.bin`: all records. u32 count, u32 place of the list, then rows of u32 place, u32 length, u32 place of the name
  (`101_DEF_1st_realUni.bin`: team, competition, kit). Each record also lies alone in `team/<team>/`; all 2,280 are byte for byte the same (`kit_golden`). Which of the two the original opens is
  not known; we read the common file.
- 1,424 records are 120 bytes long: kits with textures of their own. 856 are 96 bytes long (`<team>_DEF_1st.bin`): kits painted from patterns and colours. Those are **not read yet**.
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
