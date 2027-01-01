# Mods: how to use and make them

For players and makers of mods. State: 1 January 2027, stage UI-7. What is listed under "tried" has been tried; nothing else is promised.

## Using mods

1. The program looks for a folder `mods` inside the folder of the careers. `--mods <folder>` names another one.
2. Every folder in it is one mod. Put the mod's files there as they were distributed. Nothing is copied into the game's folder and the game's files are never changed.
3. The order is in `mods.txt`, a plain text in the mods folder, one folder name per line:

   ```
   # the first line wins
   my kits
   new menus
   ```

   A folder that is not listed is off. Without `mods.txt` all folders are on, in the order of their names, and the first one wins.
4. At the start the program writes `mods-report.txt` into the mods folder: which mods are on, how many files each one replaces, which files two mods both bring and who wins, and what could not be used.
5. `pes_host --data <Data folder> --check-mods --mods <folder>` writes the same report without opening a window, and reads every layout, picture, font, text file and the database of the mods once to find damaged ones.

To play without mods, rename or empty the folder. A career that was begun with another database should be continued with the same database: the career refers to its players and teams by number.

## What a mod can be

| Form | Where the files lie | Notes |
|---|---|---|
| plain folder | `my mod/common/…`, `my mod/eng/…` | the game's own paths; capital letters do not matter |
| addition to Sider | `my mod/livecpk/<name>/common/…`, with or without `sider.ini` | the folders of the lines `cpk.root` are used, the first line wins; without `sider.ini` the folders of `livecpk` by name |
| archives | `my mod/*.cpk` | by name, the last one wins; with a `DpFileList.bin` only the listed ones, in its order |

If a mod has several of these, loose files win over archives, as with Sider. Choose the folder that directly holds `livecpk`, `common` or the archives, not one above it.

An optional file `mod.ini` describes the mod:

```
name = My menus
version = 1.2
needs = base pack 1.0        ; another mod's folder, with the least version if it matters; several are separated by commas
cpk.root = files             ; folders with the game's paths, if they are not in the folder itself
```

If a needed mod is missing, off or older, this one is off and the report says so.

## What files can be replaced

Files are replaced whole: two mods cannot each change some players of the same table. The stronger one counts and the report names both.

| Files | Effect now |
|---|---|
| layouts `common/menu/…/*.bin` | used by every page that is rebuilt. Unknown additional parts are drawn or ignored, never an error. If a mod's layout lacks a whole part that the page needs, the game's own takes its place and the report says so |
| fonts `common/menu/font/*_fnt.bin` | used |
| pictures `*.dds`, `*.png` (emblems, faces, logos) | used wherever the rebuilt pages show them. DDS in BC7, DXT5 (BC3), DXT1 (BC1) or 32 bits without compression, with or without the game's wrapper |
| texts `<language>/string/all.str` | used; a text that is missing in the mod comes from the game |
| database `common/etc/pesdb/*.bin` | used by careers. If it cannot be read the career does not open, and the message names the mod |
| flow files `*.json` | not used yet: the rebuilt pages do not read them |
| kits and stadiums | shown in the match view in three dimensions (`--3d`), which is still a test view; also stadiums with a number the game does not have (`--ground st004`) |
| other 3D models, animations, sound, films | accepted and counted, no effect until the program shows such things |
| values of the match (`common/match/constant`) | not yet used by the match views |

A file that cannot be read gives way to the game's own, with a line in the report.

## What does not work, and will not

- Lua modules of Sider, libraries (`.dll`), changed programs and memory patches: they alter Konami's program, which does not run here. If a mod consists of files and modules, its files are used and the report names the modules that are not run.
- A change that an installer makes to `PES2021.exe`.

## Tried

See the table in `docs/ui7-plan.md`, section 6.
