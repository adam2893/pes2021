# ACB, AWB, ACF and HCA (sound of CRI ADX2) format note

Reader: `src/engine/formats/acb` and `src/engine/formats/hca`. Read from the game's own files of the menus; the structure of the command lists agrees with
XV2-Tools (MIT licence; read, not copied), the meaning of the commands was read in the program and is `probable` unless stated otherwise.
Tried on `SE_System`, `SE_Mode`, `BGM`, `BGM_P2P`, `DP` and `DP_Mode`. Files of other parts of the game (commentary, crowd) have not been looked at.
A name can stand in two banks: then the program takes the one of `DP` or `DP_Mode`, and otherwise the one of the bank opened last.

## Files
- **`.acb`**, a bank: one `@UTF` table (docs/formats/cpk.md) with one row, whose cells are again `@UTF` tables. In these files the header of a table
  has a version in the two bytes at +8 and the offset of the rows in the two bytes at +10; an archive's table has 0 in the version.
- **`.awb`**, streamed waves: starts with `AFS2`. Little endian: +5 size of an offset (2, 4, 8), +6 size of a number, +8 how many waves (4 bytes), +12 step of the places
  (2 bytes). From +16 the numbers of the waves, then one offset more than there are waves. Each place is rounded up to the step. Waves that are
  not streamed lie in the same form in the bank's cell `AwbFile`.
- **`.acf`**, the project: categories with a base volume, buses with a volume, and reactions (a category that plays makes another one quieter).
- **HCA**, the waves: version 2.00, 48 kHz, not encrypted. Loop points stand in the wave's own header. Decoder: clHCA (licence in `src/engine/formats/hca/COPYING`).

## From a cue to its waves
`CueNameTable` gives a name's row in `CueTable`; that one names a row of `SequenceTable`; a sequence lists tracks; a track has a list of events
(`TrackEventTable`) and each "play" event names a row of `SynthTable`, whose references are of kind 1 (a wave), 2 (another synth), 5 (a cue of another
file by its name in `OutsideLinkTable`, not followed: none of the five names linked to in the menus'
banks, among them that of the title's music, is a cue in any bank of the game) or 7 (another sequence). Every level can carry a list of commands that shapes all below it.

A command: number (2 bytes, big endian), length (1 byte), values (big endian).

| Number | Meaning | Values |
|---|---|---|
| 0 | end | |
| 2000 | play | kind (2: synth), row |
| 2001 | wait | 4 bytes, thousandths of a second |
| 1201, 1200 | loop begins, loop ends | the first with the number of rounds, 0xFFFF without end |
| 4000 | what the track plays dies away now | |
| 87 | volume | hundredths |
| 36, 40 | comes in, dies away | thousandths of a second, then a curve |
| 32 | band that passes | lower and upper cut-off in ten-thousandths; 0 is 24 Hz, 1 is 24 kHz, a logarithmic scale (the maker's public manual) |
| 65 | categories | 4 bytes each |
| 79 | limit | 1: what is asked for again while it plays is not started |
| 111 | level on a bus | name, ten-thousandths |

Loudness of a voice: all volumes of its way times the category's volume, the user's volume, the level on the bus and the volumes of bus and output.

## Left out, and said by the reader
`Cue::not_read` names the commands passed over although they change the sound: pan and distance (11, 14), references to other files, sequences that choose one of
several tracks. Curves are drawn as straight lines. The band is one filter section, a Butterworth band
of the first order, as in the program. The surround effect of the music's bus
is not made. Nothing has been compared with a recording of the original.
