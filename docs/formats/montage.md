# Parts of built faces (`Asset/model/character/face/montage`)

For players without a face of their own (16,365 of 18,452) the original puts a face together from parts. Reader: `src/engine/formats/montage/`; tests `montage_unit` and `montage_golden` (all files of the game). Everything is little-endian. Found in the files themselves; which program functions read them stands in the last section.

## Surfaces: `skin/Skin_<colour>_<shape>.bin`, `parts/FaceParts<part><number>.bin`

u32 16 (way to the streams), u32 number of streams (4), u32 12 (size of a value), u32 points; then for each stream u32 way, u32 meaning (2 place, 3 normal, 16 and 15 the two directions of the picture), u32 5 (three floats). No triangles. A skin has 1,712 points; the six shapes are the same for each of the colours and up to 8 mm apart.

## Lists of points: `parts/parts.bin`, `facebonepoint.bin`

u32 12, u32 lists, u32 28 (size of a row). A row: u32 entries, way to the name, way to four arrays and one empty way in this order: point of the model (u32), share (float), nothing (0), corner (u32), point of the part (u32).

- `parts.bin` has nine lists. `_ALL_` (1,813 entries) leads from a point of the model to a point of the skin (confirmed: the places agree to 0.003 mm in the middle). The others share a point out among the chosen parts; the shares of a point over the eight parts add up to 1.
- `facebonepoint.bin` has 31 lists of one point each, named by bones of the face (`skf_lip_b_l`, ...): where each bone of the face stands (probable).

## The skull: `skull/skull.bin`

Three ways (12, 264, 284) to three sections; all further ways count from the beginning of their own section.

1. Bones: u32 12, u32 number (30), u32 8, then for each way to the name (`bone_00` to `bone_29`) and way to a matrix of 3 by 4 floats from the model's space to the bone's.
2. Points: u32 number (1,600, as many as the model of the face has), then ways to four shares (floats), four bones (u32), one u32 of unknown meaning (0 for most), and a point at the same place (seams of the pictures; itself if there is none).
3. Triangles: u32 number (2,840), way to three u32 each.

## Places of the bones: `skull/preset/resetFaceData.bin`, `baseFaceData1.bin`

u32 12, u32 number (40), u32 8, then way to the name and way to 96 bytes: matrix of 3 by 4 from the bone's space to the model's, place and size (three floats and one 0 each), turn in degrees. 28 bones of the skull (without `bone_02` and `bone_29`), six of the ears, two eyeballs, four lids.

## Model and program

The model is `facial.fmdl` in `Asset/model/character/common/#Win/common_package.fpk`: 1,600 points in four meshes (skin 64, shade of the eyes 40, lashes 156, skin 1,340). Its pictures are black stand-ins; the program puts composed ones in their place. `vexport.bin` and `texproj.bin` are not used by the program (no string of theirs found).

PES2021.exe 1.01.00: files 0x14198CDE0, skull and its 27 values 0x14198B570, record of a player 0x141AD9220, hair 0x141AD9BF0, pictures 0x141AD73B0, normals 0x141AD86D0. Open: what the 27 values do to the bones, and how the pictures are composed.
