# The match in three dimensions: stages G0 to G2

Approved by the project owner on 2027-01-01 as a third development session with its own branch (`graphics`). Later stages (G3 materials and shaders, G4 the whole player, G5 kits, G6 stadium,
G7 light, G8 cameras, G9 grass, crowd, weather, picture effects) are planned but not approved.

Rules: SDL3 GPU behind plain scene data; original files through the layered file system; the match state is read, never changed; every approximation has a row in `docs/s1b-obligations.md` section 10.

| Stage | Delivers | Accepted when | State |
|---|---|---|---|
| G0 | Readers of models, packages and skeletons; archives inside archives; scene data without SDL types | every model of the game parses or is listed; `check_layers.py` passes | done 2027-01-01: 17,402 models, 0 failures (`model_golden`, `model_stadiums_golden`); layers 0 faults |
| G1, demonstration A | One player in an original kit, running original clips on an original pitch (`st048`) | joints of the drawn body within 1 mm of the engine's pose; 60 pictures a second; the user's test of 15 minutes | built 2027-01-02: 0.0012 mm over 4,389 clips (`scene_golden`), 8.5 ms a picture at 2560 x 1440 (`scene_renderer`); the user's test is open |
| G2, demonstration B | The test view of 22 players with original bodies, kits, ball and goals | places and poses equal the match state; the match runs the same with the view on or off | open |

Time: begun 2027-01-01 22:31 (Melbourne).

## Trying demonstration A

`pes_host --data "<Data folder of the game>" --player` opens the window; `--clip <name>` begins with a clip, `--camera <0 to 3>` with a camera, `--mods <dir>` takes the user's mods. The keys are
listed in the terminal. For checks without a window: `--frames <n> --snapshot <bmp>`.

What is the original's: models, textures, skeleton, clips, pitch and lines, all read at run time. What is not: PH-G1 to PH-G4.

## Parts of a player, as read from the files (probable unless a test is named)

- The clips turn 19 joints; `body_render_skel.ask` says how the model's bones are turned at the clips' pose at rest, `body.skl` how the model was made (`scene_golden`).
- Legs come in the lengths of the socks: `thigh_long` with `socks_long`, `thigh_middle` with `socks_middle`, `thigh_short` with `socks_short`.
- Boots are made on straight legs and bring their own pose at rest (`boots.skl`); the body's has the legs apart.
- Triangles are clockwise seen from the front.
- `URepeat_UV` and `VRepeat_UV` are for the turf's picture; hair has them too, but its base picture is not repeated.

## For the integration

`src/platform/sdl/gpu.h` holds helpers that `menu_renderer.cpp` has as its own; the interface session's file is left alone until the branches meet. `shaders/build.py` now takes the names of the
shaders; `menu_shaders.h` comes out byte for byte the same.
