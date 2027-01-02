# Sound: bounded study (2 January 2027, for milestone AU)

Asked for by the project owner on 2 January 2027: original menu music, menu sounds, file formats, rules of playback, an architecture for all
platforms, and which parts do not need the match engine. The project owner approved building part 1 (the menus) on the same
day: after the handover of Local Match to the integration and the acceptance of UI-11, and before UI-12. Nothing is built yet.
Confidence is given per statement: confirmed, probable or guess.

## 1. What the original uses

| Question | Answer | Confidence |
|---|---|---|
| Sound system | CRI ADX2: cue files (`.acb`), wave banks (`.awb`), one project file (`PES2021.acf`) | confirmed (read from the files) |
| Compression | HCA version 2.00, 48 kHz; loops stand in the header of the wave | confirmed for the menu banks |
| Encryption | none in the menu banks (cipher type 0, bank key 0) | confirmed |
| Can we decode it | yes: a menu sound and a song were decoded with a common tool and give sound of a sensible length | confirmed; not compared with the game's output |
| Menu sounds | bank `SE_System`: 56 cues, 23 waves, all in memory; bank `SE_Mode`: 149 cues, 99 streamed waves (scenes of the modes, start, title) | confirmed |
| Menu music | bank `BGM_P2P`: 26 streamed songs; bank `BGM`: 40 cues, 8 streamed (music of competitions, highlights, credits, start) | confirmed |
| List of songs | `Playlist.xml`: 25 songs with cue name, number, title, artist, start offset and fade values | confirmed |
| Match sounds | crowd, commentary, ball and whistle are in other banks; not looked at here | open |

## 2. How the original decides what to play

- **Menu sounds have numbers.** The program holds one table of 172 cue names; the number is the place in the table. 0 is the sound of a refused
  press, 1 decide, 2 cancel, 5 cursor, 7 page change, 20 the kick-off. Readings of earlier stages used such numbers before the table was known,
  and two of them (0 for a refusal, 20 for "Kick Off") agree with it. (probable)
- **A press asks for a sound by setting a mark for its number.** The sound manager goes through the marks once per pass and starts each marked
  cue once, so two requests for the same cue in one pass give one sound. (probable; assembly read, no second reading)
- **Where the number comes from:** one handler serves every page. Confirm gives 1, or 0 and nothing else when the entry is disabled; cancel 2,
  the left face button 4, the upper one 3, shoulder buttons 7, triggers 11, a pressed stick 12, Start and View none. A moved cursor gives
  5 unless the page sets another number (the main menu uses 24 and 25, the help window 68). A page with a sound of its own takes the
  mark back and sets another. (probable)
- **Menu music has a kind** from a table of 36: two kinds are lists of songs, one is silence, the rest name one cue each (Champions League,
  Europa League, Super Cup, South American, Asian and European competitions, results, highlights, credits, title). (probable)
- **Who sets the kind:** the title screen and the main menu by themselves; inside a mode one function decides from the mode and the
  competition of today or of the next match. The kind of a competition stands in the same table of the program that gives its kick-off times,
  which our engine already reads. (probable)
- **Songs come in random order without repetition:** each round draws an order over all chosen songs, and no song follows itself between two rounds.
  A song ends when what is left is shorter than its own "remaining" value; then it fades and the next one waits for its "wait" value. The start
  offset is used for the first song only. Title and artist are shown once per song. The PS4 program has the same seven states and the same rule. (probable)
- **Change of music** follows a table of nine cases, in milliseconds (fade out, pause, fade in): list to cue 2000, 2000, 0; list to silence 4000, 0, 0;
  cue to list and cue to cue 2000, 2000, 0; cue to silence 2500, 0, 0; silence to anything 0, 0, 1000. Asking for the same kind again does nothing. (probable)
- **Volumes are linear:** the setting divided by 15, one group per setting, in the order of the settings page. (probable)
- **A cue is a list of commands** (play, wait, loop, volume, attack, release, filter, place, groups, bus); all that occur in the menus' banks are read. (probable)
- **Still open:** the exact curve of the filter some menu sounds use; what the surround effect on the music does in two speakers; cues that point into
  another file. Nothing of this has been compared with a recording of the original yet, which part 1 has to do.

Cross-platform coverage: the table was looked for in the PS4 reference by one cue name without a hit. Windows alone was enough, because files
and table can be read directly. The player of the song list was read on both platforms and agrees.

## 3. Proposed architecture

1. **Readers in `src/engine/formats`** for the cue tables, the wave banks and HCA. They take bytes and give cues and samples. No platform code.
   For HCA an existing decoder is used if one fits (the project owner asked for reuse): its licence must allow it, it must build on every
   target without a large tool kit, and its output is checked against a second decoder. **Tried on 2 January:** `clHCA` from vgmstream is plain C without
   dependencies, its licence allows use and distribution with the notice kept, and it agrees with FFmpeg's own decoder on a whole song and
   all 23 menu sounds to 0.000004 (the two differ in sign only). It is the choice. FFmpeg stays a tool for tests and is not linked.
2. **One mixer in `src/engine`, for everything that sounds** that takes "start cue", "stop", "set volume of a group" and gives blocks of samples. It is deterministic, so a
   test can compare its output without a loudspeaker.
3. **One narrow platform interface**: "give me the next block of samples". SDL3 is its first implementation, as for picture and input. No SDL
   type goes above it. A build without sound uses an empty implementation.
   Sounds are played in named groups (menu, music, and later crowd, stadium, commentary, play) with a volume each, and a voice can have a
   place. So the later parts add banks and triggers, not a second sound system. Only what the menus need is built now.
4. **Interface:** the page system hands on the sound number of the focus and the music kind. It knows numbers and nothing about files.
5. **Files only through the virtual file system**, so a mod can replace a bank, a song or the playlist like any other file. Whether existing
   sound mods work is to be tested before it is claimed.
6. **The career never hears sound:** nothing in `src/game` may depend on playback, its timing or its random order. Songs in random order need a
   random source of their own, apart from the career's.

## 4. What is independent of the match engine

| Part | Independent | Milestone that needs it |
|---|---|---|
| Menu sounds | yes | AU, part 1 |
| Menu music, playlist, Soundtrack page, title strip | yes | AU, part 1 |
| Music of competitions in menus and draws | yes | AU, part 1 |
| Sounds of career scenes (mail, negotiations, results, two calendar sounds) | yes | AU, part 1 |
| Volume settings of the menus | yes | AU, part 1 |
| Anthems and music before and after a match | needs the match presentation | AU, part 2 |
| Crowd, ball, whistle, stadium voice | needs events and places of the match engine | AU, part 2 |
| Commentary | needs match events and its own study of how lines are chosen | AU, part 3 |

## 5. Part 1: order, checks, estimate

Part 1 is approved and comes between UI-11 and UI-12; it does not wait for the match engine. Checks: every cue of the 172 that exists in the banks
decodes; decoded samples agree with an independent decoder; each page's focus gives the number the original's data holds; a recording of the
original for songs, fades and volumes; then a play test by ear.

Estimate for part 1, work of this session only: 8 to 14 hours. Basis: three file readers of the kind already built here, one mixer, and a walk
through the existing pages. The widest uncertainty is the comparison with a recording (filter, surround effect, exact loudness).
Parts 2 and 3 are not estimated: their banks were not looked at.

**Open obligations kept in the register:** milestone AU, the soundtrack ticks without effect (UI-A11), the two calendar sounds.
