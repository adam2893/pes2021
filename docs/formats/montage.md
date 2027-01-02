# Parts of built faces (`Asset/model/character/face/montage`)

For players without a face of their own (16,365 of 18,452) the original puts a face together from parts. Reader: `src/engine/formats/montage/`; tests `montage_unit` and `montage_golden` (all files of the game). Everything is little-endian. Found in the files themselves; which program functions read them stands in the last section.

## Surfaces: `skin/Skin_<colour>_<shape>.bin`, `parts/FaceParts<part><number>.bin`

u32 16 (way to the streams), u32 number of streams (4), u32 12 (size of a value), u32 points; then for each stream u32 way, u32 meaning (2 place, 3 normal, 16 and 15 the two directions of the picture), u32 5 (three floats). No triangles. A skin has 1,712 points; the six shapes are the same for each of the colours and up to 8 mm apart.

## Lists of points: `parts/parts.bin`, `facebonepoint.bin`

u32 12, u32 lists, u32 28 (size of a row). A row: u32 entries, way to the name, way to four arrays and one empty way in this order: point of the model (u32), share (float), nothing (0), corner (u32), point of the part (u32).

- `parts.bin` has nine lists. `_ALL_` (1,813 entries) leads from a point of the model to a point of the skin (confirmed: the places agree to 0.003 mm in the middle). The others share a point out among the chosen parts; the shares of a point over the eight parts add up to 1.
- `facebonepoint.bin` has 31 lists of one point each, named by bones of the face (`skf_lip_b_l`, ...): where each bone of the face stands. Of a built face only the four edges of the lids are used (confirmed for these, `MontageFace_LidAngle`).

## The skull: `skull/skull.bin`

Three ways (12, 264, 284) to three sections; all further ways count from the beginning of their own section.

1. Bones: u32 12, u32 number (30), u32 8, then for each way to the name (`bone_00` to `bone_29`) and way to a matrix of 3 by 4 floats from the model's space to the bone's.
2. Points: u32 number (1,600, as many as the model of the face has), then ways to four shares (floats), four bones (u32), one u32 of marks (see below; 0 for most), and a point at the same place (seams of the pictures; itself if there is none).
3. Triangles: u32 number (2,840), way to three u32 each.

## Places of the bones: `skull/preset/resetFaceData.bin`, `baseFaceData1.bin`

u32 12, u32 number (40), u32 8, then way to the name and way to 96 bytes: matrix of 3 by 4 from the bone's space to the model's, place and size (three floats and one 0 each), turn in degrees. 28 bones of the skull (without `bone_02` and `bone_29`), six of the ears, two eyeballs, four lids.

## Model and program

The model is `facial.fmdl` in `Asset/model/character/#Win/common_package.fpk`: 1,600 points in four meshes (skin 64, shade of the eyes 40, lashes 156, skin 1,340). Its pictures are black stand-ins; the program puts composed ones in their place. `vexport.bin` and `texproj.bin` are not used by the program (no string of theirs found).

PES2021.exe 1.01.00: files 0x14198CDE0, record of a player 0x141AD9220, hair 0x141AD9BF0, pictures 0x141AD73B0, normals 0x141AD86D0. Another feature, for which no user was found, shapes the skull by 27 places (0x14198B570); players do not use it.

## How a face is built (`src/engine/scene/built_face.h`)

Confirmed: `built_face_golden` compares with the program's own code run in the emulator (61 faces, every place bit for bit) and with ten men out of a captured picture of the running game (all 1,600 points of each: places equal, normals and tangents to the precision of 16 bits).

