# FOX2 scene files (`.fox2`, inside `.fpkd` packages)

What stands where in a stadium, its lamps and the settings of its light. Reader: `src/engine/formats/fox2/`. Checked on all 1,441 scene files of the 53 stadiums
(only the kinds of values listed here occur) and on one community stadium. Confidence: confirmed by reading every file whole, except where marked.

Little-endian. Head: u32 `0x786f62f2`, u32 version 53, u32 number of entities, u32 way to the table of texts, u32 way to the first entity (32).

| Entity, from its start | |
|---|---|
| +0 u16 | size of the head, 64 |
| +10 u32 | address, by which others point at it (+14 u64: always 0) |
| +28 u64 | code of the class name |
| +36, +38 u16 | numbers of fixed and of added properties |
| +40 u32 | way to the first property; +44 to the added ones; +48 to the next entity |

| Property, from its start | |
|---|---|
| +0 u64 | code of the name |
| +8 u8, +9 u8 | kind of value; container: 0 fixed, 1 row, 2 map, 3 list |
| +10 u16 | number of values |
| +12 u16, +14 u16 | way to the first value (32); way to the next property |

Kinds: 1 u8, 4 i32, 5 u32, 8 float, 10 yes or no, 11 text, 12 path, 13 pointer (u64 address), 14 point, 15 four numbers, 16 turn (x, y, z, w), 19 colour, 20 file, 21 handle, 22 link
to an entity of another file (package, file, name, address; 8 bytes each). Texts are u64 codes. In a map the code of the key stands before each value and the next pair begins at a
multiple of 16. The table of texts is a row of u64 code, u32 length, letters, ended by code 0. It leaves out the empty text (`0xb8a0bf169f98`), and files of mods leave out others.
