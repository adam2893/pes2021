# Shaders and their tables

Readers: `src/engine/formats/shaders/`. Translation: `src/platform/sdl/shader_translation.{h,cpp}`. Use: `src/platform/sdl/material_ways.{h,cpp}`, `scene_renderer.{h,cpp}`.
Tests: `shaders_unit` (made-up files), `shaders_golden` (all files of the game), `shader_translation` (every program on the graphics card), `shader_replay` (a captured picture, below).
Nothing of the original is kept in the repository: programs and tables are read from the user's files when the game runs.

## Containers (`*.fsop`), confirmed on all files

Programs one after the other up to the last byte of the file:

```
u8   length of the name with its closing zero
     name, zero
u32  size, then the vertex program   every byte ^ 0x9c; a compiled Direct3D 11 program (DXBC)
u32  size, then the pixel program    the same
```

1,061 different programs. Names are compared without regard to capitals.

## Tables (`*NoLnm_dx11.lua`), confirmed on all files

Lua text of plain values. Three lists (1,678 techniques, 1,397 assignments):

- `ParameterPackingList`: for a technique the names of its parameters, of its pictures in the order of the slots, and `packing`: for each number that the pixel program reads in block 4,
  which parameter times 4 plus which of its four numbers. `MatParamIndex_*` is handed over divided by 255.
- `ShaderAssignList`: technique and pass (`Deferred`, `Deferred_Decal`, `Forward`, `ShadowMap`, `Deferred_Depth`) to program.
- `ShaderTechniqueReplaceInfoList`: a technique gives way to a plainer one when named parameters have certain values.

## What the programs are given (from captures of the running original, confirmed)

| Block | What |
|---|---|
| 0 | size of the picture less one point each way, and the size itself |
| 2 | camera: matrices of this picture, eye, exposure (480 bytes); vertex and pixel programs read the same one |
| 4 | the numbers of the material, at most 32 rows |
| 5 | place of the model now and in the picture before |
| 6 | up to 32 bones, now and before |

Pictures 0 to 7 are the material's, by the table. 9 is the shade that the surroundings throw (white here), 12 the air (clear here), 15 an ordering pattern of 8 x 8 points.
Vertex programs that read pictures take the first ones of the list.

Samplers 0 to 7 belong to the picture of the same number: repeated or clamped as the material says. The others are fixed: 8 nearest point, 10 linear, both repeated; 9 and 11 the same, clamped;
12 and 14 along the slant with up to 16 readings, repeated; 13 the same, clamped; 15 compares depths. 0 to 7 and 12 to 14 take a picture a quarter of a level finer. SDL cannot say that to
Metal's samplers, so on a Mac the shift is written into the translated program (`level_shift`); without it surfaces at a distance are softer than the original's.

## What they write

Solid parts and stickers go into five pictures of the same size, through a window that is one point smaller each way. Depth runs from 1 (near, 6) to 0 (far, 4000).

| Picture | Form | Holds |
|---|---|---|
| 0 | BGRA8 | colour |
| 1 | RGB10A2 | direction in the camera's space, folded into two numbers of 11 bits (the lowest bits stand in the fourth number), and a number of the program's own |
| 2 | BGRA8 | roughness (probable), strength of the shine (probable), one of the program's own, `MatParamIndex` |
| 3 | RG16F | movement since the picture before, in points |
| 4 | RG11B10F | light of its own, times the exposure |

Stickers are laid over by their fourth number: they change the colour, the first two numbers of the direction and the first three of the third picture, nothing else; those with `_Wet` in
their name add. Clear parts
are drawn afterwards into the lit picture, their colour already multiplied by their cover.

## The comparison with the original (`shader_replay`)

`private-reference/gfx-scope/replay_export.py 142802` writes the 780 draws of a captured match by night (corners, blocks, pictures, samplers) and the five pictures the original made of
them (Direct3D 11, drawn by WARP). The test feeds the same draws to the translated programs in our drawing states. It needs `PES_REPLAY=<folder>` and is skipped without.

Result of 2027-01-02, Mac (Metal), 777 of 780 draws:

| Picture | Within | Share | Far off | Share | Mean difference |
|---|---|---|---|---|---|
| colour | 0.030 | 99.70 % | 0.10 | 0.010 % | 0.0012 |
| direction | 0.030 | 99.71 % | 0.10 | 0.006 % | 0.0015 |
| material | 0.060 | 99.60 % | 0.20 | 0.004 % | 0.0039 |
| movement | 0.05 points | 100 % | 0.5 points | 0 | 0.0000 |
| own light | 0.002 | 99.95 % | 0.02 | 0.003 % | 0.0000 |

The limits in the test were set after seeing these figures: 99 % within, 0.1 % far off, and a mean difference of 0.002 (own light 0.0002, material 0.005). What remains is scattered over fine
grained surfaces seen at a slant, to both sides, and changes with the number of readings of the sampler: the two cards filter differently (probable).

Not covered or open:

- The three draws of the crowd ask for more than is built yet (instances, buffers; G9). Their points, 4.4 % of the picture, are left out of the figures.
- On the light stripes of the far turf the strength of the shine comes out up to 3/255 too strong, and the material's number 0.3/255. Not the cause: the level of the table of shines, the number
  of readings, the rounding of compressed pictures.
- The comparison shows that programs, blocks and states are right for given inputs. That our own renderer gives each material the same inputs was checked for players' clothes, the pitch and
  the camera only, by reading the captured blocks.
- Seen on a Mac only. Windows (Vulkan) builds from the same code and has not been run.

`pes3DFW_Glass3` (panes of st002 and st048) reads block 3, which is not built; it is drawn with our own plain shader (PH-G1).