1. **Row to files** (0x141AD9220, 0x14198ED30): skin by colour and shape, then upper lid, lower lid, nose, cheek, upper lip, lower lip, under the chin. `XX` is the part that changes nothing.
2. **Row to 76 values** (0x141ADA240): each is the place or size of one bone along one axis. A choice of 0, 7 or 14 means the low, middle or high limit, between them in a straight line; no slope or a choice of 15 gives zero. Six values (29, 39, 45, 48, 54, 75) are never set; 0 and 1 come from the brows. Lids are measured from the eye, corners of the mouth from the upper lip.
3. **Limits** (0x1419DA900, from the job's constructor 0x14198ED30): every place is brought between its low and its high limit. This step is needed: the depth of the outer brows has equal low and middle limits, so 6,735 players get zero in step 2, which would pull the brow 5 to 12 cm into the head.
4. **The job** (0x141991260): mix the skin and the parts into the common face (0x1419D2A70), set the bones (0x1419D5C00), seat the lids on the eyeball (0x1419D02D0), let the bones move the points (0x1419D6020), make the normals new from the triangles over all points at the same place (0x1419D2360), measure (0x1419CF170). The direction of the picture is taken from the common model again (reader 0x1423C8290) and laid flat against the new normal; only eyelashes and the shade of the eyes keep the one of the parts.

The unknown u32 of a point of the skull: bit 1, the point keeps its normal (eyelashes); bit 2, its normal points away from the middle of the eye (shade of the eye).

## The pictures of a built face (`src/engine/scene/face_picture.cpp`)

Confirmed for the colours: the layers and their order are read in 0x141AD73B0, and `face_picture_golden` compares with the finished pictures of ten men in a captured picture of the running game. The mean difference is 2.4 of 255 for a point and 1.8 for a block of sixteen. The game packs its result into blocks (BC3) and packs coarsely; ours stays as painted, which is a visible difference in thick dark beards. Mixing by the eye's scale of brightness, the other possibility, would be 3 to 6 apart. Every picture that the 18,452 rows name is there.

The canvas has 512 x 512 points; most files have 1,024 x 1,024 without smaller sizes, so that each point is the middle of four. In this order (`w` is a word of the row behind the player's number):

1. `face_skin/FaceSKIN<100 x colour + shape>Montage`, colour `w8` bits 8 to 10 (0 counts as 1), shape bits 11 to 15;
2. `eyelid/EyelidU<w8 bits 27 to 31, plus 1>C<colour>`, then `eyelid/EyelidL<w9 bits 0 to 3, plus 1>C<colour>`;
3. `wrinkles/Wrinkles01` or `02` by `w8` bits 24 to 26: 1 and 3 half as opaque (127), 2 and 4 in full, otherwise none;
4. `forehead/Forehead<w8 bits 16 to 18, plus 1>C<colour>`, and `chin/cleft_chin` if `w9` bits 21 to 23 are 3;
5. `eyebrow/Eyebrow<number>` with `Middle`, `Thick` or `Thin` (`w11` bits 14 and 15), number 3 x (`w9` bits 16 to 20) + (`w11` bits 30 and 31) + 1. Colour `w11`, six bits each from 8, 16 and 24; opacity 64 x (bits 22 and 23) + 63;
6. `beard/Beard<w8 bits 19 to 23>`, colour `w12`, six bits each from 12, 18 and 24, drawn (bits 30 and 31) + 1 times.

The first is copied, the next ones are mixed by their opacity (technique `Canvas_Default`). Brows and beard are grey pictures that take the colour (technique `Canvas_Overlay`): below the middle 2 x grey x colour, above it 1 - 2 x (1 - grey) x (1 - colour).

The picture of the surface is the skin's own, `FaceSKIN<...>MontageNml`, as it is (the ten men's are equal to the byte).

## The rest of a built head (`src/engine/scene/built_head.h`, `player.cpp`)

Confirmed by the same captured picture (all drawing calls of heads, textures told by their contents) together with 0x141A79C30 and 0x141A7CF90, which fill the materials by name:

- `fox_skin_mat` (face) and `fox_skin_edit_mat` (ears and sides of the head, in the model of the hair): gloss `face/common/head_<colour>_srm`, light through the skin `head_translucent_1`. The second has the colours `head_color_` with w, y, o, r, d, b for the colours 1 to 6.
- `fox_hair_mat`: `parts/<strands>_bsm_alp` with `_nrm`, `_srm`, `_trm` of the same kind of hair; `fox_head_shell_edit_mat`: `shell/<scalp>_bsm_alp` with `shell/S_<wave>_nrm` and so on. A band in the hair (`fox_hair_accessory_mat`) takes the pictures of the strands and a colour of its own.
- Colour of the hair: `w10`, six bits each from 14, 20 and 26, unless `w13` bits 12 to 15 name one of eight dyes (0x141A029C0), each with three colours: the hair's, one laid over and one multiplied. The hair's colour and the band's never fall below 4 of 255.
- `fox_eyeOcclusion_mat`: `EyeOcclusion00`. There are four; who gets another is not known (all fifteen eyes of the captured picture have this one).
- Colour of the eyes, for players with a model of their own too: `w13` bits 0 to 3, the picture `eye_color_sub_<number>` (0x141A7A5D0).
- The skin throws light back at a flat angle by its colour (0x141A86CA0): three sets for the colours 1 and 2, 3 and 4, 5 and 6.

- The neck is a model of its own, `neck.fmdl` of the common package (material `skin_head`), with the same pictures as `fox_skin_edit_mat`. Ten are drawn in the captured picture, one for each man without a model of his own; the other faces bring their necks.
- The models of the hair are drawn with their points as the files have them (all ten men, equal to the bit).

## What moves in a built face

0x141A770F0 gives the bones of the face what 0x141991260 worked out. It does less than for a face with a model of its own (`face_diff.bin`, 33 bones), but by the same function (0x1419F1B00):

- the eyeballs: how far each goes, and their size;
- nine bones of the lips. Three go with each of the skull's `bone_16`, `bone_17` and `bone_04`, in height and depth only, and grow with the face;
- the model of the mouth, which goes with `bone_16`;
- the turn of the four open lids: how steep the edge of the lid (`facebonepoint.bin`, lists `skf_eyelid_*2`) stands over the middle of the eye, plus 15 degrees.

Compared with the program's own code in the emulator for 61 players: eyes, mouth and lips equal to the bit, lids within 0.000005 degrees (`built_face_golden`).

Not built yet: six bones of the ears (`dsk_ear_*`), which the same function places and which only the model of the neck uses; the turn of both eyes from `w9` (0x1419DB3E0, 0x1419DB3F0), which the face's own data have too; the animated folds of the skin.
