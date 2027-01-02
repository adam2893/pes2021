# The match in three dimensions: stages G0 to G9

Approved by the project owner on 2027-01-01 as a third development session with its own branch (`graphics`). On 2027-01-02 the owner approved the later stages: G5, G6 and G3 in that order, then G4, G8,
G7 and G9 as what they need becomes available, without a question before each. Open play tests do not hold up the work; acceptance and merging still need verification and the owner's play tests.

Rules: SDL3 GPU behind plain scene data; original files through the layered file system; the match state is read, never changed; every approximation has a row in `docs/s1b-obligations.md` section 10.

| Stage | Delivers | Accepted when | State |
|---|---|---|---|
| G0 | Readers of models, packages and skeletons; archives inside archives; scene data without SDL types | every model of the game parses or is listed; `check_layers.py` passes | done 2027-01-01: 17,402 models, 0 failures (`model_golden`, `model_stadiums_golden`); layers 0 faults |
| G1, demonstration A | One player in an original kit, running original clips on an original pitch (`st048`) | joints of the drawn body within 1 mm of the engine's pose; 60 pictures a second; the user's test of 15 minutes | built 2027-01-01: 0.0012 mm over 4,389 clips (`scene_golden`), 8.5 ms a picture at 2560 x 1440 (`scene_renderer`); the user's test passed 2027-01-02 |
| G2, demonstration B | The test view of 22 players with original bodies, kits, ball and goals | places and poses equal the match state; the match runs the same with the view on or off | built 2027-01-01: 264,000 places in 1,200 frames at most 0.0043 mm off, same state drawn or not (`match_scene_golden`); about 3.3 ms a picture at 1280 x 860; the user's test passed 2027-01-02, speed in `docs/gfx/speed.md` |
| G5 | Kits: collars, sleeves, numbers, names, goalkeepers' kits | sampled teams match the original; one community kit works | built 2027-01-02 by the original's own rules (`docs/formats/kit.md`, `kit_unit`, `kit_golden`: 1,424 kits with textures of their own and 856 painted ones); twelve teams looked at, a community pack with new teams works; the comparison with a picture of the running original is still to be made. Open: painted kits (PH-G7), badges and captain's mark (PH-G8) |
| G6 | Stadiums: stands, boards, flags at the corners, surroundings | all 54 archives load or are reported; one community stadium works | built 2027-01-02 (`docs/formats/stadium.md`, `fox2_unit`, `stadium_golden`): 53 stadiums by day and by night in the rain with nothing missing, st058 is empty in the game itself; Anfield of SP Football Life works as a mod unchanged. At most 9 ms a picture at 1280 x 720 and 280 MB on the card. Open: PH-G2 (sky, light), PH-G9 (crowd, seats, staff, changing boards) |
| G3 | The original's own shaders and tables, translated when the program runs; five pictures as the original draws them | inputs and each picture within written limits of the capture | built 2027-01-02 (`docs/formats/shaders.md`): 777 of 780 draws of a captured match by night, 99.6 % or more of the points of each picture within the limits, crowd left out (`shader_replay`); on a Mac. Open: PH-G1, and a whole picture beside the original's, which needs its light (G7) |
| G4 | The whole player: helper bones, build, hands, face, hair, boots, cloth | bone matrices equal the capture's | in work. Done 2027-01-02: helper bones (157,500 bones in 900 poses equal to the program's own code), build and places of the joints (1,000 players), compared with three men of a captured match. Done 2027-01-03: the faces that the original builds from parts for everybody without a model of his own (shape and movable places equal to the program's own code for 61 players, shape and hair equal to ten men of a captured match, `docs/formats/montage.md`) |
| G7 | Light: the original's hours, colours, glow, sun, shadows, lamps, sky | each pass against captures by day and by night | in work. Done 2027-01-03: hour, colour tables and glow; sun, shadows, lamps, brightness of boards (`docs/formats/light.md`, `light_golden`, `sunlight_unit`, `scene_renderer`). Open: light from all sides, exposure, sky, haze, shade at the benches, players' shadows by night, mirror light (PH-G2) |

Time: begun 2027-01-01 22:31 (Melbourne), G2 committed 23:33: about 1 hour for G0 to G2 (estimated: 5 to 8.5 hours).

Estimate for the rest, revised after G2. Work on files went much faster than expected; reading the original's rules and comparing with captures has not been measured yet, so
those stages are reduced only a little.

| Stage | First estimate, hours | Revised | Needs the original running |
|---|---|---|---|
| G5 kits, numbers, names | 2 to 4 | 1 to 2 | no |
| G6 stadium | 2 to 4 | 1 to 2 | no |
| G3 original materials | 5 to 9 | 3 to 7 | captures that exist; perhaps one new |
| G4 whole player | 3 to 6 | 2 to 5 | one capture of bone matrices |
| G8 cameras | 3 to 6 | 2 to 5 | recordings |
| G7 light | 5 to 10 | 3 to 8 | day and night captures |
| G9 grass, crowd, weather, picture effects | 9 to 18 | 6 to 14 | captures and sequences |
| Together | 29 to 57 | 18 to 43 | |

## Trying demonstration A

`pes_host --data "<Data folder of the game>" --player` opens the window; `--clip <name>` begins with a clip, `--camera <0 to 3>` with a camera, `--ground <st002[:night][:rain]>` chooses the stadium, `--mods <dir>` takes the user's mods. The keys are
listed in the terminal. For checks without a window: `--frames <n> --snapshot <bmp>`.

What is the original's: models, textures, skeleton, clips, pitch and lines, all read at run time. What is not: PH-G1 to PH-G4.

## Trying demonstration B

`pes_host --data "<Data folder of the game>" --practice --3d --start docs/gfx/demo-b-teams.txt` opens the match engine's own test window, drawn with the original's models. V changes to the plain
picture and back, Tab or Back the camera; everything else is as before. `--mods <dir>` takes the user's mods. Without a window: `--frames <n> --snapshot <bmp>`. Task list: `docs/gfx/demo-b.md`.

The view of a career's match (`view`) keeps the plain picture: there only one player has a body, the others are marks.

## Parts of a player, as read from the files (probable unless a test is named)

- The clips turn 19 joints; `body_render_skel.ask` says how the model's bones are turned at the clips' pose at rest, `body.skl` how the model was made (`scene_golden`).
- Legs come in the lengths of the socks: `thigh_long` with `socks_long`, `thigh_middle` with `socks_middle`, `thigh_short` with `socks_short`.
- Boots are made on straight legs and bring their own pose at rest (`boots.skl`); the body's has the legs apart.
- Triangles are clockwise seen from the front.
- `URepeat_UV` and `VRepeat_UV` are for the turf's picture; hair has them too, but its base picture is not repeated.

- The skin colour (1 to 6) is in `PlayerAppearance.bin`, rows of 60 bytes, byte 37, lowest three bits. Probable: the field takes exactly these six values and follows the brightness of 695 real
  faces with a correlation of 0.90, the next best field with 0.59. Boots and gloves stand in lists of their own (`BootsList.bin`, `GloveList.bin`; G4).
- Goal nets list whole triangles, not corners: one row holds three places, three normals and three places in the picture (`docs/formats/fmdl.md`). Posts and ball have the measures of the engine.

## G4: from the match to the drawn bones, as read in the program

Confirmed where a test or the capture is named. Addresses are of the pinned Windows program.

1. The match hands over, for each player and frame, the turns of the 19 joints and the place of the root (16-bit numbers, two frames with a share between them; 0x141EBFF60).
2. Each joint is placed on the one before: its place at rest times the sizes that the build gives the bone before (`player_joints_golden`).
3. Soles: if heel or toes are below the ground, hip and knee bend, each for half the way, 30 degrees at most. So feet stay on the ground with any build. The engine's own places are not touched.
4. Helper bones: 48 rules, 143 bones, each from the joints of the same frame (`helper_bones_golden`; rules built in 0x141A67980, walked in 0x1419F25B0). Of the 175 bones 32 have no rule; no model of a
   player uses them (all 94 models looked through).
5. Sizes: 21 lists say how height, weight and the fourteen sliders change each bone; the first sixteen also move what hangs on it (0x14195C710, 0x14195C830, 0x14195C950, size of the whole man
   0x14195CA70). Weight counts against the usual for the height (0x14195C580).
6. Height and weight come from `Player.bin`, the sliders from bytes 4 to 10 of the player's row in `PlayerAppearance.bin`, four bits each, 7 in the middle (0x141AD98B0).

7. Fingers: 162 clips, each one still pose (`common/anime/FoxAnim/Hand`, 20 bones of a left hand; the right hand is its mirror image across z, which the two skeletons of the models confirm to 0.06 degrees).
   Which pose shows when stands in the tables of `common/anime/FHSequence/bin` (loaded in 0x141ED48F0), by body clip and time; some clips take shared sequences in turn (0x141EB9FC0, 0x141EBA1D0,
   0x141EBA3C0); clips without an entry, such as standing and running, go through general sequences by the player's mood (0x141EB9A30, 0x1406F82F0). Neighbouring poses cross-fade, a new body clip
   comes in within 0.275 s (0x141EB7930), a mirrored clip exchanges the hands' tables. Code: `scene/gestures.h`, `scene/hands.h`; tests `gestures_unit`, `gestures_golden`. Confirmed by reading;
   not yet compared with captured fingers.
8. Faces (built 2027-01-02, `scene/faces.h`): the same tables and 166 clips of a base and 15 additions with masks, 31 bones. The clips are made for a general face; each player's own (`face_diff.bin`) adds
   its offset to every bone, and the angles at which his lids are open. Blinking is a rule of its own with a table of 22 times. Open: the gaze, lids that follow it, wrinkles (PH-G3).

Check against a captured match (capture 142802, a repeated scene by night, three men with all bones): height, weight and the eleven sliders that the picture shows were first solved from the bones alone; afterwards exactly
these numbers were found in the two files (196 cm, 97 kg: one player of the game; the other two builds are shared by four and by three players). Helper bones of the three: 0.0001 to 0.002 off, except one
piece of a sleeve of one man (0.0046, near a threshold of its rule; not looked into).

## G8: the television camera, as read in the program

Status 2027-01-02: open play is built (`src/engine/scene/television_camera.h`), used by the far view. Everything here is `probable` from one decompiler and partly the assembly; no picture of the running original has been compared. What is missing stands in PH-G5.

- **Which one it is:** the kind "Stadium", which the game sets for offline matches in a fresh system file. Probable, from its settings: they begin with zoom 2, height 3 and angle 6 of 10 (`menu::camera_kinds`), and exactly around these three values the changes of 0x1408A57F0 do nothing.
- **Stand:** the eye is 70 m from the long middle line on the near side and 21 m high, and goes along with 0.39 of the way that the point looked at goes. That point lies 0.5 m above the grass. The angle is 14.41 degrees times the zoom (0x1408A5B60, row 1 of its table of options). Nothing nearer than 25 m is drawn (+52 of the picture, 25.0 for this kind; probable): without that the stand under the camera covers a part of the pitch in some stadiums.
- **What it wants to see (0x1408A4730):** a box in the picture of the frame before: the ball with 350 points to each side, every player who matters with 250. Who matters depends on his side, his distance from the ball and the goal line; a goalkeeper counts only near the play or with the ball in his hands. The box is at most 1600 points wide. Its middle, brought back to the grass, is looked at. When the ball changes sides, the wish of the other side is taken over within three seconds.
- **Zoom:** wider when the play is near the camera and when a side builds up from its own half, closer near the goal line, never wider than the box asks for. It changes by 0.007 of what is missing each frame.
- **Following (0x1408A6B40):** the wish is held to a grid of 5 % of the reach; the camera speeds up after it by two curves over the distance (0x14087F620), yields across its way only a tenth as much, and may cover at most 0.5 % of what is left to the edge in one frame.
- **Other cameras of the game**, by the names of its classes (`match::camera::plugin`): InplayCamera, VerticalCamera, KickoffCamera, GoalKickCamera, CornerKickCamera, FreeKickCamera, PenaltyKickCamera, OutOfPlayDemoCamera. Those for set pieces wait until the match engine has set pieces; the other ten kinds of the settings page are an option for later, the first choice is built.
- **Measured here** over two matches of the computer against itself (17,564 frames in play): the ball was never beside the picture and four frames above or below it, half of the time within 19 % of the middle; 17 of 22 players in the picture on average; angle 15.7 to 22.8 degrees; camera speed in 95 % of the frames below 10 m/s.

## For the integration

`src/platform/sdl/gpu.h` holds helpers that `menu_renderer.cpp` has as its own; the interface session's file is left alone until the branches meet. `shaders/build.py` now takes the names of the
shaders; `menu_shaders.h` comes out byte for byte the same.

Outside the graphics files G2 touches the match session's `practice.h` (one getter, `Practice::performer`) and `practice_view.{h,cpp}` (the option, the key V, and the old drawing moved into
`Picture::plain` unchanged).
