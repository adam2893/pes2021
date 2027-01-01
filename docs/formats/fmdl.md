# fmdl, fpk, skl (models, packages, skeletons) format note

Readers: `src/engine/formats/{fmdl,fpk,skl}/`. Tests: `tests/engine/model_unit_test.cpp` (made-up files), `model_golden_test.cpp` (the game's files). All little endian.

Evidence: the table layout of FMDL 2.03 is taken from the format notes of pt-pc (MIT, see CREDITS.md), which describe the files of another game with the same engine.
Every model of PES 2021 1.01.00 was read with it (session of 2027-01-01): 7,681 models in the archives and 9,721 in the archives of stadiums, 56 of them, without a failure.
Layout and use of the fields below: `confirmed` by that count and by pictures, unless a line says otherwise.

## fmdl

Header of 0x40 bytes, then one row of 8 bytes per table and one of 12 bytes per buffer. Tables: bones 0, groups 1, meshes of the groups 2, meshes 3, materials 4, bone lists 5,
texture files 6, material parameters 7, shaders 8, vertex layouts 9, streams 10, elements 11, strings 12, boxes 13, file buffers 14, levels of detail 16, index slices 17.
Tables 18 and 20 are not understood and not read. Buffers: 0 vectors of the materials, 2 vertices and indices, 3 text.

Differences from the source of the layout, seen in PES 2021:

| Case | Files | What the reader does |
|---|---|---|
| Texture origin with two full floats (format 2) | the pitch | read as it is |
| Attributes in four full floats (format 0), a second and third colour, a binormal, six texture origins | 8 goal nets | Each row is a whole triangle: origins 0 to 2 are its corners, 3 to 5 their normals, the three colours their places in the texture, normal, tangent and binormal (usages 2, 14, 15) their tangents. The reader gives three vertices for each row (`Mesh::net`) |
| Indices that count up to three per row, past the rows that are there | the same 8 nets | they number the corners. The net is as it hangs at rest; the game moves it by a cloth simulation (`goalnet2L.cloth` beside the model, not read) |
| Bone numbers and weights, but no bones and no bone list | flags and trees whose names hold `va_`, `vat` | not skinned. The shader moves them with a texture; probable, the shader was not read |
| Helper bones (`dsk_*`) all at (0, 1.096, 0), some limbs in other places than in the skeleton | models of the players | the pose a model was built in is the one of the skeleton, not that of the model's own bone table |

## fpk

See `fpk.h`. Three packages of the game (`effect_st019_dr`, `effect_st019_nr`, `effect_st069_nf`) give their last file nine bytes more than the package has; it ends where the package ends.

## skl

See `skl.h`. `body.skl` of `Asset/model/character/#Win/common_package.fpk` has the 175 bones of a player in the pose his models were built in: legs spread by 7.0 degrees and arms lowered by
45.0 degrees against `body_anim_skel.ask`, the pose at rest of the clips. `body_render_skel.ask` has, for the 20 bones of the clips, the axes of `body.skl` at that pose at rest (its turns are in
the space of the model): trunk, neck, head and collars agree with `body.skl` within 0.02 degrees. So a joint `J` of a clip moves a vertex by `J * Q * inverse(rest)`, with `Q` from
`body_render_skel.ask` and `rest` from `body.skl`. Files: `confirmed`; that the game computes it this way: `probable`, not read.
Files of 12 bytes are skeletons without bones.
